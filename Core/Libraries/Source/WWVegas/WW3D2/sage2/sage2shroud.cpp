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

// Tiberium Project @feature C&C4's shroud (see sage2shroud.h)
#include "sage2shroud.h"
#include <math.h>
#include <string.h>
#include <vector>
#include "camera.h"
#include "dx8caps.h"
#include "dx8wrapper.h"
#include "sage2globals.h"
#include "sage2ssao.h"
#include "sage2texture.h"
#include "ww3d.h"
#include "../shaders/shroud_overlay_ps.h"	// from shaders/shroud_overlay.asm (shaders/d3dasm.py)
#include "../shaders/shroud_distortion_ps.h"	// from shaders/shroud_distortion.asm

namespace
{
	enum InitState { NOT_TRIED, READY, UNAVAILABLE };

	// C&C4's values: ShroudEffect.fx (the veil), GlobalData/ShroudColor.xml (its colours, restated by
	// every official map that sets them), Common.fxh (the map's border), PostFX_Bloom.fx (the blur's
	// taps) and ShroudEffect.scrapeh (the blur runs on the shroud's own texture, a cell a texel)
	const float CLEAR_FROM = 0.95f;					// the veil: smoothstep(0.95, 0, shroud)
	const float CLOUD_BRIGHTNESS = 0.075f * 0.5f;	// CloudABright, CloudBBright
	const float CLOUD_TILING = 10.0f;				// the clouds repeat ten times over the shroud texture
	const float CLOUD_SPEED_A = 0.05f;				// texture widths a second, toward minus u
	const float CLOUD_SPEED_B = 0.01f;
	const float COLOR_A = 77.0f / 255.0f;			// ShroudColorA (grey)
	const float COLOR_B = 179.0f / 255.0f;			// ShroudColorB (grey)
	const float BORDER_INNER = 0.4f;				// MAP_BORDER_INNER_EDGE_ALPHA
	// Tiberium Project @feature 10.25 C&C4's octagon (its engine sets Terrain.Map.OctBoundary and OctAltCoodTransform
	// for every map): the border fade also along the two diagonals, measured from the playable area's middle turned 45
	// degrees, out to 0.75 * sqrt(2) times the playable area's longer side; the corners cut at 45 degrees
	const float OCTAGON_SIZE = 0.75f;
	const int BLUR_RADIUS = 5;
	const unsigned BLUR_WEIGHTS[2 * BLUR_RADIUS + 1] = { 1, 10, 45, 120, 210, 252, 210, 120, 45, 10, 1 };	// a binomial, sum 1024
	const char* const CLOUD_TEXTURE_A = "ShroudCloudA";
	const char* const CLOUD_TEXTURE_B = "ShroudCloudB";
	// Tiberium Project @feature C&C4's shroud distortion (ShroudEffect.fx, ShroudDistortion; Common.scrapeh binds
	// WW3D.FilteredNoise to the static stream's filtered_noise): three layers of its noise, drifting
	const char* const NOISE_TEXTURE = "filtered_noise";
	const float NOISE_FROM = 0.22f, NOISE_TO = 0.95f;	// where the shroud is part-way
	const float NOISE_EASE = 0.9f;						// eased back to no shift by smoothstep(0, 0.9, shroud)
	const float NOISE_SCALE[3][2] = { { 24.0f, 24.0f }, { 24.0f, 24.0f }, { 30.0f, 15.0f } };
	const float NOISE_DRIFT[3][2] = { { 0.025f, 0.0125f }, { -0.025f, 0.0125f }, { -0.005f, -0.01f } };	// a second
	const unsigned MISSES_TO_GIVE_UP = 2;		// frames whose scene was drawn without the shroud

