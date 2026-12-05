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

// Tiberium Project @feature The engine-side values SAGE 2 effects ask for.
//
// Every C&C4 / RA3 effect names the engine values it wants by parameter name (World,
// ViewProjection, EyePosition, DirectionalLight_0_Color, WorldBones, Time ...) and, for most of
// them, a DirectX SAS "SasBindAddress" annotation. Resolve() turns a parameter into one of the
// bindings below once, when the effect is loaded; Apply() then fills every bound parameter from
// W3D's state (transforms, lights, fog, time) and the draw's own values (house colour, opacity,
// damage) before each draw.

#pragma once

#include "sage2effect.h"
#include "WWMath/matrix3d.h"
#include "WWMath/matrix4.h"

class TextureClass;

enum Sage2Binding
{
	SAGE2_BIND_NONE = 0,

	// transforms
	SAGE2_BIND_WORLD,					// float4x3, the mesh transform
	SAGE2_BIND_VIEW,
	SAGE2_BIND_PROJECTION,
	SAGE2_BIND_VIEW_PROJECTION,
	SAGE2_BIND_WORLD_VIEW,
	SAGE2_BIND_WORLD_VIEW_PROJECTION,
	SAGE2_BIND_VIEW_INVERSE,
	SAGE2_BIND_PROJECTION_INVERSE,
	SAGE2_BIND_EYE_POSITION,
	SAGE2_BIND_WORLD_BONES,				// quaternion + translation / opacity per bone
	SAGE2_BIND_NUM_JOINTS_PER_VERTEX,

	// lights
	SAGE2_BIND_AMBIENT,
	SAGE2_BIND_DIRECTIONAL_0_COLOR,
	SAGE2_BIND_DIRECTIONAL_0_DIRECTION,
	SAGE2_BIND_DIRECTIONAL_1_COLOR,
	SAGE2_BIND_DIRECTIONAL_1_DIRECTION,
	SAGE2_BIND_DIRECTIONAL_2_COLOR,
	SAGE2_BIND_DIRECTIONAL_2_DIRECTION,
	SAGE2_BIND_NUM_POINT_LIGHTS,

	// per draw
	SAGE2_BIND_OPACITY_OVERRIDE,
	SAGE2_BIND_RECOLOR_COLOR,
	SAGE2_BIND_RECOLOR_SECONDARY,
	SAGE2_BIND_HAS_RECOLOR_COLORS,
	SAGE2_BIND_TINT_COLOR,
	SAGE2_BIND_HOUSE_COLOR_BLOOM,
	SAGE2_BIND_FLASH_PCT,
	SAGE2_BIND_STEALTH_ENABLED,
	SAGE2_BIND_RENDER_BUFF_A,
	SAGE2_BIND_RENDER_BUFF_B,

	// scene
	SAGE2_BIND_TIME,
	SAGE2_BIND_ONE_OVER_FRAME_BUFFER_SIZE,
	SAGE2_BIND_NO_CLOUD_MULTIPLIER,
	SAGE2_BIND_IS_SHADOW_MAP_ENABLED,
	SAGE2_BIND_HAS_SHADOW,
	SAGE2_BIND_FOG,						// zero while W3D fog is off
	SAGE2_BIND_CLOUD_MULTIPLIER,		// Cloud_WorldPositionMultiplier_XYZZ: world position to cloud texture coordinates
	SAGE2_BIND_CLOUD_OFFSET,			// Cloud_CurrentOffsetUV: the clouds' drift
	SAGE2_BIND_SHADOW_WORLD_TO_SHADOW,	// ShadowMapWorldToShadow: world -> shadow map texture coordinates and depth
	SAGE2_BIND_SHADOW_MAP_TEXEL,		// Shadowmap_Zero_Zero_OneOverMapSize_OneOverMapSize
	SAGE2_BIND_SOFT_SHADOW_PARMS,		// SoftShadowParms: kernel size, jitter
	SAGE2_BIND_SCORCH_UV,				// ScorchMarkUVOffsetMultiplier: world xy -> the terrain top view's texel
	SAGE2_BIND_GROUND_LIGHT,			// Terrain.GroundLight: the share of the light the ground takes (Sage2LightingClass)
	SAGE2_BIND_SHROUD_UV,				// Terrain.Shroud: world xy -> the shroud's texel, (world.xy + zw) * xy

