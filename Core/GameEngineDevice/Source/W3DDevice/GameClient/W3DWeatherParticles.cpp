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

// FILE: W3DWeatherParticles.cpp //////////////////////////////////////////////////////////////////
// Tiberium Project @feature C&C4's weather particles (see W3DWeatherParticles.h). How C&C4 does it,
// from its renderer and Rain.fx:
//  - one set of particles (NumParticlesPerBox, at most 16000, times the detail level's WeatherScale),
//    each with a place in its box (three fractions), a width, height, speed and opacity (each a byte
//    between the Low and High given) and one of 16 random turns;
//  - a grid of boxes (BoxSize) over the whole map, borders included; a box is as tall as BoxSize's
//    height plus the terrain's range of heights, its top that much over the lowest ground. Boxes
//    outside the view are skipped and every other one draws the whole set;
//  - a particle's place: the box's corner plus fmod(place * box + direction * speed * time, box),
//    which keeps the sign of what it divides, so a falling particle sits below its box's top;
//  - its direction: MotionDir plus -RandomDir + (a table value 0..1) * RandomDir, a turn toward minus;
//  - drawn as a quad: its head at that place, its tail Height * direction * Stretch further along in
//    the world (rain's streak), and the corners moved by -(u * Width, v * Height * (1 - Stretch)) / 2
//    in view space (u, v the texture's corners), so C&C4 draws each quad half the size it names;
//  - white at its opacity times the texture, the opacity times the shroud, blended over the scene
//    without writing depth.
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "W3DDevice/GameClient/W3DWeatherParticles.h"

#include <math.h>
#include <string.h>

#include "Common/GlobalData.h"
#include "Common/MapObject.h"
#include "GameClient/Snow.h"
#include "W3DDevice/GameClient/HeightMap.h"
#include "W3DDevice/GameClient/W3DShroud.h"
#include "W3DDevice/GameClient/WorldHeightMap.h"
#include "WW3D2/assetmgr.h"
#include "WW3D2/camera.h"
#include "WW3D2/dx8fvf.h"
#include "WW3D2/dx8indexbuffer.h"
#include "WW3D2/dx8vertexbuffer.h"
#include "WW3D2/dx8wrapper.h"
#include "WW3D2/rinfo.h"
#ifdef RTS_RENDERER_D3D9
#include "WW3D2/sage2/sage2globals.h"
#endif

namespace
{
	const Int MAX_PARTICLES_PER_BOX = 16000;	// C&C4's most in a box
	const Int BATCH_QUADS = 2048;				// quads drawn in one call (6 indices each)
	const Int TURN_VARIANTS = 16;				// C&C4's table of random values has 16 rows

	// A random number source of our own with a fixed seed: the weather looks the same in every game
	// and takes nothing from the game's random numbers (C&C4 draws its own once, when the map loads).
	class WeatherRandom
	{
	public:
		explicit WeatherRandom(UnsignedInt seed) : m_state(seed != 0 ? seed : 1u) {}
		UnsignedInt next()
		{
			m_state ^= m_state << 13;
			m_state ^= m_state >> 17;
			m_state ^= m_state << 5;
			return m_state;
		}
		Real fraction() { return (Real)(next() >> 8) * (1.0f / 16777216.0f); }	// 0 up to 1
		Real byte() { return (Real)(next() >> 24) * (1.0f / 255.0f); }			// 0..1 in 256 steps
	private:
		UnsignedInt m_state;
	};

	inline Real lerp(const RealRange &range, Real t) { return range.lo + (range.hi - range.lo) * t; }
}

//-------------------------------------------------------------------------------------------------
W3DWeatherParticles::W3DWeatherParticles()
	: m_time(0.0)
	, m_texture(nullptr)
	, m_indexBuffer(nullptr)
	, m_madeCount(0)
	, m_reach(0.0f)
	, m_stretched(FALSE)
{
	memset(m_madeSettings, 0, sizeof(m_madeSettings));
}

