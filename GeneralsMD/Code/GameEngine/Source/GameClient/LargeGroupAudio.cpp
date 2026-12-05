/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2025 Electronic Arts Inc.
**
**	This program is free software: you can redistribute it and/or modify
**	it under the terms of the GNU General Public License as published by
**	the Free Software Foundation, either version 3 of the License, or
**	(at your option) any later version.
**
**	This program is distributed in the hope that it will be useful,
**	but WITHOUT ANY WARRANTY; without even the implied warranty of
**	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
**	GNU General Public License for more details.
**
**	You should have received a copy of the GNU General Public License
**	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

// FILE: LargeGroupAudio.cpp //////////////////////////////////////////////////////////////////////
// Tiberium Project @feature (08.25) SAGE's large group audio: a looping sound a group of units, crowd chatter that
// grows with the group (see LargeGroupAudio.h). Client only.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/LargeGroupAudio.h"

#include "Common/AudioEventInfo.h"
#include "Common/AudioEventRTS.h"
#include "Common/AudioHandleSpecialValues.h"
#include "Common/GameAudio.h"
#include "Common/GameUtility.h"
#include "Common/INI.h"
#include "Common/Player.h"
#include "Common/TiberiumTest.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameClient.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "WWMath/wwmath.h"

#include <algorithm>
#include <chrono>
#include <stddef.h>

LargeGroupAudio *TheLargeGroupAudio = nullptr;

namespace
{
	/// a pass over the groups this often, in simulation time (C&C4's units report every 3 to 5 of its 15 frames)
	const UnsignedInt PASS_MSEC = 200;

	/// where each of the four grids starts, in half cells: half a cell back on x for grids 1 and 3, on y for 2 and 3
	/// (C&C4's: its grids' corners are 0 or -Size / 2 on each axis)
	const Int GRID_OFFSET_X[4] = { 0, -1, 0, -1 };
	const Int GRID_OFFSET_Y[4] = { 0, 0, -1, -1 };

	/// a sound whose event names no limit plays for at most this many groups at once (custom: SAGE's group sounds
	/// all have one, 1 to 3)
	const Int DEFAULT_SOUND_LIMIT = 4;

	Int floorDiv2( Int v )
	{
		return v >= 0 ? v / 2 : -( ( -v + 1 ) / 2 );
	}

	Bool sharesKey( const std::vector<AsciiString> &a, const std::vector<AsciiString> &b )
	{
		for( size_t i = 0; i < a.size(); ++i )
			for( size_t j = 0; j < b.size(); ++j )
				if( a[i].compareNoCase( b[j] ) == 0 )
					return TRUE;
		return FALSE;
	}
}

//-------------------------------------------------------------------------------------------------
LargeGroupAudio::MapDef::MapDef() :
	size( 10000.0f ),
	startThreshold( 0 ),
	stopThreshold( 0 ),
	handOffTime( 0 ),
	maximumAudioSpeed( 0.0f ),
	ignoreStealthedUnits( TRUE )
{
	requiredConditions.clear();
	excludedConditions.clear();
	requiredStatus.clear();
	excludedStatus.clear();
}

//-------------------------------------------------------------------------------------------------
/// "Sound = <AudioEvent> <Key> <Key> ...": the sound the units of those keys make as a group
void LargeGroupAudio::MapDef::parseSound( INI *ini, void *instance, void * /*store*/, const void * /*userData*/ )
{
	MapDef *self = (MapDef *)instance;
	SoundKeys pair;
	pair.sound = ini->getNextToken();
	for( const char *token = ini->getNextTokenOrNull(); token != nullptr; token = ini->getNextTokenOrNull() )
		pair.keys.push_back( AsciiString( token ) );
	self->sounds.push_back( pair );
}

