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

// FILE: PlayerTemplate.h ////////////////////////////////////////////////////////////
//-----------------------------------------------------------------------------
//
//                       Westwood Studios Pacific.
//
//                       Confidential Information
//                Copyright (C) 2001 - All Rights Reserved
//
//-----------------------------------------------------------------------------
//
// Project:    RTS3
//
// File name:  PlayerTemplate.h
//
// Created:    Steven Johnson, October 2001
//
// Desc:			 @todo
//
//-----------------------------------------------------------------------------

#pragma once

#include "Common/SubsystemInterface.h"
#include "Common/GameMemory.h"
#include "Common/Debug.h"
#include "Common/Handicap.h"
#include "Common/Money.h"
#include "Common/Science.h"
#include "Common/AsciiString.h"
#include "Common/UnicodeString.h"
#include "Common/NameKeyGenerator.h"
#include "Common/STLTypedefs.h"


// ----------------------------------------------------------------------------------------------

class INI;
struct FieldParse;
class Image;

// ----------------------------------------------------------------------------------------------

#define MAX_MP_STARTING_UNITS 10
#define MAX_START_ARRIVALS 4		///< Tiberium Project: the most StartArrival choices
#define MAX_TEAM_COMMAND_POINT_ROWS 16	///< Tiberium Project: the most TeamCommandPoints rows (one a team size)

// ----------------------------------------------------------------------------------------------
class PlayerTemplate
{

public:

	PlayerTemplate();

	void setNameKey(NameKeyType namekey) { m_nameKey = namekey; }

	NameKeyType getNameKey() const { DEBUG_ASSERTCRASH(m_nameKey != NAMEKEY_INVALID, ("bad namekey")); return m_nameKey; }
	AsciiString getName() const { return KEYNAME(m_nameKey); }

	UnicodeString getDisplayName() const { return m_displayName; }

	AsciiString getSide() const { return m_side; }
	AsciiString getBaseSide() const  { return m_baseSide; }

	/// return the tech tree for the player.
	const Handicap *getHandicap() const { return &m_handicap; }

	/// return the money for the player.
	const Money *getMoney() const { return &m_money; }

	const RGBColor* getPreferredColor() const { return &m_preferredColor; }

	AsciiString getStartingBuilding() const { return m_startingBuilding; }
	AsciiString getStartingUnit( Int i ) const;

	const ProductionChangeMap& getProductionCostChanges() const { return m_productionCostChanges; }
	const ProductionChangeMap& getProductionTimeChanges() const { return m_productionTimeChanges; }
	const ProductionVeterancyMap& getProductionVeterancyLevels() const { return m_productionVeterancyLevels; }
	Bool isObserver() const { return m_observer; }
	Bool isPlayableSide() const { return m_playableSide; }

	AsciiString getScoreScreen () const { return m_scoreScreenImage;	}
	AsciiString getLoadScreen () const { return m_loadScreenImage;	}
	AsciiString getBeaconTemplate() const { return m_beaconTemplate; }

	const Image *getHeadWaterMarkImage() const;
	const Image *getFlagWaterMarkImage() const;
	const Image *getEnabledImage() const;
	//const Image *getDisabledImage() const;
	//const Image *getHiliteImage() const;
	//const Image *getPushedImage() const;
	const Image *getSideIconImage() const;
	const Image *getGeneralImage() const;
	const AsciiString getTooltip() const { return m_tooltip; }
	const AsciiString getGeneralFeatures() const { return m_strGeneralFeatures; }

	AsciiString getMedallionNormal() const { return m_strMedallionNormal; }
	AsciiString getMedallionHilite() const { return m_strMedallionHilite; }
	AsciiString getMedallionSelected() const { return m_strMedallionSelected; }

	const ScienceVec& getIntrinsicSciences() const { return m_intrinsicSciences; }
	Int getIntrinsicSciencePurchasePoints() const { return m_intrinsicSPP; }
	AsciiString getPurchaseScienceCommandSetRank1() const {return m_purchaseScienceCommandSetRank1;	}
	AsciiString getPurchaseScienceCommandSetRank3() const {return m_purchaseScienceCommandSetRank3;	}
	AsciiString getPurchaseScienceCommandSetRank8() const {return m_purchaseScienceCommandSetRank8;	}

	AsciiString getSpecialPowerShortcutCommandSet() const {return m_specialPowerShortcutCommandSet;	}
	AsciiString getSpecialPowerShortcutWinName() const {return m_specialPowerShortcutWinName;	}
	Int getSpecialPowerShortcutButtonCount() const {return m_specialPowerShortcutButtonCount;	}

