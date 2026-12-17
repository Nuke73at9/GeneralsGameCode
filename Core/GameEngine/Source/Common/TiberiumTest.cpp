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

// Tiberium Project @feature Renderer test options (see TiberiumTest.h).

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/FramePacer.h"	// Tiberium Project (the test: the frame phase)
#include "Common/TiberiumTest.h"
#include "GameClient/CommandXlat.h"	// Tiberium Project (the test, 14.01)
#include "GameClient/Eva.h"	// Tiberium Project (the test, 17.13) the announcer's messages

#include <chrono>
#if defined(__linux__) && defined(__GLIBC__)
#include <execinfo.h>	// Tiberium Project (the test: a crash's call stack)
#include <signal.h>
#include <unistd.h>
#endif
#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <map>
#include <set>
#include <vector>
#include <list>
#include <typeinfo>	// Tiberium Project (15.12, the test) the save dump's class names
#if defined(__GNUC__)
#include <cxxabi.h>
#endif
#if defined(__linux__)
#include <dlfcn.h>	// Tiberium Project (15.12, the test) the save dump's places, from the binary's start
#endif

#include "Common/GameEngine.h"
#include "Common/GlobalData.h"
#include "GameClient/KeyDefs.h"
#include "GameClient/MetaEvent.h"
#include "GameClient/ControlBar.h"
#include "Common/SpecialPower.h"
#include "GameClient/FXList.h"
#include "WWMath/matrix3d.h"
#include "WW3D2/ww3d.h"	// Tiberium Project (the test: the renderer's clock)
#include "GameClient/Display.h"
#include "GameClient/GameClient.h"
#include "GameClient/ParticleSys.h"
#include "GameClient/Shell.h"
#include "GameClient/View.h"
#include "GameLogic/AI.h"
#include "GameLogic/AIPathfind.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/TerrainLogic.h"
#include "Common/Player.h"
#include "GameLogic/SidesList.h"
#include "Common/Upgrade.h"
#include "Common/PlayerList.h"
#include "Common/PlayerTemplate.h"
#include "Common/version.h"	// Tiberium Project (15.13) the build id in the log
#include "Common/FileSystem.h"	// Tiberium Project (15.13) whether the map loaded is there
#include "Common/INIDiagnostics.h"	// Tiberium Project (06.20) the INI data's duplicates
#include "Common/RandomValue.h"	// Tiberium Project (15.12) the logic's random draws
#include "Common/XferCRC.h"	// Tiberium Project (15.12) the save data's CRCs
#if RTS_ZEROHOUR
#include "Common/GameState.h"	// Tiberium Project (15.12) the save's blocks
#include "GameLogic/Module/BehaviorModule.h"
#endif
#include "GameLogic/Module/SpecialPowerModule.h"
#include "GameLogic/PartitionManager.h"
#include "Common/Team.h"
#include "Common/ThingFactory.h"
#include "Common/ThingTemplate.h"
#include "GameLogic/Object.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/ExperienceTracker.h"
#include "GameLogic/Module/CreateModule.h"
#include "Common/BuildAssistant.h"
#include "GameLogic/Damage.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/PhysicsUpdate.h"
#include "GameLogic/Locomotor.h"
#include "GameLogic/Module/ProductionUpdate.h"
#include "GameLogic/Weapon.h"
#include "Common/DrawModule.h"
#include "GameClient/Drawable.h"
#include "GameClient/InGameUI.h"
#include "GameClient/Mouse.h"
#if RTS_ZEROHOUR
#include "Common/Science.h"
#include "Common/GameState.h"
#include "GameClient/AbramSpawnMenu.h"
#include "GameClient/AbramTeamMenu.h"
#include "GameClient/TiberiumMusic.h"
#include "GameClient/TiberiumMenu.h"
#include "GameClient/TiberiumSettings.h"
#include "GameClient/TiberiumSkirmish.h"
#include "GameClient/TiberiumSkin.h"
#include "GameClient/TiberiumHUD.h"
#include "GameClient/TiberiumSidebar.h"
#include "GameLogic/AbramCheats.h"
#if RTS_ZEROHOUR
#include "GameClient/TiberiumStartView.h"
#include "GameClient/TiberiumZoneView.h"
#include "GameClient/LargeGroupAudio.h"	// Tiberium Project (08.25)
#include "GameClient/TiberiumMinimap.h"
#include "Common/GameUtility.h"
#include "Common/Radar.h"
#include "GameLogic/TiberiumStart.h"
#include "GameLogic/TiberiumZones.h"
#if RTS_ZEROHOUR
#include "GameLogic/Module/TiberiumZoneNodeUpdate.h"
#include "GameLogic/Module/SquadUpdate.h"
#include "GameLogic/Module/SquadReinforceUpdate.h"
#include "GameLogic/Module/FindCoverBehavior.h"
#endif
#include "GameLogic/PolygonTrigger.h"
#endif
#include "GameLogic/Module/BaseConstructionUpdate.h"
#include "GameLogic/Module/ToggleAbilityUpdate.h"
#include "GameLogic/Module/SuppressionUpdate.h"
#include "GameLogic/Module/GrabSpecialAbilityUpdate.h"
#include "GameLogic/Module/MultiConnectionDamageUpdate.h"
#include "GameLogic/Module/LaserUpdate.h"
#include "GameLogic/Module/NotifyWhenAttackingBehavior.h"
#include "GameLogic/Module/StoredResourceUpdate.h"
#include "GameLogic/Module/BannerCarrierUpdate.h"
#include "GameLogic/Module/SupplyWarehouseDockUpdate.h"
#include "GameLogic/AttributeModifier.h"
#include "GameLogic/Module/SupplyTruckAIUpdate.h"
#include "GameLogic/Module/DockUpdate.h"
#endif
#include "GameClient/GameWindow.h"
#include "GameClient/Gadget.h"
#include "GameClient/GadgetStaticText.h"
#include "GameClient/GadgetPushButton.h"
#include "GameClient/GameWindowManager.h"
#include "GameNetwork/GameInfo.h"
#include "Common/MessageStream.h"
#include "Common/Money.h"
#include "Common/NameKeyGenerator.h"

namespace
{
	struct CameraStep
	{
		Int frame;
		Bool hasZoom, hasPitch, hasPosition, hasAngle;
		Bool byUser;	// Tiberium Project @feature (a seventh field "user": moved as the player's input moves it)
		Real zoom, pitchDegrees, x, y, angleDegrees;
	};

	Bool s_active = FALSE;
	Bool s_announced = FALSE;
	Bool s_inGameAnnounced = FALSE;	// Tiberium Project @feature (15.13) the run's game reached, said once
	std::string s_runId;			// Tiberium Project @feature (15.13) -testRunId
	std::string s_logPath;			// Tiberium Project @feature (15.13) -testLogFile
	std::string s_map;
	std::vector<CameraStep> s_cameras;
	Int s_shotInterval = 0;
	Int s_shotStart = 0;		// no screenshot before this frame (a tour's first view)
	Int s_scorchFrame = -1;
	Int s_lightsFrame = -1;
	Int s_fireFrame = -1;
	Int s_fxFrame = -1;
	Int s_fxEvery = 0;
	std::vector<std::string> s_fxLists;	// -testFXLists: the lists -testFX plays, in place of its own
	Int s_unitsFrame = -1;
	Int s_baseFrame = -1;
	// -testBase: the structure being built (its construction runs over BASE_BUILD_FRAMES) and the one
	// destroyed BASE_KILL_FRAMES in
	std::vector<ObjectID> s_baseBuilding;
	// -testSpawn: the objects to place (a row, or rows of six), what to do with them, and what was made
	Int s_spawnFrame = -1;
	std::vector<std::string> s_spawnNames;
	Bool s_spawnMove = FALSE, s_spawnFight = FALSE, s_spawnDamage = FALSE, s_spawnExplode = FALSE;
	Bool s_spawnRear = FALSE;		// "rear": the fight targets face away (their backs to the spawned objects)
	std::string s_spawnTarget = "ChinaTankBattleMaster";	// "target=Template": the fight targets ("A/B/C": for each, the first it can attack)
	Bool s_spawnBack = FALSE;		// "back": told to move to a spot close behind them (backing up)
	Bool s_spawnDrive = FALSE;		// "drive": the fight targets drive over the spawned objects (mines)
	Bool s_spawnRide = FALSE;		// "ride": the others get into the first spawned object that takes them (passengers)
	Bool s_spawnHarvest = FALSE;	// "harvest": harvesters go to work, as a supply center's new ones do
	Bool s_spawnMutual = FALSE;		// "mutual": the fight targets attack the spawned objects too
	Bool s_spawnFoeAI = FALSE;		// "foe=ai": the fight targets are the skirmish AI's (a real enemy), not the first other player's
	Bool s_spawnEachTarget = FALSE;	// Tiberium Project @feature (the test) "eachtarget": the k-th object gets the k-th kind of target= (A/B/C)
	Bool s_spawnNoFire = FALSE;		// Tiberium Project @feature (the test) "nofire": the fight targets stand there, nobody told to attack
	Real s_spawnTargetDistance = 160.0f;	// "dist=N": how far ahead the fight targets stand
	Real s_spawnSpacing = 70.0f;	// between the objects of a row ("space=N": structures need more)
	Int s_spawnBuildFrames = 0;		// "build=N": structures built up over N frames, then sold over N
	std::vector<ObjectID> s_spawned, s_spawnTargets;
	ObjectID s_baseVictim = INVALID_ID;
	Coord3D s_baseVictimPos;
	const Int BASE_BUILD_FRAMES = 600;
	const Int BASE_KILL_FRAMES = 300;
	// -testUI: steps on the command bar, the selection and the cursor, each at its frame
	// Tiberium Project @feature (15.13) state: 0 not reached, 1 run, 2 run and could not act (no window), 3 taken by no step
	struct UIStep { Int frame; std::string action, arg; Int state = 0; };
	std::vector<UIStep> s_uiSteps;
	Bool s_uiMouse = FALSE;
	Real s_uiMouseX = 0.5f, s_uiMouseY = 0.5f;
	std::string s_side;		// -testSide: the local player's side in a skirmish on the test map
	Bool s_reveal = FALSE;
	Bool s_revealed = FALSE;
	Int s_controlBarStage = -1;	// ControlBarStages, or -1: as it is
	Int s_tourSize = 0;			// a tour of the map: a grid of tourSize x tourSize stops
	Bool s_tourBuilt = FALSE;
	const Int TOUR_VIEW_FRAMES = 45;	// per view: the camera moves, a moment later the screenshot
	Bool s_controlBarSet = FALSE;
	Int s_crcFrame = -1;
	Bool s_crcLogged = FALSE;
	// Tiberium Project (15.12) the save data's CRCs, an object dump and the random draws, by logic frame
	Int s_stateFrom = -1, s_stateTo = -1;
	Int s_stateEvery = 1;	// (-testStateEvery) the save data's blocks every this many frames
#if RTS_ZEROHOUR
	Bool s_stateBlocksNow = FALSE;	// (15.12) the blocks at the next state line too: the frame a game is saved at
#endif
	Int s_stateLastFrame = -1;
	UnsignedInt s_stateLastDraws = 0;
	Int s_objectsFrame = -1;
	Bool s_objectsLogged = FALSE;
	Int s_traceFrom = -1, s_traceTo = -1;
	Int s_traceDrawFrame = -1;
	Int s_traceDrawIndex = 0;
	Int s_dumpFrame = -1;		// (-testStateDump) the frame whose save data is written out value by value, and where
	Bool s_dumpDone = FALSE;
	std::string s_dumpFile;
	Int s_quitFrame = -1;
	Bool s_quitIssued = FALSE;
	std::string s_menu;			// a shell screen to open before a game
	Bool s_menuPushed = FALSE;
	const Int MENU_FRAME = 60;
	Int s_frame = 0;
	// Tiberium Project @feature (the test) "watch=k": the k-th spawned object's every change of health, with the logic
	// frame, and its death (a duel's time to kill, 06.18)
	struct Watched { ObjectID id; Int k; Real health; Bool dead; };
	std::vector<Watched> s_watched;
	// Tiberium Project @bugfix In game the test's frames are steps of the logic, not drawn frames:
	// a fast machine draws two or more frames for each step (the logic runs at 30 a second), which
	// cut every spawn, status line and quit frame short there. Frame times stay per drawn frame.
	Int s_drawnFrame = 0;
	UnsignedInt s_lastLogicFrame = 0xFFFFFFFFu;
	Int s_lastShotFrame = -1000;
	std::chrono::steady_clock::time_point s_lastShotTime;
	std::chrono::steady_clock::time_point s_spanStart;	// frame timing: since the last screenshot (or the first frame)
	Int s_spanStartFrame = 0;
	Int s_spanStartDrawn = 0;
	Int s_shotCount = 0;
	FILE *s_log = nullptr;
	Bool s_logTried = FALSE;

	// A field like "0.45", or "-" / empty for "keep as it is"
	Bool parseField( const std::string &text, Real &value )
	{
		if ( text.empty() || text == "-" )
			return FALSE;
		char *end = nullptr;
		double v = strtod( text.c_str(), &end );
		if ( end == text.c_str() )
			return FALSE;
		value = (Real)v;
		return TRUE;
	}

	std::vector<std::string> split( const std::string &text, char separator )
	{
		std::vector<std::string> parts;
		std::string::size_type start = 0;
		for (;;)
		{
			std::string::size_type at = text.find( separator, start );
			parts.push_back( text.substr( start, at == std::string::npos ? std::string::npos : at - start ) );
			if ( at == std::string::npos )
				break;
			start = at + 1;
		}
		return parts;
	}

	void openLog()
	{
		if ( s_logTried || TheGlobalData == nullptr )
			return;
		s_logTried = TRUE;
		std::string path = TheGlobalData->getPath_UserData().str();
		path += "TiberiumTest.log";
		s_log = fopen( s_logPath.empty() ? path.c_str() : s_logPath.c_str(), "w" );
	}

	// Tiberium Project @feature Crash watch (see TiberiumTest.h). Plain Win32 calls only: it must
	// work while the process is exiting, after the C runtime has begun shutting down.
#ifdef _WIN32
	HANDLE s_crashFile = INVALID_HANDLE_VALUE;
	volatile LONG s_crashCount = 0;
	const LONG MAX_CRASH_REPORTS = 4;

	void rawWrite( const char *text )
	{
		if ( s_crashFile == INVALID_HANDLE_VALUE )
			return;
		DWORD written = 0;
		WriteFile( s_crashFile, text, (DWORD)strlen( text ), &written, nullptr );
	}

	// "module.dll+0x1234" for a code address
	void describeAddress( const void *address, char *out, size_t size )
	{
		HMODULE module = nullptr;
		char path[MAX_PATH] = "";
		if ( GetModuleHandleExA( GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
				(LPCSTR)address, &module ) && module != nullptr
			&& GetModuleFileNameA( module, path, MAX_PATH ) > 0 )
		{
			const char *name = strrchr( path, '\\' );
			snprintf( out, size, "%s+0x%llx", name != nullptr ? name + 1 : path,
				(unsigned long long)( (const char *)address - (const char *)module ) );
		}
		else
		{
			snprintf( out, size, "0x%llx (no module)", (unsigned long long)(uintptr_t)address );
		}
	}

#if defined(_M_X64) || defined(__x86_64__)
	// The call stack from the faulting instruction, unwound with the modules' own unwind tables
	void writeStack( const CONTEXT &faulting )
	{
		CONTEXT context = faulting;
		char line[400], where[MAX_PATH + 40];
		for ( int depth = 0; depth < 24 && context.Rip != 0; ++depth )
		{
			describeAddress( (const void *)context.Rip, where, sizeof(where) );
			snprintf( line, sizeof(line), "  %2d %s\r\n", depth, where );
			rawWrite( line );
			DWORD64 imageBase = 0;
			PRUNTIME_FUNCTION function = RtlLookupFunctionEntry( context.Rip, &imageBase, nullptr );
			if ( function == nullptr )
			{
				// a leaf function: the return address is on top of the stack
				MEMORY_BASIC_INFORMATION memory;
				if ( VirtualQuery( (LPCVOID)context.Rsp, &memory, sizeof(memory) ) == 0 || memory.State != MEM_COMMIT )
					break;
				context.Rip = *(const DWORD64 *)context.Rsp;
				context.Rsp += 8;
			}
			else
			{
				PVOID handlerData = nullptr;
				DWORD64 establisherFrame = 0;
				RtlVirtualUnwind( UNW_FLAG_NHANDLER, imageBase, context.Rip, function, &context, &handlerData,
					&establisherFrame, nullptr );
			}
		}
	}
#endif

	LONG WINAPI crashWatch( EXCEPTION_POINTERS *info )
	{
		const DWORD code = info->ExceptionRecord->ExceptionCode;
		if ( ( code & 0xF0000000u ) != 0xC0000000u )	// errors only: not C++ exceptions, debug output or thread names
			return EXCEPTION_CONTINUE_SEARCH;
		if ( InterlockedIncrement( &s_crashCount ) > MAX_CRASH_REPORTS )
			return EXCEPTION_CONTINUE_SEARCH;

		char line[600], where[MAX_PATH + 40];
		describeAddress( info->ExceptionRecord->ExceptionAddress, where, sizeof(where) );
		int length = snprintf( line, sizeof(line), "exception 0x%08lx at %s, thread %lu, frame %d",
			(unsigned long)code, where, (unsigned long)GetCurrentThreadId(), (int)s_frame );
		if ( code == EXCEPTION_ACCESS_VIOLATION && info->ExceptionRecord->NumberParameters >= 2 && length > 0 )
		{
			const ULONG_PTR kind = info->ExceptionRecord->ExceptionInformation[0];
			snprintf( line + length, sizeof(line) - length, ", %s 0x%llx",
				kind == 0 ? "reading" : ( kind == 1 ? "writing" : "executing" ),
				(unsigned long long)info->ExceptionRecord->ExceptionInformation[1] );
		}
		rawWrite( line );
		rawWrite( "\r\n" );
#if defined(_M_X64) || defined(__x86_64__)
		writeStack( *info->ContextRecord );
#endif
		return EXCEPTION_CONTINUE_SEARCH;
	}

	void atExitStage()
	{
		TiberiumTest::exitStage( "C runtime exit: static objects are being destroyed" );
	}
#endif

	void installCrashWatch()
	{
#ifdef _WIN32
		if ( s_crashFile != INVALID_HANDLE_VALUE || TheGlobalData == nullptr )
			return;
		std::string path = TheGlobalData->getPath_UserData().str();
		path += "TiberiumCrash.log";
		s_crashFile = CreateFileA( path.c_str(), GENERIC_WRITE, FILE_SHARE_READ, nullptr, CREATE_ALWAYS,
			FILE_ATTRIBUTE_NORMAL | FILE_FLAG_WRITE_THROUGH, nullptr );
		if ( s_crashFile == INVALID_HANDLE_VALUE )
			return;
		rawWrite( "crash watch: on for this test run (error exceptions, with their call stacks, and the shutdown steps)\r\n" );
		AddVectoredExceptionHandler( 1, crashWatch );
		atexit( atExitStage );
#endif
	}
}

//-------------------------------------------------------------------------------------------------
void TiberiumTest::log( const char *format, ... )
{
	char line[4096];	// Tiberium Project @tweak (11.27) the HUD's line with the control groups ran past 1024
	va_list args;
	va_start( args, format );
	vsnprintf( line, sizeof(line), format, args );
	va_end( args );
	openLog();
	if ( s_log != nullptr )
	{
		fprintf( s_log, "%s\n", line );
		fflush( s_log );
	}
	fprintf( stderr, "TIBTEST %s\n", line );
	fflush( stderr );
}

//-------------------------------------------------------------------------------------------------
void TiberiumTest::setMap( const char *path )
{
	if ( path == nullptr || path[0] == '\0' )
		return;
	s_map = path;
	s_active = TRUE;
}

//-------------------------------------------------------------------------------------------------
void TiberiumTest::setCameras( const char *spec )
{
	if ( spec == nullptr )
		return;
	std::vector<std::string> steps = split( spec, ';' );
	for ( size_t i = 0; i < steps.size(); ++i )
	{
		std::vector<std::string> f = split( steps[i], ',' );
		Real frame = 0.0f;
		if ( f.empty() || !parseField( f[0], frame ) )
			continue;
		CameraStep step;
		step.frame = (Int)frame;
		step.zoom = step.pitchDegrees = step.x = step.y = step.angleDegrees = 0.0f;
		step.hasZoom = f.size() > 1 && parseField( f[1], step.zoom );
		step.hasPitch = f.size() > 2 && parseField( f[2], step.pitchDegrees );
		step.hasPosition = f.size() > 4 && parseField( f[3], step.x ) && parseField( f[4], step.y );
		step.hasAngle = f.size() > 5 && parseField( f[5], step.angleDegrees );
		step.byUser = f.size() > 6 && f[6] == "user";
		s_cameras.push_back( step );
		s_active = TRUE;
	}
}

//-------------------------------------------------------------------------------------------------
void TiberiumTest::setControlBar( const char *stage )
{
	if ( stage == nullptr )
		return;
	if ( strcmp( stage, "default" ) == 0 ) s_controlBarStage = CONTROL_BAR_STAGE_DEFAULT;
	else if ( strcmp( stage, "low" ) == 0 ) s_controlBarStage = CONTROL_BAR_STAGE_LOW;
	else if ( strcmp( stage, "hidden" ) == 0 ) s_controlBarStage = CONTROL_BAR_STAGE_HIDDEN;
	else return;
	s_active = TRUE;
}

//-------------------------------------------------------------------------------------------------
void TiberiumTest::setTour( Int size )
{
	if ( size <= 0 )
		return;
	s_tourSize = size > 6 ? 6 : size;
	s_active = TRUE;
}

//-------------------------------------------------------------------------------------------------
void TiberiumTest::setShotInterval( Int frames ) { if ( frames > 0 ) { s_shotInterval = frames; s_active = TRUE; } }
void TiberiumTest::setShotStart( Int frame ) { if ( frame > 0 ) s_shotStart = frame; }
void TiberiumTest::setScorchFrame( Int frame ) { if ( frame >= 0 ) { s_scorchFrame = frame; s_active = TRUE; } }
void TiberiumTest::setLightsFrame( Int frame ) { if ( frame >= 0 ) { s_lightsFrame = frame; s_active = TRUE; } }
void TiberiumTest::setFireFrame( Int frame ) { if ( frame >= 0 ) { s_fireFrame = frame; s_active = TRUE; } }
void TiberiumTest::setFXFrame( Int frame, Int every ) { if ( frame >= 0 ) { s_fxFrame = frame; s_fxEvery = every > 0 ? every : 0; s_active = TRUE; } }
void TiberiumTest::setFXLists( const char *lists ) { if ( lists != nullptr ) s_fxLists = split( lists, ';' ); }
void TiberiumTest::setUnitsFrame( Int frame ) { if ( frame >= 0 ) { s_unitsFrame = frame; s_active = TRUE; } }
void TiberiumTest::setBaseFrame( Int frame ) { if ( frame >= 0 ) { s_baseFrame = frame; s_active = TRUE; } }
void TiberiumTest::setSpawn( const char *spec )
{
	if ( spec == nullptr )
		return;
	std::vector<std::string> parts = split( spec, ';' );
	if ( parts.size() < 2 )
		return;
	s_spawnFrame = atoi( parts[0].c_str() );
	s_spawnNames = split( parts[1].c_str(), ',' );
	if ( parts.size() > 2 )
	{
		s_spawnMove = parts[2].find( "move" ) != std::string::npos;
		s_spawnFight = parts[2].find( "fight" ) != std::string::npos;
		s_spawnDamage = parts[2].find( "damage" ) != std::string::npos;
		s_spawnExplode = parts[2].find( "explode" ) != std::string::npos;	// the killing blow blows them up (their exploded death)
		s_spawnRear = parts[2].find( "rear" ) != std::string::npos;
		const size_t tgt = parts[2].find( "target=" );
		if ( tgt != std::string::npos )
		{
			s_spawnTarget = parts[2].substr( tgt + 7 );
			const size_t end = s_spawnTarget.find( ' ' );
			if ( end != std::string::npos )
				s_spawnTarget = s_spawnTarget.substr( 0, end );
		}
		s_spawnBack = parts[2].find( "back" ) != std::string::npos;
		s_spawnDrive = parts[2].find( "drive" ) != std::string::npos;
		s_spawnRide = parts[2].find( "ride" ) != std::string::npos;
		s_spawnHarvest = parts[2].find( "harvest" ) != std::string::npos;
		s_spawnMutual = parts[2].find( "mutual" ) != std::string::npos;
		s_spawnFoeAI = parts[2].find( "foe=ai" ) != std::string::npos;
		s_spawnEachTarget = parts[2].find( "eachtarget" ) != std::string::npos;
		s_spawnNoFire = parts[2].find( "nofire" ) != std::string::npos;
		const size_t dist = parts[2].find( "dist=" );
		if ( dist != std::string::npos )
			s_spawnTargetDistance = (Real)atof( parts[2].c_str() + dist + 5 );
		const size_t build = parts[2].find( "build=" );
		if ( build != std::string::npos )
			s_spawnBuildFrames = atoi( parts[2].c_str() + build + 6 );
		const size_t space = parts[2].find( "space=" );
		if ( space != std::string::npos )
			s_spawnSpacing = (Real)atof( parts[2].c_str() + space + 6 );
	}
	if ( s_spawnFrame >= 0 && !s_spawnNames.empty() )
		s_active = TRUE;
}
// "frame:action[=arg];...": select[=index] (the spawned objects), command=Button (a targeted command,
// as from the bar), click=slot (a command bar button, from 1), mouse=x,y (the cursor, as fractions of
// the screen), bar (the buttons shown, to the log), money=amount (for the local player),
// build=Template[,dx,dy] (the selected dozer builds it at the view's centre), sell (the selection),
// power=Button[,dx,dy] (the selection uses a location power at dx,dy from the first spawned object),
// upgrade=Upgrade (the local player's, or each spawned object's), players (each player's money and
// objects, to the log)
void TiberiumTest::setUI( const char *spec )
{
	if ( spec == nullptr )
		return;
	for ( const std::string &part : split( spec, ';' ) )
	{
		const std::string::size_type colon = part.find( ':' );
		if ( colon == std::string::npos )
			continue;
		UIStep step;
		step.frame = atoi( part.substr( 0, colon ).c_str() );
		std::string rest = part.substr( colon + 1 );
		const std::string::size_type eq = rest.find( '=' );
		step.action = rest.substr( 0, eq );
		step.arg = eq == std::string::npos ? std::string() : rest.substr( eq + 1 );
		s_uiSteps.push_back( step );
	}
	if ( !s_uiSteps.empty() )
		s_active = TRUE;
}
void TiberiumTest::setSide( const char *side ) { if ( side != nullptr && *side != '\0' ) { s_side = side; s_active = TRUE; } }
const char *TiberiumTest::getSide() { return s_side.empty() ? nullptr : s_side.c_str(); }
static unsigned int s_rules = 0;
void TiberiumTest::setRules( unsigned int rules ) { s_rules = rules; }
unsigned int TiberiumTest::getRules() { return s_rules; }
static unsigned int s_seed = 0;
void TiberiumTest::setSeed( unsigned int seed ) { s_seed = seed; }
unsigned int TiberiumTest::getSeed() { return s_seed; }
static Int s_players = 2;
void TiberiumTest::setPlayers( Int players ) { if ( players >= 2 ) s_players = players; }
Int TiberiumTest::getPlayers() { return s_players; }
static Int s_teams = 0;
void TiberiumTest::setTeams( Int allies ) { if ( allies >= 0 ) s_teams = allies; }
Int TiberiumTest::getTeams() { return s_teams; }
static Int s_aiLevel = 0;
void TiberiumTest::setAILevel( Int level ) { if ( level >= 0 && level <= 2 ) s_aiLevel = level; }
Int TiberiumTest::getAILevel() { return s_aiLevel; }
static std::vector<std::string> s_aiSides;
void TiberiumTest::setAISides( const char *sides )
{
	s_aiSides.clear();
	for ( const char *p = sides; p != nullptr && *p != '\0'; )
	{
		const char *comma = strchr( p, ',' );
		const std::string one = comma != nullptr ? std::string( p, comma - p ) : std::string( p );
		if ( !one.empty() )
			s_aiSides.push_back( one );
		p = comma != nullptr ? comma + 1 : nullptr;
	}
}
const char *TiberiumTest::getAISide( Int n ) { return s_aiSides.empty() || n < 0 ? nullptr : s_aiSides[ n % s_aiSides.size() ].c_str(); }
void TiberiumTest::setReveal( Bool reveal ) { s_reveal = reveal; if ( reveal ) s_active = TRUE; }
static Bool s_noDraw = FALSE;
void TiberiumTest::setNoDraw( Bool noDraw ) { s_noDraw = noDraw; if ( noDraw ) s_active = TRUE; }
Bool TiberiumTest::isNoDraw() { return s_noDraw; }
void TiberiumTest::setCRCFrame( Int frame ) { if ( frame >= 0 ) { s_crcFrame = frame; s_active = TRUE; } }
void TiberiumTest::setStateCRC( Int from, Int to ) { if ( from >= 0 && to >= from ) { s_stateFrom = from; s_stateTo = to; s_active = TRUE; } }
void TiberiumTest::setStateObjects( Int frame ) { if ( frame >= 0 ) { s_objectsFrame = frame; s_active = TRUE; } }
void TiberiumTest::setRandomTrace( Int from, Int to ) { if ( from >= 0 && to >= from ) { s_traceFrom = from; s_traceTo = to; s_active = TRUE; } }
void TiberiumTest::setStateEvery( Int frames ) { if ( frames >= 1 ) s_stateEvery = frames; }
void TiberiumTest::setStateDump( Int frame, const char *file ) { if ( frame >= 0 && file != nullptr && *file != 0 ) { s_dumpFrame = frame; s_dumpFile = file; s_active = TRUE; } }
void TiberiumTest::setQuitFrame( Int frame ) { if ( frame > 0 ) { s_quitFrame = frame; s_active = TRUE; } }
void TiberiumTest::setLogOnly() { s_active = TRUE; }
void TiberiumTest::setRunId( const char *id ) { s_runId = id != nullptr ? id : ""; }
void TiberiumTest::setLogFile( const char *path ) { s_logPath = path != nullptr ? path : ""; }
void TiberiumTest::setMenu( const char *layout ) { if ( layout != nullptr && *layout != '\0' ) { s_menu = layout; s_active = TRUE; } }
Bool TiberiumTest::isActive() { return s_active; }

//-------------------------------------------------------------------------------------------------
namespace { Bool s_logSounds = FALSE; }
Bool TiberiumTest::logsSounds() { return s_active && s_logSounds; }
namespace { Bool s_logShots = FALSE; }
Bool TiberiumTest::logsShots() { return s_active && s_logShots; }

//-------------------------------------------------------------------------------------------------
void TiberiumTest::exitStage( const char *stage )
{
	if ( !s_active || stage == nullptr )
		return;
#ifdef _WIN32
	rawWrite( "exit: " );
	rawWrite( stage );
	rawWrite( "\r\n" );
#else
	fprintf( stderr, "TIBTEST exit: %s\n", stage );
	fflush( stderr );
#endif
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (the test) the fly step's watched templates (upper case) and each object's tilt as
// last drawn (pitch, roll and yaw off its heading, in degrees): read before the logic runs, as the logic sets a
// moving object's model back to its own position and heading until it is drawn again
static std::set<std::string> s_flyTemplates;
static std::map<UnsignedInt, Coord3D> s_drawnTilt;

#if RTS_ZEROHOUR
//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (11.32, the test) the windows shown with text of their own: how many, how many with the menu
	text scale, any whose text does not fit its room in its font, any off the screen */
static void auditWindows( GameWindow *window, Int sw, Int sh, Int *texts, Int *scaled, Int *notFitting, Int *off, std::string *found )
{
	for( ; window != nullptr; window = window->winGetNext() )
	{
		if( window->winIsHidden() )
			continue;
		const Bool hasText = window->winGetTextLength() > 0 || ( BitIsSet( window->winGetStyle(), GWS_STATIC_TEXT )
			&& window->winGetUserData() != nullptr && GadgetStaticTextGetText( window ).getLength() > 0 );
		if( hasText )
		{
			++*texts;
			if( window->winGetTextScale() > 1.0f )
				++*scaled;
			if( !window->winTextFits() )
			{
				++*notFitting;
				if( *notFitting <= 12 )
					*found += std::string( " '" ) + window->winGetInstanceData()->m_decoratedNameString.str() + "' not fitting;";
			}
			Int x = 0, y = 0, w = 0, h = 0;
			window->winGetScreenPosition( &x, &y );
			window->winGetSize( &w, &h );
			if( x < 0 || y < 0 || x + w > sw || y + h > sh )
			{
				++*off;
				if( *off <= 12 )
					*found += std::string( " '" ) + window->winGetInstanceData()->m_decoratedNameString.str() + "' off the screen;";
			}
		}
		auditWindows( window->winGetChild(), sw, sh, texts, scaled, notFitting, off, found );
	}
}
#endif

static std::string upperName( const char *name )
{
	std::string out( name != nullptr ? name : "" );
	for ( size_t i = 0; i < out.size(); ++i )
		out[i] = (char)toupper( (unsigned char)out[i] );
	return out;
}

static Bool drawnTilt( const Object *obj, Coord3D &tilt )
{
	const Drawable *look = obj->getDrawable();
	if ( look == nullptr )
		return FALSE;
	for ( const DrawModule *const *dm = look->getDrawModules(); *dm != nullptr; ++dm )
	{
		const ObjectDrawInterface *di = (*dm)->getObjectDrawInterface();
		Coord3D at;
		Real radius;
		Matrix3D mtx;
		if ( di == nullptr || !di->clientOnly_getRenderObjInfo( &at, &radius, &mtx ) )
			continue;
		const Vector3 fwd = mtx.Get_X_Vector();
		const Vector3 side = mtx.Get_Y_Vector();
		Real yaw = WWMath::Atan2( fwd.Y, fwd.X ) - obj->getOrientation();
		while ( yaw > PI ) yaw -= 2.0f * PI;
		while ( yaw < -PI ) yaw += 2.0f * PI;
		tilt.x = WWMath::Asin( WWMath::Clamp( fwd.Z, -1.0f, 1.0f ) ) * 180.0f / PI;
		tilt.y = WWMath::Asin( WWMath::Clamp( side.Z, -1.0f, 1.0f ) ) * 180.0f / PI;
		tilt.z = yaw * 180.0f / PI;
		return TRUE;
	}
	return FALSE;
}

// Tiberium Project @feature (the test) an object the test makes, made as within a logic frame (the test runs between
// them): every object of a real game is made within one, and its model's bones and turrets are validated only then
// (W3DModelDraw), so one made otherwise would stand with its turret still until its first shot
static Object *makeAsInLogicFrame( const ThingTemplate *tmpl, Team *team )
{
#if RTS_ZEROHOUR
	const Bool was = TheGameLogic->isInGameLogicUpdate();
	TheGameLogic->friend_setInGameLogicUpdate( TRUE );
	Object *obj = TheThingFactory->newObject( tmpl, team );
	TheGameLogic->friend_setInGameLogicUpdate( was );
	return obj;
#else
	return TheThingFactory->newObject( tmpl, team );
#endif
}

// Tiberium Project @feature (the test) "trace=Template,N[,turret]": for the next N updates, where each object of the kind is by
// the logic and where it was last drawn, with the frame pacer's phase and the wall clock (motion drawn between logic
// frames); "pace": the logic frames and updates a second since the last "pace" (the game's pace against the draw rate)
static std::string s_traceTemplate;
static std::string s_traceBone;
static std::map<UnsignedInt, Real> s_traceTurret;	// drawable id: the main turret's angle as last handed to its bone
static Int s_traceLeft = 0;
static std::chrono::steady_clock::time_point s_traceStart;
static std::chrono::steady_clock::time_point s_paceTime;
static UnsignedInt s_paceLogicFrame = 0;
static Int s_paceDrawn = -1;
static UnsignedInt s_paceRenderClock = 0;

static void traceDrawn( Int update )
{
	const double ms = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - s_traceStart ).count();
	for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
	{
		if ( obj->getTemplate()->getName().compareNoCase( s_traceTemplate.c_str() ) != 0 )
			continue;
		const Drawable *look = obj->getDrawable();
		Coord3D at;
		Real radius;
		Matrix3D mtx;
		Bool drawn = FALSE;
		const ObjectDrawInterface *model = nullptr;
		for ( const DrawModule *const *dm = look != nullptr ? look->getDrawModules() : nullptr; dm != nullptr && *dm != nullptr && !drawn; ++dm )
		{
			const ObjectDrawInterface *di = (*dm)->getObjectDrawInterface();
			drawn = di != nullptr && di->clientOnly_getRenderObjInfo( &at, &radius, &mtx );
			if ( drawn )
				model = di;
		}
		const Vector3 place = mtx.Get_Translation();
		const Vector3 fwd = mtx.Get_X_Vector();
		// (with "turret" for a third word: the main turret's angle by the logic and as handed to its bone, and where the
		// health bar is anchored on screen, by the logic's place and as drawn)
		char more[ 192 ] = "";
		const Real phase = TheFramePacer != nullptr ? TheFramePacer->getLogicFramePhase() : 0.0f;
		if ( drawn && s_traceBone == "trail" && TheParticleSystemManager != nullptr )
		{
			// ("trail": the particles of the systems tied to it that are drawn, and how far the foremost of them is
			// ahead of where it is drawn, along its way; a trail must not lead what leaves it)
			Vector3 way( obj->getPosition()->x - place.X, obj->getPosition()->y - place.Y, obj->getPosition()->z - place.Z );
			if ( way.Length2() < 0.0001f )
				way = fwd;
			way.Normalize();
			Int shown = 0, held = 0;
			Real lead = -100000.0f;
			ParticleSystemManager::ParticleSystemList &systems = TheParticleSystemManager->getAllParticleSystems();
			for ( ParticleSystemManager::ParticleSystemListIt it = systems.begin(); it != systems.end(); ++it )
			{
				ParticleSystem *sys = *it;
				if ( sys == nullptr || ( sys->getAttachedObject() != obj->getID() && ( look == nullptr || sys->getAttachedDrawable() != look->getID() ) ) )
					continue;
				for ( Particle *p = sys->getFirstParticle(); p != nullptr; p = p->m_systemNext )
				{
					if ( p->isAheadOfDrawnEmitter( phase ) )
					{
						++held;
						continue;
					}
					++shown;
					const Coord3D *at = p->getPosition();
					lead = std::max( lead, ( at->x - place.X ) * way.X + ( at->y - place.Y ) * way.Y + ( at->z - place.Z ) * way.Z );
				}
			}
			snprintf( more, sizeof( more ), "; trail %d particles drawn (%d held back), the foremost %.2f ahead of where it is drawn",
				(int)shown, (int)held, shown > 0 ? lead : 0.0f );
		}
#if RTS_ZEROHOUR
		else if ( drawn && s_traceBone == "beam" && TheGameClient != nullptr )
		{
			// ("beam": the end of the laser nearest to it, from where it is drawn and from the logic's place)
			static const NameKeyType key_LaserUpdate = NAMEKEY( "LaserUpdate" );
			Real nearest = -1.0f, nearestLogic = 0.0f;
			for ( Drawable *beam = TheGameClient->firstDrawable(); beam != nullptr; beam = beam->getNextDrawable() )
			{
				LaserUpdate *laser = (LaserUpdate *)beam->findClientUpdateModule( key_LaserUpdate );
				if ( laser == nullptr )
					continue;
				const Coord3D *ends[ 2 ] = { laser->getStartPos(), laser->getEndPos() };
				for ( Int e = 0; e < 2; ++e )
				{
					const Real dist = WWMath::Sqrt( sqr( ends[ e ]->x - place.X ) + sqr( ends[ e ]->y - place.Y ) );
					if ( nearest < 0.0f || dist < nearest )
					{
						nearest = dist;
						nearestLogic = WWMath::Sqrt( sqr( ends[ e ]->x - obj->getPosition()->x ) + sqr( ends[ e ]->y - obj->getPosition()->y ) );
					}
				}
			}
			if ( nearest >= 0.0f )
				snprintf( more, sizeof( more ), "; beam end %.2f from where it is drawn, %.2f from the logic's place", nearest, nearestLogic );
			else
				snprintf( more, sizeof( more ), "; no beam" );
		}
#endif
		else if ( drawn && s_traceBone == "camera" && TheTacticalView != nullptr )
		{
			// ("camera": where the view looks and where the unit, as drawn, is on screen; steady when it is followed well)
			Coord3D at;
			at.set( place.X, place.Y, place.Z );
			ICoord2D onScreen = { 0, 0 };
			TheTacticalView->worldToScreen( &at, &onScreen );
			const Coord3D &view = TheTacticalView->getPosition();
			snprintf( more, sizeof( more ), "; view at %.3f %.3f, the unit drawn at screen %d %d", view.x, view.y, (int)onScreen.x, (int)onScreen.y );
		}
		else if ( drawn && model != nullptr && s_traceBone == "turret" )
		{
			Real turretAngle = 0.0f;
			const AIUpdateInterface *ai = obj->getAIUpdateInterface();
			if ( ai != nullptr )
				ai->getTurretRotAndPitch( TURRET_MAIN, &turretAngle, nullptr );
			const std::map<UnsignedInt, Real>::const_iterator turned = s_traceTurret.find( (UnsignedInt)look->getID() );
			const Bool found = turned != s_traceTurret.end();
			Coord3D box;
			obj->getHealthBoxPosition( box );
			ICoord2D byLogic = { 0, 0 }, asDrawn = { 0, 0 };
			if ( TheTacticalView != nullptr )
				TheTacticalView->worldToScreen( &box, &byLogic );
#if RTS_ZEROHOUR
			look->drawnWorldToScreen( &box, &asDrawn );
#else
			asDrawn = byLogic;
#endif
			snprintf( more, sizeof( more ), "; turret logic %.2f, %s %.2f; bar x %d (the logic's %d)",
				turretAngle * 180.0f / PI, found ? "drawn" : "not drawn", found ? turned->second * 180.0f / PI : 0.0f,
				(int)asDrawn.x, (int)byLogic.x );
		}
		TiberiumTest::log( "trace: update %d, logic frame %u, phase %.3f, %.1f ms: %s #%u logic %.3f %.3f facing %.2f, drawn %.3f %.3f facing %.2f%s%s",
			(int)update, (unsigned)TheGameLogic->getFrame(), phase, ms,
			obj->getTemplate()->getName().str(), (unsigned)obj->getID(), obj->getPosition()->x, obj->getPosition()->y,
			obj->getOrientation() * 180.0f / PI, drawn ? place.X : 0.0f, drawn ? place.Y : 0.0f,
			drawn ? WWMath::Atan2( fwd.Y, fwd.X ) * 180.0f / PI : 0.0f, drawn ? "" : " (not drawn)", more );
	}
}

// Tiberium Project @feature (the test) the model draw tells the angle it turns the main turret's bone to (the logic's,
// or between two logic frames'), while a trace runs
void TiberiumTest::noteDrawnTurret( const Drawable *draw, Real angle )
{
	if ( s_traceLeft <= 0 || draw == nullptr )
		return;
	s_traceTurret[ (UnsignedInt)draw->getID() ] = angle;
}

// Tiberium Project @feature (the test) straight after the client has drawn, before any logic frame of this update: the
// trace reads what was drawn (the logic sets a moved object's model to its new place as it runs)
void TiberiumTest::afterDraw()
{
	if ( !s_active || s_traceLeft <= 0 || TheGameLogic == nullptr || !TheGameLogic->isInGame() )
		return;
	--s_traceLeft;
	traceDrawn( s_drawnFrame + 1 );
}

// Tiberium Project @feature (the test) the logic's CRC at the frame asked for, read only. Looked for after every update
// and before every logic frame: with several logic frames run in one update (real-time logic) it is still taken at that
// very frame, so two runs paced differently are compared at the same one.
static void logCRCWhenDue()
{
	if ( s_crcFrame < 0 || s_crcLogged || TheGameLogic == nullptr || !TheGameLogic->isInGame() )
		return;
	if ( (Int)TheGameLogic->getFrame() < s_crcFrame )
		return;
	s_crcLogged = TRUE;
	const UnsignedInt crc = TheGameLogic->getCRC( CRC_RECALC );
	TiberiumTest::log( "logic frame %u: CRC %08X", (unsigned)TheGameLogic->getFrame(), (unsigned)crc );
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (15.12, the test) a save's data CRC'd: what a snapshot writes to a save (its xfer), not its
// network CRC, so two games' states compare as their saves would
class XferSaveCRC : public XferCRC
{
public:
	XferSaveCRC() { m_xferMode = XFER_SAVE; }
	virtual void open( AsciiString identifier ) override { XferCRC::open( identifier ); m_xferMode = XFER_SAVE; }
	virtual void xferSnapshot( Snapshot *snapshot ) override { if ( snapshot != nullptr ) snapshot->xfer( this ); }
};

static UnsignedInt saveCRCOf( Snapshot *snapshot )
{
	XferSaveCRC xfer;
	xfer.open( "TiberiumTestState" );
	xfer.xferSnapshot( snapshot );
	const UnsignedInt crc = xfer.getCRC();
	xfer.close();
	return crc;
}

#if RTS_ZEROHOUR
// Tiberium Project @feature (15.12, the test) the commands waiting in the command list, each with its player and arguments
static std::string waitingCommands()
{
	std::string text;
	Int n = 0;
	for ( GameMessage *msg = TheCommandList != nullptr ? TheCommandList->getFirstMessage() : nullptr; msg != nullptr; msg = msg->next() )
	{
		char part[96];
		snprintf( part, sizeof( part ), "%s %s p%d", n++ > 0 ? ";" : "", msg->getCommandAsString(), (int)msg->getPlayerIndex() );
		text += part;
		for ( Int a = 0; a < (Int)msg->getArgumentCount(); ++a )
		{
			const GameMessageArgumentType *arg = msg->getArgument( a );
			switch ( msg->getArgumentDataType( a ) )
			{
				case ARGUMENTDATATYPE_INTEGER: snprintf( part, sizeof( part ), " %d", (int)arg->integer ); break;
				case ARGUMENTDATATYPE_REAL: snprintf( part, sizeof( part ), " %.3f", arg->real ); break;
				case ARGUMENTDATATYPE_BOOLEAN: snprintf( part, sizeof( part ), " %s", arg->boolean ? "yes" : "no" ); break;
				case ARGUMENTDATATYPE_OBJECTID: snprintf( part, sizeof( part ), " object %d", (int)arg->objectID ); break;
				case ARGUMENTDATATYPE_DRAWABLEID: snprintf( part, sizeof( part ), " drawable %d", (int)arg->drawableID ); break;
				case ARGUMENTDATATYPE_TEAMID: snprintf( part, sizeof( part ), " team %u", (unsigned)arg->teamID ); break;
				case ARGUMENTDATATYPE_LOCATION:
					snprintf( part, sizeof( part ), " (%.3f %.3f %.3f)", arg->location.x, arg->location.y, arg->location.z );
					break;
				case ARGUMENTDATATYPE_PIXEL: snprintf( part, sizeof( part ), " pixel %d,%d", (int)arg->pixel.x, (int)arg->pixel.y ); break;
				case ARGUMENTDATATYPE_PIXELREGION:
					snprintf( part, sizeof( part ), " region %d,%d to %d,%d", (int)arg->pixelRegion.lo.x, (int)arg->pixelRegion.lo.y,
						(int)arg->pixelRegion.hi.x, (int)arg->pixelRegion.hi.y );
					break;
				case ARGUMENTDATATYPE_TIMESTAMP: snprintf( part, sizeof( part ), " at %u", (unsigned)arg->timestamp ); break;
				case ARGUMENTDATATYPE_WIDECHAR: snprintf( part, sizeof( part ), " char %u", (unsigned)arg->wChar ); break;
				default: snprintf( part, sizeof( part ), " ?" ); break;
			}
			text += part;
		}
	}
	char head[32];
	snprintf( head, sizeof( head ), "%d waiting", (int)n );
	return std::string( head ) + ( n > 0 ? ":" : "" ) + text;
}
#endif

#if RTS_ZEROHOUR
// the place in the code that called (the binary's own return address: addr2line names its file and line)
#if defined(__GNUC__)
#define TIB_DUMP_CALLER() __builtin_return_address( 0 )
#else
#define TIB_DUMP_CALLER() nullptr
#endif

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (15.12, the test) a save's data written out value by value (-testStateDump): each value with
// the snapshots it lies in (an object by its id and kind, a module by its tag) and the place in the code that wrote it
// (its offset in the binary, for addr2line), so two games' saves are told apart field by field
class XferSaveDump : public XferSaveCRC
{
public:
	XferSaveDump( FILE *out, const char *root ) : m_out( out ), m_path( root ), m_site( nullptr ), m_depth( 0 ) {}

	virtual void xferSnapshot( Snapshot *snapshot ) override
	{
		if ( snapshot == nullptr )
			return;
		const size_t mark = m_path.size();
		m_path += '/';
		m_path += nameOf( snapshot );
		XferSaveCRC::xferSnapshot( snapshot );	// (the snapshot's own xfer, as a save writes it)
		m_path.resize( mark );
	}

	// each kind of value: the outermost call names the place (they call one another, and the data last)
#define TIB_DUMP_SITE( method, type ) \
	virtual void method( type *data ) override { Site site( this, TIB_DUMP_CALLER() ); Xfer::method( data ); }
	TIB_DUMP_SITE( xferByte, Byte )
	TIB_DUMP_SITE( xferUnsignedByte, UnsignedByte )
	TIB_DUMP_SITE( xferBool, Bool )
	TIB_DUMP_SITE( xferInt, Int )
	TIB_DUMP_SITE( xferInt64, Int64 )
	TIB_DUMP_SITE( xferUnsignedInt, UnsignedInt )
	TIB_DUMP_SITE( xferShort, Short )
	TIB_DUMP_SITE( xferUnsignedShort, UnsignedShort )
	TIB_DUMP_SITE( xferReal, Real )
	TIB_DUMP_SITE( xferDouble, double )
	TIB_DUMP_SITE( xferAsciiString, AsciiString )
	TIB_DUMP_SITE( xferUnicodeString, UnicodeString )
	TIB_DUMP_SITE( xferCoord3D, Coord3D )
	TIB_DUMP_SITE( xferICoord3D, ICoord3D )
	TIB_DUMP_SITE( xferRegion3D, Region3D )
	TIB_DUMP_SITE( xferIRegion3D, IRegion3D )
	TIB_DUMP_SITE( xferCoord2D, Coord2D )
	TIB_DUMP_SITE( xferICoord2D, ICoord2D )
	TIB_DUMP_SITE( xferRegion2D, Region2D )
	TIB_DUMP_SITE( xferIRegion2D, IRegion2D )
	TIB_DUMP_SITE( xferRealRange, RealRange )
	TIB_DUMP_SITE( xferColor, Color )
	TIB_DUMP_SITE( xferRGBColor, RGBColor )
	TIB_DUMP_SITE( xferRGBAColorReal, RGBAColorReal )
	TIB_DUMP_SITE( xferRGBAColorInt, RGBAColorInt )
	TIB_DUMP_SITE( xferObjectID, ObjectID )
	TIB_DUMP_SITE( xferDrawableID, DrawableID )
	TIB_DUMP_SITE( xferSTLObjectIDVector, std::vector< ObjectID > )
	TIB_DUMP_SITE( xferSTLObjectIDList, std::list< ObjectID > )
	TIB_DUMP_SITE( xferSTLIntList, std::list< Int > )
	TIB_DUMP_SITE( xferScienceType, ScienceType )
	TIB_DUMP_SITE( xferScienceVec, ScienceVec )
	TIB_DUMP_SITE( xferKindOf, KindOfType )
	TIB_DUMP_SITE( xferUpgradeMask, UpgradeMaskType )
	TIB_DUMP_SITE( xferMatrix3D, Matrix3D )
	TIB_DUMP_SITE( xferMapName, AsciiString )
#undef TIB_DUMP_SITE
	virtual void xferVersion( XferVersion *data, XferVersion current ) override { Site site( this, TIB_DUMP_CALLER() ); Xfer::xferVersion( data, current ); }
	virtual void xferUser( void *data, Int size ) override { Site site( this, TIB_DUMP_CALLER() ); Xfer::xferUser( data, size ); }

protected:
	virtual void xferImplementation( void *data, Int dataSize ) override
	{
		XferSaveCRC::xferImplementation( data, dataSize );
		char value[2 * 160 + 1];
		const unsigned char *bytes = (const unsigned char *)data;
		if ( bytes == nullptr || dataSize <= 0 )
			snprintf( value, sizeof( value ), "-" );
		else if ( dataSize <= 160 )	// (a shroud cell's 32 players, 128 bytes, in full)
		{
			for ( Int i = 0; i < dataSize; ++i )
				snprintf( value + 2 * i, sizeof( value ) - 2 * i, "%02X", (unsigned)bytes[i] );
		}
		else
		{
			UnsignedInt hash = 2166136261u;	// (FNV-1a: a long value told apart by its hash)
			for ( Int i = 0; i < dataSize; ++i )
				hash = ( hash ^ bytes[i] ) * 16777619u;
			snprintf( value, sizeof( value ), "hash %08X", (unsigned)hash );
		}
		fprintf( m_out, "%s\t%s\t%d\t%s\n", m_path.c_str(), siteText().c_str(), (int)dataSize, value );
	}

private:
	struct Site
	{
		Site( XferSaveDump *x, void *caller ) : m_x( x ) { if ( m_x->m_depth++ == 0 ) m_x->m_site = caller; }
		~Site() { if ( --m_x->m_depth == 0 ) m_x->m_site = nullptr; }
		XferSaveDump *m_x;
	};

	std::string siteText() const
	{
		if ( m_site == nullptr )
			return "-";
		uintptr_t base = 0;
#if defined(__linux__)
		static uintptr_t s_base = 0;
		if ( s_base == 0 )
		{
			Dl_info info;
			if ( dladdr( (void *)&saveCRCOf, &info ) != 0 )
				s_base = (uintptr_t)info.dli_fbase;
		}
		base = s_base;
#endif
		char text[32];
		snprintf( text, sizeof( text ), "%llx", (unsigned long long)( (uintptr_t)m_site - base ) );
		return text;
	}

	static std::string nameOf( Snapshot *snapshot )
	{
		static std::map< std::string, std::string > s_names;	// (a class's name made readable once)
		const char *raw = typeid( *snapshot ).name();
		std::map< std::string, std::string >::iterator it = s_names.find( raw );
		if ( it == s_names.end() )
		{
			std::string nice = raw;
#if defined(__GNUC__)
			int status = 0;
			char *demangled = abi::__cxa_demangle( raw, nullptr, nullptr, &status );
			if ( demangled != nullptr )
			{
				nice = demangled;
				free( demangled );
			}
#endif
			it = s_names.insert( std::make_pair( std::string( raw ), nice ) ).first;
		}
		std::string name = it->second;
		char part[160];
		if ( Object *obj = dynamic_cast< Object * >( snapshot ) )
		{
			snprintf( part, sizeof( part ), "#%u:%s", (unsigned)obj->getID(), obj->getTemplate()->getName().str() );
			name += part;
		}
		else if ( Module *module = dynamic_cast< Module * >( snapshot ) )
		{
			snprintf( part, sizeof( part ), ":%s", TheNameKeyGenerator->keyToName( module->getModuleTagNameKey() ).str() );
			name += part;
		}
		else if ( Player *player = dynamic_cast< Player * >( snapshot ) )
		{
			snprintf( part, sizeof( part ), "#%d", (int)player->getPlayerIndex() );
			name += part;
		}
		else if ( Team *team = dynamic_cast< Team * >( snapshot ) )
		{
			snprintf( part, sizeof( part ), "#%u:%s", (unsigned)team->getID(), team->getName().str() );
			name += part;
		}
		return name;
	}

	FILE *m_out;
	std::string m_path;
	void *m_site;
	Int m_depth;
};
#endif

// a file's name without its folders (the draws' places: __FILE__)
static const char *baseName( const char *path )
{
	const char *name = path != nullptr ? path : "?";
	for ( const char *c = name; *c != 0; ++c )
		if ( *c == '/' || *c == '\\' )
			name = c + 1;
	return name;
}

void TiberiumTest::noteLogicDraw( const char *file, Int line )
{
	if ( s_traceFrom < 0 || TheGameLogic == nullptr || !TheGameLogic->isInGame() )
		return;
	const Int frame = (Int)TheGameLogic->getFrame();
	if ( frame < s_traceFrom || frame > s_traceTo )
		return;
	if ( frame != s_traceDrawFrame )
	{
		s_traceDrawFrame = frame;
		s_traceDrawIndex = 0;
	}
	log( "logic frame %d: draw %d at %s:%d", frame, s_traceDrawIndex++, baseName( file ), (int)line );
}

#if RTS_ZEROHOUR
// Tiberium Project @feature (15.12, the test) a save's logic blocks: the network CRC's own (the deep CRC's), then the save's
// other blocks the logic keeps (the map's terrain, the match's cheats, C&C4's start, the radar's objects and events, the resume
// block: the random numbers, the next object id, the updates' order)
static void logicBlocks( std::vector< std::pair< AsciiString, Snapshot * > > &blocks )
{
	TheGameState->getSnapshotBlocks( SNAPSHOT_DEEPCRC_LOGICONLY, blocks );
	std::vector< std::pair< AsciiString, Snapshot * > > all;
	TheGameState->getSnapshotBlocks( SNAPSHOT_SAVELOAD, all );
	static const char *const MORE[] = { "CHUNK_TerrainLogic", "CHUNK_AbramCheats", "CHUNK_TiberiumStart", "CHUNK_Radar",
		"CHUNK_TiberiumResume" };
	for ( size_t i = 0; i < all.size(); ++i )
		for ( size_t k = 0; k < ARRAY_SIZE( MORE ); ++k )
			if ( all[i].first.compareNoCase( MORE[k] ) == 0 )
				blocks.push_back( all[i] );
}
#endif

// Tiberium Project @feature (15.12, the test) at the start of a logic frame (before its update): each logic block of a save's
// data CRC'd as the save writes it, the logic's random seeds and the draws of the frame before (-testStateCRC); each object's
// and its modules' (-testStateObjects)
static void logStateWhenDue()
{
#if RTS_ZEROHOUR
	if ( TheGameLogic == nullptr || !TheGameLogic->isInGame() || TheGameState == nullptr )
		return;
	const Int frame = (Int)TheGameLogic->getFrame();
	if ( s_stateFrom >= 0 && frame >= s_stateFrom && frame <= s_stateTo && frame != s_stateLastFrame )
	{
		const UnsignedInt draws = GetGameLogicRandomDraws();
		std::string line;
		char part[160];
		snprintf( part, sizeof( part ), "random %08X (drawn %u since frame %d), crc %08X", (unsigned)GetGameLogicRandomSeedCRC(),
			(unsigned)( draws - s_stateLastDraws ), (int)s_stateLastFrame, (unsigned)TheGameLogic->getCRC( CRC_RECALC ) );
		line += part;
		// the logic CRC's parts (GameLogic::getCRC): the objects', the partition's (its shroud), the players' and the AI's
		{
			XferCRC objects;
			objects.open( "TiberiumTestObjects" );
			for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
				objects.xferSnapshot( obj );
			XferCRC partition, players, ai;
			partition.open( "TiberiumTestPartition" );
			partition.xferSnapshot( ThePartitionManager );
			players.open( "TiberiumTestPlayers" );
			players.xferSnapshot( ThePlayerList );
			ai.open( "TiberiumTestAI" );
			ai.xferSnapshot( TheAI );
			snprintf( part, sizeof( part ), ", crcobjects %08X, crcpartition %08X, crcplayers %08X, crcai %08X",
				(unsigned)objects.getCRC(), (unsigned)partition.getCRC(), (unsigned)players.getCRC(), (unsigned)ai.getCRC() );
			line += part;
			// the pathfinder's state that no save keeps: the units' marks in the cells, the zones, when they are next worked out,
			// the zone blocks' passable marks
			if ( TheAI != nullptr && TheAI->pathfinder() != nullptr )
			{
				UnsignedInt marks = 0, zones = 0, schedule = 0, passable = 0, cells = 0;
				TheAI->pathfinder()->friend_testHashes( &marks, &zones, &schedule, &passable, &cells );
				snprintf( part, sizeof( part ), ", pathmarks %08X, pathzones %08X, pathschedule %08X, pathpassable %08X, pathcells %08X",
					(unsigned)marks, (unsigned)zones, (unsigned)schedule, (unsigned)passable, (unsigned)cells );
				line += part;
			}
			objects.close();
			partition.close();
			players.close();
			ai.close();
		}
		// (-testStateEvery N: the save data's blocks every N frames from the first, the rest every frame; and at a run's first
		// line, a loaded game's first frame, and at the frame a game is saved at, so the two are compared as they part)
		std::vector< std::pair< AsciiString, Snapshot * > > blocks;
		if ( ( frame - s_stateFrom ) % s_stateEvery == 0 || s_stateLastFrame < 0 || s_stateBlocksNow )
			logicBlocks( blocks );
		s_stateBlocksNow = FALSE;
		for ( size_t i = 0; i < blocks.size(); ++i )
		{
			snprintf( part, sizeof( part ), ", %s %08X", blocks[i].first.str(), (unsigned)saveCRCOf( blocks[i].second ) );
			line += part;
		}
		TiberiumTest::log( "logic frame %d: state %s", frame, line.c_str() );
		s_stateLastFrame = frame;
		s_stateLastDraws = draws;
	}
	if ( s_objectsFrame >= 0 && !s_objectsLogged && frame >= s_objectsFrame )
	{
		s_objectsLogged = TRUE;
		Int n = 0;
		for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
		{
			std::string line;
			char part[200];
			for ( BehaviorModule **m = obj->getBehaviorModules(); m != nullptr && *m != nullptr; ++m )
			{
				snprintf( part, sizeof( part ), " %s/%s %08X", TheNameKeyGenerator->keyToName( ( *m )->getModuleTagNameKey() ).str(),
					TheNameKeyGenerator->keyToName( ( *m )->getModuleNameKey() ).str(), (unsigned)saveCRCOf( *m ) );
				line += part;
			}
			TiberiumTest::log( "logic frame %d: object %u %s %08X, at %.2f %.2f:%s", frame, (unsigned)obj->getID(),
				obj->getTemplate()->getName().str(), (unsigned)saveCRCOf( obj ), obj->getPosition()->x, obj->getPosition()->y,
				line.c_str() );
			++n;
		}
		TiberiumTest::log( "logic frame %d: objects %d", frame, (int)n );
	}
	if ( s_dumpFrame >= 0 && !s_dumpDone && frame >= s_dumpFrame )
	{
		s_dumpDone = TRUE;
		TiberiumTest::log( "logic frame %d: commands %s", frame, waitingCommands().c_str() );
		FILE *out = fopen( s_dumpFile.c_str(), "w" );
		if ( out == nullptr )
		{
			TiberiumTest::log( "logic frame %d: the save data's dump could not be written to %s", frame, s_dumpFile.c_str() );
			return;
		}
		std::vector< std::pair< AsciiString, Snapshot * > > blocks;
		logicBlocks( blocks );
		for ( size_t i = 0; i < blocks.size(); ++i )
		{
			XferSaveDump xfer( out, blocks[i].first.str() );
			xfer.open( "TiberiumTestDump" );
			xfer.xferSnapshot( blocks[i].second );
			xfer.close();
		}
		fclose( out );
		TiberiumTest::log( "logic frame %d: the save data's %d logic blocks written value by value to %s", frame, (int)blocks.size(),
			s_dumpFile.c_str() );
		// the pathfinder's cells beside it (<file>.path): each that is not plain clear ground
		if ( TheAI != nullptr && TheAI->pathfinder() != nullptr )
		{
			std::string cellLines;
			UnsignedInt marks = 0, zones = 0, schedule = 0, passable = 0, cells = 0;
			TheAI->pathfinder()->friend_testHashes( &marks, &zones, &schedule, &passable, &cells, &cellLines );
			const std::string pathFile = s_dumpFile + ".path";
			FILE *pathOut = fopen( pathFile.c_str(), "w" );
			if ( pathOut != nullptr )
			{
				fwrite( cellLines.data(), 1, cellLines.size(), pathOut );
				fclose( pathOut );
			}
		}
	}
#endif
}

// Tiberium Project @feature (the test) the logic's own time per frame, from before each logic frame to after it: the
// simulation's cost apart from drawing ("logictime" logs it since the last one)
static std::chrono::steady_clock::time_point s_logicStart;
static Bool s_logicTiming = FALSE;
static double s_logicTotalMs = 0.0, s_logicMaxMs = 0.0;
static Int s_logicFrames = 0;
static UnsignedInt s_logicMaxFrame = 0;	// the logic frame that took longest
static Int s_logicOver = 0;	// frames over 30 ms
// Tiberium Project @feature (the test) "hitches=MS": each logic frame over MS written with its stages' times
static double s_hitchMs = 0.0;
static double s_laps[ TiberiumTest::LAP_COUNT ];
static Bool s_lapsSeen[ TiberiumTest::LAP_COUNT ];

void TiberiumTest::lap( Int stage )
{
	if ( s_hitchMs <= 0.0 || !s_logicTiming || stage < 0 || stage >= LAP_COUNT )
		return;
	s_laps[ stage ] = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - s_logicStart ).count();
	s_lapsSeen[ stage ] = TRUE;
}

void TiberiumTest::afterLogic()
{
	// Tiberium Project @feature (the test) the watched objects' health, frame by frame (watch=k)
	for ( size_t i = 0; s_active && i < s_watched.size() && TheGameLogic != nullptr; ++i )
	{
		Watched &w = s_watched[ i ];
		if ( w.dead )
			continue;
		Object *obj = TheGameLogic->findObjectByID( w.id );
		const UnsignedInt frame = TheGameLogic->getFrame();
		if ( obj == nullptr || obj->isEffectivelyDead() )
		{
			w.dead = TRUE;
			log( "logic frame %u: watch %d: dead", (unsigned)frame, (int)w.k );
			continue;
		}
		const BodyModuleInterface *body = obj->getBodyModule();
		const Real health = body != nullptr ? body->getHealth() : 0.0f;
		if ( health != w.health )
		{
			const DamageInfo *last = body != nullptr ? body->getLastDamageInfo() : nullptr;
			log( "logic frame %u: watch %d: health %.2f (%+.2f), last hit %.2f type %d", (unsigned)frame, (int)w.k, health,
				health - w.health, last != nullptr ? last->out.m_actualDamageDealt : -1.0f, last != nullptr ? (int)last->in.m_damageType : -1 );
			w.health = health;
		}
	}
	if ( !s_active || !s_logicTiming )
		return;
	s_logicTiming = FALSE;
	const double ms = std::chrono::duration<double, std::milli>( std::chrono::steady_clock::now() - s_logicStart ).count();
	s_logicTotalMs += ms;
	if ( ms > s_logicMaxMs )
	{
		s_logicMaxMs = ms;
		s_logicMaxFrame = TheGameLogic != nullptr ? TheGameLogic->getFrame() : 0;
	}
	if ( ms > 30.0 )
		++s_logicOver;
	++s_logicFrames;
	if ( s_hitchMs > 0.0 )
	{
		if ( ms > s_hitchMs )
		{
			// each stage's own time: from the last stage reached before it
			static const char *const NAMES[ LAP_COUNT ] = { "scripts", "terrain", "crc", "recorder", "commands", "objects", "paths", "players",
				"build", "partition", "destroy", "stores", "victory", "zones", "end" };
			std::string line;
			double last = 0.0;
			for ( Int i = 0; i < LAP_COUNT; ++i )
			{
				if ( !s_lapsSeen[ i ] )
					continue;
				char one[ 48 ];
				snprintf( one, sizeof( one ), " %s %.1f", NAMES[ i ], s_laps[ i ] - last );
				line += one;
				last = s_laps[ i ];
			}
			log( "logic frame %u took %.1f ms:%s", (unsigned)( TheGameLogic != nullptr ? TheGameLogic->getFrame() : 0 ), ms, line.c_str() );
		}
		for ( Int i = 0; i < LAP_COUNT; ++i )
			s_lapsSeen[ i ] = FALSE;
	}
}

#if RTS_ZEROHOUR
// Tiberium Project @feature (the test, 15.12) the save "presave=" asked for, made before the next logic frame
static std::string s_preSave;
#endif

void TiberiumTest::beforeLogic()
{
#if RTS_ZEROHOUR
	if ( s_active && !s_preSave.empty() && TheGameState != nullptr && TheGameLogic != nullptr && TheCommandList != nullptr )
	{
		// the commands that reached the command list since the last logic frame, still to be carried out
		const std::string waiting = waitingCommands();
		const SaveResult r = TheGameState->saveGame( AsciiString( s_preSave.c_str() ), UnicodeString( L"Tiberium test" ), SAVE_FILE_TYPE_NORMAL );
		log( "frame %d: ui: saved %s at logic frame %u (code %d), commands %s", (int)s_frame, s_preSave.c_str(),
			(unsigned)TheGameLogic->getFrame(), (int)r.saveCode, waiting.c_str() );
		s_preSave.clear();
		s_stateBlocksNow = TRUE;
	}
#endif
	if ( s_active )
	{
		s_logicStart = std::chrono::steady_clock::now();
		s_logicTiming = TRUE;
	}
	if ( s_active )
		logCRCWhenDue();
	if ( s_active )
		logStateWhenDue();	// Tiberium Project (15.12)
	if ( !s_active || s_flyTemplates.empty() || TheGameLogic == nullptr )
		return;
	for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
	{
		if ( s_flyTemplates.count( upperName( obj->getTemplate()->getName().str() ) ) == 0 )
			continue;
		Coord3D tilt;
		if ( drawnTilt( obj, tilt ) )
			s_drawnTilt[ (UnsignedInt)obj->getID() ] = tilt;
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (the test) a crash in a test run on Linux leaves its call stack in the log (stderr), as
// module and offset for addr2line, before the signal takes its usual course
#if defined(__linux__) && defined(__GLIBC__)
static void crashTrace( int sig )
{
	static const char head[] = "TIBTEST crash: the call stack of the thread that crashed follows\n";
	const ssize_t written = write( 2, head, sizeof( head ) - 1 );
	(void)written;
	void *frames[ 64 ];
	const int count = backtrace( frames, 64 );
	backtrace_symbols_fd( frames, count, 2 );
	signal( sig, SIG_DFL );
	raise( sig );
}
static void installCrashTrace()
{
	static bool installed = false;
	if ( installed )
		return;
	installed = true;
	signal( SIGSEGV, crashTrace );
	signal( SIGBUS, crashTrace );
	signal( SIGFPE, crashTrace );
	signal( SIGILL, crashTrace );
	signal( SIGABRT, crashTrace );
}
#else
static void installCrashTrace() {}
#endif

void TiberiumTest::update()
{
	if ( !s_active )
		return;
	installCrashTrace();
	++s_drawnFrame;
	if ( TheGameLogic != nullptr && TheGameLogic->isInGame() )
	{
		const UnsignedInt logicFrame = TheGameLogic->getFrame();
		if ( logicFrame == s_lastLogicFrame )
			return;	// (drawn again, the logic not stepped since)
		s_lastLogicFrame = logicFrame;
	}
	++s_frame;

	if ( !s_announced )
	{
		s_announced = TRUE;
		installCrashWatch();
		log( "test run: map '%s', %d camera steps, screenshot every %d frames, scorch at %d, CRC at logic frame %d, quit at %d",
			s_map.c_str(), (int)s_cameras.size(), (int)s_shotInterval, (int)s_scorchFrame, (int)s_crcFrame, (int)s_quitFrame );
		// Tiberium Project @feature (15.13) which run and which build wrote this log
		log( "test run: id %s, build %s of %s, mod '%s', %d steps", s_runId.empty() ? "-" : s_runId.c_str(),
			TheVersion != nullptr ? TheVersion->getAsciiGitShortHash().str() : "?", TheVersion != nullptr ? TheVersion->getAsciiGitCommitTime().str() : "?",
			TheGlobalData->m_modDir.isNotEmpty() ? TheGlobalData->m_modDir.str() : TheGlobalData->m_modBIG.str(), (int)s_uiSteps.size() );
		// Tiberium Project @feature (06.20) the named INI blocks met twice at start-up, each with both places
		log( "test run: id %s, INI duplicates %d", s_runId.empty() ? "-" : s_runId.c_str(), (int)INIDiagnostics::getDuplicateCount() );
		for ( Int i = 0; i < INIDiagnostics::getDuplicateCount() && i < 500; ++i )
			log( "INI duplicate: %s", INIDiagnostics::getDuplicate( i ) );
		log( "test run: id %s, INI files read over another %d", s_runId.empty() ? "-" : s_runId.c_str(), (int)INIDiagnostics::getOverrideCount() );
		for ( Int i = 0; i < INIDiagnostics::getOverrideCount() && i < 500; ++i )
			log( "INI file over another: %s", INIDiagnostics::getOverride( i ) );
		log( "test run: id %s, INI missing references %d", s_runId.empty() ? "-" : s_runId.c_str(), (int)INIDiagnostics::getMissingCount() );
		for ( Int i = 0; i < INIDiagnostics::getMissingCount() && i < 500; ++i )
			log( "INI missing reference: %s", INIDiagnostics::getMissing( i ).str() );
		log( "test run: id %s, INI unknown fields %d", s_runId.empty() ? "-" : s_runId.c_str(), (int)INIDiagnostics::getUnknownFieldCount() );
		for ( Int i = 0; i < INIDiagnostics::getUnknownFieldCount() && i < 500; ++i )
			log( "INI unknown field: %s", INIDiagnostics::getUnknownField( i ) );
		// Tiberium Project @bugfix (06.20) the lines too long, cut
		log( "test run: id %s, INI lines too long %d", s_runId.empty() ? "-" : s_runId.c_str(), (int)INIDiagnostics::getLongLineCount() );
		for ( Int i = 0; i < INIDiagnostics::getLongLineCount() && i < 500; ++i )
			log( "INI line too long: %s", INIDiagnostics::getLongLine( i ) );
		log( "test run: id %s, INI lines near the limit %d", s_runId.empty() ? "-" : s_runId.c_str(), (int)INIDiagnostics::getNearLimitLineCount() );
		for ( Int i = 0; i < INIDiagnostics::getNearLimitLineCount() && i < 500; ++i )
			log( "INI line near the limit: %s", INIDiagnostics::getNearLimitLine( i ) );
	}

	const Bool inGame = TheGameLogic != nullptr && TheGameLogic->isInGame();
	if ( inGame && !s_inGameAnnounced && TheGameLogic != nullptr && TheGameLogic->getFrame() > 0 )
	{
		// Tiberium Project @feature (15.13) the scenario's game reached, once its map is in and the logic has run a frame
		s_inGameAnnounced = TRUE;
		// what was loaded: a map name with no map behind it still starts a game, an empty world (the harness's own test)
		Region3D extent;
		extent.zero();
		if ( TheTerrainLogic != nullptr )
			TheTerrainLogic->getExtent( &extent );
		// (a map of the user's own is in the user data folder, the game's in its archives)
		AsciiString userMap = TheGlobalData->getPath_UserData();
		userMap.concat( TheGlobalData->m_mapName );
		const Bool mapFound = TheFileSystem != nullptr && ( TheFileSystem->doesFileExist( TheGlobalData->m_mapName.str() )
			|| TheFileSystem->doesFileExist( userMap.str() ) );
		log( "test run: id %s in game at frame %d, logic frame %u, map '%s' (%s), terrain %dx%d, %u objects", s_runId.empty() ? "-" : s_runId.c_str(),
			(int)s_frame, TheGameLogic != nullptr ? (unsigned)TheGameLogic->getFrame() : 0u, TheGlobalData->m_mapName.str(), mapFound ? "found" : "no such file",
			(int)extent.width(), (int)extent.height(), TheGameLogic != nullptr ? (unsigned)TheGameLogic->getObjectCount() : 0u );
	}

	// the map tour: once in game, a grid of stops over the playable map, each seen close up, at the
	// default height, from afar and from low down, turned a quarter each time; a screenshot of each
	// view, then quit (unless a quit frame was given)
	Region3D extent;
	if ( s_tourSize > 0 && !s_tourBuilt && inGame && TheTerrainLogic != nullptr
		&& ( TheTerrainLogic->getExtent( &extent ), extent.hi.x > extent.lo.x && extent.hi.y > extent.lo.y ) )	// once the map is in
	{
		s_tourBuilt = TRUE;
		const Real views[4][3] = { { 0.3f, 37.5f, 0.0f }, { 0.6f, 37.5f, 90.0f }, { 1.2f, 37.5f, 180.0f }, { 0.5f, 20.0f, 270.0f } };
		const Int base = ( s_frame / TOUR_VIEW_FRAMES + 1 ) * TOUR_VIEW_FRAMES;
		Int n = 0;
		for ( Int row = 0; row < s_tourSize; ++row )
		{
			for ( Int col = 0; col < s_tourSize; ++col )
			{
				for ( Int v = 0; v < 4; ++v )
				{
					CameraStep step;
					step.frame = base + n * TOUR_VIEW_FRAMES + TOUR_VIEW_FRAMES / 4;
					step.hasZoom = step.hasPitch = step.hasPosition = step.hasAngle = TRUE;
					step.zoom = views[v][0];
					step.pitchDegrees = views[v][1];
					step.angleDegrees = views[v][2];
					step.x = extent.lo.x + ( col + 0.5f ) * ( extent.hi.x - extent.lo.x ) / s_tourSize;
					step.y = extent.lo.y + ( row + 0.5f ) * ( extent.hi.y - extent.lo.y ) / s_tourSize;
					s_cameras.push_back( step );
					++n;
				}
			}
		}
		s_shotInterval = TOUR_VIEW_FRAMES;
		s_shotStart = base + TOUR_VIEW_FRAMES;
		if ( s_quitFrame <= 0 )
			s_quitFrame = base + n * TOUR_VIEW_FRAMES + 1;
		log( "frame %d: tour of %d views over (%.0f %.0f)-(%.0f %.0f), screenshots from frame %d, quit at %d", (int)s_frame, (int)n,
			extent.lo.x, extent.lo.y, extent.hi.x, extent.hi.y, (int)( base + TOUR_VIEW_FRAMES ), (int)s_quitFrame );
	}

	// the control bar lowered or hidden, for a full view of the world (the interface only); a
	// moment into the game, as the game's start sets up its own bar
	if ( s_controlBarStage >= 0 && !s_controlBarSet && inGame && s_frame >= 30 && TheControlBar != nullptr )
	{
		s_controlBarSet = TRUE;
		TheControlBar->switchControlBarStage( (ControlBarStages)s_controlBarStage );
		log( "frame %d: control bar stage %d", (int)s_frame, (int)s_controlBarStage );
	}

	// a shell screen (the options menu, say), opened on top of the main menu before any game
	if ( !s_menu.empty() && !s_menuPushed && !inGame && s_frame >= MENU_FRAME && TheShell != nullptr )
	{
		s_menuPushed = TRUE;
		TheShell->push( AsciiString( s_menu.c_str() ) );
		log( "frame %d: shell screen '%s' opened", (int)s_frame, s_menu.c_str() );
	}

	// the camera, client-side only
	if ( TheTacticalView != nullptr )
	{
		for ( size_t i = 0; i < s_cameras.size(); ++i )
		{
			const CameraStep &step = s_cameras[i];
			if ( step.frame != s_frame )
				continue;
			if ( step.hasPosition )
			{
				Coord3D at;
				at.x = step.x;
				at.y = step.y;
				at.z = 0.0f;
				if ( step.byUser )
					TheTacticalView->userLookAt( &at );
				else
					TheTacticalView->lookAt( &at );
			}
			if ( step.hasZoom )
			{
				if ( step.byUser )
					TheTacticalView->userSetZoom( step.zoom );
				else
					TheTacticalView->setZoom( step.zoom );
			}
			if ( step.hasPitch )
			{
				if ( step.byUser )
					TheTacticalView->userSetPitch( step.pitchDegrees * PI / 180.0f );
				else
					TheTacticalView->setPitch( step.pitchDegrees * PI / 180.0f );
			}
			if ( step.hasAngle )
			{
				if ( step.byUser )
					TheTacticalView->userSetAngle( step.angleDegrees * PI / 180.0f );
				else
					TheTacticalView->setAngle( step.angleDegrees * PI / 180.0f );
			}
			// the control bar again: the game's start may still set its own after the first time
			if ( s_controlBarSet && TheControlBar != nullptr )
				TheControlBar->switchControlBarStage( (ControlBarStages)s_controlBarStage );
			const Coord3D pos = TheTacticalView->getPosition();
			log( "frame %d: camera zoom %.2f pitch %.1f angle %.0f at %.0f %.0f", (int)s_frame, TheTacticalView->getZoom(),
				TheTacticalView->getPitch() * 180.0f / PI, TheTacticalView->getAngle() * 180.0f / PI, pos.x, pos.y );
		}
	}

	// scorch marks around the view, client-side only
	if ( s_scorchFrame >= 0 && s_frame == s_scorchFrame && TheGameClient != nullptr && TheTacticalView != nullptr )
	{
		const Coord3D center = TheTacticalView->getPosition();
		for ( Int k = 0; k < 121; ++k )
		{
			Coord3D p = center;
			p.x += ( k % 11 - 5 ) * 150.0f;
			p.y += ( k / 11 - 5 ) * 150.0f;
			TheGameClient->addScorch( &p, 30.0f + 5.0f * ( k % 3 ), (Scorches)( k % 4 ) );
		}
		log( "frame %d: 121 scorch marks around %.0f %.0f", (int)s_frame, center.x, center.y );
	}

	// light pulses around the view that never fade (fire orange, white, blue), client side only
	if ( s_lightsFrame >= 0 && s_frame == s_lightsFrame && TheDisplay != nullptr && TheTacticalView != nullptr )
	{
		const Coord3D center = TheTacticalView->getPosition();
		const RGBColor colors[3] = { { 1.0f, 0.55f, 0.2f }, { 1.0f, 1.0f, 1.0f }, { 0.3f, 0.5f, 1.0f } };
		for ( Int k = 0; k < 9; ++k )
		{
			Coord3D p = center;
			p.x += ( k % 3 - 1 ) * 160.0f;
			p.y += ( k / 3 - 1 ) * 160.0f;
			p.z = ( TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f ) + 20.0f;
			TheDisplay->createLightPulse( &p, &colors[k % 3], 30.0f, 60.0f, 0, 0 );
		}
		log( "frame %d: 9 light pulses around %.0f %.0f", (int)s_frame, center.x, center.y );
	}

	// the game's slots and their starts, once (read only: a check of a test skirmish's players)
	static Bool s_slotsLogged = FALSE;
	if ( !s_slotsLogged && inGame && s_frame >= 2 && ThePlayerList != nullptr && TheGameInfo != nullptr )
	{
		s_slotsLogged = TRUE;
		std::string starts;
		Int players = 0;
		for ( Int i = 0; i < MAX_SLOTS; ++i )
		{
			const GameSlot *slot = TheGameInfo->getConstSlot( i );
			if ( slot == nullptr || !slot->isOccupied() || ThePlayerList->getPlayerFromSlotIndex( i ) == nullptr )
				continue;
			++players;
			char buf[32];
			snprintf( buf, sizeof(buf), " %d:%d", i, slot->getStartPos() );
			starts += buf;
		}
		log( "frame %d: %d players in slots (slot:start)%s; %d players in all", (int)s_frame, players, starts.c_str(), ThePlayerList->getPlayerCount() );
	}

	// the map revealed to the local player (particle systems do not emit under the shroud)
	if ( s_reveal && !s_revealed && inGame && ThePartitionManager != nullptr && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
	{
		s_revealed = TRUE;
		ThePartitionManager->revealMapForPlayer( ThePlayerList->getLocalPlayer()->getPlayerIndex() );
		log( "frame %d: the map revealed to the local player", (int)s_frame );
	}

	// fires around the view (Zero Hour's own lasting fire particle systems), client side only
	if ( s_fireFrame >= 0 && s_frame == s_fireFrame && TheParticleSystemManager != nullptr && TheTacticalView != nullptr )
	{
		static const char *const FIRES[] = { "FireBuildingSmall", "AutoFireLarge01", "FireToxicMedium", "SmolderingFireLarge", "FireTreeSmall" };
		const Coord3D center = TheTacticalView->getPosition();
		Int made = 0;
		for ( Int k = 0; k < 5; ++k )
		{
			const ParticleSystemTemplate *tmpl = TheParticleSystemManager->findTemplate( FIRES[k] );
			ParticleSystem *sys = tmpl != nullptr ? TheParticleSystemManager->createParticleSystem( tmpl ) : nullptr;
			if ( sys == nullptr )
				continue;
			Coord3D p = center;
			p.x += ( k - 2 ) * 120.0f;
			p.y += ( k % 2 ) * 120.0f - 60.0f;
			p.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f;
			sys->setPosition( &p );
			++made;
		}
		// smoke over three of the fires, and two columns of it away from them (lit smoke: the
		// ones over the fires take their light, the others only the scene's)
		static const Real SMOKES[5][2] = { { -240.0f, -60.0f }, { 0.0f, -60.0f }, { 240.0f, -60.0f }, { -120.0f, 260.0f }, { 120.0f, 260.0f } };
		const ParticleSystemTemplate *smoke = TheParticleSystemManager->findTemplate( "SmokeFactionLarge" );
		Int smokes = 0;
		for ( Int k = 0; k < 5 && smoke != nullptr; ++k )
		{
			ParticleSystem *sys = TheParticleSystemManager->createParticleSystem( smoke );
			if ( sys == nullptr )
				continue;
			Coord3D p = center;
			p.x += SMOKES[k][0];
			p.y += SMOKES[k][1];
			p.z = ( TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f ) + 10.0f;
			sys->setPosition( &p );
			++smokes;
		}
		log( "frame %d: %d fires and %d smoke columns around %.0f %.0f", (int)s_frame, (int)made, (int)smokes, center.x, center.y );
	}
	// Tiberium Project @feature explosions and hits around the view (Zero Hour's own FX lists: a tank
	// shell's and a missile's detonation, a tank's, a car's, a light vehicle's and a structure's
	// death), client side only, to see what the particle systems they use look like
	if ( s_fxFrame >= 0 && s_frame >= s_fxFrame && TheFXListStore != nullptr && TheTacticalView != nullptr
		&& ( s_frame == s_fxFrame || ( s_fxEvery > 0 && ( s_frame - s_fxFrame ) % s_fxEvery == 0 ) ) )
	{
		static const char *const LISTS[6] = { "WeaponFX_GenericTankShellDetonation", "FX_GenericTankDeathExplosion", "FX_GenericCarExplode",
			"WeaponFX_RocketBuggyMissileDetonation", "FX_StructureMediumDeath", "FX_BattleMasterExplosionOneFinal" };
		// in a row across the view, left to right in that order
		static const Real SPOTS[6][2] = { { -250.0f, 0.0f }, { -150.0f, 0.0f }, { -50.0f, 0.0f }, { 50.0f, 0.0f }, { 150.0f, 0.0f }, { 250.0f, 0.0f } };
		const Coord3D center = TheTacticalView->getPosition();
		Int played = 0;
		for ( Int k = 0; k < 6; ++k )
		{
			const char *name = s_fxLists.empty() ? LISTS[k] : ( k < (Int)s_fxLists.size() ? s_fxLists[k].c_str() : nullptr );
			const FXList *fx = name != nullptr ? TheFXListStore->findFXList( name ) : nullptr;
			if ( fx == nullptr )
				continue;
			Coord3D p = center;
			p.x += SPOTS[k][0];
			p.y += SPOTS[k][1];
			p.z = ( TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f ) + 10.0f;
			// facing along +x (the view's right), ten units up, as a weapon's muzzle would be: the
			// lists that orient their particles to the firer have a direction to take
			Matrix3D mtx( true );
			mtx.Set_Translation( Vector3( p.x, p.y, p.z ) );
			FXList::doFXPos( fx, &p, &mtx );
			++played;
		}
		log( "frame %d: %d explosions and hits around %.0f %.0f", (int)s_frame, (int)played, center.x, center.y );
	}
	if ( s_fxFrame >= 0 && s_frame > s_fxFrame && ( s_frame - s_fxFrame ) % 10 == 0 && TheParticleSystemManager != nullptr )
	{
		// which systems are alive, by template, with their particles and their largest particle
		std::string alive;
		ParticleSystemManager::ParticleSystemList &systems = TheParticleSystemManager->getAllParticleSystems();
		for ( ParticleSystemManager::ParticleSystemListIt it = systems.begin(); it != systems.end(); ++it )
		{
			ParticleSystem *sys = *it;
			if ( sys == nullptr || sys->getParticleCount() == 0 || sys->getTemplate() == nullptr )
				continue;
			Real largest = 0.0f;
			Real r = 0.0f, g = 0.0f, b = 0.0f, a = 0.0f;
			for ( Particle *p = sys->getFirstParticle(); p != nullptr; p = p->m_systemNext )
			{
				largest = max( largest, p->getSize() );
				r += p->getColor()->red;
				g += p->getColor()->green;
				b += p->getColor()->blue;
				a += p->getAlpha();
			}
			const Real n = (Real)sys->getParticleCount();
			char entry[256];
			snprintf( entry, sizeof( entry ), " %s:%u(%.0f)[%s %.2f %.2f %.2f a%.2f]", sys->getTemplate()->getName().str(), (unsigned)sys->getParticleCount(), largest,
				sys->getParticleTypeName().str(), r / n, g / n, b / n, a / n );
			alive += entry;
		}
		log( "frame %d: %u particles in %u systems:%s", (int)s_frame, (unsigned)TheParticleSystemManager->getParticleCount(),
			(unsigned)TheParticleSystemManager->getParticleSystemCount(), alive.c_str() );
	}
	// Tiberium Project @feature vehicles and buildings of the local player's around the view, to see
	// what lights them (headlights, floodlights, lit windows at night); this adds to the game
	if ( s_unitsFrame >= 0 && s_frame == s_unitsFrame && TheThingFactory != nullptr && ThePlayerList != nullptr
		&& ThePlayerList->getLocalPlayer() != nullptr && TheTacticalView != nullptr )
	{
		struct Placed { const char *name; Real dx, dy, angle; };
		static const Placed THINGS[] = {
			{ "AmericaVehicleHumvee", -120.0f, -40.0f, 0.0f }, { "AmericaTankCrusader", -40.0f, -40.0f, 0.5f },
			{ "ChinaTankOverlord", 40.0f, -40.0f, 1.57f }, { "ChinaVehicleDozer", 120.0f, -40.0f, 3.14f },
			{ "AmericaVehicleAmbulance", -80.0f, 60.0f, -0.8f }, { "ChinaTankBattleMaster", 80.0f, 60.0f, 2.4f },
			{ "AmericaWarFactory", -260.0f, 200.0f, 0.0f }, { "ChinaCommandCenter", 260.0f, 200.0f, 0.0f },
			{ "AmericaPowerPlant", 0.0f, 260.0f, 0.0f } };
		Team *team = ThePlayerList->getLocalPlayer()->getDefaultTeam();
		const Coord3D center = TheTacticalView->getPosition();
		Int made = 0;
		for ( Int k = 0; k < (Int)( sizeof( THINGS ) / sizeof( THINGS[0] ) ); ++k )
		{
			const ThingTemplate *tmpl = TheThingFactory->findTemplate( THINGS[k].name );
			Object *obj = tmpl != nullptr && team != nullptr ? makeAsInLogicFrame( tmpl, team ) : nullptr;
			if ( obj == nullptr )
				continue;
			Coord3D p = center;
			p.x += THINGS[k].dx;
			p.y += THINGS[k].dy;
			p.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f;
			obj->setPosition( &p );
			obj->setOrientation( THINGS[k].angle );
			++made;
		}
		log( "frame %d: %d vehicles and buildings around %.0f %.0f", (int)s_frame, (int)made, center.x, center.y );
	}

	// Tiberium Project @feature -testSpawn: any objects (converted C&C4 units and structures) in a row
	// before the view, for their art, animations and effects: optionally driving forward, shooting at
	// a row of Zero Hour vehicles (neutral, attacked by order), and taken through their damage states to
	// their death; this adds to the game
	if ( s_spawnFrame >= 0 && s_frame == s_spawnFrame && TheThingFactory != nullptr && ThePlayerList != nullptr
		&& ThePlayerList->getLocalPlayer() != nullptr && TheTacticalView != nullptr )
	{
		Team *team = ThePlayerList->getLocalPlayer()->getDefaultTeam();
		const Coord3D center = TheTacticalView->getPosition();
		const Int count = (Int)s_spawnNames.size();
		const Real spacing = s_spawnSpacing > 1.0f ? s_spawnSpacing : 70.0f;
		for ( Int k = 0; k < count; ++k )
		{
			const ThingTemplate *tmpl = TheThingFactory->findTemplate( s_spawnNames[k].c_str() );
			Object *obj = tmpl != nullptr && team != nullptr ? makeAsInLogicFrame( tmpl, team ) : nullptr;
			if ( obj == nullptr )
			{
				log( "frame %d: no object %s", (int)s_frame, s_spawnNames[k].c_str() );
				continue;
			}
			// one row (fighting: their targets stand ahead), or rows of six going away from the view
			const Int perRow = s_spawnFight ? count : 6;
			const Int col = k % perRow, row = k / perRow;
			const Int inRow = ( count - row * perRow ) < perRow ? ( count - row * perRow ) : perRow;
			Coord3D p = center;
			p.x += ( col - ( inRow - 1 ) * 0.5f ) * spacing;
			p.y += row * ( spacing > 90.0f ? spacing : 90.0f ) - 25.0f;
			p.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f;
			obj->setPosition( &p );
			obj->setOrientation( PI * 0.5f );
			s_spawned.push_back( obj->getID() );
			// a structure that is not to be built up is as one the map placed: built (a supply center
			// takes deliveries only once it is); Tiberium Project @tweak a unit as one a factory made (what it is
			// given as it is made: GrantUpgradeCreate, the Firehawk's bomb load)
			if ( s_spawnBuildFrames <= 0 || !obj->isKindOf( KINDOF_STRUCTURE ) )
			{
				for ( BehaviorModule **m = obj->getBehaviorModules(); *m != nullptr; ++m )
				{
					CreateModuleInterface *create = (*m)->getCreate();
					if ( create != nullptr )
						create->onBuildComplete();
				}
			}
#if RTS_ZEROHOUR
			if ( s_spawnHarvest && obj->getAIUpdateInterface() != nullptr && obj->getAIUpdateInterface()->getSupplyTruckAIInterface() != nullptr )
				obj->getAIUpdateInterface()->getSupplyTruckAIInterface()->setForceWantingState( TRUE );
#endif
		}
		// the targets: one of Zero Hour's tanks ahead of each, for another player, enemies both ways
		// (a test map's spawned units can fall to the neutral side, which counts its own as allies,
		// and splash damage, a shell bursting by its target, skips allies)
		if ( s_spawnFight && !s_spawned.empty() )
		{
			const Object *first = TheGameLogic->findObjectByID( s_spawned[0] );
			Player *ours = first != nullptr ? first->getControllingPlayer() : nullptr;
			// the target kinds, in order of preference (each object gets the first it can attack)
			std::vector<const ThingTemplate *> kinds;
			for ( const std::string &name : split( s_spawnTarget.c_str(), '/' ) )
			{
				const ThingTemplate *kind = TheThingFactory->findTemplate( name.c_str() );
				if ( kind != nullptr )
					kinds.push_back( kind );
				else
					log( "fight targets: no object %s", name.c_str() );
			}
			const ThingTemplate *tt = kinds.empty() ? nullptr : kinds[0];
			Player *foe = nullptr;
			for ( Int n = 0; n < ThePlayerList->getPlayerCount() && foe == nullptr && tt != nullptr; ++n )
			{
				Player *candidate = ThePlayerList->getNthPlayer( n );
				if ( candidate == nullptr || candidate == ours || candidate->getDefaultTeam() == nullptr )
					continue;
				if ( s_spawnFoeAI && !candidate->isSkirmishAIPlayer() )
					continue;
				Object *probe = makeAsInLogicFrame( tt, candidate->getDefaultTeam() );
				if ( probe != nullptr && probe->getControllingPlayer() != ours )
					foe = probe->getControllingPlayer();
				if ( probe != nullptr )
					TheGameLogic->destroyObject( probe );
			}
			if ( foe != nullptr && ours != nullptr )
			{
				foe->setPlayerRelationship( ours, ENEMIES );
				ours->setPlayerRelationship( foe, ENEMIES );
			}
			log( "fight targets: player %d against player %d", foe != nullptr ? (int)foe->getPlayerIndex() : -1,
				ours != nullptr ? (int)ours->getPlayerIndex() : -1 );
			for ( size_t k = 0; k < s_spawned.size() && tt != nullptr; ++k )
			{
				const Object *obj = TheGameLogic->findObjectByID( s_spawned[k] );
				Player *owner = foe != nullptr ? foe : ThePlayerList->getNeutralPlayer();
				Object *target = nullptr;
				for ( size_t n = 0; n < kinds.size() && obj != nullptr && owner != nullptr; ++n )
				{
					// (Tiberium Project: "eachtarget": the k-th object's kind is the k-th, whatever it can attack)
					if ( s_spawnEachTarget && n != k % kinds.size() )
						continue;
					Object *candidate = makeAsInLogicFrame( kinds[n], owner->getDefaultTeam() );
					if ( candidate == nullptr )
						continue;
					Coord3D q = *obj->getPosition();
					q.y += s_spawnTargetDistance;
					q.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( q.x, q.y ) : 0.0f;
					candidate->setPosition( &q );
					candidate->setOrientation( s_spawnRear ? PI * 0.5f : -PI * 0.5f );
					// the first kind it can attack, else the first kind (a unit that can attack none of them)
					const CanAttackResult able = obj->getAbleToAttackSpecificObject( ATTACK_NEW_TARGET, candidate, CMD_FROM_SCRIPT );
					if ( s_spawnEachTarget )
					{
						target = candidate;
						break;
					}
					if ( able >= ATTACKRESULT_POSSIBLE_AFTER_MOVING || n + 1 == kinds.size() )
					{
						if ( able < ATTACKRESULT_POSSIBLE_AFTER_MOVING )
						{
							TheGameLogic->destroyObject( candidate );
							candidate = makeAsInLogicFrame( kinds[0], owner->getDefaultTeam() );
							if ( candidate != nullptr )
							{
								candidate->setPosition( &q );
								candidate->setOrientation( s_spawnRear ? PI * 0.5f : -PI * 0.5f );
							}
							log( "fight targets: #%d %s can attack none of them", (int)k, obj->getTemplate()->getName().str() );
						}
						target = candidate;
						break;
					}
					TheGameLogic->destroyObject( candidate );
				}
				// (one for each spawned object, in its order: none where none could be made)
				s_spawnTargets.push_back( target != nullptr ? target->getID() : INVALID_ID );
				if ( target != nullptr )
					log( "fight targets: #%d %s against %s", (int)k, obj->getTemplate()->getName().str(), target->getTemplate()->getName().str() );
			}
		}
		log( "frame %d: %d objects spawned around %.0f %.0f", (int)s_frame, (int)s_spawned.size(), center.x, center.y );
	}
	if ( s_spawnFrame >= 0 && s_frame > s_spawnFrame && TheGameLogic != nullptr && !s_spawned.empty() )
	{
		const Int since = (Int)( s_frame - s_spawnFrame );
		for ( size_t k = 0; k < s_spawned.size(); ++k )
		{
			Object *obj = TheGameLogic->findObjectByID( s_spawned[k] );
			if ( obj == nullptr )
			{
				// gone (a mine set off): how its target is doing
				const Object *target = s_spawnDrive && k < s_spawnTargets.size() ? TheGameLogic->findObjectByID( s_spawnTargets[k] ) : nullptr;
				if ( target != nullptr && since % 30 == 0 && target->getBodyModule() != nullptr )
					log( "frame %d: #%d gone, its target %s health %.0f/%.0f", (int)s_frame, (int)k, target->getTemplate()->getName().str(),
						target->getBodyModule()->getHealth(), target->getBodyModule()->getMaxHealth() );
				continue;
			}
			AIUpdateInterface *ai = obj->getAIUpdateInterface();
			if ( since == 10 && s_spawnDrive && k < s_spawnTargets.size() )
			{
				// the target drives onto it
				Object *target = TheGameLogic->findObjectByID( s_spawnTargets[k] );
				AIUpdateInterface *tai = target != nullptr ? target->getAIUpdateInterface() : nullptr;
				if ( tai != nullptr )
				{
					Coord3D dest = *obj->getPosition();
					tai->aiMoveToPosition( &dest, CMD_FROM_SCRIPT );
				}
			}
			else if ( since == 10 && ai != nullptr && s_spawnRide )
			{
				// into the first spawned object that takes it
				for ( size_t j = 0; j < s_spawned.size(); ++j )
				{
					Object *ride = j != k ? TheGameLogic->findObjectByID( s_spawned[j] ) : nullptr;
					if ( ride != nullptr && ride->getContain() != nullptr && ride->getContain()->isValidContainerFor( obj, TRUE ) )
					{
						ai->aiEnter( ride, CMD_FROM_SCRIPT );
						break;
					}
				}
			}
			else if ( since == 10 && ai != nullptr )
			{
				if ( s_spawnFight && k < s_spawnTargets.size() )
				{
					Object *target = s_spawnNoFire ? nullptr : TheGameLogic->findObjectByID( s_spawnTargets[k] );
					if ( target != nullptr )
						ai->aiForceAttackObject( target, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT );
					AIUpdateInterface *tai = target != nullptr ? target->getAIUpdateInterface() : nullptr;
					if ( s_spawnMutual && tai != nullptr )
						tai->aiForceAttackObject( obj, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT );
				}
				else if ( s_spawnBack )
				{
					// a spot close behind it, whichever way it faces
					Coord3D dest = *obj->getPosition();
					dest.x -= 90.0f * Cos( obj->getOrientation() );
					dest.y -= 90.0f * Sin( obj->getOrientation() );
					ai->aiMoveToPosition( &dest, CMD_FROM_SCRIPT );
				}
				else if ( s_spawnMove )
				{
					Coord3D dest = *obj->getPosition();
					dest.y += 200.0f;
					ai->aiMoveToPosition( &dest, CMD_FROM_SCRIPT );
				}
			}
			// down through the damage states: damaged, really damaged, then destroyed
			BodyModuleInterface *body = obj->getBodyModule();
			if ( since % 30 == 0 && body != nullptr )
			{
				// how each is doing, for runs nobody watches: where it is, its health, and its target's
				const Coord3D *pos = obj->getPosition();
				const Object *target = k < s_spawnTargets.size() ? TheGameLogic->findObjectByID( s_spawnTargets[k] ) : nullptr;
				const BodyModuleInterface *tb = target != nullptr ? target->getBodyModule() : nullptr;
				const Weapon *w = obj->getCurrentWeapon();
				const DamageInfo* last = tb != nullptr ? tb->getLastDamageInfo() : nullptr;
				std::string conditions;
				const ModelConditionFlags flags = obj->getDrawable() != nullptr ? obj->getDrawable()->getModelConditionFlags() : ModelConditionFlags();
				for ( Int bit = 0; bit < flags.size(); ++bit )
				{
					const char *name = flags.getBitNameIfSet( bit );
					if ( name != nullptr )
						conditions += std::string( conditions.empty() ? "" : " " ) + name;
				}
				// the attribute modifiers on it and on its target (Zero Hour's), as speed armour damage rate range
				char modifiers[512] = "";
#if RTS_ZEROHOUR
				{
					const Object *who[2] = { obj, target };
					for ( Int w = 0; w < 2; ++w )
					{
						if ( who[w] == nullptr || !who[w]->hasAttributeModifiers() )
							continue;
						char one[80];
						snprintf( one, sizeof( one ), ", %s modifiers %.2f %.2f %.2f %.2f %.2f", w == 0 ? "its" : "target",
							who[w]->getAttributeModifierScalar( MODIFIER_SPEED ), who[w]->getAttributeModifierScalar( MODIFIER_ARMOR ),
							who[w]->getAttributeModifierScalar( MODIFIER_DAMAGE ), who[w]->getAttributeModifierScalar( MODIFIER_RATE_OF_FIRE ),
							who[w]->getAttributeModifierScalar( MODIFIER_RANGE ) );
						strlcat( modifiers, one, sizeof( modifiers ) );
					}
				}
#endif
				// the animation its draw plays now, and the frame (for sounds on frames)
#if RTS_ZEROHOUR
				{
					AsciiString anim;
					Real animFrame = 0.0f;
					const Drawable *draw = obj->getDrawable();
					for ( DrawModule const **dm = draw != nullptr ? draw->getDrawModules() : nullptr; dm != nullptr && *dm; ++dm )
					{
						const ObjectDrawInterface *odi = (*dm)->getObjectDrawInterface();
						if ( odi != nullptr && odi->clientOnly_getAnimationFrame( &anim, &animFrame ) )
						{
							char one[96];
							snprintf( one, sizeof( one ), ", playing %s at %.0f", anim.str(), animFrame );
							strlcat( modifiers, one, sizeof( modifiers ) );
							break;
						}
					}
				}
#endif
				{
					char facing[48];
					snprintf( facing, sizeof( facing ), ", facing %.0f", obj->getOrientation() * 180.0f / PI );
					strlcat( modifiers, facing, sizeof( modifiers ) );
					if ( target != nullptr )
					{
						snprintf( facing, sizeof( facing ), ", target at %.0f %.0f", target->getPosition()->x, target->getPosition()->y );
						strlcat( modifiers, facing, sizeof( modifiers ) );
					}
					// each slot's last shot (several turrets firing at once)
					{
						std::string shots;
						for ( Int s = 0; s < WEAPONSLOT_COUNT; ++s )
						{
							const Weapon *sw = obj->getWeaponInWeaponSlot( (WeaponSlotType)s );
							if ( sw == nullptr )
								continue;
							char one[24];
							snprintf( one, sizeof( one ), "%s%c:%d", shots.empty() ? "" : " ", 'A' + s, (int)sw->getLastShotFrame() );
							shots += one;
						}
						if ( shots.find( ' ' ) != std::string::npos )
						{
							strlcat( modifiers, ", slots ", sizeof( modifiers ) );
							strlcat( modifiers, shots.c_str(), sizeof( modifiers ) );
						}
					}
					// (what its AI is doing, and what holds it)
					if ( obj->getAI() != nullptr )
					{
						snprintf( facing, sizeof( facing ), ", ai state %d", (int)obj->getAI()->getCurrentStateID() );
						strlcat( modifiers, facing, sizeof( modifiers ) );
					}
					if ( obj->getContainedBy() != nullptr )
					{
						snprintf( facing, sizeof( facing ), ", inside %s", obj->getContainedBy()->getTemplate()->getName().str() );
						strlcat( modifiers, facing, sizeof( modifiers ) );
					}
					// (its target held by an EMP or a stasis field)
					if ( target != nullptr && ( target->isDisabledByType( DISABLED_EMP ) || target->isDisabledByType( DISABLED_PARALYZED ) ) )
					{
						snprintf( facing, sizeof( facing ), ", target %s", target->isDisabledByType( DISABLED_EMP ) ? "EMP" : "paralyzed" );
						strlcat( modifiers, facing, sizeof( modifiers ) );
					}
					const DamageInfo *own = body->getLastDamageInfo();
					if ( own != nullptr && own->in.m_sourceID != INVALID_ID )
					{
						snprintf( facing, sizeof( facing ), ", hit last %.1f type %d", own->out.m_actualDamageDealt, (int)own->in.m_damageType );
						strlcat( modifiers, facing, sizeof( modifiers ) );
					}
				}
				log( "frame %d: %s #%d at %.0f %.0f, health %.0f/%.0f, target health %.0f (last hit %.1f, type %d, from %d), "
					"shots fired %d, weapon %s, status %d, range %.0f, conditions %s%s%s", (int)s_frame,
					obj->getTemplate()->getName().str(), (int)k, pos->x, pos->y, body->getHealth(), body->getMaxHealth(),
					tb != nullptr ? tb->getHealth() : -1.0f, last != nullptr ? last->out.m_actualDamageDealt : -1.0f,
					last != nullptr ? (int)last->in.m_damageType : -1, last != nullptr ? (int)last->in.m_sourceID : -1,
					w != nullptr ? (int)w->getLastShotFrame() : -1, w != nullptr ? w->getName().str() : "none",
					w != nullptr ? (int)w->getStatus() : -1, w != nullptr ? w->getAttackRange( obj ) : 0.0f, conditions.empty() ? "none" : conditions.c_str(), modifiers,
					obj->testStatus( OBJECT_STATUS_STEALTHED ) ? ", stealthed" : "" );
			}
			// built up by its construction's progress, then sold (unbuilt the same way)
			if ( s_spawnBuildFrames > 0 && obj->isKindOf( KINDOF_STRUCTURE ) && since <= 2 * s_spawnBuildFrames + 1 )
			{
				if ( since == 1 )
				{
					obj->setStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_UNDER_CONSTRUCTION ) );
					obj->clearAndSetModelConditionFlags( MAKE_MODELCONDITION_MASK( MODELCONDITION_AWAITING_CONSTRUCTION ),
						MAKE_MODELCONDITION_MASK2( MODELCONDITION_PARTIALLY_CONSTRUCTED, MODELCONDITION_ACTIVELY_BEING_CONSTRUCTED ) );
				}
				const Int b = s_spawnBuildFrames;
				const Real pct = since <= b ? 100.0f * since / b : 100.0f * ( 2 * b - since ) / b;
				obj->setConstructionPercent( pct < 0.0f ? 0.0f : pct );
				if ( since == b )
				{
					obj->clearStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_UNDER_CONSTRUCTION ) );
					obj->clearModelConditionFlags( MAKE_MODELCONDITION_MASK2( MODELCONDITION_PARTIALLY_CONSTRUCTED, MODELCONDITION_ACTIVELY_BEING_CONSTRUCTED ) );
					obj->setConstructionPercent( CONSTRUCTION_COMPLETE );
				}
				else if ( since == b + b / 4 )
				{
					// sold: Zero Hour unbuilds a sold structure the same way, with SOLD set
					obj->setStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_SOLD ) );
					obj->setModelConditionFlags( MAKE_MODELCONDITION_MASK( MODELCONDITION_PARTIALLY_CONSTRUCTED ) );
				}
			}
			if ( s_spawnDamage && body != nullptr && ( since == 90 || since == 180 || since == 270 ) )
			{
				DamageInfo damage;
				damage.in.m_damageType = DAMAGE_UNRESISTABLE;
				damage.in.m_deathType = ( since == 270 && s_spawnExplode ) ? DEATH_EXPLODED : DEATH_NORMAL;
				damage.in.m_sourceID = INVALID_ID;
				damage.in.m_amount = since == 270 ? body->getMaxHealth() * 2.0f : body->getMaxHealth() * 0.3f;
				obj->attemptDamage( &damage );
			}
		}
	}

	// Tiberium Project @feature -testUI: the command bar driven as a player would (client side, but its
	// commands go to the logic like a player's: not with -testCRC)
	if ( s_uiMouse && TheMouse != nullptr && TheDisplay != nullptr )
		TheMouse->setPosition( (Int)( s_uiMouseX * TheDisplay->getWidth() ), (Int)( s_uiMouseY * TheDisplay->getHeight() ) );
	// press=Layout.wnd:ButtonName: a window's button pressed as a click presses it, in a shell screen too
	for ( size_t n = 0; n < s_uiSteps.size() && TheWindowManager != nullptr; ++n )
	{
		const UIStep &step = s_uiSteps[n];
		// Tiberium Project @feature (the test) keys=Layout.wnd:Name,WHAT: keys sent to a window's input as the keyboard
		// sends them (down, then up): WHAT is digits, or enter, escape or backspace; text=Layout.wnd:Name: a window's text
		if ( step.frame == s_frame && ( step.action == "keys" || step.action == "text" ) )
		{
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			GameWindow *win = f.empty() ? nullptr : TheWindowManager->winGetWindowFromId( nullptr, TheNameKeyGenerator->nameToKey( f[0].c_str() ) );
			if ( win == nullptr )
			{
				log( "frame %d: no window %s", (int)s_frame, f.empty() ? "" : f[0].c_str() );
				s_uiSteps[n].state = 2;
				continue;
			}
			s_uiSteps[n].state = 1;
			if ( step.action == "keys" && f.size() > 1 )
			{
				std::string keys;
				static const UnsignedByte ROW[10] = { KEY_0, KEY_1, KEY_2, KEY_3, KEY_4, KEY_5, KEY_6, KEY_7, KEY_8, KEY_9 };
				if ( f[1] == "enter" )
					keys += (char)KEY_ENTER;
				else if ( f[1] == "escape" )
					keys += (char)KEY_ESC;
				else if ( f[1] == "backspace" )
					keys += (char)KEY_BACKSPACE;
				else
					for ( size_t i = 0; i < f[1].size(); ++i )
						if ( f[1][i] >= '0' && f[1][i] <= '9' )
							keys += (char)ROW[f[1][i] - '0'];
				for ( size_t i = 0; i < keys.size(); ++i )
				{
					TheWindowManager->winSendInputMsg( win, GWM_CHAR, (UnsignedByte)keys[i], KEY_STATE_DOWN );
					TheWindowManager->winSendInputMsg( win, GWM_CHAR, (UnsignedByte)keys[i], KEY_STATE_UP );
				}
				log( "frame %d: keys %s sent to %s", (int)s_frame, f[1].c_str(), f[0].c_str() );
			}
			else
			{
				AsciiString text;
				text.translate( win->winGetText() );
				log( "frame %d: %s reads '%s'%s", (int)s_frame, f[0].c_str(), text.str(), win->winIsHidden() ? " (hidden)" : "" );
			}
			continue;
		}
		if ( step.frame != s_frame || step.action != "press" )
			continue;
		GameWindow *win = TheWindowManager->winGetWindowFromId( nullptr, TheNameKeyGenerator->nameToKey( step.arg.c_str() ) );
		if ( win != nullptr && win->winGetOwner() != nullptr )
		{
			TheWindowManager->winSendSystemMsg( win->winGetOwner(), GBM_SELECTED, (WindowMsgData)win, win->winGetWindowId() );
			log( "frame %d: pressed %s", (int)s_frame, step.arg.c_str() );
			s_uiSteps[n].state = 1;
		}
		else
		{
			log( "frame %d: no window %s to press", (int)s_frame, step.arg.c_str() );
			s_uiSteps[n].state = 2;
		}
	}
	for ( size_t n = 0; n < s_uiSteps.size() && inGame; ++n )
	{
		const UIStep &step = s_uiSteps[n];
		if ( step.frame != s_frame )
			continue;
		const Bool shellStep = step.action == "press" || step.action == "keys" || step.action == "text";	// Tiberium Project (15.13) the loop above's
		if ( !shellStep )
			s_uiSteps[n].state = 1;
		Bool taken = TRUE;	// Tiberium Project @bugfix (whether the first chain of steps below took it)
		if ( step.action == "select" && TheInGameUI != nullptr && TheGameLogic != nullptr )
		{
			TheInGameUI->deselectAllDrawables();
			GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_CREATE_SELECTED_GROUP_NO_SOUND );
			msg->appendBooleanArgument( TRUE );
			const Int only = step.arg.empty() ? -1 : atoi( step.arg.c_str() );
			Int picked = 0;
			if ( step.arg.compare( 0, 5, "name:" ) == 0 )
			{
				// "select=name:Template": every one of the local player's objects of that kind (what an ability made)
				const std::string kind = step.arg.substr( 5 );
				for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
				{
					if ( obj->getDrawable() == nullptr || obj->getControllingPlayer() != ThePlayerList->getLocalPlayer()
						|| obj->getTemplate()->getName().compareNoCase( kind.c_str() ) != 0 )
						continue;
					TheInGameUI->selectDrawable( obj->getDrawable() );
					msg->appendObjectIDArgument( obj->getID() );
					++picked;
				}
			}
			// Tiberium Project @feature (the test, 15.12) "select=k,j,...": those spawned objects together
			std::vector<Int> some;
			if ( step.arg.find( ',' ) != std::string::npos )
				for ( const std::string &one : split( step.arg.c_str(), ',' ) )
					some.push_back( atoi( one.c_str() ) );
			for ( size_t k = 0; k < s_spawned.size() && step.arg.compare( 0, 5, "name:" ) != 0; ++k )
			{
				Object *obj = TheGameLogic->findObjectByID( s_spawned[k] );
				if ( obj == nullptr || obj->getDrawable() == nullptr || ( some.empty() && only >= 0 && (Int)k != only )
					|| ( !some.empty() && std::find( some.begin(), some.end(), (Int)k ) == some.end() ) )
					continue;
				TheInGameUI->selectDrawable( obj->getDrawable() );
				msg->appendObjectIDArgument( obj->getID() );
				++picked;
			}
			log( "frame %d: ui: selected %d", (int)s_frame, (int)picked );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "toggle" && TheGameLogic != nullptr && TheThingFactory != nullptr )
		{
			// Tiberium Project @feature (the test) "toggle=Template": the first object of that template, any player's
			// (an AI's too), switches each of its toggles (ToggleAbilityUpdate: a C&C4 unit burrowing)
			const ThingTemplate *tmpl = TheThingFactory->findTemplate( step.arg.c_str() );
			Object *found = nullptr;
			for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr && found == nullptr; obj = obj->getNextObject() )
				if ( tmpl != nullptr && obj->getTemplate()->isEquivalentTo( tmpl ) && !obj->isEffectivelyDead() )
					found = obj;
			Int switched = 0;
			static const NameKeyType key = NAMEKEY( "ToggleAbilityUpdate" );
			for ( BehaviorModule **m = found != nullptr ? found->getBehaviorModules() : nullptr; m != nullptr && *m != nullptr; ++m )
			{
				if ( (*m)->getModuleNameKey() != key )
					continue;
				ToggleAbilityUpdate *t = static_cast<ToggleAbilityUpdate *>( *m );
				const SpecialPowerTemplate *sp = t->friend_getSpecialPowerTemplate();
				if ( t->initiateIntentToDoSpecialPower( sp, nullptr, nullptr, nullptr, 0 ) )
					++switched;
			}
			log( "frame %d: ui: toggle %s: %d switched%s", (int)s_frame, step.arg.c_str(), (int)switched, found == nullptr ? " (none found)" : "" );
		}
#endif
		else if ( step.action == "vet" && TheGameLogic != nullptr )
		{
			// the spawned objects' ranks; Tiberium Project @feature (the test) and their experience points, and each player's
			// General's points (a kill's worth: 4/12, a decommissioned unit's)
			std::string ranks;
			for ( size_t k = 0; k < s_spawned.size(); ++k )
			{
				Object *obj = TheGameLogic->findObjectByID( s_spawned[k] );
				char one[64];
				snprintf( one, sizeof( one ), " %d:%d", (int)k, obj != nullptr && obj->getExperienceTracker() != nullptr ? (int)obj->getVeterancyLevel() : -1 );
				ranks += one;
				if ( obj != nullptr && obj->getExperienceTracker() != nullptr )
				{
					snprintf( one, sizeof( one ), "(%d xp)", (int)obj->getExperienceTracker()->getCurrentExperience() );
					ranks += one;
				}
			}
			std::string points;
			for ( Int i = 0; ThePlayerList != nullptr && i < ThePlayerList->getPlayerCount(); ++i )
			{
				const Player *p = ThePlayerList->getNthPlayer( i );
				if ( p == nullptr || !p->isPlayableSide() )
					continue;
				char one[64];
				snprintf( one, sizeof( one ), " %d:%d", (int)i, (int)p->getSkillPoints() );
				points += one;
			}
			log( "frame %d: ui: ranks%s; General's points%s", (int)s_frame, ranks.c_str(), points.c_str() );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "rankup" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "rankup=k[,levels]": the k-th spawned object gains the experience of that many
			// ranks (1 when left out), as kills give it (its promotion's marks: C&C4's badge, "+1 Rank" and rank icon)
			Int k = -1, levels = 1;
			sscanf( step.arg.c_str(), "%d,%d", &k, &levels );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			ExperienceTracker *xp = obj != nullptr ? obj->getExperienceTracker() : nullptr;
			const Int before = xp != nullptr ? (Int)obj->getVeterancyLevel() : -1;
			const Bool gained = xp != nullptr && xp->gainExpForLevel( levels, FALSE );
			log( "frame %d: ui: rankup %s: %s, rank %d to %d", (int)s_frame, step.arg.c_str(),
				obj == nullptr ? "none" : ( gained ? "gained" : "not trainable" ), before, xp != nullptr ? (Int)obj->getVeterancyLevel() : -1 );
		}
#endif
		else if ( step.action == "neutral" && TheGameLogic != nullptr && ThePlayerList != nullptr && ThePlayerList->getNeutralPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test) "neutral=k": the k-th spawned object given to no one (a civilian building, a
			// passer-by: a booby trap goes off for them)
			const Int k = atoi( step.arg.c_str() );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			if ( obj != nullptr )
				obj->setTeam( ThePlayerList->getNeutralPlayer()->getDefaultTeam() );
			log( "frame %d: ui: neutral %s%s", (int)s_frame, step.arg.c_str(), obj != nullptr ? "" : " (no such object)" );
		}
		else if ( step.action == "obstacle" && TheGameLogic != nullptr && TheAI != nullptr && TheAI->pathfinder() != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12) "obstacle=k,j,...": those spawned objects put in the pathfinder's map,
			// as a structure built in the game is (spawned ones are not: units walked through them, and nothing stood beside
			// them for cover)
			Int n = 0;
			for ( const std::string &part : split( step.arg.c_str(), ',' ) )
			{
				const Int k = atoi( part.c_str() );
				Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
				if ( obj == nullptr )
					continue;
				TheAI->pathfinder()->addObjectToPathfindMap( obj );
				++n;
			}
			log( "frame %d: ui: obstacle %s: %d in the pathfinder's map", (int)s_frame, step.arg.c_str(), (int)n );
		}
		else if ( step.action == "power" && step.arg.empty() && ThePlayerList != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12) "power": each match player's power, what its power plants give and its
			// structures take, and whether it has enough (its powered structures shut down when not). Tiberium Project
			// @bugfix (the test, 4/12) with no argument only: "power=Button,..." is the selection's special power, below
			for ( Int n = 0; n < ThePlayerList->getPlayerCount(); ++n )
			{
				Player *p = ThePlayerList->getNthPlayer( n );
				if ( p == nullptr || p == ThePlayerList->getNeutralPlayer() || p->getPlayerTemplate() == nullptr )
					continue;
				const Energy *e = p->getEnergy();
				if ( e->getProduction() == 0 && e->getConsumption() == 0 && p != ThePlayerList->getLocalPlayer() )
					continue;
				log( "frame %d: ui: power: player %d%s gives %d, takes %d, %s", (int)s_frame, (int)p->getPlayerIndex(),
					p == ThePlayerList->getLocalPlayer() ? " (local)" : "", (int)e->getProduction(), (int)e->getConsumption(),
					e->hasSufficientPower() ? "enough" : "short" );
			}
		}
		else if ( step.action == "attitude" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12) "attitude=k,NAME": the k-th spawned object's attitude, as a map script sets
			// a team's (SLEEP, PASSIVE, NORMAL, ALERT, AGGRESSIVE: a computer player's unit that sleeps takes no targets and
			// stays put; a human player's units ignore it)
			static const char *const names[] = { "SLEEP", "PASSIVE", "NORMAL", "ALERT", "AGGRESSIVE" };
			Int k = -1;
			char name[32] = "";
			sscanf( step.arg.c_str(), "%d,%31s", &k, name );
			Int attitude = -3;
			for ( Int i = 0; i < 5; ++i )
				if ( strcmp( name, names[ i ] ) == 0 )
					attitude = i - 2;
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			AIUpdateInterface *ai = obj != nullptr ? obj->getAI() : nullptr;
			if ( ai != nullptr && attitude >= -2 )
				ai->setAttitude( (AttitudeType)attitude );
			log( "frame %d: ui: attitude %s%s", (int)s_frame, step.arg.c_str(),
				attitude < -2 ? " (no such attitude)" : ai == nullptr ? " (no such unit)" : "" );
		}
		else if ( step.action == "add" && TheThingFactory != nullptr && TheGameLogic != nullptr && ThePlayerList != nullptr
			&& ThePlayerList->getLocalPlayer() != nullptr && TheTacticalView != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12) "add=Template,dx,dy[,foe]": one more object at dx,dy from the view's
			// centre, the local player's or, with foe, the first computer enemy's (else the first other player's, made enemies
			// both ways), added to the spawned objects (later steps name it by its number): fights and passers-by placed apart
			char name[128] = { 0 };
			char owner[16] = { 0 };
			float dx = 0.0f, dy = 0.0f;
			sscanf( step.arg.c_str(), "%127[^,],%f,%f,%15s", name, &dx, &dy, owner );
			Player *ours = ThePlayerList->getLocalPlayer();
			Player *whose = ours;
			if ( strcmp( owner, "foe" ) == 0 )
			{
				whose = nullptr;
				for ( Int pass = 0; pass < 2 && whose == nullptr; ++pass )
					for ( Int n = 0; n < ThePlayerList->getPlayerCount() && whose == nullptr; ++n )
					{
						Player *candidate = ThePlayerList->getNthPlayer( n );
						if ( candidate == nullptr || candidate == ours || candidate == ThePlayerList->getNeutralPlayer()
							|| candidate->getDefaultTeam() == nullptr || !candidate->isPlayerActive() )
							continue;
						if ( pass == 0 && ( candidate->getPlayerType() != PLAYER_COMPUTER
							|| candidate->getRelationship( ours->getDefaultTeam() ) != ENEMIES ) )
							continue;
						whose = candidate;
					}
				if ( whose != nullptr )
				{
					whose->setPlayerRelationship( ours, ENEMIES );
					ours->setPlayerRelationship( whose, ENEMIES );
				}
			}
			const ThingTemplate *tmpl = TheThingFactory->findTemplate( name );
			Object *obj = tmpl != nullptr && whose != nullptr ? makeAsInLogicFrame( tmpl, whose->getDefaultTeam() ) : nullptr;
			if ( obj != nullptr )
			{
				Coord3D p = TheTacticalView->getPosition();
				p.x += dx;
				p.y += dy;
				p.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f;
				obj->setPosition( &p );
				obj->setOrientation( PI * 0.5f );
				for ( BehaviorModule **m = obj->getBehaviorModules(); *m != nullptr; ++m )
				{
					CreateModuleInterface *create = (*m)->getCreate();
					if ( create != nullptr )
						create->onBuildComplete();
				}
				s_spawned.push_back( obj->getID() );
			}
			log( "frame %d: ui: add %s: %s", (int)s_frame, step.arg.c_str(), obj == nullptr ? "(no such object or owner)"
				: whose == ours ? "mine" : whose->getSide().str() );
			if ( obj != nullptr )
			{
				Region3D extent;
				if ( TheTerrainLogic != nullptr )
					TheTerrainLogic->getExtent( &extent );
				log( "frame %d: ui: add: object %d at %.0f,%.0f (the map %.0f to %.0f, %.0f to %.0f)", (int)s_frame, (int)s_spawned.size() - 1,
					obj->getPosition()->x, obj->getPosition()->y, extent.lo.x, extent.hi.x, extent.lo.y, extent.hi.y );
			}
		}
#if RTS_ZEROHOUR
		else if ( step.action == "cp" && ThePlayerList != nullptr )
		{
			// Tiberium Project @feature (the test) "cp": each player's command points in use (living and queued) of its cap
			std::string line;
			for ( Int i = 0; i < ThePlayerList->getPlayerCount(); ++i )
			{
				const Player *p = ThePlayerList->getNthPlayer( i );
				if ( p == nullptr || !p->hasCommandPoints() )
					continue;
				char one[ 64 ];
				snprintf( one, sizeof( one ), " p%d %d/%d", (int)p->getPlayerIndex(), (int)p->getCommandPointsUsed(), (int)p->getCommandPointCap() );
				line += one;
			}
			log( "frame %d: ui: command points%s", (int)s_frame, line.empty() ? " (no player has a cap)" : line.c_str() );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "cpcost" && TheThingFactory != nullptr )
		{
			// Tiberium Project @feature (the test) "cpcost=A,B,...": what one of each kind costs in command points (its own, or
			// by size with the mod's CommandPointsBySize)
			std::string line;
			for ( const std::string &name : split( step.arg.c_str(), ',' ) )
			{
				const ThingTemplate *t = TheThingFactory->findTemplate( name.c_str() );
				char one[ 160 ];
				snprintf( one, sizeof( one ), " %s %d", name.c_str(), t != nullptr ? (int)t->getCommandPoints() : -1 );
				line += one;
			}
			log( "frame %d: ui: cpcost%s", (int)s_frame, line.c_str() );
		}
#endif
		else if ( step.action == "hitches" )
		{
			// Tiberium Project @feature (the test) "hitches=MS": from now on, each logic frame over MS ms is written with its
			// stages' times (0: off)
			s_hitchMs = atof( step.arg.c_str() );
			log( "frame %d: ui: hitches over %.1f ms", (int)s_frame, s_hitchMs );
		}
		else if ( step.action == "logictime" && ThePlayerList != nullptr && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "logictime": the logic's mean and longest frame since the last such step,
			// with the objects there are and each player's units (what the simulation carries)
			Int objects = 0;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr; o = o->getNextObject() )
				++objects;
			log( "frame %d: ui: logic %d frames, mean %.3f ms, longest %.3f ms (logic frame %u), %d over 30 ms; %d objects", (int)s_frame,
				(int)s_logicFrames, s_logicFrames > 0 ? s_logicTotalMs / s_logicFrames : 0.0, s_logicMaxMs, (unsigned)s_logicMaxFrame,
				(int)s_logicOver, (int)objects );
			s_logicTotalMs = s_logicMaxMs = 0.0;
			s_logicFrames = 0;
			s_logicOver = 0;
		}
#if RTS_ZEROHOUR
		else if ( step.action == "army" && ThePlayerList != nullptr && TheGameLogic != nullptr && TheTerrainLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "army=N,Template[,spacing]": every match player (a playable side, not an
			// observer) given N of that kind in a square about its own objects' middle, all sent to attack-move to the map's
			// middle: armies of a set size for the simulation's cost, apart from what the AI would build
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const Int n = f.empty() ? 0 : atoi( f[0].c_str() );
			const ThingTemplate *tmpl = f.size() > 1 ? TheThingFactory->findTemplate( f[1].c_str() ) : nullptr;
			const Real spacing = f.size() > 2 ? (Real)atof( f[2].c_str() ) : 40.0f;
			Region3D extent;
			TheTerrainLogic->getExtent( &extent );
			Coord3D middle;
			middle.x = ( extent.lo.x + extent.hi.x ) * 0.5f;
			middle.y = ( extent.lo.y + extent.hi.y ) * 0.5f;
			middle.z = TheTerrainLogic->getGroundHeight( middle.x, middle.y );
			Int players = 0, made = 0;
			for ( Int i = 0; i < ThePlayerList->getPlayerCount() && tmpl != nullptr && n > 0; ++i )
			{
				Player *p = ThePlayerList->getNthPlayer( i );
				const PlayerTemplate *pt = p != nullptr ? p->getPlayerTemplate() : nullptr;
				if ( p == nullptr || p == ThePlayerList->getNeutralPlayer() || pt == nullptr || !pt->isPlayableSide() || pt->isObserver()
					|| p->getDefaultTeam() == nullptr )
					continue;
				Real sx = 0.0f, sy = 0.0f;
				Int owned = 0;
				for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr; o = o->getNextObject() )
				{
					if ( o->getControllingPlayer() != p )
						continue;
					sx += o->getPosition()->x;
					sy += o->getPosition()->y;
					++owned;
				}
				if ( owned == 0 )
					continue;
				++players;
				const Int side = (Int)ceilf( sqrtf( (Real)n ) );
				for ( Int k = 0; k < n; ++k )
				{
					Coord3D at;
					at.x = sx / owned + ( ( k % side ) - side * 0.5f ) * spacing;
					at.y = sy / owned + ( ( k / side ) - side * 0.5f ) * spacing;
					at.z = TheTerrainLogic->getGroundHeight( at.x, at.y );
					Object *obj = makeAsInLogicFrame( tmpl, p->getDefaultTeam() );
					if ( obj == nullptr )
						continue;
					obj->setPosition( &at );
					if ( obj->getAIUpdateInterface() != nullptr )
						obj->getAIUpdateInterface()->aiAttackMoveToPosition( &middle, NO_MAX_SHOTS_LIMIT, CMD_FROM_SCRIPT );
					++made;
				}
			}
			log( "frame %d: ui: army %d %s for each of %d players (%d made), sent to %.0f %.0f", (int)s_frame, (int)n,
				tmpl != nullptr ? tmpl->getName().str() : "(no such kind)", (int)players, (int)made, middle.x, middle.y );
		}
		else if ( step.action == "pupgrades" && ThePlayerList != nullptr && TheGameLogic != nullptr && TheUpgradeCenter != nullptr )
		{
			// Tiberium Project @feature (the test) "pupgrades=Upgrade[,Upgrade...]": every match player (a playable side, not
			// an observer) given each upgrade: a player upgrade complete, an object upgrade on each of its objects (the
			// abilities an upgrade opens, for an audit of the AI's use of them)
			std::vector<std::string> names = split( step.arg.c_str(), ',' );
			Int given = 0, unknown = 0;
			for ( size_t u = 0; u < names.size(); ++u )
			{
				const UpgradeTemplate *up = TheUpgradeCenter->findUpgrade( AsciiString( names[u].c_str() ) );
				if ( up == nullptr )
				{
					++unknown;
					continue;
				}
				for ( Int i = 0; i < ThePlayerList->getPlayerCount(); ++i )
				{
					Player *p = ThePlayerList->getNthPlayer( i );
					const PlayerTemplate *pt = p != nullptr ? p->getPlayerTemplate() : nullptr;
					if ( p == nullptr || p == ThePlayerList->getNeutralPlayer() || pt == nullptr || !pt->isPlayableSide() || pt->isObserver() )
						continue;
					if ( up->getUpgradeType() == UPGRADE_TYPE_PLAYER )
					{
						if ( !p->hasUpgradeComplete( up ) )
						{
							p->addUpgrade( up, UPGRADE_STATUS_COMPLETE );
							++given;
						}
						continue;
					}
					for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr; o = o->getNextObject() )
						if ( o->getControllingPlayer() == p && !o->hasUpgrade( up ) )
						{
							o->giveUpgrade( up );
							++given;
						}
				}
			}
			log( "frame %d: ui: pupgrades %d given (%d names, %d unknown)", (int)s_frame, (int)given, (int)names.size(), (int)unknown );
		}
#endif
		else if ( step.action == "status" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "status=k,NAME": the k-th spawned object given that status (a decoy's
			// CLONED: what leaves copies out)
			Int k = -1;
			char name[ 64 ] = { 0 };
			sscanf( step.arg.c_str(), "%d,%63s", &k, name );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			const Int bit = ObjectStatusMaskType::getSingleBitFromName( name );
			if ( obj != nullptr && bit >= 0 )
				obj->setStatus( MAKE_OBJECT_STATUS_MASK( (ObjectStatusTypes)bit ) );
			log( "frame %d: ui: status %s%s", (int)s_frame, step.arg.c_str(), obj == nullptr ? " (no such object)" : bit < 0 ? " (no such status)" : "" );
		}
		else if ( step.action == "disable" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "disable=k,EMP|PARALYZED,ms": the k-th spawned object disabled that way
			// for so long (an EMP's, a stasis field's)
			Int k = -1, ms = 0;
			char name[ 32 ] = { 0 };
			sscanf( step.arg.c_str(), "%d,%31[^,],%d", &k, name, &ms );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			const DisabledType type = strcmp( name, "PARALYZED" ) == 0 ? DISABLED_PARALYZED : DISABLED_EMP;
			if ( obj != nullptr )
				obj->setDisabledUntil( type, TheGameLogic->getFrame() + (UnsignedInt)( ms * LOGICFRAMES_PER_SECOND / 1000 ) );
			log( "frame %d: ui: disable %s%s", (int)s_frame, step.arg.c_str(), obj == nullptr ? " (no such object)" : "" );
		}
		else if ( step.action == "save" && TheGameState != nullptr && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "save=<name>": the game saved as <name>.sav in the save folder, to be
			// loaded with -loadsave <name>.sav (the round trip: the reloaded game's CRC against the one that went on)
			const std::string file = step.arg.empty() ? std::string( "tibtest.sav" ) : step.arg + ".sav";
			const SaveResult r = TheGameState->saveGame( AsciiString( file.c_str() ), UnicodeString( L"Tiberium test" ), SAVE_FILE_TYPE_NORMAL );
			log( "frame %d: ui: saved %s at logic frame %u (code %d)", (int)s_frame, file.c_str(), (unsigned)TheGameLogic->getFrame(), (int)r.saveCode );
			s_stateBlocksNow = TRUE;
		}
		else if ( step.action == "presave" )
		{
			// Tiberium Project @feature (the test, 15.12) "presave=<name>": saved as save= does, but before the next logic frame,
			// once the commands the steps gave have reached the command list (a save from the menu while orders wait: the logic
			// runs less often than the frames are drawn, and a paused game gathers them)
			s_preSave = step.arg.empty() ? std::string( "tibtest.sav" ) : step.arg + ".sav";
			log( "frame %d: ui: save %s before the next logic frame", (int)s_frame, s_preSave.c_str() );
		}
		else if ( step.action == "squad" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "squad=k,j,...": those spawned objects one squad, as a factory's batch is
			// (Kane's Wrath's squads: one leader for them all, BannerCarrierUpdate)
			ObjectID squad = INVALID_ID;
			Int n = 0;
			for ( const std::string &part : split( step.arg.c_str(), ',' ) )
			{
				const Int k = atoi( part.c_str() );
				Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
				if ( obj == nullptr )
					continue;
				if ( squad == INVALID_ID )
					squad = obj->getID();
				BannerCarrierUpdate::joinSquad( obj, squad );
				++n;
			}
			log( "frame %d: ui: squad of %d", (int)s_frame, (int)n );
		}
#if RTS_ZEROHOUR
		else if ( ( step.action == "squadrank" || step.action == "squadupgrade" ) && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12) "squadrank=k,level": the k-th spawned squad's first soldier made that
			// rank (the squad takes the highest of its soldiers'); "squadupgrade=k,Upgrade[,give]": how many of its soldiers
			// have that object upgrade (with give: given to each first)
			char name[128] = "";
			char give[16] = "";
			Int k = -1, level = 0;
			if ( step.action == "squadrank" )
				sscanf( step.arg.c_str(), "%d,%d", &k, &level );
			else
				sscanf( step.arg.c_str(), "%d,%127[^,],%15s", &k, name, give );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			SquadUpdate *su = SquadUpdate::getSquadUpdate( obj );
			std::vector<Object *> soldiers;
			if ( su != nullptr )
				su->getSoldiers( soldiers );
			if ( step.action == "squadrank" )
			{
				if ( !soldiers.empty() && soldiers[0]->getExperienceTracker() != nullptr )
					soldiers[0]->getExperienceTracker()->setVeterancyLevel( (VeterancyLevel)level, FALSE );
				log( "frame %d: ui: squadrank %s%s", (int)s_frame, step.arg.c_str(), soldiers.empty() ? " (no soldier)" : "" );
			}
			else
			{
				const UpgradeTemplate *up = TheUpgradeCenter != nullptr ? TheUpgradeCenter->findUpgrade( AsciiString( name ) ) : nullptr;
				Int have = 0;
				for ( size_t i = 0; i < soldiers.size() && up != nullptr; ++i )
				{
					if ( strcmp( give, "give" ) == 0 && !soldiers[i]->hasUpgrade( up ) )
						soldiers[i]->giveUpgrade( up );
					if ( soldiers[i]->hasUpgrade( up ) )
						++have;
				}
				log( "frame %d: ui: squadupgrade %s: %d of %d soldiers%s", (int)s_frame, step.arg.c_str(), (int)have,
					(int)soldiers.size(), up != nullptr ? "" : " (no such upgrade)" );
			}
		}
		else if ( ( step.action == "squads" || step.action == "squadkill" || step.action == "squadhurt" ) && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12) "squads": every squad: its player, strength, reinforcement (what holds
			// it, the next soldier's progress, the structure that has it) and its player's money; "squadkill=k,n": n of the
			// k-th spawned object's squad's soldiers killed (the k-th a squad or one of its soldiers), the last places first;
			// "squadhurt=k,amount": its first soldier hurt that much (by nobody)
			if ( step.action == "squadhurt" )
			{
				Int k = -1;
				Real amount = 0.0f;
				char all[8] = "";
				sscanf( step.arg.c_str(), "%d,%f,%7s", &k, &amount, all );
				Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
				Object *squad = SquadUpdate::getSquadUpdate( obj ) != nullptr ? obj : SquadUpdate::getSquadOf( obj );
				SquadUpdate *su = SquadUpdate::getSquadUpdate( squad );
				std::vector<Object *> soldiers;
				if ( su != nullptr )
					su->getSoldiers( soldiers );
				// (",all": every soldier of it)
				for ( size_t i = 0; i < soldiers.size() && ( i == 0 || strcmp( all, "all" ) == 0 ); ++i )
				{
					DamageInfo damage;
					damage.in.m_amount = amount;
					damage.in.m_damageType = DAMAGE_EXPLOSION;
					damage.in.m_deathType = DEATH_NORMAL;
					damage.in.m_sourceID = INVALID_ID;
					soldiers[i]->attemptDamage( &damage );
				}
				log( "frame %d: ui: squadhurt %s%s", (int)s_frame, step.arg.c_str(), soldiers.empty() ? " (no soldier)" : "" );
			}
			else if ( step.action == "squadkill" )
			{
				Int k = -1, n = 0;
				sscanf( step.arg.c_str(), "%d,%d", &k, &n );
				Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
				Object *squad = SquadUpdate::getSquadUpdate( obj ) != nullptr ? obj : SquadUpdate::getSquadOf( obj );
				SquadUpdate *su = SquadUpdate::getSquadUpdate( squad );
				Int killed = 0;
				if ( su != nullptr )
				{
					std::vector<Object *> soldiers;
					su->getSoldiers( soldiers );
					for ( Int i = (Int)soldiers.size() - 1; i >= 0 && killed < n; --i, ++killed )
						soldiers[i]->kill();
				}
				log( "frame %d: ui: squadkill %s: %d killed", (int)s_frame, step.arg.c_str(), (int)killed );
			}
			else
			{
				for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr; o = o->getNextObject() )
				{
					const SquadUpdate *su = SquadUpdate::getSquadUpdate( o );
					if ( su == nullptr || o->isEffectivelyDead() )
						continue;
					const ObjectID by = su->getReinforcer();
					const Object *at = by != INVALID_ID ? TheGameLogic->findObjectByID( by ) : nullptr;
					const Player *p = o->getControllingPlayer();
					// (its soldiers' ranks, the lowest and the highest, and where it stands)
					std::vector<Object *> soldiers;
					su->getSoldiers( soldiers );
					Int lo = 9, hi = -1;
					for ( size_t i = 0; i < soldiers.size(); ++i )
					{
						lo = min( lo, (Int)soldiers[i]->getVeterancyLevel() );
						hi = max( hi, (Int)soldiers[i]->getVeterancyLevel() );
					}
					log( "frame %d: ui: squad %u %s of %d: %d/%d %s %d%% by %s %u, cost %d, vet %d (soldiers %d-%d, %d out), at %d %d, money %u", (int)s_frame,
						(unsigned)o->getID(), o->getTemplate()->getName().str(), p != nullptr ? (int)p->getPlayerIndex() : -1,
						(int)su->getStrength(), (int)su->getCapacity(), SquadUpdate::getReinforceStatusName( su->getReinforceStatus() ),
						REAL_TO_INT( su->getReinforceProgress() * 100.0f ), at != nullptr ? at->getTemplate()->getName().str() : "-",
						(unsigned)by, (int)su->getReinforceCost( p ), (int)o->getVeterancyLevel(), lo, hi, (int)soldiers.size(),
						REAL_TO_INT( o->getPosition()->x ), REAL_TO_INT( o->getPosition()->y ),
						p != nullptr ? (unsigned)p->getMoney()->countMoney() : 0u );
				}
			}
		}
		else if ( step.action == "cover" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12) "cover=k": the k-th spawned object's cover (each of its squad's
			// soldiers when it is a squad or one of them; "cover=all": every object that takes cover): its state, the
			// IN_COVER status, where it stands and faces, its spot, the cover beside it and what its modifiers make of the
			// damage it takes and of what pins it down
			std::vector<Object *> who;
			if ( step.arg == "all" )
			{
				for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr; o = o->getNextObject() )
					if ( FindCoverBehavior::find( o ) != nullptr && !o->isEffectivelyDead() )
						who.push_back( o );
			}
			else
			{
				const Int k = atoi( step.arg.c_str() );
				Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
				Object *squad = SquadUpdate::getSquadUpdate( obj ) != nullptr ? obj : SquadUpdate::getSquadOf( obj );
				SquadUpdate *su = SquadUpdate::getSquadUpdate( squad );
				if ( su != nullptr )
					su->getSoldiers( who );
				else if ( obj != nullptr )
					who.push_back( obj );
			}
			static const char *const stateNames[] = { "none", "heading", "in cover" };
			for ( size_t i = 0; i < who.size(); ++i )
			{
				const Object *o = who[i];
				const FindCoverBehavior *fc = FindCoverBehavior::find( o );
				const Int state = fc != nullptr ? (Int)fc->getCoverState() : -1;
				const Object *cover = fc != nullptr && fc->getCoverID() != INVALID_ID ? TheGameLogic->findObjectByID( fc->getCoverID() ) : nullptr;
				const AIUpdateInterface *ai = o->getAI();
				static const NameKeyType suppressionKey = NAMEKEY( "SuppressionUpdate" );
				const SuppressionUpdate *sup = (const SuppressionUpdate *)o->findUpdateModule( suppressionKey );
				const Coord3D *goal = ai != nullptr ? ai->getGoalPosition() : nullptr;
				log( "frame %d: cover #%u %s: %s%s at %.1f %.1f facing %.2f (goal %.1f %.1f); spot %.1f %.1f facing %.2f; cover #%u %s; armor %.2f, suppressability %.2f; health %.1f%s%s",
					(int)s_frame, (unsigned)o->getID(), o->getTemplate()->getName().str(),
					fc == nullptr ? "no FindCoverBehavior" : stateNames[state], o->testStatus( OBJECT_STATUS_IN_COVER ) ? " (IN_COVER)" : "",
					o->getPosition()->x, o->getPosition()->y, o->getOrientation(), goal != nullptr ? goal->x : 0.0f, goal != nullptr ? goal->y : 0.0f,
					fc != nullptr ? fc->getSpot().x : 0.0f, fc != nullptr ? fc->getSpot().y : 0.0f, fc != nullptr ? fc->getFacing() : 0.0f,
					cover != nullptr ? (unsigned)cover->getID() : 0u, cover != nullptr ? cover->getTemplate()->getName().str() : "-",
					o->getAttributeModifierScalar( MODIFIER_ARMOR ), o->getAttributeModifierScalar( MODIFIER_SUPPRESSABILITY ),
					o->getBodyModule() != nullptr ? o->getBodyModule()->getHealth() : 0.0f,
					sup != nullptr && sup->isSuppressed() ? ", suppressed" : "", ai != nullptr && ai->isIdle() ? ", idle" : "" );
			}
			if ( who.empty() )
				log( "frame %d: cover %s: no such object", (int)s_frame, step.arg.c_str() );
		}
		else if ( step.action == "cells" && TheGameLogic != nullptr && TheAI != nullptr && TheAI->pathfinder() != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12) "cells=k": the pathfinder's cells the k-th spawned object holds where
			// it stands and where it goes (the cells round it with it as their unit; 03.10), and its own cell and goal cell;
			// for a squad (or one of its soldiers) the squad and each soldier, with how far a soldier stands from its place
			const Int k = atoi( step.arg.c_str() );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			Object *squad = SquadUpdate::getSquadUpdate( obj ) != nullptr ? obj : SquadUpdate::getSquadOf( obj );
			const SquadUpdate *su = SquadUpdate::getSquadUpdate( squad );
			std::vector<Object *> who;
			if ( su != nullptr )
			{
				who.push_back( squad );
				std::vector<Object *> soldiers;
				su->getSoldiers( soldiers );
				who.insert( who.end(), soldiers.begin(), soldiers.end() );
			}
			else if ( obj != nullptr )
				who.push_back( obj );
			Pathfinder *pf = TheAI->pathfinder();
			for ( size_t i = 0; i < who.size(); ++i )
			{
				const Object *o = who[i];
				const AIUpdateInterface *ai = o->getAI();
				ICoord2D at;
				pf->worldToCell( o->getPosition(), &at );
				const ICoord2D none = { -1, -1 };
				const ICoord2D cur = ai != nullptr ? *ai->getCurPathfindCell() : none;
				const ICoord2D goal = ai != nullptr ? *ai->getPathfindGoalCell() : none;
				// (round where it stands and round its goal cell: a goal may be far off)
				Int pos = 0, goals = 0;
				const ICoord2D centers[2] = { at, goal };
				for ( Int c = 0; c < 2; ++c )
				{
					if ( centers[c].x < 0 || ( c == 1 && abs( goal.x - at.x ) <= 16 && abs( goal.y - at.y ) <= 16 ) )
						continue;
					for ( Int x = centers[c].x - 8; x <= centers[c].x + 8; ++x )
						for ( Int y = centers[c].y - 8; y <= centers[c].y + 8; ++y )
						{
							PathfindCell *cell = pf->getCell( o->getLayer(), x, y );
							if ( cell == nullptr )
								continue;
							pos += cell->getPosUnit() == o->getID() ? 1 : 0;
							goals += cell->getGoalUnit() == o->getID() ? 1 : 0;
						}
				}
				char place[64] = "";
				Coord3D spot;
				if ( su != nullptr && o != squad && su->getPlaceOf( o, &spot ) )
				{
					const Real dx = spot.x - o->getPosition()->x, dy = spot.y - o->getPosition()->y;
					snprintf( place, sizeof( place ), "; %.1f from its place %.1f %.1f", WWMath::Sqrt( dx * dx + dy * dy ), spot.x, spot.y );
				}
				log( "frame %d: cells #%u %s at %.1f %.1f (cell %d %d, layer %d): holds %d where it stands, %d as its goal; its cell %d %d, goal cell %d %d%s; AI state %d%s%s%s%s",
					(int)s_frame, (unsigned)o->getID(), o->getTemplate()->getName().str(), o->getPosition()->x, o->getPosition()->y,
					(int)at.x, (int)at.y, (int)o->getLayer(), (int)pos, (int)goals, (int)cur.x, (int)cur.y, (int)goal.x, (int)goal.y,
					ai != nullptr && !ai->holdsPathfindCells() ? "; holds none by its module" : "", ai != nullptr ? (int)ai->getAIStateType() : -1,
					ai != nullptr && ai->isIdle() ? ", idle" : "", ai != nullptr && ai->isMoving() ? ", moving" : "",
					ai != nullptr && ai->isBlockedAndStuck() ? ", stuck" : "", place );
				if ( ai != nullptr && !ai->isIdle() )
				{
					// (moving: its goal, its path's end and how far that is, against its locomotor's close-enough distance)
					AIUpdateInterface *mai = who[i]->getAI();
					PathNode *end = mai->getPath() != nullptr ? mai->getPath()->getLastNode() : nullptr;
					const Coord3D *g = ai->getGoalPosition();
					Real dx = 0.0f, dy = 0.0f;
					if ( end != nullptr )
					{
						dx = end->getPosition()->x - o->getPosition()->x;
						dy = end->getPosition()->y - o->getPosition()->y;
					}
					log( "frame %d: cells #%u: goal %.1f %.1f; %s; path's end %.1f %.1f, %.1f off (close enough %.1f); heading %s; blocked %d frames",
						(int)s_frame, (unsigned)o->getID(), g != nullptr ? g->x : 0.0f, g != nullptr ? g->y : 0.0f,
						ai->isWaitingForPath() ? "waiting for a path" : end != nullptr ? "on a path" : "no path",
						end != nullptr ? end->getPosition()->x : 0.0f, end != nullptr ? end->getPosition()->y : 0.0f, WWMath::Sqrt( dx * dx + dy * dy ),
						ai->getCurLocomotor() != nullptr ? ai->getCurLocomotor()->getCloseEnoughDist() : 0.0f,
						ai->isHeadingForPosition() ? "for a position" : "for none", (int)ai->getNumFramesBlocked() );
					// (03.11) "cells=k,path": its path's first nodes as it follows them, each with its layer
					if ( step.arg.find( ",path" ) != std::string::npos && mai->getPath() != nullptr )
					{
						std::string nodes;
						Int n = 0;
						for ( const PathNode *node = mai->getPath()->getFirstNode(); node != nullptr && n < 6; node = node->getNextOptimized(), ++n )
						{
							char one[64];
							snprintf( one, sizeof( one ), " %.1f %.1f (layer %d);", node->getPosition()->x, node->getPosition()->y,
								(int)node->getLayer() );
							nodes += one;
						}
						log( "frame %d: cells #%u: path%s", (int)s_frame, (unsigned)o->getID(), nodes.c_str() );
					}
				}
			}
			if ( who.empty() )
				log( "frame %d: cells %s: no such object", (int)s_frame, step.arg.c_str() );
		}
#endif
		else if ( step.action == "foe" && TheGameLogic != nullptr && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test) "foe=k": the k-th spawned object given to another player, enemies of the local
			// player both ways (one to set off a mine)
			const Int k = atoi( step.arg.c_str() );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			Player *ours = ThePlayerList->getLocalPlayer();
			Player *foe = nullptr;
			for ( Int n = 0; n < ThePlayerList->getPlayerCount() && foe == nullptr && obj != nullptr; ++n )
			{
				Player *candidate = ThePlayerList->getNthPlayer( n );
				if ( candidate != nullptr && candidate != ours && candidate != ThePlayerList->getNeutralPlayer()
					&& candidate->getDefaultTeam() != nullptr && candidate->isPlayerActive() )
					foe = candidate;
			}
			if ( foe != nullptr )
			{
				foe->setPlayerRelationship( ours, ENEMIES );
				ours->setPlayerRelationship( foe, ENEMIES );
				obj->setTeam( foe->getDefaultTeam() );
			}
			log( "frame %d: ui: foe %s%s", (int)s_frame, step.arg.c_str(), foe != nullptr ? "" : " (no such object or no other player)" );
		}
#endif
#if RTS_ZEROHOUR
		else if ( step.action == "ally" && TheGameLogic != nullptr && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12) "ally=k": the k-th spawned object given to the first computer player
			// allied with the local player both ways (-testTeams)
			const Int k = atoi( step.arg.c_str() );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			Player *ours = ThePlayerList->getLocalPlayer();
			Player *ally = nullptr;
			for ( Int n = 0; n < ThePlayerList->getPlayerCount() && ally == nullptr && obj != nullptr; ++n )
			{
				Player *candidate = ThePlayerList->getNthPlayer( n );
				if ( candidate != nullptr && candidate != ours && candidate->getPlayerType() == PLAYER_COMPUTER && candidate->getDefaultTeam() != nullptr
					&& candidate->isPlayerActive() && candidate->getRelationship( ours->getDefaultTeam() ) == ALLIES
					&& ours->getRelationship( candidate->getDefaultTeam() ) == ALLIES )
					ally = candidate;
			}
			if ( ally != nullptr )
				obj->setTeam( ally->getDefaultTeam() );
			log( "frame %d: ui: ally %s: %s", (int)s_frame, step.arg.c_str(), ally != nullptr ? ally->getSide().str() : "(no such object or no computer ally)" );
		}
		else if ( step.action == "rival" && TheGameLogic != nullptr && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test) "rival=k": the k-th spawned object given to the first computer player that is an
			// enemy of the local player (a match's AI: one that can take a zone's node, which "foe"'s first other player may not)
			const Int k = atoi( step.arg.c_str() );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			Player *ours = ThePlayerList->getLocalPlayer();
			Player *rival = nullptr;
			for ( Int n = 0; n < ThePlayerList->getPlayerCount() && rival == nullptr && obj != nullptr; ++n )
			{
				Player *candidate = ThePlayerList->getNthPlayer( n );
				if ( candidate != nullptr && candidate != ours && candidate->getPlayerType() == PLAYER_COMPUTER && candidate->getDefaultTeam() != nullptr
					&& candidate->isPlayerActive() && candidate->getRelationship( ours->getDefaultTeam() ) == ENEMIES )
					rival = candidate;
			}
			if ( rival != nullptr )
				obj->setTeam( rival->getDefaultTeam() );
			log( "frame %d: ui: rival %s: %s", (int)s_frame, step.arg.c_str(), rival != nullptr ? rival->getSide().str() : "(no such object or no computer enemy)" );
		}
#endif
		else if ( step.action == "evacuate" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "evacuate=k": the k-th spawned object (a transport, a building) lets its
			// passengers out, as its Evacuate button does
			const Int k = atoi( step.arg.c_str() );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			if ( obj != nullptr && obj->getAI() != nullptr )
				obj->getAI()->aiEvacuate( FALSE, CMD_FROM_PLAYER );
			log( "frame %d: ui: evacuate %s%s", (int)s_frame, step.arg.c_str(), obj != nullptr && obj->getAI() != nullptr ? "" : " (no such object)" );
		}
		else if ( step.action == "enter" && TheGameLogic != nullptr )
		{
			// "enter=k,j": the k-th spawned object told to get into the j-th (a transport, a building)
			Int k = -1, j = -1;
			sscanf( step.arg.c_str(), "%d,%d", &k, &j );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			Object *into = j >= 0 && j < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[j] ) : nullptr;
#if RTS_ZEROHOUR
			// Tiberium Project @feature (the test) "enter=k,name:Template": into the nearest of that kind, anyone's (a husk an
			// engineer raises anew, a building it takes)
			const size_t named = step.arg.find( ",name:" );
			if ( named != std::string::npos && obj != nullptr )
			{
				const std::string kind = step.arg.substr( named + 6 );
				Real best = 0.0f;
				for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr; o = o->getNextObject() )
				{
					if ( o == obj || o->isEffectivelyDead() || o->isDestroyed() || o->getTemplate()->getName().compareNoCase( kind.c_str() ) != 0 )
						continue;
					const Real dx = o->getPosition()->x - obj->getPosition()->x, dy = o->getPosition()->y - obj->getPosition()->y;
					if ( into == nullptr || dx * dx + dy * dy < best )
					{
						into = o;
						best = dx * dx + dy * dy;
					}
				}
			}
#endif
			if ( obj != nullptr && into != nullptr && obj->getAIUpdateInterface() != nullptr )
				obj->getAIUpdateInterface()->aiEnter( into, CMD_FROM_PLAYER );
			log( "frame %d: ui: enter %s%s", (int)s_frame, step.arg.c_str(), obj != nullptr && into != nullptr ? "" : " (no such object)" );
		}
		else if ( step.action == "selection" && TheInGameUI != nullptr && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test) what is selected: the drawables the view shows selected, and the local player's
			// selected group in the logic (the objects its orders go to)
			std::string shown, held;
			const DrawableList *list = TheInGameUI->getAllSelectedDrawables();
			for ( DrawableListCIt it = list->begin(); it != list->end(); ++it )
			{
				const Object *o = ( *it )->getObject();
				if ( o != nullptr )
				{
					char one[96];
					snprintf( one, sizeof( one ), " %s#%u", o->getTemplate()->getName().str(), (unsigned)o->getID() );
					shown += one;
				}
			}
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr; o = o->getNextObject() )
			{
#if RTS_ZEROHOUR
				if ( ThePlayerList->getLocalPlayer()->isInCurrentSelection( o ) )
				{
					char one[96];
					snprintf( one, sizeof( one ), " %s#%u", o->getTemplate()->getName().str(), (unsigned)o->getID() );
					held += one;
				}
#endif
			}
			// (and, in Zero Hour, the newest message shown to the player: "Selected across screen.")
			AsciiString said;
#if RTS_ZEROHOUR
			said.translate( TheInGameUI->getMessageText( 0 ) );
#endif
			log( "frame %d: ui: selection: shown%s; ordered%s; message \"%s\"", (int)s_frame, shown.empty() ? " none" : shown.c_str(),
				held.empty() ? " none" : held.c_str(), said.str() );
		}
		else if ( step.action == "repair" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "repair=k,j": the k-th spawned object (a dozer) told to repair the j-th
			Int k = -1, j = -1;
			sscanf( step.arg.c_str(), "%d,%d", &k, &j );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			Object *what = j >= 0 && j < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[j] ) : nullptr;
			if ( obj != nullptr && what != nullptr && obj->getAIUpdateInterface() != nullptr )
				obj->getAIUpdateInterface()->aiRepair( what, CMD_FROM_PLAYER );
			log( "frame %d: ui: repair %s%s", (int)s_frame, step.arg.c_str(), obj != nullptr && what != nullptr ? "" : " (no such object)" );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "suppress" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "suppress=k,amount,ms": that much suppression on the k-th spawned object for
			// that long, as a weapon's (SuppressionUpdate: Kane's Wrath's infantry pinned down)
			Int k = -1;
			Real amount = 0.0f, ms = 0.0f;
			sscanf( step.arg.c_str(), "%d,%f,%f", &k, &amount, &ms );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			static const NameKeyType suppressionKey = NAMEKEY( "SuppressionUpdate" );
			// (Tiberium Project @feature (the test, 4/12) a squad: on each of its soldiers)
			std::vector<Object *> who;
			SquadUpdate *su = SquadUpdate::getSquadUpdate( obj );
			if ( su != nullptr )
				su->getSoldiers( who );
			else if ( obj != nullptr )
				who.push_back( obj );
			Int n = 0;
			for ( size_t i = 0; i < who.size(); ++i )
			{
				SuppressionUpdate *sup = (SuppressionUpdate *)who[i]->findUpdateModule( suppressionKey );
				if ( sup == nullptr )
					continue;
				sup->addSuppression( amount, (UnsignedInt)( ms * LOGICFRAMES_PER_SECOND / 1000.0f ) );
				++n;
			}
			log( "frame %d: ui: suppress %s%s", (int)s_frame, step.arg.c_str(), n > 0 ? "" : " (no such object or no SuppressionUpdate)" );
		}
		else if ( step.action == "exitfrom" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "exitfrom=k,Template": one of that kind made as the k-th spawned object's
			// production makes one, out of its exit (an airfield's parking space, reserved for it), whatever its build rules
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const Int k = f.empty() ? -1 : atoi( f[0].c_str() );
			Object *factory = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			ExitInterface *exit = factory != nullptr ? factory->getObjectExitInterface() : nullptr;
			const ThingTemplate *kind = f.size() > 1 ? TheThingFactory->findTemplate( f[1].c_str() ) : nullptr;
			const char *how = "";
			if ( exit == nullptr || kind == nullptr )
				how = " (no exit, or no such kind)";
			else
			{
				const ExitDoorType door = exit->reserveDoorForExit( kind, nullptr );
				if ( door == DOOR_NONE_AVAILABLE )
					how = " (no door free: its parking spaces taken)";
				else
				{
					Object *made = makeAsInLogicFrame( kind, factory->getControllingPlayer()->getDefaultTeam() );
					made->setProducer( factory );
					exit->exitObjectViaDoor( made, door );
					for ( BehaviorModule **m = made->getBehaviorModules(); *m; ++m )
					{
						CreateModuleInterface *create = (*m)->getCreate();
						if ( create != nullptr )
							create->onBuildComplete();
					}
				}
			}
			log( "frame %d: ui: exitfrom %s%s", (int)s_frame, step.arg.c_str(), how );
		}
		else if ( ( step.action == "produce" || step.action == "attack" || step.action == "stop" ) && TheGameLogic != nullptr
			&& ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test) "produce=k,Template": the k-th spawned object (a factory) queues one of
			// that kind, paid for as the player's click is; "attack=name:Template,Target": the local player's first of
			// that kind attacks the first of the target's kind there is (anyone's); "stop=name:Template": it is told to stop
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			Object *obj = nullptr;
			if ( !f.empty() && f[0].compare( 0, 5, "name:" ) == 0 )
			{
				const std::string kind = f[0].substr( 5 );
				for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && obj == nullptr; o = o->getNextObject() )
					if ( o->getControllingPlayer() == ThePlayerList->getLocalPlayer() && !o->isEffectivelyDead()
						&& o->getTemplate()->getName().compareNoCase( kind.c_str() ) == 0 )
						obj = o;
			}
			else if ( !f.empty() )
			{
				const Int k = atoi( f[0].c_str() );
				obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			}
			const char *how = obj != nullptr ? "" : " (no such object)";
			if ( obj != nullptr && step.action == "produce" )
			{
				ProductionUpdateInterface *pu = obj->getProductionUpdateInterface();
				const ThingTemplate *kind = f.size() > 1 ? TheThingFactory->findTemplate( f[1].c_str() ) : nullptr;
				if ( pu == nullptr || kind == nullptr )
					how = " (no production, or no such kind)";
				else if ( pu->canQueueCreateUnit( kind ) != CANMAKE_OK )
					how = " (refused: the queue)";
				else if ( !pu->queueCreateUnit( kind, pu->requestUniqueUnitID() ) )
				{
					// (the build rules': its prerequisites, money, the factory's buttons; else no parking space for it)
					static char why[64];
					snprintf( why, sizeof( why ), " (not queued: can make %d)", (int)TheBuildAssistant->canMakeUnit( obj, kind ) );
					how = why;
				}
			}
			else if ( obj != nullptr && step.action == "attack" && obj->getAI() != nullptr )
			{
				Object *target = nullptr;
				for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && target == nullptr && f.size() > 1; o = o->getNextObject() )
					if ( !o->isEffectivelyDead() && o->getTemplate()->getName().compareNoCase( f[1].c_str() ) == 0 )
						target = o;
				if ( target != nullptr )
					obj->getAI()->aiAttackObject( target, NO_MAX_SHOTS_LIMIT, CMD_FROM_PLAYER );
				else
					how = " (no target)";
			}
			else if ( obj != nullptr && step.action == "stop" && obj->getAI() != nullptr )
				obj->getAI()->aiIdle( CMD_FROM_PLAYER );
			log( "frame %d: ui: %s %s%s", (int)s_frame, step.action.c_str(), step.arg.c_str(), how );
		}
#endif
		else if ( step.action == "hurt" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "hurt=k,amount,TYPE": the k-th spawned object takes that much
			// damage of the type (its armour applies), from nobody; "hurt=k,amount,TYPE,j": from the j-th spawned object (its
			// kill then scored: experience, General's points)
			Int k = -1, from = -1;
			Real amount = 0.0f;
			char type[64] = "EXPLOSION";
			sscanf( step.arg.c_str(), "%d,%f,%63[^,],%d", &k, &amount, type, &from );
			const Object *source = from >= 0 && from < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[from] ) : nullptr;
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
#if RTS_ZEROHOUR
			// Tiberium Project @feature (the test) "hurt=name:Template,amount,TYPE": the first of that kind, anyone's (a husk
			// healed whole)
			if ( step.arg.compare( 0, 5, "name:" ) == 0 )
			{
				char kind[128] = "";
				sscanf( step.arg.c_str() + 5, "%127[^,],%f,%63s", kind, &amount, type );
				for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && obj == nullptr; o = o->getNextObject() )
				{
					if ( !o->isEffectivelyDead() && !o->isDestroyed() && o->getTemplate()->getName().compareNoCase( kind ) == 0 )
						obj = o;
				}
			}
#endif
			Int t = 0;
			while ( DamageTypeFlags::s_bitNameList[t] != nullptr && stricmp( DamageTypeFlags::s_bitNameList[t], type ) != 0 )
				++t;
			BodyModuleInterface *body = obj != nullptr ? obj->getBodyModule() : nullptr;
			const Real before = body != nullptr ? body->getHealth() : 0.0f;
			if ( body != nullptr && DamageTypeFlags::s_bitNameList[t] != nullptr )
			{
				DamageInfo damage;
				damage.in.m_damageType = (DamageType)t;
				damage.in.m_deathType = DEATH_NORMAL;
				damage.in.m_sourceID = source != nullptr ? source->getID() : INVALID_ID;
				if ( source != nullptr && source->getControllingPlayer() != nullptr )
					damage.in.m_sourcePlayerMask = source->getControllingPlayer()->getPlayerMask();
				damage.in.m_amount = amount;
				obj->attemptDamage( &damage );
			}
			log( "frame %d: ui: hurt %s: health %.0f to %.0f%s", (int)s_frame, step.arg.c_str(), before,
				body != nullptr ? body->getHealth() : 0.0f, body != nullptr && DamageTypeFlags::s_bitNameList[t] != nullptr ? "" : " (no such object or type)" );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "modifier" && TheGameLogic != nullptr && TheAttributeModifierStore != nullptr )
		{
			// Tiberium Project @feature (the test) "modifier=k,Name,ms": the attribute modifier on the k-th spawned object for
			// that long (a debuff to see a cleanse take off)
			Int k = -1, ms = 0;
			char name[128] = "";
			sscanf( step.arg.c_str(), "%d,%127[^,],%d", &k, name, &ms );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			const AttributeModifierTemplate *tmpl = TheAttributeModifierStore->find( AsciiString( name ) );
			if ( obj != nullptr && tmpl != nullptr )
				obj->applyAttributeModifier( tmpl, INVALID_ID, (UnsignedInt)( ms * LOGICFRAMES_PER_SECOND / 1000 ) );
			log( "frame %d: ui: modifier %s%s; it has %s", (int)s_frame, step.arg.c_str(),
				obj == nullptr ? " (no such object)" : tmpl == nullptr ? " (no such modifier)" : "",
				obj != nullptr && obj->hasAttributeModifiers() ? "modifiers" : "none" );
		}
#endif
		else if ( step.action == "ready" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "ready=Template": the special powers of every object of the
			// template ready now (a superweapon's seven minutes skipped)
			Int count = 0;
			for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
			{
				if ( obj->getTemplate()->getName().compareNoCase( step.arg.c_str() ) != 0 )
					continue;
				for ( BehaviorModule **m = obj->getBehaviorModules(); *m != nullptr; ++m )
				{
					SpecialPowerModuleInterface *sp = (*m)->getSpecialPower();
					if ( sp != nullptr )
					{
						sp->setReadyFrame( TheGameLogic->getFrame() );
						++count;
					}
				}
			}
			log( "frame %d: ui: ready %s: %d powers", (int)s_frame, step.arg.c_str(), (int)count );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "store" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "store=Template,amount": what every object of the template has stored set
			// to amount (a superweapon's charge, its levels' minutes skipped)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const Int amount = f.size() > 1 ? atoi( f[1].c_str() ) : 0;
			Int count = 0;
			for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr && !f.empty(); obj = obj->getNextObject() )
			{
				StoredResourceUpdate *store = obj->getTemplate()->getName().compareNoCase( f[0].c_str() ) == 0 ? StoredResourceUpdate::find( obj ) : nullptr;
				if ( store == nullptr )
					continue;
				store->addAmount( amount - store->getAmount() );
				++count;
			}
			log( "frame %d: ui: store %s: %d objects", (int)s_frame, step.arg.c_str(), (int)count );
		}
#endif
		else if ( step.action == "grant" && TheGameLogic != nullptr && TheUpgradeCenter != nullptr )
		{
			// Tiberium Project @feature (the test) "grant=k,Upgrade[,target]": the k-th spawned object (or the fight
			// target made for it) is given the object upgrade (a building's field, as its power gives it)
			Int k = -1;
			char name[128] = "";
			char which[16] = "";
			sscanf( step.arg.c_str(), "%d,%127[^,],%15s", &k, name, which );
			ObjectID id = INVALID_ID;
			if ( k >= 0 && k < (Int)s_spawned.size() )
				id = strcmp( which, "target" ) == 0 ? ( k < (Int)s_spawnTargets.size() ? s_spawnTargets[k] : INVALID_ID ) : s_spawned[k];
			Object *obj = TheGameLogic->findObjectByID( id );
			const UpgradeTemplate *upgrade = TheUpgradeCenter->findUpgrade( AsciiString( name ) );
			if ( obj != nullptr && upgrade != nullptr )
				obj->giveUpgrade( upgrade );
			log( "frame %d: ui: grant %s%s", (int)s_frame, step.arg.c_str(), obj != nullptr && upgrade != nullptr ? "" : " (no such object or upgrade)" );
		}
		else if ( step.action == "watch" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "watch=k": from now on, the k-th spawned object's health changes and its
			// death are logged with the logic frame; "watch=tk": the fight target made for it (the spawn's "fight target=")
			const Bool target = step.arg.compare( 0, 1, "t" ) == 0;
			const Int k = atoi( step.arg.c_str() + ( target ? 1 : 0 ) );
			const std::vector<ObjectID> &ids = target ? s_spawnTargets : s_spawned;
			Object *obj = k >= 0 && k < (Int)ids.size() ? TheGameLogic->findObjectByID( ids[k] ) : nullptr;
			if ( obj != nullptr && obj->getBodyModule() != nullptr )
			{
				Watched w = { obj->getID(), k, obj->getBodyModule()->getHealth(), FALSE };
				s_watched.push_back( w );
			}
			log( "frame %d: ui: watch %s%d%s, health %.2f", (int)s_frame, target ? "target " : "", (int)k, obj != nullptr ? "" : " (no such object)",
				obj != nullptr && obj->getBodyModule() != nullptr ? obj->getBodyModule()->getHealth() : -1.0f );
		}
		else if ( ( step.action == "moveto" || step.action == "kill" ) && TheGameLogic != nullptr )
		{
			// "moveto=k,x,y": the k-th spawned object told to move there; "kill=k": it is destroyed (killed);
			// Tiberium Project @feature (the test) "kill=name:Template": the first of the local player's objects of
			// that kind (what a structure made: a Nod hub's turret); "moveto=k,@j": to where the j-th spawned object
			// stands (a crate it picks up)
			Int k = -1;
			Real x = 0.0f, y = 0.0f;
			sscanf( step.arg.c_str(), "%d,%f,%f", &k, &x, &y );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			const size_t at = step.arg.find( ",@" );
			if ( at != std::string::npos )
			{
				const Int j = atoi( step.arg.c_str() + at + 2 );
				const Object *there = j >= 0 && j < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[j] ) : nullptr;
				if ( there != nullptr )
				{
					x = there->getPosition()->x;
					y = there->getPosition()->y;
				}
			}
			if ( step.arg.compare( 0, 5, "name:" ) == 0 && ThePlayerList != nullptr )
			{
				const std::string kind = step.arg.substr( 5 );
				for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && obj == nullptr; o = o->getNextObject() )
				{
					if ( o->getControllingPlayer() == ThePlayerList->getLocalPlayer() && !o->isEffectivelyDead()
						&& o->getTemplate()->getName().compareNoCase( kind.c_str() ) == 0 )
						obj = o;
				}
			}
			if ( obj != nullptr && step.action == "kill" )
				obj->kill();
			else if ( obj != nullptr && obj->getAIUpdateInterface() != nullptr )
			{
				Coord3D to;
				to.x = x;
				to.y = y;
				to.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( x, y ) : 0.0f;
				obj->getAIUpdateInterface()->aiMoveToPosition( &to, CMD_FROM_PLAYER );
			}
			log( "frame %d: ui: %s %s%s", (int)s_frame, step.action.c_str(), step.arg.c_str(), obj != nullptr ? "" : " (no such object)" );
		}
		else if ( step.action == "command" && TheControlBar != nullptr && TheInGameUI != nullptr )
		{
			const CommandButton *button = TheControlBar->findCommandButton( AsciiString( step.arg.c_str() ) );
			TheInGameUI->setGUICommand( button );
			log( "frame %d: ui: command %s%s", (int)s_frame, step.arg.c_str(), button != nullptr ? "" : " (no such button)" );
		}
		else if ( step.action == "place" && TheThingFactory != nullptr && TheInGameUI != nullptr && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "place=Template": a structure's placement begun, as its build button
			// begins it, with the first spawned object as its builder; the cursor then holds it (mouse= moves it)
			const ThingTemplate *tmpl = TheThingFactory->findTemplate( step.arg.c_str() );
			Object *builder = !s_spawned.empty() ? TheGameLogic->findObjectByID( s_spawned[0] ) : nullptr;
			if ( tmpl != nullptr && builder != nullptr && builder->getDrawable() != nullptr )
				TheInGameUI->placeBuildAvailable( tmpl, builder->getDrawable() );
			log( "frame %d: ui: place %s by %s%s", (int)s_frame, step.arg.c_str(),
				builder != nullptr ? builder->getTemplate()->getName().str() : "nothing",
				tmpl != nullptr && builder != nullptr ? "" : " (no such template or builder)" );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "placegrid" && TheInGameUI != nullptr )
		{
			// Tiberium Project @feature (the test) C&C4's placement grid as it is: its cells by kind (under the structure
			// legal, invalid; round it legal, invalid) and the cells it spans
			const std::vector<InGameUI::PlacementGridCell> &grid = TheInGameUI->getPlacementGrid();
			Int count[ GlobalData::PLACEMENT_CELL_KINDS ] = { 0, 0, 0, 0 };
			Int x0 = 0, x1 = -1, y0 = 0, y1 = -1;
			for ( size_t i = 0; i < grid.size(); ++i )
			{
				if ( grid[i].kind >= 0 && grid[i].kind < GlobalData::PLACEMENT_CELL_KINDS )
					++count[ grid[i].kind ];
				if ( i == 0 || grid[i].x < x0 ) x0 = grid[i].x;
				if ( i == 0 || grid[i].x > x1 ) x1 = grid[i].x;
				if ( i == 0 || grid[i].y < y0 ) y0 = grid[i].y;
				if ( i == 0 || grid[i].y > y1 ) y1 = grid[i].y;
			}
			log( "frame %d: ui: placement grid %d cells (%d by %d): under it %d green, %d red; round it %d grey, %d red",
				(int)s_frame, (int)grid.size(), x1 - x0 + 1, y1 - y0 + 1, count[ GlobalData::PLACEMENT_CELL_LEGAL ],
				count[ GlobalData::PLACEMENT_CELL_INVALID ], count[ GlobalData::PLACEMENT_CELL_MARGIN ], count[ GlobalData::PLACEMENT_CELL_MARGIN_INVALID ] );
		}
#endif
		else if ( step.action == "click" && TheControlBar != nullptr )
		{
			GameWindow *win = TheControlBar->getCommandWindow( atoi( step.arg.c_str() ) - 1 );
			const CommandButton *button = win != nullptr ? (const CommandButton *)GadgetButtonGetData( win ) : nullptr;
			const Bool usable = win != nullptr && !win->winIsHidden() && win->winGetEnabled();
			if ( usable )
				TheControlBar->processContextSensitiveButtonClick( win, GBM_SELECTED );
			log( "frame %d: ui: click slot %s: %s%s", (int)s_frame, step.arg.c_str(),
				button != nullptr ? button->getName().str() : "(empty)", usable ? "" : " (not usable)" );
		}
		else if ( step.action == "pick" && TheTacticalView != nullptr && TheGameLogic != nullptr )
		{
			// a player's click on each spawned object (at its centre, raised by half its height): what the
			// view's pick finds there, and whether the object may be selected at all
			for ( size_t k = 0; k < s_spawned.size(); ++k )
			{
				Object *obj = TheGameLogic->findObjectByID( s_spawned[k] );
				if ( obj == nullptr )
					continue;
				Coord3D at = *obj->getPosition();
				at.z += obj->getGeometryInfo().getMaxHeightAbovePosition() * 0.5f;
				ICoord2D screen;
				TheTacticalView->worldToScreen( &at, &screen );
				Drawable *hit = TheTacticalView->pickDrawable( &screen, FALSE, PICK_TYPE_SELECTABLE );
				Drawable *any = TheTacticalView->pickDrawable( &screen, FALSE, (PickType)0xFF );
				const Drawable *mine = obj->getDrawable();
				log( "frame %d: ui: pick %s at %d,%d: selectable %d, kind %d, hidden %d; picked %s, any %s",
					(int)s_frame, obj->getTemplate()->getName().str(), (int)screen.x, (int)screen.y,
					(int)obj->isSelectable(), (int)obj->isKindOf( KINDOF_SELECTABLE ),
					mine != nullptr ? (int)mine->isDrawableEffectivelyHidden() : -1,
					hit != nullptr && hit->getObject() != nullptr ? hit->getObject()->getTemplate()->getName().str() : "nothing",
					any != nullptr && any->getObject() != nullptr ? any->getObject()->getTemplate()->getName().str() : "nothing" );
			}
		}
#if RTS_ZEROHOUR
		else if ( step.action == "sidebar" )
		{
			// a click on the sidebar at fx,fy (fractions of the screen), ",right" for a right click; and what it shows
			// (or on a part by what it is: "tab,N", "queue,N", "item,N", each with ",right" too; Tiberium Project @feature
			// C&C4's tabs: "key,N", "arrow,N", "portrait,0", "entry,N", "order,N", "stance,N", "stancehover,N", "power,N")
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			Bool took = FALSE;
			// (",shift" last: as with shift held)
			const Bool shift = !f.empty() && f.back() == "shift";
			if ( shift )
				f.pop_back();
			TiberiumSidebar::setTestShift( shift );
			if ( f.size() >= 2 && !f[0].empty() && isalpha( (unsigned char)f[0][0] ) )
				took = TiberiumSidebar::testClickPart( f[0].c_str(), atoi( f[1].c_str() ), f.size() > 2 && f[2] == "right" );
			else if ( f.size() >= 2 )
				took = TiberiumSidebar::testClick( (Real)atof( f[0].c_str() ), (Real)atof( f[1].c_str() ), f.size() > 2 && f[2] == "right" );
			TiberiumSidebar::setTestShift( FALSE );
			char what[768];
			TiberiumSidebar::describe( what, sizeof( what ) );
			log( "frame %d: ui: sidebar click %s: %s; %s", (int)s_frame, step.arg.c_str(), took ? "taken" : "missed", what );
			if ( !f.empty() && ( f[0] == "itemhover" || f[0] == "powerhover" ) )
			{
				// Tiberium Project @feature (the test, 11.25) the tooltip the cursor's rest there shows
				char tip[1536];
				TiberiumSidebar::describeTip( tip, sizeof( tip ) );
				log( "frame %d: ui: tooltip %s: %s", (int)s_frame, step.arg.c_str(), tip );
			}
		}
		else if ( step.action == "tip" && TheControlBar != nullptr && TheWindowManager != nullptr )
		{
			// Tiberium Project @feature (the test, 11.25) "tip=Button[,show]": Zero Hour's tooltip over that command button, as
			// the cursor's rest on it gives it (for the selection's first, or a shortcut power's source): its name, price and
			// text; ",show" leaves it up (a screenshot)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const CommandButton *button = f.empty() ? nullptr : TheControlBar->findCommandButton( AsciiString( f[0].c_str() ) );
			std::string lines[3];
			if ( button != nullptr )
			{
				TheControlBar->populateBuildTooltipLayout( button );
				static const char *const parts[3] = { "ControlBarPopupDescription.wnd:StaticTextName",
					"ControlBarPopupDescription.wnd:StaticTextCost", "ControlBarPopupDescription.wnd:StaticTextDescription" };
				for ( Int k = 0; k < 3; ++k )
				{
					GameWindow *w = TheWindowManager->winGetWindowFromId( nullptr, TheNameKeyGenerator->nameToKey( parts[k] ) );
					if ( w == nullptr || ( k == 1 && w->winIsHidden() ) )
						continue;
					AsciiString a;
					a.translate( GadgetStaticTextGetText( w ) );
					lines[k] = a.str();
					for ( size_t c = 0; c < lines[k].size(); ++c )
						if ( lines[k][c] == '\n' )
							lines[k][c] = '/';
				}
				if ( f.size() < 2 || f[1] != "show" )
					TheControlBar->hideBuildTooltipLayout();
			}
			log( "frame %d: ui: tip %s: %s | %s | %s", (int)s_frame, step.arg.c_str(), button != nullptr ? lines[0].c_str() : "(no such button)",
				lines[1].c_str(), lines[2].c_str() );
		}
		else if ( step.action == "hud" )
		{
			// what the HUD shows; with a part, a click on it first: "button,N" (0 menu, 1 idle worker, 2 beacon,
			// 3 general), "row,N" and "slot,N" (the commands above the panel, the abilities in it), "group,N"
			// (the kinds of a selection of several), "portrait"; each with ",right" for a right click
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const Bool clicked = !f.empty() && !f[0].empty();
			Bool took = FALSE;
			if ( clicked )
				took = TiberiumHUD::testClickPart( f[0].c_str(), f.size() > 1 ? atoi( f[1].c_str() ) : 0, f.size() > 2 && f[2] == "right" );
			char what[4096];	// (Tiberium Project: with the card's rows, 11.26, and the control groups, 11.27)
			TiberiumHUD::describe( what, sizeof( what ) );
			log( "frame %d: ui: hud%s%s%s: %s", (int)s_frame, clicked ? " click " : "", clicked ? step.arg.c_str() : "",
				clicked ? ( took ? " (taken)" : " (missed)" ) : "", what );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "hudaudit" )
		{
			// Tiberium Project @feature (11.29) the HUD's layout checked at many screens and interface scales
			char what[4000];
			TiberiumHUD::auditLayout( what, sizeof( what ) );
			log( "frame %d: ui: hud audit: %s", (int)s_frame, what );
		}
		else if ( step.action == "wndaudit" && TheWindowManager != nullptr && TheDisplay != nullptr )
		{
			// Tiberium Project @feature (11.32) Zero Hour's own windows shown: their texts in their rooms, at the menu text scale
			Int texts = 0, scaled = 0, notFitting = 0, off = 0;
			std::string found;
			auditWindows( TheWindowManager->winGetWindowList(), TheDisplay->getWidth(), TheDisplay->getHeight(), &texts, &scaled, &notFitting, &off, &found );
			WindowLayout *top = TheShell != nullptr ? TheShell->top() : nullptr;
			log( "frame %d: ui: wnd audit: %d windows with text, %d with the text scale, %d not fitting, %d off the screen; the shell's screen %s%s",
				(int)s_frame, (int)texts, (int)scaled, (int)notFitting, (int)off, top != nullptr ? top->getFilename().str() : "none", found.c_str() );
		}
		else if ( step.action == "menuaudit" )
		{
			// Tiberium Project @feature (11.32) the texts the menu screen on top drew last: how many, at what text scale,
			// any over another, off the screen or not fitting their room
			char what[4000];
			TiberiumSkin::auditTexts( what, sizeof( what ) );
			log( "frame %d: ui: menu audit: %s", (int)s_frame, what );
		}
#endif
#if RTS_ZEROHOUR
		else if ( step.action == "groupaudio" )
		{
			// Tiberium Project @feature (08.25, the test) "groupaudio": each group sound playing, its map, cell and place
			std::vector<AsciiString> lines;
			Int maps = 0, sounds = 0, units = 0, passes = 0;
			Real lastMicros = 0.0f, meanMicros = 0.0f, mostMicros = 0.0f;
			if ( TheLargeGroupAudio != nullptr )
			{
				TheLargeGroupAudio->describe( lines );
				TheLargeGroupAudio->countDefinitions( maps, sounds );
				TheLargeGroupAudio->describeCost( units, passes, lastMicros, meanMicros, mostMicros );
			}
			log( "frame %d: ui: groupaudio: %d playing (%d maps, %d sounds; %d units; %d passes, the last %.0f us, on average %.0f, at most %.0f)",
				(int)s_frame, (int)lines.size(), maps, sounds, units, passes, lastMicros, meanMicros, mostMicros );
			for ( size_t i = 0; i < lines.size(); ++i )
				log( "frame %d: ui: groupaudio:   %s", (int)s_frame, lines[i].str() );
		}
#endif
		else if ( step.action == "music" )
		{
			// Tiberium Project @feature C&C4's music: what it follows and plays; with "theme" the jukebox's next theme,
			// "next" its next track, "pick,N" its N-th track, "hold,1|0" held or following the game
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			if ( !f.empty() && f[0] == "theme" )
				TiberiumMusic::nextTheme();
			else if ( !f.empty() && f[0] == "next" )
				TiberiumMusic::next();
			else if ( f.size() >= 2 && f[0] == "pick" )
			{
				std::vector<TiberiumMusic::Entry> entries;
				TiberiumMusic::getEntries( entries );
				const Int n = atoi( f[1].c_str() );
				if ( n >= 0 && n < (Int)entries.size() )
					TiberiumMusic::pick( entries[n].track );
			}
			else if ( f.size() >= 2 && f[0] == "hold" )
				TiberiumMusic::setHeld( f[1] == "1" );
			char what[512];
			TiberiumMusic::describe( what, sizeof( what ) );
			log( "frame %d: music: %s", (int)s_frame, what );
			std::vector<TiberiumMusic::Entry> entries;
			TiberiumMusic::getEntries( entries );
			for ( size_t i = 0; i < entries.size(); ++i )
			{
				AsciiString label, group;
				label.translate( entries[i].label );
				group.translate( TiberiumMusic::getGroupLabel( entries[i].group ) );
				log( "frame %d: music: jukebox %d: %s %s \"%s\"%s", (int)s_frame, (int)i, group.str(), entries[i].track.str(), label.str(),
					entries[i].playing ? " (playing)" : "" );
			}
		}
#if RTS_ZEROHOUR
		else if ( step.action == "zones" )
		{
			// C&C4's zones (-testRules): "show" / "hide" their borders over the world; each zone's start or not,
			// holders (players' bits) and middle
			if ( step.arg == "show" || step.arg == "hide" )
				TiberiumZoneView::setShown( step.arg == "show" );
			std::string all;
			for ( Int z = 0; z < TiberiumZones::getCount(); ++z )
			{
				char one[120];
				const Coord3D *c = TiberiumZones::getCenter( z );
				snprintf( one, sizeof( one ), " z%d%s holders %x at %.0f %.0f;", (int)z, TiberiumZones::isHome( z ) ? " start" : "",
					(unsigned)TiberiumZones::getOwners( z ), c->x, c->y );
				all += one;
			}
			log( "frame %d: ui: zones mode %d, %d zones, shown %d:%s", (int)s_frame, (int)TiberiumZones::getMode(),
				(int)TiberiumZones::getCount(), (int)TiberiumZoneView::isShown(), all.c_str() );
		}
		else if ( step.action == "minimap" && TheRadar != nullptr && TheWindowManager != nullptr && TheTacticalView != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12, 11.24) C&C4's minimap: what it drew last and whether the local player
			// has the radar; "click,fx,fy[,right]": a click on the radar at fx,fy (fractions of its window); "drag,fx0,fy0,
			// fx1,fy1": the left button held from one point to the other; "ping,kind[,dx,dy]": a radar event at the view's
			// centre + dx,dy (kind: info, attack, beacon)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			static const NameKeyType radarID = NAMEKEY( "ControlBar.wnd:LeftHUD" );
			GameWindow *radar = TheWindowManager->winGetWindowFromId( nullptr, radarID );
			const Coord3D before = TheTacticalView->getPosition();
			if ( radar != nullptr && f.size() >= 3 && ( f[0] == "click" || f[0] == "drag" ) )
			{
				ICoord2D pos, size;
				radar->winGetScreenPosition( &pos.x, &pos.y );
				radar->winGetSize( &size.x, &size.y );
				auto at = [&]( Real fx, Real fy ) -> WindowMsgData
				{
					const Int x = pos.x + (Int)( fx * size.x ), y = pos.y + (Int)( fy * size.y );
					return (WindowMsgData)( ( x & 0xFFFF ) | ( y << 16 ) );
				};
				const Real x0 = (Real)atof( f[1].c_str() ), y0 = (Real)atof( f[2].c_str() );
				if ( f[0] == "click" )
				{
					const Bool right = f.size() > 3 && f[3] == "right";
					TheWindowManager->winSendInputMsg( radar, right ? GWM_RIGHT_DOWN : GWM_LEFT_DOWN, at( x0, y0 ), 0 );
					TheWindowManager->winSendInputMsg( radar, right ? GWM_RIGHT_UP : GWM_LEFT_UP, at( x0, y0 ), 0 );
				}
				else if ( f.size() >= 5 )
				{
					const Real x1 = (Real)atof( f[3].c_str() ), y1 = (Real)atof( f[4].c_str() );
					TheWindowManager->winSendInputMsg( radar, GWM_LEFT_DOWN, at( x0, y0 ), 0 );
					for ( Int k = 1; k <= 8; ++k )
						TheWindowManager->winSendInputMsg( radar, GWM_LEFT_DRAG, at( x0 + ( x1 - x0 ) * k / 8.0f, y0 + ( y1 - y0 ) * k / 8.0f ), 0 );
					TheWindowManager->winSendInputMsg( radar, GWM_LEFT_UP, at( x1, y1 ), 0 );
				}
			}
			else if ( f.size() >= 2 && f[0] == "template" && TheThingFactory != nullptr )
			{
				const ThingTemplate *tmpl = TheThingFactory->findTemplate( f[1].c_str() );
				log( "frame %d: ui: minimap template %s: %s, icon '%s' %s", (int)s_frame, f[1].c_str(), tmpl != nullptr ? "found" : "not found",
					tmpl != nullptr ? tmpl->getMinimapIconName().str() : "", tmpl != nullptr && tmpl->getMinimapIcon() != nullptr ? "(image found)" : "(no image)" );
			}
			else if ( f.size() >= 2 && f[0] == "ping" )
			{
				Coord3D at = before;
				at.x += f.size() > 3 ? (Real)atof( f[2].c_str() ) : 0.0f;
				at.y += f.size() > 3 ? (Real)atof( f[3].c_str() ) : 0.0f;
				const RadarEventType type = f[1] == "attack" ? RADAR_EVENT_UNDER_ATTACK : ( f[1] == "beacon" ? RADAR_EVENT_BEACON_PULSE : RADAR_EVENT_INFORMATION );
				TheRadar->createEvent( &at, type );
			}
			const Coord3D after = TheTacticalView->getPosition();
			char what[1536];
			TiberiumMinimap::describe( what, sizeof( what ) );
			const Player *me = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
			log( "frame %d: ui: minimap %s: radar %d (player's %d); camera %.0f %.0f -> %.0f %.0f; %s", (int)s_frame, step.arg.c_str(),
				(int)rts::localPlayerHasRadar(), me != nullptr ? (int)me->hasRadar() : -1, before.x, before.y, after.x, after.y, what );
		}
		else if ( step.action == "spawnzones" )
		{
			// Tiberium Project @feature (the test) zone spawns: each spawn zone's (area TeamN_SpawnZone's) cells of the zones'
			// grid, by the zone they are in (-1: none)
			const Int w = TiberiumZones::getGridWidth(), h = TiberiumZones::getGridHeight();
			const Real size = TiberiumZones::getCellSize();
			Real ox = 0.0f, oy = 0.0f;
			TiberiumZones::getGridOrigin( &ox, &oy );
			for ( const PolygonTrigger *area = PolygonTrigger::getFirstPolygonTrigger(); area != nullptr; area = area->getNext() )
			{
				if ( PolygonTrigger::getSpawnZoneTeam( area->getTriggerName() ) <= 0 )
					continue;
				std::map<Int, Int> byZone;
				Int cells = 0;
				for ( Int y = 0; y < h; ++y )
					for ( Int x = 0; x < w; ++x )
					{
						ICoord3D point;
						point.x = REAL_TO_INT_FLOOR( ox + x * size + size * 0.5f );
						point.y = REAL_TO_INT_FLOOR( oy + y * size + size * 0.5f );
						point.z = 0;
						if ( !area->pointInTrigger( point ) )
							continue;
						++cells;
						++byZone[ TiberiumZones::cellZone( x, y ) ];
					}
				std::string all;
				for ( std::map<Int, Int>::const_iterator it = byZone.begin(); it != byZone.end(); ++it )
				{
					char one[48];
					snprintf( one, sizeof( one ), " z%d %d;", (int)it->first, (int)it->second );
					all += one;
				}
				log( "frame %d: ui: spawnzones %s: %d cells:%s", (int)s_frame, area->getTriggerName().str(), (int)cells, all.c_str() );
			}
		}
		else if ( step.action == "zonebuild" && TheThingFactory != nullptr && TheTacticalView != nullptr && ThePlayerList != nullptr
			&& ThePlayerList->getLocalPlayer() != nullptr && TheBuildAssistant != nullptr )
		{
			// whether the local player may put Template at the view's centre + dx,dy: the zones' answer and the
			// whole check's (LBC_OUTSIDE_ZONE is 8)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const ThingTemplate *tmpl = f.empty() ? nullptr : TheThingFactory->findTemplate( f[0].c_str() );
			Coord3D at = TheTacticalView->getPosition();
			at.x += f.size() > 1 ? (Real)atof( f[1].c_str() ) : 0.0f;
			at.y += f.size() > 2 ? (Real)atof( f[2].c_str() ) : 0.0f;
			at.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( at.x, at.y ) : 0.0f;
			Player *me = ThePlayerList->getLocalPlayer();
			const Bool may = tmpl != nullptr && TiberiumZones::mayBuild( me, tmpl, &at );
			const Int code = tmpl != nullptr ? (Int)TheBuildAssistant->isLocationLegalToBuild( &at, tmpl, 0.0f, 0, nullptr, me ) : -1;
			log( "frame %d: ui: zonebuild %s at %.0f %.0f (zone %d): may %d, code %d", (int)s_frame, step.arg.c_str(), at.x, at.y,
				(int)TiberiumZones::zoneAt( &at ), (int)may, (int)code );
		}
		else if ( step.action == "arrive" && TheThingFactory != nullptr && TheGameLogic != nullptr && ThePlayerList != nullptr
			&& ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Template made by the local player's first factory (its door, then its arrival in a zone);
			// "Template,dx,dy" with the factory's rally point at the view's centre + dx,dy
			// (a test, not a player's command: not with -testCRC)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const ThingTemplate *tmpl = f.empty() ? nullptr : TheThingFactory->findTemplate( f[0].c_str() );
			Player *me = ThePlayerList->getLocalPlayer();
			Object *factory = nullptr;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && factory == nullptr; o = o->getNextObject() )
				if ( o->getControllingPlayer() == me && !o->isEffectivelyDead() && o->getProductionUpdateInterface() != nullptr && o->getObjectExitInterface() != nullptr )
					factory = o;
			if ( tmpl != nullptr && factory != nullptr )
			{
				if ( f.size() > 2 && TheTacticalView != nullptr )
				{
					Coord3D rally = TheTacticalView->getPosition();
					rally.x += (Real)atof( f[1].c_str() );
					rally.y += (Real)atof( f[2].c_str() );
					rally.z = TheTerrainLogic->getGroundHeight( rally.x, rally.y );
					factory->getObjectExitInterface()->setRallyPoint( &rally );
				}
				Object *made = makeAsInLogicFrame( tmpl, me->getDefaultTeam() );
				Coord3D door = *factory->getPosition();
				door.x += factory->getGeometryInfo().getBoundingCircleRadius() + 20.0f;
				made->setPosition( &door );
				made->setProducer( factory );
				s_spawned.push_back( made->getID() );
				log( "frame %d: ui: arrive %s from %s at %.0f %.0f", (int)s_frame, tmpl->getName().str(), factory->getTemplate()->getName().str(),
					door.x, door.y );
			}
			else
				log( "frame %d: ui: arrive %s: %s", (int)s_frame, step.arg.c_str(), tmpl == nullptr ? "no such object" : "no factory" );
		}
		else if ( step.action == "start" )
		{
			// C&C4's match start (TiberiumStart): "start" logs the local player's; "start=k" picks the k-th class as the
			// box's card does; "start=k,dx,dy" (k may be -1: the class kept) and then a click on the ground at its start
			// + dx,dy (after the start: a Crawler called there)
			// "start=p,k,dx,dy": the Crawler power's k-th class called there
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			Int list = TiberiumStart::LIST_START;
			if ( !f.empty() && f[0] == "p" )
			{
				list = TiberiumStart::LIST_POWER;
				f.erase( f.begin() );
			}
			if ( !f.empty() && !f[0].empty() )
				TiberiumStartView::testPick( atoi( f[0].c_str() ), f.size() > 1 ? (Real)atof( f[1].c_str() ) : 0.0f,
					f.size() > 2 ? (Real)atof( f[2].c_str() ) : 0.0f, f.size() > 2, list );
			char text[1000];
			TiberiumStartView::describe( text, sizeof( text ) );
			log( "frame %d: ui: start: %s", (int)s_frame, text );
		}
		else if ( step.action == "tier" && TheMessageStream != nullptr )
		{
			// the Crawler power's upgrade researched, as its button does
			TheMessageStream->appendMessage( GameMessage::MSG_TIBERIUM_CRAWLER_RESEARCH );
			log( "frame %d: ui: tier research sent", (int)s_frame );
		}
		else if ( step.action == "decommission" )
		{
			// the local player's Crawler decommissioned, as the button's second click does; Tiberium Project @feature (4/12)
			// "decommission=sel": the selection's units and Crawler, as DECOMMISSION's second click and Delete's second press
			// send them; "decommission=k,j,...": those spawned objects (anyone's: the logic takes only the sender's)
			if ( step.arg.empty() )
			{
				TiberiumStartView::testDecommission();
				log( "frame %d: ui: decommission sent", (int)s_frame );
			}
			else
			{
				std::vector<ObjectID> ids;
				Bool crawler = FALSE;
				Int units = 0;
				if ( step.arg == "sel" )
					units = TiberiumStartView::getDecommissionSelection( &ids, &crawler );
				else
					for ( const std::string &k : split( step.arg.c_str(), ',' ) )
					{
						const Int n = atoi( k.c_str() );
						if ( n >= 0 && n < (Int)s_spawned.size() )
							ids.push_back( s_spawned[n] );
					}
				TiberiumStartView::sendDecommission( ids );
				log( "frame %d: ui: decommission %s: %d objects sent%s", (int)s_frame, step.arg.c_str(), (int)ids.size(),
					step.arg == "sel" ? ( crawler ? " (its Crawler among them)" : "" ) : "" );
				(void)units;
			}
		}
		else if ( step.action == "startcrawler" && TheGameLogic != nullptr && ThePlayerList != nullptr )
		{
			// the local player's Crawler (or MCV) taken as a spawned object, for select=k and the like
			Player *me = ThePlayerList->getLocalPlayer();
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr; o = o->getNextObject() )
				if ( o->getControllingPlayer() == me && TiberiumStart::isCrawler( o ) )
				{
					s_spawned.push_back( o->getID() );
					log( "frame %d: ui: startcrawler: %s is spawned object %d", (int)s_frame, o->getTemplate()->getName().str(),
						(int)s_spawned.size() - 1 );
					break;
				}
		}
		else if ( step.action == "voice" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test, 14.01) "voice=k[,dx,dy]": the voice the k-th spawned object answers a move
			// order with (to dx,dy from it: a destination known), as a player's order picks it (pickAndPlayUnitVoiceResponse;
			// with soundlog=1 the event is logged)
			Int k = -1;
			float dx = 0.0f, dy = 0.0f;
			const Int read = sscanf( step.arg.c_str(), "%d,%f,%f", &k, &dx, &dy );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			if ( obj != nullptr && obj->getDrawable() != nullptr )
			{
				DrawableList list;
				list.push_back( obj->getDrawable() );
				const BodyModuleInterface *body = obj->getBodyModule();
				const UnsignedInt *hit = body != nullptr ? body->getLastDamageTimestamp() : nullptr;
				log( "frame %d: ui: voice: %s answers a move order (logic frame %d; last hit at %d)", (int)s_frame,
					obj->getTemplate()->getName().str(), (int)TheGameLogic->getFrame(), hit != nullptr ? (int)*hit : -1 );
				PickAndPlayInfo info;
				Coord3D to = *obj->getPosition();
				to.x += dx;
				to.y += dy;
				if ( read >= 3 )
					info.m_destination = &to;
				pickAndPlayUnitVoiceResponse( &list, GameMessage::MSG_DO_MOVETO, &info );
			}
		}
		else if ( step.action == "queue" && TheGameLogic != nullptr && TheMessageStream != nullptr )
		{
			// Tiberium Project @feature (the test, 14.03) the k-th spawned producer's queue, by the messages a player's clicks send:
			// "queue=k,upgrade,Name" an upgrade queued; "queue=k,base,Template" a construction yard's building begun;
			// "queue=k,cancel" its last entry cancelled (the sidebar's right click on it); "queue=k,hold,Template",
			// "queue=k,resume,Template", "queue=k,cancelall,Template" every one of that unit in it held, let go on, cancelled
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const Int k = !f.empty() ? atoi( f[0].c_str() ) : -1;
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			const std::string what = f.size() > 1 ? f[1] : std::string();
			const std::string name = f.size() > 2 ? f[2] : std::string();
			const char *how = obj != nullptr ? "" : " (no such object)";
			ProductionUpdateInterface *pu = obj != nullptr ? obj->getProductionUpdateInterface() : nullptr;
			if ( obj != nullptr && what == "upgrade" )
			{
				const UpgradeTemplate *up = TheUpgradeCenter != nullptr ? TheUpgradeCenter->findUpgrade( name.c_str() ) : nullptr;
				if ( up == nullptr )
					how = " (no such upgrade)";
				else
				{
					GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_QUEUE_UPGRADE );
					msg->appendObjectIDArgument( obj->getID() );
					msg->appendIntegerArgument( up->getUpgradeNameKey() );
				}
			}
			else if ( obj != nullptr && what == "base" )
			{
				const ThingTemplate *kind = TheThingFactory != nullptr ? TheThingFactory->findTemplate( name.c_str() ) : nullptr;
				if ( kind == nullptr || BaseConstructionUpdate::find( obj ) == nullptr )
					how = " (no such kind, or no construction yard)";
				else
				{
					GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_TIBERIUM_BASE_QUEUE );
					msg->appendObjectIDArgument( obj->getID() );
					msg->appendIntegerArgument( kind->getTemplateID() );
				}
			}
			else if ( obj != nullptr && what == "cancel" )
			{
				const ProductionEntry *last = nullptr;
				for ( const ProductionEntry *e = pu != nullptr ? pu->firstProduction() : nullptr; e != nullptr; e = pu->nextProduction( e ) )
					last = e;
				if ( BaseConstructionUpdate::find( obj ) != nullptr )
				{
					GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_TIBERIUM_BASE_CANCEL );
					msg->appendObjectIDArgument( obj->getID() );
				}
				else if ( last == nullptr )
					how = " (nothing queued)";
				else if ( last->getProductionType() == PRODUCTION_UPGRADE && last->getProductionUpgrade() != nullptr )
				{
					GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_CANCEL_UPGRADE );
					msg->appendIntegerArgument( last->getProductionUpgrade()->getUpgradeNameKey() );
					msg->appendObjectIDArgument( obj->getID() );
				}
				else
				{
					GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_CANCEL_UNIT_CREATE );
					msg->appendIntegerArgument( last->getProductionID() );
					msg->appendObjectIDArgument( obj->getID() );
				}
			}
			else if ( obj != nullptr && ( what == "hold" || what == "resume" || what == "cancelall" ) )
			{
				const ThingTemplate *kind = TheThingFactory != nullptr ? TheThingFactory->findTemplate( name.c_str() ) : nullptr;
				if ( kind == nullptr )
					how = " (no such kind)";
				else
				{
					GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_TIBERIUM_PRODUCTION_HOLD );
					msg->appendObjectIDArgument( obj->getID() );
					msg->appendIntegerArgument( kind->getTemplateID() );
					msg->appendIntegerArgument( what == "hold" ? 1 : what == "resume" ? 0 : 2 );
				}
			}
			else if ( obj != nullptr )
				how = " (what?)";
			log( "frame %d: ui: queue %s%s", (int)s_frame, step.arg.c_str(), how );
		}
		else
			taken = FALSE;
		// Tiberium Project @bugfix MSVC nests each else-if of a chain in the one before and stops past 128 levels (C1061,
		// the PC's build of this file with two steps more): the steps go on as a second chain, tried only for a step the
		// first did not take
		if ( taken )
			continue;
		if ( step.action == "soundlog" )
		{
			// Tiberium Project @feature (the test, 4/12) "soundlog=1|0": each sound event asked for, logged (or not)
			s_logSounds = atoi( step.arg.c_str() ) != 0;
			log( "frame %d: ui: sound log %s", (int)s_frame, s_logSounds ? "on" : "off" );
		}
		else if ( step.action == "sound" && TheAudio != nullptr && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test, 17.17) "sound=Event[,k]": a sound event played for the local player as the game
			// asks for one (a 2D sound), or at the k-th spawned object; the handle it got (0 to 5: none, culled, muted, not
			// for this player; with soundlog=1 each file it starts is logged)
			char name[128] = { 0 };
			Int k = -1;
			sscanf( step.arg.c_str(), "%127[^,],%d", name, &k );
			const AsciiString eventName( name );
			AudioEventRTS sound( eventName );
			sound.setPlayerIndex( ThePlayerList->getLocalPlayer()->getPlayerIndex() );
			Object *at = k >= 0 && k < (Int)s_spawned.size() && TheGameLogic != nullptr ? TheGameLogic->findObjectByID( s_spawned[ k ] ) : nullptr;
			if ( at != nullptr )
				sound.setObjectID( at->getID() );
			const AudioHandle handle = TheAudio->addAudioEvent( &sound );
			log( "frame %d: ui: sound %s: handle %u%s", (int)s_frame, name, (unsigned)handle, handle < AHSV_FirstHandle ? " (not played)" : "" );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "eva" && TheEva != nullptr )
		{
			// Tiberium Project @feature (the test, 17.13) "eva=Message[,Event]": the announcer asked for a message as the game asks
			// (its side's line), or with a line of its own (setShouldPlayLine, as an upgrade's engineer's line is)
			char name[64] = { 0 };
			char line[128] = { 0 };
			sscanf( step.arg.c_str(), "%63[^,],%127s", name, line );
			const EvaMessage message = Eva::nameToMessage( AsciiString( name ) );
			if ( message != EVA_Invalid && line[0] != 0 )
				TheEva->setShouldPlayLine( message, AsciiString( line ) );
			else if ( message != EVA_Invalid )
				TheEva->setShouldPlay( message );
			log( "frame %d: ui: eva %s%s%s", (int)s_frame, name, line[0] != 0 ? " with " : "", line );
		}
#endif
		else if ( step.action == "shotlog" )
		{
			// Tiberium Project @feature (the test, 04.03) "shotlog=1|0": each weapon's shot, logged (or not) with its logic
			// frame, its clip and when the weapon may fire again (a duel's shot times against the original game's)
			s_logShots = atoi( step.arg.c_str() ) != 0;
			log( "frame %d: ui: shot log %s", (int)s_frame, s_logShots ? "on" : "off" );
		}
		else if ( step.action == "wipe" && TheGameLogic != nullptr && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12) "wipe=foe": every object of the first computer enemy (else the first
			// other active player) destroyed, so a match reaches its end (the music's: backlog 17.08); (14.03) "wipe=ally": the
			// first computer player allied with the local player both ways (-testTeams); "wipe=me": the local player's own
			Player *ours = ThePlayerList->getLocalPlayer();
			Player *whose = step.arg == "me" ? ours : nullptr;
			const Bool ally = step.arg == "ally";
			for ( Int pass = 0; pass < 2 && whose == nullptr && step.arg != "me"; ++pass )
				for ( Int n = 0; n < ThePlayerList->getPlayerCount() && whose == nullptr; ++n )
				{
					Player *candidate = ThePlayerList->getNthPlayer( n );
					if ( candidate == nullptr || candidate == ours || candidate == ThePlayerList->getNeutralPlayer()
						|| candidate->getDefaultTeam() == nullptr || !candidate->isPlayerActive() )
						continue;
					if ( ally && ( candidate->getPlayerType() != PLAYER_COMPUTER || candidate->getRelationship( ours->getDefaultTeam() ) != ALLIES
						|| ours->getRelationship( candidate->getDefaultTeam() ) != ALLIES ) )
						continue;
					if ( !ally && pass == 0 && ( candidate->getPlayerType() != PLAYER_COMPUTER
						|| candidate->getRelationship( ours->getDefaultTeam() ) != ENEMIES ) )
						continue;
					whose = candidate;
				}
			Int killed = 0;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && whose != nullptr; o = o->getNextObject() )
				if ( o->getControllingPlayer() == whose && !o->isEffectivelyDead() )
				{
					o->kill();
					++killed;
				}
			log( "frame %d: ui: wipe %s: player %d, %d objects destroyed", (int)s_frame, step.arg.c_str(),
				whose != nullptr ? (int)whose->getPlayerIndex() : -1, (int)killed );
		}
		else if ( step.action == "killcrawler" && TheGameLogic != nullptr && ThePlayerList != nullptr )
		{
			// the local player's Crawler destroyed (a test, not a player's command: not with -testCRC); Tiberium Project
			// @feature (the test, 4/12) "killcrawler=j": by the j-th spawned object's hit (an enemy's kill: the music's stinger);
			// "killcrawler=ally": an allied player's instead (the first computer player allied with the local one both ways)
			Player *me = ThePlayerList->getLocalPlayer();
			if ( step.arg == "ally" && me != nullptr )
			{
				Player *ally = nullptr;
				for ( Int n = 0; n < ThePlayerList->getPlayerCount() && ally == nullptr; ++n )
				{
					Player *candidate = ThePlayerList->getNthPlayer( n );
					if ( candidate != nullptr && candidate != me && candidate->getPlayerType() == PLAYER_COMPUTER && candidate->getDefaultTeam() != nullptr
						&& candidate->getRelationship( me->getDefaultTeam() ) == ALLIES && me->getRelationship( candidate->getDefaultTeam() ) == ALLIES )
						ally = candidate;
				}
				me = ally;
			}
			const Int from = step.arg.empty() || step.arg == "ally" ? -1 : atoi( step.arg.c_str() );
			const Object *source = from >= 0 && from < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[from] ) : nullptr;
			Int killed = 0;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr; o = o->getNextObject() )
				if ( o->getControllingPlayer() == me && TiberiumStart::isCrawler( o ) && !o->isEffectivelyDead() )
				{
					if ( source != nullptr && o->getBodyModule() != nullptr )
					{
						DamageInfo damage;
						damage.in.m_damageType = DAMAGE_UNRESISTABLE;
						damage.in.m_deathType = DEATH_NORMAL;
						damage.in.m_sourceID = source->getID();
						if ( source->getControllingPlayer() != nullptr )
							damage.in.m_sourcePlayerMask = source->getControllingPlayer()->getPlayerMask();
						damage.in.m_amount = o->getBodyModule()->getMaxHealth() * 10.0f;
						o->attemptDamage( &damage );
					}
					else
						o->kill();
					++killed;
				}
			log( "frame %d: ui: killcrawler: %d killed", (int)s_frame, (int)killed );
		}
		else if ( step.action == "ammo" && TheGameLogic != nullptr && TheGameClient != nullptr )
		{
			// Tiberium Project @feature (the test) "ammo=Template": the first of that kind, anyone's: each weapon's status, rounds
			// left of its clip, its last shot and reload start, the firing and reloading looks on its drawable, and how many
			// tracers are in the air
			Object *obj = nullptr;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && obj == nullptr; o = o->getNextObject() )
				if ( !o->isEffectivelyDead() && o->getTemplate()->getName().compareNoCase( step.arg.c_str() ) == 0 )
					obj = o;
			Int tracers = 0;
			for ( Drawable *d = TheGameClient->firstDrawable(); d != nullptr; d = d->getNextDrawable() )
				for ( DrawModule **dm = d->getDrawModules(); dm != nullptr && *dm != nullptr; ++dm )
					if ( ( *dm )->getTracerDrawInterface() != nullptr )
					{
						++tracers;
						break;
					}
			std::string all;
			if ( obj != nullptr )
			{
				for ( Int s = 0; s < WEAPONSLOT_COUNT; ++s )
				{
					const Weapon *w = obj->getWeaponInWeaponSlot( (WeaponSlotType)s );
					if ( w == nullptr )
						continue;
					char one[160];
					snprintf( one, sizeof( one ), " %c: status %d, %d/%d left, shot %d, reload from %d to %d;", 'A' + s, (int)w->getStatus(),
						(int)w->getRemainingAmmo(), (int)w->getClipSize(), (int)w->getLastShotFrame(), (int)w->getLastReloadStartedFrame(),
						(int)w->getPossibleNextShotFrame() );
					all += one;
				}
				const Drawable *d = obj->getDrawable();
				if ( d != nullptr )
				{
					const ModelConditionFlags flags = d->getModelConditionFlags();
					all += " looks";
					for ( Int bit = 0; bit < flags.size(); ++bit )
					{
						const char *name = flags.getBitNameIfSet( bit );
						if ( name != nullptr && ( strstr( name, "FIRING" ) || strstr( name, "RELOADING" ) || strstr( name, "BETWEEN" ) || strstr( name, "PREATTACK" ) ) )
							all += std::string( " " ) + name;
					}
				}
			}
			log( "frame %d: ui: ammo %s:%s; %d tracers in the air", (int)s_frame, step.arg.c_str(), obj != nullptr ? all.c_str() : " none", (int)tracers );
		}
		else if ( step.action == "hover" && TheMessageStream != nullptr && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "hover=Template": the cursor's hint over the first of that kind, anyone's,
			// as moving the mouse onto it gives (what the selection outline's hover colours go by); "hover=" alone, off it
			const Object *on = nullptr;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && on == nullptr && !step.arg.empty(); o = o->getNextObject() )
			{
				if ( !o->isEffectivelyDead() && o->getDrawable() != nullptr && o->getTemplate()->getName().compareNoCase( step.arg.c_str() ) == 0 )
					on = o;
			}
			if ( on != nullptr )
			{
				// the cursor put there too: a hint is taken only with the cursor over the world, not a window
				Coord3D mid = *on->getPosition();
				mid.z += on->getGeometryInfo().getMaxHeightAbovePosition() * 0.5f;
				ICoord2D at;
				if ( TheTacticalView != nullptr && TheDisplay != nullptr && TheTacticalView->worldToScreen( &mid, &at ) )
				{
					s_uiMouse = TRUE;
					s_uiMouseX = (Real)at.x / (Real)TheDisplay->getWidth();
					s_uiMouseY = (Real)at.y / (Real)TheDisplay->getHeight();
					if ( TheMouse != nullptr )
						TheMouse->setPosition( at.x, at.y );
				}
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_MOUSEOVER_DRAWABLE_HINT );
				msg->appendDrawableIDArgument( on->getDrawable()->getID() );
			}
			else
			{
				// the cursor taken off to the top of the view, over open ground
				s_uiMouse = TRUE;
				s_uiMouseX = 0.5f;
				s_uiMouseY = 0.08f;
				if ( TheMouse != nullptr && TheDisplay != nullptr )
					TheMouse->setPosition( TheDisplay->getWidth() / 2, (Int)( TheDisplay->getHeight() * 0.08f ) );
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_MOUSEOVER_LOCATION_HINT );
				Coord3D nowhere;
				nowhere.zero();
				msg->appendLocationArgument( nowhere );
			}
			log( "frame %d: ui: hover %s (under the cursor before: drawable %d)", (int)s_frame,
				on != nullptr ? on->getTemplate()->getName().str() : "nothing", TheInGameUI != nullptr ? (int)TheInGameUI->getMousedOverDrawableID() : -1 );
		}
		else if ( step.action == "psys" && TheParticleSystemManager != nullptr )
		{
			// Tiberium Project @feature (the test) "psys=Name": the live systems of that template, each one's first two colour
			// keys (0 to 255) and its particles
			std::string all;
			Int count = 0;
			ParticleSystemManager::ParticleSystemList &systems = TheParticleSystemManager->getAllParticleSystems();
			for ( ParticleSystemManager::ParticleSystemListIt it = systems.begin(); it != systems.end() && count < 6; ++it )
			{
				ParticleSystem *sys = *it;
				if ( sys == nullptr || sys->getTemplate() == nullptr || sys->getTemplate()->getName().compareNoCase( step.arg.c_str() ) != 0 )
					continue;
				char one[160];
				snprintf( one, sizeof( one ), " [%.0f %.0f %.0f, %.0f %.0f %.0f; %u particles]",
					sys->m_colorKey[0].color.red * 255.0f, sys->m_colorKey[0].color.green * 255.0f, sys->m_colorKey[0].color.blue * 255.0f,
					sys->m_colorKey[1].color.red * 255.0f, sys->m_colorKey[1].color.green * 255.0f, sys->m_colorKey[1].color.blue * 255.0f,
					(unsigned)sys->getParticleCount() );
				all += one;
				++count;
			}
			log( "frame %d: ui: psys %s:%s", (int)s_frame, step.arg.c_str(), count > 0 ? all.c_str() : " none" );
		}
		else if ( step.action == "anim" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "anim=Template": the first of that kind, anyone's: its model conditions, the
			// animation each of its models plays and its frame, its facing and whether it moves
			Object *obj = nullptr;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && obj == nullptr; o = o->getNextObject() )
				if ( !o->isEffectivelyDead() && o->getTemplate()->getName().compareNoCase( step.arg.c_str() ) == 0 )
					obj = o;
			std::string all;
			Drawable *d = obj != nullptr ? obj->getDrawable() : nullptr;
			if ( d != nullptr )
			{
				const ModelConditionFlags flags = d->getModelConditionFlags();
				for ( Int bit = 0; bit < flags.size(); ++bit )
				{
					const char *name = flags.getBitNameIfSet( bit );
					if ( name != nullptr )
						all += std::string( " " ) + name;
				}
				all += ";";
				for ( DrawModule **dm = d->getDrawModules(); dm != nullptr && *dm != nullptr; ++dm )
				{
					const ObjectDrawInterface *di = ( *dm )->getObjectDrawInterface();
					AsciiString anim;
					Real frame = 0.0f;
					if ( di != nullptr && di->clientOnly_getAnimationFrame( &anim, &frame ) )
					{
						char one[200];
						snprintf( one, sizeof( one ), " %s at %.1f;", anim.str(), frame );
						all += one;
					}
				}
				char tail[96];
				snprintf( tail, sizeof( tail ), " facing %.0f, %s", obj->getOrientation() * 180.0f / PI,
					obj->getAI() != nullptr && obj->getAI()->isMoving() ? "moving" : "still" );
				all += tail;
			}
			log( "frame %d: ui: anim %s:%s", (int)s_frame, step.arg.c_str(), d != nullptr ? all.c_str() : " none" );
		}
		else if ( step.action == "bases" && TheGameLogic != nullptr && ThePlayerList != nullptr )
		{
			// Tiberium Project @feature (the test) each match player's base: its first structure or Crawler, where, and
			// its zone (-1: none)
			std::string all;
			for ( Int i = 0; i < ThePlayerList->getPlayerCount(); ++i )
			{
				Player *p = ThePlayerList->getNthPlayer( i );
				if ( p == nullptr || ( p->getPlayerType() != PLAYER_HUMAN && p->getPlayerType() != PLAYER_COMPUTER ) || p == ThePlayerList->getNeutralPlayer() )
					continue;
				const Object *base = nullptr;
				for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && base == nullptr; o = o->getNextObject() )
					if ( o->getControllingPlayer() == p && !o->isEffectivelyDead() && ( o->isKindOf( KINDOF_STRUCTURE ) || TiberiumStart::isCrawler( o ) ) )
						base = o;
				char one[200];
				if ( base != nullptr )
					snprintf( one, sizeof( one ), " p%d %s at %.0f %.0f (zone %d);", (int)i, base->getTemplate()->getName().str(), base->getPosition()->x,
						base->getPosition()->y, (int)TiberiumZones::zoneAt( base->getPosition() ) );
				else
					snprintf( one, sizeof( one ), " p%d none;", (int)i );
				all += one;
			}
			log( "frame %d: ui: bases%s", (int)s_frame, all.c_str() );
		}
		else if ( step.action == "where" && TheGameLogic != nullptr )
		{
			// where the spawned objects are, and whether held
			std::string all;
			for ( size_t i = 0; i < s_spawned.size(); ++i )
			{
				const Object *o = TheGameLogic->findObjectByID( s_spawned[i] );
				if ( o == nullptr )
					continue;
				char one[160];
				snprintf( one, sizeof( one ), " %s at %.0f %.0f%s (zone %d);", o->getTemplate()->getName().str(), o->getPosition()->x,
					o->getPosition()->y, o->isDisabled() ? " held" : "", (int)TiberiumZones::zoneAt( o->getPosition() ) );
				all += one;
			}
			log( "frame %d: ui: where%s", (int)s_frame, all.c_str() );
		}
		else if ( step.action == "stranded" && TheGameLogic != nullptr && TheAI != nullptr && TheAI->pathfinder() != nullptr )
		{
			// Tiberium Project @feature (the test, 03.11) "stranded": every unit on the ground standing in a cell its locomotors
			// may not enter (a cliff, water, a structure's cell), with the cell's type, its state and how long it has been
			// blocked, then how many (a unit held there finds no path out)
			static const char *const TYPES[] = { "clear", "water", "cliff", "rubble", "obstacle", "bridge impassable", "impassable" };
			Pathfinder *pf = TheAI->pathfinder();
			Int count = 0;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr; o = o->getNextObject() )
			{
				AIUpdateInterface *ai = o->getAI();
				// (the flying left out by their status and surfaces, aircraft on their pads by their kind, taxiing on the ground:
				// asking an object its height sets the caches a save keeps)
				if ( ai == nullptr || o->isEffectivelyDead() || o->getContainedBy() != nullptr || o->isKindOf( KINDOF_STRUCTURE )
					|| o->isKindOf( KINDOF_AIRCRAFT ) || o->isAirborneTarget() || ai->getCurLocomotor() == nullptr
					|| ( ai->getLocomotorSet().getValidSurfaces() & LOCOMOTORSURFACE_AIR ) != 0
					|| pf->validMovementPosition( FALSE, o->getLayer(), ai->getLocomotorSet(), o->getPosition() ) )
					continue;
#if RTS_ZEROHOUR
				// (a squad's own object takes no cells: its soldiers do)
				if ( !ai->holdsPathfindCells() )
					continue;
				const Bool soldier = SquadUpdate::getSquadOf( o ) != nullptr;
#else
				const Bool soldier = FALSE;
#endif
				ICoord2D at;
				pf->worldToCell( o->getPosition(), &at );
				const PathfindCell *cell = pf->getCell( o->getLayer(), at.x, at.y );
				const Int type = cell != nullptr ? (Int)cell->getType() : -1;
				++count;
				log( "frame %d: stranded #%u %s of player %d at %.1f %.1f (cell %d %d, %s): AI state %d%s, blocked %d frames%s",
					(int)s_frame, (unsigned)o->getID(), o->getTemplate()->getName().str(),
					o->getControllingPlayer() != nullptr ? (int)o->getControllingPlayer()->getPlayerIndex() : -1,
					o->getPosition()->x, o->getPosition()->y, (int)at.x, (int)at.y,
					type >= 0 && type < (Int)ARRAY_SIZE( TYPES ) ? TYPES[type] : "no cell",
					(int)ai->getAIStateType(), ai->isMoving() ? ", moving" : ai->isIdle() ? ", idle" : "",
					(int)ai->getNumFramesBlocked(), soldier ? ", a squad's soldier" : "" );
			}
			log( "frame %d: stranded: %d", (int)s_frame, (int)count );
		}
		else if ( step.action == "cellmap" && TheAI != nullptr && TheAI->pathfinder() != nullptr )
		{
			// Tiberium Project @feature (the test, 03.11) "cellmap=x,y,r": the ground's pathfinder cells round the world spot x,y,
			// r cells each way, a row a line from the north: . clear, w water, c cliff, r rubble, o a structure's, b a
			// bridge's impassable part, x impassable; a unit's cell in capitals, U a clear one (C: a unit in a cliff cell)
			Real x = 0.0f, y = 0.0f;
			Int r = 10;
			sscanf( step.arg.c_str(), "%f,%f,%d", &x, &y, &r );
			r = r < 1 ? 1 : r > 30 ? 30 : r;
			Pathfinder *pf = TheAI->pathfinder();
			const Coord3D spot = { x, y, 0.0f };
			ICoord2D mid;
			pf->worldToCell( &spot, &mid );
			static const char KINDS[] = ".wcrobx";
			log( "frame %d: cellmap round %.0f %.0f (cell %d %d), %d each way, cells %d to %d across", (int)s_frame, x, y,
				(int)mid.x, (int)mid.y, (int)r, (int)( mid.x - r ), (int)( mid.x + r ) );
			for ( Int cy = mid.y + r; cy >= mid.y - r; --cy )
			{
				std::string row;
				for ( Int cx = mid.x - r; cx <= mid.x + r; ++cx )
				{
					const PathfindCell *cell = pf->getCell( LAYER_GROUND, cx, cy );
					const Int type = cell != nullptr ? (Int)cell->getType() : -1;
					char c = type >= 0 && type < (Int)( sizeof( KINDS ) - 1 ) ? KINDS[type] : ' ';
					if ( cell != nullptr && cell->getPosUnit() != INVALID_ID )
						c = c == '.' ? 'U' : (char)toupper( (unsigned char)c );
					row += c;
				}
				log( "frame %d: cellmap %4d %s", (int)s_frame, (int)cy, row.c_str() );
			}
		}
		else if ( step.action == "victims" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "victims=Template": what each of that kind (up to eight) is attacking,
			// and each turret's target: name, id and health (a turret firing at something it never hurts)
			Int shown = 0;
			for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr && shown < 8; obj = obj->getNextObject() )
			{
				if ( obj->getTemplate()->getName().compareNoCase( step.arg.c_str() ) != 0 || obj->getAI() == nullptr )
					continue;
				++shown;
				AIUpdateInterface *ai = obj->getAI();
				std::string what;
				for ( Int t = -1; t < (Int)MAX_TURRETS; ++t )
				{
					const Object *v = t < 0 ? ai->getCurrentVictim() : ai->getTurretTargetObject( (WhichTurretType)t, FALSE );
					if ( t >= 0 && !ai->isTurretEnabled( (WhichTurretType)t ) && v == nullptr )
						continue;
					char one[160], who[16];
					const BodyModuleInterface *vb = v != nullptr ? v->getBodyModule() : nullptr;
					snprintf( who, sizeof( who ), t < 0 ? "victim" : "turret %d", (int)t );
					snprintf( one, sizeof( one ), "%s%s %s #%u (%s, health %.0f, %.0f away)", what.empty() ? "" : "; ",
						who, v != nullptr ? v->getTemplate()->getName().str() : "none",
						v != nullptr ? (unsigned)v->getID() : 0u,
						v == nullptr ? "-" : ( obj->getRelationship( v ) == ENEMIES ? "enemy" : obj->getRelationship( v ) == NEUTRAL ? "neutral" : "ally" ),
						vb != nullptr ? vb->getHealth() : -1.0f,
						v != nullptr ? WWMath::Sqrt( ThePartitionManager->getDistanceSquared( obj, v, FROM_CENTER_2D ) ) : 0.0f );
					what += one;
				}
				log( "frame %d: ui: victims %s #%u: %s", (int)s_frame, obj->getTemplate()->getName().str(), (unsigned)obj->getID(), what.c_str() );
			}
			if ( shown == 0 )
				log( "frame %d: ui: victims %s: none", (int)s_frame, step.arg.c_str() );
		}
#endif
#if RTS_ZEROHOUR
#if RTS_ZEROHOUR
		else if ( step.action == "menu" )
		{
			// the Tiberium main menu: "main,N", "side,N", "difficulty,N", "style,N" click a part; "pop" leaves the shell's top
			// screen; nothing: what the menu shows.
			// The shell's top screen is written with it.
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			Bool took = FALSE;
			if ( !f.empty() && f[0] == "pop" && TheShell != nullptr )
			{
				// (the screen on top left, as its own Back button leaves it; never the main menu itself, where a screen
				// that was to be left did not come up)
				WindowLayout *onTop = TheShell->top();
				if ( onTop != nullptr && strstr( onTop->getFilename().str(), "MainMenu.wnd" ) == nullptr )
				{
					TheShell->pop();
					took = TRUE;
				}
			}
			else if ( !f.empty() && !f[0].empty() )
				took = TiberiumMenu::testClick( f[0].c_str(), f.size() > 1 ? atoi( f[1].c_str() ) : 0 );
			char what[256];
			TiberiumMenu::describe( what, sizeof( what ) );
			WindowLayout *top = TheShell != nullptr ? TheShell->top() : nullptr;
			log( "frame %d: ui: menu %s%s: %s; the shell's screen %s", (int)s_frame, step.arg.c_str(), step.arg.empty() ? "" : ( took ? " (taken)" : " (missed)" ), what,
				top != nullptr ? top->getFilename().str() : "none" );
		}
		else if ( step.action == "wclick" && TheWindowManager != nullptr && TheDisplay != nullptr && TheMouse != nullptr )
		{
			// "wclick=X,Y" (fractions of the screen; ",right" for the right button): a mouse click given to the window
			// manager as the mouse gives it, so it finds the window under the point itself and that window's own input
			// takes it (the menu= and skirmish= steps press a part's action without the mouse)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			if ( f.size() >= 2 )
			{
				ICoord2D at;
				at.x = (Int)( atof( f[0].c_str() ) * TheDisplay->getWidth() );
				at.y = (Int)( atof( f[1].c_str() ) * TheDisplay->getHeight() );
				const Bool right = f.size() > 2 && f[2] == "right";
				s_uiMouse = TRUE;
				s_uiMouseX = (Real)atof( f[0].c_str() );
				s_uiMouseY = (Real)atof( f[1].c_str() );
				TheMouse->setPosition( at.x, at.y );
				const WinInputReturnCode down = TheWindowManager->winProcessMouseEvent( right ? GWM_RIGHT_DOWN : GWM_LEFT_DOWN, &at, nullptr );
				const WinInputReturnCode up = TheWindowManager->winProcessMouseEvent( right ? GWM_RIGHT_UP : GWM_LEFT_UP, &at, nullptr );
				log( "frame %d: ui: window click at %d,%d%s: %s", (int)s_frame, (int)at.x, (int)at.y, right ? " (right)" : "",
					down == WIN_INPUT_USED || up == WIN_INPUT_USED ? "a window took it" : "no window took it" );
			}
		}
		else if ( step.action == "leave" && TheGameLogic != nullptr )
		{
			// the game left for the shell, as the in-game menu's Exit and its Yes leave it (the menu itself pauses the
			// game, and this test's frames are the logic's: it could not go on from there)
			// (GameLogic::quit itself only opens that menu while none is up: what it does once one is, done here)
			if ( TheGameLogic->isInGame() && !TheGameLogic->isInShellGame() )
			{
				TheGameLogic->setGamePaused( FALSE );
				TheGameLogic->exitGame();
			}
			log( "frame %d: ui: left the game", (int)s_frame );
		}
		else if ( step.action == "skirmish" )
		{
			// the Tiberium skirmish screen: "player|faction|team|color,ROW,ENTRY", "cash,ENTRY", "open,ROW,FIELD",
			// "start|unstart,POSITION", "limit", "maps", "options", "reset", "play", "back", and with the map list up
			// "maprow,ROW", "maptab,N", "mapuse", "mapback"; nothing: what the screen shows
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			Bool took = FALSE;
			if ( !f.empty() && !f[0].empty() )
				took = TiberiumSkirmish::testClick( f[0].c_str(), f.size() > 1 ? atoi( f[1].c_str() ) : 0, f.size() > 2 ? atoi( f[2].c_str() ) : 0 );
			char what[1024];
			TiberiumSkirmish::describe( what, sizeof( what ) );
			WindowLayout *top = TheShell != nullptr ? TheShell->top() : nullptr;
			log( "frame %d: ui: skirmish %s%s: %s; the shell's screen %s", (int)s_frame, step.arg.c_str(), step.arg.empty() ? "" : ( took ? " (taken)" : " (missed)" ), what,
				top != nullptr ? top->getFilename().str() : "none" );
		}
		else if ( step.action == "settings" )
		{
			// the Tiberium settings panel: "open"; "tab,N"; "option,ROW,CHOICE"; "accept", "cancel", "defaults"; nothing:
			// what it shows
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			Bool took = FALSE;
			if ( !f.empty() && f[0] == "open" )
			{
				TiberiumSettings::open();
				took = TiberiumSettings::isOpen();
			}
			else if ( !f.empty() && !f[0].empty() )
				took = TiberiumSettings::testClick( f[0].c_str(), f.size() > 1 ? atoi( f[1].c_str() ) : 0, f.size() > 2 ? atoi( f[2].c_str() ) : 0 );
			char what[256];
			TiberiumSettings::describe( what, sizeof( what ) );
			log( "frame %d: ui: settings %s%s: %s", (int)s_frame, step.arg.c_str(), step.arg.empty() ? "" : ( took ? " (taken)" : " (missed)" ), what );
		}
#endif
		else if ( step.action == "rawkey" && TheMessageStream != nullptr )
		{
			// Tiberium Project @feature (the test) "rawkey=NAME[,shift|ctrl|alt]": a key pressed and let go, as the keyboard puts
			// it on the message stream (TAB, T, Y, U, I, O, W, DEL, SPACE, the digits 0 to 9), so every translator sees it in turn
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			static const struct { const char *name; Int key; } keys[] = { { "TAB", KEY_TAB }, { "T", KEY_T }, { "Y", KEY_Y },
				{ "U", KEY_U }, { "I", KEY_I }, { "O", KEY_O }, { "W", KEY_W }, { "DEL", KEY_DEL }, { "SPACE", KEY_SPACE },
				{ "0", KEY_0 }, { "1", KEY_1 }, { "2", KEY_2 }, { "3", KEY_3 }, { "4", KEY_4 }, { "5", KEY_5 }, { "6", KEY_6 },
				{ "7", KEY_7 }, { "8", KEY_8 }, { "9", KEY_9 } };
			Int key = -1;
			for ( size_t k = 0; k < sizeof( keys ) / sizeof( keys[0] ) && !f.empty(); ++k )
				if ( f[0] == keys[k].name )
					key = keys[k].key;
			Int mods = 0;
			for ( size_t k = 1; k < f.size(); ++k )
				mods |= f[k] == "shift" ? KEY_STATE_LSHIFT : ( f[k] == "ctrl" ? KEY_STATE_LCONTROL : ( f[k] == "alt" ? KEY_STATE_LALT : 0 ) );
			if ( key >= 0 )
			{
				// (Tiberium Project @bugfix (11.27) the modifier's own key first and last, as a keyboard sends them: the meta
				// translator takes a change of modifiers as an event of its own, Ctrl's force attack, and ate a key that
				// brought the change with it, so a Ctrl+1 after a plain key made no group)
				const Int modKey = ( mods & KEY_STATE_LCONTROL ) ? KEY_LCTRL : ( ( mods & KEY_STATE_LSHIFT ) ? KEY_LSHIFT : ( ( mods & KEY_STATE_LALT ) ? KEY_LALT : -1 ) );
				if ( modKey >= 0 )
				{
					GameMessage *modDown = TheMessageStream->appendMessage( GameMessage::MSG_RAW_KEY_DOWN );
					modDown->appendIntegerArgument( modKey );
					modDown->appendIntegerArgument( KEY_STATE_DOWN | mods );
				}
				GameMessage *down = TheMessageStream->appendMessage( GameMessage::MSG_RAW_KEY_DOWN );
				down->appendIntegerArgument( key );
				down->appendIntegerArgument( KEY_STATE_DOWN | mods );
				GameMessage *up = TheMessageStream->appendMessage( GameMessage::MSG_RAW_KEY_UP );
				up->appendIntegerArgument( key );
				up->appendIntegerArgument( KEY_STATE_UP | mods );
				if ( modKey >= 0 )
				{
					GameMessage *modUp = TheMessageStream->appendMessage( GameMessage::MSG_RAW_KEY_UP );
					modUp->appendIntegerArgument( modKey );
					modUp->appendIntegerArgument( KEY_STATE_UP );
				}
			}
			log( "frame %d: ui: raw key %s%s", (int)s_frame, step.arg.c_str(), key >= 0 ? " sent" : " (unknown)" );
		}
		else if ( step.action == "stancekey" && TheMessageStream != nullptr )
		{
			// "stancekey=N": the N-th stance's hotkey, as the key map sends it (0 aggressive, 1 guard, 2 hold position,
			// 3 hold fire)
			const Int n = atoi( step.arg.c_str() );
			if ( n >= 0 && n < 4 )
				TheMessageStream->appendMessage( (GameMessage::Type)( GameMessage::MSG_META_TIBERIUM_STANCE_AGGRESSIVE + n ) );
			// (and the key the map has for it: Alt+A, Alt+S, Alt+D, Alt+F unless the player's key map names another)
			Int key = -1, mods = -1;
			for ( const MetaMapRec *map = TheMetaMap != nullptr ? TheMetaMap->getFirstMetaMapRec() : nullptr; map != nullptr; map = map->m_next )
				if ( map->m_meta == GameMessage::MSG_META_TIBERIUM_STANCE_AGGRESSIVE + n )
				{
					key = (Int)map->m_key;
					mods = (Int)map->m_modState;
				}
			static const Int letters[4] = { MK_A, MK_S, MK_D, MK_F };
			log( "frame %d: ui: stance key %d sent; bound to key %d (%s) with modifiers %d (%s)", (int)s_frame, (int)n, (int)key,
				n >= 0 && n < 4 && key == letters[n] ? "its letter" : "another key", (int)mods, mods == ALT ? "Alt" : "not Alt alone" );
		}
		else if ( step.action == "stance" && TheGameLogic != nullptr )
		{
			// "stance=k,NAME": the k-th spawned object takes the stance (AGGRESSIVE, GUARD, HOLD_POSITION, HOLD_FIRE);
			// "stance=sel,NAME": the selected units, by the command the stance buttons send
			static const char *const names[] = { "AGGRESSIVE", "GUARD", "HOLD_POSITION", "HOLD_FIRE" };
			char who[32] = "", name[32] = "";
			sscanf( step.arg.c_str(), "%31[^,],%31s", who, name );
			Int stance = STANCE_NONE;
			for ( Int k = 0; k < STANCE_COUNT; ++k )
				if ( strcmp( name, names[ k ] ) == 0 )
					stance = k;
			if ( stance == STANCE_NONE )
				log( "frame %d: ui: stance %s: no such stance", (int)s_frame, name );
			else if ( strcmp( who, "sel" ) == 0 && TheMessageStream != nullptr )
			{
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_TIBERIUM_SET_STANCE );
				msg->appendIntegerArgument( stance );
				log( "frame %d: ui: stance %s sent for the selection", (int)s_frame, name );
			}
			else
			{
				// (Tiberium Project: "stance=tk,NAME": the fight target made for the k-th spawned object)
				const Bool target = who[ 0 ] == 't';
				const Int index = atoi( who + ( target ? 1 : 0 ) );
				const std::vector<ObjectID> &ids = target ? s_spawnTargets : s_spawned;
				Object *obj = index >= 0 && index < (Int)ids.size() ? TheGameLogic->findObjectByID( ids[ index ] ) : nullptr;
				AIUpdateInterface *ai = obj != nullptr ? obj->getAI() : nullptr;
				if ( ai != nullptr )
					ai->setStance( (StanceType)stance );
				log( "frame %d: ui: stance %s for object %d: %s", (int)s_frame, name, (int)index,
					ai == nullptr ? "no such unit" : ( ai->getStance() == stance ? "taken" : "not one it can take" ) );
			}
		}
#endif
		else if ( step.action == "queueorder" && TheGameLogic != nullptr && TheMessageStream != nullptr && TheThingFactory != nullptr
			&& ThePlayerList != nullptr && TheBuildAssistant != nullptr )
		{
			// Tiberium Project @feature (the test, 15.12) "queueorder=Template": one of that kind queued at the local player's
			// first producer that can make it now, by the command its build button sends (the producer named, as the sidebar's)
			const ThingTemplate *kind = TheThingFactory->findTemplate( step.arg.c_str() );
			Object *producer = nullptr;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && kind != nullptr && producer == nullptr; o = o->getNextObject() )
				if ( o->getControllingPlayer() == ThePlayerList->getLocalPlayer() && !o->isEffectivelyDead()
					&& o->getProductionUpdateInterface() != nullptr && TheBuildAssistant->canMakeUnit( o, kind ) == CANMAKE_OK
					&& o->getProductionUpdateInterface()->canQueueCreateUnit( kind ) == CANMAKE_OK )
					producer = o;
			if ( producer != nullptr )
			{
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_QUEUE_UNIT_CREATE );
				msg->appendIntegerArgument( kind->getTemplateID() );
				msg->appendIntegerArgument( producer->getProductionUpdateInterface()->requestUniqueUnitID() );
				msg->appendObjectIDArgument( producer->getID() );
			}
			log( "frame %d: ui: queue order %s%s%s", (int)s_frame, step.arg.c_str(), producer != nullptr ? " at " : ": no producer can make it now",
				producer != nullptr ? producer->getTemplate()->getName().str() : "" );
		}
		else if ( step.action == "buildorder" && TheMessageStream != nullptr && TheThingFactory != nullptr && TheTacticalView != nullptr
			&& TheBuildAssistant != nullptr && ThePlayerList != nullptr )
		{
			// Tiberium Project @feature (the test, 15.12) "buildorder=Template,dx,dy[,angle]": the selection told to build that kind
			// at the view's centre offset by dx,dy (the nearest place it may stand, rings out to 800 units), by the command a
			// placement's click sends (it waits in the command list till the logic's next frame, as a click's does)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const ThingTemplate *tmpl = f.empty() ? nullptr : TheThingFactory->findTemplate( f[0].c_str() );
			const Real angle = f.size() > 3 ? (Real)atof( f[3].c_str() ) : 0.0f;
			Player *player = ThePlayerList->getLocalPlayer();
			Coord3D at = TheTacticalView->getPosition();
			at.x += f.size() > 1 ? (Real)atof( f[1].c_str() ) : 0.0f;
			at.y += f.size() > 2 ? (Real)atof( f[2].c_str() ) : 0.0f;
			at.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( at.x, at.y ) : 0.0f;
			Object *picker = !s_spawned.empty() ? TheGameLogic->findObjectByID( s_spawned[0] ) : nullptr;
			const UnsignedInt opts = BuildAssistant::TERRAIN_RESTRICTIONS | BuildAssistant::NO_OBJECT_OVERLAP;
			Bool found = tmpl != nullptr && TheBuildAssistant->isLocationLegalToBuild( &at, tmpl, angle, opts, picker, player ) == LBC_OK;
			const Coord3D wanted = at;
			for ( Int ring = 1; ring <= 16 && !found && tmpl != nullptr; ++ring )
			{
				for ( Int k = 0; k < 8 * ring && !found; ++k )
				{
					const Real a = 2.0f * PI * k / ( 8 * ring );
					Coord3D p = wanted;
					p.x += ring * 50.0f * Cos( a );
					p.y += ring * 50.0f * Sin( a );
					p.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f;
					if ( TheBuildAssistant->isLocationLegalToBuild( &p, tmpl, angle, opts, picker, player ) == LBC_OK )
					{
						at = p;
						found = TRUE;
					}
				}
			}
			if ( found )
			{
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_DOZER_CONSTRUCT );
				msg->appendIntegerArgument( tmpl->getTemplateID() );
				msg->appendLocationArgument( at );
				msg->appendRealArgument( angle );
			}
			log( "frame %d: ui: build order %s at %.0f %.0f: %s", (int)s_frame, step.arg.c_str(), at.x, at.y,
				tmpl == nullptr ? "no such kind" : ( found ? "sent" : "no place it may stand" ) );
		}
		else if ( step.action == "powerready" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test, 07.37) "powerready=k": the k-th spawned object's powers, each with the frame it
			// is ready at (when a power's recharge began: at its order, or as its ability started)
			const Int index = atoi( step.arg.c_str() );
			Object *obj = index >= 0 && index < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[ index ] ) : nullptr;
			std::string text;
			for ( BehaviorModule **m = obj != nullptr ? obj->getBehaviorModules() : nullptr; m != nullptr && *m != nullptr; ++m )
			{
				SpecialPowerModuleInterface *sp = ( *m )->getSpecialPower();
				if ( sp == nullptr || sp->getSpecialPowerTemplate() == nullptr )
					continue;
				char part[160];
				snprintf( part, sizeof( part ), " %s ready at %u%s;", sp->getSpecialPowerTemplate()->getName().str(),
					(unsigned)sp->getReadyFrame(), sp->isReady() ? " (ready)" : "" );
				text += part;
			}
			log( "frame %d: ui: powers of object %d (logic frame %u):%s", (int)s_frame, (int)index, (unsigned)TheGameLogic->getFrame(),
				obj == nullptr ? " no such object" : text.c_str() );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "rank" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test, 04.21) "rank=k,level": the k-th spawned object made that rank (0 regular to 3
			// heroic), then what its modifiers make of its damage, rate of fire and armor, its health, and its weapon bonus
			// conditions (Zero Hour's VETERAN, ELITE and HERO among them)
			Int k = -1, level = 0;
			sscanf( step.arg.c_str(), "%d,%d", &k, &level );
			Object *obj = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			if ( obj != nullptr && obj->getExperienceTracker() != nullptr && level >= LEVEL_REGULAR && level < LEVEL_COUNT )
				obj->getExperienceTracker()->setVeterancyLevel( (VeterancyLevel)level, FALSE );
			BodyModuleInterface *body = obj != nullptr ? obj->getBodyModule() : nullptr;
			log( "frame %d: ui: rank %s: level %d damage %.4f rate of fire %.4f armor %.4f health %.1f of %.1f bonus conditions %X",
				(int)s_frame, step.arg.c_str(), obj != nullptr ? (int)obj->getVeterancyLevel() : -1,
				obj != nullptr ? obj->getAttributeModifierScalar( MODIFIER_DAMAGE ) : 0.0f,
				obj != nullptr ? obj->getAttributeModifierScalar( MODIFIER_RATE_OF_FIRE ) : 0.0f,
				obj != nullptr ? obj->getAttributeModifierScalar( MODIFIER_ARMOR ) : 0.0f,
				body != nullptr ? body->getHealth() : 0.0f, body != nullptr ? body->getMaxHealth() : 0.0f,
				obj != nullptr ? (unsigned)obj->getWeaponBonusCondition() : 0u );
		}
#endif
		else if ( step.action == "attackorder" && TheGameLogic != nullptr && TheMessageStream != nullptr )
		{
			// Tiberium Project @feature (the test, 15.12) "attackorder=k": the selection sent to attack the k-th spawned object,
			// by the command a click on it sends (a click picks by what is drawn, which a run without drawing does not have)
			const Int index = atoi( step.arg.c_str() );
			Object *obj = index >= 0 && index < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[ index ] ) : nullptr;
			if ( obj != nullptr )
			{
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_DO_ATTACK_OBJECT );
				msg->appendObjectIDArgument( obj->getID() );
			}
			log( "frame %d: ui: attack order on object %d%s", (int)s_frame, (int)index, obj == nullptr ? ": no such object" : "" );
		}
		else if ( step.action == "follow" && TheGameLogic != nullptr && TheTacticalView != nullptr )
		{
			// "follow=k": the camera follows the k-th spawned object (as a script's follow does); "follow=-1" lets go
			const Int index = atoi( step.arg.c_str() );
			Object *obj = index >= 0 && index < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[ index ] ) : nullptr;
			TheTacticalView->setCameraLock( obj != nullptr ? obj->getID() : INVALID_ID );
			if ( obj != nullptr )
				TheTacticalView->setSnapMode( View::LOCK_FOLLOW, 0.0f );
			log( "frame %d: ui: the camera %s", (int)s_frame, obj != nullptr ? "follows the object" : "follows nothing" );
		}
		else if ( step.action == "trace" && TheGameLogic != nullptr )
		{
			char kind[128] = "";
			char bone[64] = "";
			Int count = 60;
			sscanf( step.arg.c_str(), "%127[^,],%d,%63[^,]", kind, &count, bone );
			s_traceTemplate = kind;
			s_traceBone = bone;
			s_traceLeft = count;
			s_traceStart = std::chrono::steady_clock::now();
			log( "frame %d: ui: trace %s for %d updates (logic frame %u)", (int)s_frame, kind, (int)count, (unsigned)TheGameLogic->getFrame() );
		}
		else if ( step.action == "pace" && TheGameLogic != nullptr )
		{
#if defined(_WIN32)
			// (the displays attached to the desktop and their refresh rates: what a synced frame rate is held to)
			if ( s_paceDrawn < 0 )
			{
				for ( DWORD n = 0; n < 16; ++n )
				{
					DISPLAY_DEVICEA dev;
					memset( &dev, 0, sizeof( dev ) );
					dev.cb = sizeof( dev );
					if ( !EnumDisplayDevicesA( nullptr, n, &dev, 0 ) )
						break;
					if ( ( dev.StateFlags & DISPLAY_DEVICE_ATTACHED_TO_DESKTOP ) == 0 )
						continue;
					DEVMODEA mode;
					memset( &mode, 0, sizeof( mode ) );
					mode.dmSize = sizeof( mode );
					if ( EnumDisplaySettingsA( dev.DeviceName, ENUM_CURRENT_SETTINGS, &mode ) )
						log( "frame %d: ui: display %s (%s)%s: %lu by %lu at %lu Hz", (int)s_frame, dev.DeviceName, dev.DeviceString,
							( dev.StateFlags & DISPLAY_DEVICE_PRIMARY_DEVICE ) != 0 ? ", the primary" : "",
							(unsigned long)mode.dmPelsWidth, (unsigned long)mode.dmPelsHeight, (unsigned long)mode.dmDisplayFrequency );
				}
			}
#endif
			const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
			if ( s_paceDrawn >= 0 )
			{
				const double seconds = std::chrono::duration<double>( now - s_paceTime ).count();
				const UnsignedInt frames = TheGameLogic->getFrame() - s_paceLogicFrame;
				// (the particles alive, summed over the systems)
				UnsignedInt particles = 0;
				UnsignedInt particleSystems = 0;
				if ( TheParticleSystemManager != nullptr )
				{
					ParticleSystemManager::ParticleSystemList &systems = TheParticleSystemManager->getAllParticleSystems();
					for ( ParticleSystemManager::ParticleSystemListIt it = systems.begin(); it != systems.end(); ++it )
					{
						if ( *it == nullptr )
							continue;
						particles += (UnsignedInt)(*it)->getParticleCount();
						++particleSystems;
					}
				}
				// (the renderer's clock, which animations run by: its seconds against the logic's, 1.00 when they keep pace)
				const double clockSeconds = ( WW3D::Get_Logic_Time_Milliseconds() - s_paceRenderClock ) * 0.001;
				log( "frame %d: ui: pace: %u logic frames and %d updates in %.2f s: %.2f logic frames a second, %.2f updates a second, the renderer's clock %.2f s (%.2f of the logic's), %u particles in %u systems (logic frame %u)",
					(int)s_frame, (unsigned)frames, (int)( s_drawnFrame - s_paceDrawn ), seconds, seconds > 0.0 ? frames / seconds : 0.0,
					seconds > 0.0 ? ( s_drawnFrame - s_paceDrawn ) / seconds : 0.0, clockSeconds,
					frames > 0 ? clockSeconds * LOGICFRAMES_PER_SECOND / frames : 0.0,
					(unsigned)particles, (unsigned)particleSystems, (unsigned)TheGameLogic->getFrame() );
			}
			else
				log( "frame %d: ui: pace: started (logic frame %u)", (int)s_frame, (unsigned)TheGameLogic->getFrame() );
			s_paceTime = now;
			s_paceLogicFrame = TheGameLogic->getFrame();
			s_paceDrawn = s_drawnFrame;
			s_paceRenderClock = WW3D::Get_Logic_Time_Milliseconds();
		}
		else if ( step.action == "fly" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) every object of a template in flight: its height, its velocity, the
			// height its locomotor holds it at, and how its model was tilted as last drawn (pitch, roll and yaw off its
			// heading, in degrees: an aircraft's shaking, C&C4's Medusa's and Arcus Bomber's)
			s_flyTemplates.insert( upperName( step.arg.c_str() ) );
			Int shown = 0;
			for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr && shown < 8; obj = obj->getNextObject() )
			{
				if ( obj->getTemplate()->getName().compareNoCase( step.arg.c_str() ) != 0 )
					continue;
				++shown;
				const PhysicsBehavior *physics = obj->getPhysics();
				const AIUpdateInterface *ai = obj->getAI();
				const Locomotor *loco = ai != nullptr ? ai->getCurLocomotor() : nullptr;
				Coord3D vel;
				vel.zero();
				if ( physics != nullptr )
					vel = *physics->getVelocity();
				char tilt[96] = ", not drawn";
				std::map<UnsignedInt, Coord3D>::const_iterator drawn = s_drawnTilt.find( (UnsignedInt)obj->getID() );
				if ( drawn != s_drawnTilt.end() )
					snprintf( tilt, sizeof( tilt ), ", drawn pitch %.2f roll %.2f yaw %.2f", drawn->second.x, drawn->second.y, drawn->second.z );
				log( "frame %d: ui: fly %s #%u at %.2f %.2f %.2f facing %.1f height %.2f (holds %.0f) velocity %.3f %.3f %.3f%s%s",
					(int)s_frame, obj->getTemplate()->getName().str(), (unsigned)obj->getID(), obj->getPosition()->x,
					obj->getPosition()->y, obj->getPosition()->z, obj->getOrientation() * 180.0f / PI, obj->getHeightAboveTerrain(),
					loco != nullptr ? loco->getPreferredHeight() : 0.0f, vel.x, vel.y, vel.z, tilt,
					obj->isAirborneTarget() ? ", airborne" : "" );
			}
			if ( shown == 0 )
				log( "frame %d: ui: fly %s: none", (int)s_frame, step.arg.c_str() );
		}
		else if ( step.action == "yard" && TheGameLogic != nullptr && ThePlayerList != nullptr )
		{
			// the local player's construction yard (Kane's Wrath's base): its state; "place,dx,dy" places the
			// ready structure at the nearest legal spot to the yard's position + dx,dy, by the message a
			// player's click on the ground sends (MSG_TIBERIUM_BASE_PLACE); "place,dx,dy,anywhere" picks the
			// spot by the ground alone, so the logic's own check of the build areas is what is tested
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			Player *me = ThePlayerList->getLocalPlayer();
			Object *yard = nullptr;
			BaseConstructionUpdate *base = nullptr;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && base == nullptr; o = o->getNextObject() )
			{
				if ( o->getControllingPlayer() == me && !o->isEffectivelyDead() && BaseConstructionUpdate::find( o ) != nullptr )
				{
					yard = o;
					base = BaseConstructionUpdate::find( o );
				}
			}
			if ( base == nullptr )
			{
				log( "frame %d: ui: yard: none", (int)s_frame );
			}
			else
			{
				const ThingTemplate *tmpl = base->getBuilding();
				Bool sent = FALSE;
				Coord3D at = *yard->getPosition();
				if ( !f.empty() && f[0] == "place" && base->isReady() && TheBuildAssistant != nullptr )
				{
					at.x += f.size() > 1 ? (Real)atof( f[1].c_str() ) : 0.0f;
					at.y += f.size() > 2 ? (Real)atof( f[2].c_str() ) : 0.0f;
					const Coord3D wanted = at;
					const UnsignedInt opts = BuildAssistant::TERRAIN_RESTRICTIONS | BuildAssistant::NO_OBJECT_OVERLAP;
					Bool found = FALSE;
					for ( Int ring = 0; ring <= 16 && !found; ++ring )
					{
						for ( Int k = 0; k < ( ring > 0 ? 8 * ring : 1 ) && !found; ++k )
						{
							const Real a = ring > 0 ? 2.0f * PI * k / ( 8 * ring ) : 0.0f;
							Coord3D p = wanted;
							p.x += ring * 50.0f * Cos( a );
							p.y += ring * 50.0f * Sin( a );
							p.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f;
							if ( TheBuildAssistant->isLocationLegalToBuild( &p, tmpl, 0.0f, opts, nullptr, me ) == LBC_OK
								&& ( f.size() > 3 && f[3] == "anywhere" ? TRUE : base->isWithinBuildRadius( &p ) ) )
							{
								at = p;
								found = TRUE;
							}
						}
					}
					if ( found && TheMessageStream != nullptr )
					{
						GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_TIBERIUM_BASE_PLACE );
						msg->appendObjectIDArgument( yard->getID() );
						msg->appendLocationArgument( at );
						msg->appendRealArgument( 0.0f );
						sent = TRUE;
					}
				}
				if ( !f.empty() && f[0] == "check" && tmpl != nullptr && TheBuildAssistant != nullptr )
				{
					// "check,dx,dy": the placement test the player's cursor gets there (the shroud included)
					Coord3D p = *yard->getPosition();
					p.x += f.size() > 1 ? (Real)atof( f[1].c_str() ) : 0.0f;
					p.y += f.size() > 2 ? (Real)atof( f[2].c_str() ) : 0.0f;
					p.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f;
					const LegalBuildCode lbc = TheBuildAssistant->isLocationLegalToBuild( &p, tmpl, 0.0f,
						BuildAssistant::TERRAIN_RESTRICTIONS | BuildAssistant::NO_OBJECT_OVERLAP | BuildAssistant::SHROUD_REVEALED | BuildAssistant::IGNORE_STEALTHED,
						nullptr, me );
					log( "frame %d: ui: yard check at %.0f %.0f: legal code %d, within the build areas %d", (int)s_frame, p.x, p.y,
						(int)lbc, (int)base->isWithinBuildRadius( &p ) );
				}
				log( "frame %d: ui: yard %s: %s, %s %.0f%%%s", (int)s_frame, yard->getTemplate()->getName().str(),
					tmpl != nullptr ? tmpl->getName().str() : "idle", base->isReady() ? "ready" : "building", base->getPercent(),
					sent ? " (placed)" : "" );
				if ( sent )
					log( "frame %d: ui: yard place at %.0f %.0f", (int)s_frame, at.x, at.y );
			}
		}
#endif
		else if ( step.action == "ground" && TheMessageStream != nullptr && TheDisplay != nullptr )
		{
			// a player's left click at fx,fy (fractions of the screen), as the mouse sends it: button down, then
			// up (the translators make the click of them; a structure in hand is placed there)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			ICoord2D at;
			at.x = (Int)( ( f.size() > 0 ? atof( f[0].c_str() ) : 0.5 ) * TheDisplay->getWidth() );
			at.y = (Int)( ( f.size() > 1 ? atof( f[1].c_str() ) : 0.5 ) * TheDisplay->getHeight() );
			if ( TheMouse != nullptr )
				TheMouse->setPosition( at.x, at.y );
			GameMessage *down = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_LEFT_BUTTON_DOWN );
			down->appendPixelArgument( at );
			down->appendIntegerArgument( 0 );
			down->appendIntegerArgument( 0 );
			GameMessage *up = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_LEFT_BUTTON_UP );
			up->appendPixelArgument( at );
			up->appendIntegerArgument( 0 );
			up->appendIntegerArgument( 0 );
			Coord3D world;
			const Bool onGround = TheTacticalView != nullptr && TheTacticalView->screenToTerrain( &at, &world );
			log( "frame %d: ui: ground click at %d,%d (world %.0f %.0f)%s", (int)s_frame, (int)at.x, (int)at.y,
				onGround ? world.x : 0.0f, onGround ? world.y : 0.0f, onGround ? "" : " (off the ground)" );
		}
		else if ( step.action == "groundat" && TheMessageStream != nullptr && TheTacticalView != nullptr && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) a player's left click on the ground dx,dy from the first spawned
			// object, at where the view shows that spot (the second click of a power used in steps)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			Object *from = !s_spawned.empty() ? TheGameLogic->findObjectByID( s_spawned[0] ) : nullptr;
			if ( from != nullptr )
			{
				Coord3D world = *from->getPosition();
				world.x += f.size() > 0 ? (Real)atof( f[0].c_str() ) : 0.0f;
				world.y += f.size() > 1 ? (Real)atof( f[1].c_str() ) : 0.0f;
				world.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( world.x, world.y ) : world.z;
				ICoord2D at;
				TheTacticalView->worldToScreen( &world, &at );
				if ( TheMouse != nullptr )
					TheMouse->setPosition( at.x, at.y );
				GameMessage *down = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_LEFT_BUTTON_DOWN );
				down->appendPixelArgument( at );
				down->appendIntegerArgument( 0 );
				down->appendIntegerArgument( 0 );
				GameMessage *up = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_LEFT_BUTTON_UP );
				up->appendPixelArgument( at );
				up->appendIntegerArgument( 0 );
				up->appendIntegerArgument( 0 );
				const CommandButton *pending = TheInGameUI != nullptr ? TheInGameUI->getGUICommand() : nullptr;
				log( "frame %d: ui: ground click at %d,%d (world %.0f %.0f), aiming %s", (int)s_frame, (int)at.x, (int)at.y,
					world.x, world.y, pending != nullptr ? pending->getName().str() : "nothing" );
			}
		}
		else if ( step.action == "fx" && TheFXListStore != nullptr && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) an effect list played dx,dy from the first spawned object, ten
			// units above the ground and facing along +x as a weapon's muzzle would (client side only): to see
			// what its particle systems draw ("fx=<FX list>,dx,dy")
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const FXList *fx = !f.empty() ? TheFXListStore->findFXList( f[0].c_str() ) : nullptr;
			Object *from = !s_spawned.empty() ? TheGameLogic->findObjectByID( s_spawned[0] ) : nullptr;
			if ( fx != nullptr && from != nullptr )
			{
				Coord3D p = *from->getPosition();
				p.x += f.size() > 1 ? (Real)atof( f[1].c_str() ) : 0.0f;
				p.y += f.size() > 2 ? (Real)atof( f[2].c_str() ) : 0.0f;
				p.z = ( TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : p.z ) + 10.0f;
				Matrix3D mtx( true );
				mtx.Set_Translation( Vector3( p.x, p.y, p.z ) );
				// Tiberium Project @feature (the test) "fx=<FX list>,dx,dy,tx,ty": aimed at tx,ty further on (a weapon's
				// target: what its tracers fly to)
				Coord3D to = p;
				const Bool aimed = f.size() > 4;
				if ( aimed )
				{
					to.x += (Real)atof( f[3].c_str() );
					to.y += (Real)atof( f[4].c_str() );
					to.z = ( TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( to.x, to.y ) : to.z ) + 5.0f;
				}
				FXList::doFXPos( fx, &p, &mtx, 0.0f, aimed ? &to : nullptr );
				log( "frame %d: ui: effect %s at %.0f %.0f", (int)s_frame, f[0].c_str(), p.x, p.y );
			}
			else
			{
				log( "frame %d: ui: effect %s not played (%s)", (int)s_frame, f.empty() ? "" : f[0].c_str(),
					fx == nullptr ? "no such effect list" : "nothing spawned" );
			}
		}
		else if ( step.action == "mouse" )
		{
			s_uiMouse = TRUE;
			s_uiMouseX = (Real)atof( step.arg.c_str() );
			const std::string::size_type comma = step.arg.find( ',' );
			s_uiMouseY = comma != std::string::npos ? (Real)atof( step.arg.c_str() + comma + 1 ) : 0.5f;
		}
		else if ( step.action == "build" && TheThingFactory != nullptr && TheTacticalView != nullptr )
		{
			// the selected dozer builds Template at the view's centre, offset by dx,dy (its build-up, watched)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const ThingTemplate *tmpl = f.empty() ? nullptr : TheThingFactory->findTemplate( f[0].c_str() );
			if ( tmpl != nullptr )
			{
				Coord3D at = TheTacticalView->getPosition();
				at.x += f.size() > 1 ? (Real)atof( f[1].c_str() ) : 0.0f;
				at.y += f.size() > 2 ? (Real)atof( f[2].c_str() ) : 0.0f;
				at.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( at.x, at.y ) : 0.0f;
				// the nearest place it may stand (rings out to 800 units), as a player would pick one
				Object *picker = !s_spawned.empty() ? TheGameLogic->findObjectByID( s_spawned[0] ) : nullptr;
				if ( picker != nullptr && TheBuildAssistant != nullptr )
				{
					const UnsignedInt opts = BuildAssistant::TERRAIN_RESTRICTIONS | BuildAssistant::NO_OBJECT_OVERLAP;
					const Coord3D wanted = at;
					Bool found = TheBuildAssistant->isLocationLegalToBuild( &at, tmpl, 0.0f, opts, picker, picker->getControllingPlayer() ) == LBC_OK;
					for ( Int ring = 1; ring <= 16 && !found; ++ring )
					{
						for ( Int k = 0; k < 8 * ring && !found; ++k )
						{
							const Real a = 2.0f * PI * k / ( 8 * ring );
							Coord3D p = wanted;
							p.x += ring * 50.0f * Cos( a );
							p.y += ring * 50.0f * Sin( a );
							p.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f;
							if ( TheBuildAssistant->isLocationLegalToBuild( &p, tmpl, 0.0f, opts, picker, picker->getControllingPlayer() ) == LBC_OK )
							{
								at = p;
								found = TRUE;
							}
						}
					}
				}
				// the first spawned object (a dozer) builds it, as the logic does a player's placement
				// (a test, not a player's command: not with -testCRC)
				Object *builder = !s_spawned.empty() ? TheGameLogic->findObjectByID( s_spawned[0] ) : nullptr;
				if ( builder != nullptr && TheBuildAssistant != nullptr )
				{
					const Int can = (Int)TheBuildAssistant->canMakeUnit( builder, tmpl );
					const Int where = (Int)TheBuildAssistant->isLocationLegalToBuild( &at, tmpl, 0.0f,
						BuildAssistant::TERRAIN_RESTRICTIONS | BuildAssistant::NO_OBJECT_OVERLAP, builder, builder->getControllingPlayer() );
					Object *made = TheBuildAssistant->buildObjectNow( builder, tmpl, &at, 0.0f, builder->getControllingPlayer() );
					log( "frame %d: ui: build at %.0f %.0f: can make %d, location %d, %s", (int)s_frame, at.x, at.y, can, where,
						made != nullptr ? "started" : "refused" );
				}
			}
			log( "frame %d: ui: build %s%s", (int)s_frame, step.arg.c_str(), tmpl != nullptr ? "" : " (no such object)" );
		}
		else if ( step.action == "power" && TheControlBar != nullptr && TheGameLogic != nullptr )
		{
			// the selection uses a location power (Button) at dx,dy from the first spawned object, as a
			// player's click on the ground does (a test, not a player's command: not with -testCRC)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const CommandButton *button = f.empty() ? nullptr : TheControlBar->findCommandButton( AsciiString( f[0].c_str() ) );
			Object *from = !s_spawned.empty() ? TheGameLogic->findObjectByID( s_spawned[0] ) : nullptr;
			if ( button != nullptr && button->getSpecialPowerTemplate() != nullptr && f.size() > 1 && f[1] == "here" )
			{
				// "power=Button,here": a power with no target, used by the selection (as its button's click does)
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_DO_SPECIAL_POWER );
				msg->appendIntegerArgument( button->getSpecialPowerTemplate()->getID() );
				msg->appendIntegerArgument( button->getOptions() );
				msg->appendObjectIDArgument( INVALID_ID );
				log( "frame %d: ui: power %s (no target)", (int)s_frame, f[0].c_str() );
			}
			else if ( button != nullptr && button->getSpecialPowerTemplate() != nullptr && f.size() > 1 && f[1].compare( 0, 5, "name:" ) == 0 )
			{
				// Tiberium Project @feature (the test) "power=Button,name:Template": the selection's power aimed at the first
				// object of that kind (anyone's: a friendly Obelisk to charge, an enemy for the reflector attack)
				const std::string kind = f[1].substr( 5 );
				Object *target = nullptr;
				for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && target == nullptr; o = o->getNextObject() )
					if ( !o->isEffectivelyDead() && o->getTemplate()->getName().compareNoCase( kind.c_str() ) == 0 )
						target = o;
				const char *why = "";
				if ( target != nullptr )
				{
					GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_DO_SPECIAL_POWER_AT_OBJECT );
					msg->appendIntegerArgument( button->getSpecialPowerTemplate()->getID() );
					msg->appendObjectIDArgument( target->getID() );
					msg->appendIntegerArgument( button->getOptions() );
					msg->appendObjectIDArgument( INVALID_ID );
					// (what the player's order meets: the target out of sight, the power not ready)
					const Player *me = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
					if ( me != nullptr && target->getShroudedStatus( me->getPlayerIndex() ) >= OBJECTSHROUD_FOGGED )
						why = " (out of sight: refused)";
				}
				log( "frame %d: ui: power %s at %s #%u%s%s", (int)s_frame, f[0].c_str(), kind.c_str(),
					target != nullptr ? (unsigned)target->getID() : 0u, target != nullptr ? "" : " (none there)", why );
			}
			else if ( button != nullptr && button->getSpecialPowerTemplate() != nullptr && from != nullptr )
			{
				Coord3D at = *from->getPosition();
				at.x += f.size() > 1 ? (Real)atof( f[1].c_str() ) : 0.0f;
				at.y += f.size() > 2 ? (Real)atof( f[2].c_str() ) : 0.0f;
				at.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( at.x, at.y ) : 0.0f;
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_DO_SPECIAL_POWER_AT_LOCATION );
				msg->appendIntegerArgument( button->getSpecialPowerTemplate()->getID() );
				msg->appendLocationArgument( at );
				msg->appendRealArgument( INVALID_ANGLE );
				msg->appendObjectIDArgument( INVALID_ID );
				msg->appendIntegerArgument( button->getOptions() );
				msg->appendObjectIDArgument( INVALID_ID );
				log( "frame %d: ui: power %s at %.0f %.0f (from %.0f %.0f)", (int)s_frame, f[0].c_str(), at.x, at.y,
					from->getPosition()->x, from->getPosition()->y );
			}
			else
				log( "frame %d: ui: power %s: no such button, power or object", (int)s_frame, step.arg.c_str() );
		}
		else if ( step.action == "upgrade" && TheUpgradeCenter != nullptr && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// a player upgrade for the local player, or an object upgrade for each spawned object
			const UpgradeTemplate *up = TheUpgradeCenter->findUpgrade( step.arg.c_str() );
			if ( up != nullptr && up->getUpgradeType() == UPGRADE_TYPE_PLAYER )
				ThePlayerList->getLocalPlayer()->addUpgrade( up, UPGRADE_STATUS_COMPLETE );
			else if ( up != nullptr )
				for ( size_t k = 0; k < s_spawned.size(); ++k )
				{
					Object *obj = TheGameLogic->findObjectByID( s_spawned[k] );
					if ( obj != nullptr )
						obj->giveUpgrade( up );
				}
			log( "frame %d: ui: upgrade %s%s", (int)s_frame, step.arg.c_str(), up != nullptr ? "" : " (no such upgrade)" );
		}
		else if ( step.action == "players" && ThePlayerList != nullptr )
		{
			// what each player has: money, and its objects by kind, most first (an AI's build-up)
			for ( Int n = 0; n < ThePlayerList->getPlayerCount(); ++n )
			{
				Player *player = ThePlayerList->getNthPlayer( n );
				if ( player == nullptr || player == ThePlayerList->getNeutralPlayer() )
					continue;
				// (and where its base is, and how many of its units are away from it: an AI's attacks)
				struct Tally { std::map<std::string, Int> kinds; Int total; Real sx, sy; Int structures; std::vector<Coord3D> units;
					static void each( Object *obj, void *data )
				{
					Tally *me = (Tally *)data;
					if ( obj->isEffectivelyDead() || obj->isKindOf( KINDOF_PROJECTILE ) )
						return;
					++me->kinds[ obj->getTemplate()->getName().str() ];
					++me->total;
					if ( obj->isKindOf( KINDOF_STRUCTURE ) )
					{
						me->sx += obj->getPosition()->x;
						me->sy += obj->getPosition()->y;
						++me->structures;
					}
					else if ( obj->getAIUpdateInterface() != nullptr && !obj->isKindOf( KINDOF_DOZER ) && !obj->isKindOf( KINDOF_HARVESTER ) )
						me->units.push_back( *obj->getPosition() );
				} };
				Tally tally;
				tally.total = 0;
				tally.sx = tally.sy = 0.0f;
				tally.structures = 0;
				player->iterateObjects( Tally::each, &tally );
				if ( tally.total == 0 )
					continue;
				const Real bx = tally.structures > 0 ? tally.sx / tally.structures : 0.0f;
				const Real by = tally.structures > 0 ? tally.sy / tally.structures : 0.0f;
				Int away = 0;
				for ( size_t u = 0; u < tally.units.size(); ++u )
					if ( tally.structures > 0 && ( tally.units[u].x - bx ) * ( tally.units[u].x - bx ) + ( tally.units[u].y - by ) * ( tally.units[u].y - by ) > 800.0f * 800.0f )
						++away;
				std::vector< std::pair<Int, std::string> > sorted;
				for ( std::map<std::string, Int>::const_iterator it = tally.kinds.begin(); it != tally.kinds.end(); ++it )
					sorted.push_back( std::make_pair( -it->second, it->first ) );
				std::sort( sorted.begin(), sorted.end() );
				std::string all;
				for ( size_t k = 0; k < sorted.size() && k < 14; ++k )
				{
					char one[96];
					snprintf( one, sizeof( one ), " %s %d", sorted[k].second.c_str(), -sorted[k].first );
					all += one;
				}
				AsciiString playerName;
				playerName.translate( player->getPlayerDisplayName() );
				log( "frame %d: ui: player %d (%s, %s) $%u, base at %.0f %.0f, %d units (%d away), %d objects:%s", (int)s_frame, (int)n,
					playerName.str(), player->getPlayerType() == PLAYER_COMPUTER ? "AI" : "human",
					player->getMoney()->countMoney(), bx, by, (int)tally.units.size(), away, (int)tally.total, all.c_str() );
#if RTS_ZEROHOUR
				if ( player->getPlayerType() != PLAYER_COMPUTER )
					continue;
				// Tiberium Project @feature (the test, 12.16) what a computer player does with the port's systems: its upgrades
				// (the player's, and the objects' with how many have each), its units' stances, its power and command points,
				// and its score keeper's units and buildings built, lost and destroyed
				struct Systems { std::map<std::string, Int> objectUpgrades; Int stances[ 5 ];
					static void each( Object *obj, void *data )
				{
					Systems *me = (Systems *)data;
					if ( obj->isEffectivelyDead() )
						return;
					for ( const UpgradeTemplate *u = TheUpgradeCenter->firstUpgradeTemplate(); u != nullptr; u = u->friend_getNext() )
						if ( u->getUpgradeType() != UPGRADE_TYPE_PLAYER && obj->hasUpgrade( u ) )
							++me->objectUpgrades[ u->getUpgradeName().str() ];
					const AIUpdateInterface *ai = obj->getAIUpdateInterface();
					if ( ai != nullptr && ai->hasStances() && ai->getStance() > STANCE_NONE && ai->getStance() < STANCE_COUNT )
						++me->stances[ (Int)ai->getStance() ];
				} };
				Systems systems;
				for ( Int k = 0; k < 5; ++k )
					systems.stances[ k ] = 0;
				if ( TheUpgradeCenter != nullptr )
					player->iterateObjects( Systems::each, &systems );
				std::string upgrades;
				Int playerUpgrades = 0;
				for ( const UpgradeTemplate *u = TheUpgradeCenter != nullptr ? TheUpgradeCenter->firstUpgradeTemplate() : nullptr; u != nullptr; u = u->friend_getNext() )
				{
					if ( u->getUpgradeType() != UPGRADE_TYPE_PLAYER || !player->hasUpgradeComplete( u ) )
						continue;
					++playerUpgrades;
					upgrades += " ";
					upgrades += u->getUpgradeName().str();
				}
				std::string objectUpgrades;
				for ( std::map<std::string, Int>::const_iterator it = systems.objectUpgrades.begin(); it != systems.objectUpgrades.end(); ++it )
				{
					char one[ 160 ];
					snprintf( one, sizeof( one ), " %s x%d", it->first.c_str(), (int)it->second );
					objectUpgrades += one;
				}
				ScoreKeeper *score = player->getScoreKeeper();
				log( "frame %d: ui: player %d's systems: power %d made, %d used; command points %d of %d; units built %d, lost %d, "
					"destroyed %d; buildings built %d, lost %d, destroyed %d; stances aggressive %d, guard %d, hold position %d, hold fire %d; "
					"%d player upgrades:%s; object upgrades:%s", (int)s_frame, (int)n,
					(int)player->getEnergy()->getProduction(), (int)player->getEnergy()->getConsumption(),
					player->hasCommandPoints() ? (int)player->getCommandPointsUsed() : -1, player->hasCommandPoints() ? (int)player->getCommandPointCap() : -1,
					(int)score->getTotalUnitsBuilt(), (int)score->getTotalUnitsLost(), (int)score->getTotalUnitsDestroyed(),
					(int)score->getTotalBuildingsBuilt(), (int)score->getTotalBuildingsLost(), (int)score->getTotalBuildingsDestroyed(),
					systems.stances[ 0 ], systems.stances[ 1 ], systems.stances[ 2 ], systems.stances[ 3 ],
					playerUpgrades, upgrades.empty() ? " none" : upgrades.c_str(), objectUpgrades.empty() ? " none" : objectUpgrades.c_str() );
#endif
			}
		}
#if RTS_ZEROHOUR
		else if ( step.action == "buildlist" && ThePlayerList != nullptr && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test, 12.16) "buildlist=N": player N's build list as its AI works through it:
			// each entry's kind and place, what stands there (its object, alive or under construction), whether it is
			// buildable, its rebuilds, priority and automatic flags
			Player *player = ThePlayerList->getNthPlayer( atoi( step.arg.c_str() ) );
			Int entries = 0;
			for ( BuildListInfo *info = player != nullptr ? player->getBuildList() : nullptr; info != nullptr; info = info->getNext() )
			{
				Object *built = info->getObjectID() != INVALID_ID ? TheGameLogic->findObjectByID( info->getObjectID() ) : nullptr;
				log( "frame %d: ui: buildlist %s: %s at %.0f %.0f: %s%s, buildable %d, rebuilds %d, priority %d, automatic %d, supply %d",
					(int)s_frame, step.arg.c_str(), info->getTemplateName().str(), info->getLocation()->x, info->getLocation()->y,
					built == nullptr ? "none" : built->getTemplate()->getName().str(),
					built != nullptr && built->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) ? " (being built)" : "",
					(int)info->isBuildable(), (int)info->getNumRebuilds(), (int)info->isPriorityBuild(), (int)info->isAutomaticBuild(),
					(int)info->isSupplyBuilding() );
				++entries;
			}
			log( "frame %d: ui: buildlist %s: %d entries", (int)s_frame, step.arg.c_str(), entries );
		}
		else if ( step.action == "teammenu" )
		{
			// Abram's Personal Test: the team menu (Ctrl+G), as the key opens it (its buttons: press=AbramPopup.wnd:ButtonChoiceN)
			AbramTeamMenu::open();
			log( "frame %d: ui: team menu", (int)s_frame );
		}
		else if ( step.action == "cheat" )
		{
			// "cheat=N,on": the cheats' command as the team menu sends it (0 freeze AI, 1 money, 2 power, 3 powers)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_ABRAM_CHEAT );
			msg->appendIntegerArgument( f.empty() ? 0 : atoi( f[0].c_str() ) );
			msg->appendIntegerArgument( f.size() > 1 ? atoi( f[1].c_str() ) : 1 );
			log( "frame %d: ui: cheat %s", (int)s_frame, step.arg.c_str() );
		}
		else if ( step.action == "cheats" && ThePlayerList != nullptr && TheGameLogic != nullptr )
		{
			// what the cheats have done: on or off, and each player's objects (frozen, held in the air), money
			// and power
			for ( Int n = 0; n < ThePlayerList->getPlayerCount(); ++n )
			{
				Player *player = ThePlayerList->getNthPlayer( n );
				if ( player == nullptr || player == ThePlayerList->getNeutralPlayer() )
					continue;
				struct Count { Int all, frozen, held, tinted; static void each( Object *obj, void *data )
				{
					Count *me = (Count *)data;
					if ( obj->isEffectivelyDead() )
						return;
					++me->all;
					me->frozen += obj->isDisabledByType( DISABLED_SCRIPT_DISABLED ) ? 1 : 0;
					me->held += obj->isDisabledByType( DISABLED_HELD ) ? 1 : 0;
					me->tinted += obj->getDrawable() != nullptr && obj->getDrawable()->testTintStatus( TINT_STATUS_DISABLED ) ? 1 : 0;
				} };
				Count count = { 0, 0, 0, 0 };
				player->iterateObjects( Count::each, &count );
				if ( count.all == 0 )
					continue;
				// (and how many of the generals powers, the sciences bought with points, it has)
				Int powers = 0, powersAll = 0;
				const std::vector<AsciiString> names = TheScienceStore->friend_getScienceNames();
				for ( size_t k = 0; k < names.size(); ++k )
				{
					const ScienceType science = TheScienceStore->getScienceFromInternalName( names[k] );
					if ( science == SCIENCE_INVALID || TheScienceStore->getSciencePurchaseCost( science ) <= 0 )
						continue;
					++powersAll;
					powers += player->hasScience( science ) ? 1 : 0;
				}
				log( "frame %d: ui: cheats: player %d (%s) frozen AI %d, unlimited money %d, power %d, powers unlocked %d; %d objects, %d frozen, %d held, %d tinted; $%u, power %d / %d, enough %d; %d of %d generals powers",
					(int)s_frame, (int)n, player->getPlayerType() == PLAYER_COMPUTER ? "AI" : "human", (int)AbramCheats::isFrozenPlayer( player ),
					(int)AbramCheats::hasUnlimitedMoney( n ), (int)AbramCheats::hasUnlimitedPower( n ), (int)AbramCheats::hasUnlockedPowers( n ),
					(int)count.all, (int)count.frozen, (int)count.held, (int)count.tinted, player->getMoney()->countMoney(),
					player->getEnergy()->getConsumption(), player->getEnergy()->getProduction(), (int)player->getEnergy()->hasSufficientPower(),
					(int)powers, (int)powersAll );
			}
		}
		else if ( step.action == "spawnmenu" )
		{
			// the cheats' spawn menu: "spawnmenu" opens it, "spawnmenu=Template" clicks that one's picture, "spawnmenu=?" says what it shows
			if ( step.arg.empty() )
				AbramSpawnMenu::open();
			else if ( step.arg != "?" )
				AbramSpawnMenu::testPick( step.arg.c_str() );
			char text[512];
			AbramSpawnMenu::describe( text, sizeof( text ) );
			log( "frame %d: ui: spawn menu%s%s: %s", (int)s_frame, step.arg.empty() ? "" : " ", step.arg.c_str(), text );
		}
		else if ( step.action == "rground" && TheMessageStream != nullptr && TheDisplay != nullptr )
		{
			// a player's right click at fx,fy (fractions of the screen), as the mouse sends it
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			ICoord2D at;
			at.x = (Int)( ( f.size() > 0 ? atof( f[0].c_str() ) : 0.5 ) * TheDisplay->getWidth() );
			at.y = (Int)( ( f.size() > 1 ? atof( f[1].c_str() ) : 0.5 ) * TheDisplay->getHeight() );
			if ( TheMouse != nullptr )
				TheMouse->setPosition( at.x, at.y );
			GameMessage *down = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_RIGHT_BUTTON_DOWN );
			down->appendPixelArgument( at );
			down->appendIntegerArgument( 0 );
			down->appendIntegerArgument( 0 );
			GameMessage *up = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_RIGHT_BUTTON_UP );
			up->appendPixelArgument( at );
			up->appendIntegerArgument( 0 );
			up->appendIntegerArgument( 0 );
			log( "frame %d: ui: right click at %d,%d", (int)s_frame, (int)at.x, (int)at.y );
		}
		else if ( ( step.action == "clickon" || step.action == "dclickon" ) && TheMessageStream != nullptr && TheTacticalView != nullptr && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "clickon=Template": a player's left click on the first of that kind, anyone's,
			// at its middle (the selection's order on it: an engineer sent into a husk or a building, with its voice);
			// "clickon=#k": on the k-th spawned object; "dclickon=...": a double click there, as the mouse sends it (a click,
			// then a double click's press and release)
			const Object *on = nullptr;
			if ( step.arg.size() > 1 && step.arg[0] == '#' )
			{
				const Int k = atoi( step.arg.c_str() + 1 );
				on = k >= 0 && k < (Int)s_spawned.size() ? TheGameLogic->findObjectByID( s_spawned[k] ) : nullptr;
			}
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && on == nullptr && step.arg[0] != '#'; o = o->getNextObject() )
			{
				if ( !o->isEffectivelyDead() && !o->isDestroyed() && o->getTemplate()->getName().compareNoCase( step.arg.c_str() ) == 0 )
					on = o;
			}
			ICoord2D at;
			at.x = at.y = 0;
			if ( on != nullptr )
			{
				// (at a height where a click picks it: halfway up, a quarter, nearly the ground: a husk lies low)
				static const Real heights[] = { 0.5f, 0.25f, 0.05f };
				for ( Int h = 0; h < 3; ++h )
				{
					Coord3D mid = *on->getPosition();
					mid.z += on->getGeometryInfo().getMaxHeightAbovePosition() * heights[h];
					TheTacticalView->worldToScreen( &mid, &at );
					const Drawable *picked = TheTacticalView->pickDrawable( &at, FALSE, PICK_TYPE_SELECTABLE );
					if ( picked != nullptr && picked->getObject() == on )
						break;
				}
				if ( TheMouse != nullptr )
					TheMouse->setPosition( at.x, at.y );
				GameMessage *down = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_LEFT_BUTTON_DOWN );
				down->appendPixelArgument( at );
				down->appendIntegerArgument( 0 );
				down->appendIntegerArgument( 0 );
				GameMessage *up = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_LEFT_BUTTON_UP );
				up->appendPixelArgument( at );
				up->appendIntegerArgument( 0 );
				up->appendIntegerArgument( 0 );
				if ( step.action == "dclickon" )
				{
					GameMessage *twice = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_LEFT_DOUBLE_CLICK );
					twice->appendPixelArgument( at );
					twice->appendIntegerArgument( 0 );
					twice->appendIntegerArgument( 0 );
					GameMessage *up2 = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_LEFT_BUTTON_UP );
					up2->appendPixelArgument( at );
					up2->appendIntegerArgument( 0 );
					up2->appendIntegerArgument( 0 );
				}
			}
			// (and what a click there picks, and whether it is masked: what the order is given on)
			Drawable *hit = on != nullptr ? TheTacticalView->pickDrawable( &at, FALSE, PICK_TYPE_SELECTABLE ) : nullptr;
			log( "frame %d: ui: %s on %s at %d,%d%s: picks %s%s", (int)s_frame, step.action == "dclickon" ? "double click" : "click",
				step.arg.c_str(), (int)at.x, (int)at.y,
				on != nullptr ? "" : " (none)", hit != nullptr && hit->getObject() != nullptr ? hit->getObject()->getTemplate()->getName().str() : "nothing",
				on != nullptr && on->getStatusBits().test( OBJECT_STATUS_MASKED ) ? ", masked" : "" );
		}
		else if ( step.action == "boxon" && TheMessageStream != nullptr && TheTacticalView != nullptr && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "boxon=k,j": a player's box (a left drag) about the k-th to the j-th spawned
			// objects, 24 pixels past where they stand on screen each way, as the mouse sends it: pressed at one corner, let go
			// at the other (the translators make the box's click of them)
			Int k = -1, j = -1;
			sscanf( step.arg.c_str(), "%d,%d", &k, &j );
			ICoord2D lo, hi;
			lo.x = lo.y = hi.x = hi.y = 0;
			Int n = 0;
			for ( Int i = k; i >= 0 && i <= j && i < (Int)s_spawned.size(); ++i )
			{
				const Object *o = TheGameLogic->findObjectByID( s_spawned[i] );
				ICoord2D at;
				if ( o == nullptr || !TheTacticalView->worldToScreen( o->getPosition(), &at ) )
					continue;
				lo.x = n == 0 || at.x < lo.x ? at.x : lo.x;
				lo.y = n == 0 || at.y < lo.y ? at.y : lo.y;
				hi.x = n == 0 || at.x > hi.x ? at.x : hi.x;
				hi.y = n == 0 || at.y > hi.y ? at.y : hi.y;
				++n;
			}
			if ( n > 0 )
			{
				lo.x -= 24;
				lo.y -= 24;
				hi.x += 24;
				hi.y += 24;
				if ( TheMouse != nullptr )
					TheMouse->setPosition( hi.x, hi.y );
				GameMessage *down = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_LEFT_BUTTON_DOWN );
				down->appendPixelArgument( lo );
				down->appendIntegerArgument( 0 );
				down->appendIntegerArgument( 0 );
				GameMessage *up = TheMessageStream->appendMessage( GameMessage::MSG_RAW_MOUSE_LEFT_BUTTON_UP );
				up->appendPixelArgument( hi );
				up->appendIntegerArgument( 0 );
				up->appendIntegerArgument( 0 );
			}
			log( "frame %d: ui: box about spawned %d to %d: %d,%d to %d,%d (%d on screen)", (int)s_frame, (int)k, (int)j,
				(int)lo.x, (int)lo.y, (int)hi.x, (int)hi.y, (int)n );
		}
#endif
		else if ( step.action == "sell" )
		{
			TheMessageStream->appendMessage( GameMessage::MSG_SELL );
			log( "frame %d: ui: sell", (int)s_frame );
		}
		else if ( step.action == "money" && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// (Tiberium Project @feature the test, 11.25: "money=-N" takes N away, to see what the player cannot afford)
			Money *money = ThePlayerList->getLocalPlayer()->getMoney();
			const Int amount = atoi( step.arg.c_str() );
			if ( amount >= 0 )
				money->deposit( (UnsignedInt)amount, FALSE );
			else
				money->withdraw( min( (UnsignedInt)( -amount ), money->countMoney() ), FALSE );
			log( "frame %d: ui: money %s (now %u)", (int)s_frame, step.arg.c_str(), (unsigned)money->countMoney() );
		}
#if RTS_ZEROHOUR
#if RTS_ZEROHOUR
		else if ( step.action == "capture" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "capture=Template": each of that kind that is a zone's node (up to eight): its
			// holder's side as its capture bar shows it (-1 nobody, 0 GDI's, 1 Nod's), and its taking: by whom (player and side),
			// how far, and whether it is brought down
			std::string all;
			Int n = 0;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && n < 8; o = o->getNextObject() )
			{
				if ( o->isDestroyed() || !TiberiumZoneNodeUpdate::isNode( o ) || o->getTemplate()->getName().compareNoCase( step.arg.c_str() ) != 0 )
					continue;
				++n;
				Int who = -1;
				Real done = 0.0f;
				Bool back = FALSE;
				const Bool taking = TiberiumZoneNodeUpdate::getCapture( o, &who, &done, &back );
				char one[160];
				snprintf( one, sizeof( one ), " #%u at %.0f %.0f holder side %d%s", (unsigned)o->getID(), o->getPosition()->x, o->getPosition()->y,
					(int)TiberiumZoneNodeUpdate::getHolderSide( o->getControllingPlayer() ), taking ? "," : "" );
				all += one;
				if ( taking )
				{
					snprintf( one, sizeof( one ), " taken by player %d (side %d) %.2f%s", (int)who,
						(int)TiberiumZoneNodeUpdate::getHolderSide( ThePlayerList != nullptr ? ThePlayerList->getNthPlayer( who ) : nullptr ),
						done, back ? " down" : "" );
					all += one;
				}
				all += ";";
			}
			log( "frame %d: ui: capture %s:%s", (int)s_frame, step.arg.c_str(), n > 0 ? all.c_str() : " none" );
		}
#endif
		else if ( step.action == "objinfo" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "objinfo=Template": each of that kind, anyone's (up to eight): whose, its
			// health, whether it is held still or untouchable, its first user condition set, where (a husk, the vehicle
			// raised from it)
			Int n = 0;
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr && n < 8; o = o->getNextObject() )
			{
				if ( o->isDestroyed() || o->getTemplate()->getName().compareNoCase( step.arg.c_str() ) != 0 )
					continue;
				++n;
				const BodyModuleInterface *body = o->getBodyModule();
				const Player *owner = o->getControllingPlayer();
				const Drawable *draw = o->getDrawable();
				const char *user = draw == nullptr ? "" : draw->getModelConditionFlags().test( MODELCONDITION_USER_5 ) ? " USER_5"
					: draw->getModelConditionFlags().test( MODELCONDITION_USER_2 ) ? " USER_2" : "";
				// (and its last hit: how much, what kind, from what)
				const DamageInfo *last = body != nullptr ? body->getLastDamageInfo() : nullptr;
				const Object *hitter = last != nullptr ? TheGameLogic->findObjectByID( last->in.m_sourceID ) : nullptr;
				char hit[160] = "";
				if ( last != nullptr && last->in.m_damageType != DAMAGE_HEALING && last->out.m_actualDamageDealt > 0.0f )
					snprintf( hit, sizeof( hit ), ", last hit %.0f type %d from %s", last->out.m_actualDamageDealt, (int)last->in.m_damageType,
						hitter != nullptr ? hitter->getTemplate()->getName().str() : "nobody" );
				// (and what it has stored, how many object upgrades it has: a superweapon's charge and its levels)
				const StoredResourceUpdate *store = StoredResourceUpdate::find( o );
				char more[96] = "";
				if ( store != nullptr )
					snprintf( more, sizeof( more ), ", stored %d of %d", (int)store->getAmount(), (int)store->getCapacity() );
				strlcat( hit, more, sizeof( hit ) );
				if ( o->getObjectCompletedUpgradeMask().any() )
				{
					snprintf( more, sizeof( more ), ", %d upgrades", (int)o->getObjectCompletedUpgradeMask().count() );
					strlcat( hit, more, sizeof( hit ) );
				}
				// (a booby trap on it, who it holds: Kane's Wrath's Saboteur's traps)
				if ( o->testStatus( OBJECT_STATUS_BOOBY_TRAPPED ) )
					strlcat( hit, ", booby trapped", sizeof( hit ) );
				// (turned on whoever is nearest: Kane's Wrath's hallucinogen)
				if ( o->testStatus( OBJECT_STATUS_DISSIDENT ) )
					strlcat( hit, ", dissident", sizeof( hit ) );
				// (disabled: an EMP's, a paralysis: C&C4's stasis field)
				if ( o->isDisabledByType( DISABLED_EMP ) )
					strlcat( hit, ", EMP'd", sizeof( hit ) );
				if ( o->isDisabledByType( DISABLED_PARALYZED ) )
					strlcat( hit, ", paralyzed", sizeof( hit ) );
				// (Tiberium Project 4/12: shut down for want of power, its player short)
				if ( o->isDisabledByType( DISABLED_UNDERPOWERED ) )
					strlcat( hit, ", underpowered", sizeof( hit ) );
#if RTS_ZEROHOUR
				// (Tiberium Project 4/12: being decommissioned, a unit or a Crawler)
				if ( TiberiumStart::isBeingDecommissioned( o ) )
					strlcat( hit, ", decommissioning", sizeof( hit ) );
#endif
				// (unseen, or seen through it: Kane's Wrath's stealth)
				if ( o->testStatus( OBJECT_STATUS_STEALTHED ) )
					strlcat( hit, o->testStatus( OBJECT_STATUS_DETECTED ) ? ", stealthed (detected)" : ", stealthed", sizeof( hit ) );
				if ( o->getContain() != nullptr && o->getContain()->getContainCount() > 0 )
				{
					snprintf( more, sizeof( more ), ", holds %d", (int)o->getContain()->getContainCount() );
					strlcat( hit, more, sizeof( hit ) );
				}
				// (Tiberium Project: its AI's state and what it goes after)
				if ( o->getAIUpdateInterface() != nullptr )
				{
					AIUpdateInterface *oai = o->getAIUpdateInterface();
					const Object *goal = oai->getGoalObject();
					snprintf( more, sizeof( more ), ", ai %d%s%s", (int)oai->getAIStateType(), goal != nullptr ? " at " : "",
						goal != nullptr ? goal->getTemplate()->getName().str() : "" );
					strlcat( hit, more, sizeof( hit ) );
					if ( oai->hasStances() )
					{
						snprintf( more, sizeof( more ), ", stance %d", (int)oai->getStance() );
						strlcat( hit, more, sizeof( hit ) );
					}
				}
				log( "frame %d: ui: objinfo %s: player %d%s, health %.0f of %.0f%s%s%s%s%s at %.0f %.0f", (int)s_frame, step.arg.c_str(),
					owner != nullptr ? (int)owner->getPlayerIndex() : -1, owner != nullptr && owner == ThePlayerList->getNeutralPlayer() ? " (neutral)" : "",
					body != nullptr ? body->getHealth() : 0.0f, body != nullptr ? body->getMaxHealth() : 0.0f,
					o->isDisabledByType( DISABLED_HELD ) ? ", held" : "",
					o->isDisabledByType( DISABLED_EMP ) ? ", EMP" : "", o->isEffectivelyDead() ? ", dead" : "", user, hit,
					o->getPosition()->x, o->getPosition()->y );
			}
			if ( n == 0 )
				log( "frame %d: ui: objinfo %s: none", (int)s_frame, step.arg.c_str() );
		}
#endif
		else if ( step.action == "count" && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// how many of an object the local player has (what a factory made); "Template,all": and where each stands
			std::string countName = step.arg;
			const Bool listAll = countName.size() > 4 && countName.compare( countName.size() - 4, 4, ",all" ) == 0;
			if ( listAll )
				countName.resize( countName.size() - 4 );
			const ThingTemplate *tmpl = TheThingFactory != nullptr ? TheThingFactory->findTemplate( countName.c_str() ) : nullptr;
			Int count = 0;
			if ( tmpl != nullptr )
				ThePlayerList->getLocalPlayer()->countObjectsByThingTemplate( 1, &tmpl, FALSE, &count );
			// and where the first of them stands
			struct First { const ThingTemplate *tmpl; Coord3D pos; Bool found; Real built; static void each( Object *obj, void *data )
			{
				First *me = (First *)data;
				if ( !me->found && obj->getTemplate()->isEquivalentTo( me->tmpl ) )
				{
					me->pos = *obj->getPosition();
					me->found = TRUE;
					me->built = obj->testStatus( OBJECT_STATUS_UNDER_CONSTRUCTION ) ? obj->getConstructionPercent() : -1.0f;
				}
			} };
			First first = { tmpl, Coord3D(), FALSE, -1.0f };
			if ( tmpl != nullptr )
				ThePlayerList->getLocalPlayer()->iterateObjects( First::each, &first );
			char where[96] = "";
			if ( first.found && first.built >= 0.0f )
				snprintf( where, sizeof( where ), ", the first at %.0f %.0f (%.0f%% built)", first.pos.x, first.pos.y, first.built );
			else if ( first.found )
				snprintf( where, sizeof( where ), ", the first at %.0f %.0f", first.pos.x, first.pos.y );
			// (Tiberium Project: and how many there are of anyone's, a crate no one's)
			Int anyone = 0;
			for ( Object *o = TheGameLogic != nullptr && tmpl != nullptr ? TheGameLogic->getFirstObject() : nullptr; o != nullptr; o = o->getNextObject() )
			{
				if ( !o->isDestroyed() && o->getTemplate()->isEquivalentTo( tmpl ) )	// (a crate is ever dead: InactiveBody)
					++anyone;
			}
			log( "frame %d: ui: %d of %s%s%s (%d of anyone's)", (int)s_frame, (int)count, countName.c_str(), tmpl != nullptr ? "" : " (no such object)", where, (int)anyone );
			if ( listAll && tmpl != nullptr )
			{
				struct Each { const ThingTemplate *tmpl; std::string text; Int n; static void each( Object *obj, void *data )
				{
					Each *me = (Each *)data;
					if ( me->n >= 24 || !obj->getTemplate()->isEquivalentTo( me->tmpl ) )
						return;
					char one[64];
					snprintf( one, sizeof( one ), " %.0f %.0f%s;", obj->getPosition()->x, obj->getPosition()->y,
						obj->getVeterancyLevel() > LEVEL_REGULAR ? " (veteran+)" : "" );
					me->text += one;
					++me->n;
				} };
				Each each = { tmpl, std::string(), 0 };
				ThePlayerList->getLocalPlayer()->iterateObjects( Each::each, &each );
				log( "frame %d: ui: %s at%s", (int)s_frame, countName.c_str(), each.text.c_str() );
			}
		}
		else if ( step.action == "spend" && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test, 4/12) "spend=N": that much of the local player's money taken (all: "spend=all")
			Money *money = ThePlayerList->getLocalPlayer()->getMoney();
			const UnsignedInt n = step.arg == "all" ? money->countMoney() : (UnsignedInt)atoi( step.arg.c_str() );
			money->withdraw( n, FALSE );
			log( "frame %d: ui: spend %s, left %u", (int)s_frame, step.arg.c_str(), (unsigned)money->countMoney() );
		}
		else if ( step.action == "cash" && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			log( "frame %d: ui: cash %u", (int)s_frame, (unsigned)ThePlayerList->getLocalPlayer()->getMoney()->countMoney() );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "shortcut" && TheControlBar != nullptr && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// "shortcut=Button[,dx,dy]": a shortcut bar power, as its button's click and the click on the ground do:
			// refused when its price is not there (as the button refuses it), else used from the most ready of the
			// local player's objects with it, aimed dx,dy from the first spawned object (none given: no target)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const CommandButton *button = f.empty() ? nullptr : TheControlBar->findCommandButton( AsciiString( f[0].c_str() ) );
			Player *me = ThePlayerList->getLocalPlayer();
			const SpecialPowerTemplate *power = button != nullptr ? button->getSpecialPowerTemplate() : nullptr;
			Object *source = power != nullptr ? me->findMostReadyShortcutSpecialPowerOfType( power->getSpecialPowerType() ) : nullptr;
			Object *from = !s_spawned.empty() ? TheGameLogic->findObjectByID( s_spawned[0] ) : nullptr;
			if ( power == nullptr || source == nullptr )
				log( "frame %d: ui: shortcut %s: no such button, power or source", (int)s_frame, step.arg.c_str() );
			else if ( ControlBar::refuseUnaffordablePower( button ) )
				log( "frame %d: ui: shortcut %s refused: $%u and %d points (it costs $%u and %u points)", (int)s_frame, f[0].c_str(),
					(unsigned)me->getMoney()->countMoney(), (int)me->getSupportPoints(), (unsigned)power->getCost(), (unsigned)power->getSupportPoints() );
			else if ( f.size() >= 3 && from != nullptr )
			{
				Coord3D at = *from->getPosition();
				at.x += (Real)atof( f[1].c_str() );
				at.y += (Real)atof( f[2].c_str() );
				at.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( at.x, at.y ) : 0.0f;
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_DO_SPECIAL_POWER_AT_LOCATION );
				msg->appendIntegerArgument( power->getID() );
				msg->appendLocationArgument( at );
				msg->appendRealArgument( INVALID_ANGLE );
				msg->appendObjectIDArgument( INVALID_ID );
				msg->appendIntegerArgument( button->getOptions() );
				msg->appendObjectIDArgument( source->getID() );
				log( "frame %d: ui: shortcut %s at %.0f %.0f from %s ($%u, %d points)", (int)s_frame, f[0].c_str(), at.x, at.y,
					source->getTemplate()->getName().str(), (unsigned)me->getMoney()->countMoney(), (int)me->getSupportPoints() );
			}
			else
			{
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_DO_SPECIAL_POWER );
				msg->appendIntegerArgument( power->getID() );
				msg->appendIntegerArgument( button->getOptions() );
				msg->appendObjectIDArgument( source->getID() );
				log( "frame %d: ui: shortcut %s (no target) from %s ($%u, %d points)", (int)s_frame, f[0].c_str(),
					source->getTemplate()->getName().str(), (unsigned)me->getMoney()->countMoney(), (int)me->getSupportPoints() );
			}
		}
		else if ( step.action == "presspower" )
		{
			// Tiberium Project @feature (the test) a click on the Powers bar's power with that button (its targeting)
			const Bool took = TiberiumHUD::testPressPower( step.arg.c_str() );
			const CommandButton *pending = TheInGameUI != nullptr ? TheInGameUI->getGUICommand() : nullptr;
			log( "frame %d: ui: press power %s%s, aiming %s", (int)s_frame, step.arg.c_str(), took ? "" : " (not on the bar)",
				pending != nullptr ? pending->getName().str() : "nothing" );
		}
		else if ( step.action == "points" && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test) support points for the local player (C&C4's meter, up to its top
			// once it fills again)
			Player *me = ThePlayerList->getLocalPlayer();
			me->spendSupportPoints( -atoi( step.arg.c_str() ) );
			log( "frame %d: ui: points %d of %d", (int)s_frame, (int)me->getSupportPoints(), (int)me->getSupportPointsMax() );
		}
		else if ( step.action == "shortcutat" && TheControlBar != nullptr && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test) "shortcutat=Button,Template": a shortcut bar power aimed at the local
			// player's first object of that template (a power aimed at an object: the Sonic Repulsion Field)
			std::vector<std::string> f = split( step.arg.c_str(), ',' );
			const CommandButton *button = f.empty() ? nullptr : TheControlBar->findCommandButton( AsciiString( f[0].c_str() ) );
			Player *me = ThePlayerList->getLocalPlayer();
			const SpecialPowerTemplate *power = button != nullptr ? button->getSpecialPowerTemplate() : nullptr;
			Object *source = power != nullptr ? me->findMostReadyShortcutSpecialPowerOfType( power->getSpecialPowerType() ) : nullptr;
			const ThingTemplate *tmpl = f.size() > 1 && TheThingFactory != nullptr ? TheThingFactory->findTemplate( f[1].c_str() ) : nullptr;
			struct First { const ThingTemplate *tmpl; Object *obj; static void each( Object *obj, void *data )
			{
				First *me = (First *)data;
				if ( me->obj == nullptr && obj->getTemplate()->isEquivalentTo( me->tmpl ) )
					me->obj = obj;
			} };
			First first = { tmpl, nullptr };
			if ( tmpl != nullptr )
				me->iterateObjects( First::each, &first );
			if ( power == nullptr || source == nullptr || first.obj == nullptr )
				log( "frame %d: ui: shortcutat %s: no such button, power, source or target", (int)s_frame, step.arg.c_str() );
			else
			{
				GameMessage *msg = TheMessageStream->appendMessage( GameMessage::MSG_DO_SPECIAL_POWER_AT_OBJECT );
				msg->appendIntegerArgument( power->getID() );
				msg->appendObjectIDArgument( first.obj->getID() );
				msg->appendIntegerArgument( button->getOptions() );
				msg->appendObjectIDArgument( source->getID() );
				log( "frame %d: ui: shortcutat %s at %s #%u from %s ($%u)", (int)s_frame, f[0].c_str(), f[1].c_str(),
					(unsigned)first.obj->getID(), source->getTemplate()->getName().str(), (unsigned)me->getMoney()->countMoney() );
			}
		}
		else if ( step.action == "powers" && TheControlBar != nullptr && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// the local player's shortcut bar: each power's source and how ready it is; the money and the support meter
			Player *me = ThePlayerList->getLocalPlayer();
			const PlayerTemplate *pt = me->getPlayerTemplate();
			const CommandSet *set = pt != nullptr ? TheControlBar->findCommandSet( pt->getSpecialPowerShortcutCommandSet() ) : nullptr;
			std::string all;
			for ( Int i = 0; set != nullptr && i < MAX_COMMANDS_PER_SET; ++i )
			{
				const CommandButton *b = set->getCommandButton( i );
				const SpecialPowerTemplate *power = b != nullptr ? b->getSpecialPowerTemplate() : nullptr;
				if ( power == nullptr )
					continue;
				Object *source = me->findMostReadyShortcutSpecialPowerOfType( power->getSpecialPowerType() );
				SpecialPowerModuleInterface *mod = source != nullptr ? source->getSpecialPowerModule( power ) : nullptr;
				char one[160];
				snprintf( one, sizeof( one ), " %s:%s%s", power->getName().str(),
					mod == nullptr ? "-" : ( mod->isReady() ? "ready" : "charging" ), source != nullptr && source->isDisabled() ? "(disabled)" : "" );
				all += one;
			}
			log( "frame %d: ui: powers: $%u, %d of %d points, GP %d;%s", (int)s_frame, (unsigned)me->getMoney()->countMoney(),
				(int)me->getSupportPoints(), (int)me->getSupportPointsMax(), (int)me->getSciencePurchasePoints(), all.c_str() );
		}
#if RTS_ZEROHOUR
		else if ( step.action == "slots" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) "slots=Template": the first of that kind's weapon in each slot, how many
			// ride in it and its pips (the places its riders take: Kane's Wrath's MARV), and its object upgrades
			for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
			{
				if ( obj->getTemplate()->getName().compareNoCase( step.arg.c_str() ) != 0 )
					continue;
				AsciiString weapons;
				for ( Int k = 0; k < WEAPONSLOT_COUNT; ++k )
				{
					const Weapon *w = obj->getWeaponInWeaponSlot( (WeaponSlotType)k );
					char one[160];
					if ( w != nullptr && w->getLastShotFrame() != 0 )
						snprintf( one, sizeof( one ), " %d:%s@%u", (int)k, w->getName().str(), (unsigned)w->getLastShotFrame() );
					else
						snprintf( one, sizeof( one ), " %d:%s", (int)k, w != nullptr ? w->getName().str() : "-" );
					// (where its first barrel fires from, in the object: the bones of the weapon it holds)
					Matrix3D launch;
					if ( w != nullptr && obj->getDrawable() != nullptr
						&& obj->getDrawable()->getProjectileLaunchOffset( (WeaponSlotType)k, 0, &launch, TURRET_INVALID, nullptr ) )
						snprintf( one + strlen( one ), sizeof( one ) - strlen( one ), "(%.0f,%.0f,%.0f)",
							launch.Get_X_Translation(), launch.Get_Y_Translation(), launch.Get_Z_Translation() );
					weapons.concat( one );
				}
				// (and each turret's angle, in degrees from its object's front)
				const AIUpdateInterface *turretAI = obj->getAIUpdateInterface();
				for ( Int t = 0; turretAI != nullptr && t < MAX_TURRETS; ++t )
				{
					Real angle = 0.0f, pitch = 0.0f;
					if ( turretAI->getTurretRotAndPitch( (WhichTurretType)t, &angle, &pitch ) )
					{
						char one[32];
						snprintf( one, sizeof( one ), " t%d:%.0f", (int)t, angle * 180.0f / PI );
						weapons.concat( one );
					}
				}
				ContainModuleInterface *contain = obj->getContain();
				Int total = 0, full = 0;
				if ( contain != nullptr )
					contain->getContainerPipsToShow( total, full );
				AsciiString ups;
				if ( TheUpgradeCenter != nullptr )
				{
					for ( const UpgradeTemplate *up = TheUpgradeCenter->firstUpgradeTemplate(); up != nullptr; up = up->friend_getNext() )
					{
						if ( up->getUpgradeType() == UPGRADE_TYPE_OBJECT && obj->hasUpgrade( up ) )
						{
							ups.concat( ' ' );
							ups.concat( up->getUpgradeName() );
						}
					}
				}
				log( "frame %d: ui: slots %s #%u:%s; riders %d, pips %d of %d; upgrades%s", (int)s_frame, step.arg.c_str(),
					(unsigned)obj->getID(), weapons.str(), contain != nullptr ? (int)contain->getContainCount() : 0, (int)full,
					(int)total, ups.isEmpty() ? " none" : ups.str() );
				break;
			}
		}
#endif
		else if ( step.action == "state" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test) every object of a template: its owner, health, stealth, EMP, sight,
			// dodge and the attribute modifiers on it (the area powers' effects)
			Int shown = 0;
			for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr && shown < 12; obj = obj->getNextObject() )
			{
				if ( obj->getTemplate()->getName().compareNoCase( step.arg.c_str() ) != 0 )
					continue;
				++shown;
				const BodyModuleInterface *body = obj->getBodyModule();
				const Player *me = ThePlayerList != nullptr ? ThePlayerList->getLocalPlayer() : nullptr;
				const CellShroudStatus seen = me != nullptr ? ThePartitionManager->getShroudStatusForPlayer( me->getPlayerIndex(), obj->getPosition() ) : CELLSHROUD_SHROUDED;
				// (Kane's Wrath's building fields: the upgraded armour, the field's status and its look)
				BodyModuleInterface *armourBody = obj->getBodyModule();
				const Drawable *look = obj->getDrawable();
				char field[768];
				// (SAGE's general-purpose statuses, and the weapon set conditions following them: a crate's upgrade, a
				// cannon broken)
				char statuses[400] = "";
#if RTS_ZEROHOUR
				{
					static const ObjectStatusTypes s_shown[] = { OBJECT_STATUS_USER_1, OBJECT_STATUS_USER_2, OBJECT_STATUS_USER_3,
						OBJECT_STATUS_USER_4, OBJECT_STATUS_WEAPON_UPGRADED_01, OBJECT_STATUS_WEAPON_UPGRADED_02,
						OBJECT_STATUS_WEAPON_UPGRADED_03, OBJECT_STATUS_HAS_CRATE_UPGRADE,
						// (a claw's grip: the holder's and the held's, C&C4's Scorpion's)
						OBJECT_STATUS_NO_ATTACK, OBJECT_STATUS_IMMOBILE, OBJECT_STATUS_UNSELECTABLE, OBJECT_STATUS_NO_COLLISIONS,
						// (an aircraft in the air)
						OBJECT_STATUS_AIRBORNE_TARGET,
						// (Tiberium Project: in a C&C4 Seismic Disturbance's quake, no stealth and no burrowing)
						OBJECT_STATUS_STEALTH_AND_BURROW_FORBIDDEN, OBJECT_STATUS_CAN_STEALTH, OBJECT_STATUS_BURROWING,
						// (Tiberium Project: a decoy power's copy)
						OBJECT_STATUS_CLONED };
					AsciiString had, sets;
					for ( size_t k = 0; k < ARRAY_SIZE( s_shown ); ++k )
					{
						if ( obj->testStatus( s_shown[ k ] ) )
						{
							had.concat( ' ' );
							had.concat( ObjectStatusMaskType::getBitNames()[ s_shown[ k ] ] );
						}
					}
					for ( Int k = 0; k < WEAPONSET_COUNT; ++k )
					{
						if ( obj->testWeaponSetFlag( (WeaponSetType)k ) )
						{
							sets.concat( ' ' );
							sets.concat( WeaponSetFlags::getBitNames()[ k ] );
						}
					}
					// (and how fast it goes: a modifier's speed, the Mantis's as it loses its cannons; pinned down by fire)
					const Real speed = obj->getAttributeModifierScalar( MODIFIER_SPEED );
					static const NameKeyType suppressionKey = NAMEKEY( "SuppressionUpdate" );
					const SuppressionUpdate *sup = (const SuppressionUpdate *)obj->findUpdateModule( suppressionKey );
					const Bool pinned = sup != nullptr && sup->isSuppressed();
					// (a claw's: what it holds, and its command set meanwhile)
					static const NameKeyType grabKey = NAMEKEY( "GrabSpecialAbilityUpdate" );
					const GrabSpecialAbilityUpdate *grab = (const GrabSpecialAbilityUpdate *)obj->findUpdateModule( grabKey );
					char holding[96] = "";
					if ( grab != nullptr && grab->isHolding() )
						snprintf( holding, sizeof( holding ), ", holding #%u (set %s)", (unsigned)grab->getVictimID(), obj->getCommandSetString().str() );
					// (an aircraft's ammo, which it may go back to its pad for, and what its AI is doing: Kane's Wrath's VTOLs)
					const Weapon *primary = obj->getWeaponInWeaponSlot( PRIMARY_WEAPON );
					if ( obj->isKindOf( KINDOF_AIRCRAFT ) && obj->getAI() != nullptr )
					{
						if ( primary != nullptr && primary->getClipSize() > 0 )
							snprintf( holding + strlen( holding ), sizeof( holding ) - strlen( holding ), ", ammo %u of %d",
								primary->getRemainingAmmo(), primary->getClipSize() );
						snprintf( holding + strlen( holding ), sizeof( holding ) - strlen( holding ), ", ai state %d",
							(int)obj->getAI()->getCurrentStateID() );
					}
					if ( had.isNotEmpty() || sets.isNotEmpty() || speed != 1.0f || pinned || holding[0] != 0 )
						snprintf( statuses, sizeof( statuses ), ", status%s, weapon sets%s, speed x%.2f%s%s", had.str(), sets.str(), speed, pinned ? ", suppressed" : "", holding );
				}
#endif
				// (Tiberium Project: its false returns on the radar, a Signature Generator's)
				const Int falseReturns = look != nullptr ? look->getRadarFalseReturns( TheGameLogic->getFrame(), nullptr ) : 0;
				char returns[32] = "";
				if ( falseReturns > 0 )
					snprintf( returns, sizeof( returns ), ", %d false returns", (int)falseReturns );
				// (what its AI is after: a taunt turning it on the taunter)
				char aiming[32] = "";
				const Object *goal = obj->getAI() != nullptr ? obj->getAI()->getGoalObject() : nullptr;
				if ( goal != nullptr )
					snprintf( aiming, sizeof( aiming ), ", after #%u", (unsigned)goal->getID() );
				// (Tiberium Project: a web's links and shots, a linked defence's calls and answers, a shield's dome, the
				// second user condition: C&C4's Spider Tank, Obelisk of Light and Centurion)
				char links[160] = "";
#if RTS_ZEROHOUR
				{
					static const NameKeyType webKey = NAMEKEY( "MultiConnectionDamageUpdate" );
					static const NameKeyType notifyKey = NAMEKEY( "NotifyWhenAttackingBehavior" );
					static const NameKeyType assistKey = NAMEKEY( "AttackAssistResponseBehavior" );
					const MultiConnectionDamageUpdate *web = (const MultiConnectionDamageUpdate *)obj->findUpdateModule( webKey );
					const NotifyWhenAttackingBehavior *notify = (const NotifyWhenAttackingBehavior *)obj->findUpdateModule( notifyKey );
					const AttackAssistResponseBehavior *assist = (const AttackAssistResponseBehavior *)obj->findUpdateModule( assistKey );
					if ( web != nullptr )
						snprintf( links + strlen( links ), sizeof( links ) - strlen( links ), ", web %d links %u shots", (int)web->getConnectionCount(), (unsigned)web->getShotCount() );
					if ( notify != nullptr )
						snprintf( links + strlen( links ), sizeof( links ) - strlen( links ), ", called %d", (int)notify->getLastFriendCount() );
					if ( assist != nullptr )
						snprintf( links + strlen( links ), sizeof( links ) - strlen( links ), ", assists %u", (unsigned)assist->getAssistCount() );
					if ( look != nullptr && look->getModelConditionFlags().test( MODELCONDITION_SPHERE_MODULE_ACTIVE ) )
						strlcat( links, ", dome", sizeof( links ) );
					if ( look != nullptr && look->getModelConditionFlags().test( MODELCONDITION_USER_2 ) )
						strlcat( links, ", USER_2", sizeof( links ) );
				}
#endif
				snprintf( field, sizeof( field ), "%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s%s",
					statuses, aiming, links,
					look != nullptr && look->getModelConditionFlags().test( MODELCONDITION_USER_1 ) ? ", USER_1" : "",
					// (a burrowed unit, C&C4's: dug out by the Seismic Disturbance)
					look != nullptr && look->getModelConditionFlags().test( MODELCONDITION_BURROWING ) ? ", BURROWING" : "",
					armourBody != nullptr && armourBody->testArmorSetFlag( ARMORSET_PLAYER_UPGRADE ) ? ", armour upgraded" : "",
					obj->testStatus( OBJECT_STATUS_RIDER1 ) ? ", RIDER1" : "",
					look != nullptr && look->getModelConditionFlags().test( MODELCONDITION_USER_6 ) ? ", USER_6" : "",
					// (a superweapon: ready, launching)
					look != nullptr && look->getModelConditionFlags().test( MODELCONDITION_SPECIALPOWER1_READY ) ? ", SPECIALPOWER1_READY" : "",
					look != nullptr && look->getModelConditionFlags().test( MODELCONDITION_SPECIAL_WEAPON_ONE ) ? ", SPECIAL_WEAPON_ONE" : "",
					look != nullptr && look->getModelConditionFlags().test( MODELCONDITION_UNPACKING ) ? ", UNPACKING" : "",
					// (a teleport: its arrival, gone meanwhile)
					look != nullptr && look->getModelConditionFlags().test( MODELCONDITION_PACKING ) ? ", PACKING" : "",
					look != nullptr && look->isDrawableEffectivelyHidden() ? ", hidden" : "",
					obj->testStatus( OBJECT_STATUS_MASKED ) ? ", masked" : "",
					obj->isDisabledByType( DISABLED_HELD ) ? ", held" : "", returns );
				log( "frame %d: ui: state %s #%u player %d at %.0f %.0f height %.0f (%s to me): health %.0f of %.0f%s%s%s, sight %.0f (clears %.0f), dodge %.2f, reflect %.2f, %d modifiers%s, upgrades %s, veterancy %d%s",
					(int)s_frame, step.arg.c_str(), (unsigned)obj->getID(),
					obj->getControllingPlayer() != nullptr ? (int)obj->getControllingPlayer()->getPlayerIndex() : -1,
					obj->getPosition()->x, obj->getPosition()->y, obj->getHeightAboveTerrain(),
					seen == CELLSHROUD_CLEAR ? "clear" : ( seen == CELLSHROUD_FOGGED ? "fogged" : "shrouded" ),
					body != nullptr ? body->getHealth() : 0.0f, body != nullptr ? body->getMaxHealth() : 0.0f,
					obj->testStatus( OBJECT_STATUS_STEALTHED ) ? ", stealthed" : "",
					obj->isDisabledByType( DISABLED_EMP ) ? ", EMP" : "",
					obj->isResistingEMPByModifier() ? ", resists EMP" : "",
					obj->getVisionRange(), obj->getShroudClearingRange(), obj->getDodgeChance(), obj->getAttributeModifierChance( MODIFIER_CHANCE_REFLECT ),
					obj->hasAttributeModifiers() ? 1 : 0,
					obj->getAttributeModifierScalar( MODIFIER_DAMAGE ) != 1.0f ? " (damage scaled)" : "",
					obj->getObjectCompletedUpgradeMask().any() ? "some" : "none", (int)obj->getVeterancyLevel(), field );
#if RTS_ZEROHOUR
				// (its stance, when it has stances, and what it is doing)
				if ( obj->getAI() != nullptr && obj->getAI()->hasStances() )
				{
					static const char *const stanceNames[] = { "AGGRESSIVE", "GUARD", "HOLD_POSITION", "HOLD_FIRE" };
					const Int st = obj->getAI()->getStance();
					log( "frame %d: ui: stance of %s #%u: %s, %s", (int)s_frame, step.arg.c_str(), (unsigned)obj->getID(),
						st >= 0 && st < STANCE_COUNT ? stanceNames[ st ] : "none",
						obj->getAI()->isIdle() ? "idle" : ( obj->getAI()->isAttacking() ? "attacking" : ( obj->getAI()->isMoving() ? "moving" : "busy" ) ) );
				}
#endif
			}
			if ( shown == 0 )
				log( "frame %d: ui: state %s: none", (int)s_frame, step.arg.c_str() );
		}
		else if ( step.action == "radar" && ThePlayerList != nullptr )
		{
			// Tiberium Project @feature (the test) each player's radar: had, jammed
			std::string all;
			for ( Int i = 0; i < ThePlayerList->getPlayerCount(); ++i )
			{
				Player *p = ThePlayerList->getNthPlayer( i );
				if ( p == nullptr || !p->isPlayerActive() )
					continue;
				char one[96];
				snprintf( one, sizeof( one ), " %d:%s%s", (int)i, p->hasRadar() ? "radar" : "none", p->isRadarJammed() ? "(jammed)" : "" );
				all += one;
			}
			log( "frame %d: ui: radar%s", (int)s_frame, all.c_str() );
		}
		else if ( step.action == "around" && TheGameLogic != nullptr && ThePartitionManager != nullptr && !s_spawned.empty()
			&& ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// Tiberium Project @feature (the test) "around=dx,dy,r": what stands within r of the spot dx,dy from the first spawned
			// object (where power= and shortcut= aim): each kind there and whose (mine, ally, foe or no one's), and the enemies'
			// health, to see what a power made, hurt or changed there
			float dx = 0.0f, dy = 0.0f, r = 150.0f;
			sscanf( step.arg.c_str(), "%f,%f,%f", &dx, &dy, &r );
			const Object *first = TheGameLogic->findObjectByID( s_spawned[0] );
			if ( first != nullptr )
			{
				Coord3D at = *first->getPosition();
				at.x += dx;
				at.y += dy;
				Player *me = ThePlayerList->getLocalPlayer();
				std::vector< std::pair<std::string, int> > kinds;
				Int foes = 0, changed = 0;
				Real foeHealth = 0.0f, foeMost = 0.0f;
				ObjectIterator *iter = ThePartitionManager->iterateObjectsInRange( &at, r, FROM_CENTER_2D );
				MemoryPoolObjectHolder hold( iter );
				for ( Object *obj = iter->first(); obj != nullptr; obj = iter->next() )
				{
					if ( obj->isKindOf( KINDOF_PROJECTILE ) || obj->isEffectivelyDead() )
						continue;
					const char *whose = "none";
					if ( obj->getControllingPlayer() == me )
						whose = "mine";
					else if ( obj->getTeam() != nullptr && me->getRelationship( obj->getTeam() ) == ENEMIES )
						whose = "foe";
					else if ( obj->getTeam() != nullptr && me->getRelationship( obj->getTeam() ) == ALLIES )
						whose = "ally";
					std::string key = std::string( obj->getTemplate()->getName().str() ) + "(" + whose + ")";
					size_t k = 0;
					while ( k < kinds.size() && kinds[k].first != key )
						++k;
					if ( k == kinds.size() )
						kinds.push_back( std::make_pair( key, 0 ) );
					++kinds[k].second;
					BodyModuleInterface *body = obj->getBodyModule();
					if ( whose[0] == 'f' && body != nullptr )
					{
						++foes;
						foeHealth += body->getHealth();
						foeMost += body->getMaxHealth();
					}
#if RTS_ZEROHOUR
					changed += obj->hasAttributeModifiers() ? 1 : 0;
#endif
				}
				std::string list;
				for ( size_t k = 0; k < kinds.size(); ++k )
				{
					char one[160];
					snprintf( one, sizeof( one ), "%s%d %s", k ? ", " : "", kinds[k].second, kinds[k].first.c_str() );
					list += one;
				}
				log( "frame %d: ui: around %.0f %.0f within %.0f: %s; %d enemies, health %.0f of %.0f; %d with modifiers",
					(int)s_frame, at.x, at.y, r, list.empty() ? "nothing" : list.c_str(), (int)foes, foeHealth, foeMost, (int)changed );
			}
		}
		else if ( step.action == "census" && TheGameLogic != nullptr )
		{
			// every player's objects of a kind (a map's Tiberium crystals are nobody's), with the boxes
			// left in them when they are supply sources, and what the nearest to the view holds
			Int count = 0, boxes = 0, most = 0, empty = 0, riders = 0, waiting = 0, aiState = -1;
			Real nearest = 1.0e9f;
			Coord3D at;
			at.zero();
			const Coord3D view = TheTacticalView != nullptr ? TheTacticalView->getPosition() : Coord3D();
			static const NameKeyType key = NAMEKEY( "SupplyWarehouseDockUpdate" );
			for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
			{
				if ( obj->getTemplate()->getName().compareNoCase( step.arg.c_str() ) != 0 )
					continue;
				++count;
				SupplyWarehouseDockUpdate *dock = (SupplyWarehouseDockUpdate *)obj->findUpdateModule( key );
				if ( dock != nullptr )
				{
					boxes += dock->getBoxesStored();
					most += dock->getMaxBoxes();
					empty += dock->getBoxesStored() == 0 ? 1 : 0;
				}
				const Real dx = obj->getPosition()->x - view.x, dy = obj->getPosition()->y - view.y;
				if ( dx * dx + dy * dy < nearest )
				{
					nearest = dx * dx + dy * dy;
					at = *obj->getPosition();
				}
				// (and who is inside, for a transport, who wants in or out, and what its AI is doing)
				if ( obj->getContain() != nullptr )
				{
					riders += obj->getContain()->getContainCount();
					waiting += obj->getContain()->hasObjectsWantingToEnterOrExit() ? 1 : 0;
				}
				if ( obj->getAI() != nullptr )
					aiState = (Int)obj->getAI()->getCurrentStateID();
			}
			log( "frame %d: ui: census %d of %s, %d of %d boxes, %d empty, %d inside (%d with some on the way, ai state %d), the nearest at %.0f %.0f %.0f",
				(int)s_frame, (int)count, step.arg.c_str(), (int)boxes, (int)most, (int)empty, (int)riders, (int)waiting, (int)aiState,
				count > 0 ? at.x : 0.0f, count > 0 ? at.y : 0.0f, count > 0 ? at.z : 0.0f );
		}
#endif
#if RTS_ZEROHOUR
		else if ( step.action == "garrisons" && TheGameLogic != nullptr )
		{
			// Tiberium Project @feature (the test, 12.02) "garrisons": each garrisonable building (a civilian house, a bunker): whose,
			// where, how many inside of how many (the skirmish AI's garrisons)
			Int count = 0, held = 0;
			for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
			{
				ContainModuleInterface *contain = obj->getContain();
				if ( contain == nullptr || !contain->isGarrisonable() || obj->isEffectivelyDead() )
					continue;
				++count;
				const Player *who = obj->getControllingPlayer();
				const Int inside = (Int)contain->getContainCount();
				held += inside > 0 ? 1 : 0;
				if ( step.arg == "all" || inside > 0 )
					log( "frame %d: ui: garrison %s #%u at %.0f %.0f, player %d's, %d of %d inside", (int)s_frame,
						obj->getTemplate()->getName().str(), (unsigned)obj->getID(), obj->getPosition()->x, obj->getPosition()->y,
						who != nullptr ? (int)who->getPlayerIndex() : -1, inside, (int)contain->getContainMax() );
			}
			log( "frame %d: ui: garrisons: %d, %d with someone inside", (int)s_frame, (int)count, (int)held );
		}
		else if ( step.action == "docks" && TheGameLogic != nullptr )
		{
			// every object of a kind with a dock (supply centers, crystals): who is docking there, and
			// every harvester with where it stands and what it is doing
			for ( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
			{
				const Bool mine = obj->getTemplate()->getName().compareNoCase( step.arg.c_str() ) == 0;
				if ( mine && obj->getDockUpdateInterface() != nullptr )
				{
					static const NameKeyType keys[] = { NAMEKEY( "SupplyCenterDockUpdate" ), NAMEKEY( "SupplyWarehouseDockUpdate" ) };
					for ( Int k = 0; k < 2; ++k )
					{
						const DockUpdate *dock = (const DockUpdate *)obj->findUpdateModule( keys[k] );
						if ( dock == nullptr )
							continue;
						char text[512];
						dock->describeForTest( text, sizeof( text ) );
						log( "frame %d: ui: dock %s #%u at %.0f %.0f: %s", (int)s_frame, step.arg.c_str(), (unsigned)obj->getID(),
							obj->getPosition()->x, obj->getPosition()->y, text );
					}
				}
				if ( obj->isKindOf( KINDOF_HARVESTER ) && obj->getDrawable() != nullptr )
				{
					std::string flags;
					const ModelConditionFlags f = obj->getDrawable()->getModelConditionFlags();
					for ( Int bit = 0; bit < f.size(); ++bit )
					{
						const char *name = f.getBitNameIfSet( bit );
						if ( name != nullptr ) { flags += " "; flags += name; }
					}
					AIUpdateInterface *ai = obj->getAIUpdateInterface();
					log( "frame %d: ui: harvester %s #%u at %.0f %.0f,%s, %s", (int)s_frame, obj->getTemplate()->getName().str(),
						(unsigned)obj->getID(), obj->getPosition()->x, obj->getPosition()->y, flags.c_str(),
						ai != nullptr && ai->isIdle() ? "idle" : "busy" );
				}
			}
		}
#endif
		else if ( step.action == "prod" && ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr )
		{
			// what the local player's factories are making: each queue's length and its first entry's progress
			struct Gather { static void each( Object *obj, void *data )
			{
				ProductionUpdateInterface *pu = obj->getProductionUpdateInterface();
				const ProductionEntry *first = pu != nullptr ? pu->firstProduction() : nullptr;
				if ( first == nullptr )
					return;
				char one[200];
				snprintf( one, sizeof( one ), " %s: %d queued, first %.0f%%%s", obj->getTemplate()->getName().str(), (int)pu->getProductionCount(),
					first->getPercentComplete(), obj->isDisabled() ? " (disabled)" : "" );
				*(std::string *)data += one;
			} };
			std::string all;
			ThePlayerList->getLocalPlayer()->iterateObjects( Gather::each, &all );
			log( "frame %d: ui: production%s", (int)s_frame, all.empty() ? " (none)" : all.c_str() );
		}
		else if ( step.action == "bar" && TheControlBar != nullptr )
		{
			std::string shown;
			for ( Int i = 0; i < 14; ++i )
			{
				GameWindow *win = TheControlBar->getCommandWindow( i );
				const CommandButton *button = win != nullptr ? (const CommandButton *)GadgetButtonGetData( win ) : nullptr;
				if ( win == nullptr || win->winIsHidden() || button == nullptr )
					continue;
				char one[160];
				snprintf( one, sizeof( one ), " %d=%s%s%s", (int)( i + 1 ), button->getName().str(), win->winGetEnabled() ? "" : "(off)",
					button->getButtonImage() != nullptr ? "" : "(no image)" );
				shown += one;
			}
			log( "frame %d: ui: bar%s", (int)s_frame, shown.empty() ? " (empty)" : shown.c_str() );
		}
		else if ( !shellStep )
		{
			// Tiberium Project @feature (15.13) a step no chain took: a misspelt name, or what it needs is missing
			s_uiSteps[n].state = 3;
			log( "frame %d: step '%s' not run: unknown, or what it needs is missing", (int)s_frame, step.action.c_str() );
		}
	}

	// Tiberium Project @feature America's core base around the view, in the states its art has: whole,
	// damaged, really damaged, one being built (its construction runs from nothing to done) and one
	// destroyed a while in; this adds to the game
	if ( s_baseFrame >= 0 && s_frame == s_baseFrame && TheThingFactory != nullptr && ThePlayerList != nullptr
		&& ThePlayerList->getLocalPlayer() != nullptr && TheTacticalView != nullptr )
	{
		enum { WHOLE, DAMAGED, REALLY_DAMAGED, BUILDING, VICTIM };
		struct Placed { const char *name; Real dx, dy, angle; Int state; };
		static const Placed THINGS[] = {
			{ "AmericaCommandCenter", -150.0f, 250.0f, 0.0f, WHOLE }, { "AmericaPowerPlant", 0.0f, 260.0f, 0.0f, WHOLE },
			{ "AmericaBarracks", 120.0f, 260.0f, 0.0f, WHOLE }, { "AmericaWarFactory", 290.0f, 250.0f, 0.0f, WHOLE },
			{ "AmericaSupplyCenter", 440.0f, 250.0f, 0.0f, WHOLE },
			{ "AmericaPowerPlant", -150.0f, -10.0f, 0.0f, BUILDING }, { "AmericaBarracks", -20.0f, 0.0f, 0.0f, DAMAGED },
			{ "AmericaWarFactory", 140.0f, -10.0f, 0.0f, REALLY_DAMAGED }, { "AmericaPowerPlant", 290.0f, -10.0f, 0.0f, VICTIM },
			{ "AmericaCommandCenter", -60.0f, -230.0f, 0.0f, BUILDING }, { "AmericaSupplyCenter", 180.0f, -230.0f, 0.0f, DAMAGED } };
		Team *team = ThePlayerList->getLocalPlayer()->getDefaultTeam();
		const Coord3D center = TheTacticalView->getPosition();
		Int made = 0;
		for ( Int k = 0; k < (Int)( sizeof( THINGS ) / sizeof( THINGS[0] ) ); ++k )
		{
			const ThingTemplate *tmpl = TheThingFactory->findTemplate( THINGS[k].name );
			Object *obj = tmpl != nullptr && team != nullptr ? makeAsInLogicFrame( tmpl, team ) : nullptr;
			if ( obj == nullptr )
				continue;
			Coord3D p = center;
			p.x += THINGS[k].dx;
			p.y += THINGS[k].dy;
			p.z = TheTerrainLogic != nullptr ? TheTerrainLogic->getGroundHeight( p.x, p.y ) : 0.0f;
			obj->setPosition( &p );
			obj->setOrientation( THINGS[k].angle );
			BodyModuleInterface *body = obj->getBodyModule();
			if ( THINGS[k].state == DAMAGED && body != nullptr )
				body->setInitialHealth( 45 );
			else if ( THINGS[k].state == REALLY_DAMAGED && body != nullptr )
				body->setInitialHealth( 15 );
			else if ( THINGS[k].state == BUILDING )
			{
				obj->setStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_UNDER_CONSTRUCTION ) );
				obj->setConstructionPercent( 0.0f );
				obj->setModelConditionFlags( MAKE_MODELCONDITION_MASK2( MODELCONDITION_PARTIALLY_CONSTRUCTED, MODELCONDITION_ACTIVELY_BEING_CONSTRUCTED ) );
				s_baseBuilding.push_back( obj->getID() );
			}
			else if ( THINGS[k].state == VICTIM )
				s_baseVictim = obj->getID();
			++made;
		}
		log( "frame %d: %d structures of America's base around %.0f %.0f", (int)s_frame, (int)made, center.x, center.y );
	}
	if ( s_baseFrame >= 0 && s_frame > s_baseFrame && TheGameLogic != nullptr )
	{
		const Real pct = 100.0f * (Real)( s_frame - s_baseFrame ) / (Real)BASE_BUILD_FRAMES;
		for ( size_t k = 0; k < s_baseBuilding.size(); ++k )
		{
			Object *building = TheGameLogic->findObjectByID( s_baseBuilding[k] );
			if ( building == nullptr )
				continue;
			if ( pct < 100.0f )
				building->setConstructionPercent( pct );
			else
			{
				building->setConstructionPercent( CONSTRUCTION_COMPLETE );
				building->clearStatus( MAKE_OBJECT_STATUS_MASK( OBJECT_STATUS_UNDER_CONSTRUCTION ) );
				building->clearModelConditionFlags( MAKE_MODELCONDITION_MASK2( MODELCONDITION_PARTIALLY_CONSTRUCTED, MODELCONDITION_ACTIVELY_BEING_CONSTRUCTED ) );
			}
		}
		if ( pct >= 100.0f && !s_baseBuilding.empty() )
		{
			s_baseBuilding.clear();
			log( "frame %d: the structures being built are done", (int)s_frame );
		}
		if ( s_frame == s_baseFrame + BASE_KILL_FRAMES && s_baseVictim != INVALID_ID )
		{
			Object *victim = TheGameLogic->findObjectByID( s_baseVictim );
			if ( victim != nullptr )
			{
				s_baseVictimPos = *victim->getPosition();
				victim->kill();
				log( "frame %d: a structure destroyed", (int)s_frame );
			}
			s_baseVictim = INVALID_ID;
		}
		// what stands where it was a moment later (its collapse, debris)
		if ( s_frame == s_baseFrame + BASE_KILL_FRAMES + 60 )
		{
			std::string standing;	// (not "near": a macro in the Windows headers)
			for ( Object *o = TheGameLogic->getFirstObject(); o != nullptr; o = o->getNextObject() )
			{
				const Coord3D *q = o->getPosition();
				const Real dx = q->x - s_baseVictimPos.x, dy = q->y - s_baseVictimPos.y;
				if ( dx * dx + dy * dy < 80.0f * 80.0f && standing.size() < 400 )
					standing += std::string( " " ) + o->getTemplate()->getName().str();
			}
			log( "frame %d: where it stood:%s", (int)s_frame, standing.c_str() );
		}
	}

	if ( s_fireFrame >= 0 && s_frame == s_fireFrame + 30 && TheParticleSystemManager != nullptr )
		log( "frame %d: %u particles in %u systems", (int)s_frame, (unsigned)TheParticleSystemManager->getParticleCount(),
			(unsigned)TheParticleSystemManager->getAllParticleSystems().size() );

	// the logic's CRC, read only
	logCRCWhenDue();

	// screenshots, each with the average frame time since the one before (the first span starts
	// in game, past the map load); the screenshot's own cost falls in the next span's first frame
	const std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now();
	if ( s_spanStartFrame == 0 && inGame )
	{
		s_spanStartFrame = s_frame;
		s_spanStartDrawn = s_drawnFrame;
		s_spanStart = now;
	}
	// (none from the quit frame on: on a fast machine more would keep the quit waiting forever)
	const Bool quitReached = s_quitFrame > 0 && s_frame > s_quitFrame;
	if ( s_shotInterval > 0 && TheDisplay != nullptr && s_frame % s_shotInterval == 0 && s_frame >= s_shotStart && !quitReached )
	{
		double msPerFrame = 0.0;
		if ( s_spanStartFrame > 0 && s_drawnFrame > s_spanStartDrawn )
			msPerFrame = std::chrono::duration<double, std::milli>( now - s_spanStart ).count() / ( s_drawnFrame - s_spanStartDrawn );
		TheDisplay->takeScreenShot( SCREENSHOT_PNG );
		s_lastShotFrame = s_frame;
		s_lastShotTime = now;
		++s_shotCount;
		log( "frame %d: screenshot %d (logic frame %u, in game %d), %.2f ms per frame since frame %d", (int)s_frame, (int)s_shotCount,
			TheGameLogic != nullptr ? (unsigned)TheGameLogic->getFrame() : 0u, inGame ? 1 : 0, msPerFrame, (int)s_spanStartFrame );
		s_spanStartFrame = s_frame + 1;
		s_spanStartDrawn = s_drawnFrame + 1;
		s_spanStart = std::chrono::steady_clock::now();
	}

	// quit, once the last screenshot has had time to be written: its own thread encodes and writes
	// it, which takes a second or two at high resolutions, many frames on a fast machine
	const Bool shotPending = s_shotCount > 0 && ( s_frame < s_lastShotFrame + 15
		|| std::chrono::steady_clock::now() - s_lastShotTime < std::chrono::seconds( 5 ) );
	if ( s_quitFrame > 0 && !s_quitIssued && s_frame >= s_quitFrame && !shotPending && TheGameEngine != nullptr )
	{
		log( "frame %d: quitting", (int)s_frame );
		// Tiberium Project @feature (15.13) the run's end marker: no script takes a log without it as a finished run
		Int count[4] = { 0, 0, 0, 0 };
		std::string missed;
		for ( size_t n = 0; n < s_uiSteps.size(); ++n )
		{
			const UIStep &step = s_uiSteps[n];
			++count[step.state >= 0 && step.state < 4 ? step.state : 0];
			if ( step.state != 1 && missed.size() < 300 )
			{
				char one[96];
				snprintf( one, sizeof( one ), " %d:%s(%s)", (int)step.frame, step.action.c_str(), step.state == 0 ? "not reached" : step.state == 2 ? "could not act" : "unknown" );
				missed += one;
			}
		}
		log( "test run: id %s complete at frame %d, logic frame %u, in game %d, steps %d run, %d could not act, %d unknown, %d not reached, of %d%s",
			s_runId.empty() ? "-" : s_runId.c_str(), (int)s_frame, TheGameLogic != nullptr ? (unsigned)TheGameLogic->getFrame() : 0u, s_inGameAnnounced ? 1 : 0,
			(int)count[1], (int)count[2], (int)count[3], (int)count[0], (int)s_uiSteps.size(), missed.empty() ? "" : ( ";" + missed ).c_str() );
		TheGameEngine->setQuitting( TRUE );
		s_quitIssued = TRUE;
	}
}