//-------------------------------------------------------------------------------------------------
const FieldParse *LargeGroupAudio::MapDef::getFieldParse()
{
	static const FieldParse fieldParse[] =
	{
		{ "RequiredModelConditions",	ModelConditionFlags::parseFromINI,	nullptr,	offsetof( MapDef, requiredConditions ) },
		{ "ExcludedModelConditions",	ModelConditionFlags::parseFromINI,	nullptr,	offsetof( MapDef, excludedConditions ) },
		{ "RequiredStatus",						ObjectStatusMaskType::parseFromINI,	nullptr,	offsetof( MapDef, requiredStatus ) },
		{ "ExcludedStatus",						ObjectStatusMaskType::parseFromINI,	nullptr,	offsetof( MapDef, excludedStatus ) },
		{ "Size",											INI::parseReal,											nullptr,	offsetof( MapDef, size ) },
		{ "StartThreshold",						INI::parseUnsignedInt,							nullptr,	offsetof( MapDef, startThreshold ) },
		{ "StopThreshold",						INI::parseUnsignedInt,							nullptr,	offsetof( MapDef, stopThreshold ) },
		{ "HandOffModeTime",					INI::parseUnsignedInt,							nullptr,	offsetof( MapDef, handOffTime ) },
		{ "MaximumAudioSpeed",				INI::parseReal,											nullptr,	offsetof( MapDef, maximumAudioSpeed ) },
		{ "IgnoreStealthedUnits",			INI::parseBool,											nullptr,	offsetof( MapDef, ignoreStealthedUnits ) },
		{ "Sound",										MapDef::parseSound,									nullptr,	0 },
		{ nullptr, nullptr, nullptr, 0 }
	};
	return fieldParse;
}

//-------------------------------------------------------------------------------------------------
/// "LargeGroupAudioMap <name>": a group sound's rules (a later definition takes an earlier one's place)
void INI::parseLargeGroupAudioMapDefinition( INI *ini )
{
	AsciiString name = ini->getNextToken();
	LargeGroupAudio::MapDef dropped;
	LargeGroupAudio::MapDef *def = TheLargeGroupAudio != nullptr ? TheLargeGroupAudio->getMapToParse( name ) : &dropped;
	ini->initFromINI( def, LargeGroupAudio::MapDef::getFieldParse() );
}

//-------------------------------------------------------------------------------------------------
LargeGroupAudio::LargeGroupAudio() :
	m_lastFrame( 0 ),
	m_haveLastFrame( FALSE ),
	m_passes( 0 ),
	m_lastPassMicros( 0.0f ),
	m_sumPassMicros( 0.0f ),
	m_mostPassMicros( 0.0f )
{
}