//-------------------------------------------------------------------------------------------------
W3DWeatherParticles::~W3DWeatherParticles()
{
	releaseResources();
}

//-------------------------------------------------------------------------------------------------
void W3DWeatherParticles::update(Real seconds)
{
	m_time += seconds;
}

//-------------------------------------------------------------------------------------------------
void W3DWeatherParticles::reset()
{
	m_time = 0.0;
}

//-------------------------------------------------------------------------------------------------
void W3DWeatherParticles::releaseResources()
{
	REF_PTR_RELEASE(m_texture);
	m_textureName.clear();
	REF_PTR_RELEASE(m_indexBuffer);
}

//-------------------------------------------------------------------------------------------------
Real W3DWeatherParticles::getDensity()
{
	// C&C4's detail levels: LOW (at most 500 particles) none, MEDIUM (1500) 40%, HIGH and ULTRA_HIGH
	// (3000) 80% and all. Zero Hour's Low, Medium and High caps are the same 500, 1500 and 3000.
	const Real cap = TheGlobalData != nullptr ? (Real)TheGlobalData->m_maxParticleCount : 3000.0f;
	const Real density = (cap - 500.0f) / 2500.0f;
	return density < 0.0f ? 0.0f : (density > 1.0f ? 1.0f : density);
}

//-------------------------------------------------------------------------------------------------
Bool W3DWeatherParticles::makeParticles(const WeatherSetting &settings, Int count)
{
	const Real made[MADE_SETTINGS] = {
		settings.m_particleBox.x, settings.m_particleBox.y, settings.m_particleBox.z,
		settings.m_particleWidth.lo, settings.m_particleWidth.hi,
		settings.m_particleHeight.lo, settings.m_particleHeight.hi,
		settings.m_particleAlpha.lo, settings.m_particleAlpha.hi,
		settings.m_particleSpeed.lo, settings.m_particleSpeed.hi,
		settings.m_particleDirection.x, settings.m_particleDirection.y, settings.m_particleDirection.z,
		settings.m_particleRandomDirection.x, settings.m_particleRandomDirection.y, settings.m_particleRandomDirection.z,
		settings.m_particleStretch };
	if (count == m_madeCount && memcmp(made, m_madeSettings, sizeof(made)) == 0)
		return !m_particles.empty();

	m_madeCount = count;
	memcpy(m_madeSettings, made, sizeof(made));
	m_particles.clear();
	if (count <= 0)
		return FALSE;

	WeatherRandom random(0x54494231u);
	// the 16 turns: a fraction each way, as C&C4's table rows (its values are its own; these are ours)
	Real turns[TURN_VARIANTS][3];
	for (Int i = 0; i < TURN_VARIANTS; ++i)
		for (Int k = 0; k < 3; ++k)
			turns[i][k] = random.fraction();

	const Real direction[3] = { settings.m_particleDirection.x, settings.m_particleDirection.y, settings.m_particleDirection.z };
	const Real turn[3] = { settings.m_particleRandomDirection.x, settings.m_particleRandomDirection.y, settings.m_particleRandomDirection.z };
	const Real stretch = settings.m_particleStretch;
	const Real squash = stretch >= 1.0f ? 0.0f : (stretch <= 0.0f ? 1.0f : 1.0f - stretch);	// C&C4's saturate(1 - stretch)
	m_stretched = stretch != 0.0f;
	m_reach = 0.0f;
	m_particles.resize(count);
	for (Int i = 0; i < count; ++i)
	{
		Particle &p = m_particles[i];
		for (Int k = 0; k < 3; ++k)
			p.place[k] = random.fraction();
		const Real width = lerp(settings.m_particleWidth, random.byte());
		const Real height = lerp(settings.m_particleHeight, random.byte());
		const Real speed = lerp(settings.m_particleSpeed, random.byte());
		const Real alpha = lerp(settings.m_particleAlpha, random.byte());
		const Real *row = turns[random.next() % TURN_VARIANTS];
		Real reach = 0.0f;
		for (Int k = 0; k < 3; ++k)
		{
			const Real way = direction[k] + turn[k] * (row[k] - 1.0f);
			p.velocity[k] = way * speed;
			p.tail[k] = way * height * stretch;
			if (k < 2)
				reach = max(reach, (Real)fabs(p.tail[k]));
		}
		p.halfWidth = 0.5f * width;
		p.halfHeight = 0.5f * height * squash;
		const Real a = alpha * 255.0f + 0.5f;
		p.alpha = a <= 0.0f ? 0u : (a >= 255.0f ? 255u : (UnsignedInt)a);
		m_reach = max(m_reach, reach + width + height);
	}
#ifdef RTS_RENDERER_D3D9
	Sage2_Log("weather particles: %d in each %.0f x %.0f box (%d asked, density %.2f), texture %s", count,
		settings.m_particleBox.x, settings.m_particleBox.y, settings.m_particleCount, getDensity(),
		settings.m_particleTexture.str());
#endif
	return TRUE;
}

