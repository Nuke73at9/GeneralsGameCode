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

// FILE: INIAnimation.cpp /////////////////////////////////////////////////////////////////////////
// Author: Colin Day, July 2002
// Desc:   Parsing animation INI entries for 2D image animations
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "Common/INI.h"
#include "Common/INIDiagnostics.h"	// Tiberium Project (06.20)
#include "Common/INIException.h"
#include "GameClient/Anim2D.h"

#include <string>

//-------------------------------------------------------------------------------------------------
/** Parse animation entry */
//-------------------------------------------------------------------------------------------------
void INI::parseAnim2DDefinition( INI* ini )
{
	AsciiString name;
	Anim2DTemplate *animTemplate;

	// read the name
	const char* c = ini->getNextToken();
	name.set( c );

	//
	// find existing item if present, note that we do not support overrides
	// in the animations like we do in systems that are more "design" oriented, images
	// are assets as they are
	//
	if( !TheAnim2DCollection )
	{

		//We don't need it if we're in the builder... which doesn't have this.
		return;

	}

	// find existing animation template if present
	animTemplate = TheAnim2DCollection->findTemplate( name );
	if( animTemplate == nullptr )
	{

		// item not found, create a new one
		animTemplate = TheAnim2DCollection->newTemplate( name );
		DEBUG_ASSERTCRASH( animTemplate, ("INI::parseAnim2DDefinition -  unable to allocate animation template for '%s'",
											 name.str()) );

	}
	else
	{

		// we're loading over an existing animation template ... something is probably wrong
		DEBUG_CRASH(( "INI::parseAnim2DDefinition - Animation template '%s' already exists",
									animTemplate->getName().str() ));

		// Tiberium Project @bugfix keep the first and read the second block into a template of its own, so the reader
		// goes on after its End: returning at once left the block's fields to be read as blocks, and the whole load
		// stopped on "Unknown block" (a second C4PowerIcon in a mod's archives stopped the game's start-up, 4/12).
		// (06.20) The two are then compared: the same frames, rate and mode, the second is skipped with a note naming
		// both places; anything else stops the start-up with both places named, a conflict the data must settle.
		const AsciiString againAt = INIDiagnostics::place( ini->getFilename(), (Int)ini->getLineNum() );
		const AsciiString firstAt = INIDiagnostics::firstPlace( "Animation", name.str() );
		Anim2DTemplate *spare = newInstance(Anim2DTemplate)( name );
		try
		{
			ini->initFromINI( spare, spare->getFieldParse() );
		}
		catch( ... )
		{
			deleteInstance( spare );
			throw;
		}
		std::string differs;
		if ( spare->getNumFrames() != animTemplate->getNumFrames() )
			differs += " its number of frames,";
		else
		{
			for ( UnsignedShort i = 0; i < spare->getNumFrames(); ++i )
				if ( spare->getFrame( i ) != animTemplate->getFrame( i ) )
				{
					differs += " its images,";
					break;
				}
		}
		if ( spare->getNumFramesBetweenUpdates() != animTemplate->getNumFramesBetweenUpdates() )
			differs += " its rate,";
		if ( spare->getAnimMode() != animTemplate->getAnimMode() )
			differs += " its mode,";
		if ( spare->isRandomizedStartFrame() != animTemplate->isRandomizedStartFrame() )
			differs += " its random start,";
		deleteInstance( spare );
		if ( differs.empty() )
		{
			fprintf( stderr, "[INI] the same Animation '%s' again at %s is skipped; the first, at %s, stands\n", name.str(),
				againAt.str(), firstAt.isNotEmpty() ? firstAt.str() : "an earlier file" );
			fflush( stderr );
			return;
		}
		differs.erase( differs.size() - 1 );
		char buff[1024];
		snprintf( buff, ARRAY_SIZE( buff ), "Animation '%s' is defined twice, differently (%s): first at %s, again at %s\n",
			name.str(), differs.c_str() + 1, firstAt.isNotEmpty() ? firstAt.str() : "an earlier file", againAt.str() );
		fprintf( stderr, "[INI] ERROR: %s", buff );
		fflush( stderr );
		throw INIException( buff );

	}

	// parse the ini definition
	ini->initFromINI( animTemplate, animTemplate->getFieldParse() );

}



