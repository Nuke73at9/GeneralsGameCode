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

// Tiberium Project @feature C&C4's selection outline: a thin line along the silhouette of what is
// selected (green) or under the cursor (white for one's own, red for an enemy), drawn by C&C4's method
// (its Outlines.fx). After everything else in the scene, the marked objects' meshes are drawn again,
// geometry alone, writing their kind into the stencil where they are seen (Begin_Marking, Mark). A
// rectangle then fills each kind's pixels with its colour, and a four-tap box blur at half size spreads
// it (End_Marking). After the colour grade, the spread is drawn over the frame where no marked object
// is, leaving out where it is thick: next to the object, the gap before the line (Draw_Pending).
// C&C4 draws it before its grade, in its HDR frame; here the grade darkens a thin line (to about 70 of
// 255 on the desert maps' table), so it goes after it. Drawing only: nothing here touches the logic.

#pragma once

class CameraClass;
class RenderObjClass;

class Sage2OutlineClass
{
public:
	enum
	{
		KIND_NONE = 0,
		KIND_SELECTED = 1,		// C&C4's STENCIL_BITS_SELECTED
		KIND_HOVER_SELECT = 2,	// one's own unit under the cursor
		KIND_HOVER_ATTACK = 3,	// an enemy under the cursor
		KIND_COUNT = 4
	};

	/// The scene is drawn (its frame and depth buffer bound, seen by camera): clears the stencil for
	/// the marking. False when there is no stencil or the targets could not be made: no outlines.
	static bool Begin_Marking(CameraClass& camera);
	/// A model's meshes (the level of detail drawn, not what is hidden or blended over the frame)
	/// marked as kind where they are seen: their geometry alone, against the scene's depth
	static void Mark(RenderObjClass* model, int kind);
	/// Marking done: each kind's pixels filled with its colour and spread, the frame bound again as it
	/// was. colors: each kind's colour (0..1); kinds: a bit for each kind marked (1 << kind);
	/// intensity: C&C4's OutlineIntensity (2: the line is the colour's half to 0.7 of it).
	static void End_Marking(const float colors[KIND_COUNT][3], unsigned kinds, float intensity);
	/// The outlines marked this frame, over the frame bound (after its colour grade, under the
	/// interface); nothing when none were marked
	static void Draw_Pending();

	/// Render targets go before a device reset, everything at shutdown
	static void Release_Resources();
	static void Shutdown();
};
