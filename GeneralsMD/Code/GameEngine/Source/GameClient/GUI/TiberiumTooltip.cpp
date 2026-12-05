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

// FILE: TiberiumTooltip.cpp //////////////////////////////////////////////////////////////////////
// Tiberium Project @feature (11.25) tooltips that say why (see TiberiumTooltip.h)
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/TiberiumTooltip.h"

#include "Common/BuildAssistant.h"
#include "Common/Energy.h"
#include "Common/GlobalData.h"
#include "Common/Money.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/ProductionPrerequisite.h"
#include "Common/Science.h"
#include "Common/SpecialPower.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameClient/Color.h"
#include "GameClient/ControlBar.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameFont.h"
#include "GameClient/TiberiumHUD.h"	// Tiberium Project @tweak (11.29) the interface's size
#include "GameClient/GameText.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/WeaponStatus.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/BaseConstructionUpdate.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/DozerAIUpdate.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Module/SpecialAbilityUpdate.h"
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameLogic/Module/SpecialPowerUpdateModule.h"

#include <stdio.h>
#include <string.h>
#include <string>

namespace
{
	// C&C4's tooltip (the 18 Nov recording): the name white, its headings yellow, its text a light grey; the reasons in a
	// colour of their own, so the "why" stands out
	const Color TITLE_COLOR = 0xFFFFFFFF;
	const Color HEADING_COLOR = 0xFFFFD65A;		// 255, 214, 90
	const Color TEXT_COLOR = 0xFFE8E2DC;			// 232, 226, 220
	const Color REASON_COLOR = 0xFFFF8C64;		// 255, 140, 100
	const Color SHADOW_COLOR = 0xC8000000;

	enum { MOST_LINES = 32 };
	DisplayString *s_lines[ MOST_LINES ];		///< one a line as drawn (wrapped), kept from frame to frame: a string unchanged
	DisplayString *s_measure[ MOST_LINES ];	///< and as measured (unwrapped): neither is laid out again while the card stays
	Bool s_linesMade = FALSE;
	Int s_screenHeight = 0;

	//-----------------------------------------------------------------------------------------------
	void ensureLines()
	{
		const Int sh = (Int)( TiberiumHUD::getInterfaceHeight() + 0.5f );	// Tiberium Project @tweak (11.29) by the interface's size
		if( s_linesMade && s_screenHeight == sh )
			return;
		if( !s_linesMade )
		{
			for( Int i = 0; i < MOST_LINES; ++i )
			{
				s_lines[i] = TheDisplayStringManager->newDisplayString();
				s_measure[i] = TheDisplayStringManager->newDisplayString();
			}
			s_linesMade = TRUE;
		}
		s_screenHeight = sh;
		// C&C4's at 1440 lines: the name about 28 pixels, the text about 22
		GameFont *title = TheFontLibrary->getFont( AsciiString( "Arial" ), max( 12, sh / 52 ), TRUE );
		GameFont *body = TheFontLibrary->getFont( AsciiString( "Arial" ), max( 10, sh / 66 ), FALSE );
		for( Int i = 0; i < MOST_LINES; ++i )
		{
			s_lines[i]->setFont( i == 0 ? title : body );
			s_measure[i]->setFont( i == 0 ? title : body );
		}
	}

	//-----------------------------------------------------------------------------------------------
	void addOnce( std::vector<UnicodeString> *list, const UnicodeString &line )
	{
		if( line.isEmpty() )
			return;
		for( size_t i = 0; i < list->size(); ++i )
			if( (*list)[i] == line )
				return;
		list->push_back( line );
	}

	//-----------------------------------------------------------------------------------------------
	/// the credits still to find for a price, as a reason
	void needMoney( Player *player, UnsignedInt cost, TiberiumTooltip::Why *why )
	{
		const UnsignedInt have = player->getMoney()->countMoney();
		if( cost == 0 || have >= cost )
			return;
		addOnce( &why->reasons, TheGameText->fetchOrSubstituteFormat( "TOOLTIP:TiberiumWhyMoney",
			L"Insufficient funds: $%d more needed", (Int)( cost - have ) ) );
	}

	//-----------------------------------------------------------------------------------------------
	/// a limit on how many of a kind (MaxSimultaneousOfType) reached
	void needRoom( Player *player, const ThingTemplate *thing, TiberiumTooltip::Why *why )
	{
		if( thing == nullptr || player->canBuildMoreOfType( thing ) )
			return;
		const UnsignedInt most = thing->getMaxSimultaneousOfType();
		if( most > 0 )
			addOnce( &why->reasons, TheGameText->fetchOrSubstituteFormat( "TOOLTIP:TiberiumWhyLimit",
				L"Limit reached: %d at most", (Int)most ) );
		else
			addOnce( &why->reasons, TiberiumTooltip::text( "TOOLTIP:TiberiumWhyLimitNone", L"Limit reached" ) );
	}

	//-----------------------------------------------------------------------------------------------
	/// C&C4's command points: what it takes, and how many of the cap are free
	void needCommandPoints( Player *player, const ThingTemplate *thing, TiberiumTooltip::Why *why )
	{
		if( thing == nullptr || player->canAffordCommandPoints( thing ) )
			return;
		const Int cap = player->getCommandPointCap();
		const Int free = max( 0, cap - player->getCommandPointsUsed() );
		addOnce( &why->reasons, TheGameText->fetchOrSubstituteFormat( "TOOLTIP:TiberiumWhyCommandPoints",
			L"Not enough command points: %d needed, %d of %d free", (Int)thing->getCommandPoints(), free, cap ) );
	}

