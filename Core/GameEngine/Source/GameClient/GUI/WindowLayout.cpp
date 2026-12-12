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

// FILE: WindowLayout.cpp /////////////////////////////////////////////////////////////////////////
// Created:    Colin Day, September 2001
// Desc:       Layouts for grouping windows together
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////
#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/WindowLayout.h"
#include "GameClient/Shell.h"
#include "GameClient/GameWindowManager.h"
#include "GameClient/Gadget.h"
#include "GameClient/GameFont.h"

// PUBLIC FUNCTIONS ///////////////////////////////////////////////////////////////////////////////
//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
WindowLayout::WindowLayout()
{
	m_filenameString.set("EmptyLayout");

	m_windowList = nullptr;
	m_windowTail = nullptr;
	m_windowCount = 0;

	m_hidden = FALSE;

	m_init = nullptr;
	m_update = nullptr;
	m_shutdown = nullptr;

}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
WindowLayout::~WindowLayout()
{

	//
	// it is the users responsibility to remove windows from the layout before destroying the
	// layout itself.  This allows for maximum flexibility of the window layouts and you can
	// use them in any you see fit, as long as they are clean when they go away
	//
	DEBUG_ASSERTCRASH( m_windowList == nullptr, ("Window layout being destroyed still has window references") );
	DEBUG_ASSERTCRASH( m_windowTail == nullptr, ("Window layout being destroyed still has window references") );

}

//-------------------------------------------------------------------------------------------------
/** Set the hidden/visible status of all the windows in this layout */
//-------------------------------------------------------------------------------------------------
void WindowLayout::hide( Bool hide )
{
	GameWindow *window;

	// hide or unhide all windows in this layout
	for( window = m_windowList; window; window = window->winGetNextInLayout() )
	{

		window->winHide( hide );

	}

	// save the new visible state of the system
	m_hidden = hide;

}

//-------------------------------------------------------------------------------------------------
/** Add window to this layout */
//-------------------------------------------------------------------------------------------------
void WindowLayout::addWindow( GameWindow *window )
{
	GameWindow *win = findWindow( window );

	// only add window if window is not in this layout already
	if( win == nullptr )
	{

		DEBUG_ASSERTCRASH( window->winGetNextInLayout() == nullptr,
											 ("NextInLayout should be null before adding") );
		DEBUG_ASSERTCRASH( window->winGetPrevInLayout() == nullptr,
											 ("PrevInLayout should be null before adding") );

		window->winSetPrevInLayout( nullptr );
		window->winSetNextInLayout( m_windowList );
		if( m_windowList )
			m_windowList->winSetPrevInLayout( window );
		m_windowList = window;

		// set layout into window
		window->winSetLayout( this );

		// if no tail pointer, this is it
		if( m_windowTail == nullptr )
			m_windowTail = window;

		// we gots another window now
		m_windowCount++;

	}

}

//-------------------------------------------------------------------------------------------------
/** Remove window from this layout */
//-------------------------------------------------------------------------------------------------
void WindowLayout::removeWindow( GameWindow *window )
{
	GameWindow *win = findWindow( window );

	// can't remove window unless it's really part of this layout
	if( win )
	{
		GameWindow *prev, *next;

		prev = win->winGetPrevInLayout();
		next = win->winGetNextInLayout();

		if( next )
			next->winSetPrevInLayout( prev );
		if( prev )
			prev->winSetNextInLayout( next );
		else
			m_windowList = next;

		// set window as having no layout info
		win->winSetLayout( nullptr );
		win->winSetNextInLayout( nullptr );
		win->winSetPrevInLayout( nullptr );

		// if we removed the tail, set the new tail
		if( m_windowTail == win )
			m_windowTail = prev;

		// we lost one sir!
		m_windowCount--;

	}

}

//-------------------------------------------------------------------------------------------------
/** Destroy all the windows in a layout */
//-------------------------------------------------------------------------------------------------
void WindowLayout::destroyWindows()
{
	GameWindow *window;

	while( (window = getFirstWindow()) != nullptr )
	{

		// remove window from this layout
		removeWindow( window );

		// destroy window in window system
		TheWindowManager->winDestroy( window );

	}

}

//-------------------------------------------------------------------------------------------------
/** Create the windows using the .wnd file script and load all windows into
	* this layout */
//-------------------------------------------------------------------------------------------------
WindowLayoutTextScaleFunc TheWindowLayoutTextScale = nullptr;	///< Tiberium Project (11.32)

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (11.32) the menu text scale on a window and, where it is no gadget (a container), on its
	children */
