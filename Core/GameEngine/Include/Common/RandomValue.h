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

// RandomValue.h
// Random number generation system
// Author: Michael S. Booth, January 1998

#pragma once

extern void InitRandom();
extern void InitRandom( UnsignedInt seed );
extern UnsignedInt GetGameLogicRandomSeed();   ///< Get the seed (used for replays)
extern UnsignedInt GetGameLogicRandomSeedCRC();///< Get the seed (used for CRCs)
extern UnsignedInt GetGameLogicRandomDraws();	///< Tiberium Project @feature (15.12, the test) the logic's random numbers drawn so far (not saved: a measure, not state)
/// Tiberium Project @feature (15.12) the logic's random numbers as they stand, for a save (Zero Hour's saves never kept them: a
/// loaded game drew others), and put back as a game loads (GameLogic's resume block, CHUNK_TiberiumResume)
extern void GetGameLogicRandomState( UnsignedInt seeds[6], UnsignedInt *baseSeed );
extern void SetGameLogicRandomState( const UnsignedInt seeds[6], UnsignedInt baseSeed );
/// Tiberium Project @feature (15.12) the client's random numbers likewise (its looks: a stealthed unit's pulse is in the save)
extern void GetGameClientRandomState( UnsignedInt seeds[6] );
extern void SetGameClientRandomState( const UnsignedInt seeds[6] );

//--------------------------------------------------------------------------------------------------------------