	bool s_enabled = false;
	float s_fogStrength = 1.0f;
	InitState s_state = NOT_TRIED;
	IDirect3DPixelShader9* s_shader = nullptr;
	IDirect3DPixelShader9* s_distortionShader = nullptr;	// Tiberium Project @feature (none: no shroud distortion)
	IDirect3DTexture9* s_texture = nullptr;		// the blurred shroud (managed: it outlives a device reset)
	IDirect3DStateBlock9* s_savedState = nullptr;
	std::vector<unsigned char> s_grid;			// the levels as the texture lays them out
	std::vector<unsigned> s_across;				// the grid blurred across, times 1024
	std::vector<unsigned char> s_blurred;		// the region being uploaded
	int s_width = 0, s_height = 0;				// the texture's
	unsigned char s_borderLevel = 0;
	float s_cellWidth = 10.0f, s_cellHeight = 10.0f;
	float s_mapWidth = 0.0f, s_mapHeight = 0.0f, s_mapBorder = 0.0f;
	float s_borderReach = 0.0f;	// Tiberium Project @feature (10.23) the ground drawn past the map's edge reaches this far
	int s_cellsX = 0, s_cellsY = 0;			// Tiberium Project @feature (10.23) the cells in the grid
	unsigned char s_borderDrawn = 0;		// the border's level as drawn
	bool s_borderExtended = false;			// Tiberium Project @feature (10.23) the border carries the edge cells outward
	bool s_octagon = false;		// Tiberium Project @feature 10.25 the map is C&C4's octagon (Set_Octagon)
	bool s_pending = false;		// W3DShroud left its texture white: the scene is to have the shroud drawn over it
	unsigned s_flushes = 0;		// scenes flushed since the last frame began
	unsigned s_misses = 0;
	bool s_failed = false;		// drawing was missed: Zero Hour's own shroud until the device is reset
	bool s_loggedOn = false;
	// Tiberium Project @feature the view the veil was last drawn in, for the distortion drawn after it
	bool s_drawnThisFrame = false;
	float s_viewConstants[6][4];	// c0 to c5 of the veil: the inverse view and projection, depth, shroud
	D3DVIEWPORT9 s_lastView;
	float s_lastFrameWidth = 1.0f, s_lastFrameHeight = 1.0f;
	bool s_loggedDistortion = false;

	template <class T> void Release(T*& p) { if (p) { p->Release(); p = nullptr; } }

	bool Init(IDirect3DDevice9* device)
	{
		s_state = UNAVAILABLE;
		if (DX8Wrapper::Get_Current_Caps()->Get_Pixel_Shader_Major_Version() < 2)
		{
			Sage2_Log("shroud: no pixel shader 2.0; Zero Hour's shroud");
			return false;
		}
		if (FAILED(device->CreatePixelShader(ShroudOverlayPixelShader, &s_shader)))
		{
			s_shader = nullptr;
			Sage2_Log("shroud: the shader could not be made; Zero Hour's shroud");
			return false;
		}
		// Tiberium Project @feature the shroud's distortion: a shader of its own; without it, none
		if (FAILED(device->CreatePixelShader(ShroudDistortionPixelShader, &s_distortionShader)))
		{
			s_distortionShader = nullptr;
			Sage2_Log("shroud: the distortion shader could not be made; no distortion at the shroud's edges");
		}
		s_state = READY;
		return true;
	}

	int Clamp(int v, int lo, int hi) { return v < lo ? lo : (v > hi ? hi : v); }

	// the level a cell is drawn at: fogged ground (from the game's fog level up) brought toward clear
	// by the fog strength; shrouded ground as it is
	unsigned char Drawn_Level(unsigned char level, unsigned char fogLevel)
	{
		if (level < fogLevel || s_fogStrength >= 1.0f)
			return level;
		const float hidden = (255.0f - (float)level) * (s_fogStrength > 0.0f ? s_fogStrength : 0.0f);
		return (unsigned char)(255.0f - hidden + 0.5f);
	}

	// the border round the cells and the texture's spare texels: the border's level, or (10.23) each the nearest cell's
	void Fill_Border()
	{
		for (int y = 0; y < s_height; ++y)
			for (int x = 0; x < s_width; ++x)
			{
				if (x >= 1 && x <= s_cellsX && y >= 1 && y <= s_cellsY)
					continue;
				s_grid[(size_t)y * s_width + x] = s_borderExtended
					? s_grid[(size_t)Clamp(y, 1, s_cellsY) * s_width + Clamp(x, 1, s_cellsX)] : s_borderDrawn;
			}
	}

