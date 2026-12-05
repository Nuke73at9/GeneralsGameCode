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

// FILE: TiberiumMinimap.cpp //////////////////////////////////////////////////////////////////////
// Tiberium Project @feature C&C4's minimap (see TiberiumMinimap.h)
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/TiberiumMinimap.h"

#include "Common/GameUtility.h"
#include "Common/GlobalData.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "Common/Radar.h"
#include "Common/ThingTemplate.h"
#include "GameClient/ControlBar.h"
#include "GameClient/Display.h"
#include "GameClient/Drawable.h"
#include "GameClient/Image.h"
#include "GameClient/Line2D.h"
#include "GameLogic/GameLogic.h"
#include "GameLogic/Module/ContainModule.h"
#include "GameLogic/Module/TiberiumZoneNodeUpdate.h"
#include "GameLogic/Object.h"
#include "GameLogic/PartitionManager.h"
#include "GameLogic/TerrainLogic.h"
#include "GameLogic/TiberiumStart.h"
#include "GameLogic/TiberiumZones.h"
#include "Lib/RGBColor.h"
#include "WWMath/wwmath.h"

#include <algorithm>
#include <stdio.h>
#include <string.h>
#include <string>
#include <vector>

namespace
{
	const Real C4_MINIMAP_SIDE = 392.0f;		///< C&C4's minimap across at 1440 lines (the 21 Nov GDI recording)
	const Real ICON_SCALE_LEAST = 0.7f;			///< icons at no less than this of their size (at 720 lines C&C4's would be 47%)
	const Int MOST_NUMBERS = 9;							///< the nodes' numbers looked for (C&C4's maps have up to 5)
	const UnsignedInt FIND_EVERY = 5;				///< frames between looks for the objects drawn as icons (a new one waits no longer)

	// C&C4's ping as the 21 Nov GDI recording shows it (10 frames a second; the minimap 392 pixels across): a flash 75
	// across that dies in a third of a second, a ring 47 across of four arcs about 4 thick, a dot 15 across, four ticks
	// about 9 long that close in from beyond the ring to the dot and out again in 0.8 s, turning as they go
	const Real PING_RING = 23.0f;
	const Real PING_RING_THICK = 4.0f;
	const Real PING_DOT = 7.0f;
	const Real PING_FLASH = 37.0f;
	const Real PING_FLASH_TIME = 0.35f;
	const Real PING_TICK = 9.0f;
	const Real PING_TICK_CYCLE = 0.8f;

	enum Side { SIDE_OWN, SIDE_ALLY, SIDE_ENEMY, SIDE_NEUTRAL, SIDE_COUNT };

	struct Marked
	{
		ObjectID id;
		const Image *image;
		Int number;			///< a zone's node's (0: none)
		Bool node;			///< a zone's node: drawn whatever the fog
	};

	std::vector<Marked> s_marked;					///< the objects drawn as icons, found every FIND_EVERY frames
	UnsignedInt s_markedFrame = 0xFFFFFFFF;
	std::vector<ObjectID> s_nodes;				///< the zones' nodes, in the map's order
	std::vector<ObjectID> s_watched;			///< every node (the zones' and the towers'), for its alerts
	std::vector<Int> s_holders;						///< each watched one's holder when last looked at (-1: nobody's)
	Bool s_holdersKnown = FALSE;
	std::vector<ObjectID> s_crawlers;			///< the viewer's side's Crawlers (its own, its allies') seen alive
	Int s_crawlersViewer = -1;						///< whose side they are (the viewer's player index)
	const Image *s_numbers[ MOST_NUMBERS + 1 ];
	Bool s_numbersFound = FALSE;
	const Image *s_garrison = nullptr;
	Bool s_garrisonFound = FALSE;

	/// the zones' fill as the viewer sees it (zonesChanged): each zone's colour, and the held towers' circles
	struct Circle
	{
		Real x, y, r2;
		Color color;
	};
	std::vector<Color> s_zoneFill;
	std::vector<Circle> s_circles;

	/// what was drawn (the test's log): the squares and the icons by side, the numbers, the pings
	struct Drawn
	{
		Int dots[ SIDE_COUNT ];
		Int icons[ SIDE_COUNT ];
		Int numbers;
		Int pings;
		Int ulX, ulY, lrX, lrY, side;
		UnsignedInt frame;
	};
	Drawn s_drawing;
	Drawn s_drawn;

	//-----------------------------------------------------------------------------------------------
	Player *viewer()
	{
		return rts::getObservedOrLocalPlayer_Safe();
	}

	Side sideOf( const Player *owner, const Player *me )
	{
		if( owner == nullptr || me == nullptr )
			return SIDE_NEUTRAL;
		if( owner == me )
			return SIDE_OWN;
		switch( me->getRelationship( owner->getDefaultTeam() ) )
		{
			case ALLIES: return SIDE_ALLY;
			case ENEMIES: return SIDE_ENEMY;
			default: return SIDE_NEUTRAL;
		}
	}

