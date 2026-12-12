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

// Tiberium Project @feature the Tiberium interface's settings panel (TiberiumSettings.h). Everything on it is drawn
// here in lines and flat fills: clean at any resolution, in the shapes of C&C4's menus (a frame with a raised tab and
// a grid behind it, striped buttons standing on two feet), in a GDI or a Nod look.

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "GameClient/TiberiumSettings.h"
#include "GameClient/TiberiumSkin.h"
#include "Common/FramePacer.h"
#include "Common/GlobalData.h"
#include "Common/OptionPreferences.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/GameFont.h"
#include "GameClient/GameWindow.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/Shell.h"
#include "GameClient/WindowLayout.h"

#include <vector>

using namespace TiberiumSkin;

namespace
{
	//-----------------------------------------------------------------------------------------------
	// the settings: each a row of choices on one of the pages
	enum { ROW_FPS, ROW_VSYNC, ROW_SMOOTH, ROW_REALTIME, ROW_SKIRMISH, ROW_STYLE, ROW_SCALE, ROW_RINGS, ROW_SHROUD, ROW_MENUTEXT, ROW_COUNT };
	enum { PAGE_PACE, PAGE_INTERFACE, PAGE_COUNT, TAB_ZERO_HOUR = PAGE_COUNT, TAB_COUNT };
	enum { MAX_CHOICES = 7 };

	struct RowDef
	{
		Int page;
		const char *section;				///< a heading over the row, or null
		const char *label, *note;
		Int count;
		const char *choices[MAX_CHOICES];
	};

	const RowDef s_rows[ROW_COUNT] =
	{
		{ PAGE_PACE, "FRAME RATE", "Frame-rate limit", "How many frames are drawn a second", 7, { "30", "60", "120", "144", "165", "240", "No limit" } },
		{ PAGE_PACE, nullptr, "Sync to the display", "Stops tearing. Applies at the next start", 3, { "As the game was", "Off", "On" } },
		{ PAGE_PACE, nullptr, "Smooth motion", "Units move at every drawn frame", 2, { "Off", "On" } },
		{ PAGE_PACE, "GAME SPEED", "Real-time game speed", "The same speed at any frame rate", 2, { "Off", "On" } },
		{ PAGE_PACE, nullptr, "Skirmish speed", "Logic frames a second in skirmish games", 4, { "Slow 20", "Normal 30", "Fast 45", "Very fast 60" } },
		{ PAGE_INTERFACE, "LOOK", "Style", "The menus' look", 2, { "GDI", "Nod" } },
		// Tiberium Project @feature (11.29) the interface's size; (11.31) 75 to 200% by quarters, as the directive of 11/12 asks
		{ PAGE_INTERFACE, "SIZE", "Interface scale", "The HUD's size (100%: as in C4)", 6,
			{ "75%", "100%", "125%", "150%", "175%", "200%" } },
		// Tiberium Project @feature (10.22) C&C4's rings on the ground (sensors, detectors, shields, the Rig's)
		{ PAGE_INTERFACE, "GROUND", "Ground rings", "Sensor, shield and repair rings under units", 3, { "Off", "Selected", "All" } },
		// Tiberium Project @feature (05.14) C&C4's shroud with the C&C4 look: Zero Hour's, C&C4's, or C&C4's with ground
		// seen before drawn clear, as its multiplayer draws it (Options.ini Sage2Shroud, Sage2ShroudFog)
		{ PAGE_INTERFACE, "SHROUD", "Shroud", "Ground out of sight. Applies at the next start", 3, { "Zero Hour", "C4", "C4, no fog" } },
		// Tiberium Project @feature (11.32) the menus' text, a scale of its own (the directive of 11/12, section 3)
		{ PAGE_INTERFACE, "MENUS", "Menu text", "The menus' text size; their layouts kept", 5, { "100%", "125%", "150%", "175%", "200%" } },
	};
	const char *const s_tabNames[TAB_COUNT] = { "FRAME RATE AND SPEED", "INTERFACE", "ZERO HOUR'S OPTIONS" };
	const Int s_fpsValues[7] = { 30, 60, 120, 144, 165, 240, 0 };
	const Int s_tickValues[4] = { 20, 30, 45, 60 };
	const Int s_scaleValues[6] = { 75, 100, 125, 150, 175, 200 };
	const Int SCALE_DEFAULT = 1;				///< 100%
	const Int s_menuTextValues[5] = { 100, 125, 150, 175, 200 };	///< Tiberium Project (11.32)