	// textures the scene provides (stand-ins until the matching passes exist)
	SAGE2_BIND_TEXTURE_WHITE,			// shadow map, cloud, macro, shroud: "no effect"
	SAGE2_BIND_TEXTURE_BLACK,
	SAGE2_BIND_TEXTURE_GREY,			// noise
	SAGE2_BIND_TEXTURE_ENVIRONMENT,		// reflection cube (C&C4's EVDefault)
	SAGE2_BIND_TEXTURE_ENV_GDI,			// GDI faction reflection cube
	SAGE2_BIND_TEXTURE_ENV_NOD,			// Nod faction reflection cube
	SAGE2_BIND_TEXTURE_ENV_WATER,		// Tiberium Project: the water's reflection cube (C&C4's FXOceanCubeMap; else the scene's)
	SAGE2_BIND_TEXTURE_WATER_NORMAL,	// Tiberium Project: the water's ripples (C&C4's Octave3_NRM; else a flat normal)
	SAGE2_BIND_TEXTURE_SCENE_COPY,		// Tiberium Project: the frame as drawn so far (Sage2WaterClass::Get_Scene_Copy)
	SAGE2_BIND_TEXTURE_SCROLL_GDI,		// GDI's house colour scroll (C&C4's GDI_Scroll; white while there is none)
	SAGE2_BIND_TEXTURE_SCROLL_NOD,		// Nod's house colour scroll (C&C4's Nod_Scroll; white while there is none)
	SAGE2_BIND_TEXTURE_BUFF_HEXGRID,	// Tiberium Project: C&C4's Buff_HexGrid (black while there is none)
	SAGE2_BIND_TEXTURE_BUFF_SHIELDRAMP,	// Tiberium Project: C&C4's Buff_ShieldRamp, scrolled by the stealth and shield looks (black while none)
	SAGE2_BIND_TEXTURE_CLOUD,			// cloud shadow layer
	SAGE2_BIND_TEXTURE_MACRO,			// the terrain's macro texture (large-scale variation; white for none)
	SAGE2_BIND_TEXTURE_SHADOW_MAP,		// the sun's shadow map (white while there is none)
	SAGE2_BIND_TEXTURE_TOP_VIEW,		// the terrain top view: scorch marks (transparent while there is none)
	SAGE2_BIND_TEXTURE_SHROUD,			// the map's shroud (Sage2TerrainClass::Get_Object_Shroud; white while there is none)
	SAGE2_BIND_TEXTURE_DEFERRED_DIFFUSE,
	SAGE2_BIND_TEXTURE_DEFERRED_SPECULAR,
	SAGE2_BIND_TEXTURE_DEPTH,
	SAGE2_BIND_TEXTURE_NORMAL_SPEC,
	SAGE2_BIND_TEXTURE_DEPTH_BUFFER,

	SAGE2_BIND_COUNT
};

/// What one draw brings along besides W3D's transforms and lights.
struct Sage2DrawState
{
	float opacity;				// 0..1
	unsigned houseColor;		// 0x00RRGGBB, 0 for none
	float damage;				// 0 (pristine) .. 1 (wrecked)
	bool stealth;
	bool targeted;			// Tiberium Project: C&C4's tint on what an aimed power would reach
	float boundsCenter[3];		// the drawn object's bounding sphere, world space
	float boundsRadius;			// below 0: unknown (the mesh's own position stands for it)
	float buffA[4];				// Tiberium Project: C&C4's RenderBuffEffectA (EMP, Tiberium corrosion, incinerator, -)
	float buffB[4];				// ... and B (mirror coat, personal shield, -, -), 0..1
	float flashPct;				// Tiberium Project: C&C4's FlashPct, through an upgrade flash (1: none)
	Sage2DrawState() : opacity(1.0f), houseColor(0), damage(0.0f), stealth(false), targeted(false), boundsRadius(-1.0f), flashPct(1.0f)
	{
		boundsCenter[0] = boundsCenter[1] = boundsCenter[2] = 0.0f;
		for (int i = 0; i < 4; ++i)
			buffA[i] = buffB[i] = 0.0f;
	}
};

/// Lights the draws made while it lives with the map's lights (Sage2GlobalsClass::Set_Scene_Lights)
class Sage2SceneLightsScope
{
public:
	Sage2SceneLightsScope();
	~Sage2SceneLightsScope();
private:
	bool m_previous;
};

/// Diagnostics: a few lines in Sage2.log next to the game (what loaded, what path each mesh took).
void Sage2_Log(const char* format, ...);

class Sage2GlobalsClass
{
public:
	/// The binding for an effect parameter, from its name and SasBindAddress; SAGE2_BIND_NONE when
	/// the engine has nothing for it (material constants, or values not supported yet).
	static int Resolve(const Sage2EffectClass::Param& param);
	/// Resolves every parameter of a freshly loaded effect.
	static void Resolve_All(Sage2EffectClass& effect);

