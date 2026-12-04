/*
**	Command & Conquer Generals Zero Hour(tm)
**	Copyright 2026 TheSuperHackers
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

// FILE: ConditionSoundClientUpdate.cpp ///////////////////////////////////////////////////////////
// Tiberium Project @feature sounds by model state and by animation frame (see the header)
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/Module/ConditionSoundClientUpdate.h"

#include "Common/AudioEventInfo.h"
#include "Common/AudioEventRTS.h"
#include "Common/DrawModule.h"
#include "Common/GameAudio.h"
#include "Common/Xfer.h"
#include "GameClient/Drawable.h"

//-------------------------------------------------------------------------------------------------
/** the model conditions named from here on, up to EXCLUDE (into required) and after it (into
	* excluded); unknown names are counted, so an entry that needs one Zero Hour lacks never plays.
	* Tiberium Project @feature (4/12) with numbers (an animation's frames), the names after REQUIRE are the required */
static Int parseConditions( INI *ini, ModelConditionFlags *required, ModelConditionFlags *excluded, std::vector<Int> *numbers )
{
	Int unknownRequired = 0;
	Bool exclude = FALSE;
	Bool require = numbers == nullptr;
	for( const char *token = ini->getNextTokenOrNull(); token != nullptr; token = ini->getNextTokenOrNull() )
	{
		if( stricmp( token, "EXCLUDE" ) == 0 )
		{
			exclude = TRUE;
			continue;
		}
		if( stricmp( token, "REQUIRE" ) == 0 )
		{
			exclude = FALSE;
			require = TRUE;
			continue;
		}
		if( numbers != nullptr && !exclude && !require && token[0] >= '0' && token[0] <= '9' )
		{
			numbers->push_back( atoi( token ) );
			continue;
		}
		const Int bit = ModelConditionFlags::getSingleBitFromName( token );
		if( bit < 0 )
		{
			if( !exclude )
				++unknownRequired;
			continue;
		}
		if( exclude )
			excluded->set( bit );
		else if( required != nullptr && require )
			required->set( bit );
	}
	return unknownRequired;
}

//-------------------------------------------------------------------------------------------------
void ConditionSoundClientUpdateModuleData::parseLoop( INI *ini, void *instance, void * /*store*/, const void * /*userData*/ )
{
	ConditionSoundClientUpdateModuleData *self = (ConditionSoundClientUpdateModuleData *)instance;
	Loop loop;
	loop.sound = ini->getNextToken();
	if( parseConditions( ini, &loop.required, &loop.excluded, nullptr ) == 0 )
		self->m_loops.push_back( loop );
}

//-------------------------------------------------------------------------------------------------
void ConditionSoundClientUpdateModuleData::parseAnimationSound( INI *ini, void *instance, void * /*store*/, const void * /*userData*/ )
{
	ConditionSoundClientUpdateModuleData *self = (ConditionSoundClientUpdateModuleData *)instance;
	AnimationSound entry;
	entry.sound = ini->getNextToken();
	entry.animation = ini->getNextToken();
	entry.animation.toUpper();
	if( parseConditions( ini, &entry.required, &entry.excluded, &entry.frames ) == 0 && !entry.frames.empty() )
		self->m_animationSounds.push_back( entry );
}

//-------------------------------------------------------------------------------------------------
void ConditionSoundClientUpdateModuleData::parseLeave( INI *ini, void *instance, void * /*store*/, const void * /*userData*/ )
{
	// Tiberium Project @feature (4/12) "LeaveSound = Sound CONDITION ... [EXCLUDE CONDITION ...]"
	ConditionSoundClientUpdateModuleData *self = (ConditionSoundClientUpdateModuleData *)instance;
	Leave leave;
	leave.sound = ini->getNextToken();
	if( parseConditions( ini, &leave.left, &leave.excluded, nullptr ) == 0 && leave.left.any() )
		self->m_leaves.push_back( leave );
}

//-------------------------------------------------------------------------------------------------
void ConditionSoundClientUpdateModuleData::buildFieldParse( MultiIniFieldParse& p )
{
	ClientUpdateModuleData::buildFieldParse( p );
	static const FieldParse dataFieldParse[] =
	{
		{ "Loop",						parseLoop,						nullptr, 0 },
		{ "AnimationSound",	parseAnimationSound,	nullptr, 0 },
		{ "LeaveSound",			parseLeave,						nullptr, 0 },
		{ nullptr, nullptr, nullptr, 0 }
	};
	p.add( dataFieldParse );
}

//-------------------------------------------------------------------------------------------------
ConditionSoundClientUpdate::ConditionSoundClientUpdate( Thing *thing, const ModuleData* moduleData ) :
	ClientUpdateModule( thing, moduleData ),
	m_leaveSeen( FALSE ),
	m_lastFrame( -1.0f ),
	m_lastBackwards( FALSE )
{
	const size_t count = getConditionSoundClientUpdateModuleData()->m_loops.size();
	m_loopHandles.assign( count, (AudioHandle)AHSV_NoSound );
	m_loopActive.assign( count, FALSE );
	m_leaveHad.assign( getConditionSoundClientUpdateModuleData()->m_leaves.size(), FALSE );
}

//-------------------------------------------------------------------------------------------------
ConditionSoundClientUpdate::~ConditionSoundClientUpdate()
{
	stopAll();
}

//-------------------------------------------------------------------------------------------------
void ConditionSoundClientUpdate::stopAll()
{
	for( size_t i = 0; i < m_loopHandles.size(); ++i )
	{
		if( m_loopHandles[i] != (AudioHandle)AHSV_NoSound && TheAudio != nullptr )
			TheAudio->removeAudioEvent( m_loopHandles[i] );
		m_loopHandles[i] = (AudioHandle)AHSV_NoSound;
		m_loopActive[i] = FALSE;
	}
}

