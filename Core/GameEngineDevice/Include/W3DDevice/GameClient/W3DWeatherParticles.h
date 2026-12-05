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

// FILE: W3DWeatherParticles.h ////////////////////////////////////////////////////////////////////
// Tiberium Project @feature C&C4's weather particles: rain, snow, a blizzard and ash as C&C4 draws
// them (its Rain.fx and the renderer that feeds it), from the map's Weather settings (Snow.h). The
// same set of particles is drawn in every box of a grid laid over the whole map; each particle moves
// in a straight line and wraps round its box. Client side only: nothing here reaches the game logic.
///////////////////////////////////////////////////////////////////////////////////////////////////

#pragma once

#include "Lib/BaseType.h"
#include "Common/AsciiString.h"
#include <vector>

class DX8IndexBufferClass;
class RenderInfoClass;
class TextureClass;
class WeatherSetting;
struct VertexFormatXYZNDUV2;

class W3DWeatherParticles
{
public:
	W3DWeatherParticles();
	~W3DWeatherParticles();
	W3DWeatherParticles(const W3DWeatherParticles &) = delete;
	W3DWeatherParticles &operator=(const W3DWeatherParticles &) = delete;

	void update(Real seconds);				///< the particles' clock (game time, as the snow's)
	void reset();							///< a new map: the clock from zero
	void render(RenderInfoClass &rinfo);	///< draws the map's weather, if it has any
	void releaseResources();				///< before a device reset

	/// How much of the map's weather is drawn, 0 to 1: C&C4's WeatherScale for its detail levels, read
	/// off the particle cap they pair it with (500: none, 1500: 40%, 3000 or more: all).
	static Real getDensity();

private:
	struct Particle
	{
		Real place[3];		///< where in its box at time 0, a fraction of the box each way
		Real velocity[3];	///< world units a second
		Real tail[3];		///< from its head to its tail (rain's streak), world units
		Real halfWidth;		///< half its width and height (C&C4 draws a quad half the size it names)
		Real halfHeight;
		UnsignedInt alpha;	///< 0..255
	};

	Bool makeParticles(const WeatherSetting &settings, Int count);	///< when the settings change

	enum { MADE_SETTINGS = 18 };

	std::vector<Particle> m_particles;
	std::vector<Real> m_offsets;			///< this frame's place of each particle in its box
	std::vector<VertexFormatXYZNDUV2> m_vertices;	///< this frame's quads
	double m_time;							///< seconds since the map began (double: hours of play stay smooth)
	TextureClass *m_texture;
	AsciiString m_textureName;
	DX8IndexBufferClass *m_indexBuffer;

	// the settings the particles were made from
	Int m_madeCount;
	Real m_madeSettings[MADE_SETTINGS];
	Real m_reach;							///< how far a particle's quad reaches from its head, at most
	Bool m_stretched;						///< streaks (their tails along the way) or flakes
};
