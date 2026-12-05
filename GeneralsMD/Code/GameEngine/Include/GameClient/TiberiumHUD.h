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

// FILE: TiberiumHUD.h ////////////////////////////////////////////////////////////////////////////
// Tiberium Project @feature the HUD in C&C4's layout: Zero Hour's bar along the bottom gives way to
//   - at the bottom left, C&C4's radar panel (its TacticalHUDCommandModeBar, drawn from its own shapes
//     and textures): the radar in its square, the menu, idle worker, beacon and general's buttons in
//     the slots of its column (the zones' in its top square); on the column, C&C4's DEPLOY MCV and
//     DECOMMISSION while they are up (TiberiumStartView)
//   - at the bottom right, C&C4's build panel (TacticalHUDMainCommandBar): the sidebar (TiberiumSidebar),
//     with the money, power and support points in its top boxes
//   - at the bottom in the middle, C&C4's selection panel, in its art (GDI's blue, Nod's red): the
//     selected unit's portrait, name and kind, its health, shield and rank, what it is; three of its
//     abilities in the slots at the panel's right; several kinds selected: a card for each kind, how many
//     and their health (a click keeps only that kind, Ctrl and a click drops it, Shift and a click drops
//     one of it), one kind lit (Tab and Shift+Tab step it), its portrait shown and the control bar showing
//     its commands and abilities; one of the player's structures: its production with a bar, and its own
//     Rally, Sell and Power buttons along its card's foot
//   - under it, C&C4's experience bar as the tier bar (the player's tier: the Tech Up upgrades, and the
//     one being researched)
// Tiberium Project @feature with C&C4's command bar tabs, the selection's other commands and its stances
// are in the sidebar's Orders tab, and the support powers in its cog tab: Zero Hour's own command buttons
// (and a side with General's Points, its shortcut bar's buttons) moved into the sidebar's cells, so they
// and their hotkeys work as they did; the Tiberium factions' powers drawn there by the HUD.
// Everything is sized by C&C4's units (its screen is 768 of them tall), as C&C4 places them.
//
// On with the sidebar, while the C&C4 art for it is there (TiberiumHUD.big: the TibHUD_* images,
// made from the player's own C&C4 by make_hudart.py). Interface only: the game's logic sees the same
// clicks and commands as with Zero Hour's bar.
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Common/GameType.h"
#include "GameClient/TiberiumTooltip.h"	// Tiberium Project @feature (11.25) the cog powers' tooltips

class GameMessageTranslator;
class GameWindow;
class UnicodeString;

class TiberiumHUD
{
public:
	/// once a frame in a game, after the control bar's: puts the HUD up (or takes it down) and keeps it up to date
	static void update();
	/// the end of a game: takes it down, giving Zero Hour's bar its windows back
	static void reset();
	/// whether the HUD is up (Zero Hour's bar is out of sight)
	static Bool isOn();
	/// whether the game hides its interface now (a cinematic hides the control bar): the HUD and sidebar hide with it
	static Bool isHidden();
	/// the screen rectangle the sidebar has: C&C4's build panel, bottom right; FALSE when off
	static Bool getSidebarArea( Int *x, Int *y, Int *w, Int *h );
	/// C&C4's build panel's top left corner on the screen, and its scale (C&C4's units to the screen's); FALSE when off
	static Bool getCommandBar( Int *x, Int *y, Real *scale );
	/// Tiberium Project @feature (11.29) the height the interface's text and parts are sized by (the screen's, at the HUD's
	/// scale: the interface scale, and narrow screens, change it)
	static Real getInterfaceHeight();
	/// test runs: a click on a part of the HUD by what it is: "button" (0 menu, 1 idle worker, 2 beacon,
	/// 3 general), "row" or "slot" (the commands in the sidebar's Orders tab and the abilities in the panel, in
	/// order), "group" (several kinds selected: the kinds, in order), "portrait", "stance" and "stancehover" (the
	/// Orders tab's), "power" (the cog tab's), "crawler" (0 DEPLOY MCV, 1 DECOMMISSION); whether something took it
	static Bool testClickPart( const char *part, Int index, Bool right );
	static Bool testPressPower( const char *buttonName );	///< (the test) a click on the cog tab's power with that button
	/// test runs: what the HUD shows, for the log
	static void describe( char *buffer, Int size );
	/// Tiberium Project @feature (11.29) (the test) the HUD's parts checked at many screens and interface scales
	static void auditLayout( char *buffer, Int size );

	// Tiberium Project @feature what the sidebar's Orders and cog tabs show (the HUD keeps the selection's state)
	/// the selection's commands for the Orders tab (Zero Hour's buttons: the HUD places them in the cells the sidebar gives)
	static Int getOrderCount();
	/// the stances the selected units can take between them (a bit a StanceType; 0: no stance buttons)
	static UnsignedInt getStanceMask();
	/// a stance button in a cell: its sign, lit when the units are all in it, dimmed when none can take it
	static void drawStance( Int stance, Int x, Int y, Int w, Int h, Bool hover );
	/// a stance button pressed: the selected units take the stance
	static void pressStance( Int stance );
	/// what a stance button does, for the sidebar's line
	static void getStanceTip( Int stance, UnicodeString *tip );
	/// the cog tab's powers: how many, and whether the HUD draws them (a faction without General's Points) or they
	/// are Zero Hour's shortcut buttons, placed in the cells the sidebar gives
	static Int getPowerCount();
	static Bool drawsPowers();
	/// the i-th power in a cell: its picture, its charge and countdown, its price (drawsPowers)
	static void drawPower( Int i, Int x, Int y, Int w, Int h, Bool hover );
	/// the i-th power pressed: aimed, or used at once (drawsPowers)
	static void clickPower( Int i );
	/// the i-th power's name and price, for the sidebar's line (drawsPowers)
	static Bool getPowerLine( Int i, UnicodeString *line );
	/// Tiberium Project @feature (11.25) the i-th power's tooltip: its price, recharge, description and why it cannot be used
	/// now (drawsPowers)
	static Bool getPowerCard( Int i, TiberiumTooltip::Card *card );
	/// Zero Hour's windows the HUD moved into a window that is going away go back to the HUD's keeping first
	static void releaseWindows( GameWindow *parent );
	/// Tiberium Project @feature several kinds selected: the lit kind's first drawable, which the control bar evaluates its
	/// commands for (as for an angry mob's nexus); else none
	static DrawableID getActiveDrawable();
	/// Tab and Shift+Tab: the lit kind (before Zero Hour's key map)
	static GameMessageTranslator *makeTranslator();
};
