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

// FILE: TiberiumSidebar.cpp //////////////////////////////////////////////////////////////////////
// Tiberium Project @feature the Red Alert 3 style sidebar (see TiberiumSidebar.h)
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/TiberiumSidebar.h"
#include "GameClient/TiberiumHUD.h"
#include "GameClient/TiberiumStartView.h"
#include "GameClient/TiberiumTooltip.h"

#include "Common/BuildAssistant.h"
#include "Common/GlobalData.h"
#include "Common/MessageStream.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/ThingTemplate.h"
#include "Common/Upgrade.h"
#include "GameClient/ControlBar.h"
#include "GameClient/GameClient.h"	// Tiberium Project @feature (11.29) the client frame
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/Drawable.h"
#include "GameClient/GameFont.h"
#include "GameClient/GameText.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/InGameUI.h"
#include "GameClient/Eva.h"	// Tiberium Project (14.03)
#include "GameClient/KeyDefs.h"
#include "GameClient/Keyboard.h"
#include "GameClient/Image.h"
#include "GameClient/RadiusDecal.h"
#include "GameClient/View.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/Module/BaseConstructionUpdate.h"
#include "GameLogic/Module/BuildAreaBehavior.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/TiberiumStart.h"

#include <algorithm>
#include <wchar.h>
#include <vector>

namespace
{
	/// Tiberium Project @feature C&C4's command bar tabs: Units, Upgrades, the class tab (Structures, or the cog's
	/// powers), Orders; a side with structures and powers both has the cog fifth
	enum SidebarTab
	{
		TAB_UNITS,
		TAB_UPGRADES,
		TAB_STRUCTURES,
		TAB_ORDERS,
		TAB_POWERS,
		TAB_COUNT
	};
	const char *const TAB_NAMES[TAB_COUNT] = { "Units", "Upgrades", "Structures", "Orders", "Powers" };
	/// the tabs' pictures in the art (TibHUD_Tab*): the tank, the base, the cog; Upgrades' chevron and Orders' arrows are drawn
	const char *const TAB_ART[TAB_COUNT] = { "Veh", nullptr, "Base", nullptr, "Tech" };

	enum
	{
		MAX_TAB_SLOTS = 5,			///< the tabs shown: four, five with the cog
		STANCES = 4,				///< the stance buttons in the Orders tab (StanceType's)
		ORDER_STANCE_CELL = 10	///< ... from this cell (the third row)
	};
	const char SLOT_KEYS[MAX_TAB_SLOTS] = { 'T', 'Y', 'U', 'I', 'O' };

	/// what is under the point (hitTest)
	enum
	{
		HIT_TAB = 0,				///< + the slot
		HIT_PORTRAIT = 50,	///< the panel's top left square: the shown producer
		HIT_PREV = 60,			///< the line's arrows: the shown producer, the one before or after
		HIT_NEXT = 61,
		HIT_CHIP = 100,			///< + the queue (without the HUD: the producers' chips)
		HIT_ENTRY = 150,		///< + the entry (in C&C4's build panel: the shown producer's production)
		HIT_ITEM = 200,			///< + the item (a build tab's) or the cell (Orders, the cog)
		HIT_NONE = -1
	};

	/// Tiberium Project @feature C&C4's buttons from the top (TiberiumStartView): CALL CRAWLER, the Crawler power's upgrade
	enum
	{
		SPECIAL_NONE,
		SPECIAL_CALL,
		SPECIAL_TIER
	};

	struct SidebarItem
	{
		const CommandButton *button;
		const ThingTemplate *thing;			///< a unit or a structure
		const UpgradeTemplate *upgrade;	///< or an upgrade
		Int special;										///< or one of C&C4's buttons (SPECIAL_)
	};

	/// a producer and what it builds of a tab (a factory's units; for structures, every builder of a kind)
	struct SidebarQueue
	{
		ObjectID producer;						///< the factory (a structure tab's: one of the builders)
		const ThingTemplate *kind;		///< the producer's (the label; builders are grouped by it)
		std::vector<SidebarItem> items;
	};

	/// an item's state over every producer that makes it
	struct ItemState
	{
		Int count;			///< queued, all of them together
		Real percent;		///< the furthest on (-1: none in production)
		Bool held;			///< one of them on hold
		Bool ready;			///< a construction yard has it built, to place
		Bool can;				///< one of them can make it now (money aside)
	};

	struct SidebarLayout
	{
		Int x, y, w, h;							///< the whole sidebar
		Int headerH, tabsY, tabsH, chipsY, chipH, chipsPerRow, gridY, cellW, cellH, gap, cols, infoY, infoH;
		// Tiberium Project @feature in C&C4's build panel (the HUD's, bottom right), each part where its art has it
		Bool panel;
		Real b;									///< C&C4's units to the screen's
		Int tabsX, tabsW;				///< the tabs' row
		Int chipsX, chipW;			///< the queues (the producers): in the panel, its left column's slots
		Int gridX, rowsFixed;		///< the grid's left edge; in the panel, its rows (its top: gridY)
		Int infoX, infoW;
		Int portX, portY, portS;	///< the panel's top left square: the current queue's producer
		Int boxY, boxH, boxX[3], boxW[3];	///< the panel's top boxes: the money, the power, the support points
	};

	GameWindow *s_window = nullptr;
	Bool s_hasYard = FALSE;		///< the player has a construction yard (Kane's Wrath's base): builders keep to defenses
	Int s_tab = TAB_UNITS;
	Int s_slotTab[MAX_TAB_SLOTS];	///< the tab in each place of the row
	Int s_slotCount = 4;
	ObjectID s_queueOf[TAB_COUNT];								///< each tab's shown queue (its producer)
	const ThingTemplate *s_queueKindOf[TAB_COUNT];			///< ... and its kind, when the producer is gone
	std::vector<SidebarQueue> s_queues[TAB_COUNT];
	std::vector<SidebarItem> s_items[TAB_COUNT];	///< Tiberium Project @feature what each build tab shows: every producer's, once each
	Int s_hoverItem = -1;			///< the item (a build tab's) or the cell (Orders, the cog) under the cursor
	Int s_hoverTab = -1;			///< Tiberium Project @feature the slot under the cursor (its name in the info box)
	Int s_hoverPart = HIT_NONE;	///< the arrows, the top left square, an entry: what else is under the cursor
	// Tiberium Project @feature (11.25) the tooltip over a cell: shown once the cursor has rested on it a moment (C&C4's), at once
	// in a test's hover
	const UnsignedInt TIP_DELAY_MS = 350;
	Int s_tipKey = -1;				///< the tab and cell the cursor rests on (-1: none)
	UnsignedInt s_tipSince = 0;
	Bool s_tipForced = FALSE;
	Int s_scroll[TAB_COUNT];	///< each tab's first row shown (a list longer than the grid scrolls by the wheel)
	UnsignedInt s_lastRefresh = 0;
	ObjectID s_lastSelected = INVALID_ID;	///< Tiberium Project: the object last selected (the bar follows it)
	Bool s_testShift = FALSE;				///< test runs: a click as with shift held
	/// Tiberium Project @feature the production asked for this logic frame, not yet the logic's: its frames, by producer
	/// (the least busy producer counts it)
	std::vector<ObjectID> s_pendingOf;
	std::vector<UnsignedInt> s_pendingFrames;
	UnsignedInt s_pendingFrame = 0xFFFFFFFFu;
	DisplayString *s_label = nullptr;
	DisplayString *s_small = nullptr;
	DisplayString *s_info = nullptr;
	Int s_fontScreenHeight = 0;

	RadiusDecalTemplate s_areaCursor;							///< how a build area is drawn (TiberiumGameData)
	std::vector<RadiusDecal *> s_areaDecals;			///< the build areas drawn, while a yard's structure is placed
	std::vector<Real> s_areaShown;								///< ... their centres and radii, to see when they change

	//-----------------------------------------------------------------------------------------------
	void clearBuildAreas()
	{
		for( size_t i = 0; i < s_areaDecals.size(); ++i )
			delete s_areaDecals[i];
		s_areaDecals.clear();
		s_areaShown.clear();
	}

	//-----------------------------------------------------------------------------------------------
	void collectArea( const Coord3D *center, Real radius, void *data )
	{
		std::vector<Real> *areas = (std::vector<Real> *)data;
		areas->push_back( center->x );
		areas->push_back( center->y );
		areas->push_back( center->z );
		areas->push_back( radius );
	}

	//-----------------------------------------------------------------------------------------------
	/** Kane's Wrath shows where a structure may go while it is placed: the base's build areas, drawn
		* on the ground, while the local player places a construction yard's structure */
	void updateBuildAreas()
	{
		const Player *me = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
		Object *source = TheInGameUI != nullptr && TheInGameUI->getPendingPlaceType() != nullptr && TheGameLogic != nullptr
			? TheGameLogic->findObjectByID( TheInGameUI->getPendingPlaceSourceObjectID() ) : nullptr;
		const BaseConstructionUpdate *yard = BaseConstructionUpdate::find( source );
		if( yard != nullptr && !( yard->isReady() && yard->getBuilding() == TheInGameUI->getPendingPlaceType() ) )
		{
			// the yard's structure was placed (or cancelled, or the yard lost): nothing left to place
			TheInGameUI->placeBuildAvailable( nullptr, nullptr );
			yard = nullptr;
		}
		if( me == nullptr || !s_areaCursor.valid() || yard == nullptr )
		{
			clearBuildAreas();
			return;
		}
		std::vector<Real> areas;
		BuildAreaBehavior::iterateAreas( me, collectArea, &areas );
		if( areas != s_areaShown )
		{
			clearBuildAreas();
			for( size_t i = 0; i + 3 < areas.size(); i += 4 )
			{
				const Coord3D center = { areas[i], areas[i + 1], areas[i + 2] };
				RadiusDecal *decal = new RadiusDecal;
				s_areaCursor.createRadiusDecal( center, areas[i + 3], me, *decal );
				s_areaDecals.push_back( decal );
			}
			s_areaShown = areas;
		}
		for( size_t i = 0; i < s_areaDecals.size(); ++i )
			s_areaDecals[i]->update();
	}

	//-----------------------------------------------------------------------------------------------
	/** whether the local player is Nod: on China's slots, its generals' too (the Black Hand, the Marked of
	Kane, C&C4's Nod), as the HUD has it */
	Bool isNod()
	{
		const Player *me = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
		// Tiberium Project @bugfix the generals' sides (ChinaTankGeneral...) took GDI's sidebar under Nod's panel
		return me != nullptr && ( me->getSide().compareNoCase( "China" ) == 0 || me->getBaseSide().compareNoCase( "China" ) == 0 );
	}

	//-----------------------------------------------------------------------------------------------
	/** the side's colours: GDI's (America's slots) steel blue, Nod's (China's) red, C&C4's */
	void sideColors( Color *accent, Color *accentDim )
	{
		const Bool nod = isNod();
		*accent = nod ? GameMakeColor( 214, 40, 40, 255 ) : GameMakeColor( 74, 160, 220, 255 );
		*accentDim = nod ? GameMakeColor( 110, 20, 20, 200 ) : GameMakeColor( 30, 80, 120, 200 );
	}

	//-----------------------------------------------------------------------------------------------
	void computeLayout( SidebarLayout *L )
	{
		const Int sw = TheDisplay->getWidth(), sh = TheDisplay->getHeight();
		// Tiberium Project @feature with the HUD up, C&C4's build panel at the bottom right: each part where the
		// panel's art (TacticalHUDMainCommandBar, 258 by 211 of C&C4's units) has it
		Int px = 0, py = 0;
		Real b = 1.0f;
		L->panel = TiberiumHUD::getCommandBar( &px, &py, &b );
		if( L->panel )
		{
			L->b = b;
			L->x = px;
			L->y = py;
			L->w = (Int)( 258.33f * b );
			L->h = (Int)( 211.33f * b );
			L->gap = max( 1, (Int)( 1.6f * b ) );
			L->headerH = 0;
			// the money, power and support points' boxes along the top
			L->boxY = py + (Int)( 13.0f * b );
			L->boxH = (Int)( 20.3f * b );
			const Real bx[3] = { 61.0f, 133.7f, 187.7f }, bw[3] = { 68.3f, 49.7f, 68.7f };
			for( Int i = 0; i < 3; ++i )
			{
				L->boxX[i] = px + (Int)( bx[i] * b );
				L->boxW[i] = (Int)( bw[i] * b );
			}
			// the tabs, in the row C&C4 had its own (at 60.7, 37.7: 195.5 by 31.4)
			L->tabsX = px + (Int)( 61.0f * b );
			L->tabsY = py + (Int)( 39.0f * b );
			L->tabsW = (Int)( 195.0f * b );
			L->tabsH = (Int)( 28.0f * b );
			// the producers: the top left square (the current one) and the four slots below it
			L->portX = px + (Int)( 13.0f * b );
			L->portY = py + (Int)( 13.0f * b );
			L->portS = (Int)( 42.3f * b );
			L->chipsX = px + (Int)( 18.0f * b );
			L->chipsY = py + (Int)( 66.0f * b );
			L->chipW = (Int)( 36.3f * b );
			L->chipH = (Int)( 33.8f * b );
			L->chipsPerRow = 1;
			// the grid: five by three cells of 37.6 by 37.3 from 64.7, 72.2
			L->cols = 5;
			L->rowsFixed = 3;
			L->gridX = px + (Int)( 64.7f * b ) + L->gap;
			L->gridY = py + (Int)( 72.2f * b ) + L->gap;
			L->cellW = (Int)( 37.6f * b ) - L->gap;
			L->cellH = (Int)( 37.3f * b ) - L->gap;
			// the bar along the bottom: what the cursor is on
			L->infoX = px + (Int)( 65.7f * b );
			L->infoY = py + (Int)( 187.3f * b );
			L->infoW = (Int)( 186.0f * b );
			L->infoH = (Int)( 19.3f * b );
			return;
		}
		// with the HUD up, the column below its radar and buttons (they have the money and power); else below
		// the game's clock line, above Zero Hour's bar, which spans the bottom
		const Bool hud = TiberiumHUD::getSidebarArea( &L->x, &L->y, &L->w, &L->h );
		if( !hud )
		{
			L->w = max( 200, min( sw * 22 / 100, sh * 40 / 100 ) );
			L->x = sw - L->w;
			L->y = max( 16, sh / 40 );
			L->h = sh * 74 / 100 - L->y;
		}
		L->b = 1.0f;
		L->gap = max( 3, L->w / 80 );
		L->headerH = hud ? 0 : max( 26, sh / 32 );
		L->tabsX = L->x + L->gap / 2;
		L->tabsW = L->w - L->gap;
		L->tabsY = L->y + L->headerH;
		// (C&C4's tab plates are 50 by 28)
		L->tabsH = max( 24, ( ( L->w - L->gap ) / MAX_TAB_SLOTS ) * 28 / 50 );
		L->chipsY = L->tabsY + L->tabsH + L->gap;
		L->chipH = max( 20, sh / 44 );
		L->chipsPerRow = 2;
		L->chipsX = L->x + L->gap;
		L->chipW = ( L->w - L->gap * ( L->chipsPerRow + 1 ) ) / L->chipsPerRow;
		L->cols = 3;
		L->rowsFixed = 0;
		L->gridX = L->x + L->gap;
		L->cellW = ( L->w - L->gap * ( L->cols + 1 ) ) / L->cols;
		L->cellH = L->cellW * 4 / 5;
		L->infoH = max( 48, sh / 14 );
		L->infoY = L->y + L->h - L->infoH;
		L->infoX = L->x + L->gap;
		L->infoW = L->w - 2 * L->gap;
		L->gridY = 0;	// after the chips (they wrap)
		L->portS = 0;
		L->boxH = 0;
	}

