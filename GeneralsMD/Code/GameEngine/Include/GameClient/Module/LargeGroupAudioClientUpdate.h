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

// FILE: LargeGroupAudioClientUpdate.h ////////////////////////////////////////////////////////////
// Tiberium Project @feature (08.25) a unit's part in the group sounds (C&C4's LargeGroupAudioClientUpdate, Kane's
// Wrath's LargeGroupAudioUpdate): the keys it is heard under, and how much it counts in its group.
//
//   ClientUpdate = LargeGroupAudioClientUpdate ModuleTag_LGA
//     Key = GDI_RifleSoldier                 ; one or more; a LargeGroupAudioMap's Sound names the sound for them
//     UnitWeight = 1                          ; what it counts for in its group's size
//   End
//
// (SAGE's FramesBetweenUpdatesMin and FramesBetweenUpdatesVariation are read and not used: the group sounds' pass
// takes every such unit as it is, on its own clock.) Client only.
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Common/ClientUpdateModule.h"
#include "GameClient/Drawable.h"

#include <vector>

//-------------------------------------------------------------------------------------------------
class LargeGroupAudioClientUpdateModuleData : public ClientUpdateModuleData
{
public:
	std::vector<AsciiString> m_keys;
	UnsignedInt m_unitWeight;
	UnsignedInt m_framesBetweenUpdatesMin;					///< SAGE's, read and not used
	UnsignedInt m_framesBetweenUpdatesVariation;		///< SAGE's, read and not used

	LargeGroupAudioClientUpdateModuleData();
	static void buildFieldParse( MultiIniFieldParse& p );
	static void parseKey( INI *ini, void *instance, void *store, const void *userData );
};

//-------------------------------------------------------------------------------------------------
class LargeGroupAudioClientUpdate : public ClientUpdateModule
{
	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( LargeGroupAudioClientUpdate, "LargeGroupAudioClientUpdate" )
	MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA( LargeGroupAudioClientUpdate, LargeGroupAudioClientUpdateModuleData );

public:
	LargeGroupAudioClientUpdate( Thing *thing, const ModuleData* moduleData );
	// virtual destructor prototype provided by memory pool declaration

	virtual void clientUpdate() override;

protected:
	DrawableID m_registeredID;		///< INVALID_DRAWABLE_ID until it is one of the group sounds' units
};
