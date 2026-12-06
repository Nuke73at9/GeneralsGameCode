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

// FILE: ReloadAmmoSpecialPower.cpp /////////////////////////////////////////////////////////////
// Tiberium Project @feature SAGE 2's manual reload (see ReloadAmmoSpecialPower.h)
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/Xfer.h"
#include "GameLogic/Object.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/Module/ReloadAmmoSpecialPower.h"

//-------------------------------------------------------------------------------------------------
ReloadAmmoSpecialPower::ReloadAmmoSpecialPower( Thing *thing, const ModuleData* moduleData ) : SpecialPowerModule( thing, moduleData )
{
}

//-------------------------------------------------------------------------------------------------
ReloadAmmoSpecialPower::~ReloadAmmoSpecialPower()
{
}

//-------------------------------------------------------------------------------------------------
void ReloadAmmoSpecialPower::doSpecialPower( UnsignedInt commandOptions )
{
	Object *obj = getObject();
	if( obj->isDisabled() || !isReady() )
		return;
	SpecialPowerModule::doSpecialPower( commandOptions );
	// Tiberium Project @bugfix (12.02) over SAGE's WeaponReloadTime (C&C4's 1 s), the TriggeringWeapon alone if named; at
	// once without either, as before
	const ReloadAmmoSpecialPowerModuleData *data = getReloadAmmoSpecialPowerModuleData();
	if( data->m_weaponReloadTime == 0 && data->m_triggeringWeapon.isEmpty() )
	{
		obj->reloadAllAmmo( TRUE );
		return;
	}
	for( Int slot = PRIMARY_WEAPON; slot < WEAPONSLOT_COUNT; ++slot )
	{
		Weapon *weapon = obj->getWeaponInWeaponSlot( (WeaponSlotType)slot );
		if( reloads( weapon ) )
			weapon->reloadIn( obj, data->m_weaponReloadTime );
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (12.02) the weapons the power reloads: its TriggeringWeapon, else any with a clip
Bool ReloadAmmoSpecialPower::reloads( const Weapon *weapon ) const
{
	if( weapon == nullptr || weapon->getClipSize() <= 0 )
		return FALSE;
	const AsciiString &only = getReloadAmmoSpecialPowerModuleData()->m_triggeringWeapon;
	return only.isEmpty() || weapon->getName() == only;
}

//-------------------------------------------------------------------------------------------------
void ReloadAmmoSpecialPowerModuleData::buildFieldParse( MultiIniFieldParse& p )
{
	SpecialPowerModuleData::buildFieldParse( p );
	static const FieldParse dataFieldParse[] =
	{
		{ "WeaponReloadTime",	INI::parseDurationUnsignedInt,	nullptr, offsetof( ReloadAmmoSpecialPowerModuleData, m_weaponReloadTime ) },
		{ "TriggeringWeapon",	INI::parseAsciiString,					nullptr, offsetof( ReloadAmmoSpecialPowerModuleData, m_triggeringWeapon ) },
		{ nullptr, nullptr, nullptr, 0 }
	};
	p.add( dataFieldParse );
}

//-------------------------------------------------------------------------------------------------
void ReloadAmmoSpecialPower::crc( Xfer *xfer )
{
	SpecialPowerModule::crc( xfer );
}

//-------------------------------------------------------------------------------------------------
// Xfer method
// Version Info:
// 1: Initial version
//-------------------------------------------------------------------------------------------------
void ReloadAmmoSpecialPower::xfer( Xfer *xfer )
{
	XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );
	SpecialPowerModule::xfer( xfer );
}

//-------------------------------------------------------------------------------------------------
void ReloadAmmoSpecialPower::loadPostProcess()
{
	SpecialPowerModule::loadPostProcess();
}