	// what a click lands on
	enum HitKind { HIT_NONE, HIT_TAB, HIT_CHOICE, HIT_BACK, HIT_DEFAULTS, HIT_ACCEPT };
	struct Hit
	{
		HitKind kind;
		Int a, b;
		Int x, y, w, h;
	};

	GameWindow *s_window = nullptr;
	Int s_page = PAGE_PACE;
	Int s_choice[ROW_COUNT];						///< the choice lit in each row, -1: none (the key is not in Options.ini)
	Int s_style = -1;										///< the look in use (-1: not read yet)
	Real s_interfaceScale = -1.0f;			///< Tiberium Project @feature (11.29) the interface scale in use (-1: not read yet)
	Real s_menuTextScale = -1.0f;				///< Tiberium Project @feature (11.32) the menus' text scale in use (-1: not read yet)
	Int s_wideNotes = 0;								///< Tiberium Project @bugfix (10.22) the page's notes that run under its choices, as last drawn
	Int s_groundRings = -1;							///< Tiberium Project @feature (10.22) the ground rings: RINGS_OFF, _SELECTED, _ALL (-1: not read yet)
	Int s_hover = -1;										///< index into s_hits
	std::vector<Hit> s_hits;						///< as last drawn

	//-----------------------------------------------------------------------------------------------
	/** the choices of Options.ini, as the rows show them */
	void loadChoices()
	{
		OptionPreferences prefs;
		s_choice[ROW_FPS] = -1;
		if( prefs.find( "MaxRenderFPS" ) != prefs.end() )
		{
			const Int fps = prefs.getInt( "MaxRenderFPS", -1 );
			for( Int i = 0; i < 7; ++i )
				if( s_fpsValues[i] == fps )
					s_choice[ROW_FPS] = i;
		}
		s_choice[ROW_VSYNC] = 0;
		if( prefs.getAsciiString( "VSync", AsciiString::TheEmptyString ).isNotEmpty() )
			s_choice[ROW_VSYNC] = prefs.getBool( "VSync", TRUE ) ? 2 : 1;
		s_choice[ROW_SMOOTH] = prefs.getBool( "InterpolateMotion", FALSE ) ? 1 : 0;
		s_choice[ROW_REALTIME] = prefs.getBool( "RealTimeLogic", FALSE ) ? 1 : 0;
		s_choice[ROW_SKIRMISH] = -1;
		const Int tick = prefs.getSkirmishTickRate();
		for( Int i = 0; i < 4; ++i )
			if( s_tickValues[i] == tick )
				s_choice[ROW_SKIRMISH] = i;
		s_choice[ROW_STYLE] = TiberiumSettings::getStyle();
		s_choice[ROW_RINGS] = TiberiumSettings::getGroundRings();
		// Tiberium Project @feature (05.14) the renderer reads Sage2Shroud and Sage2ShroudFog when it starts; a fog strength
		// of the player's own (neither 1 nor 0) lights no choice and is kept unless one is picked
		s_choice[ROW_SHROUD] = -1;
		if( !prefs.getBool( "Sage2Shroud", TRUE ) )
			s_choice[ROW_SHROUD] = 0;
		else if( prefs.getReal( "Sage2ShroudFog", 1.0f ) == 1.0f )
			s_choice[ROW_SHROUD] = 1;
		else if( prefs.getReal( "Sage2ShroudFog", 1.0f ) == 0.0f )
			s_choice[ROW_SHROUD] = 2;
		// (Tiberium Project @tweak (11.31) a scale of the player's own, one no choice has, lights none and is kept unless one is
		// picked)
		s_choice[ROW_SCALE] = -1;
		const Int percent = (Int)( TiberiumSettings::getInterfaceScale() * 100.0f + 0.5f );
		for( Int i = 0; i < 6; ++i )
			if( s_scaleValues[i] == percent )
				s_choice[ROW_SCALE] = i;
		// Tiberium Project @feature (11.32) the menus' text; a scale of the player's own lights none and is kept
		s_choice[ROW_MENUTEXT] = -1;
		const Int menuPercent = (Int)( TiberiumSettings::getMenuTextScale() * 100.0f + 0.5f );
		for( Int i = 0; i < 5; ++i )
			if( s_menuTextValues[i] == menuPercent )
				s_choice[ROW_MENUTEXT] = i;
	}