	// the grid blurred and uploaded where cells [x0, x1) x [y0, y1) changed, or all of it
	void Blur_And_Upload(int x0, int y0, int x1, int y1, bool whole)
	{
		// blurred where the change reaches (C&C4's 11 taps across, then down; clamped at the texture's edge,
		// as its sampler is), the whole texture when everything changed
		const int rx0 = whole ? 0 : Clamp(x0 + 1 - BLUR_RADIUS, 0, s_width);
		const int rx1 = whole ? s_width : Clamp(x1 + 1 + BLUR_RADIUS, 0, s_width);
		const int ry0 = whole ? 0 : Clamp(y0 + 1 - BLUR_RADIUS, 0, s_height);
		const int ry1 = whole ? s_height : Clamp(y1 + 1 + BLUR_RADIUS, 0, s_height);
		const int ay0 = Clamp(ry0 - BLUR_RADIUS, 0, s_height), ay1 = Clamp(ry1 + BLUR_RADIUS, 0, s_height);
		for (int y = ay0; y < ay1; ++y)
		{
			const unsigned char* row = &s_grid[(size_t)y * s_width];
			unsigned* out = &s_across[(size_t)y * s_width];
			for (int x = rx0; x < rx1; ++x)
			{
				unsigned sum = 0;
				for (int k = -BLUR_RADIUS; k <= BLUR_RADIUS; ++k)
					sum += BLUR_WEIGHTS[k + BLUR_RADIUS] * row[Clamp(x + k, 0, s_width - 1)];
				out[x] = sum;
			}
		}
		const int rw = rx1 - rx0, rh = ry1 - ry0;
		s_blurred.resize((size_t)rw * rh);
		for (int y = ry0; y < ry1; ++y)
			for (int x = rx0; x < rx1; ++x)
			{
				unsigned long long sum = 0;
				for (int k = -BLUR_RADIUS; k <= BLUR_RADIUS; ++k)
					sum += (unsigned long long)BLUR_WEIGHTS[k + BLUR_RADIUS] * s_across[(size_t)Clamp(y + k, 0, s_height - 1) * s_width + x];
				s_blurred[(size_t)(y - ry0) * rw + (x - rx0)] = (unsigned char)((sum + 524288ull) >> 20);	// / (1024 * 1024)
			}
		RECT rect = { rx0, ry0, rx1, ry1 };
		D3DLOCKED_RECT locked;
		if (FAILED(s_texture->LockRect(0, &locked, &rect, 0)))
			return;
		for (int y = 0; y < rh; ++y)
		{
			unsigned char* dst = (unsigned char*)locked.pBits + (size_t)y * locked.Pitch;
			const unsigned char* src = &s_blurred[(size_t)y * rw];
			for (int x = 0; x < rw; ++x, dst += 4)
				dst[0] = dst[1] = dst[2] = dst[3] = src[x];
		}
		s_texture->UnlockRect(0);
	}

	// the 4x4 inverse (row vectors, as Direct3D's), in double; false when singular
	bool Invert(const float m[16], double out[16])
	{
		double a[4][8];
		for (int r = 0; r < 4; ++r)
			for (int c = 0; c < 8; ++c)
				a[r][c] = c < 4 ? (double)m[r * 4 + c] : (c - 4 == r ? 1.0 : 0.0);
		for (int c = 0; c < 4; ++c)
		{
			int pivot = c;
			for (int r = c + 1; r < 4; ++r)
				if (fabs(a[r][c]) > fabs(a[pivot][c]))
					pivot = r;
			if (fabs(a[pivot][c]) < 1.0e-12)
				return false;
			if (pivot != c)
				for (int k = 0; k < 8; ++k)
				{
					const double t = a[c][k]; a[c][k] = a[pivot][k]; a[pivot][k] = t;
				}
			const double inv = 1.0 / a[c][c];
			for (int k = 0; k < 8; ++k)
				a[c][k] *= inv;
			for (int r = 0; r < 4; ++r)
				if (r != c && a[r][c] != 0.0)
				{
					const double f = a[r][c];
					for (int k = 0; k < 8; ++k)
						a[r][k] -= f * a[c][k];
				}
		}
		for (int r = 0; r < 4; ++r)
			for (int c = 0; c < 4; ++c)
				out[r * 4 + c] = a[r][c + 4];
		return true;
	}

	// C&C4's border curve along one axis (Common.fxh): fade = (a p + b) p + 0.4, a parabola through
	// 0.4 at both edges of the playable size, near 1 at the border's far end; (0, 0): no border
	void Border_Curve(float size, float border, float cell, float& a, float& b)
	{
		a = b = 0.0f;
		if (size <= 0.0f)
			return;
		float m = border > cell ? border : cell;
		if (m > size * 0.5f)
			m = size * 0.5f;
		const float d = m * (size - m);
		if (d <= 0.0f)
			return;
		a = (1.0f - BORDER_INNER) / d;
		b = -(1.0f - BORDER_INNER) * size / d;
	}

	// Tiberium Project @feature 10.25 C&C4's octagon (CNC4.game, its map bindings): the frame its diagonal fade is
	// measured in, q = (x cos - y sin + tx, x sin + y cos + ty), the position less the playable area's middle turned by
	// 45 degrees, plus half the octagon's size, which runs 0 to size across it; false for no octagon
	bool Octagon_Frame(float width, float height, float& cosA, float& sinA, float& tx, float& ty, float& size)
	{
		if (!s_octagon || width <= 0.0f || height <= 0.0f)
			return false;
		cosA = sinA = sqrtf(0.5f);
		size = OCTAGON_SIZE * sqrtf(2.0f) * (width > height ? width : height);
		tx = -0.5f * width * cosA + 0.5f * height * sinA + 0.5f * size;
		ty = -0.5f * width * sinA - 0.5f * height * cosA + 0.5f * size;
		return true;
	}

	// C&C4's fade along one of the four (CalcMapBorderFactor's parabola): its curve's value at p
	float Border_Fade(float p, float a, float b)
	{
		return (a * p + b) * p + BORDER_INNER;
	}