	//-----------------------------------------------------------------------------------------------
	Int chipRows( const SidebarLayout &L, Int count )
	{
		return count <= 0 ? 0 : ( count + L.chipsPerRow - 1 ) / L.chipsPerRow;
	}

	//-----------------------------------------------------------------------------------------------
	/** whether a tab has producers (a build tab), and so its chips */
	Bool isBuildTab( Int tab )
	{
		return tab == TAB_UNITS || tab == TAB_UPGRADES || tab == TAB_STRUCTURES;
	}

	//-----------------------------------------------------------------------------------------------
	Int gridTop( const SidebarLayout &L )
	{
		const Int chips = isBuildTab( s_tab ) ? (Int)s_queues[s_tab].size() : 0;
		return L.chipsY + chipRows( L, chips ) * ( L.chipH + L.gap ) + L.gap;
	}

	//-----------------------------------------------------------------------------------------------
	/** how many rows of items the grid shows */
	Int rowsFit( const SidebarLayout &L )
	{
		if( L.panel )
			return L.rowsFixed;
		return max( 1, ( L.infoY - gridTop( L ) - L.gap ) / ( L.cellH + L.gap ) );
	}

	//-----------------------------------------------------------------------------------------------
	/** the grid's top: below the chips, or (in C&C4's build panel) where its art has the grid */
	Int gridY( const SidebarLayout &L )
	{
		return L.panel ? L.gridY : gridTop( L );
	}

	//-----------------------------------------------------------------------------------------------
	/** a tab's place in the row (by its slot), and a queue chip's */
	void tabRect( const SidebarLayout &L, Int slot, Int *x, Int *w )
	{
		const Int tabW = L.tabsW / max( 1, s_slotCount );
		*x = L.tabsX + slot * tabW;
		*w = tabW;
	}

	void chipRect( const SidebarLayout &L, Int i, Int *x, Int *y )
	{
		*x = L.chipsX + ( i % L.chipsPerRow ) * ( L.chipW + L.gap );
		*y = L.chipsY + ( i / L.chipsPerRow ) * ( L.chipH + ( L.panel ? (Int)( 2.0f * L.b ) : L.gap ) );
	}

	/// how many queue chips show (C&C4's build panel has four slots: they show the shown producer's production)
	Int chipsShown( const SidebarLayout &L, Int count )
	{
		return L.panel ? 0 : count;
	}

	/// Tiberium Project @feature in C&C4's build panel, its left column's four slots: the shown producer's production
	void entryRect( const SidebarLayout &L, Int k, Int *x, Int *y )
	{
		*x = L.chipsX;
		*y = L.chipsY + k * ( L.chipH + (Int)( 2.0f * L.b ) );
	}

	//-----------------------------------------------------------------------------------------------
	/** a grid cell's rectangle, the grid scrolled to its tab's row; FALSE when that row is not shown */
	Bool cellRect( const SidebarLayout &L, Int cell, Int *x, Int *y )
	{
		const Int row = cell / L.cols - s_scroll[s_tab];
		if( cell < 0 || row < 0 || row >= rowsFit( L ) )
			return FALSE;
		*x = L.gridX + ( cell % L.cols ) * ( L.cellW + L.gap );
		*y = gridY( L ) + row * ( L.cellH + L.gap );
		return TRUE;
	}

