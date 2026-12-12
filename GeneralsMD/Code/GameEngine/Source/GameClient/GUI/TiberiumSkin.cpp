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

// Tiberium Project @feature the parts the Tiberium menus are drawn with (TiberiumSkin.h).

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine
#include "GameClient/TiberiumSkin.h"
#include "GameClient/TiberiumMenu.h"
#include "GameClient/TiberiumSettings.h"
#include "GameClient/TiberiumSkirmish.h"
#include "GameClient/Display.h"
#include "GameClient/DisplayString.h"
#include "GameClient/DisplayStringManager.h"
#include "GameClient/GameFont.h"

#include <vector>
#include <string>
#include <unordered_map>

namespace TiberiumSkin
{
	struct TextEntry
	{
		UnicodeString text;
		Int size;
		Bool bold;
		DisplayString *string;
	};

	static std::vector<TextEntry> s_texts;
	/// Tiberium Project @tweak (11.32) s_texts by a hash of the text, size and boldness: a text scale tries a text at several
	/// sizes each frame, and the list of strings made grows with them
	static std::unordered_multimap<UnsignedInt, size_t> s_textIndex;

	static UnsignedInt textHash( const UnicodeString &text, Int size, Bool bold )
	{
		UnsignedInt h = 2166136261u;
		for( const WideChar *c = text.str(); c != nullptr && *c != 0; ++c )
		{
			h ^= (UnsignedInt)*c;
			h *= 16777619u;
		}
		h ^= (UnsignedInt)size * 2u + ( bold ? 1u : 0u );
		h *= 16777619u;
		return h;
	}

	//-----------------------------------------------------------------------------------------------
	Look lookOf( Int style )
	{
		Look l;
		if( style == TiberiumSettings::STYLE_NOD )
		{
			l.accent = GameMakeColor( 255, 74, 61, 255 );			l.accentDim = GameMakeColor( 138, 42, 34, 255 );
			l.hi = GameMakeColor( 255, 210, 122, 255 );				l.text = GameMakeColor( 255, 230, 223, 255 );
			l.textDim = GameMakeColor( 201, 154, 144, 255 );	l.fill = GameMakeColor( 42, 11, 9, 255 );
			l.fillOn = GameMakeColor( 106, 26, 20, 255 );			l.stripe = GameMakeColor( 63, 18, 15, 255 );
			l.stripeOn = GameMakeColor( 138, 38, 29, 255 );		l.panel = GameMakeColor( 30, 7, 6, 238 );
			l.grid = GameMakeColor( 255, 74, 61, 20 );				l.shade = GameMakeColor( 10, 3, 3, 247 );
		}
		else
		{
			l.accent = GameMakeColor( 63, 210, 255, 255 );		l.accentDim = GameMakeColor( 42, 127, 160, 255 );
			l.hi = GameMakeColor( 242, 193, 78, 255 );				l.text = GameMakeColor( 216, 241, 255, 255 );
			l.textDim = GameMakeColor( 143, 182, 201, 255 );	l.fill = GameMakeColor( 11, 39, 64, 255 );
			l.fillOn = GameMakeColor( 26, 74, 114, 255 );			l.stripe = GameMakeColor( 18, 58, 92, 255 );
			l.stripeOn = GameMakeColor( 42, 100, 148, 255 );	l.panel = GameMakeColor( 6, 22, 40, 238 );
			l.grid = GameMakeColor( 63, 210, 255, 20 );				l.shade = GameMakeColor( 5, 9, 14, 247 );
		}
		return l;
	}

	//-----------------------------------------------------------------------------------------------
	// Tiberium Project @feature (11.32) the menus' text scale (ScopedTextScale), and the texts a menu screen drew (its audit)
	static Real s_textScale = 1.0f;
	struct DrawnText
	{
		Int x, y, w, h;
		Bool clipped;				///< did not fit its room even at the size given
		Int layer;					///< 0, and one more under each cover drawn over the screen
		AsciiString text;
	};
	static std::vector<DrawnText> s_drawn;
	static Int s_layer = 0;
	static Int s_pass = 0;						///< a menu screen's drawing, one more each time (a text group's sizes are a pass's)
	static TextGroup *s_group = nullptr;	///< the group the fitted texts drawn now are of
	static Bool s_auditing = FALSE;
	static Int s_scopes = 0;					///< the text scales in force, one in another
	static Real s_drawnScale = 1.0f;		///< the scale the last menu screen was drawn at