	void Bind(IDirect3DDevice9* device, DWORD stage, IDirect3DBaseTexture9* texture, D3DTEXTUREFILTERTYPE filter, D3DTEXTUREADDRESS address)
	{
		device->SetTexture(stage, texture);
		device->SetSamplerState(stage, D3DSAMP_MINFILTER, filter);
		device->SetSamplerState(stage, D3DSAMP_MAGFILTER, filter);
		device->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSU, address);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSV, address);
		device->SetSamplerState(stage, D3DSAMP_SRGBTEXTURE, FALSE);
	}
}

//-------------------------------------------------------------------------------------------------
void Sage2ShroudClass::Set_Enabled(bool enabled)
{
	s_enabled = enabled;
	D3D8On9_Set_Readable_Depth(enabled || Sage2SSAOClass::Is_Enabled());	// the next device made gets a depth buffer the shaders can read
}

bool Sage2ShroudClass::Is_Enabled() { return s_enabled; }

void Sage2ShroudClass::Set_Fog_Strength(float strength)
{
	s_fogStrength = strength < 0.0f ? 0.0f : (strength > 1.0f ? 1.0f : strength);
}

//-------------------------------------------------------------------------------------------------
bool Sage2ShroudClass::Is_Active()
{
	if (!s_enabled || s_failed || s_state == UNAVAILABLE)
		return false;
	IDirect3DDevice8* device8 = DX8Wrapper::_Get_D3D_Device8();
	if (device8 == nullptr || device8->Get_Readable_Depth() == nullptr || device8->Get_Readable_Depth_Surface() == nullptr)
		return false;
	if (s_state == NOT_TRIED && !Init(device8->Get_D3D9()))
		return false;
	return s_state == READY;
}

//-------------------------------------------------------------------------------------------------
void Sage2ShroudClass::Set_Levels(const unsigned char* levels, int cellsX, int cellsY, int texWidth, int texHeight,
	unsigned char borderLevel, unsigned char fogLevel, float cellWidth, float cellHeight, int x0, int y0, int x1, int y1)
{
	if (levels == nullptr || cellsX <= 0 || cellsY <= 0 || texWidth < cellsX + 2 || texHeight < cellsY + 2)
		return;
	IDirect3DDevice8* device8 = DX8Wrapper::_Get_D3D_Device8();
	if (device8 == nullptr)
		return;
	IDirect3DDevice9* device = device8->Get_D3D9();
	bool whole = false;
	if (s_texture == nullptr || texWidth != s_width || texHeight != s_height)
	{
		Release(s_texture);
		s_width = s_height = 0;
		if (FAILED(device->CreateTexture((UINT)texWidth, (UINT)texHeight, 1, 0, D3DFMT_A8R8G8B8, D3DPOOL_MANAGED, &s_texture, nullptr)))
		{
			s_texture = nullptr;
			Sage2_Log("shroud: could not make its %dx%d texture", texWidth, texHeight);
			return;
		}
		s_width = texWidth;
		s_height = texHeight;
		s_grid.assign((size_t)texWidth * texHeight, borderLevel);
		s_across.assign((size_t)texWidth * texHeight, 0u);
		whole = true;
	}
	s_cellWidth = cellWidth > 0.0f ? cellWidth : 10.0f;
	s_cellHeight = cellHeight > 0.0f ? cellHeight : 10.0f;
	if (borderLevel != s_borderLevel)
	{
		s_borderLevel = borderLevel;
		whole = true;
	}
	s_cellsX = cellsX;
	s_cellsY = cellsY;
	s_borderDrawn = Drawn_Level(borderLevel, fogLevel);
	const bool extended = s_borderReach > 0.0f;	// Tiberium Project @feature (10.23)
	if (extended != s_borderExtended)
	{
		s_borderExtended = extended;
		whole = true;
	}
	// the cells changed, at their texels (cell (0, 0) at texel (1, 1)); the border round them and the
	// texture's spare texels all at the border's level
	if (whole)
	{
		memset(&s_grid[0], s_borderDrawn, s_grid.size());
		x0 = 0; y0 = 0; x1 = cellsX; y1 = cellsY;
	}
	x0 = Clamp(x0, 0, cellsX); x1 = Clamp(x1, 0, cellsX);
	y0 = Clamp(y0, 0, cellsY); y1 = Clamp(y1, 0, cellsY);
	if (x0 >= x1 || y0 >= y1)
		return;
	for (int y = y0; y < y1; ++y)
		for (int x = x0; x < x1; ++x)
			s_grid[(size_t)(y + 1) * s_width + (x + 1)] = Drawn_Level(levels[(size_t)y * cellsX + x], fogLevel);

	// Tiberium Project @feature (10.23) with ground drawn past the map's edge, the border carries each edge cell outward
	// (what is seen at the edge is seen past it; the fade darkens it): so whenever an edge cell changes
	if (s_borderExtended && (whole || x0 == 0 || y0 == 0 || x1 == cellsX || y1 == cellsY))
	{
		Fill_Border();
		whole = true;
	}
	Blur_And_Upload(x0, y0, x1, y1, whole);
}

