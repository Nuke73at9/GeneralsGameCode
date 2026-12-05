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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// FILE: Armor.h /////////////////////////////////////////////////////////////////////////////////
// Author: Steven Johnson, March 2002
// Desc:   Damage Multiplier Descriptions
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "Common/NameKeyGenerator.h"
#include "Common/STLTypedefs.h"
#include "GameLogic/Damage.h"

// FORWARD REFERENCES /////////////////////////////////////////////////////////////////////////////
class ArmorStore;

//-------------------------------------------------------------------------------------------------
/**
	An Armor encapsulates the a particular type of actual modifier to damage taken, in order
	to simulate different materials, and to help make game balance easier to adjust.
*/
//-------------------------------------------------------------------------------------------------
class Object;

// Tiberium Project @feature C&C4's weapon categories (its WeaponCategory), for its strong counters (CombatChain: a gun is
// strong against light armour, a laser against heavy): a weapon's CounterCategory, an armour's CounteredBy
extern const char *const TheWeaponCounterCategoryNames[];

//-------------------------------------------------------------------------------------------------
class ArmorTemplate
{
public:

	ArmorTemplate();

	void clear();

	/**
		This is the real "meat" of the class: given a damage type and amount, adjust the damage
		and return the amount that should be dealt.
	*/
	Real adjustDamage(DamageType t, Real damage) const;

	/// Tiberium Project @feature directional armour (SAGE 2's): the damage scalar for a hit from the
	/// source's side of the victim (front 1, else SideDamageScalar, from behind RearDamageScalar)
	Real directionalScalar(const Object *victim, const Object *source) const;

	static void parseArmorCoefficients( INI* ini, void *instance, void* /* store */, const void* userData );
	/// Tiberium Project @feature C&C4's Lethality: "LethalityArmor = TYPE low% medium% high% veryhigh%", the type's percent
	/// at each of the match's lethalities (AbramGameRules), in place of its Armor percent
	static void parseLethalityCoefficients( INI* ini, void *instance, void* /* store */, const void* userData );
	enum { LETHALITY_LEVELS = 4 };

	Real						m_sideDamageScalar;		///< Tiberium Project: hits from the sides
	Real						m_rearDamageScalar;		///< Tiberium Project: hits from behind
	UnsignedInt			m_counteredBy;				///< Tiberium Project: the weapon categories strong against it (CounteredBy: bits of TheWeaponCounterCategoryNames)
	UnsignedInt			m_resists;						///< Tiberium Project @feature (14.01) the weapon categories weak against it (Resists: C&C4's CombatChain WeakCounterArmor; the mismatch voice)

protected:

private:
	Real						m_damageCoefficient[DAMAGE_NUM_TYPES];	///< modifiers to damage
	Real						m_lethalityCoefficient[DAMAGE_NUM_TYPES][LETHALITY_LEVELS];	///< Tiberium Project: by lethality
	Bool						m_hasLethality[DAMAGE_NUM_TYPES];	///< Tiberium Project: the type has them
};

//-------------------------------------------------------------------------------------------------
class Armor
{
public:

	inline Armor(const ArmorTemplate* tmpl = nullptr) : m_template(tmpl)
	{
	}

	inline Real adjustDamage(DamageType t, Real damage) const
	{
		return m_template ? m_template->adjustDamage(t, damage) : damage;
	}

	/// Tiberium Project @feature directional armour
	inline Real directionalScalar(const Object *victim, const Object *source) const
	{
		return m_template ? m_template->directionalScalar(victim, source) : 1.0f;
	}

	inline void clear()
	{
		m_template = nullptr;
	}

	inline const ArmorTemplate *getTemplate() const { return m_template; }	///< Tiberium Project

private:
	const ArmorTemplate* m_template;		///< the kind of armor this is
};

//------------------------------------------------------------------------------------------------
/** Interface class for TheArmorStore, which is just a convenient place for us to
	* store each Armor we read from INI together in a list, with some access
	* methods for finding Armors */
//-------------------------------------------------------------------------------------------------
class ArmorStore : public SubsystemInterface
{

public:

	ArmorStore();
	virtual ~ArmorStore() override;

	virtual void init() override { }
	virtual void reset() override { }
	virtual void update() override { }

	const ArmorTemplate* findArmorTemplate(NameKeyType namekey) const;
	/**
		Find the Armor with the given name. If no such Armor exists, return null.
	*/
	const ArmorTemplate* findArmorTemplate(const AsciiString& name) const;
	const ArmorTemplate* findArmorTemplate(const char* name) const;

	inline Armor makeArmor(const ArmorTemplate *tmpl) const
	{
		return Armor(tmpl);	// my, that was easy
	}

	static void parseArmorDefinition(INI* ini);

private:

	typedef std::hash_map< NameKeyType, ArmorTemplate, rts::hash<NameKeyType>, rts::equal_to<NameKeyType>/**/> ArmorTemplateMap;
	ArmorTemplateMap m_armorTemplates;

};

// EXTERNALS //////////////////////////////////////////////////////////////////////////////////////
extern ArmorStore *TheArmorStore;