	AsciiString getLoadScreenMusic() const {return m_loadScreenMusic;	}
	AsciiString getScoreScreenMusic() const { return m_scoreScreenMusic; }

  Bool isOldFaction() const { return m_oldFaction; }
	/// Tiberium Project @feature whether a rank-up gives General's Points (No: the Tiberium factions, whose powers come from their buildings and the Support Crawler)
	Bool hasGeneralsPoints() const { return m_generalsPoints; }
	/// Tiberium Project @feature C&C4's match start (TiberiumStart): what such a player picks from to land at the start,
	/// in place of its start building and units, and how long after losing it another may be called (frames; 0: never)
	Int getStartArrivalCount() const { return m_startArrivalCount; }
	AsciiString getStartArrival( Int i ) const { return ( i >= 0 && i < m_startArrivalCount ) ? m_startArrivals[i] : AsciiString::TheEmptyString; }
	UnsignedInt getStartRedeployTime() const { return m_startRedeployTime; }
	Bool hasStartArrivalUnits() const { return m_startArrivalUnits; }	///< its StartingUnits come out beside the start's pick
	/// Tiberium Project @feature a general's power to call one of these (C&C4's Crawlers) as the start's are called, once
	/// the player has CrawlerPowerUpgrade (the Tiberium factions' Tier IV); another CrawlerPowerWait after it is lost
	Int getCrawlerPowerCount() const { return m_crawlerPowerCount; }
	AsciiString getCrawlerPower( Int i ) const { return ( i >= 0 && i < m_crawlerPowerCount ) ? m_crawlerPowers[i] : AsciiString::TheEmptyString; }
	const AsciiString& getCrawlerPowerUpgrade() const { return m_crawlerPowerUpgrade; }
	UnsignedInt getCrawlerPowerWait() const { return m_crawlerPowerWait; }
	/// Tiberium Project @feature its Tier V: with the Crawler power and at least this many control nodes held (C&C4's goal
	/// structures, TiberiumZoneNodeUpdate), one of each of its Crawlers at once, each with its own wait (0: never)
	Int getCrawlerPowerNodes() const { return m_crawlerPowerNodes; }
	/// Tiberium Project @feature C&C4's command points (its game modes' TeamSizeSetting): a team's total by how many of its
	/// players count them at the start, one row a team size from one player up; a larger team takes the last row's
	/// total. Each such player's cap is its team's total shared out among them. None: no cap.
	Int getTeamCommandPointRows() const { return m_teamCommandPointCount; }
	Int getTeamCommandPoints( Int playersOnTeam ) const;
	/// Tiberium Project @feature the radar from the start, with no structure that gives it (RadarAlwaysOn: C&C4's minimap,
	/// which no object of C&C4 gives); one disabled or jammed is still off
	Bool isRadarAlwaysOn() const { return m_radarAlwaysOn; }

	static const FieldParse* getFieldParse();


protected:

	// for parsing from INI
	static void parseStartMoney( INI* ini, void *instance, void *store, const void* /*userData*/ );
	static void parseProductionCostChange( INI* ini, void *instance, void *store, const void* /*userData*/ );
	static void parseProductionTimeChange( INI* ini, void *instance, void *store, const void* /*userData*/ );
	static void parseProductionVeterancyLevel( INI* ini, void *instance, void *store, const void* /*userData*/ );
	static void parseStartArrival( INI* ini, void *instance, void *store, const void* /*userData*/ );	///< Tiberium Project
	static void parseCrawlerPower( INI* ini, void *instance, void *store, const void* /*userData*/ );	///< Tiberium Project
	static void parseTeamCommandPoints( INI* ini, void *instance, void *store, const void* /*userData*/ );	///< Tiberium Project

private:

	NameKeyType			m_nameKey;
	UnicodeString		m_displayName;
	AsciiString			m_side, m_baseSide;
	Handicap				m_handicap;						///< initial baseline for Player capabilities
	Money						m_money;							///< starting credits, if any
	RGBColor				m_preferredColor;			///< our preferred starting color
	AsciiString			m_startingBuilding;		///< template name of our multiplayer start building (con yard, i'd expect)
	AsciiString			m_startingUnits[MAX_MP_STARTING_UNITS];		///< template names of our multiplayer start units
	ProductionChangeMap			m_productionCostChanges;
	ProductionChangeMap			m_productionTimeChanges;
	ProductionVeterancyMap	m_productionVeterancyLevels;
	ScienceVec				m_intrinsicSciences;	///< sciences that this Player will always know
	AsciiString				m_purchaseScienceCommandSetRank1;		///< the command set we'll use when we want to purchase sciences
	AsciiString				m_purchaseScienceCommandSetRank3;		///< the command set we'll use when we want to purchase sciences
	AsciiString				m_purchaseScienceCommandSetRank8;		///< the command set we'll use when we want to purchase sciences

