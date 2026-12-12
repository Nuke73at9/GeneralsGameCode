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

// FILE: TiberiumHUD.cpp //////////////////////////////////////////////////////////////////////////
// Tiberium Project @feature the HUD as C&C3 and C&C4 together (see TiberiumHUD.h)
//
// Zero Hour's bar is not taken apart: its parent window goes below the screen (out of sight, but not
// hidden, so what the control bar does while it is up goes on: the shortcut bar, the idle worker
// count), and the windows the HUD keeps are moved into the HUD's own: the radar into the column, the
// command buttons into the panel. A command button keeps its owner, so its clicks still go to the
// control bar; and its hotkey, which only asks whether the button itself is hidden. Buttons the HUD
// does not show (the builds, which the sidebar has) go into a hidden window. When the game hides
// the control bar (a cinematic), the HUD hides too. Taken down, every window goes back.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/TiberiumHUD.h"
#include "GameClient/TiberiumMusic.h"
#include "GameClient/TiberiumSidebar.h"
#include "GameClient/TiberiumStartView.h"
#include "GameClient/TiberiumZoneView.h"

#include "Common/GameUtility.h"
#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "Common/NameKeyGenerator.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/SpecialPower.h"
#include "Common/Radar.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameClient/ControlBar.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/Drawable.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GameClient.h"
#include "GameClient/GameFont.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/Image.h"
#include "GameClient/InGameUI.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/Keyboard.h"
#include "GameClient/Mouse.h"
#include "GameClient/View.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/Module/AIUpdate.h"	// Tiberium Project (stances)
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Module/ShieldSphereUpdate.h"
#include "Common/AbramGameRules.h"	// Tiberium Project: the army cap
#include "Common/Energy.h"	// Tiberium Project: the tier bar's power
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameClient/TiberiumTooltip.h"	// Tiberium Project @feature (11.25)
#include "GameClient/TiberiumSettings.h"	// Tiberium Project @feature (11.29) the interface scale
#include "GameLogic/Armor.h"	// Tiberium Project @feature (11.26) the card's counter units
#include "GameLogic/AttributeModifier.h"
#include "GameLogic/TiberiumStart.h"
#include "GameLogic/Weapon.h"
#include "GameLogic/WeaponSet.h"
#include "GameLogic/Module/TiberiumZoneNodeUpdate.h"	// Tiberium Project @feature (11.26) a hub's counters
#include "GameLogic/Module/UpgradeModule.h"

#include <ctype.h>
#include <algorithm>
#include <string>
#include <map>
#include <vector>

namespace
{
	enum
	{
		SLOT_COUNT = 3,		///< C&C4's ability slots
		BUTTON_COUNT = 5,
		BUTTON_ZONES = 4,		///< C&C4's zones shown over the world (a game with zones only)
		MAX_GROUPS = 24,
		GROUPS_PER_LINE = 6,	///< Tiberium Project @feature the selection panel's cards: six a line, two lines a page
		GROUPS_PER_PAGE = 12,
		MAX_STRUCTURE_BUTTONS = 4	///< ... a structure's own buttons on its card (Rally, Repair, Sell, Power)
	};

	/// the column's buttons: Zero Hour's own (their clicks are sent as if on them)
	const char *const BUTTON_WINDOWS[BUTTON_COUNT] = { "ControlBar.wnd:ButtonOptions", "ControlBar.wnd:ButtonIdleWorker",
		"ControlBar.wnd:ButtonPlaceBeacon", "ControlBar.wnd:ButtonGeneral", nullptr };
	const char *const BUTTON_LABELS[BUTTON_COUNT] = { "Menu", "Idle", "Beacon", "General", "Zones" };

	/// the column's buttons now: the zones' only in a game with zones
	Int buttonCount()
	{
		return TiberiumZoneView::isAvailable() ? BUTTON_COUNT : BUTTON_ZONES;
	}

	/// the panel's art (TibHUD_PanelGDI and Nod), in whose pixels its parts are placed
	const Real ART_W = 470.0f;
	const Real ART_H = 145.0f;

	/// Tiberium Project @feature C&C4's bottom panels (TibHUD_RadarFrame and TibHUD_CommandBar: drawn from its
	/// TacticalHUDCommandModeBar and TacticalHUDMainCommandBar screens), in C&C4's units (its screen 768 tall)
	const Real BAR_W = 258.33f;
	const Real BAR_H = 211.33f;
	const Real BAR_REF_H = 768.0f;
	const Real SELECTION_W = 487.0f;		///< C&C4's selection panel, between the two
	/// the radar's panel (bottom left): the radar's square, its column's top square and four slots
	const Real RADAR_X = 2.0f, RADAR_Y = 12.0f, RADAR_S = 195.0f;
	const Real COLUMN_TOP_X = 203.0f, COLUMN_TOP_Y = 13.0f, COLUMN_TOP_S = 42.3f;
	const Real COLUMN_X = 203.0f, COLUMN_Y = 65.0f, COLUMN_W = 38.3f, COLUMN_H = 143.3f;

	struct HUDLayout
	{
		Int sw, sh, gap;
		Real b;																	///< C&C4's units to the screen's
		Int lx, ly, lw, lh;											///< the radar's panel (bottom left)
		Int rx, ry, rw, rh;											///< the build panel (bottom right: the sidebar's)
		Int radarX, radarY, radarS;
		Int slotX, slotY, slotW, slotH;					///< the radar's panel's column: its slots (the buttons)
		Int topX, topY, topS;										///< ... and its top square
		Real s;																	///< the panel's scale (screen pixels to its art's)
		Int px, py, pw, ph;											///< the panel
		Int tierX, tierY, tierW, tierH, tierLabelH;	///< the tier bar
	};

	/// a window of Zero Hour's bar the HUD has moved, and where it was
	struct Moved
	{
		GameWindow *win;
		GameWindow *parent;
		Int x, y, w, h;
	};

	/// one kind in the selection
	struct Group
	{
		const ThingTemplate *kind;
		Int count;
		Real health;		///< their health over their most, together
	};

	/// the faction's pictures (GDI's on America's slots, Nod's on China's)
	struct Art
	{
		const Image *panel, *bar, *slot, *tier, *tierFill, *emblem;
		const Image *radarFrame;			///< C&C4's bottom left panel
		const Image *plateOff, *plateOn, *plateHover, *grid;	///< the sidebar's (C&C4's build panel)
		const Image *rank[4];
		Color accent, accentDim, text, textDim;
	};

	Bool s_on = FALSE;
	Bool s_hidden = FALSE;
	GameWindow *s_column = nullptr;		///< the radar, the money and power, the buttons
	GameWindow *s_panel = nullptr;		///< the selection panel
	GameWindow *s_tier = nullptr;			///< the tier bar
	GameWindow *s_hold = nullptr;			///< hidden: the command buttons the HUD does not show
	GameWindow *s_master = nullptr;		///< Zero Hour's bar
	ICoord2D s_masterAt;
	GameWindow *s_shortcut = nullptr;	///< the support powers' bar
	ICoord2D s_shortcutAt;
	std::vector<Moved> s_moved;
	std::vector<Int> s_row;						///< the command buttons for the sidebar's Orders tab, by index
	std::vector<Int> s_slots;					///< ... and in the panel's ability slots
	std::vector<Group> s_groups;
	Int s_selected = 0;
	ObjectID s_viewed = INVALID_ID;		///< the one object shown (one selected)
	Int s_hoverButton = -1;
	Int s_hoverGroup = -1;
	/// Tiberium Project @feature the selection panel (the user's design, 1/12): the lit kind of several (its abilities and
	/// portrait shown, Tab for the next), the page of cards shown, and a structure's own buttons on its card (Zero Hour's
	/// command windows by index, their labels)
	const ThingTemplate *s_activeKind = nullptr;
	Int s_groupPage = 0;
	Bool s_tabDown = FALSE;
	std::vector<Int> s_structureButtons;
	// Tiberium Project @feature the stance buttons (in the sidebar's Orders tab): the stances the selected units can take
	// between them, the one they are all in (-1: mixed or none), the one under the mouse (tests: its line)
	UnsignedInt s_stanceMask = 0;
	Int s_stanceCommon = -1;
	Int s_hoverStance = -1;
	DisplayString *s_name = nullptr;
	DisplayString *s_text = nullptr;
	DisplayString *s_body = nullptr;
	Int s_fontHeight = 0;
	std::map<const ThingTemplate *, const CommandButton *> s_buildButtons;

	/// Tiberium Project @feature the cog tab's powers: a faction without General's Points (the Tiberium factions) has its
	/// powers (its buildings' or its Support Crawler's: its shortcut command set) drawn by the HUD in the sidebar's cells,
	/// each with its price and its countdown; a side with them, Zero Hour's shortcut buttons moved there
	struct PowerEntry
	{
		const CommandButton *button;
		const SpecialPowerTemplate *power;
		ObjectID source;
		Real ready;							///< 0..1
		UnsignedInt readyFrame;
		Bool off;								///< its source is switched off (no power, hacked, EMP)
	};
	std::vector<PowerEntry> s_powerList;
	UnsignedInt s_powerListFrame = 0xFFFFFFFFu;
	Int s_shortcutShown = 0;				///< a side with General's Points: its shortcut buttons up now (in the cog tab)

	/// Tiberium Project @feature C&C4's DEPLOY MCV and DECOMMISSION, on the radar panel's column (TiberiumStartView's)
	GameWindow *s_crawler = nullptr;
	Int s_hoverCrawler = -1;

	/// Tiberium Project @feature the jukebox (top right): C&C4's music as it follows the game, the tracks it can
	/// play now (the theme's calm ones, the fight set's, the winning one), a pick of the player's, the theme
	enum
	{
		JUKEBOX_HEADER = 1000,
		JUKEBOX_NEXT,
		JUKEBOX_THEME,
		JUKEBOX_HOLD
	};
	GameWindow *s_jukebox = nullptr;
	Bool s_jukeboxOpen = FALSE;
	Int s_hoverJukebox = -1;				///< a row of the list (its entry), or one of the parts above

	//-----------------------------------------------------------------------------------------------
	Player *localPlayer()
	{
		return ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
	}

	//-----------------------------------------------------------------------------------------------
	Bool isNod()
	{
		const Player *me = localPlayer();
		return me != nullptr && ( me->getSide().compareNoCase( "China" ) == 0 || me->getBaseSide().compareNoCase( "China" ) == 0 );
	}

	//-----------------------------------------------------------------------------------------------
	const Image *findImage( const char *base, const char *side )
	{
		if( TheMappedImageCollection == nullptr )
			return nullptr;
		AsciiString name;
		name.format( "%s%s", base, side );
		return TheMappedImageCollection->findImageByName( name );
	}

	//-----------------------------------------------------------------------------------------------
	void getArt( Art *a )
	{
		const Bool nod = isNod();
		const char *side = nod ? "Nod" : "GDI";
		a->panel = findImage( "TibHUD_Panel", side );
		a->bar = findImage( "TibHUD_Bar", side );
		a->slot = findImage( "TibHUD_Slot", side );
		a->tier = findImage( "TibHUD_Tier", side );
		a->tierFill = findImage( "TibHUD_TierFill", side );
		a->emblem = findImage( "TibHUD_Emblem", side );
		a->radarFrame = findImage( "TibHUD_RadarFrame", side );
		a->plateOff = findImage( "TibHUD_Plate", nod ? "NodOff" : "GDIOff" );
		a->plateOn = findImage( "TibHUD_Plate", nod ? "NodOn" : "GDIOn" );
		a->plateHover = findImage( "TibHUD_Plate", "Hover" );
		a->grid = findImage( "TibHUD_Grid", side );
		a->rank[0] = nullptr;
		for( Int i = 1; i < 4; ++i )
		{
			AsciiString base;
			base.format( "TibHUD_Rank%s", side );
			a->rank[i] = findImage( base.str(), i == 1 ? "1" : ( i == 2 ? "2" : "3" ) );
		}
		a->accent = nod ? GameMakeColor( 230, 50, 40, 255 ) : GameMakeColor( 70, 200, 245, 255 );
		a->accentDim = nod ? GameMakeColor( 110, 20, 20, 220 ) : GameMakeColor( 20, 70, 110, 220 );
		a->text = GameMakeColor( 232, 244, 250, 255 );
		a->textDim = nod ? GameMakeColor( 230, 150, 140, 255 ) : GameMakeColor( 120, 200, 235, 255 );
	}

	//-----------------------------------------------------------------------------------------------
	/// Tiberium Project @feature (11.29) the layout for a screen of sw by sh at an interface scale (the layout audit asks for
	/// screens other than this one)
	void computeLayoutFor( HUDLayout *L, Int sw, Int sh, Real scale )
	{
		L->sw = sw;
		L->sh = sh;
		// Tiberium Project @feature C&C4's layout: its screen is 768 of its units tall; the radar's panel, the
		// selection panel and the build panel side by side along the bottom must fit across. Tiberium Project @feature
		// (11.29) times the player's interface scale; still no wider than that, and the bottom panels no taller than
		// 45% of the screen
		Real b = scale * sh / BAR_REF_H;
		const Real across = sw / ( 2.0f * BAR_W + SELECTION_W );
		if( b > across )
			b = across;
		if( b * BAR_H > 0.45f * sh )
			b = 0.45f * sh / BAR_H;
		// (never smaller than C&C4's at 720 lines, where the text is 9 pixels, the least it is drawn at: a smaller scale
		// left it larger than its boxes; a screen too narrow for that still has the panels fit across)
		b = max( b, min( 720.0f / BAR_REF_H, across ) );
		L->b = b;
		L->gap = max( 2, (Int)( 2.0f * b ) );
		// the radar's panel, bottom left
		L->lw = (Int)( BAR_W * b );
		L->lh = (Int)( BAR_H * b );
		L->lx = 0;
		L->ly = sh - L->lh;
		L->radarX = L->lx + (Int)( RADAR_X * b );
		L->radarY = L->ly + (Int)( RADAR_Y * b );
		L->radarS = (Int)( RADAR_S * b );
		L->topX = L->lx + (Int)( COLUMN_TOP_X * b );
		L->topY = L->ly + (Int)( COLUMN_TOP_Y * b );
		L->topS = (Int)( COLUMN_TOP_S * b );
		L->slotX = L->lx + (Int)( COLUMN_X * b );
		L->slotY = L->ly + (Int)( COLUMN_Y * b );
		L->slotW = (Int)( COLUMN_W * b );
		L->slotH = (Int)( COLUMN_H * b / 4.0f );
		// the build panel, bottom right (the sidebar draws it)
		L->rw = L->lw;
		L->rh = L->lh;
		L->rx = sw - L->rw;
		L->ry = sh - L->rh;
		// the tier bar, at the bottom in the middle (C&C4's experience bar; its art is 469 by 21)
		L->tierW = (Int)( 469.0f * b );
		L->tierH = max( 8, (Int)( 21.0f * b ) );
		L->tierX = ( sw - L->tierW ) / 2;
		L->tierY = sh - L->tierH - max( 1, (Int)( 2.0f * b ) );
		L->tierLabelH = 0;
		// the selection panel above it, C&C4's size
		L->s = b;
		L->pw = (Int)( ART_W * b );
		L->ph = (Int)( ART_H * b );
		L->px = ( sw - L->pw ) / 2;
		L->py = L->tierY - L->ph - L->gap;
	}

	void computeLayout( HUDLayout *L )
	{
		computeLayoutFor( L, TheDisplay->getWidth(), TheDisplay->getHeight(), TiberiumSettings::getInterfaceScale() );
	}

	//-----------------------------------------------------------------------------------------------
	/** an ability slot's rectangle (in the panel, at its right) */
	void slotRect( const HUDLayout &L, Int i, Int *x, Int *y, Int *w, Int *h )
	{
		*x = L.px + (Int)( 408.0f * L.s );
		*y = L.py + (Int)( ( 17.0f + 40.0f * i ) * L.s );
		*w = (Int)( 48.0f * L.s );
		*h = (Int)( 38.0f * L.s );
	}

	//-----------------------------------------------------------------------------------------------
	void portraitRect( const HUDLayout &L, Int *x, Int *y, Int *size )
	{
		*x = L.px + (Int)( 16.0f * L.s );
		*y = L.py + (Int)( 24.0f * L.s );
		*size = (Int)( 94.0f * L.s );
	}

	//-----------------------------------------------------------------------------------------------
	/** a kind's card (several kinds selected), by its place on the page: right of the lit kind's portrait */
	void groupRect( const HUDLayout &L, Int slot, Int *x, Int *y, Int *size )
	{
		*size = (Int)( 42.0f * L.s );
		*x = L.px + (Int)( ( 120.0f + 46.0f * ( slot % GROUPS_PER_LINE ) ) * L.s );
		*y = L.py + (Int)( ( 34.0f + 46.0f * ( slot / GROUPS_PER_LINE ) ) * L.s );
	}

	/// Tiberium Project @feature the cards' page arrows, at the header's right (0 the page before, 1 the next)
	void pageRect( const HUDLayout &L, Int next, Int *x, Int *y, Int *size )
	{
		*size = (Int)( 16.0f * L.s );
		*x = L.px + (Int)( ( next ? 382.0f : 330.0f ) * L.s );
		*y = L.py + (Int)( 12.0f * L.s );
	}

	/// Tiberium Project @feature a structure's own buttons on its card, along its foot
	void structureButtonRect( const HUDLayout &L, Int i, Int *x, Int *y, Int *w, Int *h )
	{
		*w = (Int)( 60.0f * L.s );
		*h = (Int)( 20.0f * L.s );
		*x = L.px + (Int)( ( 120.0f + 64.0f * i ) * L.s );
		*y = L.py + (Int)( 116.0f * L.s );
	}

	Int groupPages()
	{
		return max( 1, ( (Int)s_groups.size() + GROUPS_PER_PAGE - 1 ) / GROUPS_PER_PAGE );
	}

	//-----------------------------------------------------------------------------------------------
	void buttonRect( const HUDLayout &L, Int i, Int *x, Int *y, Int *w, Int *h )
	{
		// the radar's panel's column: the menu, idle worker, beacon and general's buttons in its four slots, the
		// zones' in its top square
		const Int inset = max( 1, (Int)( 3.0f * L.b ) );
		if( i >= BUTTON_ZONES )
		{
			*x = L.topX + inset;
			*y = L.topY + inset;
			*w = L.topS - 2 * inset;
			*h = L.topS - 2 * inset;
			return;
		}
		*x = L.slotX + inset;
		*y = L.slotY + i * L.slotH + inset;
		*w = L.slotW - 2 * inset;
		*h = L.slotH - 2 * inset;
	}

	//-----------------------------------------------------------------------------------------------
	void ensureStrings( const HUDLayout &L )
	{
		// (Tiberium Project @tweak 11.29: the fonts by the HUD's scale, which the interface scale changes as well)
		const Int key = (Int)( L.b * 1000.0f + 0.5f );
		if( s_name != nullptr && s_fontHeight == key )
			return;
		s_fontHeight = key;
		if( s_name == nullptr )
		{
			s_name = TheDisplayStringManager->newDisplayString();
			s_text = TheDisplayStringManager->newDisplayString();
			s_body = TheDisplayStringManager->newDisplayString();
		}
		const Int nameSize = max( 11, (Int)( 15.0f * L.s ) ), textSize = max( 9, (Int)( 9.5f * L.s ) );
		s_name->setFont( TheFontLibrary->getFont( AsciiString( "Arial" ), nameSize, TRUE ) );
		s_text->setFont( TheFontLibrary->getFont( AsciiString( "Arial" ), textSize, TRUE ) );
		s_body->setFont( TheFontLibrary->getFont( AsciiString( "Arial" ), textSize, FALSE ) );
	}

	//-----------------------------------------------------------------------------------------------
	void drawText( DisplayString *s, const UnicodeString &text, Int x, Int y, Color color )
	{
		s->setText( text );
		s->draw( x, y, color, GameMakeColor( 0, 0, 0, 200 ) );
	}

	//-----------------------------------------------------------------------------------------------
	UnicodeString plain( const char *text )
	{
		UnicodeString u;
		u.translate( AsciiString( text ) );
		return u;
	}

	//-----------------------------------------------------------------------------------------------
	/** a thing's name: its display name, else its template's */
	UnicodeString nameOf( const ThingTemplate *t )
	{
		UnicodeString name = t->getDisplayName();
		if( name.isEmpty() )
			name.translate( t->getName() );
		return name;
	}

	//-----------------------------------------------------------------------------------------------
	/** the button that builds a kind (its description and picture) */
	const CommandButton *buildButtonOf( const ThingTemplate *t )
	{
		std::map<const ThingTemplate *, const CommandButton *>::const_iterator it = s_buildButtons.find( t );
		if( it != s_buildButtons.end() )
			return it->second;
		const CommandButton *found = nullptr;
		for( const CommandButton *b = TheControlBar->getCommandButtons(); b != nullptr && found == nullptr; b = b->getNext() )
		{
			const GUICommandType type = b->getCommandType();
			const ThingTemplate *thing = b->getThingTemplate();
			if( ( type == GUI_COMMAND_UNIT_BUILD || type == GUI_COMMAND_DOZER_CONSTRUCT ) && thing != nullptr && thing->isEquivalentTo( t ) )
				found = b;
		}
		s_buildButtons[t] = found;
		return found;
	}

	//-----------------------------------------------------------------------------------------------
	// Tiberium Project @feature (11.26) the card's lines from C&C4's info panel: what is in force on the unit (chips), the
	// upgrades it has (their pictures, as C&C4's unit cards show refire, range and speed), the units of the player's that
	// counter an enemy (C&C4's "DEFENSE COUNTER UNITS:"), and what a transport carries ("CONTAINED UNITS:")
	//-----------------------------------------------------------------------------------------------
	struct Chip
	{
		UnicodeString text;
		Color color;
	};