//-------------------------------------------------------------------------------------------------
void Sage2ShroudClass::Set_Map_Extent(float width, float height, float border)
{
	s_mapWidth = width;
	s_mapHeight = height;
	s_mapBorder = border;
}

//-------------------------------------------------------------------------------------------------
void Sage2ShroudClass::Set_Border_Reach(float reach)
{
	s_borderReach = reach > 0.0f ? reach : 0.0f;
}

float Sage2ShroudClass::Get_Border_Reach() { return s_borderReach; }

//-------------------------------------------------------------------------------------------------
void Sage2ShroudClass::Set_Octagon(bool octagon)
{
	s_octagon = octagon;
}

bool Sage2ShroudClass::Is_Octagon() { return s_octagon; }

//-------------------------------------------------------------------------------------------------
float Sage2ShroudClass::Border_Factor(float x, float y, float width, float height, float border, float cell)
{
	// C&C4's CalcMapBorderFactor: the largest of the curves, saturated, none at all inside (0.4 or less)
	float a, b, fade = 0.0f;
	float along[4];
	int n = 0;
	Border_Curve(width, border, cell, a, b);
	if (a != 0.0f)
		along[n++] = Border_Fade(x, a, b);
	Border_Curve(height, border, cell, a, b);
	if (a != 0.0f)
		along[n++] = Border_Fade(y, a, b);
	float cosA, sinA, tx, ty, size;
	if (Octagon_Frame(width, height, cosA, sinA, tx, ty, size))
	{
		Border_Curve(size, border, cell, a, b);
		if (a != 0.0f)
		{
			along[n++] = Border_Fade(x * cosA - y * sinA + tx, a, b);
			along[n++] = Border_Fade(x * sinA + y * cosA + ty, a, b);
		}
	}
	for (int i = 0; i < n; ++i)
		if (along[i] > fade)
			fade = along[i];
	if (fade <= BORDER_INNER)
		return 1.0f;
	return fade >= 1.0f ? 0.0f : 1.0f - fade;
}

//-------------------------------------------------------------------------------------------------
void Sage2ShroudClass::Draw_This_Frame()
{
	// the last frame drew its scene and never the shroud over it
	if (s_pending && s_flushes > 0)
	{
		if (++s_misses >= MISSES_TO_GIVE_UP && !s_failed)
		{
			s_failed = true;
			Sage2_Log("shroud: its scene was drawn without it %u times (no readable depth buffer under it); Zero Hour's shroud", s_misses);
		}
	}
	else if (!s_pending)
		s_misses = 0;
	s_pending = true;
	s_flushes = 0;
}