	Side sideOf( const Object *obj, const Player *me )
	{
		const Player *owner = obj->getControllingPlayer();
		if( owner == nullptr || me == nullptr )
			return SIDE_NEUTRAL;
		if( owner == me )
			return SIDE_OWN;
		switch( me->getRelationship( obj->getTeam() ) )
		{
			case ALLIES: return SIDE_ALLY;
			case ENEMIES: return SIDE_ENEMY;
			default: return SIDE_NEUTRAL;
		}
	}

	Color sideColor( Side side )
	{
		switch( side )
		{
			case SIDE_OWN: return TheGlobalData->m_minimapOwnColor;
			case SIDE_ALLY: return TheGlobalData->m_minimapAllyColor;
			case SIDE_ENEMY: return TheGlobalData->m_minimapEnemyColor;
			default: return TheGlobalData->m_minimapNeutralColor;
		}
	}

	/// an object's colour: its side's; an observer looking at no one player sees each player's own colour
	Color colorOf( const Object *obj, const Player *me, Side side )
	{
		if( me != nullptr && me->isPlayerObserver() )
		{
			const Player *owner = obj->getControllingPlayer();
			if( owner != nullptr && owner->isPlayableSide() )
				return owner->getPlayerColor() | 0xFF000000;
			return TheGlobalData->m_minimapNeutralColor;
		}
		return sideColor( side );
	}

	Color withAlpha( Color color, Real scale )
	{
		UnsignedByte r, g, b, a;
		GameGetColorComponents( color, &r, &g, &b, &a );
		Int alpha = (Int)( a * scale + 0.5f );
		if( alpha < 0 )
			alpha = 0;
		if( alpha > 255 )
			alpha = 255;
		return GameMakeColor( r, g, b, alpha );
	}

	/// the radar's own rules (W3DRadar::canRenderObject): not hidden, not in the fog, a local-only unit only its owner's,
	/// an enemy's stealthed unit only once detected
	Bool isSeen( const Object *obj, const Player *me )
	{
		const Drawable *draw = obj->getDrawable();
		if( draw == nullptr || draw->getStealthLook() == STEALTHLOOK_INVISIBLE || draw->isDrawableEffectivelyHidden() )
			return FALSE;
		if( obj->getShroudedStatus( me->getPlayerIndex() ) > OBJECTSHROUD_PARTIAL_CLEAR )
			return FALSE;
		if( obj->getRadarPriority() == RADAR_PRIORITY_LOCAL_UNIT_ONLY && obj->getControllingPlayer() != me && me->isPlayerActive() )
			return FALSE;
		if( TheControlBar->getCurrentlyViewedPlayerRelationship( obj->getTeam() ) == ENEMIES && obj->testStatus( OBJECT_STATUS_STEALTHED )
			&& !obj->testStatus( OBJECT_STATUS_DETECTED ) && !obj->testStatus( OBJECT_STATUS_DISGUISED ) )
			return FALSE;
		return TRUE;
	}

	/// one drawn as an icon: a zone's node always; nobody's once its ground has been seen; anyone else's as the radar has it
	Bool isIconSeen( const Object *obj, const Marked &m, const Player *me, Side side )
	{
		if( m.node )
			return TRUE;
		if( side != SIDE_NEUTRAL )
			return isSeen( obj, me );
		const Drawable *draw = obj->getDrawable();
		if( draw == nullptr || draw->isDrawableEffectivelyHidden() )
			return FALSE;
		return obj->getShroudedStatus( me->getPlayerIndex() ) <= OBJECTSHROUD_FOGGED;
	}

	/// Zero Hour's blink of a stealthed one of one's own (W3DRadar::renderObjectList)
	Color blink( const Object *obj, Color color )
	{
		if( !obj->testStatus( OBJECT_STATUS_STEALTHED ) )
			return color;
		UnsignedByte r, g, b, a;
		GameGetColorComponents( color, &r, &g, &b, &a );
		const UnsignedInt framesForTransition = LOGICFRAMES_PER_SECOND;
		const UnsignedByte minAlpha = 32;
		const Real alphaScale = INT_TO_REAL( TheGameLogic->getFrame() % framesForTransition ) / ( framesForTransition / 2.0f );
		if( alphaScale > 0.0f )
			a = REAL_TO_UNSIGNEDBYTE( ( ( alphaScale - 1.0f ) * ( 255.0f - minAlpha ) ) + minAlpha );
		else
			a = REAL_TO_UNSIGNEDBYTE( ( alphaScale * ( 255.0f - minAlpha ) ) + minAlpha );
		return GameMakeColor( r, g, b, a );
	}

	//-----------------------------------------------------------------------------------------------
	/// the map's area on the screen, and a point of the world in it (as TiberiumZoneView has it)
	struct Mapping
	{
		Int ulX, ulY, lrX, lrY;
		Real loX, loY, sx, sy;

		void set( Int ulx, Int uly, Int lrx, Int lry )
		{
			ulX = ulx;
			ulY = uly;
			lrX = lrx;
			lrY = lry;
			Region3D extent;
			TheTerrainLogic->getExtent( &extent );
			loX = extent.lo.x;
			loY = extent.lo.y;
			const Real ew = max( 1.0f, extent.hi.x - extent.lo.x ), eh = max( 1.0f, extent.hi.y - extent.lo.y );
			sx = ( lrX - ulX ) / ew;
			sy = ( lrY - ulY ) / eh;
		}
		Int x( Real wx ) const { return ulX + (Int)WWMath::Floor( ( wx - loX ) * sx ); }
		Int y( Real wy ) const { return lrY - (Int)WWMath::Floor( ( wy - loY ) * sy ); }
		Bool inside( Int px, Int py ) const { return px >= ulX && px < lrX && py >= ulY && py < lrY; }
	};

