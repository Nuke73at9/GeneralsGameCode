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

// FILE: AssembleStructureTrackerUpdate.cpp ///////////////////////////////////////////////////////
// Tiberium Project @feature (07.42) a structure that assembles itself (SAGE 2's AssembleStructureTrackerUpdate,
// read in C&C4's binary: its update 0x79EAB0, its start and end 0x77DA70)
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameLogic/Module/AssembleStructureTrackerUpdate.h"

#include "Common/NameKeyGenerator.h"
#include "Common/Xfer.h"
#include "GameClient/FXList.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/Module/AssembleStructureUpdate.h"
#include "GameLogic/Module/BodyModule.h"

//-------------------------------------------------------------------------------------------------
AssembleStructureTrackerUpdate::AssembleStructureTrackerUpdate( Thing *thing, const ModuleData* moduleData ) : UpdateModule( thing, moduleData )
{
	m_stage = STAGE_WAITING;
	m_elapsed = 0;
	m_nextFXFrame = 0;
	setWakeFrame( getObject(), UPDATE_SLEEP_NONE );
}

//-------------------------------------------------------------------------------------------------
AssembleStructureTrackerUpdate::~AssembleStructureTrackerUpdate()
{
}

//-------------------------------------------------------------------------------------------------
AssembleStructureTrackerUpdate *AssembleStructureTrackerUpdate::findAssembling( const Object *obj )
{
	if( obj == nullptr )
		return nullptr;
	static const NameKeyType key = NAMEKEY( "AssembleStructureTrackerUpdate" );
	AssembleStructureTrackerUpdate *tracker = (AssembleStructureTrackerUpdate *)obj->findUpdateModule( key );
	return tracker != nullptr && tracker->isAssembling() ? tracker : nullptr;
}

//-------------------------------------------------------------------------------------------------
/** made with its required status, it begins: its health as C&C4's body gives it when made so, its look, command
	* set and effect those of an assembly (C&C4's 0x77DA70 with 0) */
//-------------------------------------------------------------------------------------------------
void AssembleStructureTrackerUpdate::begin()
{
	const AssembleStructureTrackerUpdateModuleData *data = getAssembleStructureTrackerUpdateModuleData();
	Object *obj = getObject();
	m_stage = STAGE_ASSEMBLING;
	m_elapsed = 0;
	m_nextFXFrame = TheGameLogic->getFrame();

	BodyModuleInterface *body = obj->getBodyModule();
	if( body != nullptr && data->m_initialHealth >= 0.0f )
		body->internalChangeHealth( data->m_initialHealth - body->getHealth() );
	obj->setConstructionPercent( 0.0f );
	if( data->m_activeConditions.any() )
		obj->setModelConditionFlags( data->m_activeConditions );
	if( data->m_activeCommandSet.isNotEmpty() )
		obj->setCommandSetStringOverride( data->m_activeCommandSet );
}

//-------------------------------------------------------------------------------------------------
/** whole: its assembly's look and command set undone, complete as a dozer's building is (C&C4's 0x77DA70 with 1) */
//-------------------------------------------------------------------------------------------------
void AssembleStructureTrackerUpdate::finish()
{
	const AssembleStructureTrackerUpdateModuleData *data = getAssembleStructureTrackerUpdateModuleData();
	Object *obj = getObject();
	m_stage = STAGE_DONE;
	if( data->m_activeConditions.any() )
		obj->clearModelConditionFlags( data->m_activeConditions );
	if( data->m_activeCommandSet.isNotEmpty() )
		obj->setCommandSetStringOverride( AsciiString::TheEmptyString );
	AssembleStructureUpdate::completeStructure( TheGameLogic->findObjectByID( obj->getBuilderID() ), obj );
}

//-------------------------------------------------------------------------------------------------
/** as it is made: made with its required status, it begins (as C&C4's body takes its initial health when made so);
	* else it is whole as made (by a map or a script; a loaded one takes its saved state after) */
//-------------------------------------------------------------------------------------------------
void AssembleStructureTrackerUpdate::onObjectCreated()
{
	const AssembleStructureTrackerUpdateModuleData *data = getAssembleStructureTrackerUpdateModuleData();
	Object *obj = getObject();
	if( obj->getStatusBits().testForAll( data->m_requiredStatus ) )
	{
		begin();
		return;
	}
	m_stage = STAGE_DONE;
	setWakeFrame( obj, UPDATE_SLEEP_FOREVER );
}

//-------------------------------------------------------------------------------------------------
UpdateSleepTime AssembleStructureTrackerUpdate::update()
{
	const AssembleStructureTrackerUpdateModuleData *data = getAssembleStructureTrackerUpdateModuleData();
	Object *obj = getObject();

	if( m_stage != STAGE_ASSEMBLING || obj->isEffectivelyDead() )
		return UPDATE_SLEEP_FOREVER;

	// its look while it assembles (its drawable may come after it is made, or anew after a load)
	if( data->m_activeConditions.any() )
		obj->setModelConditionFlags( data->m_activeConditions );

	// C&C4's: its frames at least one; done once they have passed
	const UnsignedInt frames = data->m_duration > 0 ? data->m_duration : 1;
	if( m_elapsed >= frames )
	{
		finish();
		return UPDATE_SLEEP_FOREVER;
	}

	// a frame's share of its health (a heal: it stops at its most; what it has lost meanwhile stays lost)
	const Real amount = data->m_healthMultiplier / INT_TO_REAL( frames );
	BodyModuleInterface *body = obj->getBodyModule();
	if( body != nullptr && amount > 0.0f && body->getHealth() < body->getMaxHealth() )
	{
		const Real room = body->getMaxHealth() - body->getHealth();
		body->internalChangeHealth( amount < room ? amount : room );
	}
	++m_elapsed;
	obj->setConstructionPercent( INT_TO_REAL( m_elapsed ) * 100.0f / INT_TO_REAL( frames ) );

	const UnsignedInt now = TheGameLogic->getFrame();
	if( data->m_activeFX != nullptr && now >= m_nextFXFrame )
	{
		FXList::doFXObj( data->m_activeFX, obj );
		m_nextFXFrame = now + ( data->m_activeFXInterval > 0 ? data->m_activeFXInterval : 1 );
	}
	return UPDATE_SLEEP_NONE;
}

//-------------------------------------------------------------------------------------------------
void AssembleStructureTrackerUpdate::crc( Xfer *xfer )
{
	UpdateModule::crc( xfer );
}

//-------------------------------------------------------------------------------------------------
// Xfer method
// Version Info:
// 1: Initial version
//-------------------------------------------------------------------------------------------------
void AssembleStructureTrackerUpdate::xfer( Xfer *xfer )
{
	XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );

	UpdateModule::xfer( xfer );

	Int stage = (Int)m_stage;
	xfer->xferInt( &stage );
	m_stage = (Stage)stage;
	xfer->xferUnsignedInt( &m_elapsed );
	xfer->xferUnsignedInt( &m_nextFXFrame );
}

//-------------------------------------------------------------------------------------------------
void AssembleStructureTrackerUpdate::loadPostProcess()
{
	UpdateModule::loadPostProcess();
}