//-------------------------------------------------------------------------------------------------
bool Sage2ShroudClass::Apply(CameraClass& camera)
{
	++s_flushes;
	s_drawnThisFrame = false;
	if (!s_pending || s_texture == nullptr || s_state != READY)
		return false;
	// Tiberium Project @feature (10.23) ground past the map's edge drawn or no longer: the border again
	if ((s_borderReach > 0.0f) != s_borderExtended && s_cellsX > 0 && s_cellsY > 0)
	{
		s_borderExtended = s_borderReach > 0.0f;
		Fill_Border();
		Blur_And_Upload(0, 0, s_cellsX, s_cellsY, true);
	}
	IDirect3DDevice8* device8 = DX8Wrapper::_Get_D3D_Device8();
	if (device8 == nullptr)
		return false;
	IDirect3DTexture9* depthTexture = device8->Get_Readable_Depth();
	IDirect3DSurface9* depthSurface = device8->Get_Readable_Depth_Surface();
	if (depthTexture == nullptr || depthSurface == nullptr)
		return false;
	IDirect3DDevice9* device = device8->Get_D3D9();
	// only over the scene drawn with that depth buffer (not a pass into a texture)
	IDirect3DSurface9* currentDepth = nullptr;
	device->GetDepthStencilSurface(&currentDepth);
	const bool ours = currentDepth == depthSurface;
	if (currentDepth != nullptr)
		currentDepth->Release();
	if (!ours)
		return false;
	IDirect3DSurface9* frame = nullptr;
	if (FAILED(device->GetRenderTarget(0, &frame)) || frame == nullptr)
		return false;
	D3DSURFACE_DESC frameDesc, depthDesc;
	frame->GetDesc(&frameDesc);
	depthTexture->GetLevelDesc(0, &depthDesc);
	frame->Release();
	if (frameDesc.Width != depthDesc.Width || frameDesc.Height != depthDesc.Height)
		return false;
	if (s_savedState == nullptr && FAILED(device->CreateStateBlock(D3DSBT_ALL, &s_savedState)))
	{
		s_savedState = nullptr;
		return false;
	}

	// the scene's view and its camera's transforms (as the device takes them: the sorted passes
	// before this leave their own in it): a pixel's world position from its device coordinates
	D3DVIEWPORT9 view;
	device->GetViewport(&view);
	Matrix4x4 projectionMatrix;
	camera.Get_D3D_Projection_Matrix(&projectionMatrix);
	projectionMatrix = projectionMatrix.Transpose();
	Matrix3D cameraView;
	camera.Get_View_Matrix(&cameraView);
	const Matrix4x4 viewMatrix = Matrix4x4(cameraView).Transpose();
	const float* v = (const float*)&viewMatrix;	// D3DMATRIX order, row vectors
	const float* p = (const float*)&projectionMatrix;
	float viewProjection[16];
	for (int r = 0; r < 4; ++r)
		for (int c = 0; c < 4; ++c)
			viewProjection[r * 4 + c] = v[r * 4 + 0] * p[0 * 4 + c] + v[r * 4 + 1] * p[1 * 4 + c] + v[r * 4 + 2] * p[2 * 4 + c] + v[r * 4 + 3] * p[3 * 4 + c];
	double inverse[16];
	if (!Invert(viewProjection, inverse))
		return false;
	s_pending = false;
	s_misses = 0;

	float constants[18][4];
	memset(constants, 0, sizeof(constants));
	for (int c = 0; c < 4; ++c)	// by column: world.c = (ndc, 1) . column c
		for (int r = 0; r < 4; ++r)
			constants[c][r] = (float)inverse[r * 4 + c];
	const float depthRange = view.MaxZ - view.MinZ;
	constants[4][0] = depthRange > 0.0f ? 1.0f / depthRange : 1.0f;
	constants[4][1] = depthRange > 0.0f ? -view.MinZ / depthRange : 0.0f;
	// as Zero Hour maps the world onto its shroud texture: cell (0, 0) at texel (1, 1). (Tiberium Project @bugfix
	// each offset pair is stored v, u and read through the .wzyx swizzle: ps_2_0 has no .zwzw, and Direct3D 9
	// refused the shader)
	constants[5][0] = 1.0f / (s_cellWidth * (float)s_width);
	constants[5][1] = 1.0f / (s_cellHeight * (float)s_height);
	constants[5][2] = 1.0f / (float)s_height;
	constants[5][3] = 1.0f / (float)s_width;
	const double seconds = (double)WW3D::Get_Sync_Time() * 0.001;
	constants[6][0] = constants[6][1] = CLOUD_TILING;
	constants[6][3] = -(float)fmod(seconds * CLOUD_SPEED_A, 1.0);
	constants[7][0] = constants[7][1] = CLOUD_TILING;
	constants[7][3] = -(float)fmod(seconds * CLOUD_SPEED_B, 1.0);
	for (int i = 0; i < 3; ++i)
	{
		constants[8][i] = COLOR_A * CLOUD_BRIGHTNESS;
		constants[9][i] = COLOR_B * CLOUD_BRIGHTNESS;
	}
	// Tiberium Project @feature (10.23) with ground drawn past the map's edge, the fade past the playable area's sides
	// runs out from each side on its own to where that ground reaches, 0.6 at the side as C&C4's, black at the
	// reach (C&C4's curve runs across the whole map, so it cannot reach past half of it); an octagon's diagonals
	// keep the map's own border (C&C4's cut corners). Without it, C&C4's curve, and c16, c17 change nothing
	if (s_borderReach > s_mapBorder)
	{
		const float k = (1.0f - BORDER_INNER) / s_borderReach;
		constants[16][0] = constants[16][1] = -k;
		constants[17][0] = constants[17][1] = k;
		constants[17][2] = BORDER_INNER - k * s_mapHeight;
		constants[17][3] = BORDER_INNER - k * s_mapWidth;
	}
	else
	{
		Border_Curve(s_mapWidth, s_mapBorder, s_cellWidth, constants[10][0], constants[10][3]);
		Border_Curve(s_mapHeight, s_mapBorder, s_cellHeight, constants[10][1], constants[10][2]);
		constants[17][2] = constants[17][3] = BORDER_INNER;
	}
	constants[11][0] = BORDER_INNER;
	constants[11][1] = 1.0f;
	constants[11][2] = -1.0f / CLEAR_FROM;
	constants[12][0] = 3.0f;
	constants[12][1] = -2.0f;
	// Tiberium Project @feature 10.25 a C&C4 map's octagon: the fade along its diagonals too (c13 to c15; all 0, no
	// octagon: the diagonals' fade is then 0.4 everywhere, which changes nothing)
	float cosA, sinA, tx, ty, size;
	if (Octagon_Frame(s_mapWidth, s_mapHeight, cosA, sinA, tx, ty, size))
	{
		constants[13][0] = cosA;
		constants[13][1] = sinA;
		constants[13][2] = cosA;
		constants[13][3] = -sinA;
		constants[14][0] = tx;
		constants[14][1] = ty;
		Border_Curve(size, s_mapBorder, s_cellWidth, constants[15][0], constants[15][3]);
		constants[15][1] = constants[15][0];
		constants[15][2] = constants[15][3];
	}

	IDirect3DBaseTexture9* cloudA = Sage2TextureClass::Get(CLOUD_TEXTURE_A);
	IDirect3DBaseTexture9* cloudB = Sage2TextureClass::Get(CLOUD_TEXTURE_B);
	if (!s_loggedOn)
	{
		s_loggedOn = true;
		Sage2_Log("shroud: C&C4's, over the scene: %dx%d texels of %.0fx%.0f, fogged ground at %.2f of its level, map %.0fx%.0f, border %.0f%s; "
			"clouds %s, %s", s_width, s_height, s_cellWidth, s_cellHeight, s_fogStrength, s_mapWidth, s_mapHeight, s_mapBorder,
			s_octagon ? " (an octagon: C&C4's)" : "", cloudA != nullptr ? "A" : "no A", cloudB != nullptr ? "B" : "no B");
	}

	s_savedState->Capture();
	// the depth buffer is read, not bound
	device->SetDepthStencilSurface(nullptr);
	device->SetVertexShader(nullptr);
	device->SetPixelShader(s_shader);
	device->SetPixelShaderConstantF(0, &constants[0][0], 18);
	device->SetRenderState(D3DRS_ZENABLE, FALSE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE);
	Bind(device, 0, depthTexture, D3DTEXF_POINT, D3DTADDRESS_CLAMP);
	Bind(device, 1, s_texture, D3DTEXF_LINEAR, D3DTADDRESS_CLAMP);
	Bind(device, 2, cloudA, D3DTEXF_POINT, D3DTADDRESS_WRAP);
	Bind(device, 3, cloudB, D3DTEXF_POINT, D3DTADDRESS_WRAP);

	// the view's rectangle (pretransformed: pixel centres on the texels' centres): t0 the frame's
	// texture coordinates, t1 the device's x and y
	struct Vertex { float x, y, z, rhw; float u0, v0, u1, v1; };
	const float W = (float)frameDesc.Width, H = (float)frameDesc.Height;
	const float x0 = (float)view.X - 0.5f, y0 = (float)view.Y - 0.5f;
	const float x1 = (float)(view.X + view.Width) - 0.5f, y1 = (float)(view.Y + view.Height) - 0.5f;
	const float u0 = (float)view.X / W, v0 = (float)view.Y / H;
	const float u1 = (float)(view.X + view.Width) / W, v1 = (float)(view.Y + view.Height) / H;
	const Vertex quad[4] =
	{
		{ x0, y0, 0.0f, 1.0f, u0, v0, -1.0f,  1.0f },
		{ x1, y0, 0.0f, 1.0f, u1, v0,  1.0f,  1.0f },
		{ x0, y1, 0.0f, 1.0f, u0, v1, -1.0f, -1.0f },
		{ x1, y1, 0.0f, 1.0f, u1, v1,  1.0f, -1.0f },
	};
	// the texture coordinates as given (the shroud and water passes before leave generated and
	// transformed coordinates on their stages)
	for (DWORD s = 0; s < 2; ++s)
	{
		device->SetTextureStageState(s, D3DTSS_TEXCOORDINDEX, s);
		device->SetTextureStageState(s, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
	}
	device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX2);
	device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));

	for (DWORD s = 0; s < 4; ++s)
		device->SetTexture(s, nullptr);
	device->SetDepthStencilSurface(depthSurface);
	s_savedState->Apply();
	DX8Wrapper::Invalidate_Shader_Constants();

	// Tiberium Project @feature the view kept for the shroud's distortion, drawn next in the distortion pass
	memcpy(s_viewConstants, constants, sizeof(s_viewConstants));
	s_lastView = view;
	s_lastFrameWidth = W;
	s_lastFrameHeight = H;
	s_drawnThisFrame = true;
	return true;
}