//-------------------------------------------------------------------------------------------------
void W3DWeatherParticles::render(RenderInfoClass &rinfo)
{
	const WeatherSetting *settings = TheWeatherSetting;
	if (settings == nullptr || settings->m_particleCount <= 0 || settings->m_particleTexture.isEmpty()
		|| TheTerrainRenderObject == nullptr)
		return;
	WorldHeightMap *map = TheTerrainRenderObject->getMap();
	if (map == nullptr)
		return;
	const Int wanted = min(settings->m_particleCount, MAX_PARTICLES_PER_BOX);
	if (!makeParticles(*settings, (Int)((Real)wanted * getDensity())))
		return;

	// the grid of boxes over the whole map, borders and all; each as tall as the box's height plus the
	// terrain's range, its top that much over the lowest ground (C&C4 takes the lowest to a whole unit)
	const Real minHeight = TheTerrainRenderObject->getMinHeight();
	const Real box[3] = { settings->m_particleBox.x, settings->m_particleBox.y,
		settings->m_particleBox.z + (TheTerrainRenderObject->getMaxHeight() - minHeight) };
	if (!(box[0] >= 1.0f && box[1] >= 1.0f && box[2] > 0.0f))
		return;
	const Real originX = -(Real)map->getBorderSizeInline() * MAP_XY_FACTOR;
	const Real originY = originX;
	const Int tilesX = (Int)WWMath::Ceil((Real)(map->getXExtent() - 1) * MAP_XY_FACTOR / box[0]);
	const Int tilesY = (Int)WWMath::Ceil((Real)(map->getYExtent() - 1) * MAP_XY_FACTOR / box[1]);
	const Real top = (Real)(Int)minHeight + box[2];
	// the playable area: none outside it, where Zero Hour draws the border black (C&C4 draws its terrain on
	// past the edge, and its rain with it)
	const Real playableX = (Real)(map->getXExtent() - 1 - 2 * map->getBorderSizeInline()) * MAP_XY_FACTOR;
	const Real playableY = (Real)(map->getYExtent() - 1 - 2 * map->getBorderSizeInline()) * MAP_XY_FACTOR;

	// this frame's place of each particle in its box: fmod keeps the sign of what it divides, as C&C4's
	// shader's does (double: the time grows through hours of play)
	const Int count = (Int)m_particles.size();
	m_offsets.resize(count * 3);
	for (Int i = 0; i < count; ++i)
	{
		const Particle &p = m_particles[i];
		for (Int k = 0; k < 3; ++k)
			m_offsets[i * 3 + k] = (Real)fmod((double)p.place[k] * box[k] + (double)p.velocity[k] * m_time, (double)box[k]);
	}

	// the part of the world the camera can see, from the ground up to the camera, and a particle's reach
	CameraClass &camera = rinfo.Camera;
	AABoxClass visible;
	TheTerrainRenderObject->getMaximumVisibleBox(camera.Get_Frustum(), &visible, TRUE);
	const Real minX = visible.Center.X - visible.Extent.X - m_reach;
	const Real maxX = visible.Center.X + visible.Extent.X + m_reach;
	const Real minY = visible.Center.Y - visible.Extent.Y - m_reach;
	const Real maxY = visible.Center.Y + visible.Extent.Y + m_reach;
	// a box's particles lie within a box's size either side of its corner (fmod's sign)
	const Int firstX = max(0, (Int)WWMath::Floor((minX - originX) / box[0]) - 1);
	const Int lastX = min(tilesX - 1, (Int)WWMath::Floor((maxX - originX) / box[0]) + 1);
	const Int firstY = max(0, (Int)WWMath::Floor((minY - originY) / box[1]) - 1);
	const Int lastY = min(tilesY - 1, (Int)WWMath::Floor((maxY - originY) / box[1]) + 1);
	if (firstX > lastX || firstY > lastY)
		return;

	// the shroud fades them as C&C4's does; when the renderer draws C&C4's shroud over the scene, that
	// darkens them, as C&C4's own shroud texture is white for its rain then
	W3DShroud *shroud = TheGlobalData->m_shroudOn ? TheTerrainRenderObject->getShroud() : nullptr;
	if (shroud != nullptr && shroud->isDrawnOverScene())
		shroud = nullptr;
	const Real cellWidth = shroud != nullptr ? shroud->getCellWidth() : 1.0f;
	const Real cellHeight = shroud != nullptr ? shroud->getCellHeight() : 1.0f;
	const Int cellsX = shroud != nullptr ? shroud->getNumShroudCellsX() : 0;
	const Int cellsY = shroud != nullptr ? shroud->getNumShroudCellsY() : 0;
	if (shroud != nullptr && (cellsX <= 0 || cellsY <= 0 || cellWidth <= 0.0f || cellHeight <= 0.0f))
		shroud = nullptr;

	Matrix3D view;
	camera.Get_View_Matrix(&view);
	m_vertices.clear();
	for (Int ty = firstY; ty <= lastY; ++ty)
	{
		const Real cornerY = originY + (Real)ty * box[1];
		for (Int tx = firstX; tx <= lastX; ++tx)
		{
			const Real cornerX = originX + (Real)tx * box[0];
			for (Int i = 0; i < count; ++i)
			{
				const Particle &p = m_particles[i];
				const Real *offset = &m_offsets[i * 3];
				const Vector3 head(cornerX + offset[0], cornerY + offset[1], top + offset[2]);
				if (head.X < minX || head.X > maxX || head.Y < minY || head.Y > maxY
					|| head.X < 0.0f || head.Y < 0.0f || head.X >= playableX || head.Y >= playableY)
					continue;
				UnsignedInt alpha = p.alpha;
				if (shroud != nullptr)
				{
					const Int cellX = (Int)WWMath::Floor(head.X / cellWidth);
					const Int cellY = (Int)WWMath::Floor(head.Y / cellHeight);
					if (cellX < 0 || cellY < 0 || cellX >= cellsX || cellY >= cellsY)
						continue;
					alpha = alpha * (UnsignedInt)shroud->getShroudLevel(cellX, cellY) / 255u;
					if (alpha == 0)
						continue;
				}
				const unsigned diffuse = (alpha << 24) | 0x00ffffffu;

				// the head (v 0) and tail (v 1) in view space, the corners moved left and down from them
				Vector3 headView;
				Matrix3D::Transform_Vector(view, head, &headView);
				Vector3 tailView = headView;
				if (m_stretched)
				{
					const Vector3 tail(head.X + p.tail[0], head.Y + p.tail[1], head.Z + p.tail[2]);
					Matrix3D::Transform_Vector(view, tail, &tailView);
				}
				const Vector3 corners[4] = {
					headView,
					Vector3(headView.X - p.halfWidth, headView.Y, headView.Z),
					Vector3(tailView.X, tailView.Y - p.halfHeight, tailView.Z),
					Vector3(tailView.X - p.halfWidth, tailView.Y - p.halfHeight, tailView.Z) };
				static const Real cornerU[4] = { 0.0f, 1.0f, 0.0f, 1.0f };
				static const Real cornerV[4] = { 0.0f, 0.0f, 1.0f, 1.0f };
				for (Int c = 0; c < 4; ++c)
				{
					VertexFormatXYZNDUV2 v;
					v.x = corners[c].X;
					v.y = corners[c].Y;
					v.z = corners[c].Z;
					v.nx = 0.0f;
					v.ny = 0.0f;
					v.nz = 0.0f;
					v.diffuse = diffuse;
					v.u1 = cornerU[c];
					v.v1 = cornerV[c];
					v.u2 = 0.0f;
					v.v2 = 0.0f;
					m_vertices.push_back(v);
				}
			}
		}
	}
	const Int quads = (Int)m_vertices.size() / 4;
	if (quads <= 0)
		return;

	if (m_texture == nullptr || m_textureName != settings->m_particleTexture)
	{
		REF_PTR_RELEASE(m_texture);
		m_textureName = settings->m_particleTexture;
		m_texture = WW3DAssetManager::Get_Instance()->Get_Texture(m_textureName.str());
	}
	if (m_indexBuffer == nullptr)
	{
		m_indexBuffer = NEW_REF(DX8IndexBufferClass, (BATCH_QUADS * 6));
		DX8IndexBufferClass::WriteLockClass lock(m_indexBuffer);
		UnsignedShort *indices = lock.Get_Index_Array();
		for (Int q = 0; q < BATCH_QUADS; ++q)
		{
			const UnsignedShort first = (UnsignedShort)(q * 4);
			*indices++ = first;
			*indices++ = (UnsignedShort)(first + 1);
			*indices++ = (UnsignedShort)(first + 2);
			*indices++ = (UnsignedShort)(first + 2);
			*indices++ = (UnsignedShort)(first + 1);
			*indices++ = (UnsignedShort)(first + 3);
		}
	}

	// view-space corners: the view is the identity while they draw, then put back
	Matrix4x4 oldView;
	DX8Wrapper::Get_Transform(D3DTS_VIEW, oldView);
	const Matrix4x4 identity(true);
	DX8Wrapper::Set_Transform(D3DTS_WORLD, identity);
	DX8Wrapper::Set_Transform(D3DTS_VIEW, identity);
	ShaderClass shader = ShaderClass::_PresetAlphaShader;	// blended, depth tested, no depth written
	shader.Set_Cull_Mode(ShaderClass::CULL_MODE_DISABLE);	// a streak may face either way
	DX8Wrapper::Set_Shader(shader);
	VertexMaterialClass *material = VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
	DX8Wrapper::Set_Material(material);
	REF_PTR_RELEASE(material);
	DX8Wrapper::Set_Texture(0, m_texture);
	DX8Wrapper::Set_Index_Buffer(m_indexBuffer, 0);
	for (Int first = 0; first < quads; first += BATCH_QUADS)
	{
		const Int batch = min(BATCH_QUADS, quads - first);
		DynamicVBAccessClass vbAccess(BUFFER_TYPE_DYNAMIC_DX8, dynamic_fvf_type, batch * 4);
		{
			DynamicVBAccessClass::WriteLockClass lock(&vbAccess);
			memcpy(lock.Get_Formatted_Vertex_Array(), &m_vertices[first * 4], batch * 4 * sizeof(VertexFormatXYZNDUV2));
		}
		DX8Wrapper::Set_Vertex_Buffer(vbAccess);
		DX8Wrapper::Draw_Triangles(0, (unsigned short)(batch * 2), 0, (unsigned short)(batch * 4));
	}
	DX8Wrapper::Set_Transform(D3DTS_VIEW, oldView);
}