	/// a square with a dark rim, cut to the map's area
	void drawSquare( const Mapping &m, Int cx, Int cy, Int size, Color color )
	{
		UnsignedByte r, g, b, a;
		GameGetColorComponents( color, &r, &g, &b, &a );
		const Color rim = GameMakeColor( 0, 0, 0, ( a * 200 ) / 255 );
		Int x0 = cx - size / 2 - 1, y0 = cy - size / 2 - 1, x1 = x0 + size + 2, y1 = y0 + size + 2;
		x0 = max( x0, m.ulX );
		y0 = max( y0, m.ulY );
		x1 = min( x1, m.lrX );
		y1 = min( y1, m.lrY );
		if( x1 <= x0 || y1 <= y0 )
			return;
		TheDisplay->drawFillRect( x0, y0, x1 - x0, y1 - y0, rim );
		Int ix0 = max( cx - size / 2, m.ulX ), iy0 = max( cy - size / 2, m.ulY );
		Int ix1 = min( cx - size / 2 + size, m.lrX ), iy1 = min( cy - size / 2 + size, m.lrY );
		if( ix1 > ix0 && iy1 > iy0 )
			TheDisplay->drawFillRect( ix0, iy0, ix1 - ix0, iy1 - iy0, color );
	}

	/// an image centred at cx, cy at a scale of its size, in a colour
	void drawIcon( const Image *image, Int cx, Int cy, Real scale, Color color )
	{
		const Int w = max( 1, (Int)( image->getImageWidth() * scale + 0.5f ) );
		const Int h = max( 1, (Int)( image->getImageHeight() * scale + 0.5f ) );
		const Int x = cx - w / 2, y = cy - h / 2;
		TheDisplay->drawImage( image, x, y, x + w, y + h, color );
	}

	/// a filled disc (rows of one pixel), cut to a region
	void drawDisc( const IRegion2D &clip, Real cx, Real cy, Real radius, Color color )
	{
		if( radius <= 0.5f )
			return;
		const Int rows = (Int)WWMath::Ceil( radius );
		for( Int dy = -rows; dy <= rows; ++dy )
		{
			const Real inside = radius * radius - (Real)( dy * dy );
			if( inside <= 0.0f )
				continue;
			const Real half = WWMath::Sqrt( inside );
			Int x0 = (Int)WWMath::Floor( cx - half + 0.5f ), x1 = (Int)WWMath::Floor( cx + half + 0.5f );
			const Int y = (Int)WWMath::Floor( cy ) + dy;
			if( y < clip.lo.y || y >= clip.hi.y )
				continue;
			x0 = max( x0, clip.lo.x );
			x1 = min( x1, clip.hi.x );
			if( x1 > x0 )
				TheDisplay->drawFillRect( x0, y, x1 - x0, 1, color );
		}
	}

	void drawClippedLine( const IRegion2D &clip, Real x0, Real y0, Real x1, Real y1, Real width, Color color )
	{
		ICoord2D a, b, ca, cb;
		a.x = (Int)WWMath::Floor( x0 + 0.5f );
		a.y = (Int)WWMath::Floor( y0 + 0.5f );
		b.x = (Int)WWMath::Floor( x1 + 0.5f );
		b.y = (Int)WWMath::Floor( y1 + 0.5f );
		IRegion2D region = clip;
		if( ClipLine2D( &a, &b, &ca, &cb, &region ) )
			TheDisplay->drawLine( ca.x, ca.y, cb.x, cb.y, width, color );
	}

	//-----------------------------------------------------------------------------------------------
	void findImages()
	{
		if( !s_numbersFound && TheMappedImageCollection != nullptr )
		{
			s_numbersFound = TRUE;
			for( Int k = 0; k <= MOST_NUMBERS; ++k )
				s_numbers[k] = nullptr;
			if( TheGlobalData->m_minimapNumbers.isNotEmpty() )
				for( Int k = 1; k <= MOST_NUMBERS; ++k )
				{
					AsciiString name;
					name.format( "%s%d", TheGlobalData->m_minimapNumbers.str(), (int)k );
					s_numbers[k] = TheMappedImageCollection->findImageByName( name );
				}
		}
		if( !s_garrisonFound && TheMappedImageCollection != nullptr )
		{
			s_garrisonFound = TRUE;
			s_garrison = TheGlobalData->m_minimapGarrisonIcon.isNotEmpty()
				? TheMappedImageCollection->findImageByName( TheGlobalData->m_minimapGarrisonIcon ) : nullptr;
		}
	}

	/// the image an object is drawn as (none: a square): its own MinimapIcon, or the garrison icon for a structure that takes one
	const Image *iconOf( const Object *obj )
	{
		const Image *image = obj->getTemplate()->getMinimapIcon();
		if( image != nullptr )
			return image;
		if( s_garrison != nullptr && obj->isKindOf( KINDOF_STRUCTURE ) && obj->getContain() != nullptr && obj->getContain()->isGarrisonable() )
			return s_garrison;
		return nullptr;
	}

