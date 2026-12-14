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

// FILE: AssembleStructureTrackerUpdate.h /////////////////////////////////////////////////////////
// Tiberium Project @feature (07.42) SAGE 2's AssembleStructureTrackerUpdate (C&C4's outposts, read in C&C4's
// binary): a structure made with RequiredStatus (C&C4's ObjectStatusRequiredOnCreate, its UNDER_CONSTRUCTION)
// assembles itself over Duration, healed HealthMultiplier over it a frame at a time (from InitialHealth, the
// body's own when made so), its look, command set and effect those of an assembly meanwhile; then it is complete,
// as a dozer's building is. Its builder is free once it has placed it (C&C4's NewObjectAssemblyTime 0 s).
//
//   Behavior = AssembleStructureTrackerUpdate ModuleTag_Assembly
//     Duration             = 10000
//     HealthMultiplier     = 801
//     InitialHealth        = 0.27
//     RequiredStatus       = UNDER_CONSTRUCTION
//     ActiveModelCondition = PARTIALLY_CONSTRUCTED
//     ActiveCommandSet     = C4_GDIStructureABeingAssembledCommandSet
//     ActiveFX             = C4FX_GDI_Build_Outpost
//     ActiveFXInterval     = 750
//   End
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Common/INI.h"
#include "Common/ModelState.h"
#include "GameLogic/Module/UpdateModule.h"

class FXList;

//-------------------------------------------------------------------------------------------------
class AssembleStructureTrackerUpdateModuleData : public UpdateModuleData
{
public:
	UnsignedInt m_duration;					///< frames it assembles over
	Real m_healthMultiplier;				///< health it is healed over them (C&C4's default 100)
	Real m_initialHealth;						///< health it starts at when made so (below 0: as made)
	ObjectStatusMaskType m_requiredStatus;	///< made with these, it assembles; else it is whole as made
	ModelConditionFlags m_activeConditions;	///< its look while it assembles
	AsciiString m_activeCommandSet;	///< its command set while it assembles (none: its own)
	const FXList *m_activeFX;				///< played as it begins and every ActiveFXInterval while it assembles
	UnsignedInt m_activeFXInterval;

	AssembleStructureTrackerUpdateModuleData()
	{
		m_duration = LOGICFRAMES_PER_SECOND * 10;
		m_healthMultiplier = 100.0f;
		m_initialHealth = -1.0f;
		m_activeFX = nullptr;
		m_activeFXInterval = LOGICFRAMES_PER_SECOND * 5;
	}

	static void buildFieldParse( MultiIniFieldParse& p )
	{
		UpdateModuleData::buildFieldParse( p );
		static const FieldParse dataFieldParse[] =
		{
			{ "Duration",							INI::parseDurationUnsignedInt,		nullptr, offsetof( AssembleStructureTrackerUpdateModuleData, m_duration ) },
			{ "HealthMultiplier",			INI::parseReal,										nullptr, offsetof( AssembleStructureTrackerUpdateModuleData, m_healthMultiplier ) },
			{ "InitialHealth",				INI::parseReal,										nullptr, offsetof( AssembleStructureTrackerUpdateModuleData, m_initialHealth ) },
			{ "RequiredStatus",				ObjectStatusMaskType::parseFromINI,	nullptr, offsetof( AssembleStructureTrackerUpdateModuleData, m_requiredStatus ) },
			{ "ActiveModelCondition",	ModelConditionFlags::parseFromINI,	nullptr, offsetof( AssembleStructureTrackerUpdateModuleData, m_activeConditions ) },
			{ "ActiveCommandSet",			INI::parseAsciiString,						nullptr, offsetof( AssembleStructureTrackerUpdateModuleData, m_activeCommandSet ) },
			{ "ActiveFX",							INI::parseFXList,									nullptr, offsetof( AssembleStructureTrackerUpdateModuleData, m_activeFX ) },
			{ "ActiveFXInterval",			INI::parseDurationUnsignedInt,		nullptr, offsetof( AssembleStructureTrackerUpdateModuleData, m_activeFXInterval ) },
			{ nullptr, nullptr, nullptr, 0 }
		};
		p.add( dataFieldParse );
	}
};

//-------------------------------------------------------------------------------------------------
class AssembleStructureTrackerUpdate : public UpdateModule
{

	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( AssembleStructureTrackerUpdate, "AssembleStructureTrackerUpdate" )
	MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA( AssembleStructureTrackerUpdate, AssembleStructureTrackerUpdateModuleData )

public:

	AssembleStructureTrackerUpdate( Thing *thing, const ModuleData* moduleData );
	// virtual destructor prototype provided by memory pool declaration

	virtual void onObjectCreated() override;
	virtual UpdateSleepTime update() override;

	/// the structure assembles itself (or will, made so): no builder stands by it or resumes it
	Bool isAssembling() const { return m_stage != STAGE_DONE; }

	/// the tracker of this object that assembles it, if any
	static AssembleStructureTrackerUpdate *findAssembling( const Object *obj );

private:

	enum Stage CPP_11(: Int)
	{
		STAGE_WAITING = 0,	///< not yet made (onObjectCreated decides)
		STAGE_ASSEMBLING,		///< assembling itself
		STAGE_DONE,					///< whole (or never assembled)
	};

	void begin();
	void finish();

	Stage m_stage;
	UnsignedInt m_elapsed;		///< frames assembled
	UnsignedInt m_nextFXFrame;

};