	/** a size as drawn: times the text scale (the menus' never below 1) */
	static Int scaledSize( Int size )
	{
		return s_textScale <= 1.0f ? size : max( size, (Int)( size * s_textScale + 0.5f ) );
	}

	/** a text's string in a size in pixels as given (no scale), made once and kept until freeTexts() */
	static DisplayString *rawTextOf( const UnicodeString &text, Int size, Bool bold )
	{
		const UnsignedInt key = textHash( text, size, bold );
		typedef std::unordered_multimap<UnsignedInt, size_t>::const_iterator Found;
		const std::pair<Found, Found> found = s_textIndex.equal_range( key );
		for( Found it = found.first; it != found.second; ++it )
		{
			const TextEntry &have = s_texts[it->second];
			if( have.size == size && have.bold == bold && have.text.compare( text ) == 0 )
				return have.string;
		}
		TextEntry e;
		e.text = text;
		e.size = size;
		e.bold = bold;
		e.string = TheDisplayStringManager->newDisplayString();
		if( e.string != nullptr )
		{
			e.string->setFont( TheFontLibrary->getFont( AsciiString( "Arial" ), size, bold ) );
			e.string->setText( text );
		}
		s_texts.push_back( e );
		s_textIndex.insert( std::make_pair( key, s_texts.size() - 1 ) );
		return e.string;
	}

	/** a drawn text noted for the audit, while a menu screen draws */
	static void noteDrawn( const UnicodeString &text, Int x, Int y, DisplayString *s, Bool clipped )
	{
		if( !s_auditing || s == nullptr )
			return;
		DrawnText d;
		d.x = x;
		d.y = y;
		d.w = s->getWidth();
		d.h = s->getFont() != nullptr ? s->getFont()->height : 0;
		d.clipped = clipped;
		d.layer = s_layer;
		d.text.translate( text );
		s_drawn.push_back( d );
	}

	/** a text's string in a size times the text scale, made once and kept until freeTexts() */
	DisplayString *textOf( const UnicodeString &text, Int size, Bool bold )
	{
		return rawTextOf( text, scaledSize( size ), bold );
	}

	DisplayString *textOf( const char *text, Int size, Bool bold )
	{
		UnicodeString u;
		u.translate( AsciiString( text ) );
		return textOf( u, size, bold );
	}

	void freeTexts()
	{
		for( size_t i = 0; i < s_texts.size(); ++i )
			if( s_texts[i].string != nullptr && TheDisplayStringManager != nullptr )
				TheDisplayStringManager->freeDisplayString( s_texts[i].string );
		s_texts.clear();
		s_textIndex.clear();
	}

	Int widthOf( const char *text, Int size, Bool bold )
	{
		DisplayString *s = textOf( text, size, bold );
		return s != nullptr ? s->getWidth() : 0;
	}

	Int widthOf( const UnicodeString &text, Int size, Bool bold )
	{
		DisplayString *s = textOf( text, size, bold );
		return s != nullptr ? s->getWidth() : 0;
	}

	void drawText( const char *text, Int size, Bool bold, Int x, Int y, Color color )
	{
		UnicodeString u;
		u.translate( AsciiString( text ) );
		drawText( u, size, bold, x, y, color );
	}