	/// what is in force on it: C&C4's buff kinds (its pips' meaning), what disables it, its stealth
	void statusChips( const Object *obj, std::vector<Chip> *out )
	{
		out->clear();
		const Color good = GameMakeColor( 40, 110, 200, 225 ), bad = GameMakeColor( 175, 45, 35, 225 ), neutral = GameMakeColor( 70, 82, 92, 225 );
		Chip c;
		if( obj->hasAttributeModifiers() )
		{
			static const struct { AttributeModifierBuff buff; const char *label; const wchar_t *english; Bool good; } BUFFS[] = {
				{ MODIFIER_BUFF_OFFENSE_POSITIVE, "GUI:TiberiumChipAttackUp", L"Attack up", TRUE },
				{ MODIFIER_BUFF_DEFENSE_POSITIVE, "GUI:TiberiumChipDefenseUp", L"Defense up", TRUE },
				{ MODIFIER_BUFF_OFFENSE_NEGATIVE, "GUI:TiberiumChipAttackDown", L"Attack down", FALSE },
				{ MODIFIER_BUFF_DEFENSE_NEGATIVE, "GUI:TiberiumChipDefenseDown", L"Defense down", FALSE } };
			const UnsignedInt kinds = obj->getAttributeModifierBuffs();
			for( size_t i = 0; i < sizeof( BUFFS ) / sizeof( BUFFS[0] ); ++i )
			{
				if( ( kinds & ( 1u << BUFFS[i].buff ) ) == 0 )
					continue;
				c.text = TiberiumTooltip::text( BUFFS[i].label, BUFFS[i].english );
				c.color = BUFFS[i].good ? good : bad;
				out->push_back( c );
			}
		}
		const DisabledMaskType flags = obj->getDisabledFlags();
		static const struct { DisabledType type; const char *label; const wchar_t *english; } DISABLED[] = {
			{ DISABLED_UNDERPOWERED, "GUI:TiberiumChipNoPower", L"No power" }, { DISABLED_EMP, "GUI:TiberiumChipEMP", L"EMP" },
			{ DISABLED_HACKED, "GUI:TiberiumChipHacked", L"Hacked" }, { DISABLED_SUBDUED, "GUI:TiberiumChipSubdued", L"Subdued" },
			{ DISABLED_PARALYZED, "GUI:TiberiumChipParalyzed", L"Paralyzed" } };
		for( size_t i = 0; i < sizeof( DISABLED ) / sizeof( DISABLED[0] ); ++i )
		{
			if( !flags.test( DISABLED[i].type ) )
				continue;
			c.text = TiberiumTooltip::text( DISABLED[i].label, DISABLED[i].english );
			c.color = bad;
			out->push_back( c );
		}
		if( obj->testStatus( OBJECT_STATUS_STEALTHED ) )
		{
			const Bool seen = obj->testStatus( OBJECT_STATUS_DETECTED );
			c.text = seen ? TiberiumTooltip::text( "GUI:TiberiumChipDetected", L"Detected" ) : TiberiumTooltip::text( "GUI:TiberiumChipStealthed", L"Stealthed" );
			c.color = seen ? bad : neutral;
			out->push_back( c );
		}
	}

	/// an upgrade's picture: that of a button that buys it (C&C4's upgrades have theirs on their buttons only), else its own
	/// (Zero Hour's default upgrade gives every upgrade a stand-in picture of its own)
	const Image *upgradeImage( const UpgradeTemplate *up )
	{
		static std::map<const UpgradeTemplate *, const Image *> s_upgradeImages;
		std::map<const UpgradeTemplate *, const Image *>::const_iterator it = s_upgradeImages.find( up );
		if( it != s_upgradeImages.end() )
			return it->second;
		const Image *found = nullptr;
		for( const CommandButton *b = TheControlBar->getCommandButtons(); b != nullptr && found == nullptr; b = b->getNext() )
			if( ( b->getCommandType() == GUI_COMMAND_PLAYER_UPGRADE || b->getCommandType() == GUI_COMMAND_OBJECT_UPGRADE )
					&& b->getUpgradeTemplate() == up )
				found = b->getButtonImage();
		if( found == nullptr )
			found = up->getButtonImage();
		s_upgradeImages[up] = found;
		return found;
	}

	/// whether one of its upgrade modules has answered to that upgrade (Object::affectedByUpgrade asks whether one still would:
	/// no once it has); not one that needs no upgrade at all (it answers to any, having none to wait for)
	Bool answeredTo( const Object *obj, const UpgradeTemplate *up )
	{
		const UpgradeMaskType none;
		for( BehaviorModule **m = obj->getBehaviorModules(); *m != nullptr; ++m )
		{
			const UpgradeModuleInterface *u = (*m)->getUpgrade();
			if( u != nullptr && u->isAlreadyUpgraded() && !u->testUpgradeConditions( none ) && u->testUpgradeConditions( up->getUpgradeMask() ) )
				return TRUE;
		}
		return FALSE;
	}

	/// the upgrades it has that changed it (an object's own, its player's that it answered to), C&C4's tech tiers left out;
	/// their pictures (one each picture), and for the test's log their names
	void upgradeImages( const Object *obj, std::vector<const Image *> *out, std::string *names = nullptr )
	{
		out->clear();
		const Player *owner = obj->getControllingPlayer();
		if( owner == nullptr || TheUpgradeCenter == nullptr )
			return;
		for( const UpgradeTemplate *up = TheUpgradeCenter->firstUpgradeTemplate(); up != nullptr; up = up->friend_getNext() )
		{
			const Bool has = up->getUpgradeType() == UPGRADE_TYPE_PLAYER ? owner->hasUpgradeComplete( up ) : obj->hasUpgrade( up );
			if( !has || !answeredTo( obj, up ) || strstr( up->getUpgradeName().str(), "Tech_Up_Rank" ) != nullptr )
				continue;
			const Image *image = upgradeImage( up );
			if( names != nullptr )
			{
				*names += names->empty() ? "" : " ";
				*names += up->getUpgradeName().str();
				*names += image != nullptr ? std::string( "=" ) + image->getName().str() : std::string( "(no picture)" );
			}
			if( image != nullptr && std::find( out->begin(), out->end(), image ) == out->end() )
				out->push_back( image );
		}
	}

	/// the player's units that counter it: a weapon of theirs of a kind its armour is weak to (C&C4's CombatChain: the
	/// weapon's CounterCategory among the armour's CounteredBy), among what the player's producers make now
	void counterUnits( const Object *obj, std::vector<const ThingTemplate *> *out )
	{
		out->clear();
		const BodyModuleInterface *body = obj->getBodyModule();
		const ArmorTemplate *armor = body != nullptr ? body->getCurrentArmorTemplate() : nullptr;
		if( armor == nullptr || armor->m_counteredBy == 0 )
			return;
		std::vector<const ThingTemplate *> kinds;
		TiberiumSidebar::getUnitKinds( &kinds );
		for( size_t k = 0; k < kinds.size(); ++k )
		{
			const WeaponTemplateSetVector &sets = kinds[k]->getWeaponTemplateSets();
			Bool counters = FALSE;
			for( size_t i = 0; i < sets.size() && !counters; ++i )
				for( Int slot = 0; slot < WEAPONSLOT_COUNT && !counters; ++slot )
				{
					const WeaponTemplate *w = sets[i].getNth( (WeaponSlotType)slot );
					counters = w != nullptr && w->getCounterCategory() >= 0 && ( armor->m_counteredBy & ( 1u << w->getCounterCategory() ) ) != 0;
				}
			if( counters )
				out->push_back( kinds[k] );
		}
	}

	/// C&C4's caption over the counters, by the player's class ("DEFENSE COUNTER UNITS:"; Offense is "Heavy" in its labels)
	static const struct { const char *word; const char *label; const wchar_t *english; } COUNTER_CLASSES[] = {
		{ "Offense", "GUI:SelectionDetails_CountersCaption_Heavy", L"OFFENSE COUNTER UNITS:" },
		{ "Defense", "GUI:SelectionDetails_CountersCaption_Defense", L"DEFENSE COUNTER UNITS:" },
		{ "Support", "GUI:SelectionDetails_CountersCaption_Support", L"SUPPORT COUNTER UNITS:" } };

	/// the player's C&C4 class among COUNTER_CLASSES, by the first word of its chosen Crawler's name; -1: none
	Int counterClass()
	{
		Player *me = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
		const Int chosen = me != nullptr ? TiberiumStart::getChosen( me ) : -1;
		const ThingTemplate *crawler = chosen >= 0 ? TiberiumStart::getChoice( me, chosen ) : nullptr;
		if( crawler == nullptr )
			return -1;
		AsciiString name, word;
		name.translate( crawler->getDisplayName() );
		const char *n = name.str();
		while( *n != 0 && *n != ' ' )
			word.concat( *n++ );
		for( size_t i = 0; i < sizeof( COUNTER_CLASSES ) / sizeof( COUNTER_CLASSES[0] ); ++i )
			if( word.compareNoCase( COUNTER_CLASSES[i].word ) == 0 )
				return (Int)i;
		return -1;
	}

	UnicodeString counterCaption()
	{
		const Int k = counterClass();
		if( k >= 0 )
			return TiberiumTooltip::text( COUNTER_CLASSES[k].label, COUNTER_CLASSES[k].english );
		return TiberiumTooltip::text( "GUI:TiberiumCountersCaption", L"COUNTER UNITS:" );
	}

	/** whether the card lists its counters: an enemy whose armour has counters (C&C4's data); as one of C&C4's classes any
		enemy, and a hub or Uplink Tower not the player's or an ally's, as C&C4 shows them (an empty row when none counters
		it, as for a hub) */
	Bool countersShown( const Object *obj )
	{
		const Player *me = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
		if( me == nullptr || obj->getTeam() == nullptr )
			return FALSE;
		const Relationship r = me->getRelationship( obj->getTeam() );
		const BodyModuleInterface *body = obj->getBodyModule();
		const ArmorTemplate *armor = body != nullptr ? body->getCurrentArmorTemplate() : nullptr;
		if( r == ENEMIES && armor != nullptr && armor->m_counteredBy != 0 )
			return TRUE;
		if( counterClass() < 0 || obj->getControllingPlayer() == me )
			return FALSE;
		return r == ENEMIES || ( r != ALLIES && TiberiumZoneNodeUpdate::isNode( obj ) );
	}

