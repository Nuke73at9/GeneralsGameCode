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

// FILE: TiberiumSidebar.h ////////////////////////////////////////////////////////////////////////
// Tiberium Project @feature a sidebar in Red Alert 3's way (in C&C4's colours): always there on the
// right, whatever is selected, with tabs (Structures, Defenses, Infantry, Vehicles, Aircraft,
// Upgrades), a queue for each producer that builds that tab's things (each factory, each deployed
// Crawler), and the queue's items with their progress. A click on an item queues it at that
// producer (no need to select it); a right click cancels the last of it. A structure is placed by a
// builder (the selected one, else the nearest).
//
// On when the game's data asks for it (TiberiumGameData: TiberiumSidebar = Yes). Zero Hour's own bar
// stays for the selected objects' commands, unless the HUD is up (TiberiumHUD: C&C3's column, whose
// lower part the sidebar then is, and C&C4's selection panel). While a construction yard's structure is placed, the base's
// build areas (BuildAreaBehavior) are drawn on the ground (TiberiumGameData: BuildAreaCursor).
//
// Tiberium Project @feature C&C4's command bar tabs (1 Dec): Units (T), Upgrades (Y), the class tab (U: Structures, or the
// cog's powers for a side without structures, empty for C&C4's Offense), Orders (I: the selection's commands and stances,
// Zero Hour's own buttons moved in by the HUD), and the cog fifth (O) for a side with structures and powers both. A build
// tab shows every producer's items once; a click queues at the least busy producer that can make it now, and the counts
// are over them all. The arrows on the bottom line, a click on the top left square or the wheel step through the
// producers; the left column shows the shown one's production (a right click cancels an entry). The bar follows the
// selection: a factory to its Units tab, a building with upgrades to its Upgrades tab, a builder or a yard to Structures.
// Without the HUD, the build tabs only (Zero Hour's bar has the rest).
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include <vector>

class ThingTemplate;

class GameMessageTranslator;
class GameWindow;
class INI;

class TiberiumSidebar
{
public:
	/// once a frame in a game: makes the sidebar when the data asks for it, and keeps it up to date
	static void update();
	/// the end of a game: takes it down
	static void reset();
	/// the screen width the sidebar takes on the right (0 when off)
	static Int getWidth();
	/// test runs: a click at (fx, fy), fractions of the screen; whether the sidebar took it
	static Bool testClick( Real fx, Real fy, Bool right );
	/// test runs: a click on a part of the sidebar by what it is: "tab" (0 Units, 1 Upgrades, 2 Structures, 3 Orders,
	/// 4 the cog), "key" (a tab by its key's place: T Y U I O), "queue" (the tab's N-th producer shown), "arrow" (0 the
	/// producer before, 1 after), "portrait" (the top left square), "entry" (the shown producer's production), "item" (the
	/// tab's), "order" (the Orders tab's commands), "stance", "stancehover", "power" (the cog's); whether it was taken
	static Bool testClickPart( const char *part, Int index, Bool right );
	/// test runs: the tab shown and its queues' and items' counts, for the log
	static void describe( char *buffer, Int size );
	/// Tiberium Project @feature (11.25) test runs: the tooltip over the cell the cursor rests on ("none")
	static void describeTip( char *buffer, Int size );
	/// Tiberium Project @feature (11.29) whether the command bar's tooltip is up (the control groups bar under it steps aside)
	static Bool isTooltipShown();
	/// Tiberium Project @feature (11.26) the units the player's producers make now (the Units tab's items, C&C4's buttons left
	/// out): the card's counter units are found among them
	static void getUnitKinds( std::vector<const ThingTemplate *> *out );
	/// test runs: the clicks that follow are as with shift held (five at a time, hold and cancel)
	static void setTestShift( Bool shift );
	/// TiberiumGameData's BuildAreaCursor: how the base's build areas are drawn on the ground while a
	/// construction yard's structure is placed (a radius cursor's fields: Texture, Style, Color, ...)
	static void parseBuildAreaCursor( INI *ini, void *instance, void *store, const void *userData );
	/// test runs: how many build areas are drawn
	static Int getBuildAreasDrawn();

	// Tiberium Project @feature C&C4's command bar tabs
	/// whether the sidebar is up
	static Bool isUp();
	/// its window (the HUD moves Zero Hour's buttons into it)
	static GameWindow *getWindow();
	/// the screen rectangle of the Orders tab's i-th command (in the HUD's order), of its stance buttons, of the cog's i-th
	/// power: FALSE while that tab is not shown or its row is scrolled away
	static Bool getOrderRect( Int i, Int *x, Int *y, Int *w, Int *h );
	static Bool getStanceRect( Int stance, Int *x, Int *y, Int *w, Int *h );
	static Bool getPowerRect( Int i, Int *x, Int *y, Int *w, Int *h );
	/// the cog tab shown (the radar panel's Powers button), and whether it is
	static void openPowers();
	static Bool powersOpen();
	/// the tabs' keys and W, C&C4's matching selection (after the command buttons' hotkeys)
	static GameMessageTranslator *makeTranslator();
	/// W's press kept from Zero Hour's key map (its Select All Aircraft) while the command bar is up
	static GameMessageTranslator *makeKeyGuard();
};