	Int holderIndex( const Object *node )
	{
		const Player *holder = node->getControllingPlayer();
		return holder != nullptr && holder->isPlayableSide() ? (Int)holder->getPlayerIndex() : -1;
	}

	/// the objects drawn as icons and the zones' nodes, in the map's order (their ids: a map's objects are made in its order)
	void findMarked()
	{
		findImages();
		s_marked.clear();
		std::vector<ObjectID> nodes, watched;
		const Player *me = viewer();
		const Int viewerIndex = me != nullptr ? me->getPlayerIndex() : -1;
		if( viewerIndex != s_crawlersViewer )
		{
			s_crawlers.clear();
			s_crawlersViewer = viewerIndex;
		}
		for( Object *obj = TheGameLogic->getFirstObject(); obj != nullptr; obj = obj->getNextObject() )
		{
			if( obj->isEffectivelyDead() )
				continue;
			if( TiberiumStart::isCrawler( obj ) && std::find( s_crawlers.begin(), s_crawlers.end(), obj->getID() ) == s_crawlers.end() )
			{
				const Side side = sideOf( obj->getControllingPlayer(), me );
				if( side == SIDE_OWN || side == SIDE_ALLY )
					s_crawlers.push_back( obj->getID() );
			}
			const Bool node = TiberiumZoneNodeUpdate::claimsZone( obj );
			if( node )
				nodes.push_back( obj->getID() );
			if( TiberiumZoneNodeUpdate::isNode( obj ) )
				watched.push_back( obj->getID() );
			const Image *image = iconOf( obj );
			if( image == nullptr && !node )
				continue;
			Marked m;
			m.id = obj->getID();
			m.image = image;
			m.number = 0;
			m.node = node;
			s_marked.push_back( m );
		}
		std::sort( nodes.begin(), nodes.end() );
		s_nodes = nodes;
		std::sort( watched.begin(), watched.end() );
		if( watched != s_watched )
		{
			s_watched = watched;
			s_holders.assign( s_watched.size(), -1 );
			s_holdersKnown = FALSE;
		}
		for( size_t i = 0; i < s_marked.size(); ++i )
			if( s_marked[i].node )
			{
				const std::vector<ObjectID>::const_iterator it = std::find( s_nodes.begin(), s_nodes.end(), s_marked[i].id );
				s_marked[i].number = it != s_nodes.end() ? (Int)( it - s_nodes.begin() ) + 1 : 0;
			}
		// the nodes and the tower circles first, the Crawlers and the rest over them
		std::stable_sort( s_marked.begin(), s_marked.end(), []( const Marked &a, const Marked &b ) { return a.node && !b.node; } );
	}

	/// a node (a zone's or a tower's) taken by the viewer's side or lost by it: an alert on the radar (information; under
	/// attack), which Space goes to as to any (Zero Hour's VIEW_LAST_RADAR_EVENT: C&C4's "View last EVA event")
	void watchHolders()
	{
		const Player *me = viewer();
		if( me == nullptr || TheRadar == nullptr )
			return;
		for( size_t i = 0; i < s_watched.size(); ++i )
		{
			const Object *node = TheGameLogic->findObjectByID( s_watched[i] );
			if( node == nullptr )
				continue;
			const Int holder = holderIndex( node );
			const Int was = s_holders[i];
			s_holders[i] = holder;
			if( !s_holdersKnown || holder == was )
				continue;
			const Player *now = holder >= 0 ? ThePlayerList->getNthPlayer( holder ) : nullptr;
			const Player *before = was >= 0 ? ThePlayerList->getNthPlayer( was ) : nullptr;
			const Side nowSide = sideOf( now, me ), beforeSide = sideOf( before, me );
			const Bool ours = now != nullptr && ( nowSide == SIDE_OWN || nowSide == SIDE_ALLY );
			const Bool wasOurs = before != nullptr && ( beforeSide == SIDE_OWN || beforeSide == SIDE_ALLY );
			if( ours && !wasOurs )
				TheRadar->createEvent( node->getPosition(), RADAR_EVENT_INFORMATION );
			else if( wasOurs && !ours )
				TheRadar->createEvent( node->getPosition(), RADAR_EVENT_UNDER_ATTACK );
		}
		s_holdersKnown = TRUE;
	}

	/// a Crawler of the viewer's side lost (C&C4's AllyCrawlerLost, and one's own, which Zero Hour marks only as a vehicle and
	/// without a ping): an alert where it fell (under attack), which Space goes to. One gone without being seen dead (packed
	/// up, redeployed) makes none; looked at every frame, as a dead one may be gone by the next look
	void watchCrawlers()
	{
		for( size_t i = 0; i < s_crawlers.size(); )
		{
			const Object *obj = TheGameLogic->findObjectByID( s_crawlers[i] );
			if( obj != nullptr && !obj->isEffectivelyDead() )
			{
				++i;
				continue;
			}
			if( obj != nullptr && TheRadar != nullptr )
				TheRadar->createEvent( obj->getPosition(), RADAR_EVENT_UNDER_ATTACK );
			s_crawlers.erase( s_crawlers.begin() + i );
		}
	}