//-------------------------------------------------------------------------------------------------
LargeGroupAudio::~LargeGroupAudio()
{
	// (the audio may be gone before the client: its sounds go with it, so only ours are forgotten here)
	m_playing.clear();
	for( size_t i = 0; i < m_maps.size(); ++i )
		delete m_maps[i];
	m_maps.clear();
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudio::init()
{
	// a mod's group sounds (none in Zero Hour's own data: the folder is not there, nothing is read, and no file is
	// expected, so the load does not throw)
	INI ini;
	ini.loadFileDirectory( "Data\\INI\\LargeGroupAudio", INI_LOAD_OVERWRITE, nullptr, INI::LoadFlags_SearchSubDirs );
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudio::reset()
{
	stopAll();
	m_haveLastFrame = FALSE;
	m_passes = 0;
	m_lastPassMicros = m_sumPassMicros = m_mostPassMicros = 0.0f;
}

//-------------------------------------------------------------------------------------------------
LargeGroupAudio::MapDef *LargeGroupAudio::getMapToParse( const AsciiString &name )
{
	for( size_t i = 0; i < m_maps.size(); ++i )
	{
		if( m_maps[i]->name.compareNoCase( name ) == 0 )
		{
			*m_maps[i] = MapDef();
			m_maps[i]->name = name;
			return m_maps[i];
		}
	}
	MapDef *def = new MapDef;
	def->name = name;
	m_maps.push_back( def );
	return def;
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudio::addMember( DrawableID id, const std::vector<AsciiString> *keys, UnsignedInt weight )
{
	if( keys == nullptr || keys->empty() )
		return;
	Member member;
	member.keys = keys;
	member.weight = weight > 0 ? weight : 1;
	m_members[ id ] = member;
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudio::removeMember( DrawableID id )
{
	m_members.erase( id );
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudio::stopAll()
{
	if( TheAudio != nullptr )
	{
		for( size_t i = 0; i < m_playing.size(); ++i )
			TheAudio->removeAudioEvent( m_playing[i].handle );
	}
	m_playing.clear();
}

//-------------------------------------------------------------------------------------------------
/// whether two cells of the grids share any ground (in half cells: grid g's cell x spans 2x + its offset to 2 more)
Bool LargeGroupAudio::overlaps( const CellKey &a, const CellKey &b )
{
	const Int ax = 2 * a.x + GRID_OFFSET_X[ a.grid ], bx = 2 * b.x + GRID_OFFSET_X[ b.grid ];
	const Int ay = 2 * a.y + GRID_OFFSET_Y[ a.grid ], by = 2 * b.y + GRID_OFFSET_Y[ b.grid ];
	return ax < bx + 2 && bx < ax + 2 && ay < by + 2 && by < ay + 2;
}

//-------------------------------------------------------------------------------------------------
/// the eight cells of the other three grids that share ground with a cell (2 + 2 + 4, as C&C4's cells link them)
void LargeGroupAudio::overlappingCells( const CellKey &c, std::vector<CellKey> &out )
{
	out.clear();
	const Int cx = 2 * c.x + GRID_OFFSET_X[ c.grid ];
	const Int cy = 2 * c.y + GRID_OFFSET_Y[ c.grid ];
	for( Int g = 0; g < 4; ++g )
	{
		if( g == c.grid )
			continue;
		const Int kx = floorDiv2( cx - GRID_OFFSET_X[ g ] );
		const Int ky = floorDiv2( cy - GRID_OFFSET_Y[ g ] );
		for( Int x = kx - 1; x <= kx + 1; ++x )
		{
			for( Int y = ky - 1; y <= ky + 1; ++y )
			{
				CellKey other;
				other.grid = g;
				other.x = x;
				other.y = y;
				if( overlaps( c, other ) )
					out.push_back( other );
			}
		}
	}
}

//-------------------------------------------------------------------------------------------------
/// whether a unit counts in a map's groups: one the player sees (not in the fog or shroud, not hidden by its stealth
/// where the map ignores such), on the ground (not inside anything), alive, in the map's model conditions and status
Bool LargeGroupAudio::counts( Drawable *draw, const MapDef &map ) const
{
	Object *obj = draw->getObject();
	if( obj == nullptr || obj->isEffectivelyDead() || obj->getContainedBy() != nullptr )
		return FALSE;
	if( draw->getFullyObscuredByShroud() )
		return FALSE;
	if( map.ignoreStealthedUnits && obj->testStatus( OBJECT_STATUS_STEALTHED ) && !obj->testStatus( OBJECT_STATUS_DETECTED ) )
		return FALSE;
	if( !draw->getModelConditionFlags().testSetAndClear( map.requiredConditions, map.excludedConditions ) )
		return FALSE;
	if( !obj->getStatusBits().testSetAndClear( map.requiredStatus, map.excludedStatus ) )
		return FALSE;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
/// the units of a map's sound counted in the cells of its four grids, by their weights, with their places summed
void LargeGroupAudio::countCells( Int mapIndex, Int soundIndex, CellMap &cells ) const
{
	cells.clear();
	const MapDef &map = *m_maps[ mapIndex ];
	const SoundKeys &pair = map.sounds[ soundIndex ];
	const Real size = map.size > 1.0f ? map.size : 1.0f;
	const Real half = size * 0.5f;
	for( std::map<DrawableID, Member>::const_iterator it = m_members.begin(); it != m_members.end(); ++it )
	{
		const Member &member = it->second;
		if( !sharesKey( *member.keys, pair.keys ) )
			continue;
		Drawable *draw = TheGameClient->findDrawableByID( it->first );
		if( draw == nullptr || !counts( draw, map ) )
			continue;
		const Coord3D *pos = draw->getPosition();
		const Real weight = (Real)member.weight;
		for( Int g = 0; g < 4; ++g )
		{
			CellKey key;
			key.grid = g;
			key.x = (Int)WWMath::Floor( ( pos->x - GRID_OFFSET_X[ g ] * half ) / size );
			key.y = (Int)WWMath::Floor( ( pos->y - GRID_OFFSET_Y[ g ] * half ) / size );
			Cell &cell = cells[ key ];
			cell.count += member.weight;
			cell.sumX += pos->x * weight;
			cell.sumY += pos->y * weight;
			cell.sumZ += pos->z * weight;
		}
	}
}

//-------------------------------------------------------------------------------------------------
/// whether a cell may not take a sound of a map's sound: one plays on it or on a cell sharing ground with it (C&C4
/// marks the eight around a playing cell), the one given (a sound looking for its next group) left out
Bool LargeGroupAudio::isBlocked( Int mapIndex, Int soundIndex, const CellKey &cell, const Playing *except ) const
{
	for( size_t i = 0; i < m_playing.size(); ++i )
	{
		const Playing &p = m_playing[ i ];
		if( &p == except || p.map != mapIndex || p.sound != soundIndex )
			continue;
		if( p.cell == cell || overlaps( p.cell, cell ) )
			return TRUE;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
/// the middle of a cell's units (by their weights), where its sound is heard
Bool LargeGroupAudio::centroid( const CellMap &cells, const CellKey &key, Coord3D &out )
{
	CellMap::const_iterator it = cells.find( key );
	if( it == cells.end() || it->second.count == 0 )
		return FALSE;
	const Real n = (Real)it->second.count;
	out.x = it->second.sumX / n;
	out.y = it->second.sumY / n;
	out.z = it->second.sumZ / n;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Int LargeGroupAudio::playingCount( const AsciiString &sound ) const
{
	Int n = 0;
	for( size_t i = 0; i < m_playing.size(); ++i )
		if( m_maps[ m_playing[ i ].map ]->sounds[ m_playing[ i ].sound ].sound.compareNoCase( sound ) == 0 )
			++n;
	return n;
}

//-------------------------------------------------------------------------------------------------
/// how many of a sound may play at once: its event's limit (the audio would cut another short past it), else ours
Int LargeGroupAudio::soundLimit( const AsciiString &sound ) const
{
	const AudioEventInfo *info = TheAudio->findAudioEventInfo( sound );
	if( info == nullptr )
		return 0;
	return info->m_limit > 0 ? info->m_limit : DEFAULT_SOUND_LIMIT;
}

//-------------------------------------------------------------------------------------------------
/// whether the audio would start the sound there now: as SoundManager::canPlayNow culls a positional sound, not where
/// the listener is beyond its reach, nor, for a sound of the shroud (SHROUDED), where the player does not see (so a far
/// group is not asked for again and again)
Bool LargeGroupAudio::canStartAt( const AudioEventInfo *info, const Coord3D &pos )
{
	if( info == nullptr )
		return FALSE;
	if( BitIsSet( info->m_type, ST_GLOBAL ) || info->m_priority == AP_CRITICAL )
		return TRUE;
	Coord3D distance = *TheAudio->getListenerPosition();
	distance.sub( pos );
	if( distance.length() >= info->m_maxDistance )
		return FALSE;
	const Player *viewer = rts::getObservedOrLocalPlayer();
	if( BitIsSet( info->m_type, ST_SHROUDED ) && ThePartitionManager != nullptr && viewer != nullptr
		&& ThePartitionManager->getShroudStatusForPlayer( viewer->getPlayerIndex(), &pos ) != CELLSHROUD_CLEAR )
		return FALSE;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudio::update()
{
	if( TheGameLogic == nullptr || TheGameClient == nullptr || TheAudio == nullptr || m_maps.empty() )
		return;

	// a pass every PASS_MSEC of simulation time (frames start again with a new game or a load)
	const UnsignedInt frame = TheGameLogic->getFrame();
	if( m_haveLastFrame && frame < m_lastFrame )
		m_haveLastFrame = FALSE;
	const UnsignedInt passFrames = std::max<UnsignedInt>( 1, PASS_MSEC * LOGICFRAMES_PER_SECOND / MSEC_PER_SECOND );
	if( m_haveLastFrame && frame - m_lastFrame < passFrames )
		return;
	const Real elapsedSeconds = m_haveLastFrame ? (Real)( frame - m_lastFrame ) / (Real)LOGICFRAMES_PER_SECOND : 0.0f;
	m_lastFrame = frame;
	m_haveLastFrame = TRUE;
	const std::chrono::steady_clock::time_point passStart = std::chrono::steady_clock::now();	// (its cost, for the test)

	const Bool log = TiberiumTest::isActive();
	CellMap cells;
	std::vector<CellKey> around;
	for( Int mapIndex = 0; mapIndex < (Int)m_maps.size(); ++mapIndex )
	{
		const MapDef &map = *m_maps[ mapIndex ];
		for( Int soundIndex = 0; soundIndex < (Int)map.sounds.size(); ++soundIndex )
		{
			const AsciiString &sound = map.sounds[ soundIndex ].sound;
			countCells( mapIndex, soundIndex, cells );

			// the sounds playing: kept by their group, handed on to the best group sharing ground with it, or let go
			for( size_t i = 0; i < m_playing.size(); )
			{
				Playing &p = m_playing[ i ];
				if( p.map != mapIndex || p.sound != soundIndex )
				{
					++i;
					continue;
				}
				if( !TheAudio->isCurrentlyPlaying( p.handle ) )
				{
					if( log )
						TiberiumTest::log( "frame %u: group sound %s ended by itself", frame, sound.str() );
					m_playing.erase( m_playing.begin() + i );
					continue;
				}
				CellMap::const_iterator own = cells.find( p.cell );
				const UnsignedInt ownCount = own != cells.end() ? own->second.count : 0;
				overlappingCells( p.cell, around );
				Bool outdone = FALSE;
				for( size_t a = 0; a < around.size() && !outdone; ++a )
				{
					CellMap::const_iterator o = cells.find( around[ a ] );
					outdone = o != cells.end() && o->second.count > ownCount;
				}
				if( !p.orphaned && ownCount > 0 && ownCount >= map.stopThreshold && !outdone )
				{
					++i;
					continue;
				}
				// (as C&C4 hands it on: to a cell of at least StartThreshold that no other of these sounds is near)
				around.push_back( p.cell );
				Bool found = FALSE;
				CellKey best = p.cell;
				UnsignedInt bestCount = 0;
				for( size_t a = 0; a < around.size(); ++a )
				{
					CellMap::const_iterator o = cells.find( around[ a ] );
					if( o == cells.end() || o->second.count == 0 || o->second.count < map.startThreshold )
						continue;
					if( isBlocked( mapIndex, soundIndex, around[ a ], &p ) )
						continue;
					if( !found || o->second.count > bestCount || ( o->second.count == bestCount && around[ a ] < best ) )
					{
						found = TRUE;
						best = around[ a ];
						bestCount = o->second.count;
					}
				}
				if( found )
				{
					if( log && !( best == p.cell ) )
						TiberiumTest::log( "frame %u: group sound %s handed on to a group of %u", frame, sound.str(), bestCount );
					p.cell = best;
					p.orphaned = FALSE;
					++i;
					continue;
				}
				// none takes it on: it waits HandOffModeTime for a group to (custom: C&C4 stops it at once), then stops
				if( !p.orphaned )
				{
					p.orphaned = TRUE;
					p.orphanedFrame = frame;
					if( log )
						TiberiumTest::log( "frame %u: group sound %s given up by its group", frame, sound.str() );
				}
				if( (Real)( frame - p.orphanedFrame ) * MSEC_PER_LOGICFRAME_REAL >= (Real)map.handOffTime )
				{
					if( log )
						TiberiumTest::log( "frame %u: group sound %s stopped", frame, sound.str() );
					TheAudio->removeAudioEvent( p.handle );
					m_playing.erase( m_playing.begin() + i );
					continue;
				}
				++i;
			}

			// new groups: the largest first, where no cell sharing ground counts more and no sound of these plays near,
			// while the sound's limit allows
			std::vector< std::pair<UnsignedInt, CellKey> > candidates;
			const UnsignedInt startAt = std::max<UnsignedInt>( 1, map.startThreshold );
			for( CellMap::const_iterator it = cells.begin(); it != cells.end(); ++it )
				if( it->second.count >= startAt )
					candidates.push_back( std::make_pair( it->second.count, it->first ) );
			std::sort( candidates.begin(), candidates.end(),
				[]( const std::pair<UnsignedInt, CellKey> &a, const std::pair<UnsignedInt, CellKey> &b )
				{ return a.first != b.first ? a.first > b.first : a.second < b.second; } );
			const Int limit = soundLimit( sound );
			const AudioEventInfo *info = TheAudio->findAudioEventInfo( sound );
			std::vector<CellKey> refused;		// groups the audio would not start this pass: their cells are not asked again
			for( size_t c = 0; c < candidates.size(); ++c )
			{
				const CellKey &key = candidates[ c ].second;
				if( isBlocked( mapIndex, soundIndex, key, nullptr ) )
					continue;
				Bool nearRefused = FALSE;
				for( size_t r = 0; r < refused.size() && !nearRefused; ++r )
					nearRefused = refused[ r ] == key || overlaps( refused[ r ], key );
				if( nearRefused )
					continue;
				overlappingCells( key, around );
				Bool peak = TRUE;
				for( size_t a = 0; a < around.size() && peak; ++a )
				{
					CellMap::const_iterator o = cells.find( around[ a ] );
					peak = o == cells.end() || o->second.count <= candidates[ c ].first;
				}
				if( !peak )
					continue;
				if( playingCount( sound ) >= limit )
					break;
				Playing p;
				p.map = mapIndex;
				p.sound = soundIndex;
				p.cell = key;
				p.orphaned = FALSE;
				p.orphanedFrame = 0;
				if( !centroid( cells, key, p.position ) )
					continue;
				if( !canStartAt( info, p.position ) )
				{
					refused.push_back( key );
					continue;
				}
				AudioEventRTS event( sound, &p.position );
				p.handle = TheAudio->addAudioEvent( &event );
				if( p.handle < AHSV_FirstHandle )
				{
					refused.push_back( key );
					continue;
				}
				m_playing.push_back( p );
				if( log )
					TiberiumTest::log( "frame %u: group sound %s started for a group of %u at %.0f,%.0f", frame, sound.str(),
						candidates[ c ].first, p.position.x, p.position.y );
			}

			// the sounds follow their groups, no faster than MaximumAudioSpeed (0: at once)
			for( size_t i = 0; i < m_playing.size(); ++i )
			{
				Playing &p = m_playing[ i ];
				if( p.map != mapIndex || p.sound != soundIndex )
					continue;
				Coord3D target;
				if( !centroid( cells, p.cell, target ) )
					continue;
				const Real dx = target.x - p.position.x, dy = target.y - p.position.y, dz = target.z - p.position.z;
				const Real distance = WWMath::Sqrt( dx * dx + dy * dy + dz * dz );
				const Real step = map.maximumAudioSpeed * elapsedSeconds;
				if( map.maximumAudioSpeed <= 0.0f || distance <= step || distance <= 0.0f )
					p.position = target;
				else
				{
					const Real share = step / distance;
					p.position.x += dx * share;
					p.position.y += dy * share;
					p.position.z += dz * share;
				}
				TheAudio->setPlayingAudioPosition( p.handle, &p.position );
			}
		}
	}

	m_lastPassMicros = (Real)std::chrono::duration<double, std::micro>( std::chrono::steady_clock::now() - passStart ).count();
	m_sumPassMicros += m_lastPassMicros;
	m_mostPassMicros = std::max( m_mostPassMicros, m_lastPassMicros );
	++m_passes;
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudio::describeCost( Int &units, Int &passes, Real &lastMicros, Real &meanMicros, Real &mostMicros ) const
{
	units = (Int)m_members.size();
	passes = m_passes;
	lastMicros = m_lastPassMicros;
	meanMicros = m_passes > 0 ? m_sumPassMicros / (Real)m_passes : 0.0f;
	mostMicros = m_mostPassMicros;
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudio::countDefinitions( Int &maps, Int &sounds ) const
{
	maps = (Int)m_maps.size();
	sounds = 0;
	for( size_t i = 0; i < m_maps.size(); ++i )
		sounds += (Int)m_maps[ i ]->sounds.size();
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudio::describe( std::vector<AsciiString> &lines ) const
{
	lines.clear();
	for( size_t i = 0; i < m_playing.size(); ++i )
	{
		const Playing &p = m_playing[ i ];
		AsciiString line;
		line.format( "%s (%s): grid %d cell %d,%d at %.0f,%.0f%s", m_maps[ p.map ]->sounds[ p.sound ].sound.str(),
			m_maps[ p.map ]->name.str(), p.cell.grid, p.cell.x, p.cell.y, p.position.x, p.position.y,
			p.orphaned ? ", given up" : "" );
		lines.push_back( line );
	}
}