	void drawText( const UnicodeString &text, Int size, Bool bold, Int x, Int y, Color color )
	{
		DisplayString *s = textOf( text, size, bold );
		if( s != nullptr )
		{
			s->draw( x, y, color, GameMakeColor( 0, 0, 0, 160 ) );
			noteDrawn( text, x, y, s, FALSE );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** Tiberium Project @feature (11.32) does a text at a size in pixels fit w by h (0: no limit that way) */
	static Bool fitsAt( const UnicodeString &text, Int px, Bool bold, Int w, Int h )
	{
		DisplayString *s = rawTextOf( text, px, bold );
		if( s == nullptr )
			return TRUE;
		return ( w <= 0 || s->getWidth() <= w ) && ( h <= 0 || s->getFont() == nullptr || s->getFont()->height <= h );
	}

	Int fitSize( const UnicodeString &text, Int size, Bool bold, Int w, Int h )
	{
		const Int top = scaledSize( size );
		if( top <= size || fitsAt( text, top, bold, w, h ) )
			return top;
		// the largest between the size given and the scale's that fits (the size given when none does)
		Int lo = size, hi = top - 1, best = size;
		while( lo <= hi )
		{
			const Int mid = ( lo + hi ) / 2;
			if( fitsAt( text, mid, bold, w, h ) )
			{
				best = mid;
				lo = mid + 1;
			}
			else
				hi = mid - 1;
		}
		return best;
	}

	Int fitSize( const char *text, Int size, Bool bold, Int w, Int h )
	{
		UnicodeString u;
		u.translate( AsciiString( text ) );
		return fitSize( u, size, bold, w, h );
	}

	/** a text at a size in pixels on one line, cut short with dots where it is wider than width */
	static void drawCut( const UnicodeString &text, Int px, Bool bold, Int x, Int y, Int width, Color color, Color shadow = GameMakeColor( 0, 0, 0, 160 ) )
	{
		DisplayString *whole = rawTextOf( text, px, bold );
		if( whole == nullptr )
			return;
		if( width <= 0 || whole->getWidth() <= width )
		{
			whole->draw( x, y, color, shadow );
			noteDrawn( text, x, y, whole, FALSE );
			return;
		}
		UnicodeString cut = text;
		while( cut.getLength() > 1 )
		{
			cut.removeLastChar();
			UnicodeString shown = cut;
			shown.concat( L"..." );
			DisplayString *s = rawTextOf( shown, px, bold );
			if( s != nullptr && s->getWidth() <= width )
			{
				s->draw( x, y, color, shadow );
				noteDrawn( shown, x, y, s, FALSE );
				return;
			}
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** the text on one line, cut short with dots where it is wider than the room it has */
	void drawTextIn( const UnicodeString &text, Int size, Bool bold, Int x, Int y, Int width, Color color )
	{
		drawCut( text, fitSize( text, size, bold, width, 0 ), bold, x, y, width, color );
	}

	//-----------------------------------------------------------------------------------------------
	void drawTextFit( const UnicodeString &text, Int size, Bool bold, Int x, Int y, Int w, Int h, Color color, Int place, Color shadow )
	{
		Int px = fitSize( text, size, bold, w, h );
		if( s_group != nullptr )
			px = s_group->sizeFor( px, size );
		DisplayString *s = rawTextOf( text, px, bold );
		if( s == nullptr )
			return;
		const Int tw = w > 0 ? min( w, s->getWidth() ) : s->getWidth();
		const Int th = s->getFont() != nullptr ? s->getFont()->height : 0;
		const Bool hCentre = place == TEXT_CENTRE || place == TEXT_CENTRE_TOP;
		const Bool right = place == TEXT_RIGHT_TOP || place == TEXT_RIGHT_MIDDLE;
		const Bool vMiddle = place == TEXT_CENTRE || place == TEXT_LEFT_MIDDLE || place == TEXT_RIGHT_MIDDLE;
		const Int dx = w > 0 ? ( hCentre ? ( w - tw ) / 2 : ( right ? w - tw : 0 ) ) : ( hCentre ? -tw / 2 : ( right ? -tw : 0 ) );
		const Int dy = vMiddle && h > 0 ? ( h - th ) / 2 : 0;
		const size_t before = s_drawn.size();
		drawCut( text, px, bold, x + dx, y + dy, w, color, shadow );
		if( s_auditing && h > 0 && th > h && s_drawn.size() > before )
			s_drawn.back().clipped = TRUE;
	}

	void drawTextFit( const char *text, Int size, Bool bold, Int x, Int y, Int w, Int h, Color color, Int place, Color shadow )
	{
		UnicodeString u;
		u.translate( AsciiString( text ) );
		drawTextFit( u, size, bold, x, y, w, h, color, place, shadow );
	}

	//-----------------------------------------------------------------------------------------------
	/** a field of a form: a flat box with its text; one that opens a list has a mark at its right end */
	void drawField( const Look &l, Int x, Int y, Int w, Int h, Real u, const UnicodeString &text, Int size, Bool hover, Bool dim, Bool list )
	{
		TheDisplay->drawFillRect( x, y, w, h, hover && !dim ? l.fillOn : l.fill );
		TheDisplay->drawOpenRect( x, y, w, h, 1.0f, hover && !dim ? l.hi : l.accentDim );
		const Int pad = max( 3, (Int)( 6.0f * u ) ), mark = list && !dim ? max( 5, (Int)( 9.0f * u ) ) : 0;
		// (Tiberium Project @feature (11.32) the text held to the field: its width less the pads and mark, its height)
		Int px = fitSize( text, size, FALSE, w - 2 * pad - mark, h );
		if( s_group != nullptr )
			px = s_group->sizeFor( px, size );
		DisplayString *s = rawTextOf( text, px, FALSE );
		const Int ty = s != nullptr && s->getFont() != nullptr ? y + ( h - s->getFont()->height ) / 2 : y;
		const size_t before = s_drawn.size();
		drawCut( text, px, FALSE, x + pad, ty, w - 2 * pad - mark, dim ? l.textDim : l.text );
		if( s_auditing && s != nullptr && s->getFont() != nullptr && s->getFont()->height > h && s_drawn.size() > before )
			s_drawn.back().clipped = TRUE;
		if( mark > 0 )
		{
			// a small arrow head pointing down
			const Int mx = x + w - pad - mark / 2, my = y + h / 2 - mark / 4;
			TheDisplay->drawLine( mx - mark / 2, my, mx, my + mark / 2, 1.0f, hover ? l.hi : l.accent );
			TheDisplay->drawLine( mx, my + mark / 2, mx + mark / 2, my, 1.0f, hover ? l.hi : l.accent );
		}
	}

	//-----------------------------------------------------------------------------------------------
	/** the text broken at its spaces to fit a width at a size in pixels; drawn when draw; returns the height it took */
	static Int wrapAt( const char *text, Int px, Bool bold, Int x, Int y, Int width, Color color, Bool draw )
	{
		// (a font's letters are not as wide on every machine: what fits one line here need not there)
		AsciiString line, word;
		Int used = 0;
		const char *c = text;
		for( ;; )
		{
			if( *c != 0 && *c != ' ' )
			{
				word.concat( *c++ );
				continue;
			}
			AsciiString longer = line;
			if( longer.isNotEmpty() && word.isNotEmpty() )
				longer.concat( ' ' );
			longer.concat( word );
			UnicodeString ul;
			ul.translate( longer );
			DisplayString *ls = rawTextOf( ul, px, bold );
			if( line.isNotEmpty() && ls != nullptr && ls->getWidth() > width )
			{
				UnicodeString u;
				u.translate( line );
				DisplayString *s = rawTextOf( u, px, bold );
				if( s != nullptr )
				{
					if( draw )
					{
						s->draw( x, y + used, color, GameMakeColor( 0, 0, 0, 160 ) );
						noteDrawn( u, x, y + used, s, FALSE );
					}
					used += s->getFont()->height + 2;
				}
				line = word;
			}
			else
				line = longer;
			word.clear();
			if( *c == 0 )
				break;
			++c;
		}
		if( line.isNotEmpty() )
		{
			UnicodeString u;
			u.translate( line );
			DisplayString *s = rawTextOf( u, px, bold );
			if( s != nullptr )
			{
				if( draw )
				{
					s->draw( x, y + used, color, GameMakeColor( 0, 0, 0, 160 ) );
					noteDrawn( u, x, y + used, s, FALSE );
				}
				used += s->getFont()->height + 2;
			}
		}
		return used;
	}

	Int drawWrapped( const char *text, Int size, Bool bold, Int x, Int y, Int width, Color color, Int maxHeight )
	{
		// (Tiberium Project @feature (11.32) the size held to the height there is, never under the size given)
		Int px = scaledSize( size );
		if( maxHeight > 0 && px > size && wrapAt( text, px, bold, x, y, width, color, FALSE ) > maxHeight )
		{
			Int lo = size, hi = px - 1;
			px = size;
			while( lo <= hi )
			{
				const Int mid = ( lo + hi ) / 2;
				if( wrapAt( text, mid, bold, x, y, width, color, FALSE ) <= maxHeight )
				{
					px = mid;
					lo = mid + 1;
				}
				else
					hi = mid - 1;
			}
		}
		const Int used = wrapAt( text, px, bold, x, y, width, color, TRUE );
		if( s_auditing && maxHeight > 0 && used > maxHeight && !s_drawn.empty() )
			s_drawn.back().clipped = TRUE;
		return used;
	}

	//-----------------------------------------------------------------------------------------------
	/** C&C4's menu button, clean: a striped bar standing on a foot under each end */
	void drawButton( const Look &l, Int x, Int y, Int w, Int h, Real u, const char *text, Int size, Bool on, Bool hover, Bool dim )
	{
		const Int foot = max( 3, (Int)( 6.0f * u ) ), footW = max( 10, (Int)( 26.0f * u ) ), cut = max( 4, (Int)( 8.0f * u ) );
		const Int body = h - foot;
		TheDisplay->drawFillRect( x, y, w, body, on ? l.fillOn : l.fill );
		const Int pitch = max( 3, (Int)( 4.0f * u ) );
		for( Int sy = y + pitch - 1; sy < y + body; sy += pitch )
			TheDisplay->drawLine( x + 1, sy, x + w - 1, sy, 1.0f, on ? l.stripeOn : l.stripe );
		TheDisplay->drawFillRect( x, y + body, footW, foot, on ? l.fillOn : l.fill );
		TheDisplay->drawFillRect( x + w - footW, y + body, footW, foot, on ? l.fillOn : l.fill );
		const Color edge = on || hover ? l.hi : ( dim ? l.accentDim : l.accent );
		const Real lw = on ? 2.0f : 1.0f;
		TheDisplay->drawLine( x, y, x + w, y, lw, edge );
		TheDisplay->drawLine( x + w, y, x + w, y + h, lw, edge );
		TheDisplay->drawLine( x + w, y + h, x + w - footW, y + h, lw, edge );
		TheDisplay->drawLine( x + w - footW, y + h, x + w - footW - cut, y + body, lw, edge );
		TheDisplay->drawLine( x + w - footW - cut, y + body, x + footW + cut, y + body, lw, edge );
		TheDisplay->drawLine( x + footW + cut, y + body, x + footW, y + h, lw, edge );
		TheDisplay->drawLine( x + footW, y + h, x, y + h, lw, edge );
		TheDisplay->drawLine( x, y + h, x, y, lw, edge );
		// (Tiberium Project @feature (11.32) the text held to the bar: its width less a cut at each end, its height; a text
		// wider than that at the size given across the whole bar, as it was always drawn)
		UnicodeString label;
		label.translate( AsciiString( text ) );
		Int room = w - 2 * cut;
		if( !fitsAt( label, size, TRUE, room, 0 ) )
			room = w;
		drawTextFit( label, size, TRUE, x + ( w - room ) / 2, y, room, body, dim && !on && !hover ? l.textDim : l.text, TRUE );
	}

	//-----------------------------------------------------------------------------------------------
	/** C&C4's menu frame, clean: two outlines, a raised tab on its top edge, a nick in each side, a grid inside */
	void drawFrame( const Look &l, Int x, Int y, Int w, Int h, Real u )
	{
		TheDisplay->drawFillRect( x, y, w, h, l.panel );
		const Int cell = max( 12, (Int)( 40.0f * u ) );
		for( Int gx = x + cell; gx < x + w; gx += cell )
			TheDisplay->drawLine( gx, y + 1, gx, y + h - 1, 1.0f, l.grid );
		for( Int gy = y + cell; gy < y + h; gy += cell )
			TheDisplay->drawLine( x + 1, gy, x + w - 1, gy, 1.0f, l.grid );
		const Int in = max( 3, (Int)( 5.0f * u ) );
		TheDisplay->drawOpenRect( x + in, y + in, w - 2 * in, h - 2 * in, 1.0f, l.accentDim );
		// the outline, its top edge stepping up over a tab in the middle
		const Int tabW = w / 3, tabH = max( 4, (Int)( 7.0f * u ) ), slope = tabH + max( 2, (Int)( 3.0f * u ) );
		const Int t0 = x + ( w - tabW ) / 2, t1 = t0 + tabW;
		TheDisplay->drawLine( x, y, t0 - slope, y, 2.0f, l.accent );
		TheDisplay->drawLine( t0 - slope, y, t0, y - tabH, 2.0f, l.accent );
		TheDisplay->drawLine( t0, y - tabH, t1, y - tabH, 2.0f, l.accent );
		TheDisplay->drawLine( t1, y - tabH, t1 + slope, y, 2.0f, l.accent );
		TheDisplay->drawLine( t1 + slope, y, x + w, y, 2.0f, l.accent );
		TheDisplay->drawFillRect( t0, y - tabH + 2, tabW, max( 2, tabH - 3 ), l.accent );
		TheDisplay->drawLine( x + w, y, x + w, y + h, 2.0f, l.accent );
		TheDisplay->drawLine( x + w, y + h, x, y + h, 2.0f, l.accent );
		TheDisplay->drawLine( x, y + h, x, y, 2.0f, l.accent );
		const Int nick = max( 3, (Int)( 6.0f * u ) );
		TheDisplay->drawLine( x - nick, y + h / 3, x - nick, y + 2 * h / 3, 2.0f, l.accentDim );
		TheDisplay->drawLine( x + w + nick, y + h / 3, x + w + nick, y + 2 * h / 3, 2.0f, l.accentDim );
	}

	//-----------------------------------------------------------------------------------------------
	/** a whole screen's ground: Zero Hour's menu map darkened, a line all round, a bright bar in its top edge, ticks
		down both sides, the screen's name top left */
	void drawBackdrop( const Look &l, Int ox, Int oy, Real u, Int sw, Int sh, const char *title, Int alpha )
	{
		#define BX( v ) ( ox + (Int)( ( v ) * u ) )
		#define BY( v ) ( oy + (Int)( ( v ) * u ) )
		#define BS( v ) ( (Int)( ( v ) * u ) )
		TheDisplay->drawFillRect( 0, 0, sw, sh, ( l.shade & 0x00FFFFFF ) | ( (UnsignedInt)alpha << 24 ) );
		TheDisplay->drawOpenRect( BX( 14 ), BY( 12 ), BS( 1252 ), BS( 696 ), 1.0f, l.accentDim );
		TheDisplay->drawFillRect( BX( 340 ), BY( 10 ), BS( 600 ), max( 2, BS( 4 ) ), l.accent );
		for( Int ty = BY( 60 ); ty < BY( 660 ); ty += max( 4, BS( 9 ) ) )
		{
			TheDisplay->drawLine( BX( 20 ), ty, BX( 30 ), ty, 1.0f, l.accentDim );
			TheDisplay->drawLine( BX( 1250 ), ty, BX( 1260 ), ty, 1.0f, l.accentDim );
		}
		drawTextFit( title, max( 12, BS( 19.0f ) ), TRUE, BX( 34 ), BY( 26 ), BS( 296 ), BS( 32 ), l.text, TEXT_LEFT_TOP );	// (Tiberium Project 11.32: held to its corner)
		#undef BX
		#undef BY
		#undef BS
	}

	//-----------------------------------------------------------------------------------------------
	void sheetOf( Int sw, Int sh, Real *u, Int *ox, Int *oy )
	{
		const Real scale = min( sh / 720.0f, sw / 1280.0f );
		if( u != nullptr )
			*u = scale;
		if( ox != nullptr )
			*ox = ( sw - (Int)( 1280.0f * scale ) ) / 2;
		if( oy != nullptr )
			*oy = ( sh - (Int)( 720.0f * scale ) ) / 2;
	}

	//-----------------------------------------------------------------------------------------------
	Bool overStockScreen()
	{
		return TiberiumMenu::isOn() || TiberiumSkirmish::isOn();
	}

	//-----------------------------------------------------------------------------------------------
	// Tiberium Project @feature (11.32) the menus' text scale
	ScopedTextScale::ScopedTextScale( Real scale )
	{
		m_before = s_textScale;
		s_textScale = max( 1.0f, scale );
		// (a screen's texts noted from its start: the screen drawn last, the one on top, is the one audited; a scale in
		// another's adds to its texts)
		if( s_scopes++ == 0 )
		{
			++s_pass;
			s_drawnScale = s_textScale;
			s_drawn.clear();
			s_layer = 0;
			s_auditing = TRUE;
		}
	}

	ScopedTextScale::~ScopedTextScale()
	{
		s_textScale = m_before;
		if( --s_scopes <= 0 )
		{
			s_scopes = 0;
			s_auditing = FALSE;
		}
	}

	Real getTextScale()
	{
		return s_textScale;
	}

	//-----------------------------------------------------------------------------------------------
	// Tiberium Project @feature (11.32) texts of one kind drawn at one size
	TextGroup::TextGroup() : m_last( 0 ), m_now( 0 ), m_pass( -1 )
	{
	}

	Int TextGroup::sizeFor( Int fit, Int size )
	{
		if( s_textScale <= 1.0f )
			return fit;
		if( m_pass != s_pass )
		{
			// (a new drawing: the smallest of the last one's sizes is this one's)
			m_last = m_now;
			m_now = 0;
			m_pass = s_pass;
		}
		m_now = m_now == 0 ? fit : min( m_now, fit );
		return m_last > 0 ? max( size, min( fit, m_last ) ) : fit;
	}

	ScopedTextGroup::ScopedTextGroup( TextGroup &group )
	{
		m_before = s_group;
		s_group = &group;
	}

	ScopedTextGroup::~ScopedTextGroup()
	{
		s_group = m_before;
	}

	Int widthAtPx( const char *text, Int px, Bool bold )
	{
		UnicodeString u;
		u.translate( AsciiString( text ) );
		DisplayString *s = rawTextOf( u, px, bold );
		return s != nullptr ? s->getWidth() : 0;
	}

	Int heightAtPx( Int px, Bool bold )
	{
		GameFont *font = TheFontLibrary != nullptr ? TheFontLibrary->getFont( AsciiString( "Arial" ), px, bold ) : nullptr;
		return font != nullptr ? font->height : px;
	}

	void drawTextPx( const char *text, Int px, Bool bold, Int x, Int y, Color color )
	{
		UnicodeString u;
		u.translate( AsciiString( text ) );
		DisplayString *s = rawTextOf( u, px, bold );
		if( s != nullptr )
		{
			s->draw( x, y, color, GameMakeColor( 0, 0, 0, 160 ) );
			noteDrawn( u, x, y, s, FALSE );
		}
	}

	//-----------------------------------------------------------------------------------------------
	void coverTexts()
	{
		if( s_auditing )
			++s_layer;
	}

	//-----------------------------------------------------------------------------------------------
	void auditTexts( char *buffer, Int size )
	{
		if( buffer == nullptr || size <= 0 )
			return;
		const Int sw = TheDisplay != nullptr ? TheDisplay->getWidth() : 0, sh = TheDisplay != nullptr ? TheDisplay->getHeight() : 0;
		Int over = 0, off = 0, clipped = 0;
		std::string found;
		for( size_t i = 0; i < s_drawn.size(); ++i )
		{
			const DrawnText &a = s_drawn[i];
			if( a.clipped )
			{
				++clipped;
				found += std::string( " '" ) + a.text.str() + "' not fitting;";
			}
			if( a.x < 0 || a.y < 0 || a.x + a.w > sw || a.y + a.h > sh )
			{
				++off;
				found += std::string( " '" ) + a.text.str() + "' off the screen;";
			}
			for( size_t j = i + 1; j < s_drawn.size(); ++j )
			{
				const DrawnText &b = s_drawn[j];
				if( a.layer == b.layer && a.w > 0 && b.w > 0 && a.x < b.x + b.w && b.x < a.x + a.w && a.y < b.y + b.h && b.y < a.y + a.h )
				{
					++over;
					if( over <= 12 )
						found += std::string( " '" ) + a.text.str() + "' over '" + b.text.str() + "';";
				}
			}
		}
		snprintf( buffer, size, "%d texts at %d%%, %d over another, %d off the screen, %d not fitting (%d strings kept)%s", (int)s_drawn.size(),
			(int)( s_drawnScale * 100.0f + 0.5f ), (int)over, (int)off, (int)clipped, (int)s_texts.size(), found.c_str() );
	}
}
