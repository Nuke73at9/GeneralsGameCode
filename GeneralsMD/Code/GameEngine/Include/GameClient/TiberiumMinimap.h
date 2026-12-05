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

// FILE: TiberiumMinimap.h ////////////////////////////////////////////////////////////////////////
// Tiberium Project @feature C&C4's minimap (TiberiumGameData Minimap = Yes): the radar as C&C4 shows it, in place of
// Zero Hour's look (W3DRadar asks here while it is on). Its parts, as C&C4's data (its UIRadarObjectsLayer) and the 21 Nov
// GDI recording (2560x1440) have them:
//   - the ground in one colour, its brightness kept (MinimapTerrainColor: C&C4's blue)
//   - the zones filled in their side's colour (MinimapAllyZoneColor for one's own and allies', MinimapEnemyZoneColor): a
//     start zone (C&C4's spawn zone) at that colour's alpha, a zone held through its node and a held tower's deploy
//     circle at half of it
//   - each object on the radar a square with a dark rim, in its side's colour: one's own (MinimapOwnColor), allies'
//     (MinimapAllyColor), enemies' (MinimapEnemyColor), nobody's (MinimapNeutralColor); a unit MinimapUnitSize across, a
//     structure MinimapStructureSize, in pixels on C&C4's minimap (392 across at 1440 lines)
//   - an object whose ThingTemplate has a MinimapIcon (C&C4's special icons: Crawlers, hubs, towers, pads, crystals),
//     and any structure that takes a garrison (MinimapGarrisonIcon), as that image in its side's colour; each zone's
//     node with its number on it (MinimapNumbers: the prefix of the images 1, 2 ...), the nodes numbered in the map's
//     order (C&C4's own: its maps list their hubs 1 to 5)
//   - the radar's events as C&C4's ping (a flash, a ring of four arcs, a dot and four ticks closing in), in the event's
//     colour; a node (a zone's, a tower's) taken by one's side or lost by it makes one (information; under attack),
//     so does a Crawler of one's side lost (C&C4's AllyCrawlerLost, and one's own); Space goes to the latest as to any
//     radar event (Zero Hour's key, C&C4's "View last EVA event")
//   - the camera's view in MinimapViewColor, with a glow
// What is shown stays Zero Hour's: enemies in the fog and hidden ones are not drawn; nobody's icons once their ground
// has been seen; the zones' nodes always (their holders are known to all, as C&C4's top bar shows them). The fog and the
// ground never seen are as dark as MinimapFogAlpha and MinimapShroudAlpha have them (Zero Hour's by default: C&C4's
// minimap shows neither, its maps being seen whole). With it on, dragging over the radar with the button that moves the
// camera keeps moving it.
// Drawing only: nothing here touches the game.
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Lib/BaseType.h"
#include "GameClient/Color.h"

class RadarObject;
struct Coord3D;
struct RGBColor;

class TiberiumMinimap
{
public:
	static Bool isOn();																			///< the mod's data asks for it
	static Bool tintsTerrain();																///< with a MinimapTerrainColor
	static void tintTerrain( RGBColor *color );								///< W3DRadar: a pixel of the ground, as C&C4's
	static Int shroudAlpha( Int setting );										///< W3DRadar: a shroud cell's darkness (CellShroudStatus)

	/// W3DRadar::draw, after the ground, the zones and the shroud: the objects, their icons and the nodes' numbers in the
	/// map's area on the screen (ul to lr), the radar's square side across
	static void drawMarks( const RadarObject *list, const RadarObject *localList, Int ulX, Int ulY, Int lrX, Int lrY, Int side );
	/// a radar event as C&C4's ping at its place in the world, in the map's area drawMarks had this frame: its age, life and
	/// the age it starts to fade at, in frames
	static void drawPing( const Coord3D *world, UnsignedInt age, UnsignedInt life, UnsignedInt fadeAge, Color color );
	/// a side of the camera's view
	static void drawViewLine( Int x0, Int y0, Int x1, Int y1, Int side );

	/// the zones' fill: whether it has changed since the stamp (which it sets), and its colour at a point of the world
	/// (0: none). W3DRadar keeps it in its overlay texture, which the objects do not use while this is on
	static Bool zonesChanged( UnsignedInt *stamp );
	static Color zoneColorAt( Real x, Real y );

	static void update();						///< InGameUI::update: the objects with icons, the nodes' numbers and holders
	static void reset();
	static void describe( char *buffer, Int size );	///< what it drew last (the test's log)
};
