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

#pragma once

// Tiberium Project @feature Renderer test options, given on the command line.
//
// They let a test run load a map straight away, move the camera to set views at set frames, take
// screenshots, add scorch marks, log the game logic's CRC and quit, with nobody at the keyboard:
//
//   -testMap "Maps\Alpine Assault\Alpine Assault.map"   start that map as a single-player game
//   -testCamera "60,0.45,-,1500,950;200,0.3,40,-,-,90"  at frame 60: zoom 0.45, default pitch, look at
//                                                        (1500, 950); at frame 200: zoom 0.3, pitch 40,
//                                                        turned to 90 degrees (fields: frame, zoom, pitch,
//                                                        x, y, angle; "-" keeps a value)
//   -testControlBar low                                  the control bar lowered, as its green arrow does:
//                                                        the world drawn full height (hidden only hides it)
//   -testTour 3                                          a tour of the map: a 3 x 3 grid of stops, each seen
//                                                        close up, at the usual height, from afar and from low
//                                                        down, turned a quarter each time; a screenshot of each
//                                                        view, then quit
//   -testShots 100                                       a PNG screenshot every 100 frames
//   -testScorch 50                                       a field of scorch marks around the view at frame 50
//   -testCRC 300                                         log the logic CRC at logic frame 300
//   -testMenu Menus/OptionsMenu.wnd                      open that shell screen at frame 60 (before a game:
//                                                        with -noshellmap and no -testMap), for screenshots
//   -testQuit 400                                        quit at frame 400 (no sooner than 5 seconds after
//                                                        the last screenshot, which is still being written)
//
// Frames are the engine's update frames (one per drawn frame). Everything is written to
// TiberiumTest.log in the user data folder. Nothing here runs unless an option is given, and none
// of it touches the game logic: the camera, screenshots and scorch marks are client-side, and the
// CRC is only read. So a CRC logged with the C&C4 renderer on and off must be the same.

#include "Lib/BaseType.h"

class Drawable;

class TiberiumTest
{
public:
	static void setMap( const char *path );
	static void setCameras( const char *spec );
	static void setControlBar( const char *stage );
	static void setTour( Int size );
	static void setShotInterval( Int frames );
	static void setShotStart( Int frame );	///< no screenshot before that frame
	static void setScorchFrame( Int frame );
	static void setLightsFrame( Int frame );	///< nine lasting light pulses around the view at that frame (client side)
	static void setFireFrame( Int frame );	///< five lasting fires (particle systems) around the view at that frame (client side)
	static void setFXLists( const char *lists );	///< up to six FX lists, separated by ';', for -testFX to play in place of its own
	static void setFXFrame( Int frame, Int every );	///< six of Zero Hour's explosion and hit effects (FX lists) around the view at that frame and every so many frames after (client side)
	static void setUnitsFrame( Int frame );	///< a few of the local player's vehicles and buildings around the view at that frame (changes the game: not with -testCRC)
	static void setBaseFrame( Int frame );	///< America's core base around the view at that frame, whole, damaged, being built and destroyed (changes the game: not with -testCRC)
	static void setSpawn( const char *spec );	///< "frame;Object,Object...;modes": objects of the local player's in a row before the view; modes move, fight (Zero Hour targets to shoot at), damage (through the damage states to death), ride (the others get into the first that takes them) (changes the game: not with -testCRC)
	static void setUI( const char *spec );	///< "frame:action[=arg];...": select, command=Button, click=slot, mouse=x,y, bar, money=amount (the command bar as a player uses it: not with -testCRC); press=Layout.wnd:Button (any window's button, a shell screen's too)
	static void setSide( const char *side );	///< -testSide FactionAmerica: the test map as a skirmish, the local player on that side (an easy AI on the second start), so the command bar works as in a game
	static const char *getSide();	///< or nullptr
	static void setRules( unsigned int rules );	///< -testRules 0x20000: the -testSide skirmish's match options (AbramGameRules' bits)
	static unsigned int getRules();
	static void setSeed( unsigned int seed );	///< Tiberium Project @feature -testSeed 7: the -testSide skirmish's random seed (0 by default), so runs of one setup can differ
	static unsigned int getSeed();
	static void setPlayers( Int players );	///< -testPlayers 10: the -testSide skirmish's players, the local one and easy AIs (2 by default)
	static Int getPlayers();
	static void setTeams( Int allies );	///< -testTeams 3: the -testSide skirmish's first 3 players one team, the rest another (0: no teams)
	static Int getTeams();
	static void setAILevel( Int level );	///< Tiberium Project @feature -testAI 2: the -testSide skirmish's AIs easy (0), medium (1) or hard (2)
	static Int getAILevel();
	/// Tiberium Project @feature (the test, 12.16) -testAISides A,B,...: the -testSide skirmish's computer players' sides, in
	/// turn (the local player's side without it); the N-th computer player's, or null
	static void setAISides( const char *sides );
	static const char *getAISide( Int n );
	static void setReveal( Bool reveal );	///< reveal the map to the local player at the start (changes the logic's state: not with -testCRC)
	static void setNoDraw( Bool noDraw );	///< -testNoDraw: the game is not drawn after its first frame (the logic only, as fast as it goes: AI test runs)
	static Bool isNoDraw();
	static void setCRCFrame( Int frame );
	static void setQuitFrame( Int frame );
	static void setLogOnly();	///< Tiberium Project: -testLog, the log alone in a game played by hand
	static void setRunId( const char *id );	///< Tiberium Project @feature (15.13) -testRunId ID: written as the run starts, reaches its game and ends, so a log is known to be this run's
	static void setLogFile( const char *path );	///< Tiberium Project @feature (15.13) -testLogFile PATH: the log written there, not to TiberiumTest.log in the user data folder
	/// Tiberium Project @feature (15.12) -testStateCRC FROM TO: at the start of each logic frame from FROM to TO, the CRC of each
	/// logic block of a save's data (as the save writes it), of the logic's random seeds, the draws of the frame before and the
	/// logic CRC (the network's)
	static void setStateCRC( Int from, Int to );
	/// Tiberium Project @feature (15.12) -testStateObjects FRAME: at the start of that logic frame, each object's save data CRC and
	/// each of its modules'
	static void setStateObjects( Int frame );
	/// Tiberium Project @feature (15.12) -testRandomTrace FROM TO: each logic random number drawn in those logic frames, where
	static void setRandomTrace( Int from, Int to );
	/// Tiberium Project @feature (15.12) -testStateDump FRAME FILE: at the start of that logic frame, the save data's logic blocks
	/// written to FILE value by value (each value's snapshots, the place in the code that wrote it, its size and bytes)
	static void setStateDump( Int frame, const char *file );
	/// Tiberium Project @feature (15.12) -testStateEvery N: -testStateCRC's save data blocks every N frames (its random numbers and
	/// logic CRCs every frame)
	static void setStateEvery( Int frames );
	static void noteLogicDraw( const char *file, Int line );	///< (RandomValue.cpp) a logic random number drawn
	static void setMenu( const char *layout );	///< a shell screen (a .wnd) pushed at frame 60, before a game

