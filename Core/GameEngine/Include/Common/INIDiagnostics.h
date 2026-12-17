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

// FILE: INIDiagnostics.h /////////////////////////////////////////////////////////////////////////
// Tiberium Project @feature (06.20) start-up diagnostics of the INI data: where a definition was read (file, line,
// archive), and every named block met a second time while loading. Diagnostics only: what each block's reader does
// with a second definition is unchanged (a second Animation is the one exception, INIAnimation.cpp).
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Common/AsciiString.h"

namespace INIDiagnostics
{
	/// the archive a file is read from: its name, "a loose file" when a file of the folder is read, "" when unknown
	AsciiString archiveOf( const AsciiString &filename );

	/// an INI file about to be read: where it is read from, and a file of its path elsewhere read over
	void noteFile( const AsciiString &filename );

	/// "'file' line N (archive)"
	AsciiString place( const AsciiString &filename, Int line );

	/// a block's header line read while loading (kind: its first word): a named block of a kind and name met before,
	/// not from the same file and line (a file read again) and not a map's overrides or a multi-file load, is noted with
	/// both places. AudioEvent, MusicTrack and DialogEvent share one list of names, as Object and ObjectReskin do.
	void noteBlock( const char *kind, const char *headerLine, const AsciiString &filename, Int line, Bool tracked );

	/// where a named block was first met ("" when it was not)
	AsciiString firstPlace( const char *kind, const char *name );

	/// the second definitions met so far, each "Kind 'Name': first <place>, again <place>"
	Int getDuplicateCount();
	const char *getDuplicate( Int n );

	/// a field's name of a definition not loaded when it was read (an Object, Armor, Weapon, FXList, ParticleSystem,
	/// DamageFX, ObjectCreationList, Upgrade or SpecialPower): the field holds nothing. Settled when asked for: a name
	/// a later file defined is dropped, the others are each "Kind 'Name' at <place>"
	void noteMissing( const char *kind, const char *name, const AsciiString &filename, Int line );
	Int getMissingCount();
	AsciiString getMissing( Int n );

	/// a field no reader of its block knows (data for another engine, a misspelt field): passed over, as a release build
	/// always did; each "'Field' in Kind 'Name' at <place>"
	void noteUnknownField( const char *field, const AsciiString &filename, Int line );
	Int getUnknownFieldCount();
	const char *getUnknownField( Int n );

	/// a line longer than INI_MAX_CHARS_PER_LINE (cut: its rest dropped, a release build said nothing) or longer than
	/// three quarters of it (not cut: noted before data reaches the limit); each "<place>: N characters, ...: 'entry'
	/// in Kind 'Name'"
	void noteLongLine( const AsciiString &filename, Int line, Int length, const char *entry, Bool cut );
	Int getLongLineCount();
	const char *getLongLine( Int n );
	Int getNearLimitLineCount();
	const char *getNearLimitLine( Int n );

	/// "'file' line N (archive)": where a line of an INI file is, for an error's message
	AsciiString placeText( const AsciiString &filename, Int line );
	/// the block being read, "Kind 'Name'" (or "Kind"), for an error's message
	const char *currentBlock();

	/// the INI files read with a file of the same path elsewhere (a mod's archive over the game's), each
	/// "'file': read from A, over B"
	Int getOverrideCount();
	const char *getOverride( Int n );
}
