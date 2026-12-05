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

// Tiberium Project @feature C&C4's distortion pass (Direct3D 9 only).
//
// C&C4 bends what is behind its heat haze, shock waves and exhausts with one pass after the scene and its shroud,
// before the bloom and the grade (PostFX.scrapeh, PostFX_Distortion.scrapeh): the frame is kept, the target cleared
// to no shift (127, 127; the depth left as it is), the distorters draw their shifts into it tested against the
// scene's depth (its distortion particles, GPUParticleDistortion.fx: a normal map turned with the particle, times
// its colour and alpha; its lasers, LaserDistortion.fx: two normal maps along the beam; its distortion meshes,
// DistortingObject.fx: a normal map over a mesh's surface; the shroud's edges, ShroudEffect.fx's ShroudDistortion),
// and the kept frame is drawn back
// through them, each pixel from (shift * 2 - 1 + 1/255) * 0.08 of the screen away (PostFX_Distortion.fx, its medium
// detail). C&C4's lowest detail draws none of it; here the heat effects setting (GameLOD UseHeatEffects, Options.ini
// HeatEffects) turns it off with Zero Hour's own heat haze. Drawing only.

#pragma once

#include <vector>

class CameraClass;
class MeshClass;
class RenderObjClass;

/// a distortion particle as the pass draws it: a quad facing the camera, as C&C4's GPU particles are
struct Sage2DistortionParticle
{
	float x, y, z;			///< its middle in the world
	float size;				///< its width and height
	float angle;			///< its turn (radians)
	float shiftX, shiftY;	///< its colour's red and green as C&C4 takes them, 2c - 1: the bend across and down
	float alpha;			///< its alpha
	float u0, v0, cell;		///< its frame of the texture (0, 0, 1: the whole of it)
	bool soft;				///< faded where it meets the scene behind it (C&C4's EnableSoftParticles)
};

/// a distortion laser as the pass draws it: a strip facing the camera from the muzzle to the target, as C&C3's and
/// C&C4's lasers drawn with LaserDistortion.fx
struct Sage2DistortionBeam
{
	float from[3];			///< where it starts in the world (the muzzle)
	float to[3];			///< where it ends
	float width;			///< its width
	float u1[2];			///< the first texture's u from one side of the beam to the other
	float v1[2];			///< ... and its v at the muzzle and at the target
	float u2[2];			///< the second texture's
	float v2[2];
	const char* texture1;	///< the textures' names (see Draw_Particles)
	const char* texture2;
};

/// a distortion mesh's material (C&C3's, Kane's Wrath's and C&C4's DistortingObject.fx), as a converted model's mesh
/// names it in its user text (the W3D writer's distortion_user_text), one "Key=Value" line each:
///
///     Sage2Distortion=DistortingObject       the effect (no Sage2Effect line: the renderer's materials leave it)
///     Sage2Game=KW                           whose version draws it: KW, Kane's Wrath's and Tiberium Wars' (as
///                                            strong near and far, the back faces left out), or C4, C&C4's (500 /
///                                            (200 + its distance) as strong, times its vertex colours; both sides)
///     NormalMap=FXFracTileNRM.dds            the normal map
///     TexCoordTransform_0=1 1 0.05 0         the map's tiling (u, v) and its scroll a second (u, v)
///     BumpScale=1.3                          how far the map's bumps bend (their x and y times it)
///
/// The writer writes such a mesh hidden, so W3D draws nothing of it; whatever draws its model hands it to Draw_Mesh.
struct Sage2DistortionMeshInfo
{
	char normalMap[64];		///< the normal map's name (as Draw_Particles takes it)
	float tiling[2];		///< TexCoordTransform_0's x and y
	float scroll[2];		///< its z and w
	float bumpScale;		///< BumpScale
	bool cnc4;				///< C&C4's version (Sage2Game=C4)
};

class Sage2DistortionClass
{
public:
	/// Options.ini Sage2Distortion (on with the C&C4 renderer)
	static void Set_Enabled(bool enabled);
	static bool Is_Enabled();
	/// Options.ini Sage2DistortionDebug: the shifts shown in place of the frame (C&C4's DEBUG_DISTORTION_TEXTURE: grey
	/// blue where nothing bends)
	static void Set_Debug(bool debug);

	/// The pass, before anything distorts, in the scene's view and by its camera: the frame kept, its view cleared
	/// to no shift. False: nothing was done (off, no pixel shader 2.0, the targets could not be made).
	static bool Begin(CameraClass& camera);
	/// Distortion particles into the shifts (between Begin and End), tested against the scene's depth; normalMap is
	/// their texture's name (Art\Textures\<name>.dds, read by the renderer's own loader: C&C4's normal maps may be
	/// uncompressed, which W3D's DDS reader does not take; a ".tga" ending is dropped)
	static void Draw_Particles(const Sage2DistortionParticle* particles, int count, const char* normalMap);
	/// Distortion lasers into the shifts (between Begin and End), tested against the scene's depth
	static void Draw_Beams(const Sage2DistortionBeam* beams, int count);
	/// Whether the mesh is a distortion mesh (its user text names one, see Sage2DistortionMeshInfo), and its material
	static bool Read_Mesh(MeshClass* mesh, Sage2DistortionMeshInfo& info);
	/// A model's distortion meshes (itself, or its sub-objects', all of them) and their materials added to the lists;
	/// the meshes are held by the model, valid while it is
	static void Find_Meshes(RenderObjClass* model, std::vector<MeshClass*>& meshes, std::vector<Sage2DistortionMeshInfo>& materials);
	/// A distortion mesh into the shifts (between Begin and End) where it is now (a skin as its bones have it, unless
	/// its animation hides it), as strong as opacity (its draw's, or its particle's alpha), tested against the
	/// scene's depth
	static void Draw_Mesh(MeshClass& mesh, const Sage2DistortionMeshInfo& info, float opacity);
	/// The shifts copied out and the kept frame drawn back through them; everything as it was before Begin
	static void End();

	static void Release_Resources();
	static void Shutdown();
};