	/// a zone's fill as the viewer sees it: one's own and allies' or enemies' colour, at the colour's alpha for a start
	/// zone, half of it for a zone held through its node (0: nobody's)
	Color zoneFill( Int zone, const Player *me )
	{
		const PlayerMaskType owners = TiberiumZones::getOwners( zone );
		if( owners == 0 || me == nullptr || ThePlayerList == nullptr )
			return 0;
		Bool ally = FALSE, enemy = FALSE;
		const Player *first = nullptr;
		for( Int i = 0; i < ThePlayerList->getPlayerCount(); ++i )
		{
			const Player *p = ThePlayerList->getNthPlayer( i );
			if( p == nullptr || ( owners & p->getPlayerMask() ) == 0 )
				continue;
			if( first == nullptr )
				first = p;
			const Side side = sideOf( p, me );
			ally = ally || side == SIDE_OWN || side == SIDE_ALLY;
			enemy = enemy || side == SIDE_ENEMY;
		}
		Color color = 0;
		if( me->isPlayerObserver() && first != nullptr )
			color = ( first->getPlayerColor() & 0x00FFFFFF ) | ( TheGlobalData->m_minimapAllyZoneColor & 0xFF000000 );
		else if( ally )
			color = TheGlobalData->m_minimapAllyZoneColor;
		else if( enemy )
			color = TheGlobalData->m_minimapEnemyZoneColor;
		if( color != 0 && !TiberiumZones::isHome( zone ) )
			color = withAlpha( color, 0.5f );
		return color;
	}

