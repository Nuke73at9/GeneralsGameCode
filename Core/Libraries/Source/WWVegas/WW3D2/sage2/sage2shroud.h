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

// Tiberium Project @feature C&C4's shroud (its ShroudEffect.fx and ShroudEffect.scrapeh): the map's
// shroud blurred (C&C4's 11-tap kernel, a shroud cell a texel) and drawn over the finished scene,
// its particles included, as a dark veil of two drifting cloud textures that is clear from 0.95 of
// full sight on and opaque where nothing has been seen; past the playable area the veil turns to
// black over the map's border. In place of Zero Hour's shroud passes, which multiply the terrain,
// the objects and the water by the shroud texture: while this draws, that texture is white
// (W3DShroud), as C&C4 sets its own shroud texture to white for the post effect. Drawing only: the
// shroud's logic is the game's.

#pragma once

class CameraClass;

class Sage2ShroudClass
{
public:
	/// Options.ini Sage2Shroud: C&C4's shroud in the C&C4 look. It needs the scene's depth buffer
	/// as a texture, so it asks for one when the device is made.
	static void Set_Enabled(bool enabled);
	static bool Is_Enabled();
	/// Options.ini Sage2ShroudFog: how dark fogged ground is drawn, 1 at the game's own fog level
	/// (GameData FogAlpha), 0 as clear (C&C4's multiplayer draws none); shrouded ground is not changed
	static void Set_Fog_Strength(float strength);
	/// The shroud is drawn here this session: enabled, the device has a readable depth buffer and
	/// takes the shader. When false, Zero Hour's own shroud passes draw it.
	static bool Is_Active();

	/// The shroud's cells, laid out as Zero Hour's shroud texture lays them out: cellsX by cellsY
	/// levels (0 shrouded .. 255 clear), cell (0, 0) at texel (1, 1) of a texWidth by texHeight
	/// texture, the rest at borderLevel; fogLevel is the game's level for fogged ground. Only the
	/// cells in [x0, x1) x [y0, y1) changed since the last call (all of them on a new map).
	static void Set_Levels(const unsigned char* levels, int cellsX, int cellsY, int texWidth, int texHeight,
		unsigned char borderLevel, unsigned char fogLevel, float cellWidth, float cellHeight, int x0, int y0, int x1, int y1);
	/// The playable area's size (world units, from the world's origin) and the border's width round it
	static void Set_Map_Extent(float width, float height, float border);
	/// Tiberium Project @feature (10.23) Ground is drawn past the map's edge this far past the playable edge (world
	/// units; 0 none, set each frame by the terrain): the border's fade along the map's sides is spread to it
	static void Set_Border_Reach(float reach);
	static float Get_Border_Reach();
	/// Tiberium Project @feature 10.25 The map is C&C4's octagon (its WorldInfo's sage2Octagon, which the c4maps
	/// converter writes; C&C4's engine draws every map so): the border's fade also runs along the two diagonals,
	/// so the playable area's corners are cut at 45 degrees, as C&C4 draws them. Off: Zero Hour's square.
	static void Set_Octagon(bool octagon);
	static bool Is_Octagon();
	/// Tiberium Project @feature 10.25 How much of the scene shows at (x, y) under C&C4's border fade (Common.fxh's
	/// CalcMapBorderFactor): 1 inside the playable area (and inside the octagon, on an octagonal map), 0.6 just past
	/// its edge, 0 at the border's far end; for a playable area of width by height world units with a border of that
	/// width round it, cell the cell's size (the least border). For drawings of the map, such as the minimap's.
	static float Border_Factor(float x, float y, float width, float height, float border, float cell);
	/// Called by W3DShroud each frame it leaves its texture white: Apply() is to draw the shroud
	static void Draw_This_Frame();
	/// Over the scene just drawn (RTS3DScene::Flush, after the particles), in its view, by its camera. True: drawn.
	static bool Apply(CameraClass& camera);
	/// Tiberium Project @feature C&C4's shroud distortion (ShroudEffect.fx, ShroudDistortion): where the blurred
	/// shroud is part-way (0.22 to 0.95: the edges of what is seen, and fogged ground), three drifting layers of its
	/// filtered noise as shifts. Has_Distortion: the veil was drawn this frame, and the noise texture
	/// (filtered_noise) is in the mod. Draw_Distortion: into the distortion pass's target, in the veil's view
	/// (between Sage2DistortionClass::Begin and End).
	static bool Has_Distortion();
	static void Draw_Distortion();

	static void Release_Resources();
	static void Shutdown();
};