	//-----------------------------------------------------------------------------------------------
	/** the rows' choices into Options.ini, and into the running game where that can be done at once */
	void keepChoices()
	{
		OptionPreferences prefs;
		if( s_choice[ROW_FPS] >= 0 )
			prefs.setInt( "MaxRenderFPS", s_fpsValues[s_choice[ROW_FPS]] );
		else
			prefs.erase( "MaxRenderFPS" );
		if( s_choice[ROW_VSYNC] == 0 )
			prefs.erase( "VSync" );
		else
			prefs.setAsciiString( "VSync", s_choice[ROW_VSYNC] == 2 ? "yes" : "no" );
		prefs.setAsciiString( "InterpolateMotion", s_choice[ROW_SMOOTH] == 1 ? "yes" : "no" );
		prefs.setAsciiString( "RealTimeLogic", s_choice[ROW_REALTIME] == 1 ? "yes" : "no" );
		if( s_choice[ROW_SKIRMISH] >= 0 )
			prefs.setInt( "TickRate", s_tickValues[s_choice[ROW_SKIRMISH]] );
		prefs.setAsciiString( "InterfaceStyle", s_choice[ROW_STYLE] == TiberiumSettings::STYLE_NOD ? "Nod" : "GDI" );
		prefs.setAsciiString( "GroundRings", s_choice[ROW_RINGS] == TiberiumSettings::RINGS_ALL ? "yes" :
			( s_choice[ROW_RINGS] == TiberiumSettings::RINGS_SELECTED ? "selected" : "no" ) );
		s_groundRings = s_choice[ROW_RINGS];
		if( s_choice[ROW_SHROUD] >= 0 )
			prefs.setAsciiString( "Sage2Shroud", s_choice[ROW_SHROUD] == 0 ? "no" : "yes" );
		if( s_choice[ROW_SHROUD] >= 1 )
			prefs.setAsciiString( "Sage2ShroudFog", s_choice[ROW_SHROUD] == 2 ? "0" : "1" );
		if( s_choice[ROW_SCALE] >= 0 )
		{
			prefs.setInt( "InterfaceScale", s_scaleValues[s_choice[ROW_SCALE]] );
			s_interfaceScale = s_scaleValues[s_choice[ROW_SCALE]] / 100.0f;
		}
		if( s_choice[ROW_MENUTEXT] >= 0 )
		{
			prefs.setInt( "MenuTextScale", s_menuTextValues[s_choice[ROW_MENUTEXT]] );
			s_menuTextScale = s_menuTextValues[s_choice[ROW_MENUTEXT]] / 100.0f;
		}
		prefs.write();

		s_style = s_choice[ROW_STYLE] == TiberiumSettings::STYLE_NOD ? TiberiumSettings::STYLE_NOD : TiberiumSettings::STYLE_GDI;
		if( TheFramePacer != nullptr )
		{
			TheFramePacer->setRenderFpsOverride( s_choice[ROW_FPS] >= 0 ? s_fpsValues[s_choice[ROW_FPS]] : -1 );
			TheFramePacer->setInterpolateDrawables( s_choice[ROW_SMOOTH] == 1 );
			TheFramePacer->setRealTimeLogic( s_choice[ROW_REALTIME] == 1, prefs.getInt( "MaxLogicTicksPerUpdate", 4 ) );
			if( s_choice[ROW_REALTIME] == 1 )
				TheFramePacer->enableLogicTimeScale( TRUE );
		}
		if( s_choice[ROW_SKIRMISH] >= 0 && TheWritableGlobalData != nullptr )
			TheWritableGlobalData->m_skirmishTickRate = s_tickValues[s_choice[ROW_SKIRMISH]];
	}