	/// The frame-level values the scene renderer updates (light buffers come later).
	static void Set_Frame_Buffer_Size(unsigned width, unsigned height);
	static void Set_Scene_Textures(IDirect3DBaseTexture9* deferredDiffuse, IDirect3DBaseTexture9* deferredSpecular,
		IDirect3DBaseTexture9* depth, IDirect3DBaseTexture9* normalSpec);
	/// The clip-space depth buffer the linear-depth pass reads (PostEffect.DepthBufferTexture)
	static void Set_Depth_Buffer_Texture(IDirect3DBaseTexture9* depthBuffer);
	/// Whether the scene has rendered the deferred light buffers this frame (else the forward techniques are used)
	static bool Is_Deferred_Lighting_Available();
	/// Re-binds only the scene's texture parameters (after Set_Scene_Textures changed between passes)
	static void Apply_Scene_Textures(Sage2EffectClass& effect);

	/// Fills every bound parameter of the effect from W3D's current state and the draw's values.
	static void Apply(Sage2EffectClass& effect, const Sage2DrawState& draw);

	/// Tiberium Project @feature One of the scene's stand-in textures ("white", "black", "grey") by
	/// name, as a SAGE2_BIND_TEXTURE_* binding, or SAGE2_BIND_NONE; and that texture set on one of the
	/// effect's parameters (a material's "Key=*white": a converted Kane's Wrath material that needs no
	/// scroll on its house colour). Also C&C4's water's own (its puddles' material): "watercube" the
	/// reflection cube its scene script gives the water, "waternormal" its ripples' normal map, and
	/// "scene" the frame as drawn so far, which it refracts.
	static int Stand_In_Binding(const char* name);
	static void Apply_Stand_In(Sage2EffectClass& effect, int param, int binding);

	/// Tiberium Project @bugfix The map's own lights, for the terrain and what lies on it (roads,
	/// tracks, water, and the deferred light pass behind them). The terrain draws without a light
	/// environment, so W3D leaves the lights of the last object drawn on the device; read from
	/// there, the ground took the lights of whatever unit, building or placement ghost came before
	/// it (red under a red "can't build here" ghost, washed out under a highlighted building). The
	/// display feeds the map's lights every frame (ambient, then up to three lights: colour and the
	/// direction towards the light); while Use_Scene_Lights(true) is in force, Apply() takes the
	/// ambient and directional lights from them. Use_Scene_Lights returns the previous setting.
	static void Set_Scene_Lights(const float ambient[3], const float diffuse[][3], const float toLight[][3], int count);
	static bool Use_Scene_Lights(bool use);

	/// Tiberium Project @feature Whether the light colours go to the effects in linear light
	/// (Options.ini Sage2LinearLights). RA3 and C&C4 store a map's light colours as picked, in
	/// display (gamma) values, and their effects light in linear light: their shaders' own default
	/// lights are the maps' colours to the power 2.2 (Common.fxh). Without it a map's ambient lit
	/// two or three times as strongly next to its sun as those games light it, and the ground came
	/// out flat and pale.
	static void Set_Linear_Lights(bool linear);
	/// Tiberium Project @feature The ground's macro texture (Options.ini Sage2TerrainMacro): a
	/// map-wide noise multiplied over the terrain, one repeat every 66 cells, that breaks up the
	/// repetition of its textures across wide fields. Every RA3 and C&C4 skirmish map names
	/// TSNoiseUrb (EnvironmentData); "none" leaves the ground as it is.
	static void Set_Macro_Texture(const char* name);
	/// Tiberium Project @feature C&C4's cloud shadows (its Weather asset's Cloud): the cloud texture repeats every
	/// sizeX by sizeY world units and drifts offsetX, offsetY of a repeat a second (C&C4's Weather.xml: 660 by 660,
	/// -0.04 and 0; a map's own Weather may set another drift). texture: the map's own cloud texture (empty, or one
	/// that cannot be loaded: TSCloudMed). Read by C&C4's terrain and object effects.
	static void Set_Clouds(float sizeX, float sizeY, float offsetX, float offsetY, const char* texture);
	/// Tiberium Project @feature C&C4's storm lightning: what a flash adds to the ambient light now (0: none).
	/// C&C4 adds it to the scene's ambient light, which its effects read as AmbientLightColor as it stands, so
	/// it goes on after the light colour (and the lamps' and fires' ambient).
	static void Set_Lightning(float ambient);
	static float Get_Lightning();
	static bool Get_Linear_Lights();

	/// Releases the stand-in textures (before the device goes away).
	static void Shutdown();
};