//-------------------------------------------------------------------------------------------------
static void setTextScaleOf( GameWindow *window, Real scale )
{
	if( window == nullptr )
		return;
	window->winSetTextScale( scale );
	// (a tab control's panes hold windows of their own)
	if( ( window->winGetStyle() & ( GWS_GADGET_WINDOW & ~GWS_TAB_CONTROL ) ) != 0 )
		return;
	for( GameWindow *child = window->winGetChild(); child != nullptr; child = child->winGetNext() )
		setTextScaleOf( child, scale );
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (11.32) the lists, combo boxes and entry fields a window holds, of a kind and font, at one
	size under the text scale: the least any of them took (a row of slots a pixel taller would take a size more) */
//-------------------------------------------------------------------------------------------------
static void evenFieldsOf( GameWindow *window )
{
	if( window == nullptr )
		return;
	static const UnsignedInt kinds[3] = { GWS_SCROLL_LISTBOX, GWS_COMBO_BOX, GWS_ENTRY_FIELD };
	for( Int k = 0; k < 3; ++k )
	{
		for( GameWindow *first = window->winGetChild(); first != nullptr; first = first->winGetNext() )
		{
			if( !BitIsSet( first->winGetStyle(), kinds[k] ) || first->winGetBaseFont() == nullptr || first->winGetFont() == nullptr )
				continue;
			Int least = first->winGetFont()->pointSize;
			for( GameWindow *other = window->winGetChild(); other != nullptr; other = other->winGetNext() )
				if( BitIsSet( other->winGetStyle(), kinds[k] ) && other->winGetBaseFont() == first->winGetBaseFont() && other->winGetFont() != nullptr )
					least = min( least, other->winGetFont()->pointSize );
			for( GameWindow *other = window->winGetChild(); other != nullptr; other = other->winGetNext() )
				if( BitIsSet( other->winGetStyle(), kinds[k] ) && other->winGetBaseFont() == first->winGetBaseFont() )
					other->winSetTextFontSize( least );
		}
	}
	if( ( window->winGetStyle() & ( GWS_GADGET_WINDOW & ~GWS_TAB_CONTROL ) ) != 0 )
		return;
	for( GameWindow *child = window->winGetChild(); child != nullptr; child = child->winGetNext() )
		evenFieldsOf( child );
}

Bool WindowLayout::load( AsciiString filename )
{

	// sanity
	if( filename.isEmpty() )
		return FALSE;

	//
	// when we create new windows they are always placed on the top
	// of the window stack.  The load layout from script will return the
	// FIRST window loaded from the script, if we traverse from the head of
	// the window list till we see that window returned from the layout
	// loader, that will be all the root windows loaded from the .wnd file
	//
	GameWindow *target;
	WindowLayoutInfo info;

	target = TheWindowManager->winCreateFromScript( filename, &info );
	if( target == nullptr )
	{

		DEBUG_ASSERTCRASH( target, ("WindowLayout::load - Failed to load layout") );
		DEBUG_LOG(( "WindowLayout::load - Unable to load layout file '%s'", filename.str() ));
		return FALSE;

	}

	//
	// add windows loaded from .wnd file to the layout, via info.windows.
	//
	std::list<GameWindow *>::iterator it;
	for (it = info.windows.begin(); it != info.windows.end(); ++it)
	{
		// add window to this layout
		addWindow( *it );
	}

	/* MDC - can't do this, as modal windows will be at the head...
	//
	// add windows loaded from .wnd file to the layout, note we start at
	// target and go backwards as the layout->addWindow() puts at top
	// of list and will therefore reverse the order
	//
	GameWindow *window;
	for( window = target; window; window = window->winGetPrev() )
	{

		// add window to this layout
		addWindow( window );

	}
	*/

	// Tiberium Project @feature (11.32) the menu text scale, where one is set for this layout: on each window that has
	// text of its own and the containers holding them (a gadget's own parts take its font), before the screen's init
	// fills its lists
	if( TheWindowLayoutTextScale != nullptr )
	{
		const Real scale = TheWindowLayoutTextScale( filename );
		if( scale > 1.0f )
		{
			for( it = info.windows.begin(); it != info.windows.end(); ++it )
				setTextScaleOf( *it, scale );
			for( it = info.windows.begin(); it != info.windows.end(); ++it )
				evenFieldsOf( *it );
		}
	}

	// copy filename
	m_filenameString = filename;

	// assign script info to the layout
	setInit( info.init );
	setUpdate( info.update );
	setShutdown( info.shutdown );

	return TRUE;  // success

}

//-------------------------------------------------------------------------------------------------
/** Bring all windows in this layout forward */
//-------------------------------------------------------------------------------------------------
void WindowLayout::bringForward()
{

	//
	// loop through all our windows and bring each of them to the top of
	// the window stack, note that we are getting a prev pointer because the
	// action of bringing a window to the top of the stack does detach it
	// from the window list and the layout window list ... it is then
	// re-attached at the top.  Also note, to preserve the ordering of
	// the windows we pull from the tail and add to the top
	//
	GameWindow *window, *prev;
	Int countLeft = m_windowCount;

	for( window = m_windowTail; countLeft; window = prev )
	{

		DEBUG_ASSERTCRASH( window, ("Must have window: m_windowCount is off") );
		prev = window->winGetPrevInLayout();
		window->winBringToTop();
		countLeft--;

	}

}


// PRIVATE FUNCTIONS //////////////////////////////////////////////////////////////////////////////
//-------------------------------------------------------------------------------------------------
/** Find window within this layout */
//-------------------------------------------------------------------------------------------------
GameWindow *WindowLayout::findWindow( GameWindow *window )
{
	GameWindow *win;

	for( win = m_windowList; win; win = win->winGetNextInLayout() )
		if( win == window )
			return win;

	return nullptr;  // window not found

}
