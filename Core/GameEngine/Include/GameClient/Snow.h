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

// FILE: Snow.h /////////////////////////////////////////////////////////

#pragma once

#include "Common/SubsystemInterface.h"
#include "Common/Overridable.h"
#include "Common/Override.h"
#include "WWMath/vector3.h"
#include "WWMath/vector4.h"

//-------------------------------------------------------------------------------------------------
/** This structure keeps the transparency and vertex settings, which are the same regardless of the
		time of day. They can be overridden on a per-map basis. */
//-------------------------------------------------------------------------------------------------
class WeatherSetting : public Overridable
{
	MEMORY_POOL_GLUE_WITH_USERLOOKUP_CREATE( WeatherSetting, "WeatherSetting"  )

	public:
		AsciiString m_snowTexture;
		Real	m_snowFrequencyScaleX;	///<used to adjust snow position.
		Real	m_snowFrequencyScaleY;	///<used to adjust snow position.
		Real	m_snowAmplitude;		///<used to adjust amount of of snow movement. (in world units)
		Real	m_snowPointSize;		///<used to control hardware point-sprite size. (in arbitrary units - see DX SDK Docs).
		Real	m_snowMaxPointSize;		///<used to control maximum size (in pixels) of point sprite.
		Real	m_snowMinPointSize;		///<used to control the minimum size (in piexels) of point sprite.
		Real	m_snowQuadSize;			///<used to control quad size when no hardware point sprites. (world width/height of quad)
		Real	m_snowBoxDimensions;	///<used to set dimensions of box surrounding camera. (world units)
		Real	m_snowBoxDensity;		///<used to control how many emitters are present per world unit
		Real	m_snowVelocity;			///<used to set speed at which snow falls (world units/sec).
		Bool    m_usePointSprites;		///<used to disable hardware point-sprite support.
		Bool	m_snowEnabled;			///<enable/disable snow on the map.

		// Tiberium Project @feature C&C4's weather particles (its WeatherParticle: rain, snow, a blizzard,
		// ash), drawn by W3DWeatherParticles as C&C4's Rain.fx draws them. Boxes ParticleBox in size lie
		// side by side over the whole map, each holding the same ParticleCount particles; each moves along
		// ParticleDirection, turned by up to ParticleRandomDirection toward minus, at a speed in
		// ParticleSpeed, and wraps round its box. The boxes are as tall as the terrain's range of heights
		// plus ParticleBox's height, so the particles fill the air from the lowest ground to that much over
		// the highest. ParticleStretch 1 draws each one as a streak ParticleHeight long along its way
		// (rain), 0 as a flake facing the camera. Off unless a map's map.ini sets ParticleCount.
		AsciiString m_particleTexture;	///< each particle's texture (C&C4's DiffuseTexture)
		Int		m_particleCount;		///< particles in each box (NumParticlesPerBox; 0: none)
		Coord3D	m_particleBox;			///< each box's size (BoxSize)
		RealRange m_particleWidth;		///< a particle's width (Width)
		RealRange m_particleHeight;		///< its height, or its streak's length (Height)
		RealRange m_particleAlpha;		///< its opacity (Alpha)
		RealRange m_particleSpeed;		///< its speed, world units a second (MotionSpeed)
		Coord3D	m_particleDirection;	///< the way they move; its length scales the speed (MotionDir)
		Coord3D	m_particleRandomDirection;	///< each particle's own turn from it (RandomDir)
		Real	m_particleStretch;		///< 1: a streak along its way (rain); 0: a flake (Stretch)
		// Tiberium Project @feature the map's weather as C&C4 names it (NORMAL, LIGHT_RAIN, ..., BLIZZARD, ASH): the
		// effects C&C4 plays in one weather only (its TerrainScorch nuggets' Weather) go by it. NORMAL unless a map's
		// map.ini says otherwise
		AsciiString m_weatherType;
		// Tiberium Project @feature C&C4's cloud shadows (its Weather asset's Cloud): the cloud texture repeats every
		// CloudTextureSize world units and drifts CloudOffsetPerSecond of a repeat a second. C&C4's Weather.xml gives
		// 660 by 660 and -0.04, 0; a map's overrides.xml may set its own drift. Drawn by the C&C4 renderer's terrain and
		// objects only (Zero Hour's own cloud layer keeps its own). CloudTexture: the map's own (its EnvironmentData
		// Cloud; empty: TSCloudMed, as most of C&C4's maps name)
		Coord2D	m_cloudTextureSize;
		Coord2D	m_cloudOffsetPerSecond;
		AsciiString m_cloudTexture;
		// Tiberium Project @feature C&C4's storm lightning (its Environment asset's CloudEffect, which its cloud effect
		// manager steps once a client frame, 30 a second, while the weather's WeatherData has HasLightning: only STORM).
		// Each frame without a flash rolls LightningChance; the fourth win since the last flash starts one,
		// LightningDuration frames long, adding LightningIntensity (at most 0.9) to the ambient light, rolled again every
		// frame with JitterLightningLightIntensity. With LightningShadows the shadows fall from one of the three
		// LightningLightPosition (degrees, as C&C4 reads them: the light X above the horizon, toward Y plus 180 from the
		// map's x axis), moved to another on LightningFrequency of the frames with JitterLightningLightPosition.
		// LightningFX plays at the view's centre as a flash starts. Drawn by the C&C4 renderer. Off unless a map's
		// map.ini sets Lightning; the rest are C&C4's Environment.xml's
		Bool	m_lightning;
		Real	m_lightningChance;
		RealRange m_lightningDuration;	///< frames, 30 a second
		RealRange m_lightningIntensity;	///< added to the ambient light
		Bool	m_jitterLightningLightIntensity;
		Bool	m_jitterLightningLightPosition;
		Real	m_lightningFrequency;
		Bool	m_lightningShadows;
		Coord2D	m_lightningLightPosition1;
		Coord2D	m_lightningLightPosition2;
		Coord2D	m_lightningLightPosition3;
		AsciiString m_lightningFX;