//-------------------------------------------------------------------------------------------------
bool Sage2ShroudClass::Has_Distortion()
{
	return s_drawnThisFrame && s_distortionShader != nullptr && Sage2TextureClass::Get(NOISE_TEXTURE) != nullptr;
}

//-------------------------------------------------------------------------------------------------
void Sage2ShroudClass::Draw_Distortion()
{
	if (!Has_Distortion())
		return;
	IDirect3DDevice8* device8 = DX8Wrapper::_Get_D3D_Device8();
	IDirect3DTexture9* depthTexture = device8 != nullptr ? device8->Get_Readable_Depth() : nullptr;
	IDirect3DSurface9* depthSurface = device8 != nullptr ? device8->Get_Readable_Depth_Surface() : nullptr;
	if (depthTexture == nullptr || depthSurface == nullptr)
		return;
	IDirect3DDevice9* device = device8->Get_D3D9();
	IDirect3DBaseTexture9* noise = Sage2TextureClass::Get(NOISE_TEXTURE);

	// c0 to c5 as the veil had them; the noise's layers, each (u scale, v scale, v offset, u offset) as .wzyx reads
	// it, their drift kept within one repeat of the wrapped texture
	float constants[12][4];
	memset(constants, 0, sizeof(constants));
	memcpy(constants, s_viewConstants, sizeof(s_viewConstants));
	const double seconds = (double)WW3D::Get_Sync_Time() * 0.001;
	for (int layer = 0; layer < 3; ++layer)
	{
		constants[6 + layer][0] = NOISE_SCALE[layer][0];
		constants[6 + layer][1] = NOISE_SCALE[layer][1];
		constants[6 + layer][2] = (float)fmod(seconds * NOISE_DRIFT[layer][1], 1.0);
		constants[6 + layer][3] = (float)fmod(seconds * NOISE_DRIFT[layer][0], 1.0);
	}
	constants[9][0] = 0.33f;
	constants[9][1] = 0.5f;
	constants[9][2] = 0.25f;
	constants[9][3] = 1.0f / NOISE_EASE;
	constants[10][0] = -2.0f;
	constants[10][1] = 3.0f;
	constants[10][2] = 0.5f;
	constants[10][3] = NOISE_FROM;
	constants[11][0] = NOISE_TO;
	constants[11][1] = 1.0f;
	if (!s_loggedDistortion)
	{
		s_loggedDistortion = true;
		Sage2_Log("shroud: C&C4's distortion at its edges (%.2f to %.2f), noise %s", NOISE_FROM, NOISE_TO, NOISE_TEXTURE);
	}

	// the depth buffer is read, not bound, for this quad; the distortion pass's states otherwise (its End puts
	// everything back)
	device->SetDepthStencilSurface(nullptr);
	device->SetVertexShader(nullptr);
	device->SetPixelShader(s_distortionShader);
	device->SetPixelShaderConstantF(0, &constants[0][0], 12);
	device->SetRenderState(D3DRS_ZENABLE, FALSE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
	device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
	device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
	device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0F);
	Bind(device, 0, depthTexture, D3DTEXF_POINT, D3DTADDRESS_CLAMP);
	Bind(device, 1, s_texture, D3DTEXF_LINEAR, D3DTADDRESS_CLAMP);
	Bind(device, 2, noise, D3DTEXF_POINT, D3DTADDRESS_WRAP);

	struct Vertex { float x, y, z, rhw; float u0, v0, u1, v1; };
	const D3DVIEWPORT9& view = s_lastView;
	const float W = s_lastFrameWidth, H = s_lastFrameHeight;
	const float x0 = (float)view.X - 0.5f, y0 = (float)view.Y - 0.5f;
	const float x1 = (float)(view.X + view.Width) - 0.5f, y1 = (float)(view.Y + view.Height) - 0.5f;
	const float u0 = (float)view.X / W, v0 = (float)view.Y / H;
	const float u1 = (float)(view.X + view.Width) / W, v1 = (float)(view.Y + view.Height) / H;
	const Vertex quad[4] =
	{
		{ x0, y0, 0.0f, 1.0f, u0, v0, -1.0f,  1.0f },
		{ x1, y0, 0.0f, 1.0f, u1, v0,  1.0f,  1.0f },
		{ x0, y1, 0.0f, 1.0f, u0, v1, -1.0f, -1.0f },
		{ x1, y1, 0.0f, 1.0f, u1, v1,  1.0f, -1.0f },
	};
	for (DWORD s = 0; s < 2; ++s)
	{
		device->SetTextureStageState(s, D3DTSS_TEXCOORDINDEX, s);
		device->SetTextureStageState(s, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
	}
	device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX2);
	device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));
	for (DWORD s = 0; s < 3; ++s)
		device->SetTexture(s, nullptr);
	device->SetDepthStencilSurface(depthSurface);
}

//-------------------------------------------------------------------------------------------------
void Sage2ShroudClass::Release_Resources()
{
	Release(s_savedState);	// it holds references to whatever was bound
	s_pending = false;
	s_flushes = 0;
	s_misses = 0;
	s_failed = false;
}

void Sage2ShroudClass::Shutdown()
{
	Release_Resources();
	Release(s_texture);
	Release(s_shader);
	Release(s_distortionShader);
	s_width = s_height = 0;
	s_grid.clear();
	s_across.clear();
	s_blurred.clear();
	s_state = NOT_TRIED;
	s_loggedOn = false;
	s_loggedDistortion = false;
	s_drawnThisFrame = false;
}