	/// what of a cell a picture or one of Zero Hour's buttons in it takes (in C&C4's art: inside its frame)
	Int cellInset( const SidebarLayout &L, Bool styled )
	{
		return styled ? max( 2, L.cellW / 14 ) : 1;
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature the info line's arrows (the shown producer: the one before, the one after) */
	void arrowRect( const SidebarLayout &L, Bool next, Int *x, Int *y, Int *s )
	{
		*s = L.infoH;
		*x = next ? L.infoX + L.infoW - *s : L.infoX;
		*y = L.infoY + ( L.panel ? 0 : L.infoH - *s - L.gap );
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature the Orders tab's cells: the commands in order, and the stance buttons (when the selection has
		them) on the third row's first four cells */
	Int orderCell( Int i, Bool stances )
	{
		if( !stances || i < ORDER_STANCE_CELL )
			return i;
		return i == ORDER_STANCE_CELL ? ORDER_STANCE_CELL + STANCES : i + STANCES;
	}

	Int orderCells()
	{
		const Bool stances = TiberiumHUD::getStanceMask() != 0;
		const Int commands = TiberiumHUD::getOrderCount();
		Int cells = commands > 0 ? orderCell( commands - 1, stances ) + 1 : 0;
		if( stances )
			cells = max( cells, ORDER_STANCE_CELL + STANCES );
		return cells;
	}

	/// how many cells a tab has (its items, or the Orders tab's, or the cog's powers)
	Int cellCount( Int tab )
	{
		if( tab == TAB_ORDERS )
			return orderCells();
		if( tab == TAB_POWERS )
			return TiberiumHUD::getPowerCount();
		return (Int)s_items[tab].size();
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature the sidebar in C&C4's art (TiberiumHUD.big's TibHUD_* pictures, made from
		C&C4's build panel): RA3's layout, C&C4's look. Without them, plain panels. */
	struct SidebarArt
	{
		const Image *plateOff, *plateOn, *plateHover;
		const Image *tab[TAB_COUNT];
		const Image *cameo, *cameoHover, *grid;
	};

	const Image *sidebarImage( const char *name, const char *side )
	{
		if( TheMappedImageCollection == nullptr )
			return nullptr;
		AsciiString full;
		full.format( "TibHUD_%s%s", name, side );
		return TheMappedImageCollection->findImageByName( full );
	}

	/// whether the art is there (all of it)
	Bool getSidebarArt( SidebarArt *a )
	{
		const char *side = isNod() ? "Nod" : "GDI";
		AsciiString off, on;
		off.format( "%sOff", side );
		on.format( "%sOn", side );
		a->plateOff = sidebarImage( "Plate", off.str() );
		a->plateOn = sidebarImage( "Plate", on.str() );
		a->plateHover = sidebarImage( "Plate", "Hover" );
		Bool all = a->plateOff != nullptr && a->plateOn != nullptr && a->plateHover != nullptr;
		for( Int t = 0; t < TAB_COUNT; ++t )
		{
			a->tab[t] = TAB_ART[t] != nullptr ? sidebarImage( "Tab", TAB_ART[t] ) : nullptr;
			all = all && ( TAB_ART[t] == nullptr || a->tab[t] != nullptr );
		}
		a->cameo = sidebarImage( "Cameo", side );
		a->cameoHover = sidebarImage( "Cameo", "Hover" );
		a->grid = sidebarImage( "Grid", side );
		return all && a->cameo != nullptr && a->cameoHover != nullptr && a->grid != nullptr;
	}

	/// the panel's grid, tiled over a rectangle
	void drawGrid( const Image *grid, Int x, Int y, Int w, Int h, Int tile )
	{
		const Bool wasClipping = TheDisplay->isClippingEnabled();
		IRegion2D clip;
		clip.lo.x = x;
		clip.lo.y = y;
		clip.hi.x = x + w;
		clip.hi.y = y + h;
		TheDisplay->setClipRegion( &clip );
		TheDisplay->enableClipping( TRUE );
		for( Int ty = y; ty < y + h; ty += tile )
			for( Int tx = x; tx < x + w; tx += tile )
				TheDisplay->drawImage( grid, tx, ty, tx + tile, ty + tile, GameMakeColor( 255, 255, 255, 200 ) );
		TheDisplay->enableClipping( wasClipping );
	}

	/// a C&C4 plate (a tab's, a queue's): off, on, or under the cursor
	void drawPlate( const SidebarArt &a, Int x, Int y, Int w, Int h, Bool on, Bool hover, Bool dim )
	{
		const Image *plate = hover ? a.plateHover : ( on ? a.plateOn : a.plateOff );
		TheDisplay->drawImage( plate, x, y, x + w, y + h, dim ? GameMakeColor( 255, 255, 255, 110 ) : 0xFFFFFFFF );
	}

	/// Tiberium Project @feature the tabs without a picture in the art, drawn in lines: Upgrades C&C4's chevron, Orders
	/// four arrows from the middle
	void drawTabSign( Int tab, Int x, Int y, Int s, Color color )
	{
		const Real cx = x + s * 0.5f, cy = y + s * 0.5f, r = s * 0.36f;
		const Real w = max( 1.0f, s / 9.0f );
		if( tab == TAB_UPGRADES )
		{
			for( Int k = 0; k < 2; ++k )
			{
				const Real top = cy - r * 0.55f + k * r * 0.75f;
				TheDisplay->drawLine( (Int)( cx - r ), (Int)( top + r * 0.6f ), (Int)cx, (Int)top, w, color );
				TheDisplay->drawLine( (Int)cx, (Int)top, (Int)( cx + r ), (Int)( top + r * 0.6f ), w, color );
			}
		}
		else if( tab == TAB_ORDERS )
		{
			static const Int dir[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
			for( Int k = 0; k < 4; ++k )
			{
				const Real ex = cx + dir[k][0] * r, ey = cy + dir[k][1] * r;
				TheDisplay->drawLine( (Int)( cx + dir[k][0] * r * 0.25f ), (Int)( cy + dir[k][1] * r * 0.25f ), (Int)ex, (Int)ey, w, color );
				// the arrow's head
				const Real hx = dir[k][1] * r * 0.35f, hy = dir[k][0] * r * 0.35f;
				const Real bx = ex - dir[k][0] * r * 0.35f, by = ey - dir[k][1] * r * 0.35f;
				TheDisplay->drawLine( (Int)ex, (Int)ey, (Int)( bx + hx ), (Int)( by + hy ), w, color );
				TheDisplay->drawLine( (Int)ex, (Int)ey, (Int)( bx - hx ), (Int)( by - hy ), w, color );
			}
		}
	}

	/// a small arrow, pointing left or right (the info line's) or up or down (more rows of the grid)
	void drawArrow( Int cx, Int cy, Int size, Int dx, Int dy, Color color )
	{
		for( Int k = 0; k < size; ++k )
		{
			if( dx != 0 )
			{
				const Int x = cx - dx * size / 2 + dx * k;
				TheDisplay->drawLine( x, cy - ( size - k ), x, cy + ( size - k ), 1.0f, color );
			}
			else
			{
				const Int y = cy - dy * size / 2 + dy * k;
				TheDisplay->drawLine( cx - ( size - k ), y, cx + ( size - k ), y, 1.0f, color );
			}
		}
	}

	//-----------------------------------------------------------------------------------------------
	SidebarQueue *currentQueue()
	{
		if( !isBuildTab( s_tab ) )
			return nullptr;
		std::vector<SidebarQueue> &qs = s_queues[s_tab];
		if( qs.empty() )
			return nullptr;
		for( size_t i = 0; i < qs.size(); ++i )
			if( qs[i].producer == s_queueOf[s_tab] )
				return &qs[i];
		for( size_t i = 0; i < qs.size(); ++i )
			if( qs[i].kind == s_queueKindOf[s_tab] )
				return &qs[i];
		return &qs[0];
	}

	/// the shown queue's place among its tab's
	Int currentIndex()
	{
		const SidebarQueue *cur = currentQueue();
		return cur != nullptr ? (Int)( cur - &s_queues[s_tab][0] ) : -1;
	}

	/// Tiberium Project @feature the shown producer stepped: the arrows, the wheel, a click on the top left square
	void stepQueue( Int by )
	{
		if( !isBuildTab( s_tab ) || s_queues[s_tab].empty() )
			return;
		const Int n = (Int)s_queues[s_tab].size();
		const Int i = ( ( currentIndex() + by ) % n + n ) % n;
		s_queueOf[s_tab] = s_queues[s_tab][i].producer;
		s_queueKindOf[s_tab] = s_queues[s_tab][i].kind;
	}

	//-----------------------------------------------------------------------------------------------
	/** the tab a factory's thing goes on */
	Int tabOf( const ThingTemplate *t )
	{
		return t->isKindOf( KINDOF_STRUCTURE ) ? TAB_STRUCTURES : TAB_UNITS;
	}

	/// a structure that defends (Zero Hour's base defenses, what can attack): with a construction yard, the builders' own
	Bool isDefense( const ThingTemplate *t )
	{
		return t->isKindOf( KINDOF_FS_BASE_DEFENSE ) || t->isKindOf( KINDOF_CAN_ATTACK );
	}

	/// the same item (the same thing, upgrade or button of C&C4's)
	Bool sameItem( const SidebarItem &a, const SidebarItem &b )
	{
		return a.thing == b.thing && a.upgrade == b.upgrade && a.special == b.special;
	}

	Bool offers( const SidebarQueue &q, const SidebarItem &item )
	{
		for( size_t i = 0; i < q.items.size(); ++i )
			if( sameItem( q.items[i], item ) )
				return TRUE;
		return FALSE;
	}

	//-----------------------------------------------------------------------------------------------
	void addItem( Int tab, ObjectID producer, const ThingTemplate *kind, Bool groupByKind, const SidebarItem &item )
	{
		std::vector<SidebarQueue> &qs = s_queues[tab];
		SidebarQueue *q = nullptr;
		for( size_t i = 0; i < qs.size() && q == nullptr; ++i )
			if( groupByKind ? qs[i].kind == kind : qs[i].producer == producer )
				q = &qs[i];
		if( q == nullptr )
		{
			SidebarQueue nq;
			nq.producer = producer;
			nq.kind = kind;
			qs.push_back( nq );
			q = &qs.back();
		}
		if( !offers( *q, item ) )
			q->items.push_back( item );
	}

	//-----------------------------------------------------------------------------------------------
	/** a producer's command set, and the pages it leads to (a Crawler's) */
	void collectCommandSet( Object *obj, const CommandSet *set, Int depth )
	{
		if( set == nullptr || depth > 4 )
			return;
		const Bool builder = obj->isKindOf( KINDOF_DOZER );
		ProductionUpdateInterface *pu = obj->getProductionUpdateInterface();
		for( Int i = 0; i < MAX_COMMANDS_PER_SET; ++i )
		{
			const CommandButton *b = set->getCommandButton( i );
			if( b == nullptr )
				continue;
			SidebarItem item = { b, nullptr, nullptr, SPECIAL_NONE };
			switch( b->getCommandType() )
			{
				case GUI_COMMAND_UNIT_BUILD:
					item.thing = b->getThingTemplate();
					if( item.thing != nullptr && pu != nullptr )
						addItem( tabOf( item.thing ), obj->getID(), obj->getTemplate(), FALSE, item );
					break;
				case GUI_COMMAND_DOZER_CONSTRUCT:
					item.thing = b->getThingTemplate();
					// (with a construction yard, its builders keep to the defenses)
					if( item.thing != nullptr && builder && !( s_hasYard && !isDefense( item.thing ) ) )
						addItem( TAB_STRUCTURES, obj->getID(), obj->getTemplate(), TRUE, item );
					break;
				case GUI_COMMAND_PLAYER_UPGRADE:
					item.upgrade = b->getUpgradeTemplate();
					if( item.upgrade != nullptr && pu != nullptr )
						addItem( TAB_UPGRADES, obj->getID(), obj->getTemplate(), FALSE, item );
					break;
				case GUI_COMMAND_COMMAND_SET_PAGE:
					collectCommandSet( obj, TheControlBar->findCommandSet( b->getPageCommandSetName() ), depth + 1 );
					break;
				default:
					break;
			}
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** a construction yard's structures (BaseConstructionUpdate's command set) on the Structures tab */
	void collectYard( Object *obj, BaseConstructionUpdate *base )
	{
		// (its set and the pages its page buttons lead to)
		const CommandSet *set = TheControlBar->findCommandSet( base->getCommandSetName() );
		const CommandSet *pages[ ControlBar::MAX_COMMAND_SET_PAGES ];
		const Int pageCount = TheControlBar->getCommandSetPages( set, pages, ControlBar::MAX_COMMAND_SET_PAGES );
		for( Int i = 0; i < MAX_COMMANDS_PER_SET * pageCount; ++i )
		{
			const CommandButton *b = pages[ i / MAX_COMMANDS_PER_SET ]->getCommandButton( i % MAX_COMMANDS_PER_SET );
			if( b == nullptr || b->getCommandType() != GUI_COMMAND_DOZER_CONSTRUCT || !base->builds( b->getThingTemplate() ) )
				continue;
			SidebarItem item = { b, b->getThingTemplate(), nullptr, SPECIAL_NONE };
			addItem( TAB_STRUCTURES, obj->getID(), obj->getTemplate(), FALSE, item );
		}
	}

	//-----------------------------------------------------------------------------------------------
	void findYard( Object *obj, void * )
	{
		if( obj != nullptr && !obj->isEffectivelyDead() && !obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION )
			&& BaseConstructionUpdate::find( obj ) != nullptr )
			s_hasYard = TRUE;
	}

	//-----------------------------------------------------------------------------------------------
	void collectObject( Object *obj, void * )
	{
		if( obj == nullptr || obj->isEffectivelyDead() || obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION )
			|| obj->testStatus( OBJECT_STATUS_SOLD ) || obj->isContained() )
			return;
		BaseConstructionUpdate *base = BaseConstructionUpdate::find( obj );
		if( base != nullptr )
			collectYard( obj, base );
		if( obj->getProductionUpdateInterface() == nullptr && !obj->isKindOf( KINDOF_DOZER ) )
			return;
		const CommandSet *set = TheControlBar->findCommandSet( obj->getCommandSetString() );
		collectCommandSet( obj, set, 0 );
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature the order a build tab's producers' items come in: infantry's, then vehicles', then aircraft's
		(by a producer's first unit); base structures before defenses; then by the producer's name, so it holds still */
	Int queueRank( Int tab, const SidebarQueue &q )
	{
		const ThingTemplate *t = !q.items.empty() ? q.items[0].thing : nullptr;
		if( t == nullptr )
			return 0;
		if( tab == TAB_UNITS )
			return t->isKindOf( KINDOF_INFANTRY ) ? 0 : ( t->isKindOf( KINDOF_AIRCRAFT ) ? 2 : 1 );
		if( tab == TAB_STRUCTURES )
			return BaseConstructionUpdate::find( TheGameLogic->findObjectByID( q.producer ) ) != nullptr ? 0 : 1;
		return 0;
	}

	struct QueueOrder
	{
		Int tab;
		bool operator()( const SidebarQueue &a, const SidebarQueue &b ) const
		{
			const Int ra = queueRank( tab, a ), rb = queueRank( tab, b );
			if( ra != rb )
				return ra < rb;
			if( a.kind == nullptr || b.kind == nullptr )
				return a.kind != nullptr;
			return strcmp( a.kind->getName().str(), b.kind->getName().str() ) < 0;
		}
	};

	/// each build tab's items: every producer's, once each, in its producers' order; on Units, CALL CRAWLER at the end;
	/// on Upgrades, the Crawler power's upgrade at the first page's last cell (C&C4's third tier row)
	void collectItems( Int tab )
	{
		std::vector<SidebarItem> &out = s_items[tab];
		out.clear();
		std::vector<SidebarQueue> &qs = s_queues[tab];
		QueueOrder order = { tab };
		std::stable_sort( qs.begin(), qs.end(), order );
		std::vector<SidebarItem> defenses;
		for( size_t i = 0; i < qs.size(); ++i )
		{
			for( size_t k = 0; k < qs[i].items.size(); ++k )
			{
				const SidebarItem &item = qs[i].items[k];
				Bool seen = FALSE;
				for( size_t j = 0; j < out.size() && !seen; ++j )
					seen = sameItem( out[j], item );
				for( size_t j = 0; j < defenses.size() && !seen; ++j )
					seen = sameItem( defenses[j], item );
				if( seen )
					continue;
				if( tab == TAB_STRUCTURES && item.thing != nullptr && isDefense( item.thing ) )
					defenses.push_back( item );
				else
					out.push_back( item );
			}
		}
		out.insert( out.end(), defenses.begin(), defenses.end() );
		SidebarItem special = { nullptr, nullptr, nullptr, SPECIAL_NONE };
		if( tab == TAB_UNITS && TiberiumStartView::getButton( TiberiumStartView::SPOT_CALL, nullptr, nullptr, nullptr ) )
		{
			special.special = SPECIAL_CALL;
			out.push_back( special );
		}
		if( tab == TAB_UPGRADES && TiberiumStartView::getButton( TiberiumStartView::SPOT_TIER, nullptr, nullptr, nullptr ) )
		{
			special.special = SPECIAL_TIER;
			const size_t at = 14;
			out.insert( out.size() > at ? out.begin() + at : out.end(), special );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature the tabs in their places: Units, Upgrades, the class tab, Orders, and the cog fifth for a
		side that has structures and powers both. The class tab: Structures, the cog without structures, Structures
		(empty) without either (C&C4's Offense). */
	Bool hasContent( Int tab )
	{
		if( tab == TAB_ORDERS )
			return TRUE;
		if( tab == TAB_POWERS )
			return TiberiumHUD::getPowerCount() > 0;
		return !s_items[tab].empty();
	}

	void collectSlots()
	{
		const Bool structures = !s_queues[TAB_STRUCTURES].empty();
		const Bool powers = TiberiumHUD::isOn() && TiberiumHUD::getPowerCount() > 0;
		s_slotTab[0] = TAB_UNITS;
		s_slotTab[1] = TAB_UPGRADES;
		s_slotTab[2] = structures || !powers ? TAB_STRUCTURES : TAB_POWERS;
		s_slotTab[3] = TAB_ORDERS;
		s_slotTab[4] = TAB_POWERS;
		// (the Orders tab and the cog with the HUD only: it has the selection's commands and the powers)
		s_slotCount = !TiberiumHUD::isOn() ? 3 : ( structures && powers ? 5 : 4 );
	}

	Int slotOf( Int tab )
	{
		for( Int i = 0; i < s_slotCount; ++i )
			if( s_slotTab[i] == tab )
				return i;
		return -1;
	}

	//-----------------------------------------------------------------------------------------------
	void refresh()
	{
		for( Int t = 0; t < TAB_COUNT; ++t )
		{
			s_queues[t].clear();
			s_items[t].clear();
		}
		Player *me = ThePlayerList->getLocalPlayer();
		if( me == nullptr )
			return;
		s_hasYard = FALSE;
		me->iterateObjects( findYard, nullptr );
		me->iterateObjects( collectObject, nullptr );
		for( Int t = 0; t < TAB_COUNT; ++t )
			if( isBuildTab( t ) )
				collectItems( t );
		collectSlots();
		if( slotOf( s_tab ) < 0 )
			s_tab = TAB_UNITS;
	}

	//-----------------------------------------------------------------------------------------------
	/** how many of the item the queue's producer has queued, and the first one's progress (or -1) */
	void queued( const SidebarQueue &q, const SidebarItem &item, Int *count, Real *percent, Bool *held = nullptr )
	{
		*count = 0;
		*percent = -1.0f;
		if( held != nullptr )
			*held = FALSE;
		Object *producer = TheGameLogic->findObjectByID( q.producer );
		BaseConstructionUpdate *base = BaseConstructionUpdate::find( producer );
		if( base != nullptr && item.thing != nullptr && base->builds( item.thing ) )
		{
			if( base->getBuilding() == item.thing )
			{
				*count = 1;
				*percent = base->getPercent();
			}
			return;
		}
		ProductionUpdateInterface *pu = producer != nullptr ? producer->getProductionUpdateInterface() : nullptr;
		if( pu == nullptr )
			return;
		Bool first = TRUE;
		for( const ProductionEntry *e = pu->firstProduction(); e != nullptr; e = pu->nextProduction( e ) )
		{
			const Bool same = item.thing != nullptr ? e->getProductionObject() == item.thing : e->getProductionUpgrade() == item.upgrade;
			if( same )
			{
				++*count;
				if( first )
					*percent = e->getPercentComplete();
				if( held != nullptr && e->isHeld() )
					*held = TRUE;
			}
			first = FALSE;
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** whether the item can be had now (its prerequisites; money aside) */
	Bool available( const SidebarQueue &q, const SidebarItem &item )
	{
		Object *producer = TheGameLogic->findObjectByID( q.producer );
		Player *me = ThePlayerList->getLocalPlayer();
		if( producer == nullptr || me == nullptr )
			return FALSE;
		if( item.upgrade != nullptr )
			return !me->hasUpgradeComplete( item.upgrade ) && !me->hasUpgradeInProduction( item.upgrade )
				&& TheUpgradeCenter->canAffordUpgrade( me, item.upgrade, FALSE );
		// a construction yard's: by the yard's own list (its command set is not the yard's)
		const BaseConstructionUpdate *yard = BaseConstructionUpdate::find( producer );
		if( yard != nullptr && yard->builds( item.thing ) )
			return yard->canBuildNow( item.thing );
		return TheBuildAssistant->isPossibleToMakeUnit( producer, item.thing );
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature an item over every producer of its tab that makes it */
	void itemState( Int tab, const SidebarItem &item, ItemState *st )
	{
		st->count = 0;
		st->percent = -1.0f;
		st->held = st->ready = st->can = FALSE;
		if( item.special != SPECIAL_NONE )
		{
			Bool dim = TRUE;
			TiberiumStartView::getButton( item.special == SPECIAL_CALL ? TiberiumStartView::SPOT_CALL : TiberiumStartView::SPOT_TIER, nullptr, &dim, nullptr );
			st->can = !dim;
			return;
		}
		const std::vector<SidebarQueue> &qs = s_queues[tab];
		for( size_t i = 0; i < qs.size(); ++i )
		{
			if( !offers( qs[i], item ) )
				continue;
			Int count = 0;
			Real percent = -1.0f;
			Bool held = FALSE;
			queued( qs[i], item, &count, &percent, &held );
			st->count += count;
			st->percent = max( st->percent, percent );
			st->held = st->held || held;
			const BaseConstructionUpdate *yard = BaseConstructionUpdate::find( TheGameLogic->findObjectByID( qs[i].producer ) );
			if( yard != nullptr && yard->isReady() && yard->getBuilding() == item.thing )
				st->ready = TRUE;
			st->can = st->can || available( qs[i], item );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature how busy a producer is: the frames its production has left, and what was asked of it this
		logic frame (not yet the logic's) */
	UnsignedInt pendingOf( ObjectID id )
	{
		if( TheGameLogic->getFrame() != s_pendingFrame )
		{
			s_pendingOf.clear();
			s_pendingFrames.clear();
			s_pendingFrame = TheGameLogic->getFrame();
		}
		for( size_t i = 0; i < s_pendingOf.size(); ++i )
			if( s_pendingOf[i] == id )
				return s_pendingFrames[i];
		return 0;
	}

	void addPending( ObjectID id, UnsignedInt frames )
	{
		pendingOf( id );
		for( size_t i = 0; i < s_pendingOf.size(); ++i )
		{
			if( s_pendingOf[i] == id )
			{
				s_pendingFrames[i] += frames;
				return;
			}
		}
		s_pendingOf.push_back( id );
		s_pendingFrames.push_back( frames );
	}

	UnsignedInt busyOf( Object *producer )
	{
		Player *me = ThePlayerList->getLocalPlayer();
		ProductionUpdateInterface *pu = producer->getProductionUpdateInterface();
		UnsignedInt frames = pendingOf( producer->getID() );
		for( const ProductionEntry *e = pu != nullptr ? pu->firstProduction() : nullptr; e != nullptr; e = pu->nextProduction( e ) )
		{
			Int total = 0;
			if( e->getProductionType() == PRODUCTION_UNIT && e->getProductionObject() != nullptr )
				total = e->getProductionObject()->calcTimeToBuild( me );
			else if( e->getProductionType() == PRODUCTION_UPGRADE && e->getProductionUpgrade() != nullptr )
				total = e->getProductionUpgrade()->calcTimeToBuild( me );
			const Real left = 1.0f - min( 100.0f, max( 0.0f, e->getPercentComplete() ) ) / 100.0f;
			frames += (UnsignedInt)( total * left + 0.5f );
		}
		return frames;
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature the producer a unit or an upgrade is queued at: of those that make it and may now, the least
		busy (the one shown first when two are as busy); none: why not (the first refusal) */
	SidebarQueue *leastBusy( Int tab, const SidebarItem &item, CanMakeType *why )
	{
		*why = CANMAKE_OK;
		Player *me = ThePlayerList->getLocalPlayer();
		std::vector<SidebarQueue> &qs = s_queues[tab];
		const SidebarQueue *shown = currentQueue();
		SidebarQueue *best = nullptr;
		UnsignedInt bestBusy = 0;
		Bool refused = FALSE;
		for( size_t i = 0; i < qs.size(); ++i )
		{
			if( !offers( qs[i], item ) )
				continue;
			Object *producer = TheGameLogic->findObjectByID( qs[i].producer );
			ProductionUpdateInterface *pu = producer != nullptr ? producer->getProductionUpdateInterface() : nullptr;
			if( pu == nullptr )
				continue;
			CanMakeType cmt = CANMAKE_OK;
			if( item.upgrade != nullptr )
				cmt = pu->canQueueUpgrade( item.upgrade );
			else
				cmt = TheBuildAssistant->canMakeUnit( producer, item.thing );
			if( cmt != CANMAKE_OK )
			{
				if( !refused )
					*why = cmt;
				refused = TRUE;
				continue;
			}
			const UnsignedInt busy = busyOf( producer );
			if( best == nullptr || busy < bestBusy || ( busy == bestBusy && &qs[i] == shown ) )
			{
				best = &qs[i];
				bestBusy = busy;
			}
		}
		if( best != nullptr )
		{
			*why = CANMAKE_OK;
			const Int frames = item.upgrade != nullptr ? item.upgrade->calcTimeToBuild( me ) : item.thing->calcTimeToBuild( me );
			addPending( best->producer, (UnsignedInt)max( 1, frames ) );
		}
		return best;
	}

	//-----------------------------------------------------------------------------------------------
	void ensureStrings()
	{
		const Int sh = (Int)( TiberiumHUD::getInterfaceHeight() + 0.5f );	// Tiberium Project @tweak (11.29) by the interface's size
		if( s_label != nullptr && s_fontScreenHeight == sh )
			return;
		s_fontScreenHeight = sh;
		if( s_label == nullptr )
		{
			s_label = TheDisplayStringManager->newDisplayString();
			s_small = TheDisplayStringManager->newDisplayString();
			s_info = TheDisplayStringManager->newDisplayString();
		}
		// (not "small": Windows' headers define it as a type)
		const Int labelSize = max( 11, sh / 60 ), smallSize = max( 9, sh / 80 );
		s_label->setFont( TheFontLibrary->getFont( AsciiString( "Arial" ), labelSize, TRUE ) );
		s_small->setFont( TheFontLibrary->getFont( AsciiString( "Arial" ), smallSize, TRUE ) );
		s_info->setFont( TheFontLibrary->getFont( AsciiString( "Arial" ), smallSize, FALSE ) );
	}

	//-----------------------------------------------------------------------------------------------
	void drawText( DisplayString *s, const UnicodeString &text, Int x, Int y, Color color )
	{
		s->setText( text );
		s->draw( x, y, color, GameMakeColor( 0, 0, 0, 200 ) );
	}

	/// a line shortened ("Command Ce..") until it fits a width
	UnicodeString fitted( DisplayString *s, const UnicodeString &text, Int width )
	{
		UnicodeString name = text, shown = text;
		s->setText( shown );
		while( s->getWidth() > width && name.getLength() > 1 )
		{
			name.removeLastChar();
			shown = name;
			shown.concat( L".." );
			s->setText( shown );
		}
		return shown;
	}

	//-----------------------------------------------------------------------------------------------
	UnicodeString labelOf( const SidebarItem &item )
	{
		if( item.special != SPECIAL_NONE )
		{
			UnicodeString label;
			TiberiumStartView::getButton( item.special == SPECIAL_CALL ? TiberiumStartView::SPOT_CALL : TiberiumStartView::SPOT_TIER, &label, nullptr, nullptr );
			return label;
		}
		if( item.button != nullptr && item.button->getTextLabel().isNotEmpty() )
		{
			// a button's label marks its hotkey with '&' ("Cold Fusion &Reactor"; "&&" for an '&' itself):
			// the sidebar shows the name without it
			const UnicodeString marked = TheGameText->fetch( item.button->getTextLabel() );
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
		if( item.thing != nullptr )
			return item.thing->getDisplayName();
		return UnicodeString::TheEmptyString;
	}

	//-----------------------------------------------------------------------------------------------
	UnicodeString queueLabel( const SidebarQueue &q )
	{
		UnicodeString name = q.kind != nullptr ? q.kind->getDisplayName() : UnicodeString::TheEmptyString;
		if( name.isEmpty() && q.kind != nullptr )
			name.translate( q.kind->getName() );
		return name;
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature the shown producer's production (C&C4's build panel's left column): the first four */
	struct Entry
	{
		const Image *image;
		Real percent;					///< (-1: not begun)
		Bool held;
		Int productionID;			///< a unit's (a yard's: none)
		const UpgradeTemplate *upgrade;
	};

	Int collectEntries( const SidebarQueue *q, Entry *out, Int most )
	{
		Object *producer = q != nullptr ? TheGameLogic->findObjectByID( q->producer ) : nullptr;
		if( producer == nullptr )
			return 0;
		Int n = 0;
		const BaseConstructionUpdate *yard = BaseConstructionUpdate::find( producer );
		if( yard != nullptr && yard->getBuilding() != nullptr )
		{
			Entry e = { yard->getBuilding()->getButtonImage(), yard->getPercent(), FALSE, 0, nullptr };
			for( size_t i = 0; i < q->items.size(); ++i )
				if( q->items[i].thing == yard->getBuilding() && q->items[i].button != nullptr && q->items[i].button->getButtonImage() != nullptr )
					e.image = q->items[i].button->getButtonImage();
			out[n++] = e;
			return n;
		}
		ProductionUpdateInterface *pu = producer->getProductionUpdateInterface();
		for( const ProductionEntry *pe = pu != nullptr ? pu->firstProduction() : nullptr; pe != nullptr && n < most; pe = pu->nextProduction( pe ) )
		{
			Entry e = { nullptr, n == 0 ? pe->getPercentComplete() : -1.0f, pe->isHeld(), (Int)pe->getProductionID(), nullptr };
			const ThingTemplate *thing = pe->getProductionType() == PRODUCTION_UNIT ? pe->getProductionObject() : nullptr;
			e.upgrade = pe->getProductionType() == PRODUCTION_UPGRADE ? pe->getProductionUpgrade() : nullptr;
			for( size_t i = 0; i < q->items.size() && e.image == nullptr; ++i )
				if( ( thing != nullptr && q->items[i].thing == thing ) || ( e.upgrade != nullptr && q->items[i].upgrade == e.upgrade ) )
					e.image = q->items[i].button != nullptr ? q->items[i].button->getButtonImage() : nullptr;
			if( e.image == nullptr )
				e.image = thing != nullptr ? thing->getButtonImage() : ( e.upgrade != nullptr ? e.upgrade->getButtonImage() : nullptr );
			out[n++] = e;
		}
		return n;
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature what the info line says with nothing under the cursor: the shown producer and how many there
		are (with the arrows), or the selection (Orders), or the support points (the cog) */
	UnicodeString stripText( Bool *arrows )
	{
		*arrows = FALSE;
		UnicodeString line;
		Player *me = ThePlayerList->getLocalPlayer();
		if( isBuildTab( s_tab ) )
		{
			const SidebarQueue *cur = currentQueue();
			if( cur == nullptr )
				return line;
			const Int n = (Int)s_queues[s_tab].size();
			line = queueLabel( *cur );
			if( cur->kind != nullptr && cur->kind->isKindOf( KINDOF_DOZER ) )
			{
				UnicodeString placed;
				placed.translate( AsciiString( "Placed by: " ) );
				placed.concat( line );
				line = placed;
			}
			if( n > 1 )
			{
				UnicodeString of;
				of.format( L"  %d/%d", currentIndex() + 1, n );
				line.concat( of );
				*arrows = TRUE;
			}
			return line;
		}
		if( s_tab == TAB_ORDERS )
		{
			const Int count = TheInGameUI != nullptr ? TheInGameUI->getSelectCount() : 0;
			const Drawable *first = count > 0 ? TheInGameUI->getFirstSelectedDrawable() : nullptr;
			if( count == 1 && first != nullptr && first->getObject() != nullptr )
				line = first->getObject()->getTemplate()->getDisplayName();
			else if( count > 1 )
				line.format( L"%d selected", count );
			else
				line.translate( AsciiString( "Nothing selected" ) );
			return line;
		}
		if( me != nullptr && me->hasSupportMeter() )
			line.format( L"Support points %d/%d", (Int)me->getSupportPoints(), (Int)me->getSupportPointsMax() );
		else
			line.translate( AsciiString( "Powers" ) );
		return line;
	}

	//-----------------------------------------------------------------------------------------------
	/** a name in two lines over a cell (its words split where they fit; each line shortened to the cell) */
	void drawCellLabel( const UnicodeString &text, Int ix, Int iy, Int w, Int h, Color first, Color second )
	{
		UnicodeString a, b;
		const WideChar *c = text.str();
		// (two spaces part a name from what follows it: "CALL CRAWLER  1:30", "TIER IV  $5000")
		const WideChar *gap = nullptr;
		for( const WideChar *k = c; *k != 0 && gap == nullptr; ++k )
			if( k[0] == L' ' && k[1] == L' ' )
				gap = k;
		if( gap != nullptr )
		{
			for( ; c < gap; ++c )
				a.concat( *c );
			while( *c == L' ' )
				++c;
		}
		else
		{
			// the words that fit the first line
			UnicodeString word;
			for( ; *c != 0; )
			{
				word.clear();
				const WideChar *start = c;
				while( *c != 0 && *c != L' ' )
					word.concat( *c++ );
				UnicodeString tryLine = a;
				if( !tryLine.isEmpty() )
					tryLine.concat( L' ' );
				tryLine.concat( word );
				s_small->setText( tryLine );
				if( !a.isEmpty() && s_small->getWidth() > w - 2 )
				{
					c = start;
					break;
				}
				a = tryLine;
				while( *c == L' ' )
					++c;
			}
		}
		for( ; *c != 0; ++c )
			b.concat( *c );
		a = fitted( s_small, a, w - 2 );
		b = fitted( s_small, b, w - 2 );
		const Int lh = s_small->getFont()->height;
		const Int top = b.isEmpty() ? iy + ( h - lh ) / 2 : iy + h / 2 - lh;
		s_small->setText( a );
		drawText( s_small, a, ix + ( w - s_small->getWidth() ) / 2, top, first );
		if( !b.isEmpty() )
		{
			s_small->setText( b );
			drawText( s_small, b, ix + ( w - s_small->getWidth() ) / 2, top + lh, second );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** a build tab's item in its cell: its picture (greyed when none can make it now), the time left as a clock, how many
		are queued over every producer, Kane's Wrath's READY, C&C3's HOLD; C&C4's buttons from the top by name */
	void drawItem( const SidebarLayout &L, const SidebarArt &art, Bool styled, const SidebarItem &item, Int ix, Int iy, Bool hover )
	{
		Color accent, accentDim;
		sideColors( &accent, &accentDim );
		const Color text = GameMakeColor( 230, 236, 240, 255 ), textDim = GameMakeColor( 140, 150, 158, 255 );
		ItemState st;
		itemState( s_tab, item, &st );
		const Int inset = cellInset( L, styled );
		TheDisplay->drawFillRect( ix + inset - 1, iy + inset - 1, L.cellW - 2 * inset + 2, L.cellH - 2 * inset + 2, GameMakeColor( 22, 26, 30, 255 ) );
		const Image *image = item.button != nullptr ? item.button->getButtonImage() : nullptr;
		const Player *me = ThePlayerList->getLocalPlayer();
		if( item.special == SPECIAL_TIER && image == nullptr )
		{
			// the Crawler power's upgrade: its own picture, if it has one
			const PlayerTemplate *pt = me != nullptr ? me->getPlayerTemplate() : nullptr;
			const UpgradeTemplate *up = pt != nullptr && TheUpgradeCenter != nullptr ? TheUpgradeCenter->findUpgrade( pt->getCrawlerPowerUpgrade() ) : nullptr;
			image = up != nullptr ? up->getButtonImage() : nullptr;
		}
		if( item.special == SPECIAL_CALL && image == nullptr && me != nullptr )
		{
			// CALL CRAWLER: the picture of the first Crawler the power can call
			const ThingTemplate *crawler = TiberiumStart::getChoice( me, 0, TiberiumStart::LIST_POWER );
			image = crawler != nullptr ? crawler->getButtonImage() : nullptr;
		}
		if( image != nullptr )
			TheDisplay->drawImage( image, ix + inset, iy + inset, ix + L.cellW - inset, iy + L.cellH - inset,
				st.can ? 0xFFFFFFFF : GameMakeColor( 110, 110, 110, 255 ) );
		if( item.special != SPECIAL_NONE )
		{
			// C&C4's button from the top: with its picture, what follows its name (CALL CRAWLER's wait, TIER IV's price or
			// progress) along its foot; without, its name in two lines over the cell
			const UnicodeString label = labelOf( item );
			if( image != nullptr )
			{
				UnicodeString more;
				for( const WideChar *c = wcsstr( label.str(), L"  " ); c != nullptr && *c != 0; ++c )
					if( *c != L' ' || !more.isEmpty() )
						more.concat( *c );
				if( !more.isEmpty() )
				{
					more = fitted( s_small, more, L.cellW - 2 * inset - 2 );
					s_small->setText( more );
					const Int lh = s_small->getFont()->height;
					TheDisplay->drawFillRect( ix + inset, iy + L.cellH - inset - lh - 1, L.cellW - 2 * inset, lh + 1, GameMakeColor( 0, 0, 0, 170 ) );
					drawText( s_small, more, ix + ( L.cellW - s_small->getWidth() ) / 2, iy + L.cellH - inset - lh - 1,
						st.can ? GameMakeColor( 255, 214, 90, 255 ) : textDim );
				}
			}
			else
				drawCellLabel( label, ix + inset, iy + inset, L.cellW - 2 * inset, L.cellH - 2 * inset,
					st.can ? GameMakeColor( 255, 214, 90, 255 ) : textDim, st.can ? text : textDim );
		}
		else if( image == nullptr )
			drawCellLabel( labelOf( item ), ix + inset, iy + inset, L.cellW - 2 * inset, L.cellH - 2 * inset, st.can ? text : textDim, st.can ? text : textDim );
		if( st.percent >= 0.0f )
		{
			// the time left, a clock over what is still to come
			TheDisplay->drawRemainingRectClock( ix + 1, iy + 1, L.cellW - 2, L.cellH - 2, (Int)st.percent, GameMakeColor( 0, 0, 0, 150 ) );
		}
		if( st.ready )
		{
			// ready to place: Kane's Wrath's flashing label
			UnicodeString ready;
			ready.translate( AsciiString( "READY" ) );
			ready = fitted( s_small, ready, L.cellW - 4 );
			s_small->setText( ready );
			if( ( TheGameLogic->getFrame() / 10 ) & 1 )
				drawText( s_small, ready, ix + ( L.cellW - s_small->getWidth() ) / 2, iy + ( L.cellH - s_small->getFont()->height ) / 2,
					GameMakeColor( 120, 255, 120, 255 ) );
		}
		else if( st.count > 0 && !( item.thing != nullptr && item.thing->isKindOf( KINDOF_STRUCTURE ) ) )
		{
			UnicodeString n;
			n.format( L"%d", st.count );
			s_label->setText( n );
			drawText( s_label, n, ix + L.cellW - s_label->getWidth() - 3, iy + 2, GameMakeColor( 255, 230, 120, 255 ) );
			if( st.held )
			{
				// Tiberium Project @feature on hold (C&C3's label): a click lets it go on, shift and a right click cancels it all
				// (the cell's plain face: the bold one is too wide for a cell at some sizes)
				UnicodeString hold;
				hold.translate( AsciiString( "HOLD" ) );
				s_info->setText( hold );
				const Int lh = s_info->getFont()->height;
				TheDisplay->drawFillRect( ix + 1, iy + ( L.cellH - lh ) / 2 - 1, L.cellW - 2, lh + 2, GameMakeColor( 0, 0, 0, 170 ) );
				drawText( s_info, hold, ix + max( 1, ( L.cellW - s_info->getWidth() ) / 2 ), iy + ( L.cellH - lh ) / 2, GameMakeColor( 255, 200, 80, 255 ) );
			}
		}
		if( styled )
			TheDisplay->drawImage( hover ? art.cameoHover : art.cameo, ix, iy, ix + L.cellW, iy + L.cellH );
		else
			TheDisplay->drawOpenRect( ix, iy, L.cellW, L.cellH, hover ? 2.0f : 1.0f, hover ? accent : GameMakeColor( 60, 70, 78, 255 ) );
	}

	void drawTooltip( const SidebarLayout &L, Color accent );
	UnsignedInt s_tipDrawnFrame = 0;		///< Tiberium Project @feature (11.29) the client frame the tooltip was last drawn in (+1)

	//-----------------------------------------------------------------------------------------------
	void drawSidebar( GameWindow *, WinInstanceData * )
	{
		if( TheDisplay == nullptr || ThePlayerList == nullptr || ThePlayerList->getLocalPlayer() == nullptr )
			return;
		ensureStrings();
		SidebarLayout L;
		computeLayout( &L );
		Color accent, accentDim;
		sideColors( &accent, &accentDim );
		const Color panel = GameMakeColor( 14, 18, 22, 225 ), panelEdge = GameMakeColor( 60, 70, 78, 255 );
		const Color text = GameMakeColor( 230, 236, 240, 255 ), textDim = GameMakeColor( 140, 150, 158, 255 );

		SidebarArt art;
		const Bool styled = getSidebarArt( &art );
		Player *me = ThePlayerList->getLocalPlayer();
		UnicodeString s;
		const Image *panelArt = L.panel ? sidebarImage( "CommandBar", isNod() ? "Nod" : "GDI" ) : nullptr;
		if( panelArt != nullptr )
		{
			// Tiberium Project @feature C&C4's build panel (drawn from its own screen); its top boxes: the money,
			// the power, the support points
			TheDisplay->drawImage( panelArt, L.x, L.y, L.x + L.w, L.y + L.h );
			const Int produced = me->getEnergy()->getProduction(), used = me->getEnergy()->getConsumption();
			UnicodeString box[3];
			box[0].format( L"$%u", me->getMoney()->countMoney() );
			box[1].format( L"%d/%d", used, produced );
			if( me->hasSupportMeter() )
				box[2].format( L"%d/%d", (Int)me->getSupportPoints(), (Int)me->getSupportPointsMax() );
			const Color boxColor[3] = { GameMakeColor( 255, 214, 90, 255 ), used > produced ? GameMakeColor( 255, 80, 60, 255 ) : text, text };
			for( Int i = 0; i < 3; ++i )
			{
				if( box[i].isEmpty() )
					continue;
				// (right of the box's icon)
				s_small->setText( box[i] );
				Int tw = 0, th = 0;
				s_small->getSize( &tw, &th );
				const Int left = L.boxX[i] + L.boxH;
				drawText( s_small, box[i], left + max( 0, ( L.boxX[i] + L.boxW[i] - left - tw ) / 2 ), L.boxY + ( L.boxH - th ) / 2, boxColor[i] );
			}
		}
		else
		{
			TheDisplay->drawFillRect( L.x, L.y, L.w, L.h, panel );
			if( styled )
				drawGrid( art.grid, L.x, L.y, L.w, L.h, max( 24, L.w / 7 ) );
			TheDisplay->drawFillRect( L.x, L.y, 2, L.h, accent );
			TheDisplay->drawOpenRect( L.x, L.y, L.w, L.h, 1.0f, styled ? accentDim : panelEdge );
		}

		// the header: money and power (the HUD's panel has them, when it is up)
		if( L.headerH > 0 )
		{
			s.format( L"$ %u", me->getMoney()->countMoney() );
			drawText( s_label, s, L.x + L.gap * 3, L.y + L.gap, GameMakeColor( 255, 214, 90, 255 ) );
			const Int produced = me->getEnergy()->getProduction(), used = me->getEnergy()->getConsumption();
			s.format( L"Power %d / %d", used, produced );
			drawText( s_small, s, L.x + L.w / 2, L.y + L.gap + 2, used > produced ? GameMakeColor( 255, 80, 60, 255 ) : textDim );
		}

		// the tabs, in their places
		for( Int slot = 0; slot < s_slotCount; ++slot )
		{
			const Int t = s_slotTab[slot];
			Int tx = 0, tabW = 0;
			tabRect( L, slot, &tx, &tabW );
			const Bool on = t == s_tab;
			const Bool empty = !hasContent( t );
			if( styled )
			{
				// C&C4's tab plate, the tab's icon on it (light, white when on or under the cursor); the class tab with
				// nothing (C&C4's Offense) a plate alone
				drawPlate( art, tx + 1, L.tabsY, tabW - 2, L.tabsH, on, slot == s_hoverTab && !empty, empty );
				if( empty && slot == 2 && t == TAB_STRUCTURES && L.panel )
					continue;
				const Int is = min( L.tabsH * 3 / 4, tabW - 4 );
				const Color tint = empty ? GameMakeColor( 120, 126, 132, 160 ) : ( on || slot == s_hoverTab ? 0xFFFFFFFF : GameMakeColor( 200, 230, 240, 230 ) );
				if( art.tab[t] != nullptr )
					TheDisplay->drawImage( art.tab[t], tx + ( tabW - is ) / 2, L.tabsY + ( L.tabsH - is ) / 2,
						tx + ( tabW + is ) / 2, L.tabsY + ( L.tabsH + is ) / 2, tint );
				else
					drawTabSign( t, tx + ( tabW - is ) / 2, L.tabsY + ( L.tabsH - is ) / 2, is, tint );
				continue;
			}
			TheDisplay->drawFillRect( tx + 1, L.tabsY, tabW - 2, L.tabsH, on ? accentDim : GameMakeColor( 30, 36, 42, 230 ) );
			if( on )
				TheDisplay->drawFillRect( tx + 1, L.tabsY + L.tabsH - 3, tabW - 2, 3, accent );
			UnicodeString name;
			name.translate( AsciiString( TAB_NAMES[t] ) );
			name = fitted( s_small, name, tabW - 4 );
			s_small->setText( name );
			Int w = 0, h = 0;
			s_small->getSize( &w, &h );
			const Color c = empty ? GameMakeColor( 80, 86, 92, 255 ) : ( on ? text : textDim );
			drawText( s_small, name, tx + ( tabW - w ) / 2, L.tabsY + ( L.tabsH - h ) / 2, c );
		}

		// the producers of this tab: without the HUD, a chip each; in C&C4's build panel, the shown one in the top left square
		// and its production in the left column's slots
		std::vector<SidebarQueue> &qs = s_queues[s_tab];
		SidebarQueue *cur = currentQueue();
		const Int chipW = L.chipW;
		if( L.panel && L.portS > 0 )
		{
			const Image *picture = nullptr;
			if( cur != nullptr )
			{
				Object *producer = TheGameLogic->findObjectByID( cur->producer );
				const ThingTemplate *kind = producer != nullptr ? producer->getTemplate() : cur->kind;
				picture = kind != nullptr ? kind->getButtonImage() : nullptr;
			}
			else if( s_tab == TAB_ORDERS && TheInGameUI->getSelectCount() > 0 )
			{
				// (the Orders tab: what is selected, its first)
				const Drawable *first = TheInGameUI->getFirstSelectedDrawable();
				const Object *obj = first != nullptr ? first->getObject() : nullptr;
				picture = obj != nullptr ? obj->getTemplate()->getButtonImage() : nullptr;
			}
			if( picture != nullptr )
			{
				const Int in = max( 2, (Int)( 3.0f * L.b ) );
				TheDisplay->drawImage( picture, L.portX + in, L.portY + in, L.portX + L.portS - in, L.portY + L.portS - in );
				if( s_hoverPart == HIT_PORTRAIT && qs.size() > 1 )
					TheDisplay->drawOpenRect( L.portX + 1, L.portY + 1, L.portS - 2, L.portS - 2, 2.0f, accent );
			}
			Entry entries[4];
			const Int n = cur != nullptr ? collectEntries( cur, entries, 4 ) : 0;
			for( Int k = 0; k < n; ++k )
			{
				Int ex = 0, ey = 0;
				entryRect( L, k, &ex, &ey );
				const Int in = max( 2, (Int)( 2.0f * L.b ) );
				if( entries[k].image != nullptr )
					TheDisplay->drawImage( entries[k].image, ex + in, ey + in, ex + chipW - in, ey + L.chipH - in,
						entries[k].held ? GameMakeColor( 150, 150, 150, 255 ) : 0xFFFFFFFF );
				if( entries[k].percent >= 0.0f )
				{
					// how far on: a bar along its foot
					const Int bh = max( 3, (Int)( 5.0f * L.b ) );
					TheDisplay->drawFillRect( ex + in, ey + L.chipH - in - bh, chipW - 2 * in, bh, GameMakeColor( 0, 0, 0, 200 ) );
					TheDisplay->drawFillRect( ex + in, ey + L.chipH - in - bh, (Int)( ( chipW - 2 * in ) * entries[k].percent / 100.0f ), bh,
						GameMakeColor( 255, 214, 90, 255 ) );
				}
				if( s_hoverPart == HIT_ENTRY + k )
					TheDisplay->drawOpenRect( ex + 1, ey + 1, chipW - 2, L.chipH - 2, 2.0f, accent );
			}
		}
		for( size_t i = 0; i < (size_t)chipsShown( L, isBuildTab( s_tab ) ? (Int)qs.size() : 0 ); ++i )
		{
			Int cx = 0, cy = 0;
			chipRect( L, (Int)i, &cx, &cy );
			const Bool on = &qs[i] == cur;
			if( styled )
				drawPlate( art, cx, cy, chipW, L.chipH, on, FALSE, FALSE );
			else
			{
				TheDisplay->drawFillRect( cx, cy, chipW, L.chipH, on ? accentDim : GameMakeColor( 26, 31, 36, 230 ) );
				TheDisplay->drawOpenRect( cx, cy, chipW, L.chipH, 1.0f, on ? accent : panelEdge );
			}
			// how busy it is; a name too long for its chip is shortened ("Command Ce.."), the count always shown
			UnicodeString busy;
			Object *producer = TheGameLogic->findObjectByID( qs[i].producer );
			ProductionUpdateInterface *pu = producer != nullptr ? producer->getProductionUpdateInterface() : nullptr;
			if( pu != nullptr && pu->getProductionCount() > 0 )
				busy.format( L" (%d)", (Int)pu->getProductionCount() );
			s_small->setText( busy );
			UnicodeString shown = fitted( s_small, queueLabel( qs[i] ), chipW - 6 - s_small->getWidth() );
			shown.concat( busy );
			drawText( s_small, shown, cx + 6, cy + ( L.chipH - s_small->getFont()->height ) / 2, on ? text : textDim );
		}

		// the grid: a build tab's items, the Orders tab's cells (Zero Hour's buttons in them, placed by the HUD; the stance
		// buttons), the cog's powers
		const Int gy = gridY( L );
		const Int fit = rowsFit( L );
		const Int cells = cellCount( s_tab );
		const Int rows = ( cells + L.cols - 1 ) / L.cols;
		s_scroll[s_tab] = max( 0, min( s_scroll[s_tab], rows - fit ) );
		if( cells > 0 )
		{
			const Bool stances = TiberiumHUD::getStanceMask() != 0;
			for( Int k = s_scroll[s_tab] * L.cols; k < cells; ++k )
			{
				Int ix = 0, iy = 0;
				if( !cellRect( L, k, &ix, &iy ) )
					break;
				const Bool hover = k == s_hoverItem;
				if( isBuildTab( s_tab ) )
				{
					drawItem( L, art, styled, s_items[s_tab][k], ix, iy, hover );
					continue;
				}
				const Int inset = cellInset( L, styled );
				if( s_tab == TAB_ORDERS && stances && k >= ORDER_STANCE_CELL && k < ORDER_STANCE_CELL + STANCES )
					TiberiumHUD::drawStance( k - ORDER_STANCE_CELL, ix + inset, iy + inset, L.cellW - 2 * inset, L.cellH - 2 * inset, hover );
				else if( s_tab == TAB_POWERS && TiberiumHUD::drawsPowers() )
					TiberiumHUD::drawPower( k, ix + inset, iy + inset, L.cellW - 2 * inset, L.cellH - 2 * inset, hover );
				// (the cell's frame: Zero Hour's buttons draw themselves inside it)
				if( styled )
					TheDisplay->drawImage( art.cameo, ix, iy, ix + L.cellW, iy + L.cellH );
				else
					TheDisplay->drawOpenRect( ix, iy, L.cellW, L.cellH, 1.0f, panelEdge );
			}
			// more above, more below: a small arrow at the grid's right edge
			const Int ax = L.panel ? L.gridX + L.cols * ( L.cellW + L.gap ) - L.gap * 3 : L.x + L.w - L.gap * 3, as = max( 4, L.gap * 2 );
			if( s_scroll[s_tab] > 0 )
				drawArrow( ax, gy - L.gap - as / 2, as, 0, -1, accent );
			if( s_scroll[s_tab] + fit < rows )
				drawArrow( ax, gy + fit * ( L.cellH + L.gap ) + as / 2, as, 0, 1, accent );
		}
		else
		{
			const char *none = s_tab == TAB_STRUCTURES ? "No builders" : ( s_tab == TAB_ORDERS ? "Nothing selected"
				: ( s_tab == TAB_POWERS ? "No powers" : "Nothing builds these" ) );
			UnicodeString line;
			line.translate( AsciiString( none ) );
			drawText( s_small, line, L.gridX + L.gap, gy + L.gap, textDim );
		}

		// Tiberium Project @feature (11.25) the tooltip over the cell the cursor rests on
		drawTooltip( L, accent );

		// the line along the bottom: what the cursor is on (its name, cost and time), else the shown producer with the
		// arrows to step through the others
		if( panelArt == nullptr )
		{
			TheDisplay->drawFillRect( L.infoX, L.infoY, L.infoW, L.infoH - L.gap, GameMakeColor( 24, 28, 33, 240 ) );
			TheDisplay->drawFillRect( L.infoX, L.infoY, L.infoW, 2, accentDim );
		}
		const Int infoTextX = L.infoX + L.gap * 2;
		const Int lineY = L.panel ? L.infoY + ( L.infoH - s_small->getFont()->height ) / 2 : L.infoY + 4;
		UnicodeString line;
		if( s_hoverTab >= 0 && s_hoverTab < s_slotCount )
		{
			AsciiString title;
			title.format( "%s (%c)", TAB_NAMES[s_slotTab[s_hoverTab]], SLOT_KEYS[s_hoverTab] );
			line.translate( title );
			drawText( s_small, line, infoTextX, lineY, text );
			return;
		}
		if( s_hoverItem >= 0 && s_tab == TAB_ORDERS && TiberiumHUD::getStanceMask() != 0
			&& s_hoverItem >= ORDER_STANCE_CELL && s_hoverItem < ORDER_STANCE_CELL + STANCES )
		{
			TiberiumHUD::getStanceTip( s_hoverItem - ORDER_STANCE_CELL, &line );
			drawText( s_small, fitted( s_small, line, L.infoW - L.gap * 4 ), infoTextX, lineY, text );
			return;
		}
		if( s_hoverItem >= 0 && s_tab == TAB_POWERS && TiberiumHUD::getPowerLine( s_hoverItem, &line ) )
		{
			drawText( s_small, fitted( s_small, line, L.infoW - L.gap * 4 ), infoTextX, lineY, text );
			return;
		}
		if( isBuildTab( s_tab ) && s_hoverItem >= 0 && s_hoverItem < (Int)s_items[s_tab].size() )
		{
			const SidebarItem &item = s_items[s_tab][s_hoverItem];
			Int cost = 0, frames = 0;
			if( item.thing != nullptr )
			{
				cost = item.thing->calcCostToBuild( me );
				frames = item.thing->calcTimeToBuild( me );
			}
			else if( item.upgrade != nullptr )
			{
				cost = item.upgrade->calcCostToBuild( me );
				frames = item.upgrade->calcTimeToBuild( me );
			}
			UnicodeString more;
			if( item.special == SPECIAL_NONE )
				more.format( L"  $%d  %ds", cost, frames / LOGICFRAMES_PER_SECOND );
			s_small->setText( more );
			line = fitted( s_small, labelOf( item ), L.infoW - L.gap * 4 - s_small->getWidth() );
			line.concat( more );
			drawText( s_small, line, infoTextX, lineY, text );
			if( !L.panel && item.special == SPECIAL_NONE )
			{
				UnicodeString how;
				how.translate( AsciiString( "left click: build at the least busy, right click: cancel" ) );
				drawText( s_info, how, infoTextX, L.infoY + L.infoH / 2, textDim );
			}
			return;
		}
		if( s_hoverPart == HIT_ENTRY + 0 || s_hoverPart == HIT_ENTRY + 1 || s_hoverPart == HIT_ENTRY + 2 || s_hoverPart == HIT_ENTRY + 3 )
		{
			line.translate( AsciiString( "Right click: cancel" ) );
			drawText( s_small, line, infoTextX, lineY, text );
			return;
		}
		Bool arrows = FALSE;
		line = stripText( &arrows );
		Int as = 0, lx = 0, ly = 0, rx = 0, ry = 0;
		arrowRect( L, FALSE, &lx, &ly, &as );
		arrowRect( L, TRUE, &rx, &ry, &as );
		const Int left = arrows ? lx + as : infoTextX, right = arrows ? rx : L.infoX + L.infoW - L.gap * 2;
		line = fitted( s_small, line, right - left - L.gap * 2 );
		s_small->setText( line );
		drawText( s_small, line, arrows ? left + ( right - left - s_small->getWidth() ) / 2 : left, lineY, textDim );
		if( arrows )
		{
			const Int size = max( 3, as / 4 );
			drawArrow( lx + as / 2, ly + as / 2, size, -1, 0, s_hoverPart == HIT_PREV ? 0xFFFFFFFF : accent );
			drawArrow( rx + as / 2, ry + as / 2, size, 1, 0, s_hoverPart == HIT_NEXT ? 0xFFFFFFFF : accent );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** what is under the point (HIT_) */
	Int hitTest( Int px, Int py )
	{
		SidebarLayout L;
		computeLayout( &L );
		if( px < L.x || py < L.y || py >= L.y + L.h )
			return HIT_NONE;
		if( py >= L.tabsY && py < L.tabsY + L.tabsH && px >= L.tabsX && px < L.tabsX + L.tabsW )
		{
			const Int tabW = L.tabsW / max( 1, s_slotCount );
			const Int slot = ( px - L.tabsX ) / max( 1, tabW );
			return slot >= 0 && slot < s_slotCount ? HIT_TAB + slot : HIT_NONE;
		}
		if( L.panel && L.portS > 0 && px >= L.portX && px < L.portX + L.portS && py >= L.portY && py < L.portY + L.portS )
			return HIT_PORTRAIT;
		const std::vector<SidebarQueue> &qs = s_queues[s_tab];
		for( size_t i = 0; i < (size_t)chipsShown( L, isBuildTab( s_tab ) ? (Int)qs.size() : 0 ); ++i )
		{
			Int cx = 0, cy = 0;
			chipRect( L, (Int)i, &cx, &cy );
			if( px >= cx && px < cx + L.chipW && py >= cy && py < cy + L.chipH )
				return HIT_CHIP + (Int)i;
		}
		if( L.panel )
		{
			for( Int k = 0; k < 4; ++k )
			{
				Int ex = 0, ey = 0;
				entryRect( L, k, &ex, &ey );
				if( px >= ex && px < ex + L.chipW && py >= ey && py < ey + L.chipH )
					return HIT_ENTRY + k;
			}
		}
		const Int cells = cellCount( s_tab );
		for( Int k = s_scroll[s_tab] * L.cols; k < cells; ++k )
		{
			Int ix = 0, iy = 0;
			if( !cellRect( L, k, &ix, &iy ) )
				break;
			if( px >= ix && px < ix + L.cellW && py >= iy && py < iy + L.cellH )
				return HIT_ITEM + k;
		}
		if( isBuildTab( s_tab ) && qs.size() > 1 )
		{
			Int ax = 0, ay = 0, as = 0;
			for( Int next = 0; next < 2; ++next )
			{
				arrowRect( L, next != 0, &ax, &ay, &as );
				if( px >= ax && px < ax + as && py >= ay && py < ay + as )
					return next != 0 ? HIT_NEXT : HIT_PREV;
			}
		}
		return HIT_NONE;
	}

	//-----------------------------------------------------------------------------------------------
	/** the builder for a structure: of the builders that can build it, the selected one, else the nearest to the view */
	Object *pickBuilder( const SidebarItem &item )
	{
		std::vector<const ThingTemplate *> kinds;
		const std::vector<SidebarQueue> &qs = s_queues[TAB_STRUCTURES];
		for( size_t i = 0; i < qs.size(); ++i )
			if( qs[i].kind != nullptr && qs[i].kind->isKindOf( KINDOF_DOZER ) && offers( qs[i], item ) )
				kinds.push_back( qs[i].kind );
		if( kinds.empty() )
			return nullptr;
		const DrawableList *selected = TheInGameUI->getAllSelectedDrawables();
		for( DrawableList::const_iterator it = selected->begin(); it != selected->end(); ++it )
		{
			Object *o = (*it)->getObject();
			if( o == nullptr || o->isEffectivelyDead() || o->getControllingPlayer() != ThePlayerList->getLocalPlayer() )
				continue;
			for( size_t k = 0; k < kinds.size(); ++k )
				if( o->getTemplate()->isEquivalentTo( kinds[k] ) )
					return o;
		}
		struct Nearest { const std::vector<const ThingTemplate *> *kinds; Coord3D at; Object *best; Real bestDist;
			static void each( Object *o, void *data )
			{
				Nearest *n = (Nearest *)data;
				if( o->isEffectivelyDead() || o->isContained() )
					return;
				Bool fits = FALSE;
				for( size_t k = 0; k < n->kinds->size() && !fits; ++k )
					fits = o->getTemplate()->isEquivalentTo( (*n->kinds)[k] );
				if( !fits )
					return;
				const Real dx = o->getPosition()->x - n->at.x, dy = o->getPosition()->y - n->at.y;
				const Real d = dx * dx + dy * dy;
				if( n->best == nullptr || d < n->bestDist )
				{
					n->best = o;
					n->bestDist = d;
				}
			} };
		Nearest n = { &kinds, TheTacticalView->getPosition(), nullptr, 0.0f };
		ThePlayerList->getLocalPlayer()->iterateObjects( Nearest::each, &n );
		return n.best;
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature (11.25) the producer a tooltip asks why not: for a structure, an idle construction yard that
		can build it, else the first yard of it, else the builder that would place it; for a unit or an upgrade, the first
		producer that can make it now, else the first that offers it (as a click would choose) */
	Object *producerFor( Int tab, const SidebarItem &item )
	{
		const std::vector<SidebarQueue> &qs = s_queues[tab];
		if( item.thing != nullptr && tab == TAB_STRUCTURES )
		{
			Object *firstYard = nullptr;
			for( size_t i = 0; i < qs.size(); ++i )
			{
				Object *producer = TheGameLogic->findObjectByID( qs[i].producer );
				BaseConstructionUpdate *yard = BaseConstructionUpdate::find( producer );
				if( yard == nullptr || !yard->builds( item.thing ) )
					continue;
				if( yard->getBuilding() == nullptr && yard->canBuildNow( item.thing ) )
					return producer;
				if( firstYard == nullptr )
					firstYard = producer;
			}
			return firstYard != nullptr ? firstYard : pickBuilder( item );
		}
		Object *first = nullptr;
		for( size_t i = 0; i < qs.size(); ++i )
		{
			if( !offers( qs[i], item ) )
				continue;
			Object *producer = TheGameLogic->findObjectByID( qs[i].producer );
			if( producer == nullptr )
				continue;
			if( available( qs[i], item ) )
				return producer;
			if( first == nullptr )
				first = producer;
		}
		return first;
	}

	/** Tiberium Project @feature (11.25) a cell's tooltip: a build's (its name, time, price, description and why not), a
		power's (the cog's, drawn by the HUD), C&C4's buttons' */
	Bool cardFor( Int tab, Int index, TiberiumTooltip::Card *card )
	{
		Player *me = ThePlayerList->getLocalPlayer();
		if( me == nullptr || index < 0 )
			return FALSE;
		if( tab == TAB_POWERS )
			return TiberiumHUD::drawsPowers() && TiberiumHUD::getPowerCard( index, card );
		if( !isBuildTab( tab ) || index >= (Int)s_items[tab].size() )
			return FALSE;
		const SidebarItem &item = s_items[tab][index];
		if( item.special != SPECIAL_NONE )
			return TiberiumStartView::getButtonCard( item.special == SPECIAL_CALL ? TiberiumStartView::SPOT_CALL : TiberiumStartView::SPOT_TIER, card );
		TiberiumTooltip::cardForBuild( item.button, item.thing, item.upgrade, me, card );
		card->title = labelOf( item );
		if( item.button != nullptr )
			TiberiumTooltip::whyNot( item.button, producerFor( tab, item ), &card->why );
		return !card->title.isEmpty();
	}

	/** Tiberium Project @feature (11.25) the tooltip drawn once the cursor has rested on a cell: above C&C4's build panel at
		its right, or beside the sidebar at the cell */
	void drawTooltip( const SidebarLayout &L, Color accent )
	{
		if( !TiberiumTooltip::isOn() || s_hoverItem < 0 || ( !isBuildTab( s_tab ) && s_tab != TAB_POWERS ) )
		{
			s_tipKey = -1;
			return;
		}
		const Int key = s_tab * 10000 + s_hoverItem;
		const UnsignedInt now = timeGetTime();
		if( key != s_tipKey )
		{
			s_tipKey = key;
			s_tipSince = now;
		}
		if( !s_tipForced && now - s_tipSince < TIP_DELAY_MS )
			return;
		TiberiumTooltip::Card card;
		if( !cardFor( s_tab, s_hoverItem, &card ) )
			return;
		s_tipDrawnFrame = TheGameClient != nullptr ? TheGameClient->getFrame() + 1 : 0;
		if( L.panel )
			TiberiumTooltip::draw( card, L.x + L.w, L.y - L.gap, accent );
		else
		{
			Int cx = 0, cy = 0;
			if( cellRect( L, s_hoverItem, &cx, &cy ) )
				TiberiumTooltip::draw( card, L.x - L.gap, cy + L.cellH, accent );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** why the production was refused, said as Zero Hour says it */
	void sayRefused( CanMakeType why )
	{
		if( why == CANMAKE_NO_MONEY )
			TheInGameUI->message( "GUI:NotEnoughMoneyToBuild" );
		else if( why == CANMAKE_QUEUE_FULL )
			TheInGameUI->message( "GUI:ProductionQueueFull" );
		else if( why == CANMAKE_NO_COMMAND_POINTS )	// Tiberium Project @feature C&C4's command points
		{
			TheEva->setShouldPlay( EVA_CannotBuildDueToCPLimit );	// Tiberium Project @feature (14.03)
			Bool exists = FALSE;
			UnicodeString text = TheGameText->fetch( "GUI:NoCommandPoints", &exists );
			TheInGameUI->messageNoFormat( exists ? text : UnicodeString( L"Not enough command points" ) );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature a build tab's item clicked: queued at the least busy producer that can make it (a unit, an
		upgrade), built and then placed by a construction yard, or placed by a builder; a right click cancels the last of
		it queued anywhere */
	void clickItem( Int tab, const SidebarItem &item, Bool cancel )
	{
		Player *me = ThePlayerList->getLocalPlayer();
		if( me == nullptr )
			return;
		if( item.special != SPECIAL_NONE )
		{
			if( !cancel )
				TiberiumStartView::pressButton( item.special == SPECIAL_CALL ? TiberiumStartView::SPOT_CALL : TiberiumStartView::SPOT_TIER );
			return;
		}
		std::vector<SidebarQueue> &qs = s_queues[tab];
		// a construction yard's structure (Kane's Wrath): built by an idle yard, then placed once ready
		if( item.thing != nullptr && tab == TAB_STRUCTURES )
		{
			Object *idle = nullptr;
			Bool yards = FALSE;
			for( size_t i = 0; i < qs.size(); ++i )
			{
				Object *producer = TheGameLogic->findObjectByID( qs[i].producer );
				BaseConstructionUpdate *yard = BaseConstructionUpdate::find( producer );
				if( yard == nullptr || !yard->builds( item.thing ) )
					continue;
				yards = TRUE;
				if( yard->getBuilding() == item.thing )
				{
					if( cancel )
					{
						GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_TIBERIUM_BASE_CANCEL );
						msg->appendObjectIDArgument( producer->getID() );
						return;
					}
					if( yard->isReady() && producer->getDrawable() != nullptr )
					{
						TheInGameUI->placeBuildAvailable( item.thing, producer->getDrawable() );
						return;
					}
				}
				if( idle == nullptr && yard->getBuilding() == nullptr && yard->canBuildNow( item.thing ) )
					idle = producer;
			}
			if( yards )
			{
				if( cancel || idle == nullptr )
					return;		// one at a time a yard, and what its owner may have
				if( me->getMoney()->countMoney() < (UnsignedInt)item.thing->calcCostToBuild( me ) )
				{
					TheInGameUI->message( "GUI:NotEnoughMoneyToBuild" );
					return;
				}
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_TIBERIUM_BASE_QUEUE );
				msg->appendObjectIDArgument( idle->getID() );
				msg->appendIntegerArgument( item.thing->getTemplateID() );
				return;
			}
			// a builder's: it places it (Zero Hour's builders walk there and build)
			if( cancel )
				return;
			Object *builder = pickBuilder( item );
			if( builder == nullptr || builder->getDrawable() == nullptr )
				return;
			const CanMakeType cmt = TheBuildAssistant->canMakeUnit( builder, item.thing );
			if( cmt != CANMAKE_OK )
			{
				sayRefused( cmt );
				return;
			}
			TheInGameUI->deselectAllDrawables();
			TheInGameUI->selectDrawable( builder->getDrawable() );
			GameMessage *sel = TheMessageStream->appendMessage( GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND );
			sel->appendBooleanArgument( TRUE );
			sel->appendObjectIDArgument( builder->getID() );
			TheInGameUI->placeBuildAvailable( item.thing, builder->getDrawable() );
			return;
		}
		if( cancel )
		{
			// the last of it queued: of the producers making it, the entry least far on
			Object *at = nullptr;
			const ProductionEntry *last = nullptr;
			for( size_t i = 0; i < qs.size(); ++i )
			{
				if( !offers( qs[i], item ) )
					continue;
				Object *producer = TheGameLogic->findObjectByID( qs[i].producer );
				ProductionUpdateInterface *pu = producer != nullptr ? producer->getProductionUpdateInterface() : nullptr;
				for( const ProductionEntry *e = pu != nullptr ? pu->firstProduction() : nullptr; e != nullptr; e = pu->nextProduction( e ) )
				{
					const Bool same = item.upgrade != nullptr ? e->getProductionUpgrade() == item.upgrade : e->getProductionObject() == item.thing;
					if( same && ( last == nullptr || e->getPercentComplete() <= last->getPercentComplete() ) )
					{
						last = e;
						at = producer;
					}
				}
			}
			if( last == nullptr )
				return;
			if( item.upgrade != nullptr )
			{
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_CANCEL_UPGRADE );
				msg->appendIntegerArgument( item.upgrade->getUpgradeNameKey() );
				msg->appendObjectIDArgument( at->getID() );		// Tiberium Project: the producer, selected or not
			}
			else
			{
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_CANCEL_UNIT_CREATE );
				msg->appendIntegerArgument( last->getProductionID() );
				msg->appendObjectIDArgument( at->getID() );		// Tiberium Project
			}
			return;
		}
		if( item.upgrade != nullptr && !TheUpgradeCenter->canAffordUpgrade( me, item.upgrade, TRUE ) )
			return;
		CanMakeType why = CANMAKE_OK;
		SidebarQueue *q = leastBusy( tab, item, &why );
		Object *producer = q != nullptr ? TheGameLogic->findObjectByID( q->producer ) : nullptr;
		ProductionUpdateInterface *pu = producer != nullptr ? producer->getProductionUpdateInterface() : nullptr;
		if( pu == nullptr )
		{
			sayRefused( why );
			return;
		}
		if( item.upgrade != nullptr )
		{
			GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_QUEUE_UPGRADE );
			msg->appendObjectIDArgument( producer->getID() );
			msg->appendIntegerArgument( item.upgrade->getUpgradeNameKey() );
			return;
		}
		GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_QUEUE_UNIT_CREATE );
		msg->appendIntegerArgument( item.thing->getTemplateID() );
		msg->appendIntegerArgument( pu->requestUniqueUnitID() );
		msg->appendObjectIDArgument( producer->getID() );		// Tiberium Project: the producer, selected or not
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature a unit's queue held, as C&C3 holds, at every producer making it: shift and a right click
		puts it on hold, shift and a right click again cancels it all, and a click lets it go on. Whether the click was
		taken for that. */
	Bool holdItem( Int tab, const SidebarItem &item, Bool right, Bool shift )
	{
		if( item.thing == nullptr || item.upgrade != nullptr || item.special != SPECIAL_NONE || ( right && !shift ) || tab != TAB_UNITS )
			return FALSE;
		ItemState st;
		itemState( tab, item, &st );
		if( st.count == 0 || ( !right && !st.held ) )
			return FALSE;		// (a plain click queues one more)
		const Int how = !right ? 0 : st.held ? 2 : 1;
		const std::vector<SidebarQueue> &qs = s_queues[tab];
		for( size_t i = 0; i < qs.size(); ++i )
		{
			if( !offers( qs[i], item ) )
				continue;
			Int count = 0;
			Real percent = -1.0f;
			Bool held = FALSE;
			queued( qs[i], item, &count, &percent, &held );
			if( count == 0 || ( how == 0 && !held ) )
				continue;
			GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_TIBERIUM_PRODUCTION_HOLD );
			msg->appendObjectIDArgument( qs[i].producer );
			msg->appendIntegerArgument( item.thing->getTemplateID() );
			msg->appendIntegerArgument( how );
		}
		return TRUE;
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature one of the shown producer's production entries cancelled (a right click on it) */
	void cancelEntry( Int k )
	{
		const SidebarQueue *cur = currentQueue();
		Entry entries[4];
		const Int n = cur != nullptr ? collectEntries( cur, entries, 4 ) : 0;
		Object *producer = cur != nullptr ? TheGameLogic->findObjectByID( cur->producer ) : nullptr;
		if( k < 0 || k >= n || producer == nullptr )
			return;
		if( BaseConstructionUpdate::find( producer ) != nullptr )
		{
			GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_TIBERIUM_BASE_CANCEL );
			msg->appendObjectIDArgument( producer->getID() );
		}
		else if( entries[k].upgrade != nullptr )
		{
			GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_CANCEL_UPGRADE );
			msg->appendIntegerArgument( entries[k].upgrade->getUpgradeNameKey() );
			msg->appendObjectIDArgument( producer->getID() );
		}
		else
		{
			GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_CANCEL_UNIT_CREATE );
			msg->appendIntegerArgument( entries[k].productionID );
			msg->appendObjectIDArgument( producer->getID() );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** a grid row scrolled to, so the cell shows */
	void scrollTo( Int tab, Int cell )
	{
		SidebarLayout L;
		computeLayout( &L );
		const Int row = cell / max( 1, L.cols ), fit = rowsFit( L );
		if( row < s_scroll[tab] )
			s_scroll[tab] = row;
		else if( row >= s_scroll[tab] + fit )
			s_scroll[tab] = row - fit + 1;
	}

	//-----------------------------------------------------------------------------------------------
	/** a cell of the grid clicked: a build tab's item, a stance button, a power (Zero Hour's own buttons take their clicks) */
	void clickCell( Int k, Bool right, Bool shift )
	{
		if( isBuildTab( s_tab ) )
		{
			if( k < 0 || k >= (Int)s_items[s_tab].size() )
				return;
			const SidebarItem item = s_items[s_tab][k];
			if( holdItem( s_tab, item, right, shift ) )
				return;
			// Tiberium Project @feature shift and a click: five (a unit's: C&C3's), each at the least busy producer
			const Int times = shift && !right && item.thing != nullptr && item.upgrade == nullptr && s_tab == TAB_UNITS ? 5 : 1;
			for( Int n = 0; n < times; ++n )
				clickItem( s_tab, item, right );
			return;
		}
		if( s_tab == TAB_ORDERS && TiberiumHUD::getStanceMask() != 0 && k >= ORDER_STANCE_CELL && k < ORDER_STANCE_CELL + STANCES )
		{
			if( !right )
				TiberiumHUD::pressStance( k - ORDER_STANCE_CELL );
			return;
		}
		if( s_tab == TAB_POWERS && !right && TiberiumHUD::drawsPowers() )
			TiberiumHUD::clickPower( k );
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature a tab chosen (a click on it, its key): not the class tab with nothing in it */
	Bool chooseSlot( Int slot )
	{
		if( slot < 0 || slot >= s_slotCount )
			return FALSE;
		const Int t = s_slotTab[slot];
		if( !hasContent( t ) && t != TAB_UNITS )
			return FALSE;
		s_tab = t;
		s_hoverItem = -1;
		return TRUE;
	}

	//-----------------------------------------------------------------------------------------------
	WindowMsgHandledType inputSidebar( GameWindow *, UnsignedInt msg, WindowMsgData mData1, WindowMsgData )
	{
		const Int px = (Short)( mData1 & 0xFFFF ), py = (Short)( ( mData1 >> 16 ) & 0xFFFF );
		switch( msg )
		{
			case GWM_MOUSE_POS:
			{
				const Int hit = hitTest( px, py );
				s_hoverItem = hit >= HIT_ITEM ? hit - HIT_ITEM : -1;
				s_hoverTab = hit >= HIT_TAB && hit < HIT_TAB + s_slotCount ? hit - HIT_TAB : -1;
				s_hoverPart = hit;
				return MSG_HANDLED;
			}
			case GWM_MOUSE_LEAVING:
				s_hoverItem = -1;
				s_hoverTab = -1;
				s_hoverPart = HIT_NONE;
				return MSG_HANDLED;
			case GWM_LEFT_DOWN:
			case GWM_RIGHT_DOWN:
			{
				const Bool right = msg == GWM_RIGHT_DOWN;
				const Int hit = hitTest( px, py );
				if( hit >= HIT_TAB && hit < HIT_TAB + (Int)MAX_TAB_SLOTS )
					chooseSlot( hit - HIT_TAB );
				else if( hit == HIT_PORTRAIT || hit == HIT_PREV || hit == HIT_NEXT )
					stepQueue( hit == HIT_PREV || ( hit == HIT_PORTRAIT && right ) ? -1 : 1 );
				else if( hit >= HIT_CHIP && hit < HIT_ENTRY && isBuildTab( s_tab ) && hit - HIT_CHIP < (Int)s_queues[s_tab].size() )
				{
					s_queueOf[s_tab] = s_queues[s_tab][hit - HIT_CHIP].producer;
					s_queueKindOf[s_tab] = s_queues[s_tab][hit - HIT_CHIP].kind;
				}
				else if( hit >= HIT_ENTRY && hit < HIT_ITEM )
				{
					if( right )
						cancelEntry( hit - HIT_ENTRY );
				}
				else if( hit >= HIT_ITEM )
					clickCell( hit - HIT_ITEM, right, s_testShift || ( TheKeyboard != nullptr && TheKeyboard->isShift() ) );
				return MSG_HANDLED;
			}
			case GWM_WHEEL_UP:
			case GWM_WHEEL_DOWN:
			{
				// Tiberium Project @feature over the grid, a list longer than it a row at a time (the draw keeps it in range);
				// elsewhere, the shown producer steps, as the arrows do
				const Int hit = hitTest( px, py );
				const Int by = msg == GWM_WHEEL_DOWN ? 1 : -1;
				if( hit >= HIT_ITEM || !isBuildTab( s_tab ) || s_queues[s_tab].size() < 2 )
					s_scroll[s_tab] = max( 0, s_scroll[s_tab] + by );
				else
					stepQueue( by );
				s_hoverItem = -1;
				return MSG_HANDLED;
			}
			case GWM_LEFT_UP:
			case GWM_RIGHT_UP:
				return MSG_HANDLED;
			default:
				return MSG_IGNORED;
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature the tabs' keys (T, Y, U, I, O: C&C4's tabs in their places) and W (the selection's kinds on
		screen, again within a second across the map: C&C3's and C&C4's key), after the command buttons' own hotkeys (a
		selected factory's button with that key keeps it) */
	class TiberiumSidebarTranslator : public GameMessageTranslator
	{
	public:
		TiberiumSidebarTranslator() : m_lastMatchMs( 0 ) {}

		virtual GameMessageDisposition translateGameMessage( const GameMessage *msg ) override
		{
			if( msg->getType() != GameMessage::MSG_RAW_KEY_UP || s_window == nullptr || s_window->winIsHidden() )
				return KEEP_MESSAGE;
			if( ( msg->getArgument( 1 )->integer & ( KEY_STATE_CONTROL | KEY_STATE_SHIFT | KEY_STATE_ALT ) ) != 0 )
				return KEEP_MESSAGE;
			static const Int keys[MAX_TAB_SLOTS] = { KEY_T, KEY_Y, KEY_U, KEY_I, KEY_O };
			const Int key = msg->getArgument( 0 )->integer;
			for( Int slot = 0; slot < MAX_TAB_SLOTS; ++slot )
				if( key == keys[slot] )
					return chooseSlot( slot ) ? DESTROY_MESSAGE : KEEP_MESSAGE;
			if( key == KEY_W && TheInGameUI != nullptr )
			{
				// (Zero Hour's own messages: "Selected across screen.", "Selected across map.", or that nothing is selected)
				const UnsignedInt now = timeGetTime();
				const Bool acrossMap = m_lastMatchMs != 0 && now - m_lastMatchMs <= MATCH_AGAIN_MS;
				m_lastMatchMs = now;
				if( acrossMap )
					TheInGameUI->selectMatchingAcrossMap();
				else
					TheInGameUI->selectMatchingAcrossScreen();
				return DESTROY_MESSAGE;
			}
			return KEEP_MESSAGE;
		}

	private:
		enum { MATCH_AGAIN_MS = 1000 };
		UnsignedInt m_lastMatchMs;	///< when W was last let go
	};

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature W's press, before Zero Hour's key map: its English map gives W to Select All Aircraft as
		it is pressed; under C&C4's command bar W is C&C4's (on its release, above) */
	class TiberiumSidebarKeyGuard : public GameMessageTranslator
	{
	public:
		virtual GameMessageDisposition translateGameMessage( const GameMessage *msg ) override
		{
			if( msg->getType() != GameMessage::MSG_RAW_KEY_DOWN )
				return KEEP_MESSAGE;
			const Int key = msg->getArgument( 0 )->integer;
			const Int state = msg->getArgument( 1 )->integer;
			if( ( state & ( KEY_STATE_CONTROL | KEY_STATE_SHIFT | KEY_STATE_ALT ) ) != 0 )
				return KEEP_MESSAGE;
			if( key == KEY_W && s_window != nullptr && !s_window->winIsHidden() )
				return DESTROY_MESSAGE;
			// Tiberium Project @feature (4/12, backlog 09.10) Delete decommissions the selection's units and Crawler, at one
			// press (C&C4's manual: "select the unit and press Delete"), with the sidebar up or not; with nothing of the
			// player's to decommission (vanilla Zero Hour: never a unit) it stays Zero Hour's, a beacon's
			if( key == KEY_DEL )
			{
				std::vector<ObjectID> ids;
				Bool crawler = FALSE;
				TiberiumStartView::getDecommissionSelection( &ids, &crawler );
				if( ids.empty() )
					return KEEP_MESSAGE;
				// (held down: once)
				if( ( state & KEY_STATE_AUTOREPEAT ) == 0 )
					TiberiumStartView::sendDecommission( ids );
				return DESTROY_MESSAGE;
			}
			return KEEP_MESSAGE;
		}
	};
}

//-------------------------------------------------------------------------------------------------
Int TiberiumSidebar::getWidth()
{
	if( s_window == nullptr || TheDisplay == nullptr )
		return 0;
	SidebarLayout L;
	computeLayout( &L );
	return L.w;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumSidebar::isUp()
{
	return s_window != nullptr;
}

//-------------------------------------------------------------------------------------------------
GameWindow *TiberiumSidebar::getWindow()
{
	return s_window;
}

//-------------------------------------------------------------------------------------------------
/** a cell of the shown tab, inside its frame; FALSE when that tab is not shown or the cell's row is scrolled away */
static Bool shownCell( Int tab, Int cell, Int *x, Int *y, Int *w, Int *h )
{
	if( s_window == nullptr || s_window->winIsHidden() || s_tab != tab || TheDisplay == nullptr )
		return FALSE;
	SidebarLayout L;
	computeLayout( &L );
	Int cx = 0, cy = 0;
	if( !cellRect( L, cell, &cx, &cy ) )
		return FALSE;
	SidebarArt art;
	const Int inset = cellInset( L, getSidebarArt( &art ) );
	*x = cx + inset;
	*y = cy + inset;
	*w = L.cellW - 2 * inset;
	*h = L.cellH - 2 * inset;
	return TRUE;
}

Bool TiberiumSidebar::getOrderRect( Int i, Int *x, Int *y, Int *w, Int *h )
{
	return i >= 0 && shownCell( TAB_ORDERS, orderCell( i, TiberiumHUD::getStanceMask() != 0 ), x, y, w, h );
}

Bool TiberiumSidebar::getStanceRect( Int stance, Int *x, Int *y, Int *w, Int *h )
{
	return stance >= 0 && stance < STANCES && TiberiumHUD::getStanceMask() != 0 && shownCell( TAB_ORDERS, ORDER_STANCE_CELL + stance, x, y, w, h );
}

Bool TiberiumSidebar::getPowerRect( Int i, Int *x, Int *y, Int *w, Int *h )
{
	return i >= 0 && shownCell( TAB_POWERS, i, x, y, w, h );
}

//-------------------------------------------------------------------------------------------------
void TiberiumSidebar::openPowers()
{
	if( s_window != nullptr )
		chooseSlot( slotOf( TAB_POWERS ) );
}

Bool TiberiumSidebar::powersOpen()
{
	return s_window != nullptr && s_tab == TAB_POWERS;
}

//-------------------------------------------------------------------------------------------------
GameMessageTranslator *TiberiumSidebar::makeTranslator()
{
	return MSGNEW( "GameClientSubsystem" ) TiberiumSidebarTranslator;
}

GameMessageTranslator *TiberiumSidebar::makeKeyGuard()
{
	return MSGNEW( "GameClientSubsystem" ) TiberiumSidebarKeyGuard;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumSidebar::testClick( Real fx, Real fy, Bool right )
{
	if( s_window == nullptr || TheDisplay == nullptr )
		return FALSE;
	const Int x = (Int)( fx * TheDisplay->getWidth() ), y = (Int)( fy * TheDisplay->getHeight() );
	const WindowMsgData packed = (WindowMsgData)( ( x & 0xFFFF ) | ( ( y & 0xFFFF ) << 16 ) );
	inputSidebar( s_window, GWM_MOUSE_POS, packed, 0 );
	return inputSidebar( s_window, right ? GWM_RIGHT_DOWN : GWM_LEFT_DOWN, packed, 0 ) == MSG_HANDLED && hitTest( x, y ) >= 0;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumSidebar::testClickPart( const char *part, Int index, Bool right )
{
	if( s_window == nullptr || TheDisplay == nullptr || part == nullptr || index < 0 )
		return FALSE;
	// the middle of the part, as hitTest lays it out
	SidebarLayout L;
	computeLayout( &L );
	Int x = -1, y = -1;
	Int cell = -1;
	if( strcmp( part, "tab" ) == 0 && index < TAB_COUNT )
	{
		// (a tab by what it is: 0 Units, 1 Upgrades, 2 Structures, 3 Orders, 4 the cog)
		const Int slot = slotOf( index );
		if( slot < 0 )
			return FALSE;
		Int tx = 0, tabW = 0;
		tabRect( L, slot, &tx, &tabW );
		x = tx + tabW / 2;
		y = L.tabsY + L.tabsH / 2;
	}
	else if( strcmp( part, "key" ) == 0 && index < MAX_TAB_SLOTS )
	{
		// (a tab by its key: its place in the row, T Y U I O)
		return chooseSlot( index );
	}
	else if( strcmp( part, "queue" ) == 0 && isBuildTab( s_tab ) && index < (Int)s_queues[s_tab].size() )
	{
		// (the shown producer: the index-th of the tab's)
		s_queueOf[s_tab] = s_queues[s_tab][index].producer;
		s_queueKindOf[s_tab] = s_queues[s_tab][index].kind;
		return TRUE;
	}
	else if( strcmp( part, "arrow" ) == 0 && index < 2 )
	{
		Int ax = 0, ay = 0, as = 0;
		arrowRect( L, index != 0, &ax, &ay, &as );
		x = ax + as / 2;
		y = ay + as / 2;
	}
	else if( strcmp( part, "portrait" ) == 0 && L.panel )
	{
		x = L.portX + L.portS / 2;
		y = L.portY + L.portS / 2;
	}
	else if( strcmp( part, "entry" ) == 0 && L.panel && index < 4 )
	{
		entryRect( L, index, &x, &y );
		x += L.chipW / 2;
		y += L.chipH / 2;
	}
	else if( strcmp( part, "item" ) == 0 && isBuildTab( s_tab ) )
		cell = index;
	else if( strcmp( part, "stance" ) == 0 || strcmp( part, "stancehover" ) == 0 || strcmp( part, "order" ) == 0 )
	{
		// (the Orders tab's: a stance button, the mouse over one, a command's cell)
		if( !chooseSlot( slotOf( TAB_ORDERS ) ) )
			return FALSE;
		if( strcmp( part, "order" ) == 0 )
			cell = orderCell( index, TiberiumHUD::getStanceMask() != 0 );
		else if( index < STANCES && TiberiumHUD::getStanceMask() != 0 )
			cell = ORDER_STANCE_CELL + index;
		if( cell >= 0 && strcmp( part, "stancehover" ) == 0 )
		{
			scrollTo( TAB_ORDERS, cell );
			s_hoverItem = cell;
			s_hoverTab = -1;
			s_hoverPart = HIT_ITEM + cell;
			return TRUE;
		}
	}
	else if( strcmp( part, "power" ) == 0 )
	{
		if( !chooseSlot( slotOf( TAB_POWERS ) ) )
			return FALSE;
		cell = index;
	}
	else if( strcmp( part, "itemhover" ) == 0 || strcmp( part, "powerhover" ) == 0 )
	{
		// Tiberium Project @feature (11.25) the cursor resting on a build tab's item or a cog power: its tooltip at once
		if( strcmp( part, "powerhover" ) == 0 ? !chooseSlot( slotOf( TAB_POWERS ) ) : !isBuildTab( s_tab ) )
			return FALSE;
		if( index >= cellCount( s_tab ) )
			return FALSE;
		scrollTo( s_tab, index );
		s_hoverItem = index;
		s_hoverTab = -1;
		s_hoverPart = HIT_ITEM + index;
		s_tipForced = TRUE;
		return TRUE;
	}
	if( cell >= 0 )
	{
		// (scrolled to it first, when the list is longer than the grid)
		if( cell >= cellCount( s_tab ) )
			return FALSE;
		scrollTo( s_tab, cell );
		if( !cellRect( L, cell, &x, &y ) )
			return FALSE;
		x += L.cellW / 2;
		y += L.cellH / 2;
		if( s_tab == TAB_ORDERS && strcmp( part, "order" ) == 0 )
		{
			// (Zero Hour's button there takes the click, as the mouse's would go to it)
			return TiberiumHUD::testClickPart( "row", index, right );
		}
	}
	if( x < 0 )
		return FALSE;
	return testClick( (Real)x / TheDisplay->getWidth(), (Real)y / TheDisplay->getHeight(), right );
}

//-------------------------------------------------------------------------------------------------
void TiberiumSidebar::getUnitKinds( std::vector<const ThingTemplate *> *out )
{
	out->clear();
	if( s_window == nullptr )
		return;
	const std::vector<SidebarItem> &items = s_items[TAB_UNITS];
	for( size_t i = 0; i < items.size(); ++i )
		if( items[i].thing != nullptr && items[i].special == SPECIAL_NONE
				&& std::find( out->begin(), out->end(), items[i].thing ) == out->end() )
			out->push_back( items[i].thing );
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumSidebar::isTooltipShown()
{
	// Tiberium Project @feature (11.29) drawn in this client frame or the last (the HUD's parts drawn before the bar see the
	// last frame's)
	return s_tipDrawnFrame != 0 && TheGameClient != nullptr && TheGameClient->getFrame() <= s_tipDrawnFrame;
}

//-------------------------------------------------------------------------------------------------
void TiberiumSidebar::describeTip( char *buffer, Int size )
{
	if( buffer == nullptr || size <= 0 )
		return;
	TiberiumTooltip::Card card;
	if( s_window == nullptr || !TiberiumTooltip::isOn() || s_hoverItem < 0 || !cardFor( s_tab, s_hoverItem, &card ) )
	{
		snprintf( buffer, size, "none" );
		return;
	}
	TiberiumTooltip::describe( card, buffer, size );
}

//-------------------------------------------------------------------------------------------------
void TiberiumSidebar::describe( char *buffer, Int size )
{
	const SidebarQueue *cur = s_window != nullptr ? currentQueue() : nullptr;
	const ThingTemplate *placing = TheInGameUI != nullptr ? TheInGameUI->getPendingPlaceType() : nullptr;
	AsciiString slots;
	for( Int i = 0; i < s_slotCount; ++i )
	{
		slots.concat( i == 0 ? "" : " " );
		slots.concat( TAB_NAMES[s_slotTab[i]] );
		if( !hasContent( s_slotTab[i] ) )
			slots.concat( "(empty)" );
	}
	SidebarLayout L;
	if( TheDisplay != nullptr )
		computeLayout( &L );
	snprintf( buffer, size, "tab %s [%s], %d queues, shown %s (%u) %d/%d, %d cells (rows from %d)%s (max camera %.0f); placing %s, %d build areas drawn",
		TAB_NAMES[s_tab], slots.str(), isBuildTab( s_tab ) ? (Int)s_queues[s_tab].size() : 0,
		cur != nullptr && cur->kind != nullptr ? cur->kind->getName().str() : "none", cur != nullptr ? (unsigned)cur->producer : 0u,
		currentIndex() + 1, isBuildTab( s_tab ) ? (Int)s_queues[s_tab].size() : 0,
		s_window != nullptr ? cellCount( s_tab ) : 0, (Int)s_scroll[s_tab],
		s_window == nullptr ? ( TheGlobalData != nullptr && TheGlobalData->m_tiberiumSidebar ? " (off: not made)" : " (off: GameData does not ask for it)" ) : "",
		TheGlobalData != nullptr ? TheGlobalData->m_maxCameraHeight : 0.0f, placing != nullptr ? placing->getName().str() : "nothing",
		(Int)s_areaDecals.size() );
	// (the items' counts over every producer, those queued)
	if( s_window != nullptr && isBuildTab( s_tab ) )
	{
		Bool firstQueued = TRUE;
		for( size_t i = 0; i < s_items[s_tab].size(); ++i )
		{
			const SidebarItem &item = s_items[s_tab][i];
			ItemState st;
			itemState( s_tab, item, &st );
			if( st.count == 0 && !st.ready && item.special == SPECIAL_NONE )
				continue;
			const size_t used = strlen( buffer );
			if( used + 64 >= (size_t)size )
				break;
			AsciiString name;
			if( item.special != SPECIAL_NONE )
				name.translate( labelOf( item ) );
			else
				name = item.thing != nullptr ? item.thing->getName() : ( item.upgrade != nullptr ? item.upgrade->getUpgradeName() : AsciiString( "?" ) );
			snprintf( buffer + used, size - used, "%s %s x%d%s%s", firstQueued ? "; queued" : ",", name.str(), (Int)st.count,
				st.held ? " held" : "", st.ready ? " ready" : ( item.special != SPECIAL_NONE && !st.can ? " (dim)" : "" ) );
			firstQueued = FALSE;
		}
	}
	// (and each producer's production: each entry, how far on, and whether it is on hold)
	for( size_t q = 0; s_window != nullptr && isBuildTab( s_tab ) && q < s_queues[s_tab].size(); ++q )
	{
		Object *producer = TheGameLogic != nullptr ? TheGameLogic->findObjectByID( s_queues[s_tab][q].producer ) : nullptr;
		ProductionUpdateInterface *pu = producer != nullptr ? producer->getProductionUpdateInterface() : nullptr;
		for( const ProductionEntry *e = pu != nullptr ? pu->firstProduction() : nullptr; e != nullptr; e = pu->nextProduction( e ) )
		{
			const size_t used = strlen( buffer );
			if( used + 64 >= (size_t)size )
				break;
			snprintf( buffer + used, size - used, "%s %u %s %.0f%%%s", e == pu->firstProduction() ? ";" : ",", (unsigned)producer->getID(),
				e->getProductionObject() != nullptr ? e->getProductionObject()->getName().str() : "an upgrade", e->getPercentComplete(),
				e->isHeld() ? " held" : "" );
		}
	}
}

void TiberiumSidebar::setTestShift( Bool shift )
{
	s_testShift = shift;
}

//-------------------------------------------------------------------------------------------------
void TiberiumSidebar::parseBuildAreaCursor( INI *ini, void *instance, void *store, const void *userData )
{
	RadiusDecalTemplate::parseRadiusDecalTemplate( ini, instance, &s_areaCursor, userData );
}

//-------------------------------------------------------------------------------------------------
Int TiberiumSidebar::getBuildAreasDrawn()
{
	return (Int)s_areaDecals.size();
}

//-------------------------------------------------------------------------------------------------
void TiberiumSidebar::update()
{
	if( TheGlobalData == nullptr || !TheGlobalData->m_tiberiumSidebar || TheGameLogic == nullptr || !TheGameLogic->isInGame()
		|| TheGameLogic->isInShellGame() || TheWindowManager == nullptr || TheDisplay == nullptr || TheControlBar == nullptr )
	{
		reset();
		return;
	}
	SidebarLayout L;
	computeLayout( &L );
	if( s_window == nullptr )
	{
		for( Int t = 0; t < TAB_COUNT; ++t )
		{
			s_queueOf[t] = INVALID_ID;
			s_queueKindOf[t] = nullptr;
			s_scroll[t] = 0;
		}
		s_tab = TAB_UNITS;
		s_window = TheWindowManager->winCreate( nullptr, WIN_STATUS_ENABLED | WIN_STATUS_ABOVE | WIN_STATUS_RIGHT_CLICK,
			L.x, L.y, L.w, L.h, nullptr, nullptr );
		if( s_window == nullptr )
			return;
		s_window->winSetDrawFunc( drawSidebar );
		s_window->winSetInputFunc( inputSidebar );
		s_lastRefresh = 0;
	}
	else
	{
		// the screen may have changed size
		Int x = 0, y = 0, w = 0, h = 0;
		s_window->winGetScreenPosition( &x, &y );
		s_window->winGetSize( &w, &h );
		if( x != L.x || y != L.y || w != L.w || h != L.h )
		{
			s_window->winSetPosition( L.x, L.y );
			s_window->winSetSize( L.w, L.h );
		}
	}
	// Tiberium Project @feature hidden with the HUD (the game hides its interface for a cinematic)
	if( s_window->winIsHidden() != TiberiumHUD::isHidden() )
		s_window->winHide( TiberiumHUD::isHidden() );
	updateBuildAreas();
	const UnsignedInt now = TheGameLogic->getFrame();
	// Tiberium Project @feature the bar follows the selection: a factory (a deployed Crawler) turns it to its Units tab at
	// that producer, else a building with upgrades to its Upgrades tab; a builder (a Dozer, a Slave) or a construction yard
	// to the Structures tab at it; units leave it where it is (their orders are on the Orders tab)
	Object *selected = nullptr;
	if( TheInGameUI != nullptr && TheInGameUI->getSelectCount() > 0 )
	{
		const DrawableList *list = TheInGameUI->getAllSelectedDrawables();
		Drawable *first = list != nullptr && !list->empty() ? list->front() : nullptr;
		selected = first != nullptr ? first->getObject() : nullptr;
	}
	const ObjectID selectedID = selected != nullptr ? selected->getID() : INVALID_ID;
	if( selectedID != s_lastSelected )
	{
		s_lastSelected = selectedID;
		if( selected != nullptr && selected->getControllingPlayer() == ThePlayerList->getLocalPlayer() )
		{
			refresh();
			s_lastRefresh = now == 0 ? 1 : now;
			static const Int order[3] = { TAB_UNITS, TAB_UPGRADES, TAB_STRUCTURES };
			Int found = -1;
			const SidebarQueue *at = nullptr;
			for( Int k = 0; k < 3 && found < 0; ++k )
			{
				const std::vector<SidebarQueue> &qs = s_queues[order[k]];
				for( size_t i = 0; i < qs.size() && found < 0; ++i )
				{
					const Bool builder = order[k] == TAB_STRUCTURES && qs[i].kind != nullptr && qs[i].kind->isKindOf( KINDOF_DOZER )
						&& selected->getTemplate()->isEquivalentTo( qs[i].kind );
					if( qs[i].producer == selectedID || builder )
					{
						found = order[k];
						at = &qs[i];
					}
				}
			}
			if( found >= 0 )
			{
				s_tab = found;
				s_queueOf[found] = selectedID;
				s_queueKindOf[found] = at->kind;
				for( size_t i = 0; i < s_items[found].size() && !at->items.empty(); ++i )
				{
					if( sameItem( s_items[found][i], at->items[0] ) )
					{
						scrollTo( found, (Int)i );
						break;
					}
				}
			}
		}
	}
	if( s_lastRefresh == 0 || now >= s_lastRefresh + 10 || now < s_lastRefresh )
	{
		refresh();
		s_lastRefresh = now == 0 ? 1 : now;
		// a build tab with nothing: the first that has something
		if( isBuildTab( s_tab ) && s_items[s_tab].empty() )
		{
			for( Int slot = 0; slot < s_slotCount; ++slot )
			{
				if( isBuildTab( s_slotTab[slot] ) && !s_items[s_slotTab[slot]].empty() )
				{
					s_tab = s_slotTab[slot];
					break;
				}
			}
		}
		// the cog with no powers left: the tab before it
		if( s_tab == TAB_POWERS && !hasContent( TAB_POWERS ) )
			s_tab = TAB_UNITS;
	}
}

//-------------------------------------------------------------------------------------------------
void TiberiumSidebar::reset()
{
	s_lastSelected = INVALID_ID;
	clearBuildAreas();
	if( s_window != nullptr && TheWindowManager != nullptr )
	{
		// (Zero Hour's buttons the HUD moved into the Orders and cog tabs' cells go back to it first)
		TiberiumHUD::releaseWindows( s_window );
		TheWindowManager->winDestroy( s_window );
	}
	s_window = nullptr;
	for( Int t = 0; t < TAB_COUNT; ++t )
	{
		s_queues[t].clear();
		s_items[t].clear();
	}
	s_pendingOf.clear();
	s_pendingFrames.clear();
	s_pendingFrame = 0xFFFFFFFFu;
	s_hoverItem = -1;
	s_hoverTab = -1;
	s_hoverPart = HIT_NONE;
	s_tipKey = -1;
	s_tipForced = FALSE;
	TiberiumTooltip::reset();
	if( s_label != nullptr && TheDisplayStringManager != nullptr )
	{
		TheDisplayStringManager->freeDisplayString( s_label );
		TheDisplayStringManager->freeDisplayString( s_small );
		TheDisplayStringManager->freeDisplayString( s_info );
	}
	s_label = s_small = s_info = nullptr;
	s_fontScreenHeight = 0;
}