	public:
		WeatherSetting()
		{
			m_snowTexture = "EXSnowFlake.tga";
			m_snowFrequencyScaleX=0.0533f;
			m_snowFrequencyScaleY=0.0275f;
			m_snowAmplitude=5.0f;
			m_snowPointSize=1.0f;
			m_snowQuadSize=0.5f;
			m_snowBoxDimensions=200;
			m_snowBoxDensity=1;
			m_snowVelocity=4;
			m_usePointSprites=TRUE;
			m_snowEnabled=FALSE;
			m_snowMaxPointSize=64.0f;
			m_snowMinPointSize=0.0f;
			// Tiberium Project @feature C&C4's weather particles: none (C&C4's light rain otherwise)
			m_particleCount=0;
			m_particleBox.set(1000.0f, 1000.0f, 50.0f);
			m_particleWidth.lo=1.0f;	m_particleWidth.hi=4.0f;
			m_particleHeight.lo=10.0f;	m_particleHeight.hi=50.0f;
			m_particleAlpha.lo=0.2f;	m_particleAlpha.hi=0.5f;
			m_particleSpeed.lo=250.0f;	m_particleSpeed.hi=450.0f;
			m_particleDirection.set(0.0f, 0.0f, -1.0f);
			m_particleRandomDirection.zero();
			m_particleStretch=1.0f;
			m_weatherType="NORMAL";	// Tiberium Project @feature the map's weather by C&C4's name
			// Tiberium Project @feature C&C4's cloud shadows: its Weather.xml's own
			m_cloudTextureSize.x=660.0f;	m_cloudTextureSize.y=660.0f;
			m_cloudOffsetPerSecond.x=-0.04f;	m_cloudOffsetPerSecond.y=0.0f;
			// Tiberium Project @feature C&C4's storm lightning: off; its Environment.xml's values
			m_lightning=FALSE;
			m_lightningChance=0.005f;
			m_lightningDuration.lo=10.0f;	m_lightningDuration.hi=50.0f;
			m_lightningIntensity.lo=0.05f;	m_lightningIntensity.hi=0.4f;
			m_jitterLightningLightIntensity=TRUE;
			m_jitterLightningLightPosition=TRUE;
			m_lightningFrequency=0.1f;
			m_lightningShadows=TRUE;
			m_lightningLightPosition1.x=25.0f;	m_lightningLightPosition1.y=100.0f;
			m_lightningLightPosition2.x=27.0f;	m_lightningLightPosition2.y=113.0f;
			m_lightningLightPosition3.x=25.0f;	m_lightningLightPosition3.y=126.0f;
		}

		static const FieldParse m_weatherSettingFieldParseTable[];		///< the parse table for INI definition

		/// Get the INI parsing table for loading
		const FieldParse *getFieldParse() const { return m_weatherSettingFieldParseTable; }
};

EMPTY_DTOR(WeatherSetting)

extern OVERRIDE<WeatherSetting> TheWeatherSetting;

class SnowManager : public SubsystemInterface
{
  public :
	  enum{
		 SNOW_NOISE_X=64,			//dimensions table holding noise function used for initial snow positions.
		 SNOW_NOISE_Y=64,			//dimensions table holding noise function used for initial snow positions.
	  };

	 SnowManager();
	virtual ~SnowManager() override;

	virtual void init() override;
	virtual void reset() override;
	virtual void updateIniSettings ();
	void setVisible(Bool showWeather);	///<enable/disable rendering of weather - assuming it's available on map.

  protected :

	Real				*m_startingHeights;
	Real				m_time;	///<time elapsed since it started snowing.
	Real				m_velocity;	///<positive velocity of falling snow
	Real				m_fullTimePeriod;	///<time for snow to complete a full animation cycle.
	Real				m_frequencyScaleX;	///<used to adjust snow position.
	Real				m_frequencyScaleY;	///<used to adjust snow position.
	Real				m_amplitude;		///<used to adjust amount of of snow movement.
	Real				m_pointSize;		///<used to control hardware point-sprite size.
	Real				m_maxPointSize;		///<used to control maximum pixel size of sprites.
	Real				m_minPointSize;		///<used to control minimum pixel size of sprites.
	Real				m_quadSize;			///<used to control quad size when no hardware point sprites.
	Real				m_boxDimensions;	///<used to set dimensions of box surrounding camera.
	Real				m_emitterSpacing;		///<used to control how many emitters are present per world unit
	Bool				m_isVisible;		///<used to prevent map weather (if defined) from rendering.
};

extern SnowManager *TheSnowManager;  ///< the ray effects singleton external