//-------------------------------------------------------------------------------------------------
/** a sound at the drawable; its handle */
static AudioHandle playAt( Drawable *draw, const AsciiString &sound )
{
	if( TheAudio == nullptr || sound.isEmpty() )
		return (AudioHandle)AHSV_NoSound;
	AudioEventRTS event( sound );
	event.setDrawableID( draw->getID() );
	return TheAudio->addAudioEvent( &event );
}

//-------------------------------------------------------------------------------------------------
void ConditionSoundClientUpdate::clientUpdate()
{
	const ConditionSoundClientUpdateModuleData *data = getConditionSoundClientUpdateModuleData();
	Drawable *draw = getDrawable();
	if( draw == nullptr )
		return;
	const ModelConditionFlags &flags = draw->getModelConditionFlags();

	// the states' sounds: started as a state begins, a looping one stopped as it ends
	for( size_t i = 0; i < data->m_loops.size(); ++i )
	{
		const ConditionSoundClientUpdateModuleData::Loop &loop = data->m_loops[i];
		const Bool active = flags.testForAll( loop.required ) && !flags.testForAny( loop.excluded );
		if( active && !m_loopActive[i] )
			m_loopHandles[i] = playAt( draw, loop.sound );
		else if( !active && m_loopActive[i] )
		{
			if( m_loopHandles[i] != (AudioHandle)AHSV_NoSound && TheAudio != nullptr )
				TheAudio->removeAudioEvent( m_loopHandles[i] );
			m_loopHandles[i] = (AudioHandle)AHSV_NoSound;
		}
		m_loopActive[i] = active;
	}

	// Tiberium Project @feature (4/12) the sounds as the drawable leaves conditions (none for how it was first seen)
	for( size_t i = 0; i < data->m_leaves.size(); ++i )
	{
		const ConditionSoundClientUpdateModuleData::Leave &leave = data->m_leaves[i];
		const Bool has = flags.testForAll( leave.left );
		if( m_leaveSeen && m_leaveHad[i] && !has && !flags.testForAny( leave.excluded ) )
			playAt( draw, leave.sound );
		m_leaveHad[i] = has;
	}
	m_leaveSeen = TRUE;

	// the animations' sounds: each frame given that the animation has passed since the last update
	if( data->m_animationSounds.empty() )
		return;
	AsciiString animation;
	Real frame = 0.0f;
	Bool backwards = FALSE;
	Int frameCount = 0;
	const ObjectDrawInterface *odi = nullptr;
	for( DrawModule **dm = draw->getDrawModules(); *dm && odi == nullptr; ++dm )
		odi = (*dm)->getObjectDrawInterface();
	if( odi == nullptr || !odi->clientOnly_getAnimationFrame( &animation, &frame, &backwards, &frameCount ) )
	{
		m_lastAnimation.clear();
		return;
	}
	const Bool sameAnimation = animation == m_lastAnimation && backwards == m_lastBackwards;
	// Tiberium Project @bugfix (4/12) an animation first seen well into its play (a game loaded, a drawable first updated
	// late) sounds none of the frames it passed before it was seen: a hub loaded with its capture played through gave all
	// its capture sounds at once. One seen as it begins (at its first frame, or its last played backwards) sounds them
	const Real top = (Real)max( 1, frameCount ) - 1.0f;
	if( !sameAnimation && ( backwards ? frame < top - JUST_BEGUN_FRAMES : frame > JUST_BEGUN_FRAMES ) )
	{
		m_lastAnimation = animation;
		m_lastBackwards = backwards;
		m_lastFrame = frame;
		return;
	}
	// (Tiberium Project 4/12: one played backwards passes its frames downward: SAGE's door closing on its opening's frames)
	const Real from = sameAnimation ? m_lastFrame : ( backwards ? top + 1.0f : -1.0f );
	const Bool wrapped = sameAnimation && ( backwards ? frame > m_lastFrame : frame < m_lastFrame );	// it looped
	for( size_t i = 0; i < data->m_animationSounds.size(); ++i )
	{
		const ConditionSoundClientUpdateModuleData::AnimationSound &entry = data->m_animationSounds[i];
		if( entry.animation != animation || flags.testForAny( entry.excluded ) || !flags.testForAll( entry.required ) )
			continue;
		for( size_t k = 0; k < entry.frames.size(); ++k )
		{
			const Real f = (Real)entry.frames[k];
			const Bool passed = backwards
				? ( wrapped ? ( f < from || f >= frame ) : ( f < from && f >= frame ) )
				: ( wrapped ? ( f > from || f <= frame ) : ( f > from && f <= frame ) );
			if( passed )
			{
				playAt( draw, entry.sound );
				break;	// one a frame is enough
			}
		}
	}
	m_lastAnimation = animation;
	m_lastBackwards = backwards;
	m_lastFrame = frame;
}

//-------------------------------------------------------------------------------------------------
void ConditionSoundClientUpdate::crc( Xfer *xfer )
{
	ClientUpdateModule::crc( xfer );
}

//-------------------------------------------------------------------------------------------------
// Xfer method
// Version Info:
// 1: Initial version (nothing of its own is saved: the sounds start again from the state loaded)
//-------------------------------------------------------------------------------------------------
void ConditionSoundClientUpdate::xfer( Xfer *xfer )
{
	XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );
	ClientUpdateModule::xfer( xfer );
}

//-------------------------------------------------------------------------------------------------
void ConditionSoundClientUpdate::loadPostProcess()
{
	ClientUpdateModule::loadPostProcess();
	stopAll();
}
