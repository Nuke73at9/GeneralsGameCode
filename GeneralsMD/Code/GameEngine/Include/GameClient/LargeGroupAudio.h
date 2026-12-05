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

// FILE: LargeGroupAudio.h ////////////////////////////////////////////////////////////////////////
// Tiberium Project @feature (08.25) SAGE's large group audio (Kane's Wrath's LargeGroupAudioUpdate, C&C4's
// LargeGroupAudioClientUpdate): a looping sound for a group of units, crowd chatter that grows with the group, not a
// sound a unit. Units name keys (LargeGroupAudioClientUpdate); a map names, for its keys, the sound and when it plays:
//
//   LargeGroupAudioMap Infantry_GroupSmall_MoveLoop
//     RequiredModelConditions = MOVING        ; a unit counts while its drawable has all of these
//     ExcludedModelConditions = DYING ATTACKING ; and none of these
//     RequiredStatus = ...                    ; the same for its object's status
//     ExcludedStatus = ...
//     Size = 400                              ; a cell's side, world units
//     StartThreshold = 4                      ; a group of this many (by the units' weights) starts its sound
//     StopThreshold = 3                       ; under this many it gives the sound up
//     HandOffModeTime = 1000                  ; ms a sound given up waits for a group near to take it on
//     MaximumAudioSpeed = 100                 ; world units a second the sound moves after its group (0: at once)
//     IgnoreStealthedUnits = Yes              ; a unit hidden by its stealth does not count
//     Sound = Infantry_GroupSmall_MoveLoop LargeGroupAudioKey_Infantry   ; the sound for the units of these keys
//   End
//
// As C&C4 groups them (read in its binary): each sound's units are counted in cells of Size, in four grids set half a
// cell apart, so a group across a cell's edge is whole in one of them; a cell is a group where no cell overlapping it
// counts more; the largest groups start their sounds first, none where a cell overlapping it plays; a group under
// StopThreshold, or outdone by a cell overlapping it, hands its playing sound on to the best of those cells, so the
// sound plays on as the group moves. Units count only where the player sees them (the shroud, stealth). Client only:
// nothing here reaches the logic.
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Common/AsciiString.h"
#include "Common/GameAudio.h"
#include "Common/ModelState.h"
#include "Common/ObjectStatusTypes.h"
#include "Common/SubsystemInterface.h"
#include "GameClient/Drawable.h"

#include <map>
#include <vector>

class INI;
struct AudioEventInfo;
struct FieldParse;

//-------------------------------------------------------------------------------------------------
class LargeGroupAudio : public SubsystemInterface
{
public:
	struct SoundKeys
	{
		AsciiString sound;
		std::vector<AsciiString> keys;
	};

	struct MapDef
	{
		AsciiString name;
		ModelConditionFlags requiredConditions;
		ModelConditionFlags excludedConditions;
		ObjectStatusMaskType requiredStatus;
		ObjectStatusMaskType excludedStatus;
		Real size;
		UnsignedInt startThreshold;
		UnsignedInt stopThreshold;
		UnsignedInt handOffTime;				///< ms
		Real maximumAudioSpeed;					///< world units a second; 0: the sound goes to its group at once
		Bool ignoreStealthedUnits;
		std::vector<SoundKeys> sounds;

		MapDef();
		static const FieldParse *getFieldParse();
		static void parseSound( INI *ini, void *instance, void *store, const void *userData );
	};

	LargeGroupAudio();
	virtual ~LargeGroupAudio() override;

	virtual void init() override;
	virtual void reset() override;
	virtual void update() override;

	/// the map of that name, made if new (a later definition takes the earlier's place)
	MapDef *getMapToParse( const AsciiString &name );

	void addMember( DrawableID id, const std::vector<AsciiString> *keys, UnsignedInt weight );
	void removeMember( DrawableID id );

	/// the harness's view: one line a playing sound
	void describe( std::vector<AsciiString> &lines ) const;
	void countDefinitions( Int &maps, Int &sounds ) const;	///< (the test: the group sounds the INI gave)
	/// (the test: its cost) the units it follows, and its passes' times in microseconds since the last reset
	void describeCost( Int &units, Int &passes, Real &lastMicros, Real &meanMicros, Real &mostMicros ) const;

private:
	struct Member
	{
		const std::vector<AsciiString> *keys;	///< the module data's (lives as long as the template)
		UnsignedInt weight;
	};

	/// a cell of one of the four grids: (grid, x, y), x and y in cells of that grid
	struct CellKey
	{
		Int grid, x, y;
		bool operator<( const CellKey &o ) const { return grid != o.grid ? grid < o.grid : ( x != o.x ? x < o.x : y < o.y ); }
		bool operator==( const CellKey &o ) const { return grid == o.grid && x == o.x && y == o.y; }
	};

	struct Cell
	{
		UnsignedInt count;
		Real sumX, sumY, sumZ;
		Cell() : count( 0 ), sumX( 0 ), sumY( 0 ), sumZ( 0 ) {}
	};
	typedef std::map<CellKey, Cell> CellMap;

	struct Playing
	{
		Int map;								///< in m_maps
		Int sound;							///< in its map's sounds
		CellKey cell;
		AudioHandle handle;
		Coord3D position;
		UnsignedInt orphanedFrame;			///< the logic frame its group gave it up (0: it has one)
		Bool orphaned;
	};

	static Bool overlaps( const CellKey &a, const CellKey &b );
	static void overlappingCells( const CellKey &c, std::vector<CellKey> &out );
	Bool counts( Drawable *draw, const MapDef &map ) const;
	void countCells( Int mapIndex, Int soundIndex, CellMap &cells ) const;
	Bool isBlocked( Int mapIndex, Int soundIndex, const CellKey &cell, const Playing *except ) const;
	static Bool centroid( const CellMap &cells, const CellKey &key, Coord3D &out );
	Int playingCount( const AsciiString &sound ) const;
	static Bool canStartAt( const AudioEventInfo *info, const Coord3D &pos );
	Int soundLimit( const AsciiString &sound ) const;
	void stopAll();

	std::vector<MapDef *> m_maps;
	std::map<DrawableID, Member> m_members;
	std::vector<Playing> m_playing;
	UnsignedInt m_lastFrame;					///< the logic frame of the last pass
	Bool m_haveLastFrame;
	Int m_passes;											///< (its cost, for the test) passes since the last reset, and their times
	Real m_lastPassMicros;
	Real m_sumPassMicros;
	Real m_mostPassMicros;
};

extern LargeGroupAudio *TheLargeGroupAudio;