	//-----------------------------------------------------------------------------------------------
	void defaultChoices()
	{
		// as Zero Hour was: no limit of ours, the sync as the game had it, no smoothing, the logic at the frame rate's pace
		s_choice[ROW_FPS] = -1;
		s_choice[ROW_VSYNC] = 0;
		s_choice[ROW_SMOOTH] = 0;
		s_choice[ROW_REALTIME] = 0;
		s_choice[ROW_SKIRMISH] = 1;
		s_choice[ROW_STYLE] = TiberiumSettings::STYLE_GDI;
		s_choice[ROW_SCALE] = SCALE_DEFAULT;
		s_choice[ROW_RINGS] = TiberiumSettings::RINGS_ALL;
		s_choice[ROW_SHROUD] = 1;
		s_choice[ROW_MENUTEXT] = 0;
	}

	//-----------------------------------------------------------------------------------------------
	void act( const Hit &hit )
	{
		switch( hit.kind )
		{
			case HIT_TAB:
				if( hit.a == TAB_ZERO_HOUR )
				{
					// Zero Hour's own options screen, as its button opened it; ours closes without keeping
					TiberiumSettings::close( FALSE );
					WindowLayout *layout = TheShell != nullptr ? TheShell->getOptionsLayout( TRUE ) : nullptr;
					if( layout != nullptr )
					{
						layout->runInit();
						layout->hide( FALSE );
						layout->bringForward();
					}
				}
				else
					s_page = hit.a;
				break;
			case HIT_CHOICE:
				s_choice[hit.a] = hit.b;
				break;
			case HIT_DEFAULTS:
				defaultChoices();
				break;
			case HIT_ACCEPT:
				TiberiumSettings::close( TRUE );
				break;
			case HIT_BACK:
				TiberiumSettings::close( FALSE );
				break;
			default:
				break;
		}
	}

	//-----------------------------------------------------------------------------------------------
	void addHit( HitKind kind, Int a, Int b, Int x, Int y, Int w, Int h )
	{
		Hit hit;
		hit.kind = kind;
		hit.a = a;
		hit.b = b;
		hit.x = x;
		hit.y = y;
		hit.w = w;
		hit.h = h;
		s_hits.push_back( hit );
	}

	//-----------------------------------------------------------------------------------------------
	/** the panel: laid out on a 1280 by 720 sheet scaled to fit the screen and centred on it; the parts a
		click can land on are noted as they are drawn */
	// Tiberium Project @feature (11.32) the texts of a kind drawn at one size under the menus' text scale
	TextGroup s_tabGroup, s_sectionGroup, s_labelGroup, s_noteGroup, s_choiceGroup, s_buttonGroup;