	/// True when any test option was given
	static Bool isActive();

	/// Once per engine update, after the client and the logic have run
	static void update();

	/// Once per engine update, after the client has drawn and before the logic runs (the fly step's tilt, as drawn)
	static void beforeLogic();
	static void afterLogic();	///< Tiberium Project @feature (the test) after each logic frame: its time, for "logictime"
	/// Tiberium Project @feature (the test) a point in the logic frame reached (GameLogic::update's stages), for "hitches"
	static void lap( Int stage );
	enum { LAP_SCRIPTS, LAP_TERRAIN, LAP_CRC, LAP_RECORDER, LAP_COMMANDS, LAP_OBJECTS, LAP_PATHS, LAP_AI, LAP_BUILD, LAP_PARTITION,
		LAP_DESTROY, LAP_STORES, LAP_VICTORY, LAP_ZONES, LAP_END, LAP_COUNT };
	static void afterDraw();	///< Tiberium Project (the test): straight after the client has drawn (the trace of what was drawn)
	static void noteDrawnTurret( const Drawable *draw, Real angle );	///< the main turret's angle as handed to its bone (the trace)

	/// A line in TiberiumTest.log (and on stderr)
	static void log( const char *format, ... );

	/// Tiberium Project @feature (the test, 4/12) "soundlog=1": each sound event asked for is logged, with where it plays
	/// (a sound found present in the data is not one heard: the voices', the EVA's, a hub's)
	static Bool logsSounds();
	static Bool logsShots();	///< Tiberium Project @feature (the test, 04.03) "shotlog=1": each weapon's shot logged with its logic frame (reads only)

	/// A step of the game's shutdown, in TiberiumCrash.log (test runs only). Written straight to the
	/// file, so it still works after the C runtime has started closing down.
	static void exitStage( const char *stage );
};

// Tiberium Project @feature Crash watch for test runs (Windows): from the first test frame on, any
// error exception (an access violation and the like, not C++ exceptions) is written to
// TiberiumCrash.log in the user data folder, with the module and offset it happened at and, on
// x64, the call stack as module+offset pairs (GeneralsXZH.pdb turns them into functions). With
// exitStage() marking the shutdown steps, a crash after the game's own crash handler is gone (it
// stops at the end of WinMain) still shows where it was.