	//-----------------------------------------------------------------------------------------------
	/// a production queue at its length
	void needQueue( ProductionUpdateInterface *pu, TiberiumTooltip::Why *why )
	{
		if( pu == nullptr || pu->getProductionCount() < pu->getMaxProductionCount() )
			return;
		addOnce( &why->reasons, TheGameText->fetchOrSubstituteFormat( "TOOLTIP:TiberiumWhyQueue",
			L"Build queue full: %d of %d", (Int)pu->getProductionCount(), (Int)pu->getMaxProductionCount() ) );
	}

	//-----------------------------------------------------------------------------------------------
	/// what disables an object, in words (the first that applies: power, an EMP, a hacker ...)
	UnicodeString disabledText( const Object *obj, Bool ignoresPower )
	{
		const DisabledMaskType flags = obj->getDisabledFlags();
		if( flags.test( DISABLED_UNDERPOWERED ) && !ignoresPower )
			return TiberiumTooltip::text( "TOOLTIP:TiberiumWhyNoPower", L"Not enough power" );
		if( flags.test( DISABLED_EMP ) )
			return TiberiumTooltip::text( "TOOLTIP:TiberiumWhyEMP", L"Disabled by an EMP" );
		if( flags.test( DISABLED_HACKED ) )
			return TiberiumTooltip::text( "TOOLTIP:TiberiumWhyHacked", L"Disabled by a hacker" );
		if( flags.test( DISABLED_SUBDUED ) )
			return TiberiumTooltip::text( "TOOLTIP:TiberiumWhySubdued", L"Shut down by subdual damage" );
		if( flags.test( DISABLED_PARALYZED ) )
			return TiberiumTooltip::text( "TOOLTIP:TiberiumWhyParalyzed", L"Paralyzed" );
		if( flags.test( DISABLED_FREEFALL ) )
			return TiberiumTooltip::text( "TOOLTIP:TiberiumWhyFalling", L"Falling" );
		if( flags.test( DISABLED_AWESTRUCK ) )
			return TiberiumTooltip::text( "TOOLTIP:TiberiumWhyAwestruck", L"Awestruck" );
		if( flags.test( DISABLED_BRAINWASHED ) )
			return TiberiumTooltip::text( "TOOLTIP:TiberiumWhyBrainwashed", L"Brainwashed" );
		if( flags.test( DISABLED_HELD ) )
			return TiberiumTooltip::text( "TOOLTIP:TiberiumWhyHeld", L"Held" );
		if( obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
			return TiberiumTooltip::text( "TOOLTIP:TiberiumWhyBuilding", L"Still under construction" );
		return TiberiumTooltip::text( "TOOLTIP:TiberiumWhyDisabled", L"Disabled" );
	}

	//-----------------------------------------------------------------------------------------------
	/// a science's name (a General's promotion), else Zero Hour's word for one
	UnicodeString scienceName( ScienceType st )
	{
		UnicodeString name, description;
		if( TheScienceStore != nullptr && TheScienceStore->getNameAndDescription( st, name, description ) && !name.isEmpty() )
			return name;
		return TheGameText->fetch( "CONTROLBAR:GeneralsPromotion" );
	}

	//-----------------------------------------------------------------------------------------------
	/// whether the player, or the object, has an upgrade as its type wants it
	Bool hasIt( const UpgradeTemplate *upgrade, Player *player, const Object *obj )
	{
		if( upgrade->getUpgradeType() == UPGRADE_TYPE_PLAYER )
			return player->hasUpgradeComplete( upgrade );
		return obj != nullptr && obj->hasUpgrade( upgrade );
	}

	//-----------------------------------------------------------------------------------------------
	/// a power's own needs (its RequiredUpgrade: SAGE's GameDependency, C&C4's second-tier powers' Tech Up; its science)
	Bool powerNeeds( const SpecialPowerTemplate *power, Player *player, const Object *source, TiberiumTooltip::Why *why )
	{
		Bool lacks = FALSE;
		if( power->getRequiredUpgradeName().isNotEmpty() && TheUpgradeCenter != nullptr )
		{
			const UpgradeTemplate *upgrade = TheUpgradeCenter->findUpgrade( power->getRequiredUpgradeName() );
			if( upgrade != nullptr && !hasIt( upgrade, player, source ) )
			{
				addOnce( &why->needs, TiberiumTooltip::upgradeName( upgrade ) );
				lacks = TRUE;
			}
		}
		if( power->getRequiredScience() != SCIENCE_INVALID && !player->hasScience( power->getRequiredScience() ) )
		{
			addOnce( &why->needs, scienceName( power->getRequiredScience() ) );
			lacks = TRUE;
		}
		return lacks;
	}

	//-----------------------------------------------------------------------------------------------
	/// a power's state: its charge, a use its ability cannot make now, its price
	void powerReasons( const SpecialPowerTemplate *power, Player *player, Object *source, Bool lacks, const CommandButton *button,
		TiberiumTooltip::Why *why )
	{
		SpecialPowerModuleInterface *mod = source != nullptr ? source->getSpecialPowerModule( power ) : nullptr;
		if( mod != nullptr && !lacks )
		{
			const UnsignedInt now = TheGameLogic->getFrame();
			if( !mod->isReady() )
			{
				if( mod->getReadyFrame() > now )
					addOnce( &why->reasons, TheGameText->fetchOrSubstituteFormat( "TOOLTIP:TiberiumWhyRecharging",
						L"Recharging: ready in %s", TiberiumTooltip::clock( mod->getReadyFrame() - now ).str() ) );
				else
					addOnce( &why->reasons, TiberiumTooltip::text( "TOOLTIP:TiberiumWhyNotReady", L"Not ready yet" ) );
			}
			else
			{
				for( BehaviorModule **m = source->getBehaviorModules(); *m != nullptr; ++m )
				{
					const SpecialPowerUpdateInterface *spu = (*m)->getSpecialPowerUpdateInterface();
					if( spu != nullptr && spu->isSpecialPowerUnavailable( power ) )
					{
						addOnce( &why->reasons, TiberiumTooltip::text( "TOOLTIP:TiberiumWhyUnavailable", L"Not available as it is now" ) );
						break;
					}
				}
				const SpecialAbilityUpdate *ability = source->findSpecialAbilityUpdate( power->getSpecialPowerType() );
				if( ability != nullptr && ability->isPowerCurrentlyInUse( button ) )
					addOnce( &why->reasons, TiberiumTooltip::text( "TOOLTIP:TiberiumWhyInUse", L"Already in use" ) );
			}
		}
		// its price (Zero Hour refuses it when pressed: ControlBar::refuseUnaffordablePower)
		needMoney( player, power->getCost(), why );
		if( power->getSupportPoints() > 0 && player->getSupportPoints() < (Int)power->getSupportPoints() )
			addOnce( &why->reasons, TheGameText->fetchOrSubstituteFormat( "TOOLTIP:TiberiumWhySupportPoints",
				L"Not enough support points: %d needed, %d available", (Int)power->getSupportPoints(), (Int)player->getSupportPoints() ) );
	}

	//-----------------------------------------------------------------------------------------------
	Bool isPowerCommand( GUICommandType type )
	{
		return type == GUI_COMMAND_SPECIAL_POWER || type == GUI_COMMAND_SPECIAL_POWER_FROM_SHORTCUT
			|| type == GUI_COMMAND_SPECIAL_POWER_CONSTRUCT || type == GUI_COMMAND_SPECIAL_POWER_CONSTRUCT_FROM_SHORTCUT;
	}

	//-----------------------------------------------------------------------------------------------
	/// an upgrade's name spelt out from its own (Upgrade_GDI_Tech_Up_Rank1: "GDI Tech Up Rank 1")
	UnicodeString spelt( const AsciiString &name )
	{
		const char *s = name.str();
		static const char *const prefixes[] = { "C4Up_", "KWUp_", "Upgrade_", "Upgrade" };
		for( size_t i = 0; i < sizeof( prefixes ) / sizeof( prefixes[0] ); ++i )
			if( strncmp( s, prefixes[i], strlen( prefixes[i] ) ) == 0 && strlen( s ) > strlen( prefixes[i] ) )
				s += strlen( prefixes[i] );
		std::string out;
		for( const char *c = s; *c != 0; ++c )
		{
			const char prev = c > s ? c[-1] : 0;
			if( *c == '_' )
			{
				if( !out.empty() && out[out.size() - 1] != ' ' )
					out += ' ';
				continue;
			}
			// a word's start: a capital after a small letter, a digit after a letter
			const Bool cap = *c >= 'A' && *c <= 'Z', digit = *c >= '0' && *c <= '9';
			const Bool prevSmall = prev >= 'a' && prev <= 'z', prevLetter = prevSmall || ( prev >= 'A' && prev <= 'Z' );
			if( !out.empty() && out[out.size() - 1] != ' ' && ( ( cap && prevSmall ) || ( digit && prevLetter ) ) )
				out += ' ';
			out += *c;
		}
		UnicodeString text;
		text.translate( AsciiString( out.c_str() ) );
		return text;
	}
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumTooltip::isOn()
{
	return TheGlobalData != nullptr && TheGlobalData->m_tooltips;
}

//-------------------------------------------------------------------------------------------------
UnicodeString TiberiumTooltip::text( const char *label, const wchar_t *english )
{
	return TheGameText->fetchOrSubstitute( label, english );
}

//-------------------------------------------------------------------------------------------------
UnicodeString TiberiumTooltip::upgradeName( const UpgradeTemplate *upgrade )
{
	if( upgrade == nullptr )
		return UnicodeString::TheEmptyString;
	if( upgrade->getDisplayNameLabel().isNotEmpty() )
	{
		Bool exists = FALSE;
		UnicodeString name = TheGameText->fetch( upgrade->getDisplayNameLabel(), &exists );
		if( exists && !name.isEmpty() )
			return name;
	}
	return spelt( upgrade->getUpgradeName() );
}

//-------------------------------------------------------------------------------------------------
UnicodeString TiberiumTooltip::plainLabel( const AsciiString &label )
{
	// a button's label marks its hotkey with '&' ("Cold Fusion &Reactor"; "&&" for an '&' itself)
	const UnicodeString marked = TheGameText->fetch( label );
	UnicodeString plain;
	for( const WideChar *c = marked.str(); *c != 0; ++c )
	{
		if( *c == L'&' && c[1] == L'&' )
			++c;
		else if( *c == L'&' )
			continue;
		plain.concat( *c );
	}
	return plain;
}

//-------------------------------------------------------------------------------------------------
UnicodeString TiberiumTooltip::clock( UnsignedInt frames )
{
	const UnsignedInt seconds = ( frames + LOGICFRAMES_PER_SECOND - 1 ) / LOGICFRAMES_PER_SECOND;
	UnicodeString text;
	text.format( L"%u:%02u", seconds / 60, seconds % 60 );
	return text;
}

//-------------------------------------------------------------------------------------------------
Object *TiberiumTooltip::objectFor( const CommandButton *button )
{
	if( button == nullptr )
		return nullptr;
	const GUICommandType type = button->getCommandType();
	if( type == GUI_COMMAND_SPECIAL_POWER_FROM_SHORTCUT || type == GUI_COMMAND_SPECIAL_POWER_CONSTRUCT_FROM_SHORTCUT )
	{
		// (as the control bar asks: the player's most ready source of that power)
		Player *me = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
		const SpecialPowerTemplate *power = button->getSpecialPowerTemplate();
		return me != nullptr && power != nullptr ? me->findMostReadyShortcutSpecialPowerOfType( power->getSpecialPowerType() ) : nullptr;
	}
	Drawable *draw = TheInGameUI != nullptr ? TheInGameUI->getFirstSelectedDrawable() : nullptr;
	return draw != nullptr ? draw->getObject() : nullptr;
}

//-------------------------------------------------------------------------------------------------
void TiberiumTooltip::whyNotPower( const SpecialPowerTemplate *power, Object *source, Why *why )
{
	Player *player = source != nullptr ? source->getControllingPlayer() : ( ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr );
	if( power == nullptr || why == nullptr || player == nullptr )
		return;
	const Bool lacks = powerNeeds( power, player, source, why );
	if( source != nullptr && source->isDisabled() )
		addOnce( &why->reasons, disabledText( source, FALSE ) );
	powerReasons( power, player, source, lacks, nullptr, why );
}

//-------------------------------------------------------------------------------------------------
/** what the control bar asks of a command (ControlBar::getCommandAvailability), in its order, each answer that says no
	put in words */
//-------------------------------------------------------------------------------------------------
void TiberiumTooltip::whyNot( const CommandButton *button, Object *obj, Why *why )
{
	if( button == nullptr || why == nullptr || ThePlayerList == nullptr || TheGameLogic == nullptr )
		return;
	const GUICommandType type = button->getCommandType();
	if( type == GUI_COMMAND_SPECIAL_POWER_FROM_SHORTCUT || type == GUI_COMMAND_SPECIAL_POWER_CONSTRUCT_FROM_SHORTCUT )
		obj = objectFor( button );
	Player *player = obj != nullptr ? obj->getControllingPlayer() : ThePlayerList->getLocalPlayer();
	if( player == nullptr )
		return;
	const ThingTemplate *thing = button->getThingTemplate();
	const UpgradeTemplate *upgrade = button->getUpgradeTemplate();
	const SpecialPowerTemplate *power = button->getSpecialPowerTemplate();
	const Bool building = thing != nullptr && ( type == GUI_COMMAND_UNIT_BUILD || type == GUI_COMMAND_DOZER_CONSTRUCT );
	const Bool upgrading = upgrade != nullptr && ( type == GUI_COMMAND_PLAYER_UPGRADE || type == GUI_COMMAND_OBJECT_UPGRADE );

	// what it still needs: the upgrade the button waits for (a tech tier), the structures and promotions a build needs, an
	// upgrade's own (the upgrade before it, what must stand), a power's
	if( BitIsSet( button->getOptions(), NEED_UPGRADE ) && upgrade != nullptr && !hasIt( upgrade, player, obj )
			&& ( upgrade->getUpgradeType() == UPGRADE_TYPE_PLAYER || obj != nullptr ) )
		addOnce( &why->needs, upgradeName( upgrade ) );
	if( building )
	{
		for( Int i = 0; i < thing->getPrereqCount(); ++i )
			addOnce( &why->needs, thing->getNthPrereq( i )->getRequiresList( player ) );
	}
	if( upgrading )
	{
		if( upgrade->getNeededUpgradeName().isNotEmpty() && TheUpgradeCenter != nullptr )
		{
			const UpgradeTemplate *first = TheUpgradeCenter->findUpgrade( upgrade->getNeededUpgradeName() );
			if( first != nullptr && !player->hasUpgradeComplete( first ) )
				addOnce( &why->needs, upgradeName( first ) );
		}
		UnicodeString missing;
		if( TheUpgradeCenter != nullptr && !TheUpgradeCenter->hasNeededObjects( player, upgrade, &missing ) )
			addOnce( &why->needs, missing );
		for( size_t i = 0; i < button->getScienceVec().size(); ++i )
			if( !player->hasScience( button->getScienceVec()[i] ) )
				addOnce( &why->needs, scienceName( button->getScienceVec()[i] ) );
	}
	Bool lacks = FALSE;
	if( power != nullptr && isPowerCommand( type ) )
		lacks = powerNeeds( power, player, obj, why );

	if( obj == nullptr )
	{
		// no object to ask: the player's own standing (its credits, its command points, its limits)
		if( building )
		{
			needRoom( player, thing, why );
			needCommandPoints( player, thing, why );
			needMoney( player, thing->calcCostToBuild( player ), why );
		}
		else if( upgrading && upgrade->getUpgradeType() == UPGRADE_TYPE_PLAYER )
			needMoney( player, upgrade->calcCostToBuild( player ), why );
		else if( power != nullptr && isPowerCommand( type ) )
			powerReasons( power, player, nullptr, lacks, button, why );
		return;
	}

	// the object's state
	if( obj->hasSingleUseCommandBeenUsed() )
		addOnce( &why->reasons, text( "TOOLTIP:TiberiumWhyUsed", L"Already used" ) );
	if( BitIsSet( button->getOptions(), MUST_BE_STOPPED ) && obj->getAI() != nullptr && obj->getAI()->isMoving() )
		addOnce( &why->reasons, text( "TOOLTIP:TiberiumWhyMoving", L"Only while standing still" ) );
	const Bool ignoresPower = BitIsSet( button->getOptions(), IGNORES_UNDERPOWERED );
	Bool disabled = obj->isDisabled();
	if( disabled && ignoresPower && obj->getDisabledFlags().test( DISABLED_UNDERPOWERED ) && obj->getDisabledFlags().count() == 1 )
		disabled = FALSE;
	if( disabled && type != GUI_COMMAND_SELL && type != GUI_COMMAND_EVACUATE && type != GUI_COMMAND_EXIT_CONTAINER
			&& type != GUI_COMMAND_BEACON_DELETE && type != GUI_COMMAND_SET_RALLY_POINT && type != GUI_COMMAND_STOP
			&& type != GUI_COMMAND_COMMAND_SET_PAGE && type != GUI_COMMAND_SWITCH_WEAPON )
		addOnce( &why->reasons, disabledText( obj, ignoresPower ) );
	ProductionUpdateInterface *pu = obj->getProductionUpdateInterface();
	if( pu != nullptr && pu->firstProduction() != nullptr && BitIsSet( button->getOptions(), NOT_QUEUEABLE ) )
		addOnce( &why->reasons, text( "TOOLTIP:TiberiumWhyNotQueueable", L"Only while nothing else is in production" ) );

	// what the command itself asks
	switch( type )
	{
		case GUI_COMMAND_DOZER_CONSTRUCT:
		{
			if( thing == nullptr )
				break;
			BaseConstructionUpdate *yard = BaseConstructionUpdate::find( obj );
			if( yard != nullptr && yard->builds( thing ) )
			{
				// a construction yard's: one at a time
				needRoom( player, thing, why );
				if( yard->getBuilding() != nullptr )
					addOnce( &why->reasons, TheGameText->fetchOrSubstituteFormat( "TOOLTIP:TiberiumWhyYardBusy",
						L"Busy: building %s", yard->getBuilding()->getDisplayName().str() ) );
				needMoney( player, thing->calcCostToBuild( player ), why );
				break;
			}
			DozerAIInterface *dozer = obj->getAIUpdateInterface() != nullptr ? obj->getAIUpdateInterface()->getDozerAIInterface() : nullptr;
			if( dozer == nullptr )
				break;
			if( dozer->isTaskPending( DOZER_TASK_BUILD ) )
				addOnce( &why->reasons, text( "TOOLTIP:TiberiumWhyBuilderBusy", L"Busy: already building" ) );
			needRoom( player, thing, why );
			needCommandPoints( player, thing, why );
			needMoney( player, thing->calcCostToBuild( player ), why );
			break;
		}
		case GUI_COMMAND_UNIT_BUILD:
		{
			if( thing == nullptr )
				break;
			needQueue( pu, why );
			needRoom( player, thing, why );
			if( pu != nullptr && pu->canQueueCreateUnit( thing ) == CANMAKE_PARKING_PLACES_FULL )
				addOnce( &why->reasons, text( "TOOLTIP:TiberiumWhyParking", L"Airfield full: no free parking space" ) );
			needCommandPoints( player, thing, why );
			needMoney( player, thing->calcCostToBuild( player ), why );
			break;
		}
		case GUI_COMMAND_PLAYER_UPGRADE:
		case GUI_COMMAND_OBJECT_UPGRADE:
		{
			if( upgrade == nullptr )
				break;
			needQueue( pu, why );
			const Bool mine = type == GUI_COMMAND_PLAYER_UPGRADE;
			if( mine ? player->hasUpgradeComplete( upgrade ) : obj->hasUpgrade( upgrade ) )
			{
				addOnce( &why->reasons, mine ? text( "TOOLTIP:TiberiumWhyResearched", L"Already researched" )
					: text( "TOOLTIP:TiberiumWhyUpgraded", L"Already upgraded" ) );
				break;
			}
			if( mine ? player->hasUpgradeInProduction( upgrade ) : ( pu != nullptr && pu->isUpgradeInQueue( upgrade ) ) )
			{
				addOnce( &why->reasons, text( "TOOLTIP:TiberiumWhyResearching", L"Already being researched" ) );
				break;
			}
			if( !mine && !obj->affectedByUpgrade( upgrade ) )
				addOnce( &why->reasons, text( "TOOLTIP:TiberiumWhyConflict", L"Conflicts with an upgrade it already has" ) );
			needMoney( player, upgrade->calcCostToBuild( player ), why );
			break;
		}
		case GUI_COMMAND_FIRE_WEAPON:
		{
			const Weapon *w = obj->getWeaponInWeaponSlot( button->getWeaponSlot() );
			if( w != nullptr && w->getClipReloadTime( obj ) != 0 && w->getStatus() == RELOADING_CLIP )
			{
				const UnsignedInt now = TheGameLogic->getFrame(), when = w->getPossibleNextShotFrame();
				addOnce( &why->reasons, TheGameText->fetchOrSubstituteFormat( "TOOLTIP:TiberiumWhyReloading",
					L"Reloading: ready in %s", clock( when > now ? when - now : 0 ).str() ) );
			}
			break;
		}
		case GUI_COMMAND_COMBATDROP:
		{
			Int rappellers = 0;
			const ContainedItemsList *items = obj->getContain() != nullptr ? obj->getContain()->getContainedItemsList() : nullptr;
			if( items != nullptr )
			{
				for( ContainedItemsList::const_iterator it = items->begin(); it != items->end(); ++it )
					if( (*it)->isKindOf( KINDOF_CAN_RAPPEL ) )
						++rappellers;
			}
			if( rappellers == 0 )
				addOnce( &why->reasons, text( "TOOLTIP:TiberiumWhyNoTroops", L"No troops aboard" ) );
			break;
		}
		case GUI_COMMAND_EVACUATE:
			if( obj->getContain() == nullptr || obj->getContain()->getContainCount() <= 0 )
				addOnce( &why->reasons, text( "TOOLTIP:TiberiumWhyEmpty", L"Nothing inside" ) );
			FALLTHROUGH;
		case GUI_COMMAND_SELL:
		case GUI_COMMAND_EXIT_CONTAINER:
			if( obj->isDisabledByType( DISABLED_SUBDUED ) )
				addOnce( &why->reasons, disabledText( obj, TRUE ) );
			break;
		case GUI_COMMAND_SPECIAL_POWER:
		case GUI_COMMAND_SPECIAL_POWER_FROM_SHORTCUT:
		case GUI_COMMAND_SPECIAL_POWER_CONSTRUCT:
		case GUI_COMMAND_SPECIAL_POWER_CONSTRUCT_FROM_SHORTCUT:
			if( power != nullptr )
				powerReasons( power, player, obj, lacks, button, why );
			break;
		default:
			break;
	}
}

//-------------------------------------------------------------------------------------------------
UnicodeString TiberiumTooltip::joined( const Why &why )
{
	UnicodeString out;
	if( !why.needs.empty() )
	{
		UnicodeString list;
		for( size_t i = 0; i < why.needs.size(); ++i )
		{
			if( i > 0 )
				list.concat( L", " );
			list.concat( why.needs[i] );
		}
		out.format( TheGameText->fetch( "CONTROLBAR:Requirements" ).str(), list.str() );
	}
	for( size_t i = 0; i < why.reasons.size(); ++i )
	{
		if( !out.isEmpty() )
			out.concat( L"\n" );
		out.concat( why.reasons[i] );
	}
	return out;
}

//-------------------------------------------------------------------------------------------------
void TiberiumTooltip::cardForBuild( const CommandButton *button, const ThingTemplate *thing, const UpgradeTemplate *upgrade,
	Player *player, Card *card )
{
	card->clear();
	if( player == nullptr )
		return;
	if( button != nullptr && button->getTextLabel().isNotEmpty() )
		card->title = plainLabel( button->getTextLabel() );
	else if( thing != nullptr )
		card->title = thing->getDisplayName();
	else if( upgrade != nullptr )
		card->title = upgradeName( upgrade );
	UnicodeString line;
	Int cost = 0;
	if( thing != nullptr )
	{
		line.format( L"%s %s", text( "TOOLTIP:BuildTime", L"Build Time:" ).str(), clock( thing->calcTimeToBuild( player ) ).str() );
		card->facts.push_back( line );
		cost = thing->calcCostToBuild( player );
		if( player->hasCommandPoints() && thing->getCommandPoints() > 0 )
		{
			line.format( L"%s %d", text( "TOOLTIP:CommandPoints", L"Command Points:" ).str(), (Int)thing->getCommandPoints() );
			card->facts.push_back( line );
		}
	}
	else if( upgrade != nullptr )
	{
		line.format( L"%s %s", text( "TOOLTIP:ResearchTime", L"Research Time:" ).str(), clock( upgrade->calcTimeToBuild( player ) ).str() );
		card->facts.push_back( line );
		cost = upgrade->calcCostToBuild( player );
	}
	if( cost > 0 )
	{
		line.format( TheGameText->fetch( "TOOLTIP:Cost" ).str(), cost );
		card->facts.push_back( line );
	}
	// low power slows what factories make (ThingTemplate::calcTimeToBuild: LowEnergyPenaltyModifier; not research), no power
	// at all as much as too little (Energy::getEnergySupplyRatio: none made is none to spare, even with none used, unless
	// TiberiumGameData LowEnergyPenaltyNeedsUse)
	const Energy *energy = player->getEnergy();
	if( thing != nullptr && TheGlobalData->m_LowEnergyPenaltyModifier > 0.0f && energy != nullptr && energy->getEnergySupplyRatio() < 1.0f
			&& !( TheGlobalData->m_lowEnergyPenaltyNeedsUse && energy->getConsumption() == 0 ) )
		card->facts.push_back( energy->getProduction() <= 0
			? text( "TOOLTIP:TiberiumNoPower", L"No power: production slowed" )
			: text( "TOOLTIP:TiberiumLowPower", L"Low power: production slowed" ) );
	if( button != nullptr && button->getDescriptionLabel().isNotEmpty() )
	{
		Bool exists = FALSE;
		UnicodeString description = TheGameText->fetch( button->getDescriptionLabel(), &exists );
		if( exists && !description.isEmpty() && description != card->title && description != TheGameText->fetch( button->getTextLabel() ) )
			card->description = description;
	}
}

//-------------------------------------------------------------------------------------------------
void TiberiumTooltip::cardForPower( const CommandButton *button, const SpecialPowerTemplate *power, Object *source, Card *card )
{
	card->clear();
	if( power == nullptr )
		return;
	card->title = button != nullptr && button->getTextLabel().isNotEmpty() ? plainLabel( button->getTextLabel() ) : UnicodeString::TheEmptyString;
	UnicodeString line;
	if( power->getSupportPoints() > 0 )
	{
		line.format( L"%s %d", text( "TOOLTIP:SupportPoints", L"Support Points:" ).str(), (Int)power->getSupportPoints() );
		card->facts.push_back( line );
	}
	if( power->getCost() > 0 )
	{
		line.format( TheGameText->fetch( "TOOLTIP:Cost" ).str(), (Int)power->getCost() );
		card->facts.push_back( line );
	}
	line.format( L"%s %s", text( "TOOLTIP:RechargeTime", L"Recharge:" ).str(), clock( power->getReloadTime() ).str() );
	card->facts.push_back( line );
	if( button != nullptr && button->getDescriptionLabel().isNotEmpty() )
	{
		Bool exists = FALSE;
		UnicodeString description = TheGameText->fetch( button->getDescriptionLabel(), &exists );
		if( exists && !description.isEmpty() && description != card->title )
			card->description = description;
	}
	whyNotPower( power, source, &card->why );
}

//-------------------------------------------------------------------------------------------------
/** C&C4's tooltip: a box in the side's colour with a bright edge and a soft glow; the name, then what it still needs under
	"Requires:", the reasons, the time and price, the description; its right edge at 'right', its foot at 'bottom' */
//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
/** Tiberium Project @tweak (11.27) a text broken into lines no wider than width in that string's font, at its spaces: the
	renderer's own wrap draws the space it breaks at as the next line's first character. A word wider than a line keeps a
	line of its own (the renderer's wrap still breaks it) */
//-------------------------------------------------------------------------------------------------
static UnicodeString brokenIntoLines( DisplayString *measure, const UnicodeString &text, Int width )
{
	UnicodeString out, line, word;
	for( const WideChar *c = text.str(); ; ++c )
	{
		if( *c != 0 && *c != L' ' && *c != L'\n' )
		{
			word.concat( *c );
			continue;
		}
		if( !word.isEmpty() )
		{
			UnicodeString candidate = line;
			if( !candidate.isEmpty() )
				candidate.concat( L' ' );
			candidate.concat( word );
			measure->setText( candidate );
			Int w = 0, h = 0;
			measure->getSize( &w, &h );
			if( w > width && !line.isEmpty() )
			{
				out.concat( line );
				out.concat( L'\n' );
				line = word;
			}
			else
				line = candidate;
			word.clear();
		}
		if( *c == L'\n' )
		{
			out.concat( line );
			out.concat( L'\n' );
			line.clear();
		}
		if( *c == 0 )
			break;
	}
	out.concat( line );
	return out;
}

void TiberiumTooltip::draw( const Card &card, Int right, Int bottom, Color accent )
{
	if( TheDisplay == nullptr || TheDisplayStringManager == nullptr || TheFontLibrary == nullptr || card.title.isEmpty() )
		return;
	ensureLines();
	const Int sw = TheDisplay->getWidth(), sh = TheDisplay->getHeight();
	const Int pad = max( 6, sh / 110 ), spacing = max( 1, sh / 540 ), indent = max( 8, sh / 70 );
	const Int widest = min( max( 240, sw * 22 / 100 ), sw - 4 * pad );

	// the lines, each its own string: (text, colour, indent, wrapped)
	struct Line { UnicodeString text; Color color; Int indent; Bool wrap; };
	std::vector<Line> lines;
	Line l;
	l.text = card.title; l.color = TITLE_COLOR; l.indent = 0; l.wrap = FALSE;
	lines.push_back( l );
	if( !card.why.needs.empty() )
	{
		l.text = text( "TOOLTIP:PrerequisiteHeading", L"Requires:" ); l.color = HEADING_COLOR; l.indent = 0; l.wrap = FALSE;
		lines.push_back( l );
		for( size_t i = 0; i < card.why.needs.size(); ++i )
		{
			l.text = card.why.needs[i]; l.color = TEXT_COLOR; l.indent = indent; l.wrap = TRUE;
			lines.push_back( l );
		}
	}
	for( size_t i = 0; i < card.why.reasons.size(); ++i )
	{
		l.text = card.why.reasons[i]; l.color = REASON_COLOR; l.indent = 0; l.wrap = TRUE;
		lines.push_back( l );
	}
	for( size_t i = 0; i < card.facts.size(); ++i )
	{
		l.text = card.facts[i]; l.color = TEXT_COLOR; l.indent = 0; l.wrap = TRUE;
		lines.push_back( l );
	}
	if( !card.description.isEmpty() )
	{
		l.text = card.description; l.color = TEXT_COLOR; l.indent = 0; l.wrap = TRUE;
		lines.push_back( l );
	}
	const Int count = min( (Int)lines.size(), (Int)MOST_LINES );
	// Tiberium Project @tweak (11.27) a wrapped line's runs of spaces made one: C&C4's texts put two after a full stop, and
	// the wrap, breaking at the first, began the next line with the second
	for( Int i = 0; i < count; ++i )
	{
		if( !lines[i].wrap || wcsstr( lines[i].text.str(), L"  " ) == nullptr )
			continue;
		UnicodeString one;
		for( const WideChar *c = lines[i].text.str(); *c != 0; ++c )
			if( !( *c == L' ' && c[1] == L' ' ) )
				one.concat( *c );
		lines[i].text = one;
	}

	// its width: the widest line, no wider than a fifth of the screen or so; then each line's height at that width
	Int boxW = 0;
	for( Int i = 0; i < count; ++i )
	{
		s_measure[i]->setText( lines[i].text );
		Int w = 0, h = 0;
		s_measure[i]->getSize( &w, &h );
		boxW = max( boxW, w + lines[i].indent );
	}
	// (a few pixels to spare: a line as wide as its wrap is broken)
	boxW = min( boxW + 4, widest ) + 2 * pad;
	Int heights[ MOST_LINES ];
	Int boxH = 2 * pad;
	for( Int i = 0; i < count; ++i )
	{
		// (broken into lines here, a few pixels inside the renderer's wrap, so that it breaks none itself)
		if( lines[i].wrap )
			lines[i].text = brokenIntoLines( s_measure[i], lines[i].text, boxW - 2 * pad - lines[i].indent - 4 );
		s_lines[i]->setText( lines[i].text );
		s_lines[i]->setWordWrap( lines[i].wrap ? boxW - 2 * pad - lines[i].indent : 0 );
		Int w = 0, h = 0;
		s_lines[i]->getSize( &w, &h );
		heights[i] = h;
		boxH += h + ( i > 0 ? spacing : 0 );
		// (a gap under the name, and before the description)
		if( i == 0 || ( i == count - 1 && !card.description.isEmpty() && count > 1 ) )
			boxH += pad / 2;
	}

	Int x = right - boxW, y = bottom - boxH;
	x = max( 0, min( x, sw - boxW ) );
	y = max( 0, min( y, sh - boxH ) );
	UnsignedByte r = 0, g = 0, b = 0, a = 0;
	GameGetColorComponents( accent, &r, &g, &b, &a );
	TheDisplay->drawFillRect( x, y, boxW, boxH, GameMakeColor( 8 + r / 5, 8 + g / 5, 10 + b / 5, 228 ) );
	TheDisplay->drawOpenRect( x - 2, y - 2, boxW + 4, boxH + 4, 1.0f, GameMakeColor( r, g, b, 45 ) );
	TheDisplay->drawOpenRect( x - 1, y - 1, boxW + 2, boxH + 2, 1.0f, GameMakeColor( r, g, b, 110 ) );
	TheDisplay->drawOpenRect( x, y, boxW, boxH, 2.0f, GameMakeColor( r, g, b, 255 ) );
	Int ty = y + pad;
	for( Int i = 0; i < count; ++i )
	{
		if( i == count - 1 && !card.description.isEmpty() && count > 1 )
			ty += pad / 2;
		s_lines[i]->draw( x + pad + lines[i].indent, ty, lines[i].color, SHADOW_COLOR );
		ty += heights[i] + spacing;
		if( i == 0 )
			ty += pad / 2;
	}
}

//-------------------------------------------------------------------------------------------------
void TiberiumTooltip::describe( const Card &card, char *buffer, Int size )
{
	if( buffer == nullptr || size <= 0 )
		return;
	std::string out;
	auto add = [&]( const char *tag, const UnicodeString &text )
	{
		AsciiString a;
		a.translate( text );
		std::string s = a.str();
		for( size_t i = 0; i < s.size(); ++i )
			if( s[i] == '\n' )
				s[i] = '/';
		out += tag;
		out += s;
	};
	add( "", card.title );
	for( size_t i = 0; i < card.why.needs.size(); ++i )
		add( i == 0 ? " | requires: " : ", ", card.why.needs[i] );
	for( size_t i = 0; i < card.why.reasons.size(); ++i )
		add( " | why: ", card.why.reasons[i] );
	for( size_t i = 0; i < card.facts.size(); ++i )
		add( " | ", card.facts[i] );
	if( !card.description.isEmpty() )
		add( " | text: ", card.description );
	snprintf( buffer, size, "%s", out.c_str() );
}

//-------------------------------------------------------------------------------------------------
void TiberiumTooltip::reset()
{
	if( s_linesMade && TheDisplayStringManager != nullptr )
	{
		for( Int i = 0; i < MOST_LINES; ++i )
		{
			TheDisplayStringManager->freeDisplayString( s_lines[i] );
			TheDisplayStringManager->freeDisplayString( s_measure[i] );
		}
	}
	s_linesMade = FALSE;
	s_screenHeight = 0;
}