	//-----------------------------------------------------------------------------------------------
	const Image *portraitOf( const ThingTemplate *t )
	{
		const Image *image = t->getSelectedPortraitImage();
		if( image == nullptr )
			image = t->getButtonImage();
		if( image == nullptr )
		{
			const CommandButton *b = buildButtonOf( t );
			image = b != nullptr ? b->getButtonImage() : nullptr;
		}
		return image;
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature (11.26) what is in force on it (chips: blue for a buff, red for a debuff or what disables it,
		grey for its stealth) and the upgrades it has (their pictures), a row at y; the y under it (y itself: nothing) */
	Int drawChipRow( const Art &a, const Object *obj, Int x, Int y, Int right, Real s )
	{
		std::vector<Chip> chips;
		statusChips( obj, &chips );
		std::vector<const Image *> ups;
		upgradeImages( obj, &ups );
		if( chips.empty() && ups.empty() )
			return y;
		const Int h = max( 12, (Int)( 16.0f * s ) ), pad = max( 2, (Int)( 4.0f * s ) ), gap = max( 2, (Int)( 4.0f * s ) );
		const Int icon = max( 16, (Int)( 22.0f * s ) );	// (an upgrade's picture a little taller than a chip)
		const Int rowH = ups.empty() ? h : max( h, icon );
		Int cx = x;
		for( size_t i = 0; i < chips.size(); ++i )
		{
			s_text->setText( chips[i].text );
			const Int w = s_text->getWidth() + 2 * pad;
			if( cx + w > right )
				break;
			const Int cy = y + ( rowH - h ) / 2;
			TheDisplay->drawFillRect( cx, cy, w, h, chips[i].color );
			drawText( s_text, chips[i].text, cx + pad, cy + ( h - s_text->getFont()->height ) / 2, 0xFFFFFFFF );
			cx += w + gap;
		}
		for( size_t i = 0; i < ups.size() && cx + icon <= right; ++i )
		{
			TheDisplay->drawImage( ups[i], cx, y, cx + icon, y + icon );
			TheDisplay->drawOpenRect( cx, y, icon, icon, 1.0f, a.accentDim );
			cx += icon + gap;
		}
		return y + rowH + (Int)( 4.0f * s );
	}

	/// a kind's picture for the card's rows: its build button's, else its own, else its portrait
	const Image *pictureOf( const ThingTemplate *t )
	{
		const CommandButton *b = buildButtonOf( t );
		if( b != nullptr && b->getButtonImage() != nullptr )
			return b->getButtonImage();
		return t->getButtonImage() != nullptr ? t->getButtonImage() : portraitOf( t );
	}

	/** Tiberium Project @feature (11.26) an enemy's counters (countersShown; the caption by the player's class, an empty row
		when none of the player's units counters it, as C&C4 shows a hub), else what it carries: a caption and a row of
		pictures at *y, *y moved under them; whether it drew (the card then leaves its description out) */
	Bool drawPictureRow( const Art &a, const Object *obj, Int x, Int *y, Int right, Real s )
	{
		UnicodeString caption;
		std::vector<const ThingTemplate *> kinds;
		if( countersShown( obj ) )
		{
			counterUnits( obj, &kinds );
			caption = counterCaption();
		}
		else if( obj->getContain() != nullptr && obj->getContain()->getContainCount() > 0 && obj->getContain()->getContainedItemsList() != nullptr )
		{
			const ContainedItemsList *items = obj->getContain()->getContainedItemsList();
			for( ContainedItemsList::const_iterator it = items->begin(); it != items->end(); ++it )
				if( *it != nullptr )
					kinds.push_back( (*it)->getTemplate() );
			caption = TiberiumTooltip::text( "GUI:SelectionDetails_ContainedUnitsCaption", L"CONTAINED UNITS:" );
		}
		if( caption.isEmpty() )
			return FALSE;
		drawText( s_text, caption, x, *y, a.text );
		*y += s_text->getFont()->height + 2;
		const Int size = max( 14, (Int)( 26.0f * s ) ), gap = max( 2, (Int)( 3.0f * s ) );
		Int cx = x;
		for( size_t i = 0; i < kinds.size() && cx + size <= right; ++i )
		{
			const Image *image = pictureOf( kinds[i] );
			TheDisplay->drawFillRect( cx, *y, size, size, GameMakeColor( 2, 8, 14, 200 ) );
			if( image != nullptr )
				TheDisplay->drawImage( image, cx + 1, *y + 1, cx + size - 1, *y + size - 1 );
			TheDisplay->drawOpenRect( cx, *y, size, size, 1.0f, a.accentDim );
			cx += size + gap;
		}
		*y += size + (Int)( 4.0f * s );
		return TRUE;
	}

	//-----------------------------------------------------------------------------------------------
	/** what an object is, in a few words (and whose, when not the player's) */
	UnicodeString kindLine( const Object *obj )
	{
		const ThingTemplate *t = obj->getTemplate();
		const char *kind = "Unit";
		if( t->isKindOf( KINDOF_STRUCTURE ) )
			kind = "Structure";
		else if( t->isKindOf( KINDOF_HARVESTER ) )
			kind = "Harvester";
		else if( t->isKindOf( KINDOF_DOZER ) )
			kind = "Builder";
		else if( t->isKindOf( KINDOF_INFANTRY ) )
			kind = "Infantry";
		else if( t->isKindOf( KINDOF_AIRCRAFT ) )
			kind = "Aircraft";
		else if( t->isKindOf( KINDOF_VEHICLE ) )
			kind = "Vehicle";
		UnicodeString line = plain( kind );
		const Player *me = localPlayer();
		const Player *owner = obj->getControllingPlayer();
		if( me != nullptr && owner != nullptr && owner != me && obj->getTeam() != nullptr )
		{
			const Relationship r = me->getRelationship( obj->getTeam() );
			line.concat( r == ENEMIES ? L"  \x00B7  Enemy" : ( r == ALLIES ? L"  \x00B7  Ally" : L"  \x00B7  Neutral" ) );
		}
		const ContainModuleInterface *contain = obj->getContain();
		if( contain != nullptr && contain->getContainMax() > 0 && owner == me )
		{
			UnicodeString carry;
			carry.format( L"  \x00B7  %d / %d inside", (Int)contain->getContainCount(), (Int)contain->getContainMax() );
			line.concat( carry );
		}
		return line;
	}

	//-----------------------------------------------------------------------------------------------
	/** a framed bar (C&C4's): its frame, filled to frac */
	void drawBar( const Image *frame, Int x, Int y, Int w, Int h, Real frac, Color fill )
	{
		if( frac < 0.0f )
			frac = 0.0f;
		if( frac > 1.0f )
			frac = 1.0f;
		const Int inset = max( 1, h / 7 );
		if( frame != nullptr )
			TheDisplay->drawImage( frame, x, y, x + w, y + h );
		else
			TheDisplay->drawOpenRect( x, y, w, h, 1.0f, fill );
		const Int fw = (Int)( ( w - 2 * inset ) * frac );
		if( fw > 0 )
			TheDisplay->drawFillRect( x + inset, y + inset, fw, h - 2 * inset, fill );
	}

	//-----------------------------------------------------------------------------------------------
	/** a C&C4-like button: a dark plate, the faction's outline, its label */
	void drawPlate( const Art &a, Int x, Int y, Int w, Int h, const UnicodeString &label, Bool on, Bool hover, Bool lit )
	{
		if( a.plateOff != nullptr && a.plateOn != nullptr && a.plateHover != nullptr )
		{
			// C&C4's plate: lit is the bright one, the cursor's the yellow, a button Zero Hour has off dimmed
			const Image *plate = hover ? a.plateHover : ( lit ? a.plateOn : a.plateOff );
			TheDisplay->drawImage( plate, x, y, x + w, y + h, on ? 0xFFFFFFFF : GameMakeColor( 255, 255, 255, 90 ) );
		}
		else
		{
			const Color back = lit ? a.accentDim : GameMakeColor( 8, 16, 24, 220 );
			TheDisplay->drawFillRect( x, y, w, h, back );
			TheDisplay->drawOpenRect( x - 1, y - 1, w + 2, h + 2, 1.0f, GameMakeColor( 0, 0, 0, 120 ) );
			TheDisplay->drawOpenRect( x, y, w, h, hover ? 2.0f : 1.0f, on ? a.accent : GameMakeColor( 60, 70, 78, 255 ) );
		}
		s_text->setText( label );
		Int tw = 0, th = 0;
		s_text->getSize( &tw, &th );
		drawText( s_text, label, x + ( w - tw ) / 2, y + ( h - th ) / 2, on ? ( hover ? GameMakeColor( 255, 255, 255, 255 ) : a.textDim )
			: GameMakeColor( 90, 96, 102, 255 ) );
	}

	//-----------------------------------------------------------------------------------------------
	GameWindow *findWindow( const char *name )
	{
		return TheWindowManager->winGetWindowFromId( nullptr, TheNameKeyGenerator->nameToKey( name ) );
	}

	//-----------------------------------------------------------------------------------------------
	/** the column's buttons: whether Zero Hour has them up now */
	Bool powersWanted();
	void collectPowers();

	Bool buttonUsable( Int i )
	{
		if( i == BUTTON_ZONES )
			return TiberiumZoneView::isAvailable();
		if( i == 3 && powersWanted() )
		{
			// (Tiberium Project: the Powers button, in the general's place: the command bar's cog tab, while there are powers)
			collectPowers();
			return !s_powerList.empty();
		}
		GameWindow *win = findWindow( BUTTON_WINDOWS[i] );
		return win != nullptr && !win->winIsHidden() && win->winGetEnabled();
	}

	//-----------------------------------------------------------------------------------------------
	/** a click on one of Zero Hour's buttons, as if it were clicked */
	Bool pressButton( Int i )
	{
		if( i == BUTTON_ZONES )
		{
			if( !TiberiumZoneView::isAvailable() )
				return FALSE;
			TiberiumZoneView::toggle();
			return TRUE;
		}
		if( i == 3 && powersWanted() )
		{
			// Tiberium Project @feature a faction without General's Points: the command bar turns to its cog tab
			TiberiumSidebar::openPowers();
			return TRUE;
		}
		GameWindow *win = findWindow( BUTTON_WINDOWS[i] );
		if( win == nullptr || win->winIsHidden() || !win->winGetEnabled() )
			return FALSE;
		TheWindowManager->winSendSystemMsg( win->winGetOwner(), GBM_SELECTED, (WindowMsgData)win, 0 );
		return TRUE;
	}

	//-----------------------------------------------------------------------------------------------
	/** the player's tier (C&C4's Tech Up upgrades: 1 to 3) and how far the next is researched (-1: not);
		a game without them: the general's rank and the way to the next */
	Int tierOf( Real *progress, Bool *isTier )
	{
		*progress = -1.0f;
		*isTier = FALSE;
		Player *me = localPlayer();
		if( me == nullptr )
			return 1;
		const UpgradeTemplate *up[2] = { TheUpgradeCenter != nullptr ? TheUpgradeCenter->findUpgrade( "C4Up_Upgrade_Tech_Up_Rank1" ) : nullptr,
			TheUpgradeCenter != nullptr ? TheUpgradeCenter->findUpgrade( "C4Up_Upgrade_Tech_Up_Rank2" ) : nullptr };
		if( up[0] != nullptr )
		{
			*isTier = TRUE;
			Int tier = 1;
			for( Int i = 0; i < 2; ++i )
				if( up[i] != nullptr && me->hasUpgradeComplete( up[i] ) )
					tier = i + 2;
			const UpgradeTemplate *next = tier < 3 ? up[tier - 1] : nullptr;
			if( next != nullptr && me->hasUpgradeInProduction( next ) )
			{
				struct Find { const UpgradeTemplate *up; Real percent;
					static void each( Object *obj, void *data )
					{
						Find *f = (Find *)data;
						ProductionUpdateInterface *pu = obj->getProductionUpdateInterface();
						for( const ProductionEntry *e = pu != nullptr ? pu->firstProduction() : nullptr; e != nullptr; e = pu->nextProduction( e ) )
							if( e->getProductionType() == PRODUCTION_UPGRADE && e->getProductionUpgrade() == f->up && e->getPercentComplete() > f->percent )
								f->percent = e->getPercentComplete();
					} };
				Find f = { next, 0.0f };
				me->iterateObjects( Find::each, &f );
				*progress = f.percent / 100.0f;
			}
			else if( tier == 3 )
				*progress = 1.0f;
			return tier;
		}
		const Int down = me->getSkillPointsLevelDown(), upTo = me->getSkillPointsLevelUp();
		*progress = upTo > down ? (Real)( me->getSkillPoints() - down ) / (Real)( upTo - down ) : 1.0f;
		return max( 1, me->getRankLevel() );
	}

	//-----------------------------------------------------------------------------------------------
	/** the selection, as kinds */
	void collectSelection()
	{
		s_groups.clear();
		s_selected = 0;
		s_viewed = INVALID_ID;
		s_stanceMask = 0;
		s_stanceCommon = -1;
		Bool stanceSeen = FALSE;
		const DrawableList *selected = TheInGameUI->getAllSelectedDrawables();
		for( DrawableList::const_iterator it = selected->begin(); it != selected->end(); ++it )
		{
			const Object *obj = ( *it )->getObject();
			if( obj == nullptr || obj->isEffectivelyDead() || obj->isKindOf( KINDOF_IGNORED_IN_GUI ) )
				continue;
			++s_selected;
			// (Tiberium Project: the stances of the player's own selected units)
			const AIUpdateInterface *stanceAI = obj->getControllingPlayer() == localPlayer() ? obj->getAI() : nullptr;
			if( stanceAI != nullptr && stanceAI->hasStances() )
			{
				for( Int st = 0; st < STANCE_COUNT; ++st )
					if( stanceAI->canTakeStance( (StanceType)st ) )
						s_stanceMask |= 1u << st;
				if( !stanceSeen )
					s_stanceCommon = stanceAI->getStance();
				else if( s_stanceCommon != stanceAI->getStance() )
					s_stanceCommon = -1;
				stanceSeen = TRUE;
			}
			if( s_viewed == INVALID_ID )
				s_viewed = obj->getID();
			const BodyModuleInterface *body = obj->getBodyModule();
			const Real health = body != nullptr && body->getMaxHealth() > 0.0f ? body->getHealth() / body->getMaxHealth() : 1.0f;
			Group *g = nullptr;
			for( size_t i = 0; i < s_groups.size() && g == nullptr; ++i )
				if( s_groups[i].kind == obj->getTemplate() )
					g = &s_groups[i];
			if( g == nullptr )
			{
				if( (Int)s_groups.size() >= MAX_GROUPS )
					continue;
				Group ng = { obj->getTemplate(), 0, 0.0f };
				s_groups.push_back( ng );
				g = &s_groups.back();
			}
			++g->count;
			g->health += health;
		}
		if( s_selected != 1 )
			s_viewed = INVALID_ID;
		// Tiberium Project @feature the lit kind: kept while it is selected, else the first; its page shown
		Int active = -1;
		for( size_t i = 0; i < s_groups.size() && active < 0; ++i )
			if( s_groups[i].kind == s_activeKind )
				active = (Int)i;
		if( s_groups.size() < 2 )
			active = -1;
		else if( active < 0 )
		{
			// (first lit: the first kind that is not a structure, as a mixed selection's commands are the units')
			active = 0;
			for( Int i = (Int)s_groups.size() - 1; i >= 0; --i )
				if( !s_groups[i].kind->isKindOf( KINDOF_STRUCTURE ) )
					active = i;
		}
		const ThingTemplate *kind = active >= 0 ? s_groups[active].kind : nullptr;
		if( kind != s_activeKind )
		{
			s_activeKind = kind;
			if( active >= 0 )
				s_groupPage = active / GROUPS_PER_PAGE;
			// (the control bar shows the lit kind's commands: TiberiumHUD::getActiveDrawable)
			if( TheControlBar != nullptr )
				TheControlBar->markUIDirty();
		}
		s_groupPage = max( 0, min( s_groupPage, groupPages() - 1 ) );
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature the lit kind stepped (Tab, Shift+Tab): the control bar turns to its commands */
	void stepActive( Int by )
	{
		if( s_groups.size() < 2 )
			return;
		Int active = 0;
		for( size_t i = 0; i < s_groups.size(); ++i )
			if( s_groups[i].kind == s_activeKind )
				active = (Int)i;
		const Int n = (Int)s_groups.size();
		active = ( ( active + by ) % n + n ) % n;
		s_activeKind = s_groups[active].kind;
		s_groupPage = active / GROUPS_PER_PAGE;
		if( TheControlBar != nullptr )
			TheControlBar->markUIDirty();
	}

	//-----------------------------------------------------------------------------------------------
	/** a click on a kind's card: only that kind stays selected (Ctrl and a click, or a right click: all but it;
		Tiberium Project @feature Shift and a click: one of that kind fewer, its last) */
	void keepKind( Int g, Bool drop, Bool dropOne = FALSE )
	{
		if( g < 0 || g >= (Int)s_groups.size() )
			return;
		const ThingTemplate *kind = s_groups[g].kind;
		std::vector<Drawable *> keep;
		const DrawableList *selected = TheInGameUI->getAllSelectedDrawables();
		Drawable *last = nullptr;
		for( DrawableList::const_iterator it = selected->begin(); it != selected->end(); ++it )
		{
			const Object *obj = ( *it )->getObject();
			if( obj != nullptr && obj->getTemplate() == kind )
				last = *it;
		}
		for( DrawableList::const_iterator it = selected->begin(); it != selected->end(); ++it )
		{
			const Object *obj = ( *it )->getObject();
			if( obj == nullptr )
				continue;
			if( dropOne ? *it != last : ( obj->getTemplate() == kind ) != drop )
				keep.push_back( *it );
		}
		if( keep.empty() )
			return;
		TheInGameUI->deselectAllDrawables();
		GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND );
		msg->appendBooleanArgument( TRUE );
		for( size_t i = 0; i < keep.size(); ++i )
		{
			TheInGameUI->selectDrawable( keep[i] );
			msg->appendObjectIDArgument( keep[i]->getObject()->getID() );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** the command buttons Zero Hour shows now, sorted: the abilities to the slots, the commands to the
		sidebar's Orders tab; the builds (the sidebar's) and anything while the bar shows no commands are held hidden */
	void sortCommands()
	{
		s_row.clear();
		s_slots.clear();
		s_structureButtons.clear();
		static const NameKeyType commandWindowID = NAMEKEY( "ControlBar.wnd:CommandWindow" );
		GameWindow *commands = TheWindowManager->winGetWindowFromId( nullptr, commandWindowID );
		if( commands == nullptr || commands->winIsHidden() )
			return;
		Object *viewed = s_viewed != INVALID_ID ? TheGameLogic->findObjectByID( s_viewed ) : nullptr;
		const Bool producer = viewed != nullptr && viewed->getProductionUpdateInterface() != nullptr;
		std::vector<Int> extra;
		for( Int i = 0; i < MAX_COMMANDS_PER_SET; ++i )
		{
			GameWindow *win = TheControlBar->getCommandWindow( i );
			const CommandButton *b = win != nullptr ? (const CommandButton *)GadgetButtonGetData( win ) : nullptr;
			if( win == nullptr || b == nullptr || win->winIsHidden() )
				continue;
			switch( b->getCommandType() )
			{
				case GUI_COMMAND_UNIT_BUILD:
				case GUI_COMMAND_DOZER_CONSTRUCT:
				case GUI_COMMAND_COMMAND_SET_PAGE:
					break;	// the sidebar's
				case GUI_COMMAND_PLAYER_UPGRADE:
					if( !producer )
						s_row.push_back( i );
					break;	// (a producer's: the sidebar's Upgrades tab)
				case GUI_COMMAND_SPECIAL_POWER:
				case GUI_COMMAND_SPECIAL_POWER_CONSTRUCT:
				case GUI_COMMAND_FIRE_WEAPON:
				case GUI_COMMAND_SWITCH_WEAPON:
				case GUI_COMMAND_HACK_INTERNET:
				case GUI_COMMAND_TOGGLE_OVERCHARGE:
				case GUI_COMMAND_COMBATDROP:
				case GUICOMMANDMODE_HIJACK_VEHICLE:
				case GUICOMMANDMODE_CONVERT_TO_CARBOMB:
				case GUICOMMANDMODE_SABOTAGE_BUILDING:
					if( (Int)s_slots.size() < SLOT_COUNT )
						s_slots.push_back( i );
					else
						extra.push_back( i );
					break;
				default:
					s_row.push_back( i );
					break;
			}
		}
		s_row.insert( s_row.end(), extra.begin(), extra.end() );
		if( (Int)s_row.size() > MAX_COMMANDS_PER_SET )
			s_row.resize( MAX_COMMANDS_PER_SET );
		// Tiberium Project @feature one of the player's structures: its own buttons on its card too (Rally, Sell, Power), in
		// that order (they stay in the Orders tab: the card's press them)
		if( viewed != nullptr && viewed->isKindOf( KINDOF_STRUCTURE ) && viewed->getControllingPlayer() == localPlayer() )
		{
			static const GUICommandType order[3] = { GUI_COMMAND_SET_RALLY_POINT, GUI_COMMAND_SELL, GUI_COMMAND_TOGGLE_OVERCHARGE };
			for( Int k = 0; k < 3; ++k )
			{
				for( size_t i = 0; i < s_row.size() && (Int)s_structureButtons.size() < MAX_STRUCTURE_BUTTONS; ++i )
				{
					const CommandButton *b = (const CommandButton *)GadgetButtonGetData( TheControlBar->getCommandWindow( s_row[i] ) );
					if( b != nullptr && b->getCommandType() == order[k] )
					{
						s_structureButtons.push_back( s_row[i] );
						break;	// Tiberium Project @bugfix (11.26) one of each: a set with two Sells (C&C4's and Zero Hour's) showed both
					}
				}
			}
		}
	}

	/// a structure's button on its card: its name
	UnicodeString structureButtonLabel( Int window )
	{
		const CommandButton *b = (const CommandButton *)GadgetButtonGetData( TheControlBar->getCommandWindow( window ) );
		const GUICommandType type = b != nullptr ? b->getCommandType() : GUI_COMMAND_NONE;
		return plain( type == GUI_COMMAND_SET_RALLY_POINT ? "Rally" : ( type == GUI_COMMAND_SELL ? "Sell" : "Power" ) );
	}

	/// a structure's button on its card pressed: its Zero Hour button, as if it were clicked
	void pressStructureButton( Int k )
	{
		if( k < 0 || k >= (Int)s_structureButtons.size() )
			return;
		GameWindow *win = TheControlBar->getCommandWindow( s_structureButtons[k] );
		if( win != nullptr && win->winGetEnabled() )
			TheWindowManager->winSendSystemMsg( win->winGetOwner(), GBM_SELECTED, (WindowMsgData)win, 0 );
	}

	//-----------------------------------------------------------------------------------------------
	/** takes one of Zero Hour's windows into the HUD (the first time, notes where it was) */
	void take( GameWindow *win, GameWindow *parent )
	{
		if( win == nullptr || parent == nullptr )
			return;
		Bool known = FALSE;
		for( size_t i = 0; i < s_moved.size() && !known; ++i )
			known = s_moved[i].win == win;
		if( !known )
		{
			Moved m;
			m.win = win;
			m.parent = win->winGetParent();
			win->winGetPosition( &m.x, &m.y );
			win->winGetSize( &m.w, &m.h );
			s_moved.push_back( m );
		}
		if( win->winGetParent() != parent )
			win->winSetParent( parent );
	}

	//-----------------------------------------------------------------------------------------------
	/** puts a taken window at a screen rectangle (in its new parent) */
	void place( GameWindow *win, GameWindow *parent, Int x, Int y, Int w, Int h )
	{
		take( win, parent );
		if( win == nullptr || parent == nullptr )
			return;
		Int ox = 0, oy = 0, cx = 0, cy = 0, cw = 0, ch = 0;
		parent->winGetScreenPosition( &ox, &oy );
		win->winGetPosition( &cx, &cy );
		win->winGetSize( &cw, &ch );
		if( cx != x - ox || cy != y - oy )
			win->winSetPosition( x - ox, y - oy );
		if( cw != w || ch != h )
			win->winSetSize( w, h );
	}

	//-----------------------------------------------------------------------------------------------
	/** the windows taken back where they were */
	void giveBack()
	{
		for( size_t i = s_moved.size(); i-- > 0; )
		{
			Moved &m = s_moved[i];
			if( m.win->winGetParent() != m.parent )
				m.win->winSetParent( m.parent );
			m.win->winSetPosition( m.x, m.y );
			m.win->winSetSize( m.w, m.h );
		}
		s_moved.clear();
		if( s_master != nullptr )
		{
			// the bar back where it was, and the view above it again
			s_master->winSetPosition( s_masterAt.x, s_masterAt.y );
			if( !s_master->winIsHidden() && TheControlBar != nullptr && TheTacticalView != nullptr && TheGlobalData != nullptr )
				TheControlBar->setScaledViewportHeight();
		}
		s_master = nullptr;
		if( s_shortcut != nullptr )
			s_shortcut->winSetPosition( s_shortcutAt.x, s_shortcutAt.y );
		s_shortcut = nullptr;
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature whether the local player's faction has the Powers bar (no General's Points) */
	Bool powersWanted()
	{
		const Player *me = localPlayer();
		const PlayerTemplate *pt = me != nullptr ? me->getPlayerTemplate() : nullptr;
		return pt != nullptr && !pt->hasGeneralsPoints() && pt->getSpecialPowerShortcutCommandSet().isNotEmpty();
	}

	//-----------------------------------------------------------------------------------------------
	/** the powers the player has now (a source for each), once a logic frame */
	void collectPowers()
	{
		const UnsignedInt now = TheGameLogic->getFrame();
		if( now == s_powerListFrame )
			return;
		s_powerListFrame = now;
		s_powerList.clear();
		Player *me = localPlayer();
		const PlayerTemplate *pt = me != nullptr ? me->getPlayerTemplate() : nullptr;
		const CommandSet *set = pt != nullptr ? TheControlBar->findCommandSet( pt->getSpecialPowerShortcutCommandSet() ) : nullptr;
		for( Int i = 0; set != nullptr && i < MAX_COMMANDS_PER_SET; ++i )
		{
			const CommandButton *b = set->getCommandButton( i );
			const SpecialPowerTemplate *power = b != nullptr ? b->getSpecialPowerTemplate() : nullptr;
			if( power == nullptr )
				continue;
			Object *source = me->findMostReadyShortcutSpecialPowerOfType( power->getSpecialPowerType() );
			SpecialPowerModuleInterface *mod = source != nullptr ? source->getSpecialPowerModule( power ) : nullptr;
			if( mod == nullptr )
				continue;
			PowerEntry e;
			e.button = b;
			e.power = power;
			e.source = source->getID();
			e.ready = mod->getPercentReady();
			e.readyFrame = mod->getReadyFrame();
			e.off = source->isDisabled();
			s_powerList.push_back( e );
		}
	}

	UnicodeString clockText( UnsignedInt frames )
	{
		const Int secs = (Int)( ( frames + LOGICFRAMES_PER_SECOND - 1 ) / LOGICFRAMES_PER_SECOND );
		UnicodeString s;
		s.format( L"%d:%02d", secs / 60, secs % 60 );
		return s;
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature a power in one of the cog tab's cells: its picture, dark over the part still charging
		with its countdown, its price (red when the player has not got it), lit when it can be used */
	void drawPowerCell( Int i, Int x, Int y, Int w, Int h, Bool hover )
	{
		Player *me = localPlayer();
		if( me == nullptr || i < 0 || i >= (Int)s_powerList.size() )
			return;
		HUDLayout L;
		computeLayout( &L );
		ensureStrings( L );
		Art a;
		getArt( &a );
		const PowerEntry &e = s_powerList[i];
		const UnsignedInt now = TheGameLogic->getFrame();
		const Bool ready = e.ready >= 1.0f && !e.off;
		const Bool afford = me->canAffordSpecialPower( e.power );
		TheDisplay->drawFillRect( x, y, w, h, GameMakeColor( 2, 8, 14, 200 ) );
		const Image *img = e.button->getButtonImage();
		if( img != nullptr )
			TheDisplay->drawImage( img, x + 1, y + 1, x + w - 1, y + h - 1, ready && afford ? 0xFFFFFFFF : GameMakeColor( 150, 150, 150, 255 ) );
		if( e.off )
		{
			// its source is off (a building without power): dark, and said so
			TheDisplay->drawFillRect( x + 1, y + 1, w - 2, h - 2, GameMakeColor( 40, 0, 0, 170 ) );
			const UnicodeString off = plain( "Off" );
			s_text->setText( off );
			Int tw = 0, th = 0;
			s_text->getSize( &tw, &th );
			drawText( s_text, off, x + ( w - tw ) / 2, y + ( h - th ) / 2, GameMakeColor( 255, 90, 70, 255 ) );
		}
		else if( !ready )
		{
			// the part still to charge, dark from the top, and the time left
			const Int dark = (Int)( ( h - 2 ) * ( 1.0f - max( 0.0f, e.ready ) ) );
			if( dark > 0 )
				TheDisplay->drawFillRect( x + 1, y + 1, w - 2, dark, GameMakeColor( 0, 0, 0, 170 ) );
			if( e.readyFrame > now )
			{
				const UnicodeString clock = clockText( e.readyFrame - now );
				s_text->setText( clock );
				Int tw = 0, th = 0;
				s_text->getSize( &tw, &th );
				drawText( s_text, clock, x + ( w - tw ) / 2, y + ( h - th ) / 2, a.text );
			}
		}
		// the price, C&C4's badge at the top left: its support points, else its credits (both on the sidebar's line)
		if( e.power->getSupportPoints() > 0 )
		{
			UnicodeString pts;
			pts.format( L"%u", (unsigned)e.power->getSupportPoints() );
			drawText( s_text, pts, x + 2, y + 1, me->getSupportPoints() >= (Int)e.power->getSupportPoints() ? a.accent : GameMakeColor( 255, 70, 60, 255 ) );
		}
		else if( e.power->getCost() > 0 )
		{
			UnicodeString price;
			price.format( L"$%u", (unsigned)e.power->getCost() );
			s_text->setText( price );
			Int tw = 0, th = 0;
			s_text->getSize( &tw, &th );
			const Bool money = me->getMoney()->countMoney() >= e.power->getCost();
			drawText( s_text, price, x + 2, y + 1, money ? a.text : GameMakeColor( 255, 70, 60, 255 ) );
		}
		if( hover || ( ready && afford ) )
			TheDisplay->drawOpenRect( x, y, w, h, hover ? 2.0f : 1.0f, hover ? GameMakeColor( 255, 220, 90, 255 ) : a.accent );
	}

	//-----------------------------------------------------------------------------------------------
	/** a power's line: its name, price and wait */
	Bool powerLine( Int i, UnicodeString *line )
	{
		if( i < 0 || i >= (Int)s_powerList.size() )
			return FALSE;
		const PowerEntry &e = s_powerList[i];
		*line = TheGameText->fetch( e.button->getTextLabel() );
		UnicodeString more;
		const Int secs = (Int)( e.power->getReloadTime() / LOGICFRAMES_PER_SECOND );
		if( e.power->getCost() > 0 && e.power->getSupportPoints() > 0 )
			more.format( L"  $%u, %u points, %d:%02d", (unsigned)e.power->getCost(), (unsigned)e.power->getSupportPoints(), secs / 60, secs % 60 );
		else if( e.power->getSupportPoints() > 0 )
			more.format( L"  %u points, %d:%02d", (unsigned)e.power->getSupportPoints(), secs / 60, secs % 60 );
		else if( e.power->getCost() > 0 )
			more.format( L"  $%u, %d:%02d", (unsigned)e.power->getCost(), secs / 60, secs % 60 );
		else
			more.format( L"  %d:%02d", secs / 60, secs % 60 );
		line->concat( more );
		return TRUE;
	}

	//-----------------------------------------------------------------------------------------------
	/** a power's button pressed: refused when it cannot be paid for or is not ready; aimed (its targeting)
		or used at once */
	void pressPower( Int i )
	{
		if( i < 0 || i >= (Int)s_powerList.size() )
			return;
		const PowerEntry &e = s_powerList[i];
		if( ControlBar::refuseUnaffordablePower( e.button ) )
			return;
		Object *source = TheGameLogic->findObjectByID( e.source );
		SpecialPowerModuleInterface *mod = source != nullptr ? source->getSpecialPowerModule( e.power ) : nullptr;
		if( mod == nullptr || !mod->isReady() || source->isDisabled() )
			return;
		if( BitIsSet( e.button->getOptions(), COMMAND_OPTION_NEED_TARGET ) )
		{
			// (a power used in steps starts with its first: the Decoy Army's choice of units)
			const CommandButton *lead = e.button->getLeadCommand();
			TheInGameUI->setGUICommand( lead != nullptr ? lead : e.button );
			return;
		}
		GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_DO_SPECIAL_POWER );
		msg->appendIntegerArgument( e.power->getID() );
		msg->appendIntegerArgument( e.button->getOptions() );
		msg->appendObjectIDArgument( source->getID() );
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature C&C4's DEPLOY MCV and DECOMMISSION (TiberiumStartView's) on the radar panel's column:
		plates stacked on it, above the panel (its slots are too narrow for their names) */
	Int crawlerButtons( Int *spots )
	{
		Int n = 0;
		if( TiberiumStartView::getButton( TiberiumStartView::SPOT_DEPLOY, nullptr, nullptr, nullptr ) )
			spots[n++] = TiberiumStartView::SPOT_DEPLOY;
		if( TiberiumStartView::getButton( TiberiumStartView::SPOT_DECOMMISSION, nullptr, nullptr, nullptr ) )
			spots[n++] = TiberiumStartView::SPOT_DECOMMISSION;
		return n;
	}

	void crawlerRect( const HUDLayout &L, Int count, Int i, Int *x, Int *y, Int *w, Int *h )
	{
		*w = (Int)( 170.0f * L.b );
		*h = (Int)( 24.0f * L.b );
		*x = L.slotX + L.slotW - *w;
		*y = L.ly - ( count - i ) * ( *h + L.gap ) - L.gap;
	}

	void drawCrawler( GameWindow *, WinInstanceData * )
	{
		HUDLayout L;
		computeLayout( &L );
		ensureStrings( L );
		Art a;
		getArt( &a );
		Int spots[2];
		const Int n = crawlerButtons( spots );
		for( Int i = 0; i < n; ++i )
		{
			UnicodeString label;
			Bool dim = FALSE, lit = FALSE;
			TiberiumStartView::getButton( spots[i], &label, &dim, &lit );
			Int x, y, w, h;
			crawlerRect( L, n, i, &x, &y, &w, &h );
			// (a wait counted down still read: the plate up, its name dimmed)
			drawPlate( a, x, y, w, h, label, TRUE, !dim && i == s_hoverCrawler, lit || ( spots[i] == TiberiumStartView::SPOT_DEPLOY && !dim ) );
		}
	}

	WindowMsgHandledType inputCrawler( GameWindow *, UnsignedInt msg, WindowMsgData mData1, WindowMsgData )
	{
		const Int mx = (Short)( mData1 & 0xFFFF ), my = (Short)( ( mData1 >> 16 ) & 0xFFFF );
		HUDLayout L;
		computeLayout( &L );
		Int spots[2];
		const Int n = crawlerButtons( spots );
		Int hit = -1;
		for( Int i = 0; i < n && hit < 0; ++i )
		{
			Int x, y, w, h;
			crawlerRect( L, n, i, &x, &y, &w, &h );
			if( mx >= x && mx < x + w && my >= y && my < y + h )
				hit = i;
		}
		switch( msg )
		{
			case GWM_MOUSE_POS:
				s_hoverCrawler = hit;
				return hit >= 0 ? MSG_HANDLED : MSG_IGNORED;
			case GWM_MOUSE_LEAVING:
				s_hoverCrawler = -1;
				return MSG_IGNORED;
			case GWM_LEFT_UP:
				if( hit < 0 )
					return MSG_IGNORED;
				TiberiumStartView::pressButton( spots[hit] );
				return MSG_HANDLED;
			case GWM_LEFT_DOWN:
			case GWM_RIGHT_DOWN:
			case GWM_RIGHT_UP:
				return hit >= 0 ? MSG_HANDLED : MSG_IGNORED;
			default:
				return MSG_IGNORED;
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** the column: the radar's frame and its power meter, the money and power, the buttons */
	void drawColumn( GameWindow *, WinInstanceData * )
	{
		Player *me = localPlayer();
		if( me == nullptr || TheDisplay == nullptr )
			return;
		HUDLayout L;
		computeLayout( &L );
		ensureStrings( L );
		Art a;
		getArt( &a );
		// Tiberium Project @feature C&C4's bottom left panel: the radar in its square, the buttons in its column
		if( a.radarFrame != nullptr )
			TheDisplay->drawImage( a.radarFrame, L.lx, L.ly, L.lx + L.lw, L.ly + L.lh );
		else
		{
			TheDisplay->drawFillRect( L.lx, L.ly, L.lw, L.lh, GameMakeColor( 6, 11, 16, 225 ) );
			TheDisplay->drawOpenRect( L.radarX, L.radarY, L.radarS, L.radarS, 1.0f, a.accent );
		}
		// without a radar, the faction's emblem where it would be
		static const NameKeyType radarID = NAMEKEY( "ControlBar.wnd:LeftHUD" );
		GameWindow *radar = TheWindowManager->winGetWindowFromId( nullptr, radarID );
		if( radar != nullptr && a.emblem != nullptr && TheRadar != nullptr && !rts::localPlayerHasRadar() )
		{
			const Int e = L.radarS * 3 / 4;
			TheDisplay->drawImage( a.emblem, L.radarX + ( L.radarS - e ) / 2, L.radarY + ( L.radarS - e ) / 2,
				L.radarX + ( L.radarS + e ) / 2, L.radarY + ( L.radarS + e ) / 2, GameMakeColor( 255, 255, 255, 110 ) );
		}
		// without the zones' button, the faction's emblem in the column's top square
		if( buttonCount() <= BUTTON_ZONES && a.emblem != nullptr )
		{
			const Int in = L.topS / 6;
			TheDisplay->drawImage( a.emblem, L.topX + in, L.topY + in, L.topX + L.topS - in, L.topY + L.topS - in,
				GameMakeColor( 255, 255, 255, 150 ) );
		}

		// the buttons, in the column's slots (C&C4's art has their frames): their names; lit, hovered
		for( Int i = 0; i < buttonCount(); ++i )
		{
			Int x, y, w, h;
			buttonRect( L, i, &x, &y, &w, &h );
			const Bool usable = buttonUsable( i );
			// the general's: lit while there is a promotion to spend; the zones': lit while they are shown; the
			// Powers button (in the general's place for a faction without General's Points): lit while the command
			// bar shows its cog tab
			Bool lit = i == 3 && me->getSciencePurchasePoints() > 0 && ( ( TheGameLogic->getFrame() / 15 ) & 1 );
			if( i == BUTTON_ZONES )
				lit = TiberiumZoneView::isShown();
			if( i == 3 && powersWanted() )
				lit = TiberiumSidebar::powersOpen();
			if( lit )
				TheDisplay->drawFillRect( x, y, w, h, a.accentDim );
			if( usable && i == s_hoverButton )
				TheDisplay->drawOpenRect( x, y, w, h, 2.0f, a.accent );
			const UnicodeString label = plain( i == 3 && powersWanted() ? "Powers" : BUTTON_LABELS[i] );
			s_text->setText( label );
			Int tw = 0, th = 0;
			s_text->getSize( &tw, &th );
			drawText( s_text, label, x + ( w - tw ) / 2, y + ( h - th ) / 2, usable ? ( lit || i == s_hoverButton ? a.text : a.textDim )
				: GameMakeColor( 110, 116, 122, 200 ) );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** the selection panel: C&C4's, with what is selected; the ability slots' frames */
	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature the stance buttons (the sidebar's Orders tab): whether the selection has any */
	Bool stancesShown()
	{
		return s_stanceMask != 0;
	}

	//-----------------------------------------------------------------------------------------------
	/** a stance's sign, drawn in lines: a crosshair (aggressive), a shield (guard), a post in the ground (hold
		position), a barred ring (hold fire) */
	void drawStanceSign( Int kind, Int x, Int y, Int size, Color color )
	{
		const Real cx = x + size * 0.5f, cy = y + size * 0.5f, r = size * 0.30f;
		const Real w = max( 1.0f, size / 16.0f );
		// (a ring as eight sides)
		static const Real ring[9][2] = { { 1.0f, 0.0f }, { 0.707f, 0.707f }, { 0.0f, 1.0f }, { -0.707f, 0.707f }, { -1.0f, 0.0f },
			{ -0.707f, -0.707f }, { 0.0f, -1.0f }, { 0.707f, -0.707f }, { 1.0f, 0.0f } };
		if( kind == STANCE_AGGRESSIVE || kind == STANCE_HOLD_FIRE )
		{
			for( Int k = 0; k < 8; ++k )
				TheDisplay->drawLine( (Int)( cx + ring[k][0] * r ), (Int)( cy + ring[k][1] * r ), (Int)( cx + ring[k + 1][0] * r ), (Int)( cy + ring[k + 1][1] * r ), w, color );
		}
		if( kind == STANCE_AGGRESSIVE )
		{
			static const Int arm[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
			for( Int k = 0; k < 4; ++k )
				TheDisplay->drawLine( (Int)( cx + arm[k][0] * r * 0.5f ), (Int)( cy + arm[k][1] * r * 0.5f ), (Int)( cx + arm[k][0] * r * 1.45f ), (Int)( cy + arm[k][1] * r * 1.45f ), w, color );
		}
		else if( kind == STANCE_GUARD )
		{
			const Real pts[6][2] = { { cx - r, cy - r }, { cx + r, cy - r }, { cx + r, cy + r * 0.2f }, { cx, cy + r * 1.25f }, { cx - r, cy + r * 0.2f }, { cx - r, cy - r } };
			for( Int k = 0; k < 5; ++k )
				TheDisplay->drawLine( (Int)pts[k][0], (Int)pts[k][1], (Int)pts[k + 1][0], (Int)pts[k + 1][1], w, color );
		}
		else if( kind == STANCE_HOLD_POSITION )
		{
			TheDisplay->drawLine( (Int)( cx - r * 1.2f ), (Int)( cy + r ), (Int)( cx + r * 1.2f ), (Int)( cy + r ), w, color );
			TheDisplay->drawLine( (Int)cx, (Int)( cy - r * 0.3f ), (Int)cx, (Int)( cy + r ), w, color );
			TheDisplay->drawLine( (Int)( cx - r * 0.7f ), (Int)( cy - r * 0.3f ), (Int)( cx + r * 0.7f ), (Int)( cy - r * 0.3f ), w, color );
			TheDisplay->drawLine( (Int)( cx - r * 0.7f ), (Int)( cy - r * 0.3f ), (Int)cx, (Int)( cy - r * 1.3f ), w, color );
			TheDisplay->drawLine( (Int)( cx + r * 0.7f ), (Int)( cy - r * 0.3f ), (Int)cx, (Int)( cy - r * 1.3f ), w, color );
		}
		else if( kind == STANCE_HOLD_FIRE )
		{
			TheDisplay->drawLine( (Int)( cx - r * 0.7f ), (Int)( cy + r * 0.7f ), (Int)( cx + r * 0.7f ), (Int)( cy - r * 0.7f ), w, color );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** a stance button in one of the Orders tab's cells: the units' stance lit, one none of them can take dimmed */
	void drawStanceCell( Int i, Int x, Int y, Int w, Int h, Bool hover )
	{
		if( i < 0 || i >= STANCE_COUNT )
			return;
		Art a;
		getArt( &a );
		const Bool can = ( s_stanceMask & ( 1u << i ) ) != 0;
		const Bool on = can && s_stanceCommon == i;
		hover = hover && can;
		TheDisplay->drawFillRect( x, y, w, h, on ? GameMakeColor( 24, 62, 98, 255 ) : GameMakeColor( 6, 18, 32, 235 ) );
		TheDisplay->drawOpenRect( x, y, w, h, on ? 2.0f : 1.0f, on || hover ? a.text : ( can ? a.accent : a.accentDim ) );
		const Color sign = !can ? GameMakeColor( 70, 90, 100, 255 )
			: ( on ? ( i == STANCE_AGGRESSIVE ? GameMakeColor( 255, 130, 100, 255 ) : GameMakeColor( 255, 255, 255, 255 ) ) : GameMakeColor( 150, 205, 230, 255 ) );
		const Int size = min( w, h );
		drawStanceSign( i, x + ( w - size ) / 2, y + ( h - size ) / 2, size, sign );
	}

	/// what a stance button does
	const char *stanceTip( Int i )
	{
		static const char *const tips[STANCE_COUNT] = {
			"Aggressive (Alt+A): attacks what it sees and goes after it",
			"Guard (Alt+S): attacks what it sees, then returns to its post",
			"Hold position (Alt+D): attacks what comes in reach, without moving",
			"Hold fire (Alt+F): attacks only when ordered" };
		return i >= 0 && i < STANCE_COUNT ? tips[i] : "";
	}

	void drawPanel( GameWindow *, WinInstanceData * )
	{
		Player *me = localPlayer();
		if( me == nullptr || TheDisplay == nullptr )
			return;
		HUDLayout L;
		computeLayout( &L );
		ensureStrings( L );
		Art a;
		getArt( &a );
		const Real s = L.s;
		if( a.panel != nullptr )
			TheDisplay->drawImage( a.panel, L.px, L.py, L.px + L.pw, L.py + L.ph );
		for( Int i = 0; i < SLOT_COUNT; ++i )
		{
			Int x, y, w, h;
			slotRect( L, i, &x, &y, &w, &h );
			TheDisplay->drawFillRect( x + 2, y + 2, w - 4, h - 4, GameMakeColor( 2, 8, 14, 170 ) );
			if( a.slot != nullptr )
				TheDisplay->drawImage( a.slot, x, y, x + w, y + h );
			TheDisplay->drawOpenRect( x + 1, y + 1, w - 2, h - 2, 1.0f, i < (Int)s_slots.size() ? a.accent : a.accentDim );
		}
		const Int textX = L.px + (Int)( 120.0f * s ), textRight = L.px + (Int)( 400.0f * s );
		Int px, py, ps;
		portraitRect( L, &px, &py, &ps );
		const Object *obj = s_viewed != INVALID_ID ? TheGameLogic->findObjectByID( s_viewed ) : nullptr;
		if( obj != nullptr )
		{
			// one selected: its portrait, name, kind, health, shield, rank and what it is
			const ThingTemplate *t = obj->getTemplate();
			const Image *portrait = portraitOf( t );
			TheDisplay->drawFillRect( px, py, ps, ps, GameMakeColor( 2, 8, 14, 200 ) );
			if( portrait != nullptr )
				TheDisplay->drawImage( portrait, px + 2, py + 2, px + ps - 2, py + ps - 2 );
			TheDisplay->drawOpenRect( px, py, ps, ps, 1.0f, a.accent );
			drawText( s_name, nameOf( t ), textX, L.py + (Int)( 14.0f * s ), a.text );
			drawText( s_body, kindLine( obj ), textX, L.py + (Int)( 36.0f * s ), a.textDim );

			const Int barW = (Int)( 200.0f * s ), barH = max( 6, (Int)( 12.0f * s ) );
			const Int labelX = textX + barW + (Int)( 6.0f * s );
			const BodyModuleInterface *body = obj->getBodyModule();
			const Real hp = body != nullptr ? body->getHealth() : 0.0f, hpMost = body != nullptr ? body->getMaxHealth() : 0.0f;
			const Real frac = hpMost > 0.0f ? hp / hpMost : 0.0f;
			const Color hpColor = frac > 0.5f ? GameMakeColor( 80, 220, 110, 255 ) : ( frac > 0.25f ? GameMakeColor( 240, 200, 60, 255 ) : GameMakeColor( 230, 60, 50, 255 ) );
			Int y = L.py + (Int)( 56.0f * s );
			UnicodeString line;

			// Tiberium Project @feature (11.26) the shield's bar above the health's, as C&C4's info panel has it
			Real left = 0.0f, full = 0.0f;
			Bool up = FALSE;
			if( ShieldSphereUpdate::getShieldOf( obj, &left, &full, &up ) )
			{
				drawBar( a.bar, textX, y, barW, barH, up && full > 0.0f ? left / full : 0.0f, GameMakeColor( 80, 170, 255, 255 ) );
				if( up )
					line.format( L"Shield %d", (Int)( left + 0.5f ) );
				else
					line = plain( "Shield down" );
				drawText( s_text, line, labelX, y + ( barH - s_text->getFont()->height ) / 2, up ? a.text : a.textDim );
				y += (Int)( 18.0f * s );
			}
			drawBar( a.bar, textX, y, barW, barH, frac, hpColor );
			line.format( L"%d / %d", (Int)( hp + 0.5f ), (Int)( hpMost + 0.5f ) );
			drawText( s_text, line, labelX, y + ( barH - s_text->getFont()->height ) / 2, a.text );
			y += (Int)( 18.0f * s );

			// Tiberium Project @feature (11.26) what is in force on it and the upgrades it has, a row
			y = drawChipRow( a, obj, textX, y, textRight, s );

			// the rank, or the building of it, or what it is building
			Int x = textX;
			Bool rankLine = FALSE;
			const VeterancyLevel rank = obj->getVeterancyLevel();
			if( obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) )
			{
				line.format( L"Under construction  %d%%", (Int)obj->getConstructionPercent() );
				drawText( s_text, line, x, y, GameMakeColor( 255, 214, 90, 255 ) );
				rankLine = TRUE;
			}
			else
			{
				if( rank >= LEVEL_VETERAN && rank <= LEVEL_HEROIC && a.rank[rank] != nullptr )
				{
					const Int ih = (Int)( 18.0f * s );
					const Int iw = ih * a.rank[rank]->getImageWidth() / max( 1, a.rank[rank]->getImageHeight() );
					TheDisplay->drawImage( a.rank[rank], x, y, x + iw, y + ih );
					x += iw + (Int)( 5.0f * s );
					drawText( s_text, plain( rank == LEVEL_VETERAN ? "Veteran" : ( rank == LEVEL_ELITE ? "Elite" : "Heroic" ) ), x, y + ( ih - s_text->getFont()->height ) / 2,
						GameMakeColor( 255, 214, 90, 255 ) );
					x += s_text->getWidth() + (Int)( 14.0f * s );
					rankLine = TRUE;
				}
				ProductionUpdateInterface *pu = obj->getControllingPlayer() == me ? const_cast<Object *>( obj )->getProductionUpdateInterface() : nullptr;
				const ProductionEntry *e = pu != nullptr ? pu->firstProduction() : nullptr;
				if( e != nullptr )
				{
					// (the entry's unit and upgrade share their place: its type says which it has)
					UnicodeString what;
					if( e->getProductionType() == PRODUCTION_UNIT && e->getProductionObject() != nullptr )
						what = nameOf( e->getProductionObject() );
					else if( e->getProductionType() == PRODUCTION_UPGRADE && e->getProductionUpgrade() != nullptr )
						what = TheGameText->fetch( e->getProductionUpgrade()->getDisplayNameLabel() );
					line.format( L"Building %s  %d%%", what.str(), (Int)e->getPercentComplete() );
					if( pu->getProductionCount() > 1 )
					{
						UnicodeString more;
						more.format( L"  (+%d)", (Int)pu->getProductionCount() - 1 );
						line.concat( more );
					}
					drawText( s_text, line, x, y, a.textDim );
					rankLine = TRUE;
					// Tiberium Project @feature how far on, a bar under the line
					const Int barY = y + s_text->getFont()->height + 1, barH = max( 3, (Int)( 4.0f * s ) ), barW = (Int)( 200.0f * s );
					TheDisplay->drawFillRect( x, barY, barW, barH, GameMakeColor( 0, 0, 0, 200 ) );
					TheDisplay->drawFillRect( x, barY, (Int)( barW * min( 100.0f, max( 0.0f, e->getPercentComplete() ) ) / 100.0f ), barH,
						GameMakeColor( 255, 214, 90, 255 ) );
					y += barH + 2;
				}
			}
			if( rankLine )
				y += (Int)( 20.0f * s );

			// Tiberium Project @feature (11.26) an enemy's counters among the player's units (C&C4's "DEFENSE COUNTER UNITS:"), else
			// what it carries ("CONTAINED UNITS:"): pictures under a caption, in place of its description
			const Bool pictured = drawPictureRow( a, obj, textX, &y, textRight, s );

			// what it is (its build button's description), in the lines left (words wrapped, the rest cut)
			const CommandButton *b = pictured ? nullptr : buildButtonOf( t );
			// (Tiberium Project @tweak 11.26: not a text that only says its name again)
			if( b != nullptr && b->getDescriptionLabel().isNotEmpty() && TheGameText->fetch( b->getDescriptionLabel() ) != nameOf( t ) )
			{
				const UnicodeString text = TheGameText->fetch( b->getDescriptionLabel() );
				s_body->setWordWrap( 0 );	// (its own lines: the string must not fold them again)
				const Int lineH = s_body->getFont() != nullptr ? s_body->getFont()->height + 1 : 12;
				// (above a structure's own buttons, when it has any)
				const Int bottom = L.py + (Int)( ( s_structureButtons.empty() ? 138.0f : 112.0f ) * s );
				const Int width = textRight - textX;
				UnicodeString lineText, word;
				const WideChar *c = text.str();
				Bool more = TRUE;
				while( more && y + lineH <= bottom )
				{
					// a line: whole words while they fit (a word too long for any line is cut)
					lineText.clear();
					Bool full = FALSE;
					while( !full )
					{
						word.clear();
						while( *c == L' ' )
							++c;
						const WideChar *start = c;
						while( *c != 0 && *c != L' ' && *c != L'\n' )
							word.concat( *c++ );
						UnicodeString tryLine = lineText;
						if( !tryLine.isEmpty() && !word.isEmpty() )
							tryLine.concat( L' ' );
						tryLine.concat( word );
						s_body->setText( tryLine );
						if( s_body->getWidth() > width && !lineText.isEmpty() )
						{
							c = start;			// to the next line
							full = TRUE;
						}
						else
						{
							lineText = tryLine;
							if( *c == L'\n' )
							{
								++c;
								full = TRUE;
							}
							else if( *c == 0 )
							{
								full = TRUE;
								more = FALSE;
							}
						}
					}
					if( more && y + 2 * lineH > bottom )
					{
						// the last line that fits, and more to say
						UnicodeString cut = lineText;
						cut.concat( L".." );
						s_body->setText( cut );
						while( s_body->getWidth() > width && lineText.getLength() > 1 )
						{
							lineText.removeLastChar();
							cut = lineText;
							cut.concat( L".." );
							s_body->setText( cut );
						}
						lineText = cut;
						more = FALSE;
					}
					s_body->setText( lineText );
					s_body->draw( textX, y, a.textDim, GameMakeColor( 0, 0, 0, 200 ) );
					y += lineH;
				}
			}
			// Tiberium Project @feature a structure's own buttons along the card's foot
			for( size_t k = 0; k < s_structureButtons.size(); ++k )
			{
				Int bx, by, bw, bh;
				structureButtonRect( L, (Int)k, &bx, &by, &bw, &bh );
				GameWindow *win = TheControlBar->getCommandWindow( s_structureButtons[k] );
				const Bool usable = win != nullptr && win->winGetEnabled();
				drawPlate( a, bx, by, bw, bh, structureButtonLabel( s_structureButtons[k] ), usable, usable && s_hoverGroup == 120 + (Int)k, FALSE );
			}
		}
		else if( !s_groups.empty() )
		{
			// several selected: a card each kind, its picture, how many and their health together; Tiberium Project @feature
			// the lit kind's card lit, its portrait and name at the left (its abilities in the slots: the control bar shows
			// its commands); more than a page of kinds, the page arrows
			UnicodeString head;
			if( s_groups.size() == 1 )
				head.format( L"%d selected", s_selected );
			else
				head.format( L"%d selected, %d kinds", s_selected, (Int)s_groups.size() );
			drawText( s_name, head, L.px + (Int)( 18.0f * s ), L.py + (Int)( 11.0f * s ), a.text );
			if( s_groups.size() > 1 )
			{
				const UnicodeString tab = plain( "Tab: next kind" );
				s_text->setText( tab );
				drawText( s_text, tab, L.px + (Int)( 228.0f * s ), L.py + (Int)( 14.0f * s ), GameMakeColor( 255, 214, 90, 255 ) );
			}
			if( groupPages() > 1 )
			{
				for( Int next = 0; next < 2; ++next )
				{
					Int ax, ay, as;
					pageRect( L, next, &ax, &ay, &as );
					const Int cx = ax + as / 2, cy = ay + as / 2, r = as / 3;
					for( Int k = 0; k < r; ++k )
					{
						const Int xx = next ? cx - r / 2 + k : cx + r / 2 - k;
						TheDisplay->drawLine( xx, cy - ( r - k ), xx, cy + ( r - k ), 1.0f, s_hoverGroup == 110 + next ? a.text : a.accent );
					}
				}
				UnicodeString pg;
				pg.format( L"%d/%d", s_groupPage + 1, groupPages() );
				s_text->setText( pg );
				drawText( s_text, pg, L.px + (Int)( 350.0f * s ), L.py + (Int)( 14.0f * s ), a.text );
			}
			// the lit kind's portrait and name
			const Group *lit = nullptr;
			for( size_t i = 0; i < s_groups.size(); ++i )
				if( s_groups[i].kind == s_activeKind )
					lit = &s_groups[i];
			if( lit == nullptr )
				lit = &s_groups[0];
			const Image *litPortrait = portraitOf( lit->kind );
			TheDisplay->drawFillRect( px, py, ps, ps, GameMakeColor( 2, 8, 14, 200 ) );
			if( litPortrait != nullptr )
				TheDisplay->drawImage( litPortrait, px + 2, py + 2, px + ps - 2, py + ps - 2 );
			TheDisplay->drawOpenRect( px, py, ps, ps, 1.0f, a.accent );
			UnicodeString litName = nameOf( lit->kind );
			s_text->setText( litName );
			while( s_text->getWidth() > ps && litName.getLength() > 1 )
			{
				litName.removeLastChar();
				s_text->setText( litName );
			}
			drawText( s_text, litName, px, py + ps + (Int)( 2.0f * s ), GameMakeColor( 255, 214, 90, 255 ) );
			const Int first = s_groupPage * GROUPS_PER_PAGE;
			for( Int i = first; i < (Int)s_groups.size() && i < first + GROUPS_PER_PAGE; ++i )
			{
				Int gx, gy, gs;
				groupRect( L, i - first, &gx, &gy, &gs );
				const Group &g = s_groups[i];
				const Bool on = &g == lit && s_groups.size() > 1;
				const Image *portrait = portraitOf( g.kind );
				TheDisplay->drawFillRect( gx, gy, gs, gs, on ? GameMakeColor( 60, 48, 8, 230 ) : GameMakeColor( 2, 8, 14, 200 ) );
				if( portrait != nullptr )
					TheDisplay->drawImage( portrait, gx + 1, gy + 1, gx + gs - 1, gy + gs - 1 );
				const Real frac = g.count > 0 ? g.health / g.count : 0.0f;
				const Int hb = max( 2, gs / 12 );
				TheDisplay->drawFillRect( gx + 1, gy + gs - hb - 1, gs - 2, hb, GameMakeColor( 0, 0, 0, 200 ) );
				TheDisplay->drawFillRect( gx + 1, gy + gs - hb - 1, (Int)( ( gs - 2 ) * frac ), hb,
					frac > 0.5f ? GameMakeColor( 80, 220, 110, 255 ) : ( frac > 0.25f ? GameMakeColor( 240, 200, 60, 255 ) : GameMakeColor( 230, 60, 50, 255 ) ) );
				const Color edge = on ? GameMakeColor( 255, 214, 90, 255 ) : ( i == s_hoverGroup ? a.text : a.accent );
				TheDisplay->drawOpenRect( gx, gy, gs, gs, on || i == s_hoverGroup ? 2.0f : 1.0f, edge );
				if( g.count > 1 )
				{
					// (how many, at its top left as C&C4's cards have it)
					UnicodeString n;
					n.format( L"%d", g.count );
					drawText( s_text, n, gx + 3, gy + 1, a.text );
				}
			}
		}
		else
		{
			// nothing selected: the faction's emblem and the player's name
			if( a.emblem != nullptr )
				TheDisplay->drawImage( a.emblem, px, py, px + ps, py + ps, GameMakeColor( 255, 255, 255, 140 ) );
			drawText( s_name, me->getPlayerDisplayName(), textX, L.py + (Int)( 14.0f * s ), a.text );
			drawText( s_body, plain( isNod() ? "Brotherhood of Nod" : "Global Defense Initiative" ), textX, L.py + (Int)( 36.0f * s ), a.textDim );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature the tier bar's command points: in use (living and queued) of the cap, for a faction that
		has them (or units that cost them) under the match's army cap, Custom included; with no cap (Unlimited), what is
		in use; nothing for a faction without them */
	UnicodeString commandPointText()
	{
		UnicodeString cp;
		const Player *me = localPlayer();
		if( me == nullptr )
			return cp;
		const Bool costs = Player::hasClassicCommandPoints( me->getPlayerTemplate() );
		const Int used = ( me->hasCommandPoints() || costs ) ? me->getCommandPointsUsed() : 0;
		if( me->hasCommandPoints() && ( costs || used > 0 ) )
			cp.format( L"   Command points %d / %d", used, me->getCommandPointCap() );
		else if( costs && AbramGameRules::getArmyCapMode() == ABRAM_ARMY_CAP_UNLIMITED )
			cp.format( L"   Command points %d (no cap)", used );
		return cp;
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature (4/12, backlog 11.05: conventional power, 09.07) the tier bar's power: what the player's
		structures take of what its power plants give, for a player with either; short of power (its powered structures
		shut down), said so */
	UnicodeString powerText( Bool *low )
	{
		UnicodeString text;
		*low = FALSE;
		const Player *me = localPlayer();
		const Energy *energy = me != nullptr ? me->getEnergy() : nullptr;
		if( energy == nullptr || ( energy->getProduction() == 0 && energy->getConsumption() == 0 ) )
			return text;
		*low = !energy->hasSufficientPower();
		text.format( *low ? L"   Power %d / %d, low" : L"   Power %d / %d", (Int)energy->getConsumption(), (Int)energy->getProduction() );
		return text;
	}

	//-----------------------------------------------------------------------------------------------
	/** the tier bar: the tier, and the next being researched */
	void drawTier( GameWindow *, WinInstanceData * )
	{
		if( TheDisplay == nullptr || localPlayer() == nullptr )
			return;
		HUDLayout L;
		computeLayout( &L );
		ensureStrings( L );
		Art a;
		getArt( &a );
		Real progress = 0.0f;
		Bool isTier = FALSE;
		const Int tier = tierOf( &progress, &isTier );
		// (its label is drawn last, on the bar: under C&C4's selection panel there is no room above it)
		UnicodeString label;
		label.format( isTier ? L"Tier %d" : L"Rank %d", tier );
		if( isTier && progress >= 0.0f && tier < 3 )
		{
			UnicodeString next;
			next.format( L"   Tier %d  %d%%", tier + 1, (Int)( progress * 100.0f ) );
			label.concat( next );
		}
		label.concat( commandPointText() );	// Tiberium Project
		if( a.tier != nullptr )
			TheDisplay->drawImage( a.tier, L.tierX, L.tierY, L.tierX + L.tierW, L.tierY + L.tierH );
		else
			TheDisplay->drawOpenRect( L.tierX, L.tierY, L.tierW, L.tierH, 1.0f, a.accent );
		// the fill, inside the frame (its art's inside: 5 to 465 across, 6 to 19 down, of 469 by 21)
		const Real sx = L.tierW / 469.0f, sy = L.tierH / 21.0f;
		const Int fx = L.tierX + (Int)( 5.0f * sx ), fy = L.tierY + (Int)( 6.0f * sy );
		const Int fwMost = (Int)( 460.0f * sx ), fh = max( 2, (Int)( 13.0f * sy ) );
		const Int fw = progress > 0.0f ? (Int)( fwMost * ( progress > 1.0f ? 1.0f : progress ) ) : 0;
		if( fw > 0 )
		{
			if( a.tierFill != nullptr )
				TheDisplay->drawImage( a.tierFill, fx, fy, fx + fw, fy + fh );
			else
				TheDisplay->drawFillRect( fx, fy, fw, fh, a.accent );
		}
		s_text->setText( label );
		Int lw = 0, lh = 0;
		s_text->getSize( &lw, &lh );
		// Tiberium Project @feature (4/12) the power after it, red when short; the two centred together
		Bool low = FALSE;
		const UnicodeString power = powerText( &low );
		Int pw = 0, ph = 0;
		if( !power.isEmpty() )
		{
			s_text->setText( power );
			s_text->getSize( &pw, &ph );
		}
		const Int lx = L.tierX + ( L.tierW - lw - pw ) / 2;
		drawText( s_text, label, lx, L.tierY + ( L.tierH - lh ) / 2, a.text );
		if( !power.isEmpty() )
			drawText( s_text, power, lx + lw, L.tierY + ( L.tierH - ph ) / 2, low ? GameMakeColor( 255, 70, 60, 255 ) : a.text );
	}

	//-----------------------------------------------------------------------------------------------
	//-----------------------------------------------------------------------------------------------
	/** the jukebox's rows: a group's title, then its tracks */
	struct JukeboxRow
	{
		Int entry;		///< the entry, or -1 for the group's title
		Int group;
	};

	struct JukeboxLayout
	{
		Int x, y, w, h, pad, line, headerH, listY, footerY, buttonW;
		std::vector<JukeboxRow> rows;
	};

	void jukeboxLayout( const HUDLayout &L, const std::vector<TiberiumMusic::Entry> &entries, JukeboxLayout *J )
	{
		J->w = max( 180, (Int)( 205.0f * L.b ) );
		J->pad = max( 3, (Int)( 4.0f * L.b ) );
		J->line = max( 13, (Int)( 13.5f * L.b ) );
		J->headerH = J->line * 2 + J->pad;
		const Int margin = max( 4, (Int)( 6.0f * L.b ) );
		J->x = L.sw - J->w - margin;
		J->y = margin + J->line + J->pad;		// (under the game's clock, top right)
		J->rows.clear();
		if( s_jukeboxOpen )
		{
			Int group = -1;
			for( size_t i = 0; i < entries.size(); ++i )
			{
				if( entries[i].group != group )
				{
					group = entries[i].group;
					JukeboxRow title = { -1, group };
					J->rows.push_back( title );
				}
				JukeboxRow row = { (Int)i, group };
				J->rows.push_back( row );
			}
		}
		J->listY = J->y + J->headerH + J->pad;
		J->footerY = J->listY + (Int)J->rows.size() * J->line + ( J->rows.empty() ? 0 : J->pad );
		J->buttonW = ( J->w - J->pad * 4 ) / 3;
		J->h = s_jukeboxOpen ? J->footerY - J->y + J->line + J->pad * 2 : J->headerH + J->pad;
	}

	/// "PanAmerica" as "Pan America"
	UnicodeString themeText( const AsciiString &theme )
	{
		UnicodeString out;
		const char *t = theme.str();
		for( Int i = 0; t[i] != '\0'; ++i )
		{
			if( i > 0 && isupper( (unsigned char)t[i] ) && islower( (unsigned char)t[i - 1] ) )
				out.concat( L' ' );
			out.concat( (WideChar)t[i] );
		}
		return out;
	}

	/// what is under the mouse: a row's entry, a part (JUKEBOX_...), or -1
	Int jukeboxHit( const JukeboxLayout &J, Int mx, Int my )
	{
		if( mx < J.x || mx >= J.x + J.w || my < J.y || my >= J.y + J.h )
			return -1;
		if( my < J.y + J.headerH )
			return JUKEBOX_HEADER;
		if( !s_jukeboxOpen )
			return -1;
		if( my >= J.listY && my < J.listY + (Int)J.rows.size() * J.line )
		{
			const JukeboxRow &row = J.rows[ ( my - J.listY ) / J.line ];
			return row.entry;
		}
		if( my >= J.footerY && my < J.footerY + J.line + J.pad )
		{
			const Int k = ( mx - J.x - J.pad ) / ( J.buttonW + J.pad );
			return k == 0 ? JUKEBOX_NEXT : ( k == 1 ? JUKEBOX_THEME : ( k == 2 ? JUKEBOX_HOLD : -1 ) );
		}
		return -1;
	}

	void pressJukebox( Int part, const std::vector<TiberiumMusic::Entry> &entries )
	{
		if( part == JUKEBOX_HEADER )
			s_jukeboxOpen = !s_jukeboxOpen;
		else if( part == JUKEBOX_NEXT )
			TiberiumMusic::next();
		else if( part == JUKEBOX_THEME )
			TiberiumMusic::nextTheme();
		else if( part == JUKEBOX_HOLD )
			TiberiumMusic::setHeld( !TiberiumMusic::isHeld() );
		else if( part >= 0 && part < (Int)entries.size() )
			TiberiumMusic::pick( entries[part].track );
	}

	//-----------------------------------------------------------------------------------------------
	/** the jukebox: what the music follows (the state, the theme), the track playing; open, the tracks it can
		play now by group, the one playing lit, and Next, the theme and Hold */
	void drawJukebox( GameWindow *, WinInstanceData * )
	{
		if( TheDisplay == nullptr || !TiberiumMusic::isActive() )
			return;
		HUDLayout L;
		computeLayout( &L );
		ensureStrings( L );
		Art a;
		getArt( &a );
		std::vector<TiberiumMusic::Entry> entries;
		TiberiumMusic::getEntries( entries );
		JukeboxLayout J;
		jukeboxLayout( L, entries, &J );
		TheDisplay->drawFillRect( J.x, J.y, J.w, J.h, GameMakeColor( 2, 8, 14, 205 ) );
		TheDisplay->drawOpenRect( J.x, J.y, J.w, J.h, 1.0f, s_hoverJukebox == JUKEBOX_HEADER ? a.accent : a.accentDim );

		// the header: Music, what it follows, and the open or shut mark; the track playing under it
		const Int state = TiberiumMusic::getState();
		const Int group = TiberiumMusic::getGroupOf( state );
		UnicodeString follows = TiberiumMusic::getGroupLabel( group );
		if( group == TiberiumMusic::GROUP_CALM )
		{
			follows.concat( L", " );
			follows.concat( themeText( TiberiumMusic::getTheme() ) );
		}
		else if( group == TiberiumMusic::GROUP_FIGHT )
		{
			UnicodeString set;
			set.format( L", set %d", (int)TiberiumMusic::getFightSet() );
			follows.concat( set );
		}
		drawText( s_text, plain( "MUSIC" ), J.x + J.pad, J.y + J.pad / 2, a.accent );
		Int mw = 0, mh = 0;
		s_text->getSize( &mw, &mh );
		drawText( s_body, follows, J.x + J.pad * 3 + mw, J.y + J.pad / 2, a.text );
		const UnicodeString mark = plain( s_jukeboxOpen ? "-" : "+" );
		s_text->setText( mark );
		Int kw = 0, kh = 0;
		s_text->getSize( &kw, &kh );
		drawText( s_text, mark, J.x + J.w - J.pad - kw, J.y + J.pad / 2, a.accent );
		UnicodeString now = TiberiumMusic::getTrackLabel();
		if( now.isEmpty() )
			now = plain( "(silent)" );
		const Bool held = TiberiumMusic::isHeld();
		UnicodeString line2 = TiberiumMusic::getStateLabel( state );
		line2.concat( L": " );
		line2.concat( now );
		if( held )
			line2.concat( L" (held)" );
		drawText( s_body, line2, J.x + J.pad, J.y + J.pad / 2 + J.line, a.textDim );

		if( !s_jukeboxOpen )
			return;
		// the list
		for( size_t r = 0; r < J.rows.size(); ++r )
		{
			const JukeboxRow &row = J.rows[r];
			const Int y = J.listY + (Int)r * J.line;
			if( row.entry < 0 )
			{
				UnicodeString title = TiberiumMusic::getGroupLabel( row.group );
				if( row.group == TiberiumMusic::GROUP_CALM )
				{
					title.concat( L" (" );
					title.concat( themeText( TiberiumMusic::getTheme() ) );
					title.concat( TiberiumMusic::isThemeChosen() ? L")" : L", the map's)" );
				}
				drawText( s_text, title, J.x + J.pad, y, row.group == group ? a.accent : a.textDim );
				continue;
			}
			const TiberiumMusic::Entry &e = entries[row.entry];
			if( s_hoverJukebox == row.entry )
				TheDisplay->drawFillRect( J.x + 1, y, J.w - 2, J.line, a.accentDim );
			if( e.playing )
				TheDisplay->drawFillRect( J.x + J.pad, y + J.line / 2 - 2, 4, 4, a.accent );
			drawText( s_body, e.label, J.x + J.pad * 3, y, e.playing ? a.text : a.textDim );
		}
		// the buttons: Next, the theme, Hold
		const char *const labels[3] = { "Next", "Theme", held ? "Follow" : "Hold" };
		for( Int k = 0; k < 3; ++k )
		{
			const Int bx = J.x + J.pad + k * ( J.buttonW + J.pad ), by = J.footerY;
			const Bool hover = s_hoverJukebox == JUKEBOX_NEXT + k;
			TheDisplay->drawFillRect( bx, by, J.buttonW, J.line + J.pad, hover ? a.accentDim : GameMakeColor( 10, 20, 28, 220 ) );
			TheDisplay->drawOpenRect( bx, by, J.buttonW, J.line + J.pad, 1.0f, hover ? a.accent : a.accentDim );
			const UnicodeString label = plain( labels[k] );
			s_text->setText( label );
			Int tw = 0, th = 0;
			s_text->getSize( &tw, &th );
			drawText( s_text, label, bx + ( J.buttonW - tw ) / 2, by + ( J.line + J.pad - th ) / 2, a.text );
		}
	}

	WindowMsgHandledType inputJukebox( GameWindow *, UnsignedInt msg, WindowMsgData mData1, WindowMsgData )
	{
		if( !TiberiumMusic::isActive() )
			return MSG_IGNORED;
		const Int mx = (Short)( mData1 & 0xFFFF ), my = (Short)( ( mData1 >> 16 ) & 0xFFFF );
		HUDLayout L;
		computeLayout( &L );
		std::vector<TiberiumMusic::Entry> entries;
		TiberiumMusic::getEntries( entries );
		JukeboxLayout J;
		jukeboxLayout( L, entries, &J );
		const Int hit = jukeboxHit( J, mx, my );
		switch( msg )
		{
			case GWM_MOUSE_POS:
				s_hoverJukebox = hit;
				return hit != -1 ? MSG_HANDLED : MSG_IGNORED;
			case GWM_MOUSE_LEAVING:
				s_hoverJukebox = -1;
				return MSG_HANDLED;
			case GWM_LEFT_UP:
				if( hit == -1 )
					return MSG_IGNORED;
				pressJukebox( hit, entries );
				return MSG_HANDLED;
			case GWM_LEFT_DOWN:
			case GWM_RIGHT_DOWN:
			case GWM_RIGHT_UP:
				return mx >= J.x && mx < J.x + J.w && my >= J.y && my < J.y + J.h ? MSG_HANDLED : MSG_IGNORED;
			default:
				return MSG_IGNORED;
		}
	}

	//-----------------------------------------------------------------------------------------------
	// Tiberium Project @feature (11.27) C&C4's control groups bar (its TacticalHUDControlGroupsBar, TacticalControlGroupButton
	// and TacticalControlGroupObjectButton screens): at the screen's right edge above the build panel, a tile a control
	// group of the player's with its number, lit while the selection is that group, and at the bottom the tile of its units
	// in no group (C&C4's "bottom group"); each group's units as pictures to its tile's left, framed in yellow while
	// selected, dimmed while being decommissioned. A click on a tile selects the group as its key does (again at once: the
	// view to it, as the key pressed twice); on a picture, that unit (Shift: it added or taken off; twice: the view to it)
	//-----------------------------------------------------------------------------------------------
	/// in C&C4's units (its screen 768 tall): its tile 39 by 40 (the group button's shape), at the screen's right edge, the
	/// bottom tile's foot 229.3 above the screen's (the 21 Nov recording at 1440 lines: 72 by 74 pixels, x 2488 to 2559, y 936
	/// to 1010), the others above it; a unit's picture (the object button's frame, 39 square there) drawn smaller, in a row
	const Real CGROUP_W = 39.0f, CGROUP_H = 40.0f, CGROUP_FOOT = 229.3f, CGROUP_GAP = 2.0f;
	const Real CGROUP_PICTURE = 30.0f, CGROUP_PICTURE_GAP = 2.0f;
	const Int CGROUP_MAX_PICTURES = 12;		///< pictures a row; past them "+N"
	const Int CGROUP_PICTURE_HIT = 1000;	///< a picture's hit: this + its row * 64 + its place

	struct ControlGroupRow
	{
		Int number;										///< the key's group (0 to 9), or -1: the player's units in no group
		std::vector<ObjectID> units;	///< what the key would select (alive, selectable), by kind
		Bool selected;								///< the selection is the group's units
	};

	struct ControlGroupLayout
	{
		Int x, y, w, h;								///< the bar (its window)
		Int tileW, tileH, gap;
		Int picture, pictureGap;
		Int right, foot;							///< the tiles' right edge, the bottom tile's foot
	};

	std::vector<ControlGroupRow> s_controlGroups;
	GameWindow *s_controlGroupWin = nullptr;
	Int s_hoverControlGroup = -1;			///< the tile (its row) or a picture (CGROUP_PICTURE_HIT on) under the mouse
	UnsignedInt s_lastPictureClick = 0;	///< (real time) the last click on a unit's picture, and whose
	ObjectID s_lastPictureUnit = INVALID_ID;
	DisplayString *s_groupNumber = nullptr;
	Int s_groupNumberHeight = 0;

	/// one for the bottom group: the player's units (C&C4: "all units that are not assigned to a control group"), not its
	/// structures
	Bool isArmyUnit( const Object *obj )
	{
		return !obj->isKindOf( KINDOF_STRUCTURE ) && ( obj->isKindOf( KINDOF_INFANTRY ) || obj->isKindOf( KINDOF_VEHICLE ) || obj->isKindOf( KINDOF_AIRCRAFT ) );
	}

	/// by kind (its name), then by id: a row's pictures of one kind together, in a steady order
	struct ByKind
	{
		Bool operator()( ObjectID a, ObjectID b ) const
		{
			const Object *oa = TheGameLogic->findObjectByID( a ), *ob = TheGameLogic->findObjectByID( b );
			const int c = oa != nullptr && ob != nullptr ? strcmp( oa->getTemplate()->getName().str(), ob->getTemplate()->getName().str() ) : 0;
			return c != 0 ? c < 0 : a < b;
		}
	};

	/// whether the selection is a row's units (all of them selected, and nothing else), as it is now
	Bool controlGroupLit( const ControlGroupRow &row )
	{
		Int lit = 0;
		for( size_t k = 0; k < row.units.size(); ++k )
		{
			const Object *obj = TheGameLogic->findObjectByID( row.units[k] );
			if( obj != nullptr && obj->getDrawable() != nullptr && obj->getDrawable()->isSelected() )
				++lit;
		}
		return lit > 0 && lit == (Int)row.units.size() && TheInGameUI != nullptr && lit == TheInGameUI->getSelectCount();
	}

	/** the player's control groups now: 1 to 9, then 0 (the keys' order), each with the units its key would select, then
		its units in none. Read only: each group's squad is asked whether an object is on it (Squad::getLiveObjects prunes
		the logic's list as it reads) */
	void gatherControlGroups( std::vector<ControlGroupRow> *rows )
	{
		rows->clear();
		const Player *me = localPlayer();
		if( me == nullptr || TheGameLogic == nullptr )
			return;
		ControlGroupRow byKey[NUM_HOTKEY_SQUADS];
		ControlGroupRow rest;
		rest.number = -1;
		for( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
		{
			if( obj->getControllingPlayer() != me || !obj->isSelectable() )
				continue;
			const Int n = me->getSquadNumberForObject( obj );
			if( n >= 0 && n < NUM_HOTKEY_SQUADS )
				byKey[n].units.push_back( obj->getID() );
			else if( isArmyUnit( obj ) )
				rest.units.push_back( obj->getID() );
		}
		for( Int k = 1; k <= NUM_HOTKEY_SQUADS; ++k )
		{
			const Int n = k % NUM_HOTKEY_SQUADS;
			if( byKey[n].units.empty() )
				continue;
			byKey[n].number = n;
			rows->push_back( byKey[n] );
		}
		if( !rest.units.empty() )
			rows->push_back( rest );
		for( size_t r = 0; r < rows->size(); ++r )
		{
			ControlGroupRow &row = ( *rows )[r];
			std::sort( row.units.begin(), row.units.end(), ByKind() );
			row.selected = controlGroupLit( row );
		}
	}

	/// how many pictures a row shows (the rest as "+N")
	Int picturesShown( const ControlGroupRow &row )
	{
		return min( (Int)row.units.size(), CGROUP_MAX_PICTURES );
	}

	void controlGroupLayout( const HUDLayout &L, const std::vector<ControlGroupRow> &rows, ControlGroupLayout *G,
		Bool jukebox = TiberiumMusic::isActive() )
	{
		G->right = L.sw;
		G->foot = L.sh - (Int)( CGROUP_FOOT * L.b + 0.5f );
		const Int n = (Int)rows.size();
		// Tiberium Project @feature (11.29) the rows between the foot and the top's clock, or the jukebox while it shows: a
		// bar too tall for that (many groups, a large interface scale, a short screen) drawn smaller
		Int top = (Int)( 48.0f * L.b );
		if( jukebox )
		{
			std::vector<TiberiumMusic::Entry> entries;
			TiberiumMusic::getEntries( entries );
			JukeboxLayout J;
			jukeboxLayout( L, entries, &J );
			top = max( top, J.y + J.h + (Int)( CGROUP_GAP * L.b ) );
		}
		Real b = L.b;
		const Real wanted = n * ( CGROUP_H + CGROUP_GAP ) * b;
		if( n > 0 && wanted > G->foot - top )
			b = max( 0.4f * L.b, b * (Real)( G->foot - top ) / wanted );
		G->gap = max( 1, (Int)( CGROUP_GAP * b + 0.5f ) );
		G->tileH = max( 12, (Int)( CGROUP_H * b + 0.5f ) );
		if( n > 0 && n * ( G->tileH + G->gap ) - G->gap > G->foot - top )
			G->tileH = max( 12, ( G->foot - top + G->gap ) / n - G->gap );	// (in whole pixels: rounded up, the rows ran over)
		G->tileW = max( 12, ( G->tileH * 39 + 20 ) / 40 );
		G->picture = max( 9, min( (Int)( CGROUP_PICTURE * b + 0.5f ), G->tileH - 2 ) );
		G->pictureGap = max( 1, (Int)( CGROUP_PICTURE_GAP * b + 0.5f ) );
		Int widest = G->tileW;
		for( size_t r = 0; r < rows.size(); ++r )
		{
			const Int places = picturesShown( rows[r] ) + ( (Int)rows[r].units.size() > CGROUP_MAX_PICTURES ? 1 : 0 );
			widest = max( widest, G->tileW + G->gap + places * ( G->picture + G->pictureGap ) );
		}
		G->w = widest;
		G->h = n > 0 ? n * ( G->tileH + G->gap ) - G->gap : 0;
		G->x = G->right - G->w;
		G->y = G->foot - G->h;
	}

	/// a row's tile (row 0 the top one; the last, the bottom group or the last group, at the foot)
	void controlGroupTile( const ControlGroupLayout &G, Int rows, Int r, Int *x, Int *y )
	{
		*x = G.right - G.tileW;
		*y = G.foot - G.tileH - ( rows - 1 - r ) * ( G.tileH + G.gap );
	}

	/// a row's k-th place to its tile's left (a picture, or the "+N" past them)
	void controlGroupPicture( const ControlGroupLayout &G, Int rows, Int r, Int k, Int *x, Int *y )
	{
		Int tx, ty;
		controlGroupTile( G, rows, r, &tx, &ty );
		*x = tx - G.gap - ( k + 1 ) * ( G.picture + G.pictureGap ) + G.pictureGap;
		*y = ty + ( G.tileH - G.picture ) / 2;
	}

	/// what of the bar is at a point: a tile (its row; the "+N" counts as its row's tile), a picture
	/// (CGROUP_PICTURE_HIT + row * 64 + place), else -1
	Int controlGroupHit( Int mx, Int my )
	{
		if( s_controlGroups.empty() )
			return -1;
		HUDLayout L;
		computeLayout( &L );
		ControlGroupLayout G;
		controlGroupLayout( L, s_controlGroups, &G );
		const Int rows = (Int)s_controlGroups.size();
		for( Int r = 0; r < rows; ++r )
		{
			Int x, y;
			controlGroupTile( G, rows, r, &x, &y );
			if( mx >= x && mx < x + G.tileW && my >= y && my < y + G.tileH )
				return r;
			const Int shown = picturesShown( s_controlGroups[r] );
			const Bool more = (Int)s_controlGroups[r].units.size() > shown;
			for( Int k = 0; k < shown + ( more ? 1 : 0 ); ++k )
			{
				controlGroupPicture( G, rows, r, k, &x, &y );
				if( mx >= x && mx < x + G.picture && my >= y && my < y + G.picture )
					return k < shown ? CGROUP_PICTURE_HIT + r * 64 + k : r;
			}
		}
		return -1;
	}

	/// the selection made these units (the panel's way: as a click on them would)
	void selectUnits( const std::vector<ObjectID> &ids )
	{
		std::vector<Drawable *> keep;
		for( size_t i = 0; i < ids.size(); ++i )
		{
			Object *obj = TheGameLogic->findObjectByID( ids[i] );
			if( obj != nullptr && obj->getDrawable() != nullptr && obj->isSelectable() )
				keep.push_back( obj->getDrawable() );
		}
		if( keep.empty() )
			return;
		TheInGameUI->deselectAllDrawables();
		GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND );
		msg->appendBooleanArgument( TRUE );
		for( size_t i = 0; i < keep.size(); ++i )
		{
			TheInGameUI->selectDrawable( keep[i] );
			msg->appendObjectIDArgument( keep[i]->getObject()->getID() );
		}
	}

	/// a click on the bar: a tile selects its group as its key does (the bottom group, its units); a picture, that unit
	/// (Shift: it added to the selection, or taken off it; twice at once: the view to it)
	void clickControlGroup( Int hit, Bool shift )
	{
		if( hit < 0 )
			return;
		if( hit < CGROUP_PICTURE_HIT )
		{
			if( hit >= (Int)s_controlGroups.size() )
				return;
			const ControlGroupRow &row = s_controlGroups[hit];
			if( row.number >= 0 )
				TheMessageStream->appendMessage( (GameMessage::Type)( GameMessage::MSG_META_SELECT_TEAM0 + row.number ) );
			else
				selectUnits( row.units );
			return;
		}
		const Int r = ( hit - CGROUP_PICTURE_HIT ) / 64, k = ( hit - CGROUP_PICTURE_HIT ) % 64;
		if( r >= (Int)s_controlGroups.size() || k >= (Int)s_controlGroups[r].units.size() )
			return;
		const ObjectID id = s_controlGroups[r].units[k];
		const Object *obj = TheGameLogic->findObjectByID( id );
		if( obj == nullptr || obj->getDrawable() == nullptr )
			return;
		const UnsignedInt now = timeGetTime();
		const Bool twice = id == s_lastPictureUnit && now - s_lastPictureClick < TheGlobalData->m_doubleClickTimeMS;
		s_lastPictureUnit = id;
		s_lastPictureClick = now;
		if( twice && !shift )
		{
			if( TheTacticalView != nullptr )
				TheTacticalView->userLookAt( obj->getPosition() );
			return;
		}
		std::vector<ObjectID> ids;
		if( shift )
		{
			const DrawableList *selected = TheInGameUI->getAllSelectedDrawables();
			for( DrawableList::const_iterator it = selected->begin(); it != selected->end(); ++it )
				if( ( *it )->getObject() != nullptr && ( *it )->getObject()->getID() != id )
					ids.push_back( ( *it )->getObject()->getID() );
			if( !obj->getDrawable()->isSelected() )
				ids.push_back( id );
			if( ids.empty() )
			{
				TheInGameUI->deselectAllDrawables();
				TheMessageStream->appendMessage( GameMessage::MSG_DESTROY_SELECTED_GROUP );
				return;
			}
		}
		else
			ids.push_back( id );
		selectUnits( ids );
	}

	/// the tooltip over a tile or a picture
	void controlGroupCard( Int hit, TiberiumTooltip::Card *card )
	{
		card->clear();
		if( hit < CGROUP_PICTURE_HIT )
		{
			const ControlGroupRow &row = s_controlGroups[hit];
			UnicodeString line;
			if( row.number >= 0 )
			{
				card->title.format( L"%ls %d", TiberiumTooltip::text( "NAME:ControlGroup", L"Control Group" ).str(), row.number );
				card->description = TiberiumTooltip::text( "DESC:ControlGroup", L"Select this group by pressing its number key.  Center the camera by pressing the number key twice." );
			}
			else
			{
				card->title = TiberiumTooltip::text( "NAME:DefaultControlGroup", L"Control Groups" );
				card->description = TiberiumTooltip::text( "DESC:DefaultControlGroup", L"Set control groups by selecting any number of units, holding the CTRL key, and pressing a number key. This bottom group shows all units that are not assigned to a control group." );
			}
			line.format( L"%ls %d", TiberiumTooltip::text( "GUI:TiberiumGroupUnits", L"Units:" ).str(), (Int)row.units.size() );
			card->facts.push_back( line );
			return;
		}
		const Int r = ( hit - CGROUP_PICTURE_HIT ) / 64, k = ( hit - CGROUP_PICTURE_HIT ) % 64;
		const Object *obj = TheGameLogic->findObjectByID( s_controlGroups[r].units[k] );
		if( obj == nullptr )
			return;
		card->title = nameOf( obj->getTemplate() );
		const BodyModuleInterface *body = obj->getBodyModule();
		if( body != nullptr )
		{
			UnicodeString line;
			line.format( L"%d / %d", (Int)( body->getHealth() + 0.5f ), (Int)( body->getMaxHealth() + 0.5f ) );
			card->facts.push_back( line );
		}
		if( TiberiumStart::isBeingDecommissioned( obj ) )
			card->why.reasons.push_back( TiberiumTooltip::text( "GUI:TiberiumGroupDecommissioning", L"Being decommissioned" ) );
	}

	void drawControlGroups( GameWindow *, WinInstanceData * )
	{
		// (Tiberium Project @feature 11.29: not while the command bar's tooltip is up above the bar, as C&C4's covers it)
		if( s_hidden || s_controlGroups.empty() || TiberiumSidebar::isTooltipShown() )
			return;
		HUDLayout L;
		computeLayout( &L );
		ensureStrings( L );
		Art a;
		getArt( &a );
		ControlGroupLayout G;
		controlGroupLayout( L, s_controlGroups, &G );
		// (the number's size by the tile's, which a bar too tall for the screen draws smaller)
		if( s_groupNumber == nullptr || s_groupNumberHeight != G.tileH )
		{
			if( s_groupNumber == nullptr )
				s_groupNumber = TheDisplayStringManager->newDisplayString();
			s_groupNumberHeight = G.tileH;
			s_groupNumber->setFont( TheFontLibrary->getFont( AsciiString( "Arial" ), max( 9, G.tileH * 15 / 40 ), TRUE ) );
		}
		const Bool nod = isNod();
		const char *side = nod ? "Nod" : "GDI";
		const Image *tile = findImage( "TibHUD_CGroup", side );
		const Image *tileOn = findImage( "TibHUD_CGroup", nod ? "NodOn" : "GDIOn" );
		const Image *tileOff = findImage( "TibHUD_CGroup", nod ? "NodOff" : "GDIOff" );
		const Image *frame = findImage( "TibHUD_CGroupUnit", "" );
		const Image *frameOn = findImage( "TibHUD_CGroupUnit", "On" );
		const Color yellow = GameMakeColor( 255, 214, 40, 255 );
		const Int rows = (Int)s_controlGroups.size();
		for( Int r = 0; r < rows; ++r )
		{
			ControlGroupRow &row = s_controlGroups[r];
			row.selected = controlGroupLit( row );	// (the selection as it is while drawing, as the units' frames)
			Int x, y;
			controlGroupTile( G, rows, r, &x, &y );
			const Image *art = row.number < 0 ? tileOff : ( row.selected ? tileOn : tile );
			if( art != nullptr )
				TheDisplay->drawImage( art, x, y, x + G.tileW, y + G.tileH );
			else
			{
				// (without C&C4's pictures: the tile in the side's colours)
				TheDisplay->drawFillRect( x, y, G.tileW, G.tileH, row.number < 0 ? GameMakeColor( 30, 38, 48, 220 ) : a.accentDim );
				TheDisplay->drawOpenRect( x, y, G.tileW, G.tileH, 1.0f, row.selected ? yellow : a.accent );
			}
			if( s_hoverControlGroup == r )
				TheDisplay->drawOpenRect( x + 1, y + 1, G.tileW - 2, G.tileH - 2, 1.0f, GameMakeColor( 255, 255, 255, 200 ) );
			if( row.number >= 0 )
			{
				UnicodeString digit;
				digit.format( L"%d", row.number );
				s_groupNumber->setText( digit );
				Int tw = 0, th = 0;
				s_groupNumber->getSize( &tw, &th );
				s_groupNumber->draw( x + ( G.tileW - tw ) / 2, y + ( G.tileH - th ) / 2, GameMakeColor( 255, 255, 255, 255 ), GameMakeColor( 0, 0, 0, 220 ) );
			}
			const Int shown = picturesShown( row );
			for( Int k = 0; k < shown; ++k )
			{
				const Object *obj = TheGameLogic->findObjectByID( row.units[k] );
				if( obj == nullptr )
					continue;
				Int px, py;
				controlGroupPicture( G, rows, r, k, &px, &py );
				const Bool lit = obj->getDrawable() != nullptr && obj->getDrawable()->isSelected();
				TheDisplay->drawFillRect( px, py, G.picture, G.picture, GameMakeColor( 2, 8, 14, 200 ) );
				const Image *picture = pictureOf( obj->getTemplate() );
				const Int inset = max( 1, G.picture / 12 );
				if( picture != nullptr )
					TheDisplay->drawImage( picture, px + inset, py + inset, px + G.picture - inset, py + G.picture - inset );
				if( TiberiumStart::isBeingDecommissioned( obj ) )
					TheDisplay->drawFillRect( px, py, G.picture, G.picture, GameMakeColor( 0, 0, 0, 150 ) );
				const Image *edge = lit ? frameOn : frame;
				if( edge != nullptr )
					TheDisplay->drawImage( edge, px, py, px + G.picture, py + G.picture );
				else
					TheDisplay->drawOpenRect( px, py, G.picture, G.picture, 1.0f, lit ? yellow : GameMakeColor( 220, 230, 240, 230 ) );
				if( s_hoverControlGroup == CGROUP_PICTURE_HIT + r * 64 + k )
					TheDisplay->drawOpenRect( px + 1, py + 1, G.picture - 2, G.picture - 2, 1.0f, GameMakeColor( 255, 255, 255, 200 ) );
			}
			if( (Int)row.units.size() > shown )
			{
				Int px, py;
				controlGroupPicture( G, rows, r, shown, &px, &py );
				UnicodeString more;
				more.format( L"+%d", (Int)row.units.size() - shown );
				s_text->setText( more );
				Int tw = 0, th = 0;
				s_text->getSize( &tw, &th );
				drawText( s_text, more, px + G.picture - tw, py + ( G.picture - th ) / 2, a.text );
			}
		}
		// the tooltip over what the mouse is on, to its row's left
		const Int hover = s_hoverControlGroup;
		const Int hoverRow = hover >= CGROUP_PICTURE_HIT ? ( hover - CGROUP_PICTURE_HIT ) / 64 : hover;
		if( hover >= 0 && hoverRow < rows && ( hover < CGROUP_PICTURE_HIT || ( hover - CGROUP_PICTURE_HIT ) % 64 < (Int)s_controlGroups[hoverRow].units.size() ) )
		{
			TiberiumTooltip::Card card;
			controlGroupCard( hover, &card );
			const ControlGroupRow &row = s_controlGroups[hoverRow];
			Int px, py;
			controlGroupPicture( G, rows, hoverRow, picturesShown( row ) + ( (Int)row.units.size() > picturesShown( row ) ? 1 : 0 ) - 1, &px, &py );
			Int tx, ty;
			controlGroupTile( G, rows, hoverRow, &tx, &ty );
			TiberiumTooltip::draw( card, min( px, tx ) - G.gap, ty + G.tileH, a.accent );
		}
	}

	WindowMsgHandledType inputControlGroups( GameWindow *, UnsignedInt msg, WindowMsgData mData1, WindowMsgData )
	{
		const Int mx = (Short)( mData1 & 0xFFFF ), my = (Short)( ( mData1 >> 16 ) & 0xFFFF );
		const Int hit = controlGroupHit( mx, my );
		switch( msg )
		{
			case GWM_MOUSE_POS:
				s_hoverControlGroup = hit;
				return hit >= 0 ? MSG_HANDLED : MSG_IGNORED;
			case GWM_MOUSE_LEAVING:
				s_hoverControlGroup = -1;
				return MSG_IGNORED;
			case GWM_LEFT_UP:
				if( hit < 0 )
					return MSG_IGNORED;
				clickControlGroup( hit, TheKeyboard != nullptr && TheKeyboard->isShift() );
				return MSG_HANDLED;
			case GWM_LEFT_DOWN:
			case GWM_RIGHT_DOWN:
			case GWM_RIGHT_UP:
			case GWM_WHEEL_UP:
			case GWM_WHEEL_DOWN:
				// (between the rows, the game's view has the mouse)
				return hit >= 0 ? MSG_HANDLED : MSG_IGNORED;
			default:
				return MSG_IGNORED;
		}
	}

	WindowMsgHandledType inputColumn( GameWindow *, UnsignedInt msg, WindowMsgData mData1, WindowMsgData )
	{
		const Int mx = (Short)( mData1 & 0xFFFF ), my = (Short)( ( mData1 >> 16 ) & 0xFFFF );
		HUDLayout L;
		computeLayout( &L );
		Int hit = -1;
		for( Int i = 0; i < buttonCount() && hit < 0; ++i )
		{
			Int x, y, w, h;
			buttonRect( L, i, &x, &y, &w, &h );
			if( mx >= x && mx < x + w && my >= y && my < y + h )
				hit = i;
		}
		switch( msg )
		{
			case GWM_MOUSE_POS:
				s_hoverButton = hit;
				return MSG_HANDLED;
			case GWM_MOUSE_LEAVING:
				s_hoverButton = -1;
				return MSG_HANDLED;
			case GWM_LEFT_UP:
				if( hit >= 0 )
					pressButton( hit );
				return MSG_HANDLED;
			case GWM_LEFT_DOWN:
			case GWM_RIGHT_DOWN:
			case GWM_RIGHT_UP:
			case GWM_WHEEL_UP:
			case GWM_WHEEL_DOWN:
				return MSG_HANDLED;
			default:
				return MSG_IGNORED;
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** what of the panel is at a point: a kind's card (0..), the portrait (100), Tiberium Project @feature the cards' page
		arrows (110, 111), a structure's own buttons (120..), the panel (200), else -1 */
	Int panelHit( Int mx, Int my )
	{
		HUDLayout L;
		computeLayout( &L );
		if( mx < L.px || mx >= L.px + L.pw || my < L.py || my >= L.py + L.ph )
			return -1;
		if( s_viewed != INVALID_ID )
		{
			for( size_t k = 0; k < s_structureButtons.size(); ++k )
			{
				Int x, y, w, h;
				structureButtonRect( L, (Int)k, &x, &y, &w, &h );
				if( mx >= x && mx < x + w && my >= y && my < y + h )
					return 120 + (Int)k;
			}
			Int x, y, size;
			portraitRect( L, &x, &y, &size );
			if( mx >= x && mx < x + size && my >= y && my < y + size )
				return 100;
		}
		else
		{
			const Int first = s_groupPage * GROUPS_PER_PAGE;
			for( Int i = first; i < (Int)s_groups.size() && i < first + GROUPS_PER_PAGE; ++i )
			{
				Int x, y, size;
				groupRect( L, i - first, &x, &y, &size );
				if( mx >= x && mx < x + size && my >= y && my < y + size )
					return i;
			}
			for( Int next = 0; next < 2 && groupPages() > 1; ++next )
			{
				Int x, y, size;
				pageRect( L, next, &x, &y, &size );
				if( mx >= x && mx < x + size && my >= y && my < y + size )
					return 110 + next;
			}
		}
		return 200;
	}

	//-----------------------------------------------------------------------------------------------
	void clickPanel( Int hit, Bool right, Bool ctrl = FALSE, Bool shift = FALSE )
	{
		if( hit == 100 )
		{
			// the portrait: the view goes to the unit
			const Object *obj = TheGameLogic->findObjectByID( s_viewed );
			if( obj != nullptr && TheTacticalView != nullptr )
				TheTacticalView->lookAt( obj->getPosition() );
		}
		else if( hit == 110 || hit == 111 )
		{
			// Tiberium Project @feature the cards' pages
			const Int n = groupPages();
			s_groupPage = ( s_groupPage + ( hit == 111 ? 1 : -1 ) + n ) % n;
		}
		else if( hit >= 120 && hit < 120 + MAX_STRUCTURE_BUTTONS )
		{
			if( !right )
				pressStructureButton( hit - 120 );
		}
		else if( hit >= 0 && hit < (Int)s_groups.size() )
		{
			// Tiberium Project @feature a click: only that kind; Ctrl and a click (or a right click): all but that kind; Shift
			// and a click: one of that kind fewer
			keepKind( hit, right || ctrl, shift && !right && !ctrl );
		}
	}

	//-----------------------------------------------------------------------------------------------
	WindowMsgHandledType inputPanel( GameWindow *, UnsignedInt msg, WindowMsgData mData1, WindowMsgData )
	{
		const Int mx = (Short)( mData1 & 0xFFFF ), my = (Short)( ( mData1 >> 16 ) & 0xFFFF );
		const Int hit = panelHit( mx, my );
		switch( msg )
		{
			case GWM_MOUSE_POS:
				s_hoverGroup = hit >= 0 && hit < 100 ? hit : -1;
				return hit >= 0 ? MSG_HANDLED : MSG_IGNORED;
			case GWM_MOUSE_LEAVING:
				s_hoverGroup = -1;
				return MSG_IGNORED;
			case GWM_LEFT_UP:
			case GWM_RIGHT_UP:
				if( hit < 0 )
					return MSG_IGNORED;
				clickPanel( hit, msg == GWM_RIGHT_UP, TheKeyboard != nullptr && TheKeyboard->isCtrl(), TheKeyboard != nullptr && TheKeyboard->isShift() );
				return MSG_HANDLED;
			case GWM_LEFT_DOWN:
			case GWM_RIGHT_DOWN:
			case GWM_WHEEL_UP:
			case GWM_WHEEL_DOWN:
				// (above the panel, between the command buttons, the game's view has the mouse)
				return hit >= 0 ? MSG_HANDLED : MSG_IGNORED;
			default:
				return MSG_IGNORED;
		}
	}

	//-----------------------------------------------------------------------------------------------
	WindowMsgHandledType inputTier( GameWindow *, UnsignedInt, WindowMsgData, WindowMsgData )
	{
		return MSG_IGNORED;
	}

	//-----------------------------------------------------------------------------------------------
	GameWindow *makeWindow( Int x, Int y, Int w, Int h, GameWinDrawFunc draw, GameWinInputFunc input )
	{
		GameWindow *win = TheWindowManager->winCreate( nullptr, WIN_STATUS_ENABLED | WIN_STATUS_ABOVE | WIN_STATUS_RIGHT_CLICK,
			x, y, w, h, nullptr, nullptr );
		if( win != nullptr )
		{
			win->winSetDrawFunc( draw );
			win->winSetInputFunc( input );
		}
		return win;
	}

	//-----------------------------------------------------------------------------------------------
	void fit( GameWindow *win, Int x, Int y, Int w, Int h )
	{
		Int cx = 0, cy = 0, cw = 0, ch = 0;
		win->winGetScreenPosition( &cx, &cy );
		win->winGetSize( &cw, &ch );
		if( cx != x || cy != y )
			win->winSetPosition( x, y );
		if( cw != w || ch != h )
			win->winSetSize( w, h );
	}

	//-----------------------------------------------------------------------------------------------
	/** the build tooltip Zero Hour shows over a command button: placed by its bar (now below the screen),
		so put above the command row, or beside the support powers */
	void placeTooltip( const HUDLayout &L )
	{
		static const NameKeyType tipID = NAMEKEY( "ControlBarPopupDescription.wnd:Parent" );
		GameWindow *tip = TheWindowManager->winGetWindowFromId( nullptr, tipID );
		if( tip == nullptr || tip->winIsHidden() || TheMouse == nullptr )
			return;
		const MouseIO *mouse = TheMouse->getMouseStatus();
		Int w = 0, h = 0;
		tip->winGetSize( &w, &h );
		Int x, y;
		if( mouse->pos.x >= L.rx )
		{
			// Tiberium Project @feature the command bar's Orders and cog tabs: above it, at the screen's right
			x = L.sw - w - L.gap;
			y = L.ry - h - L.gap;
		}
		else
		{
			// the abilities' slots in the panel: above the panel
			x = mouse->pos.x - w / 2;
			y = L.py - L.gap * 2 - h;
		}
		x = max( 0, min( x, L.sw - w ) );
		y = max( 0, min( y, L.sh - h ) );
		Int cx = 0, cy = 0;
		tip->winGetScreenPosition( &cx, &cy );
		if( cx != x || cy != y )
			tip->winSetPosition( x, y );
		// Tiberium Project @feature (11.25) its reasons kept current while it shows (a recharge counted down, the credits
		// found), twice a second
		static UnsignedInt s_refreshed = 0;
		const UnsignedInt now = timeGetTime();
		if( TiberiumTooltip::isOn() && now - s_refreshed >= 500 )
		{
			s_refreshed = now;
			TheControlBar->repopulateBuildTooltipLayout();
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** whether the HUD is wanted now: with the sidebar, its art there, the player one who plays */
	Bool wanted()
	{
		if( TheGlobalData == nullptr || !TheGlobalData->m_tiberiumSidebar || TheGameLogic == nullptr || !TheGameLogic->isInGame()
			|| TheGameLogic->isInShellGame() || TheWindowManager == nullptr || TheDisplay == nullptr || TheControlBar == nullptr
			|| TheInGameUI == nullptr || TheMappedImageCollection == nullptr )
			return FALSE;
		const Player *me = localPlayer();
		if( me == nullptr || me->isPlayerObserver() || TheGameLogic->isInReplayGame() )
			return FALSE;
		return TheMappedImageCollection->findImageByName( "TibHUD_PanelGDI" ) != nullptr;
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature Tab and Shift+Tab step the lit kind of several selected, before Zero Hour's key map (Tab is
		its Diplomacy, which keeps it with one kind or none selected) */
	class TiberiumHUDTranslator : public GameMessageTranslator
	{
	public:
		virtual GameMessageDisposition translateGameMessage( const GameMessage *msg ) override
		{
			const GameMessage::Type t = msg->getType();
			if( ( t != GameMessage::MSG_RAW_KEY_DOWN && t != GameMessage::MSG_RAW_KEY_UP ) || msg->getArgument( 0 )->integer != KEY_TAB )
				return KEEP_MESSAGE;
			const Int state = msg->getArgument( 1 )->integer;
			if( t == GameMessage::MSG_RAW_KEY_UP )
			{
				// (the release of a Tab taken here goes too)
				const Bool taken = s_tabDown;
				s_tabDown = FALSE;
				return taken ? DESTROY_MESSAGE : KEEP_MESSAGE;
			}
			if( !s_on || s_hidden || s_groups.size() < 2 || ( state & ( KEY_STATE_CONTROL | KEY_STATE_ALT ) ) != 0 )
				return KEEP_MESSAGE;
			if( ( state & KEY_STATE_AUTOREPEAT ) == 0 )
				stepActive( ( state & KEY_STATE_SHIFT ) != 0 ? -1 : 1 );
			s_tabDown = TRUE;
			return DESTROY_MESSAGE;
		}
	};
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumHUD::isOn()
{
	return s_on;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumHUD::isHidden()
{
	return s_on && s_hidden;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumHUD::getSidebarArea( Int *x, Int *y, Int *w, Int *h )
{
	if( !s_on || TheDisplay == nullptr )
		return FALSE;
	HUDLayout L;
	computeLayout( &L );
	*x = L.rx;
	*y = L.ry;
	*w = L.rw;
	*h = L.rh;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Real TiberiumHUD::getInterfaceHeight()
{
	// Tiberium Project @feature (11.29) the height the interface's text and parts are sized by: the HUD's scale in C&C4's
	// units (its screen 768 tall) while it is up, else the screen's height times the interface scale
	if( TheDisplay == nullptr )
		return BAR_REF_H;
	if( s_on )
	{
		HUDLayout L;
		computeLayout( &L );
		return L.b * BAR_REF_H;
	}
	return TheDisplay->getHeight() * TiberiumSettings::getInterfaceScale();
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumHUD::getCommandBar( Int *x, Int *y, Real *scale )
{
	if( !s_on || TheDisplay == nullptr )
		return FALSE;
	HUDLayout L;
	computeLayout( &L );
	*x = L.rx;
	*y = L.ry;
	*scale = L.b;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
void TiberiumHUD::update()
{
	if( !wanted() )
	{
		reset();
		return;
	}
	HUDLayout L;
	computeLayout( &L );
	if( s_column == nullptr )
	{
		s_column = makeWindow( L.lx, L.ly, L.lw, L.lh, drawColumn, inputColumn );
		s_panel = makeWindow( L.px, 0, L.pw, L.sh, drawPanel, inputPanel );
		s_tier = makeWindow( L.tierX, L.tierY, L.tierW, L.tierH, drawTier, inputTier );
		s_hold = TheWindowManager->winCreate( nullptr, WIN_STATUS_HIDDEN, 0, 0, 1, 1, nullptr, nullptr );
		s_crawler = makeWindow( 0, 0, 1, 1, drawCrawler, inputCrawler );
		s_jukebox = makeWindow( 0, 0, 1, 1, drawJukebox, inputJukebox );
		s_controlGroupWin = makeWindow( 0, 0, 1, 1, drawControlGroups, inputControlGroups );	// Tiberium Project @feature (11.27)
		if( s_column == nullptr || s_panel == nullptr || s_tier == nullptr || s_hold == nullptr || s_crawler == nullptr || s_jukebox == nullptr
				|| s_controlGroupWin == nullptr )
		{
			reset();
			return;
		}
		s_on = TRUE;
		s_buildButtons.clear();
	}

	// Zero Hour's bar: below the screen (the game may put it back: a stage change, a cinematic's end)
	static const NameKeyType masterID = NAMEKEY( "ControlBar.wnd:ControlBarParent" );
	GameWindow *master = TheWindowManager->winGetWindowFromId( nullptr, masterID );
	if( master != s_master )
	{
		s_master = master;
		if( master != nullptr )
			master->winGetPosition( &s_masterAt.x, &s_masterAt.y );
	}
	if( master != nullptr )
	{
		Int mx = 0, my = 0;
		master->winGetPosition( &mx, &my );
		if( my < L.sh * 2 )
			master->winSetPosition( mx, L.sh * 3 );
		if( TheTacticalView != nullptr && TheTacticalView->getHeight() != L.sh )
			TheControlBar->setFullViewportHeight();
	}
	// the game hides its bar for a cinematic: the HUD hides with it
	s_hidden = master != nullptr && master->winIsHidden();
	s_column->winHide( s_hidden );
	s_panel->winHide( s_hidden );
	s_tier->winHide( s_hidden );

	// the screen may have changed size
	fit( s_column, L.lx, L.ly, L.lw, L.lh );
	fit( s_panel, L.px, L.py, L.pw, L.sh - L.py );
	fit( s_tier, L.tierX, L.tierY, L.tierW, L.tierH );

	// Tiberium Project @feature DEPLOY MCV and DECOMMISSION on the radar panel's column
	{
		Int spots[2];
		const Int n = crawlerButtons( spots );
		if( n > 0 )
		{
			Int x, y, w, h;
			crawlerRect( L, n, 0, &x, &y, &w, &h );
			fit( s_crawler, x, y, w, L.ly - y );
		}
		s_crawler->winHide( n == 0 || s_hidden );
		if( n == 0 )
			s_hoverCrawler = -1;
	}

	// the radar, in the column
	static const NameKeyType radarID = NAMEKEY( "ControlBar.wnd:LeftHUD" );
	GameWindow *radar = TheWindowManager->winGetWindowFromId( nullptr, radarID );
	if( radar != nullptr )
		place( radar, s_column, L.radarX, L.radarY, L.radarS, L.radarS );

	// the command buttons: the abilities in the slots, the commands in the sidebar's Orders tab, the rest held
	collectSelection();
	sortCommands();
	GameWindow *bar = TiberiumSidebar::getWindow();
	std::vector<Bool> shown( MAX_COMMANDS_PER_SET, FALSE );
	for( size_t i = 0; i < s_slots.size(); ++i )
	{
		Int x, y, w, h;
		slotRect( L, (Int)i, &x, &y, &w, &h );
		const Int inset = max( 2, (Int)( 4.0f * L.s ) );
		place( TheControlBar->getCommandWindow( s_slots[i] ), s_panel, x + inset, y + inset, w - 2 * inset, h - 2 * inset );
		shown[s_slots[i]] = TRUE;
	}
	for( size_t i = 0; i < s_row.size() && bar != nullptr; ++i )
	{
		// Tiberium Project @feature in their cells, while the command bar shows its Orders tab and the row they are on
		Int x, y, w, h;
		if( !TiberiumSidebar::getOrderRect( (Int)i, &x, &y, &w, &h ) )
			continue;
		place( TheControlBar->getCommandWindow( s_row[i] ), bar, x, y, w, h );
		shown[s_row[i]] = TRUE;
	}
	for( Int i = 0; i < MAX_COMMANDS_PER_SET; ++i )
		if( !shown[i] && TheControlBar->getCommandWindow( i ) != nullptr )
			take( TheControlBar->getCommandWindow( i ), s_hold );

	// the support powers: the shortcut bar (after the control bar's own update: it slides it in from the right)
	GameWindow *shortcut = nullptr;
	const PlayerTemplate *pt = localPlayer()->getPlayerTemplate();
	if( pt != nullptr && pt->getSpecialPowerShortcutWinName().isNotEmpty() )
	{
		AsciiString name = pt->getSpecialPowerShortcutWinName();
		name.concat( ":GenPowersShortcutBarParent" );
		shortcut = TheWindowManager->winGetWindowFromId( nullptr, TheNameKeyGenerator->nameToKey( name ) );
	}
	if( shortcut != s_shortcut )
	{
		s_shortcut = shortcut;
		if( shortcut != nullptr )
			shortcut->winGetPosition( &s_shortcutAt.x, &s_shortcutAt.y );
	}
	// Tiberium Project @feature a faction without General's Points: its powers drawn in the command bar's cog tab,
	// the shortcut bar hidden; a side with them: the shortcut bar's buttons moved into the cog tab's cells, the bar
	// itself below the screen (out of sight, not hidden: the control bar keeps its buttons up to date while it is up)
	const Bool powers = powersWanted();
	s_shortcutShown = 0;
	if( powers )
	{
		collectPowers();
		if( shortcut != nullptr && !shortcut->winIsHidden() )
			shortcut->winHide( TRUE );
	}
	else if( shortcut != nullptr )
	{
		Int x = 0, y = 0;
		shortcut->winGetPosition( &x, &y );
		if( y < L.sh * 2 )
			shortcut->winSetPosition( x, L.sh * 3 );
		const Int count = min( (Int)pt->getSpecialPowerShortcutButtonCount(), (Int)MAX_SPECIAL_POWER_SHORTCUTS );
		AsciiString format = pt->getSpecialPowerShortcutWinName();
		format.concat( ":ButtonCommand%d" );
		for( Int i = 0; i < count; ++i )
		{
			AsciiString name;
			name.format( format.str(), i + 1 );
			GameWindow *win = TheWindowManager->winGetWindowFromId( shortcut, TheNameKeyGenerator->nameToKey( name ) );
			if( win == nullptr )
				continue;
			Int x, y, w, h;
			if( !win->winIsHidden() && !shortcut->winIsHidden() && bar != nullptr && TiberiumSidebar::getPowerRect( s_shortcutShown, &x, &y, &w, &h ) )
				place( win, bar, x, y, w, h );
			else if( win->winGetParent() != shortcut )
				take( win, s_hold );		// (its hotkey, which asks only whether the button itself is hidden, still works)
			if( !win->winIsHidden() && !shortcut->winIsHidden() )
				++s_shortcutShown;
		}
	}

	// Tiberium Project @feature the jukebox, while C&C4's music has the game
	const Bool music = TiberiumMusic::isActive();
	if( music )
	{
		std::vector<TiberiumMusic::Entry> entries;
		TiberiumMusic::getEntries( entries );
		JukeboxLayout J;
		jukeboxLayout( L, entries, &J );
		fit( s_jukebox, J.x, J.y, J.w, J.h );
	}
	s_jukebox->winHide( !music || s_hidden );

	// Tiberium Project @feature (11.27) C&C4's control groups bar, as the groups are now
	gatherControlGroups( &s_controlGroups );
	if( !s_controlGroups.empty() )
	{
		ControlGroupLayout G;
		controlGroupLayout( L, s_controlGroups, &G );
		fit( s_controlGroupWin, G.x, G.y, G.w, G.h );
	}
	s_controlGroupWin->winHide( s_controlGroups.empty() || s_hidden );

	placeTooltip( L );
}

//-------------------------------------------------------------------------------------------------
void TiberiumHUD::reset()
{
	if( !s_on && s_column == nullptr && s_moved.empty() )
		return;
	if( TheWindowManager != nullptr )
	{
		giveBack();
		if( s_column != nullptr )
			TheWindowManager->winDestroy( s_column );
		if( s_panel != nullptr )
			TheWindowManager->winDestroy( s_panel );
		if( s_tier != nullptr )
			TheWindowManager->winDestroy( s_tier );
		if( s_hold != nullptr )
			TheWindowManager->winDestroy( s_hold );
		if( s_crawler != nullptr )
			TheWindowManager->winDestroy( s_crawler );
		if( s_jukebox != nullptr )
			TheWindowManager->winDestroy( s_jukebox );
		if( s_controlGroupWin != nullptr )
			TheWindowManager->winDestroy( s_controlGroupWin );
	}
	s_moved.clear();
	s_column = s_panel = s_tier = s_hold = s_crawler = s_jukebox = s_controlGroupWin = nullptr;
	s_controlGroups.clear();
	s_hoverControlGroup = -1;
	s_lastPictureUnit = INVALID_ID;
	s_lastPictureClick = 0;
	s_hoverJukebox = -1;
	s_powerList.clear();
	s_powerListFrame = 0xFFFFFFFFu;
	s_shortcutShown = 0;
	s_hoverCrawler = -1;
	s_stanceMask = 0;
	s_stanceCommon = -1;
	s_hoverStance = -1;
	s_master = s_shortcut = nullptr;
	s_on = s_hidden = FALSE;
	s_row.clear();
	s_slots.clear();
	s_groups.clear();
	s_buildButtons.clear();
	s_viewed = INVALID_ID;
	s_hoverButton = s_hoverGroup = -1;
	if( s_name != nullptr && TheDisplayStringManager != nullptr )
	{
		TheDisplayStringManager->freeDisplayString( s_name );
		TheDisplayStringManager->freeDisplayString( s_text );
		TheDisplayStringManager->freeDisplayString( s_body );
	}
	if( s_groupNumber != nullptr && TheDisplayStringManager != nullptr )
		TheDisplayStringManager->freeDisplayString( s_groupNumber );
	s_groupNumber = nullptr;
	s_groupNumberHeight = 0;
	s_name = s_text = s_body = nullptr;
	s_fontHeight = 0;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumHUD::testPressPower( const char *buttonName )
{
	// Tiberium Project @feature (the test) a click on the cog tab's power with that button, wherever it stands
	if( !powersWanted() || buttonName == nullptr )
		return FALSE;
	collectPowers();
	for( size_t i = 0; i < s_powerList.size(); ++i )
	{
		if( s_powerList[i].button != nullptr && s_powerList[i].button->getName().compareNoCase( buttonName ) == 0 )
		{
			pressPower( (Int)i );
			return TRUE;
		}
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumHUD::testClickPart( const char *part, Int index, Bool right )
{
	if( !s_on || part == nullptr || index < 0 )
		return FALSE;
	if( strcmp( part, "button" ) == 0 && index < buttonCount() )
		return pressButton( index );
	if( strcmp( part, "row" ) == 0 || strcmp( part, "slot" ) == 0 )
	{
		const std::vector<Int> &which = strcmp( part, "row" ) == 0 ? s_row : s_slots;
		if( index >= (Int)which.size() )
			return FALSE;
		GameWindow *win = TheControlBar->getCommandWindow( which[index] );
		if( win == nullptr || !win->winGetEnabled() )
			return FALSE;
		TheWindowManager->winSendSystemMsg( win->winGetOwner(), right ? GBM_SELECTED_RIGHT : GBM_SELECTED, (WindowMsgData)win, 0 );
		return TRUE;
	}
	if( strcmp( part, "group" ) == 0 && index < (Int)s_groups.size() )
	{
		clickPanel( index, right );
		return TRUE;
	}
	if( strcmp( part, "cgroup" ) == 0 && index < (Int)s_controlGroups.size() )
	{
		// Tiberium Project @feature (11.27) a click on the control groups bar's index-th tile (from the top)
		clickControlGroup( index, FALSE );
		return TRUE;
	}
	if( ( strcmp( part, "cgroupunit" ) == 0 || strcmp( part, "cgroupunitshift" ) == 0 ) && index / 100 < (Int)s_controlGroups.size()
			&& index % 100 < (Int)s_controlGroups[index / 100].units.size() && index % 100 < 64 )
	{
		// Tiberium Project @feature (11.27) a click on a unit's picture in the bar: row * 100 + its place (Shift: added or taken off)
		clickControlGroup( CGROUP_PICTURE_HIT + ( index / 100 ) * 64 + index % 100, part[10] == 's' );
		return TRUE;
	}
	if( strcmp( part, "cgrouphover" ) == 0 )
	{
		// (the mouse over the bar: a tile by its row, a picture by row * 100 + its place, -1 off it; its tooltip drawn)
		s_hoverControlGroup = index >= 100 ? CGROUP_PICTURE_HIT + ( index / 100 ) * 64 + index % 100 : index;
		return TRUE;
	}
	if( ( strcmp( part, "groupctrl" ) == 0 || strcmp( part, "groupshift" ) == 0 ) && index < (Int)s_groups.size() )
	{
		// Tiberium Project @feature Ctrl and a click on a card (all but that kind), Shift and a click (one of it fewer)
		clickPanel( index, FALSE, part[5] == 'c', part[5] == 's' );
		return TRUE;
	}
	if( strcmp( part, "tab" ) == 0 && s_groups.size() > 1 )
	{
		// Tiberium Project @feature Tab (0) and Shift+Tab (1): the lit kind steps
		stepActive( index == 1 ? -1 : 1 );
		return TRUE;
	}
	if( strcmp( part, "page" ) == 0 && groupPages() > 1 )
	{
		clickPanel( index == 0 ? 110 : 111, FALSE );
		return TRUE;
	}
	if( strcmp( part, "sbutton" ) == 0 && index < (Int)s_structureButtons.size() )
	{
		// Tiberium Project @feature a structure's own button on its card
		clickPanel( 120 + index, right );
		return TRUE;
	}
	if( strcmp( part, "portrait" ) == 0 && s_viewed != INVALID_ID )
	{
		clickPanel( 100, right );
		return TRUE;
	}
	if( strcmp( part, "stance" ) == 0 && index >= 0 && index < STANCE_COUNT && stancesShown() && ( s_stanceMask & ( 1u << index ) ) != 0 )
	{
		// Tiberium Project @feature a click on the index-th stance button (in the command bar's Orders tab)
		return TiberiumSidebar::testClickPart( "stance", index, right );
	}
	if( strcmp( part, "stancehover" ) == 0 )
	{
		// (the mouse over the index-th stance button: its line in the command bar)
		return TiberiumSidebar::testClickPart( "stancehover", index, FALSE );
	}
	if( strcmp( part, "crawler" ) == 0 && index < TiberiumStartView::SPOT_CALL )
	{
		// Tiberium Project @feature a click on DEPLOY MCV (0) or DECOMMISSION (1) on the radar panel's column
		return TiberiumStartView::pressButton( index );
	}
	if( strcmp( part, "jukebox" ) == 0 && TiberiumMusic::isActive() && index <= 3 )
	{
		// Tiberium Project @feature the jukebox: 0 its header (open or shut), 1 Next, 2 the theme, 3 Hold
		std::vector<TiberiumMusic::Entry> entries;
		TiberiumMusic::getEntries( entries );
		pressJukebox( JUKEBOX_HEADER + index, entries );
		return TRUE;
	}
	if( strcmp( part, "track" ) == 0 && TiberiumMusic::isActive() && s_jukeboxOpen )
	{
		// ... its index-th track (open)
		std::vector<TiberiumMusic::Entry> entries;
		TiberiumMusic::getEntries( entries );
		if( index >= (Int)entries.size() )
			return FALSE;
		pressJukebox( index, entries );
		return TRUE;
	}
	if( strcmp( part, "power" ) == 0 )
	{
		// Tiberium Project @feature a click on the cog tab's index-th power
		return TiberiumSidebar::testClickPart( "power", index, right );
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (11.29) the layout audit (the test): for screens from 1024x768 to 5120x2160, 4:3 to 32:9, at
	interface scales of 75%, 100% and 150%, the HUD's parts (the radar's panel, the build panel, the selection panel,
	the tier bar, the two Crawler plates, the control groups bar with ten groups and the units in none, 13 places a row,
	and the jukebox's header) each inside the screen, none over another, the control groups' tiles and the text no
	smaller than readable; each problem named, then a count */
//-------------------------------------------------------------------------------------------------
void TiberiumHUD::auditLayout( char *buffer, Int size )
{
	if( buffer == nullptr || size <= 0 )
		return;
	static const Int SCREENS[][2] = { { 1024, 768 }, { 1280, 720 }, { 1280, 1024 }, { 1366, 768 }, { 1600, 900 }, { 1680, 1050 },
		{ 1920, 1080 }, { 1920, 1200 }, { 2560, 1080 }, { 2560, 1440 }, { 2560, 1600 }, { 3440, 1440 }, { 3840, 1600 },
		{ 3840, 2160 }, { 5120, 1440 }, { 5120, 2160 } };
	static const Real SCALES[] = { 0.75f, 1.0f, 1.25f, 1.5f, 1.75f, 2.0f };	// Tiberium Project (11.31) the settings' six
	struct Part { const char *name; Int x, y, w, h; };
	std::string out;
	Int cases = 0, problems = 0;
	for( size_t si = 0; si < sizeof( SCREENS ) / sizeof( SCREENS[0] ); ++si )
	{
		for( size_t ki = 0; ki < sizeof( SCALES ) / sizeof( SCALES[0] ); ++ki )
		{
			++cases;
			HUDLayout L;
			computeLayoutFor( &L, SCREENS[si][0], SCREENS[si][1], SCALES[ki] );
			std::vector<Part> parts;
			Part p;
			p.name = "radar panel"; p.x = L.lx; p.y = L.ly; p.w = L.lw; p.h = L.lh; parts.push_back( p );
			p.name = "build panel"; p.x = L.rx; p.y = L.ry; p.w = L.rw; p.h = L.rh; parts.push_back( p );
			p.name = "selection panel"; p.x = L.px; p.y = L.py; p.w = L.pw; p.h = L.ph; parts.push_back( p );
			p.name = "tier bar"; p.x = L.tierX; p.y = L.tierY; p.w = L.tierW; p.h = L.tierH; parts.push_back( p );
			for( Int i = 0; i < 2; ++i )
			{
				p.name = i == 0 ? "DEPLOY MCV plate" : "DECOMMISSION plate";
				crawlerRect( L, 2, i, &p.x, &p.y, &p.w, &p.h );
				parts.push_back( p );
			}
			std::vector<ControlGroupRow> rows( NUM_HOTKEY_SQUADS + 1 );
			for( size_t r = 0; r < rows.size(); ++r )
			{
				rows[r].number = r < (size_t)NUM_HOTKEY_SQUADS ? (Int)( ( r + 1 ) % NUM_HOTKEY_SQUADS ) : -1;
				rows[r].units.assign( CGROUP_MAX_PICTURES + 1, INVALID_ID );
				rows[r].selected = FALSE;
			}
			ControlGroupLayout G;
			controlGroupLayout( L, rows, &G, TRUE );	// (as with the jukebox up)
			p.name = "control groups"; p.x = G.x; p.y = G.y; p.w = G.w; p.h = G.h; parts.push_back( p );
			std::vector<TiberiumMusic::Entry> none;
			JukeboxLayout J;
			jukeboxLayout( L, none, &J );
			p.name = "jukebox"; p.x = J.x; p.y = J.y; p.w = J.w; p.h = J.h; parts.push_back( p );
			char head[48];
			snprintf( head, sizeof( head ), "%dx%d@%d", (int)L.sw, (int)L.sh, (int)( SCALES[ki] * 100.0f + 0.5f ) );
			std::string found;
			for( size_t i = 0; i < parts.size(); ++i )
			{
				const Part &a = parts[i];
				if( a.x < 0 || a.y < 0 || a.x + a.w > L.sw || a.y + a.h > L.sh )
					found += std::string( " " ) + a.name + " off the screen;";
				for( size_t j = i + 1; j < parts.size(); ++j )
				{
					const Part &c = parts[j];
					if( a.x < c.x + c.w && c.x < a.x + a.w && a.y < c.y + c.h && c.y < a.y + a.h )
						found += std::string( " " ) + a.name + " over " + c.name + ";";
				}
			}
			if( G.tileH < 16 )
				found += " control group tiles under 16 pixels;";
			if( 9.5f * L.s < 8.5f )
				found += " text under 9 pixels;";
			if( !found.empty() )
			{
				++problems;
				out += std::string( "; " ) + head + ":" + found;
			}
		}
	}
	snprintf( buffer, size, "%d screens and scales, %d with problems%s", (int)cases, (int)problems, out.c_str() );
}

//-------------------------------------------------------------------------------------------------
void TiberiumHUD::describe( char *buffer, Int size )
{
	if( buffer == nullptr || size <= 0 )
		return;
	if( !s_on )
	{
		snprintf( buffer, size, "off" );
		return;
	}
	HUDLayout L;
	computeLayout( &L );
	AsciiString row, slots;
	for( size_t i = 0; i < s_row.size(); ++i )
	{
		const CommandButton *b = (const CommandButton *)GadgetButtonGetData( TheControlBar->getCommandWindow( s_row[i] ) );
		row.concat( i == 0 ? "" : " " );
		row.concat( b != nullptr ? b->getName().str() : "?" );
	}
	for( size_t i = 0; i < s_slots.size(); ++i )
	{
		const CommandButton *b = (const CommandButton *)GadgetButtonGetData( TheControlBar->getCommandWindow( s_slots[i] ) );
		slots.concat( i == 0 ? "" : " " );
		slots.concat( b != nullptr ? b->getName().str() : "?" );
	}
	const Object *obj = s_viewed != INVALID_ID ? TheGameLogic->findObjectByID( s_viewed ) : nullptr;
	Real left = 0.0f, full = 0.0f, progress = 0.0f;
	Bool up = FALSE, isTier = FALSE;
	const Bool shield = obj != nullptr && ShieldSphereUpdate::getShieldOf( obj, &left, &full, &up );
	const Int tier = tierOf( &progress, &isTier );
	Int rx = 0, ry = 0;
	static const NameKeyType radarID = NAMEKEY( "ControlBar.wnd:LeftHUD" );
	GameWindow *radar = TheWindowManager->winGetWindowFromId( nullptr, radarID );
	if( radar != nullptr )
		radar->winGetScreenPosition( &rx, &ry );
	// (Tiberium Project @feature the cog tab's powers: how many, how many ready (drawn by the HUD), the support meter)
	Int powers = 0, readyPowers = 0;
	if( powersWanted() )
	{
		collectPowers();
		powers = (Int)s_powerList.size();
		for( size_t i = 0; i < s_powerList.size(); ++i )
			if( s_powerList[i].ready >= 1.0f && !s_powerList[i].off )
				++readyPowers;
	}
	else
		powers = s_shortcutShown;
	const Player *me = localPlayer();
	// (Tiberium Project @feature the stance buttons: which can be pressed, which is lit, where the first is: in the
	// command bar's Orders tab, or "not shown")
	char stances[112] = "";
	if( stancesShown() )
	{
		Int sx = -1, sy = -1, sw = 0, sh = 0;
		const Bool at = TiberiumSidebar::getStanceRect( 0, &sx, &sy, &sw, &sh );
		snprintf( stances, sizeof( stances ), "; stances %s%s%s%s lit %d %s %d,%d size %d", ( s_stanceMask & 1 ) ? "A" : "-", ( s_stanceMask & 2 ) ? "G" : "-",
			( s_stanceMask & 4 ) ? "P" : "-", ( s_stanceMask & 8 ) ? "F" : "-", (int)s_stanceCommon, at ? "at" : "not shown,", (int)sx, (int)sy, (int)sw );
	}
	// (Tiberium Project @feature the jukebox: where it is, open or not, its tracks, the one playing)
	char jukebox[256] = "none";
	if( TiberiumMusic::isActive() )
	{
		std::vector<TiberiumMusic::Entry> entries;
		TiberiumMusic::getEntries( entries );
		JukeboxLayout J;
		jukeboxLayout( L, entries, &J );
		AsciiString label;
		label.translate( TiberiumMusic::getTrackLabel() );
		snprintf( jukebox, sizeof( jukebox ), "%s at %d,%d size %dx%d, %d tracks, %d rows, playing %s",
			s_jukeboxOpen ? "open" : "shut", (int)J.x, (int)J.y, (int)J.w, (int)J.h, (int)entries.size(), (int)J.rows.size(), label.str() );
	}
	snprintf( buffer, size, "on%s; selected %d (%d kinds)%s%s%s%s; shield %s; orders [%s]; slots [%s]; %s %d (next %d%%); radar at %d,%d; view %d high; powers %d (%d ready)%s, meter %d/%d; jukebox %s",
		s_hidden ? " (hidden)" : "", (int)s_selected, (int)s_groups.size(), obj != nullptr ? ": " : "",
		obj != nullptr ? obj->getTemplate()->getName().str() : "", obj != nullptr && obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) ? " (being built)" : "", stances,
		shield ? ( up ? "up" : "down" ) : "none", row.str(), slots.str(), isTier ? "tier" : "rank", (int)tier, progress >= 0.0f ? (int)( progress * 100.0f ) : 0,
		(int)rx, (int)ry, TheTacticalView != nullptr ? (int)TheTacticalView->getHeight() : -1, (int)powers, (int)readyPowers,
		powersWanted() ? " drawn" : " Zero Hour's", me != nullptr ? (int)me->getSupportPoints() : 0, me != nullptr ? (int)me->getSupportPointsMax() : 0, jukebox );
	// Tiberium Project @feature the tier bar's command points and power, as drawn
	AsciiString cp;
	Bool lowPower = FALSE;
	UnicodeString counters = commandPointText();
	counters.concat( powerText( &lowPower ) );
	cp.translate( counters );
	const size_t written = strlen( buffer );
	if( written + 1 < (size_t)size )
		snprintf( buffer + written, size - written, "; tier bar '%s'", cp.str() );
	// Tiberium Project @feature (11.26) the card's chips, upgrade pictures, and counters or contained units
	if( obj != nullptr )
	{
		std::vector<Chip> chips;
		statusChips( obj, &chips );
		std::vector<const Image *> ups;
		std::string upNames;
		upgradeImages( obj, &ups, &upNames );
		std::string card = "; card chips [";
		for( size_t k = 0; k < chips.size(); ++k )
		{
			AsciiString c;
			c.translate( chips[k].text );
			card += k == 0 ? "" : ", ";
			card += c.str();
		}
		char more[64];
		snprintf( more, sizeof( more ), "], %d upgrade pictures (", (int)ups.size() );
		card += more;
		card += upNames + ")";
		if( countersShown( obj ) )
		{
			std::vector<const ThingTemplate *> kinds;
			counterUnits( obj, &kinds );
			AsciiString caption;
			caption.translate( counterCaption() );
			card += std::string( ", '" ) + caption.str() + "' [";
			for( size_t k = 0; k < kinds.size(); ++k )
				card += ( k == 0 ? "" : " " ) + std::string( kinds[k]->getName().str() );
			card += "]";
		}
		else if( obj->getContain() != nullptr && obj->getContain()->getContainCount() > 0 )
		{
			snprintf( more, sizeof( more ), ", contained %d", (int)obj->getContain()->getContainCount() );
			card += more;
		}
		const size_t at = strlen( buffer );
		if( at + 1 < (size_t)size )
			snprintf( buffer + at, size - at, "%s", card.c_str() );
	}
	// Tiberium Project @feature the lit kind of several, the cards' page, a structure's own buttons
	{
		AsciiString sb;
		for( size_t k = 0; k < s_structureButtons.size(); ++k )
		{
			AsciiString b;
			b.translate( structureButtonLabel( s_structureButtons[k] ) );
			sb.concat( k == 0 ? "" : " " );
			sb.concat( b );
		}
		Drawable *activeDraw = TheGameClient != nullptr ? TheGameClient->findDrawableByID( TiberiumHUD::getActiveDrawable() ) : nullptr;
		const size_t used = strlen( buffer );
		if( used + 1 < (size_t)size )
			snprintf( buffer + used, size - used, "; lit %s (bar for %s), page %d/%d; card buttons [%s]",
				s_activeKind != nullptr ? s_activeKind->getName().str() : "none",
				activeDraw != nullptr && activeDraw->getObject() != nullptr ? activeDraw->getObject()->getTemplate()->getName().str() : "the selection",
				(int)s_groupPage + 1, (int)groupPages(), sb.str() );
	}
	// Tiberium Project @feature DEPLOY MCV and DECOMMISSION on the radar panel's column
	Int spots[2];
	const Int crawlers = crawlerButtons( spots );
	for( Int i = 0; i < crawlers; ++i )
	{
		UnicodeString label;
		Bool dim = FALSE, lit = FALSE;
		TiberiumStartView::getButton( spots[i], &label, &dim, &lit );
		AsciiString a;
		a.translate( label );
		Int x, y, w, h;
		crawlerRect( L, crawlers, i, &x, &y, &w, &h );
		const size_t used = strlen( buffer );
		if( used + 1 < (size_t)size )
			snprintf( buffer + used, size - used, "; column %s%s%s at %d,%d", a.str(), dim ? " (dim)" : "", lit ? " (lit)" : "", (int)x, (int)y );
	}
	// Tiberium Project @feature (11.27) the control groups bar: each row's group (or "none"), its units by kind, lit while
	// the selection is the group; a unit being decommissioned counted apart; the bar's place
	std::string groups = "; control groups [";
	for( size_t r = 0; r < s_controlGroups.size(); ++r )
	{
		const ControlGroupRow &row = s_controlGroups[r];
		char head[48];
		snprintf( head, sizeof( head ), "%s%s: %d", r == 0 ? "" : ", ", row.number >= 0 ? std::string( 1, (char)( '0' + row.number ) ).c_str() : "none",
			(int)row.units.size() );
		groups += head;
		std::string kinds;
		const ThingTemplate *kind = nullptr;
		Int count = 0, leaving = 0;
		for( size_t k = 0; k <= row.units.size(); ++k )
		{
			const Object *obj = k < row.units.size() ? TheGameLogic->findObjectByID( row.units[k] ) : nullptr;
			const ThingTemplate *t = obj != nullptr ? obj->getTemplate() : nullptr;
			if( kind != nullptr && t != kind )
			{
				char one[96];
				snprintf( one, sizeof( one ), "%s%s x%d", kinds.empty() ? "" : " ", kind->getName().str(), (int)count );
				kinds += one;
				count = 0;
			}
			if( t != nullptr )
			{
				kind = t;
				++count;
				if( TiberiumStart::isBeingDecommissioned( obj ) )
					++leaving;
			}
		}
		groups += " (" + kinds + ")";
		if( leaving > 0 )
		{
			char tail[48];
			snprintf( tail, sizeof( tail ), " %d decommissioning", (int)leaving );
			groups += tail;
		}
		if( row.selected )
			groups += " lit";
	}
	groups += "]";
	if( !s_controlGroups.empty() )
	{
		ControlGroupLayout G;
		controlGroupLayout( L, s_controlGroups, &G );
		char at[64];
		snprintf( at, sizeof( at ), " at %d,%d %dx%d", (int)G.x, (int)G.y, (int)G.w, (int)G.h );
		groups += at;
	}
	const size_t usedGroups = strlen( buffer );
	if( usedGroups + 1 < (size_t)size )
		snprintf( buffer + usedGroups, size - usedGroups, "%s", groups.c_str() );
	// Tiberium Project @feature (11.29) the HUD's scale (C&C4's units to the screen's pixels) and the interface scale
	const size_t usedScale = strlen( buffer );
	if( usedScale + 1 < (size_t)size )
		snprintf( buffer + usedScale, size - usedScale, "; scale %.3f (interface %d%%), build panel at %d,%d %dx%d", (double)L.b,
			(int)( TiberiumSettings::getInterfaceScale() * 100.0f + 0.5f ), (int)L.rx, (int)L.ry, (int)L.rw, (int)L.rh );
}

//-------------------------------------------------------------------------------------------------
DrawableID TiberiumHUD::getActiveDrawable()
{
	// Tiberium Project @feature several kinds selected: the lit kind's first, read from the selection as it is now (the
	// control bar asks before the HUD's update has seen a new selection)
	if( !s_on || TheInGameUI == nullptr || TheInGameUI->getSelectCount() < 2 )
		return INVALID_DRAWABLE_ID;
	const DrawableList *selected = TheInGameUI->getAllSelectedDrawables();
	const ThingTemplate *firstKind = nullptr;
	Drawable *first = nullptr, *lit = nullptr;
	Bool mixed = FALSE;
	for( DrawableList::const_iterator it = selected->begin(); it != selected->end(); ++it )
	{
		const Object *obj = ( *it )->getObject();
		if( obj == nullptr || obj->isEffectivelyDead() || obj->isKindOf( KINDOF_IGNORED_IN_GUI ) )
			continue;
		if( first == nullptr )
		{
			first = *it;
			firstKind = obj->getTemplate();
		}
		else if( obj->getTemplate() != firstKind )
			mixed = TRUE;
		if( lit == nullptr && obj->getTemplate() == s_activeKind )
			lit = *it;
	}
	if( !mixed || first == nullptr || first->getObject()->getControllingPlayer() != localPlayer() )
		return INVALID_DRAWABLE_ID;
	return ( lit != nullptr ? lit : first )->getID();
}

GameMessageTranslator *TiberiumHUD::makeTranslator()
{
	return MSGNEW( "GameClientSubsystem" ) TiberiumHUDTranslator;
}

//-------------------------------------------------------------------------------------------------
Int TiberiumHUD::getOrderCount()
{
	return s_on ? (Int)s_row.size() : 0;
}

UnsignedInt TiberiumHUD::getStanceMask()
{
	return s_on ? s_stanceMask : 0;
}

void TiberiumHUD::drawStance( Int stance, Int x, Int y, Int w, Int h, Bool hover )
{
	if( s_on )
		drawStanceCell( stance, x, y, w, h, hover );
}

void TiberiumHUD::pressStance( Int stance )
{
	// the selected units take the stance (by the logic's command, so it is the same in a network game and in a replay)
	if( !s_on || stance < 0 || stance >= STANCE_COUNT || ( s_stanceMask & ( 1u << stance ) ) == 0 || TheMessageStream == nullptr )
		return;
	GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_TIBERIUM_SET_STANCE );
	msg->appendIntegerArgument( stance );
}

void TiberiumHUD::getStanceTip( Int stance, UnicodeString *tip )
{
	s_hoverStance = stance;
	*tip = plain( stanceTip( stance ) );
}

//-------------------------------------------------------------------------------------------------
Int TiberiumHUD::getPowerCount()
{
	if( !s_on )
		return 0;
	if( powersWanted() )
	{
		collectPowers();
		return (Int)s_powerList.size();
	}
	return s_shortcutShown;
}

Bool TiberiumHUD::drawsPowers()
{
	return s_on && powersWanted();
}

void TiberiumHUD::drawPower( Int i, Int x, Int y, Int w, Int h, Bool hover )
{
	if( drawsPowers() )
		drawPowerCell( i, x, y, w, h, hover );
}

void TiberiumHUD::clickPower( Int i )
{
	if( drawsPowers() )
		pressPower( i );
}

Bool TiberiumHUD::getPowerLine( Int i, UnicodeString *line )
{
	return drawsPowers() && powerLine( i, line );
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumHUD::getPowerCard( Int i, TiberiumTooltip::Card *card )
{
	if( !drawsPowers() || card == nullptr || i < 0 || i >= (Int)s_powerList.size() )
		return FALSE;
	const PowerEntry &e = s_powerList[i];
	TiberiumTooltip::cardForPower( e.button, e.power, TheGameLogic->findObjectByID( e.source ), card );
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
void TiberiumHUD::releaseWindows( GameWindow *parent )
{
	if( parent == nullptr )
		return;
	for( size_t i = 0; i < s_moved.size(); ++i )
	{
		Moved &m = s_moved[i];
		if( m.win->winGetParent() != parent )
			continue;
		if( s_hold != nullptr )
			m.win->winSetParent( s_hold );
		else
		{
			m.win->winSetParent( m.parent );
			m.win->winSetPosition( m.x, m.y );
			m.win->winSetSize( m.w, m.h );
		}
	}
}