	void draw( GameWindow *, WinInstanceData * )
	{
		if( TheDisplay == nullptr || TheDisplayStringManager == nullptr || TheFontLibrary == nullptr )
			return;
		const Int sw = TheDisplay->getWidth(), sh = TheDisplay->getHeight();
		// (Tiberium Project @bugfix (11.32) the whole sheet on any screen: on one narrower than 16:9 it ran off both sides)
		Real u = 1.0f;
		Int ox = 0, oy = 0;
		sheetOf( sw, sh, &u, &ox, &oy );
		// (the look the rows choose shows at once, kept or not)
		const Look l = lookOf( s_choice[ROW_STYLE] == TiberiumSettings::STYLE_NOD ? TiberiumSettings::STYLE_NOD : TiberiumSettings::STYLE_GDI );
		#define PX( v ) ( ox + (Int)( ( v ) * u ) )
		#define PY( v ) ( oy + (Int)( ( v ) * u ) )
		#define PS( v ) ( (Int)( ( v ) * u ) )
		const Int titleSize = max( 12, PS( 19.0f ) ), labelSize = max( 9, PS( 14.0f ) ), noteSize = max( 8, PS( 11.0f ) ), tabSize = max( 8, PS( 12.0f ) );
		const Int oldHover = s_hover;
		s_hits.clear();
		// Tiberium Project @feature (11.32) the menus' text scale, each text held to its room in the panel's layout (the
		// scale the row chooses shows at once, kept or not, as the look does)
		ScopedTextScale textScale( s_choice[ROW_MENUTEXT] >= 0 && s_choice[ROW_MENUTEXT] < 5 ? s_menuTextValues[s_choice[ROW_MENUTEXT]] / 100.0f
			: TiberiumSettings::getMenuTextScale() );

		TheDisplay->drawFillRect( 0, 0, sw, sh, l.shade );
		// the screen's own frame: a line all round, a bright bar in its top edge, ticks down both sides
		TheDisplay->drawOpenRect( PX( 14 ), PY( 12 ), PS( 1252 ), PS( 696 ), 1.0f, l.accentDim );
		TheDisplay->drawFillRect( PX( 340 ), PY( 10 ), PS( 600 ), max( 2, PS( 4 ) ), l.accent );
		for( Int ty = PY( 60 ); ty < PY( 660 ); ty += max( 4, PS( 9 ) ) )
		{
			TheDisplay->drawLine( PX( 20 ), ty, PX( 30 ), ty, 1.0f, l.accentDim );
			TheDisplay->drawLine( PX( 1250 ), ty, PX( 1260 ), ty, 1.0f, l.accentDim );
		}
		drawTextFit( "SETTINGS", titleSize, TRUE, PX( 34 ), PY( 26 ), PS( 250 ), PS( 52 ), l.text, FALSE );

		// the pages' tabs down the left
		for( Int i = 0; i < TAB_COUNT; ++i )
		{
			const Int x = PX( 40 ), y = PY( 90 + i * 52 ), w = PS( 230 ), h = PS( 42 );
			ScopedTextGroup group( s_tabGroup );
			drawButton( l, x, y, w, h, u, s_tabNames[i], tabSize, i == s_page, oldHover == (Int)s_hits.size(), i != s_page );
			addHit( HIT_TAB, i, 0, x, y, w, h );
		}

		// the page
		const Int px = PX( 290 ), py = PY( 84 ), pw = PS( 950 ), ph = PS( 496 );
		drawFrame( l, px, py, pw, ph, u );
		drawTextFit( s_tabNames[s_page], max( 10, PS( 15.0f ) ), TRUE, px + PS( 18 ), py + PS( 12 ), pw / 2 - PS( 18 ), PS( 28 ), l.text, FALSE );
		{
			// (on the header's right: as large as fits the half of it, then put against its right edge)
			const UnicodeString saved( L"saved to Options.ini" );
			const Int px2 = fitSize( saved, noteSize, FALSE, pw / 2 - PS( 36 ), PS( 26 ) );
			drawTextPx( "saved to Options.ini", px2, FALSE, px + pw - PS( 18 ) - widthAtPx( "saved to Options.ini", px2, FALSE ), py + PS( 15 ), l.textDim );
		}
		TheDisplay->drawLine( px + PS( 12 ), py + PS( 42 ), px + pw - PS( 12 ), py + PS( 42 ), 1.0f, l.accentDim );
		Int y = py + PS( 52 );
		s_wideNotes = 0;
		for( Int r = 0; r < ROW_COUNT; ++r )
		{
			const RowDef &row = s_rows[r];
			if( row.page != s_page )
				continue;
			if( row.section != nullptr )
			{
				ScopedTextGroup group( s_sectionGroup );
				drawTextFit( row.section, noteSize, TRUE, px + PS( 18 ), y + PS( 4 ), PS( 306 ), PS( 21 ), l.accent, FALSE );
				y += PS( 26 );
			}
			// (Tiberium Project @feature (11.32) the label and its note in the row's left column, one under the other within
			// the row's height; the note under the label as tall as it is drawn)
			const Int labelPx = s_labelGroup.sizeFor( fitSize( row.label, labelSize, FALSE, PS( 306 ), PS( 25 ) ), labelSize );
			drawTextPx( row.label, labelPx, FALSE, px + PS( 18 ), y + PS( 2 ), l.text );
			const Int noteY = y + PS( 2 ) + max( PS( 20 ), heightAtPx( labelPx, FALSE ) );
			{
				ScopedTextGroup group( s_noteGroup );
				drawTextFit( row.note, noteSize, FALSE, px + PS( 18 ), noteY, PS( 306 ), y + PS( 48 ) - noteY, l.textDim, FALSE );
			}
			if( widthAtPx( row.note, noteSize, FALSE ) > PS( 330 ) - PS( 18 ) - PS( 6 ) )
				++s_wideNotes;	// (Tiberium Project @bugfix (10.22) the test's check: a note running under the choices)
			Int x = px + PS( 330 );
			const Int bh = PS( 30 );
			// (Tiberium Project @feature (11.32) the choices' text as large as the scale asks and the row's room across holds,
			// each in a box as tall as the row's)
			const Int room = px + pw - PS( 18 ) - x;
			Int choicePx = labelSize;
			for( Int tryPx = max( labelSize, (Int)( labelSize * getTextScale() + 0.5f ) ); tryPx > labelSize; --tryPx )
			{
				Int across = 0;
				for( Int c = 0; c < row.count; ++c )
					across += widthAtPx( row.choices[c], tryPx, FALSE ) + PS( 22 ) + ( c > 0 ? PS( 4 ) : 0 );
				if( across <= room && heightAtPx( tryPx, FALSE ) <= bh - 2 )
				{
					choicePx = tryPx;
					break;
				}
			}
			choicePx = s_choiceGroup.sizeFor( choicePx, labelSize );
			for( Int c = 0; c < row.count; ++c )
			{
				const Int bw = widthAtPx( row.choices[c], choicePx, FALSE ) + PS( 22 );
				const Bool on = s_choice[r] == c;
				const Bool hover = oldHover == (Int)s_hits.size();
				TheDisplay->drawFillRect( x, y + PS( 4 ), bw, bh, on ? l.fillOn : l.fill );
				TheDisplay->drawOpenRect( x, y + PS( 4 ), bw, bh, on ? 2.0f : 1.0f, on || hover ? l.hi : l.accentDim );
				drawTextPx( row.choices[c], choicePx, FALSE, x + PS( 11 ), y + PS( 4 ) + ( bh - heightAtPx( choicePx, FALSE ) ) / 2, on || hover ? l.text : l.textDim );
				addHit( HIT_CHOICE, r, c, x, y + PS( 4 ), bw, bh );
				x += bw + PS( 4 );
			}
			y += PS( 50 );
		}

		// back, defaults, accept
		static const HitKind kinds[3] = { HIT_BACK, HIT_DEFAULTS, HIT_ACCEPT };
		static const char *const names[3] = { "BACK", "DEFAULTS", "ACCEPT" };
		static const Real lefts[3] = { 40.0f, 800.0f, 1030.0f };
		for( Int i = 0; i < 3; ++i )
		{
			const Int x = PX( lefts[i] ), by = PY( 598 ), w = PS( 210 ), h = PS( 46 );
			ScopedTextGroup group( s_buttonGroup );
			drawButton( l, x, by, w, h, u, names[i], labelSize, i == 2, oldHover == (Int)s_hits.size(), i != 2 );
			addHit( kinds[i], 0, 0, x, by, w, h );
		}
		drawTextFit( s_page == PAGE_INTERFACE ? "In a match the HUD follows the faction you play."
			: "The frame-rate limit, smooth motion and the game speed take effect when accepted.", noteSize, FALSE, px + PS( 18 ), py + ph - PS( 30 ), pw - PS( 36 ), PS( 24 ), l.textDim, FALSE );
		#undef PX
		#undef PY
		#undef PS
	}

