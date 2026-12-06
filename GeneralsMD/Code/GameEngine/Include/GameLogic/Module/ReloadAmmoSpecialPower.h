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

// FILE: ReloadAmmoSpecialPower.h ///////////////////////////////////////////////////////////////
// Tiberium Project @feature SAGE 2's ReloadSpecialPower: a button that reloads the unit's weapons at
// once (C&C4's manual reload), e.g.
//
//   Behavior = ReloadAmmoSpecialPower ModuleTag_Reload
//     SpecialPowerTemplate = C4SP_SpecialPower_GDIManualReload
//     WeaponReloadTime = 1000
//   End
//
// Tiberium Project @bugfix (12.02) SAGE's WeaponReloadTime: the clip reloaded over that time in place of its
// ClipReloadTime, not at once (C&C4's eight manual reloads all give 1 s); TriggeringWeapon: that weapon only.
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "GameLogic/Module/SpecialPowerModule.h"

class Weapon;

//-------------------------------------------------------------------------------------------------
class ReloadAmmoSpecialPowerModuleData : public SpecialPowerModuleData
{
public:
	UnsignedInt m_weaponReloadTime;		///< Tiberium Project: the clip reloaded over this (SAGE's WeaponReloadTime; 0: at once)
	AsciiString m_triggeringWeapon;		///< Tiberium Project: only this weapon reloaded (SAGE's TriggeringWeapon; empty: all)

	ReloadAmmoSpecialPowerModuleData() : m_weaponReloadTime( 0 ) {}
	static void buildFieldParse( MultiIniFieldParse& p );
};

//-------------------------------------------------------------------------------------------------
class ReloadAmmoSpecialPower : public SpecialPowerModule
{

	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( ReloadAmmoSpecialPower, "ReloadAmmoSpecialPower" )
	MAKE_STANDARD_MODULE_MACRO_WITH_MODULE_DATA( ReloadAmmoSpecialPower, ReloadAmmoSpecialPowerModuleData )

public:

	ReloadAmmoSpecialPower( Thing *thing, const ModuleData* moduleData );
	// virtual destructor prototype defined by MemoryPoolObject

	virtual void doSpecialPower( UnsignedInt commandOptions ) override;

	/// Tiberium Project @feature (12.02) whether the power reloads that weapon (its TriggeringWeapon, else any with a clip),
	/// and over how many frames (0: at once): what the skirmish AI's MANUAL_RELOAD goes by
	Bool reloads( const Weapon *weapon ) const;
	UnsignedInt getWeaponReloadTime() const { return getReloadAmmoSpecialPowerModuleData()->m_weaponReloadTime; }
};
