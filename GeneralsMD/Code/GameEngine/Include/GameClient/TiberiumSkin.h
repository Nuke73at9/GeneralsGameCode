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

// Tiberium Project @feature the parts the Tiberium menus are drawn with (TiberiumSettings, TiberiumMenu,
// TiberiumSkirmish): lines and flat fills in the shapes of C&C4's menus, in a GDI or a Nod look.

#pragma once

#include "Lib/BaseType.h"
#include "Common/UnicodeString.h"
#include "GameClient/Color.h"

class DisplayString;

namespace TiberiumSkin
{
	struct Look
	{
		Color accent, accentDim, hi, text, textDim, fill, fillOn, stripe, stripeOn, panel, grid, shade;
	};

	Look lookOf( Int style );																			///< TiberiumSettings::STYLE_GDI or STYLE_NOD
	DisplayString *textOf( const char *text, Int size, Bool bold );	///< made once, kept until freeTexts()
	DisplayString *textOf( const UnicodeString &text, Int size, Bool bold );
	void freeTexts();
	Int widthOf( const char *text, Int size, Bool bold );
	Int widthOf( const UnicodeString &text, Int size, Bool bold );
	void drawText( const char *text, Int size, Bool bold, Int x, Int y, Color color );
	void drawText( const UnicodeString &text, Int size, Bool bold, Int x, Int y, Color color );
	/// the text on one line, cut short with dots where it is wider than the room it has
	void drawTextIn( const UnicodeString &text, Int size, Bool bold, Int x, Int y, Int width, Color color );
	/// Tiberium Project @feature (11.32) where a line goes in its room
	enum TextPlace { TEXT_LEFT_TOP = 0, TEXT_CENTRE = 1, TEXT_LEFT_MIDDLE = 2, TEXT_CENTRE_TOP = 3, TEXT_RIGHT_TOP = 4, TEXT_RIGHT_MIDDLE = 5 };
	/// Tiberium Project @feature (11.32) one line in a room w by h (0: no limit that way): as large as the menus' text scale
	/// asks and the room holds, never under the size given (then cut short with dots, as drawTextIn); placed in the room as
	/// place says (TRUE: centred, FALSE: at its left and top)
	void drawTextFit( const UnicodeString &text, Int size, Bool bold, Int x, Int y, Int w, Int h, Color color, Int place,
		Color shadow = GameMakeColor( 0, 0, 0, 160 ) );
	void drawTextFit( const char *text, Int size, Bool bold, Int x, Int y, Int w, Int h, Color color, Int place,
		Color shadow = GameMakeColor( 0, 0, 0, 160 ) );
	/// Tiberium Project @feature (11.32) the size a text is drawn at in a room w by h (0: no limit that way): between the
	/// size given and the size times the text scale, the largest that fits
	Int fitSize( const UnicodeString &text, Int size, Bool bold, Int w, Int h );
	Int fitSize( const char *text, Int size, Bool bold, Int w, Int h );
	/// Tiberium Project @feature (11.32) the menus' text scale for the draw it lives through: each menu screen's draw makes one
	/// with TiberiumSettings::getMenuTextScale, so every size given to the calls here is drawn times it (held to the room a
	/// text has, where it has one), and 1 again after; it also starts the screen's list of texts drawn (the menu audit)
	class ScopedTextScale
	{
	public:
		explicit ScopedTextScale( Real scale );
		~ScopedTextScale();
	private:
		Real m_before;
	};
	Real getTextScale();
	/// Tiberium Project @feature (11.32) a text at a size in pixels as given (no scale), for a screen's own fit: its width, a
	/// font's line height, and the text drawn
	Int widthAtPx( const char *text, Int px, Bool bold );
	Int heightAtPx( Int px, Bool bold );
	void drawTextPx( const char *text, Int px, Bool bold, Int x, Int y, Color color );
	/// Tiberium Project @feature (11.32, the test) the last menu screen's texts as drawn: how many, how many over another,
	/// off the screen, or not fitting their rooms even at the size given
	void auditTexts( char *buffer, Int size );
	/// Tiberium Project @feature (11.32) the texts drawn so far lie under what is drawn next (a box or list over the screen):
	/// the audit counts no text as over one under a cover
	void coverTexts();

	/// Tiberium Project @feature (11.32) texts of one kind drawn at one size under a text scale (a column of buttons, a
	/// page's labels): the largest that every one of them fitted its room at when they were last drawn (the first time
	/// each at its own), never under a text's own size given. At 100% each text is drawn at its own size, as always.
	class TextGroup
	{
	public:
		TextGroup();
		/// the size to draw a text at whose own fitted size is fit and whose size given is size
		Int sizeFor( Int fit, Int size );
	private:
		Int m_last, m_now, m_pass;
	};
	/// the fitted texts drawn while it stands (drawTextFit, a field's, a button's) are of the group
	class ScopedTextGroup
	{
	public:
		explicit ScopedTextGroup( TextGroup &group );
		~ScopedTextGroup();
	private:
		TextGroup *m_before;
	};
	/// a field of a form: a flat box with its text; one that opens a list has a mark at its right end
	void drawField( const Look &l, Int x, Int y, Int w, Int h, Real u, const UnicodeString &text, Int size, Bool hover, Bool dim, Bool list );
	/// the text broken at its spaces to fit a width, a line under the other; returns the height it took. Tiberium Project
	/// @feature (11.32) maxHeight (0: none): the size held to what fits that height, never under the size given
	Int drawWrapped( const char *text, Int size, Bool bold, Int x, Int y, Int width, Color color, Int maxHeight = 0 );
	/// C&C4's menu button, clean: a striped bar standing on a foot under each end (u: the screen's scale)
	void drawButton( const Look &l, Int x, Int y, Int w, Int h, Real u, const char *text, Int size, Bool on, Bool hover, Bool dim );
	/// C&C4's menu frame, clean: two outlines, a raised tab on its top edge, a nick in each side, a grid inside
	void drawFrame( const Look &l, Int x, Int y, Int w, Int h, Real u );
	/// a whole screen's ground on the 1280 by 720 sheet (ox, oy: its top left, u: its scale): Zero Hour's menu map darkened
	/// (alpha: how much), a line all round, a bright bar in its top edge, ticks down both sides, the screen's name
	void drawBackdrop( const Look &l, Int ox, Int oy, Real u, Int sw, Int sh, const char *title, Int alpha );
	/// Tiberium Project @bugfix (11.32) the menus' 1280 by 720 sheet on a screen: its scale u and its top left, as large as
	/// the screen's height and width both let it be, centred (on a screen narrower than 16:9, a 16:10 or 4:3 one, it was as
	/// tall as the screen and ran off both its sides)
	void sheetOf( Int sw, Int sh, Real *u, Int *ox, Int *oy );
	/// one of the Tiberium screens is up in the place of Zero Hour's own, which stays under it out of sight
	Bool overStockScreen();
}