	UnsignedInt mix( UnsignedInt h, UnsignedInt v )
	{
		return ( h ^ v ) * 16777619u;
	}
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumMinimap::isOn()
{
	return TheGlobalData != nullptr && TheGlobalData->m_minimap;
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumMinimap::tintsTerrain()
{
	return isOn() && TheGlobalData->m_minimapTerrainColor != 0;
}

//-------------------------------------------------------------------------------------------------
void TiberiumMinimap::tintTerrain( RGBColor *color )
{
	if( color == nullptr || !tintsTerrain() )
		return;
	// the ground's brightness (its luma) in C&C4's colour: white ground is the colour itself
	UnsignedByte r, g, b, a;
	GameGetColorComponents( TheGlobalData->m_minimapTerrainColor, &r, &g, &b, &a );
	Real luma = 0.299f * color->red + 0.587f * color->green + 0.114f * color->blue;
	if( luma < 0.0f )
		luma = 0.0f;
	if( luma > 1.0f )
		luma = 1.0f;
	color->red = luma * r / 255.0f;
	color->green = luma * g / 255.0f;
	color->blue = luma * b / 255.0f;
}

//-------------------------------------------------------------------------------------------------
Int TiberiumMinimap::shroudAlpha( Int setting )
{
	const Int alpha = setting == CELLSHROUD_SHROUDED ? TheGlobalData->m_minimapShroudAlpha
		: ( setting == CELLSHROUD_FOGGED ? TheGlobalData->m_minimapFogAlpha : 0 );
	return alpha < 0 ? 0 : ( alpha > 255 ? 255 : alpha );
}

//-------------------------------------------------------------------------------------------------
Bool TiberiumMinimap::zonesChanged( UnsignedInt *stamp )
{
	const Player *me = viewer();
	UnsignedInt h = 2166136261u;
	h = mix( h, isOn() ? 1u : 0u );
	h = mix( h, me != nullptr ? (UnsignedInt)me->getPlayerIndex() + 1u : 0u );
	const Int count = TiberiumZones::isOn() ? TiberiumZones::getCount() : 0;
	s_zoneFill.assign( count, 0 );
	h = mix( h, (UnsignedInt)count );
	for( Int z = 0; z < count; ++z )
	{
		s_zoneFill[z] = zoneFill( z, me );
		h = mix( h, (UnsignedInt)s_zoneFill[z] );
	}
	// a held tower's deploy circle, in its holder's side's colour at half the zones' alpha
	s_circles.clear();
	if( TiberiumZones::isOn() && me != nullptr )
	{
		Coord3D pos;
		Real radius = 0.0f;
		const Player *holder = nullptr;
		for( Int k = 0; TiberiumZoneNodeUpdate::getForwardZone( k, &pos, &radius, &holder ); ++k )
		{
			if( holder == nullptr || radius <= 0.0f )
				continue;
			const Side side = sideOf( holder, me );
			Color color = 0;
			if( me->isPlayerObserver() )
				color = ( holder->getPlayerColor() & 0x00FFFFFF ) | ( TheGlobalData->m_minimapAllyZoneColor & 0xFF000000 );
			else if( side == SIDE_OWN || side == SIDE_ALLY )
				color = TheGlobalData->m_minimapAllyZoneColor;
			else if( side == SIDE_ENEMY )
				color = TheGlobalData->m_minimapEnemyZoneColor;
			if( color == 0 )
				continue;
			Circle c;
			c.x = pos.x;
			c.y = pos.y;
			c.r2 = radius * radius;
			c.color = withAlpha( color, 0.5f );
			s_circles.push_back( c );
			h = mix( h, (UnsignedInt)(Int)c.x );
			h = mix( h, (UnsignedInt)(Int)c.y );
			h = mix( h, (UnsignedInt)(Int)radius );
			h = mix( h, (UnsignedInt)c.color );
		}
	}
	if( stamp == nullptr || *stamp == h )
		return FALSE;
	*stamp = h;
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
Color TiberiumMinimap::zoneColorAt( Real x, Real y )
{
	Coord3D p;
	p.x = x;
	p.y = y;
	p.z = 0.0f;
	const Int zone = TiberiumZones::isOn() ? TiberiumZones::zoneAt( &p ) : -1;
	if( zone >= 0 && zone < (Int)s_zoneFill.size() && s_zoneFill[zone] != 0 )
		return s_zoneFill[zone];
	for( size_t i = 0; i < s_circles.size(); ++i )
	{
		const Real dx = x - s_circles[i].x, dy = y - s_circles[i].y;
		if( dx * dx + dy * dy <= s_circles[i].r2 )
			return s_circles[i].color;
	}
	return 0;
}

//-------------------------------------------------------------------------------------------------
void TiberiumMinimap::drawMarks( const RadarObject *list, const RadarObject *localList, Int ulX, Int ulY, Int lrX, Int lrY, Int side )
{
	s_drawn = s_drawing;
	memset( &s_drawing, 0, sizeof( s_drawing ) );
	s_drawing.ulX = ulX;
	s_drawing.ulY = ulY;
	s_drawing.lrX = lrX;
	s_drawing.lrY = lrY;
	s_drawing.side = side;
	s_drawing.frame = TheGameLogic != nullptr ? TheGameLogic->getFrame() : 0;
	const Player *me = viewer();
	if( !isOn() || me == nullptr || TheDisplay == nullptr || TheTerrainLogic == nullptr || TheControlBar == nullptr )
		return;
	findImages();
	Mapping m;
	m.set( ulX, ulY, lrX, lrY );
	const Real s = side / C4_MINIMAP_SIDE;
	const Int unitSize = max( 2, (Int)( TheGlobalData->m_minimapUnitSize * s + 0.5f ) );
	const Int structureSize = max( 3, (Int)( TheGlobalData->m_minimapStructureSize * s + 0.5f ) );
	const Real iconScale = max( s, ICON_SCALE_LEAST );
	const Bool batch = !TheDisplay->isBatching();
	if( batch )
		TheDisplay->beginBatch();

	// the squares: the structures, then the units over them; others' first, one's own over them (the radar's local list)
	const RadarObject *lists[2] = { list, localList };
	for( Int pass = 0; pass < 2; ++pass )
		for( Int l = 0; l < 2; ++l )
			for( const RadarObject *rObj = lists[l]; rObj != nullptr; rObj = rObj->friend_getNext() )
			{
				const Object *obj = rObj->friend_getObject();
				if( obj == nullptr || ( obj->isKindOf( KINDOF_STRUCTURE ) ? 0 : 1 ) != pass )
					continue;
				if( rObj->isTemporarilyHidden() || !isSeen( obj, me ) || iconOf( obj ) != nullptr )
					continue;
				const Side objSide = sideOf( obj, me );
				const Color color = blink( obj, colorOf( obj, me, objSide ) );
				const Coord3D *pos = obj->getPosition();
				const Int px = m.x( pos->x ), py = m.y( pos->y );
				// (one size a kind, whatever the footprint: the recording shows no larger squares, a base's structures
				// side by side making a larger patch)
				drawSquare( m, px, py, pass == 0 ? structureSize : unitSize, color );
				++s_drawing.dots[ objSide ];
				// Tiberium Project @feature its false returns (Kane's Wrath's Venom's Signature Generator), as the radar
				// draws them (W3DRadar::renderObjectList): more squares of its colour about it, drifting round
				const Drawable *draw = obj->getDrawable();
				Real reach = 0.0f;
				const Int falseReturns = draw != nullptr ? draw->getRadarFalseReturns( TheGameLogic->getFrame(), &reach ) : 0;
				for( Int k = 0; k < falseReturns && reach > 0.0f; ++k )
				{
					const UnsignedInt seed = (UnsignedInt)obj->getID() * 2654435761u + (UnsignedInt)k * 40503u;
					const Real dist = reach * ( 0.4f + 0.6f * (Real)( seed % 1000u ) / 1000.0f );
					const Real drift = (Real)TheGameLogic->getFrame() * ( ( k & 1 ) ? 0.012f : -0.009f );
					const Real angle = 2.0f * PI * (Real)k / (Real)falseReturns + (Real)( ( seed >> 10 ) % 628u ) / 100.0f + drift;
					Coord3D fake = *pos;
					fake.x += Cos( angle ) * dist;
					fake.y += Sin( angle ) * dist;
					if( ThePartitionManager->getShroudStatusForPlayer( me->getPlayerIndex(), &fake ) != CELLSHROUD_CLEAR )
						continue;
					drawSquare( m, m.x( fake.x ), m.y( fake.y ), unitSize, color );
				}
			}

	// the icons: the zones' nodes first (with their numbers), the rest over them; cut to the map's area
	const Bool clipping = TheDisplay->isClippingEnabled();
	if( !clipping )
	{
		IRegion2D clip;
		clip.lo.x = ulX;
		clip.lo.y = ulY;
		clip.hi.x = lrX;
		clip.hi.y = lrY;
		TheDisplay->setClipRegion( &clip );
	}
	for( size_t i = 0; i < s_marked.size(); ++i )
	{
		const Marked &mk = s_marked[i];
		const Object *obj = TheGameLogic->findObjectByID( mk.id );
		if( obj == nullptr || obj->isEffectivelyDead() )
			continue;
		const Side objSide = sideOf( obj, me );
		if( !isIconSeen( obj, mk, me, objSide ) )
			continue;
		const Color color = blink( obj, colorOf( obj, me, objSide ) );
		const Coord3D *pos = obj->getPosition();
		const Int px = m.x( pos->x ), py = m.y( pos->y );
		if( mk.image != nullptr )
			drawIcon( mk.image, px, py, iconScale, color );
		else
			drawSquare( m, px, py, structureSize, color );
		++s_drawing.icons[ objSide ];
		if( mk.number > 0 && mk.number <= MOST_NUMBERS && s_numbers[ mk.number ] != nullptr )
		{
			// at no less than their own size: smaller, they cannot be read
			drawIcon( s_numbers[ mk.number ], px, py, max( iconScale, 1.0f ), GameMakeColor( 255, 255, 255, 255 ) );
			++s_drawing.numbers;
		}
	}
	if( !clipping )
		TheDisplay->enableClipping( FALSE );
	if( batch )
		TheDisplay->endBatch();
}

//-------------------------------------------------------------------------------------------------
void TiberiumMinimap::drawPing( const Coord3D *world, UnsignedInt age, UnsignedInt life, UnsignedInt fadeAge, Color color )
{
	if( TheDisplay == nullptr || TheTerrainLogic == nullptr || world == nullptr || s_drawing.side <= 0 )
		return;
	++s_drawing.pings;
	Mapping m;
	m.set( s_drawing.ulX, s_drawing.ulY, s_drawing.lrX, s_drawing.lrY );
	const Int x = m.x( world->x ), y = m.y( world->y );
	const Real s = max( s_drawing.side / C4_MINIMAP_SIDE, 0.35f );
	const Real t = (Real)age / (Real)LOGICFRAMES_PER_SECOND;
	Real fade = 1.0f;
	if( age > fadeAge && life > fadeAge )
		fade = 1.0f - (Real)( age - fadeAge ) / (Real)( life - fadeAge );
	if( fade <= 0.0f )
		return;
	IRegion2D clip;
	clip.lo.x = s_drawing.ulX;
	clip.lo.y = s_drawing.ulY;
	clip.hi.x = s_drawing.lrX;
	clip.hi.y = s_drawing.lrY;
	if( clip.hi.x <= clip.lo.x || clip.hi.y <= clip.lo.y )
		return;
	UnsignedByte r, g, b, a;
	GameGetColorComponents( color, &r, &g, &b, &a );
	const Real ring = PING_RING * s;
	const Bool batch = !TheDisplay->isBatching();
	if( batch )
		TheDisplay->beginBatch();

	// the flash: a soft disc swelling to twice the ring, gone in a third of a second
	if( t < PING_FLASH_TIME )
	{
		const Real k = t / PING_FLASH_TIME;
		const Real radius = PING_FLASH * s * ( 0.55f + 0.45f * k );
		const Real alpha = 230.0f * ( 1.0f - k ) * fade;
		drawDisc( clip, (Real)x, (Real)y, radius, GameMakeColor( r, g, b, (Int)( alpha * 0.30f ) ) );
		drawDisc( clip, (Real)x, (Real)y, radius * 0.7f, GameMakeColor( r, g, b, (Int)( alpha * 0.35f ) ) );
		drawDisc( clip, (Real)x, (Real)y, radius * 0.4f, GameMakeColor( 255, 255, 255, (Int)( alpha * 0.5f ) ) );
	}

	// the ring: four arcs of 60 degrees with gaps of 30, turning slowly
	const Real thick = max( 2.0f, PING_RING_THICK * s );
	const Color ringColor = GameMakeColor( r, g, b, (Int)( 255.0f * fade ) );
	const Real turn = t * 0.6f;
	const Int pieces = 5;
	for( Int arc = 0; arc < 4; ++arc )
	{
		const Real from = turn + arc * ( PI / 2.0f ) + PI / 12.0f;
		for( Int k = 0; k < pieces; ++k )
		{
			const Real u0 = from + k * ( PI / 3.0f ) / pieces, u1 = u0 + ( PI / 3.0f ) / pieces;
			drawClippedLine( clip, x + Cos( u0 ) * ring, y + Sin( u0 ) * ring, x + Cos( u1 ) * ring, y + Sin( u1 ) * ring, thick, ringColor );
		}
	}

	// the dot: the colour, a white core
	const Real dot = max( 2.0f, PING_DOT * s );
	drawDisc( clip, (Real)x, (Real)y, dot, ringColor );
	drawDisc( clip, (Real)x, (Real)y, dot * 0.5f, GameMakeColor( 255, 255, 255, (Int)( 220.0f * fade ) ) );

	// the ticks: four white wedges pointing in, from beyond the ring to the dot and out again, turning as they go
	const Real phase = t / PING_TICK_CYCLE - WWMath::Floor( t / PING_TICK_CYCLE );
	const Real bounce = phase < 0.5f ? 1.0f - 2.0f * phase : 2.0f * phase - 1.0f;
	const Real tipAt = ring * ( 0.3f + 1.3f * bounce );
	const Real tick = max( 3.0f, PING_TICK * s );
	const Real spin = PI / 4.0f - t * 1.5f;
	const Color tickColor = GameMakeColor( 255, 255, 255, (Int)( 235.0f * fade ) );
	for( Int k = 0; k < 4; ++k )
	{
		const Real angle = spin + k * ( PI / 2.0f );
		const Real cx = Cos( angle ), cy = Sin( angle );
		const Real tipX = x + cx * tipAt, tipY = y + cy * tipAt;
		const Real midX = x + cx * ( tipAt + tick * 0.45f ), midY = y + cy * ( tipAt + tick * 0.45f );
		const Real tailX = x + cx * ( tipAt + tick ), tailY = y + cy * ( tipAt + tick );
		drawClippedLine( clip, tipX, tipY, midX, midY, max( 1.0f, thick * 0.4f ), tickColor );
		drawClippedLine( clip, midX, midY, tailX, tailY, max( 2.0f, thick * 0.8f ), tickColor );
	}
	if( batch )
		TheDisplay->endBatch();
}

//-------------------------------------------------------------------------------------------------
void TiberiumMinimap::drawViewLine( Int x0, Int y0, Int x1, Int y1, Int side )
{
	if( TheDisplay == nullptr )
		return;
	// C&C4's: a gold line with a glow (its texture is a streak, bright in the middle)
	const Real s = max( side / C4_MINIMAP_SIDE, 0.35f );
	const Color core = TheGlobalData->m_minimapViewColor;
	TheDisplay->drawLine( x0, y0, x1, y1, max( 3.0f, 6.0f * s ), withAlpha( core, 0.30f ) );
	TheDisplay->drawLine( x0, y0, x1, y1, max( 1.0f, 2.0f * s ), core );
}

//-------------------------------------------------------------------------------------------------
void TiberiumMinimap::update()
{
	if( !isOn() || TheGameLogic == nullptr || ThePlayerList == nullptr )
	{
		if( !s_marked.empty() || !s_nodes.empty() )
			reset();
		return;
	}
	const UnsignedInt frame = TheGameLogic->getFrame();
	if( s_markedFrame == 0xFFFFFFFF || frame < s_markedFrame || frame - s_markedFrame >= FIND_EVERY )
	{
		s_markedFrame = frame;
		findMarked();
	}
	watchHolders();
	watchCrawlers();
}

//-------------------------------------------------------------------------------------------------
void TiberiumMinimap::reset()
{
	s_marked.clear();
	s_markedFrame = 0xFFFFFFFF;
	s_nodes.clear();
	s_watched.clear();
	s_holders.clear();
	s_holdersKnown = FALSE;
	s_crawlers.clear();
	s_crawlersViewer = -1;
	s_numbersFound = FALSE;
	s_garrisonFound = FALSE;
	s_garrison = nullptr;
	s_zoneFill.clear();
	s_circles.clear();
	memset( &s_drawing, 0, sizeof( s_drawing ) );
	memset( &s_drawn, 0, sizeof( s_drawn ) );
}

//-------------------------------------------------------------------------------------------------
void TiberiumMinimap::describe( char *buffer, Int size )
{
	if( buffer == nullptr || size <= 0 )
		return;
	const Drawn &d = s_drawn;
	Int numbered = 0;
	std::string numbers;
	for( size_t i = 0; i < s_marked.size(); ++i )
	{
		if( s_marked[i].number <= 0 )
			continue;
		const Object *obj = TheGameLogic != nullptr ? TheGameLogic->findObjectByID( s_marked[i].id ) : nullptr;
		char one[96];
		snprintf( one, sizeof( one ), " %d:%s@%d,%d", (int)s_marked[i].number, obj != nullptr ? obj->getTemplate()->getName().str() : "?",
			obj != nullptr ? (int)obj->getPosition()->x : 0, obj != nullptr ? (int)obj->getPosition()->y : 0 );
		numbers += one;
		++numbered;
	}
	snprintf( buffer, size, "on %d, frame %u, area %d,%d to %d,%d (side %d); squares own %d ally %d enemy %d neutral %d; icons own %d "
		"ally %d enemy %d neutral %d; numbers %d; pings %d; Crawlers watched %d; marked %d, nodes %d:%s", (int)isOn(), d.frame, d.ulX, d.ulY,
		d.lrX, d.lrY, d.side, d.dots[SIDE_OWN], d.dots[SIDE_ALLY], d.dots[SIDE_ENEMY], d.dots[SIDE_NEUTRAL], d.icons[SIDE_OWN],
		d.icons[SIDE_ALLY], d.icons[SIDE_ENEMY], d.icons[SIDE_NEUTRAL], d.numbers, d.pings, (int)s_crawlers.size(), (int)s_marked.size(),
		numbered, numbers.c_str() );
}