	AsciiString				m_specialPowerShortcutCommandSet;		///< the command set we'll use when we want to show the shortcut to the special powers
	AsciiString				m_specialPowerShortcutWinName;			///< The name of the window we'll be using for the shortcut bar
	Int								m_specialPowerShortcutButtonCount;	///< The number of buttons located on the shortcut bar
	AsciiString				m_loadScreenMusic;									///< the load screen music we want to play
	AsciiString				m_scoreScreenMusic;									///< the score screen music we want to play
	AsciiString				m_tooltip;								///< The tooltip describing this player template
	Bool							m_observer;
	Bool							m_playableSide;
  Bool              m_oldFaction;                       ///< Faction existed in the original Generals
	Bool							m_generalsPoints;										///< Tiberium Project: rank-ups give General's Points
	AsciiString				m_startArrivals[MAX_START_ARRIVALS];	///< Tiberium Project: C&C4's start, the classes to pick from
	Int								m_startArrivalCount;
	UnsignedInt				m_startRedeployTime;								///< Tiberium Project: frames from a loss to the next (0: none)
	Bool							m_startArrivalUnits;								///< Tiberium Project: the StartingUnits come with the start's pick
	AsciiString				m_crawlerPowers[MAX_START_ARRIVALS];	///< Tiberium Project: the Crawler power's classes
	Int								m_crawlerPowerCount;
	AsciiString				m_crawlerPowerUpgrade;							///< Tiberium Project: the upgrade that gives the power
	UnsignedInt				m_crawlerPowerWait;									///< Tiberium Project: frames from a loss to the next
	Int								m_crawlerPowerNodes;								///< Tiberium Project: the nodes held for its Tier V (0: none)
	Int								m_teamCommandPoints[MAX_TEAM_COMMAND_POINT_ROWS];	///< Tiberium Project: a team's command points by its size
	Int								m_teamCommandPointCount;							///< Tiberium Project: rows given (0: no command points)
	Bool							m_radarAlwaysOn;										///< Tiberium Project: the radar with no structure for it

	Int								m_intrinsicSPP;

	AsciiString			m_scoreScreenImage;			///< Image that will be shown on the score screen
	AsciiString			m_loadScreenImage;

	AsciiString			m_headWaterMark;				///< Image that will be the background on the observer control bar
	AsciiString			m_flagWaterMark;				///< Imabe that will be the background on the observer control bar
	AsciiString			m_enabledImage;					///< enable button image
	//AsciiString			m_disabledImage;				///< disabled button image
	//AsciiString			m_hiliteImage;					///< hilite button image
	//AsciiString			m_pushedImage;					///< pushed button image
	AsciiString			m_sideIconImage;				///< The little icon we show on game info screens for the sides
	AsciiString			m_generalImage;				///< The icon overlayed on the rank image in My Persona

	AsciiString			m_beaconTemplate;				///< ThingTemplate name for beacons

	AsciiString m_strGeneralFeatures;		///< used in loadscreens
	AsciiString m_strMedallionNormal;
	AsciiString m_strMedallionHilite;
	AsciiString m_strMedallionSelected;
};

// ----------------------------------------------------------------------------------------------
/**
	This is a singleton class that maintains the list of PlayerTemplates.
*/
class PlayerTemplateStore : public SubsystemInterface
{
public:

	PlayerTemplateStore();
	virtual ~PlayerTemplateStore() override;

	virtual void init() override;
	virtual void reset() override;
	virtual void update() override;

	static void parsePlayerTemplateDefinition( INI* ini );

	const PlayerTemplate* getNthPlayerTemplate(Int i) const;
	const PlayerTemplate* findPlayerTemplate(NameKeyType namekey) const;
	Int getPlayerTemplateCount() const { return m_playerTemplates.size(); }
	Int getTemplateNumByName(AsciiString name) const;

	// This function will fill outStringList with all the sides found in all the templates
	void getAllSideStrings(AsciiStringList *outStringList);

private:

	typedef std::vector<PlayerTemplate> PlayerTemplateVector;

	PlayerTemplateVector m_playerTemplates;
};

// ----------------------------------------------------------------------------------------------
extern PlayerTemplateStore *ThePlayerTemplateStore;	///< singleton instance of PlayerTemplateStore