	//-----------------------------------------------------------------------------------------------
	Int hitAt( Int mx, Int my )
	{
		for( size_t i = 0; i < s_hits.size(); ++i )
			if( mx >= s_hits[i].x && mx < s_hits[i].x + s_hits[i].w && my >= s_hits[i].y && my < s_hits[i].y + s_hits[i].h )
				return (Int)i;
		return -1;
	}

	//-----------------------------------------------------------------------------------------------
	WindowMsgHandledType input( GameWindow *, UnsignedInt msg, WindowMsgData mData1, WindowMsgData mData2 )
	{
		const Int mx = (Short)( mData1 & 0xFFFF ), my = (Short)( ( mData1 >> 16 ) & 0xFFFF );
		switch( msg )
		{
			case GWM_MOUSE_POS:
				s_hover = hitAt( mx, my );
				return MSG_HANDLED;
			case GWM_LEFT_UP:
			{
				const Int index = hitAt( mx, my );
				if( index >= 0 )
				{
					const Hit hit = s_hits[index];
					act( hit );
				}
				return MSG_HANDLED;
			}
			case GWM_CHAR:
				if( (UnsignedByte)mData1 == KEY_ESC && BitIsSet( mData2, KEY_STATE_UP ) )
					TiberiumSettings::close( FALSE );
				return MSG_HANDLED;
			default:
				break;
		}
		// (everything under the panel waits)
		return MSG_HANDLED;
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (11.32) the menu text scale on Zero Hour's own screens, with the enhanced interface only: its
// options, the network lobby and game setup with its map list, save and load, replays, the score screen and diplomacy
// (their windows' text held to their rooms, layouts kept: GameWindow::winSetTextScale)
namespace
{
	Real layoutTextScale( const AsciiString &filename )
	{
		if( !TiberiumSettings::wanted() )
			return 1.0f;
		static const char *const layouts[] = { "OptionsMenu.wnd", "LanLobbyMenu.wnd", "LanGameOptionsMenu.wnd", "LanMapSelectMenu.wnd",
			"SaveLoad.wnd", "PopupSaveLoad.wnd", "ReplayMenu.wnd", "PopupReplay.wnd", "ScoreScreen.wnd", "Diplomacy.wnd" };
		const char *name = filename.str();
		const char *slash = strrchr( name, '\\' );
		const char *slash2 = strrchr( name, '/' );
		if( slash2 != nullptr && ( slash == nullptr || slash2 > slash ) )
			slash = slash2;
		const char *base = slash != nullptr ? slash + 1 : name;
		for( size_t i = 0; i < ARRAY_SIZE( layouts ); ++i )
			if( stricmp( base, layouts[i] ) == 0 )
				return TiberiumSettings::getMenuTextScale();
		return 1.0f;
	}

	/// (set as the game's code is loaded: the layouts ask it as they load)
	struct LayoutTextScaleSet
	{
		LayoutTextScaleSet() { TheWindowLayoutTextScale = layoutTextScale; }
	};
	LayoutTextScaleSet s_layoutTextScaleSet;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumSettings::wanted()
{
	return TheGlobalData != nullptr && TheGlobalData->m_tiberiumSidebar && TheWindowManager != nullptr && TheDisplay != nullptr
		&& TheDisplayStringManager != nullptr && TheFontLibrary != nullptr;
}

//-------------------------------------------------------------------------------------------------
Int TiberiumSettings::getStyle()
{
	if( s_style < 0 )
	{
		OptionPreferences prefs;
		AsciiString style = prefs.getAsciiString( "InterfaceStyle", "GDI" );
		s_style = style.compareNoCase( "Nod" ) == 0 ? STYLE_NOD : STYLE_GDI;
	}
	return s_style;
}

//-------------------------------------------------------------------------------------------------
Real TiberiumSettings::getInterfaceScale()
{
	// Tiberium Project @feature (11.29) Options.ini's InterfaceScale, a percent, kept between 50% and 200%
	if( s_interfaceScale < 0.0f )
	{
		OptionPreferences prefs;
		const Int percent = prefs.getInt( "InterfaceScale", 100 );
		s_interfaceScale = min( 200, max( 50, percent ) ) / 100.0f;
	}
	return s_interfaceScale;
}

//-------------------------------------------------------------------------------------------------
Real TiberiumSettings::getMenuTextScale()
{
	// Tiberium Project @feature (11.32) Options.ini's MenuTextScale, a percent, kept between 100% and 200%
	if( s_menuTextScale < 0.0f )
	{
		OptionPreferences prefs;
		const Int percent = prefs.getInt( "MenuTextScale", 100 );
		s_menuTextScale = min( 200, max( 100, percent ) ) / 100.0f;
	}
	return s_menuTextScale;
}

//-------------------------------------------------------------------------------------------------
Int TiberiumSettings::getGroundRings()
{
	// Tiberium Project @feature (10.22) Options.ini's GroundRings: "selected" (the selected units' only), no, or yes (all:
	// the default)
	if( s_groundRings < 0 )
	{
		OptionPreferences prefs;
		const AsciiString rings = prefs.getAsciiString( "GroundRings", "yes" );
		if( rings.compareNoCase( "selected" ) == 0 )
			s_groundRings = RINGS_SELECTED;
		else
			s_groundRings = prefs.getBool( "GroundRings", TRUE ) ? RINGS_ALL : RINGS_OFF;
	}
	return s_groundRings;
}

//-------------------------------------------------------------------------------------------------
void TiberiumSettings::setStyle( Int style )
{
	s_style = style == STYLE_NOD ? STYLE_NOD : STYLE_GDI;
	OptionPreferences prefs;
	prefs.setAsciiString( "InterfaceStyle", s_style == STYLE_NOD ? "Nod" : "GDI" );
	prefs.write();
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumSettings::isOpen()
{
	return s_window != nullptr;
}

//-------------------------------------------------------------------------------------------------
void TiberiumSettings::open()
{
	if( s_window != nullptr || !wanted() )
		return;
	s_window = TheWindowManager->winCreate( nullptr, WIN_STATUS_ENABLED | WIN_STATUS_ABOVE, 0, 0, TheDisplay->getWidth(), TheDisplay->getHeight(),
		nullptr, nullptr );
	if( s_window == nullptr )
		return;
	s_window->winSetDrawFunc( draw );
	s_window->winSetInputFunc( input );
	TheWindowManager->winSetModal( s_window );
	TheWindowManager->winSetFocus( s_window );
	s_page = PAGE_PACE;
	s_hover = -1;
	s_hits.clear();
	loadChoices();
}

//-------------------------------------------------------------------------------------------------
void TiberiumSettings::close( Bool keep )
{
	if( s_window == nullptr )
		return;
	if( keep )
		keepChoices();
	if( TheWindowManager != nullptr )
	{
		TheWindowManager->winUnsetModal( s_window );
		TheWindowManager->winDestroy( s_window );
	}
	s_window = nullptr;
	s_hits.clear();
	freeTexts();
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumSettings::testClick( const char *part, Int row, Int index )
{
	if( s_window == nullptr || part == nullptr )
		return FALSE;
	HitKind kind = HIT_NONE;
	if( strcmp( part, "tab" ) == 0 )
		kind = HIT_TAB;
	else if( strcmp( part, "option" ) == 0 )
		kind = HIT_CHOICE;
	else if( strcmp( part, "accept" ) == 0 )
		kind = HIT_ACCEPT;
	else if( strcmp( part, "cancel" ) == 0 )
		kind = HIT_BACK;
	else if( strcmp( part, "defaults" ) == 0 )
		kind = HIT_DEFAULTS;
	// (through the parts as last drawn: a part that is not on the page cannot be clicked)
	for( size_t i = 0; i < s_hits.size(); ++i )
	{
		if( s_hits[i].kind != kind || ( kind == HIT_TAB && s_hits[i].a != row ) || ( kind == HIT_CHOICE && ( s_hits[i].a != row || s_hits[i].b != index ) ) )
			continue;
		const Hit hit = s_hits[i];
		act( hit );
		return TRUE;
	}
	return FALSE;
}

//-------------------------------------------------------------------------------------------------
void TiberiumSettings::describe( char *buffer, Int size )
{
	if( buffer == nullptr || size <= 0 )
		return;
	if( s_window == nullptr )
	{
		snprintf( buffer, size, "closed; style %s, interface scale %d%%, ground rings %d", getStyle() == STYLE_NOD ? "Nod" : "GDI",
			(int)( getInterfaceScale() * 100.0f + 0.5f ), (int)getGroundRings() );
		return;
	}
	snprintf( buffer, size, "open; page %d; %d parts; wide notes %d; limit %d, sync %d, smooth %d, real time %d, skirmish %d, style %d, scale %d, rings %d, shroud %d, menu text %d", (int)s_page, (int)s_hits.size(), (int)s_wideNotes,
		(int)s_choice[ROW_FPS], (int)s_choice[ROW_VSYNC], (int)s_choice[ROW_SMOOTH], (int)s_choice[ROW_REALTIME], (int)s_choice[ROW_SKIRMISH], (int)s_choice[ROW_STYLE],
		(int)s_choice[ROW_SCALE], (int)s_choice[ROW_RINGS], (int)s_choice[ROW_SHROUD], (int)s_choice[ROW_MENUTEXT] );
}
