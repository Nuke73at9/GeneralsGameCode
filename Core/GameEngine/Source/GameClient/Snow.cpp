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

////////////////////////////////////////////////////////////////////////////////
//																																						//
//  (c) 2001-2003 Electronic Arts Inc.																				//
//																																						//
////////////////////////////////////////////////////////////////////////////////

// Snow.cpp ////////////////////////////////////////////////////////////////////////////////
// Snow Rendering implementation
// Author: Mark Wilczynski, July 2003
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the Game
#include "GameClient/Snow.h"
#include "GameClient/View.h"


SnowManager *TheSnowManager=nullptr;

SnowManager::SnowManager()
{
	m_time = 0;
	m_velocity = 1;
	m_isVisible = TRUE;	//default to showing if it's enabled via INI.
}

void SnowManager::init()
{
	//starting heights of each particle
	//TODO: replace this lookup table with some kind of procedural method that takes x,y as input.
	m_startingHeights=NEW Real [ SNOW_NOISE_X * SNOW_NOISE_Y];
	m_time = 0;

	updateIniSettings();
}

void SnowManager::updateIniSettings()
{
	Real *dst=m_startingHeights;
	//initialize a table of random starting positions for each particle.
	Int boxDimensions = (Int)TheWeatherSetting->m_snowBoxDimensions;
	for (Int y=0; y<SNOW_NOISE_Y; y++)
	{
		for (Int x=0; x<SNOW_NOISE_X; x++)
		{
			*dst=(Real)(rand()%(boxDimensions));
			dst++;
		}
	}

	m_velocity = TheWeatherSetting->m_snowVelocity;
	m_frequencyScaleX = TheWeatherSetting->m_snowFrequencyScaleX;
	m_frequencyScaleY = TheWeatherSetting->m_snowFrequencyScaleY;
	m_amplitude	= TheWeatherSetting->m_snowAmplitude;
	m_pointSize = TheWeatherSetting->m_snowPointSize;
	m_quadSize	= TheWeatherSetting->m_snowQuadSize;
	m_boxDimensions	= TheWeatherSetting->m_snowBoxDimensions;
	m_emitterSpacing = 1.0f/TheWeatherSetting->m_snowBoxDensity;
	m_maxPointSize = TheWeatherSetting->m_snowMaxPointSize;
	m_minPointSize = TheWeatherSetting->m_snowMinPointSize;

	//Time for snow flake to make it from top to bottom of rendered cube around camera.
	m_fullTimePeriod = m_boxDimensions/m_velocity;
}

void SnowManager::setVisible(Bool showWeather)
{
	m_isVisible = showWeather;
}

void SnowManager::reset()
{
	m_isVisible = TRUE;	//default to showing if it's enabled via INI.
}

SnowManager::~SnowManager()
{
	delete [] m_startingHeights;
	m_startingHeights=nullptr;

	// TheSuperHackers @fix Mauller 13/04/2025 Delete the instance of the weather settings
	deleteInstance((WeatherSetting*)TheWeatherSetting.getNonOverloadedPointer());
	TheWeatherSetting=nullptr;
}

OVERRIDE<WeatherSetting> TheWeatherSetting = nullptr;

// Tiberium Project @feature a range by its least and most ("ParticleWidth = 1.0 4.0", C&C4's Low and
// High); one number alone is both
static void parseRealRange( INI *ini, void * /*instance*/, void *store, const void * /*userData*/ )
{
	RealRange *range = (RealRange *)store;
	range->lo = INI::scanReal( ini->getNextToken() );
	const char *token = ini->getNextTokenOrNull();
	range->hi = token ? INI::scanReal( token ) : range->lo;
}

// PRIVATE DATA ///////////////////////////////////////////////////////////////////////////////////
const FieldParse WeatherSetting::m_weatherSettingFieldParseTable[] =
{
	{ "SnowTexture",							INI::parseAsciiString,nullptr,			offsetof( WeatherSetting, m_snowTexture ) },
	{ "SnowFrequencyScaleX",					INI::parseReal,nullptr,			offsetof( WeatherSetting, m_snowFrequencyScaleX ) },
	{ "SnowFrequencyScaleY",					INI::parseReal,nullptr,			offsetof( WeatherSetting, m_snowFrequencyScaleY ) },
	{ "SnowAmplitude",							INI::parseReal,nullptr,			offsetof( WeatherSetting, m_snowAmplitude ) },
	{ "SnowPointSize",							INI::parseReal,nullptr,			offsetof( WeatherSetting, m_snowPointSize ) },
	{ "SnowMaxPointSize",						INI::parseReal,nullptr,			offsetof( WeatherSetting, m_snowMaxPointSize ) },
	{ "SnowMinPointSize",						INI::parseReal,nullptr,			offsetof( WeatherSetting, m_snowMinPointSize ) },
	{ "SnowQuadSize",							INI::parseReal,nullptr,			offsetof( WeatherSetting, m_snowQuadSize ) },
	{ "SnowBoxDimensions",						INI::parseReal,nullptr,			offsetof( WeatherSetting, m_snowBoxDimensions ) },
	{ "SnowBoxDensity",							INI::parseReal,nullptr,			offsetof( WeatherSetting, m_snowBoxDensity ) },
	{ "SnowVelocity",							INI::parseReal,nullptr,			offsetof( WeatherSetting, m_snowVelocity ) },
	{ "SnowPointSprites",						INI::parseBool,nullptr,			offsetof( WeatherSetting, m_usePointSprites ) },
	{ "SnowEnabled",							INI::parseBool,nullptr,			offsetof( WeatherSetting, m_snowEnabled ) },
	// Tiberium Project @feature C&C4's weather particles (W3DWeatherParticles)
	{ "ParticleTexture",						INI::parseAsciiString,nullptr,	offsetof( WeatherSetting, m_particleTexture ) },
	{ "ParticleCount",							INI::parseInt,nullptr,			offsetof( WeatherSetting, m_particleCount ) },
	{ "ParticleBox",							INI::parseCoord3D,nullptr,		offsetof( WeatherSetting, m_particleBox ) },
	{ "ParticleWidth",							parseRealRange,nullptr,			offsetof( WeatherSetting, m_particleWidth ) },
	{ "ParticleHeight",							parseRealRange,nullptr,			offsetof( WeatherSetting, m_particleHeight ) },
	{ "ParticleAlpha",							parseRealRange,nullptr,			offsetof( WeatherSetting, m_particleAlpha ) },
	{ "ParticleSpeed",							parseRealRange,nullptr,			offsetof( WeatherSetting, m_particleSpeed ) },
	{ "ParticleDirection",						INI::parseCoord3D,nullptr,		offsetof( WeatherSetting, m_particleDirection ) },
	{ "ParticleRandomDirection",				INI::parseCoord3D,nullptr,		offsetof( WeatherSetting, m_particleRandomDirection ) },
	{ "ParticleStretch",						INI::parseReal,nullptr,			offsetof( WeatherSetting, m_particleStretch ) },
	{ "WeatherType",							INI::parseAsciiString,nullptr,	offsetof( WeatherSetting, m_weatherType ) },	// Tiberium Project @feature
	// Tiberium Project @feature C&C4's cloud shadows (its Weather asset's Cloud)
	{ "CloudTextureSize",					INI::parseCoord2D,nullptr,		offsetof( WeatherSetting, m_cloudTextureSize ) },
	{ "CloudOffsetPerSecond",				INI::parseCoord2D,nullptr,		offsetof( WeatherSetting, m_cloudOffsetPerSecond ) },
	{ "CloudTexture",						INI::parseAsciiString,nullptr,	offsetof( WeatherSetting, m_cloudTexture ) },
	// Tiberium Project @feature C&C4's storm lightning (its Environment asset's CloudEffect)
	{ "Lightning",							INI::parseBool,nullptr,			offsetof( WeatherSetting, m_lightning ) },
	{ "LightningChance",					INI::parseReal,nullptr,			offsetof( WeatherSetting, m_lightningChance ) },
	{ "LightningDuration",					parseRealRange,nullptr,			offsetof( WeatherSetting, m_lightningDuration ) },
	{ "LightningIntensity",					parseRealRange,nullptr,			offsetof( WeatherSetting, m_lightningIntensity ) },
	{ "JitterLightningLightIntensity",		INI::parseBool,nullptr,			offsetof( WeatherSetting, m_jitterLightningLightIntensity ) },
	{ "JitterLightningLightPosition",		INI::parseBool,nullptr,			offsetof( WeatherSetting, m_jitterLightningLightPosition ) },
	{ "LightningFrequency",					INI::parseReal,nullptr,			offsetof( WeatherSetting, m_lightningFrequency ) },
	{ "LightningShadows",					INI::parseBool,nullptr,			offsetof( WeatherSetting, m_lightningShadows ) },
	{ "LightningLightPosition1",			INI::parseCoord2D,nullptr,		offsetof( WeatherSetting, m_lightningLightPosition1 ) },
	{ "LightningLightPosition2",			INI::parseCoord2D,nullptr,		offsetof( WeatherSetting, m_lightningLightPosition2 ) },
	{ "LightningLightPosition3",			INI::parseCoord2D,nullptr,		offsetof( WeatherSetting, m_lightningLightPosition3 ) },
	{ "LightningFX",						INI::parseAsciiString,nullptr,	offsetof( WeatherSetting, m_lightningFX ) },
	{ nullptr, nullptr, nullptr, 0 },
};

//-------------------------------------------------------------------------------------------------
void INI::parseWeatherDefinition( INI *ini )
{
	if (TheWeatherSetting == nullptr) {
		TheWeatherSetting = newInstance(WeatherSetting);
	} else if (ini->getLoadType() == INI_LOAD_CREATE_OVERRIDES) {
		WeatherSetting* ws = (WeatherSetting*) (TheWeatherSetting.getNonOverloadedPointer());
		WeatherSetting* wsOverride = newInstance(WeatherSetting);
		*wsOverride = *ws;

		// Mark that it is an override.
		wsOverride->markAsOverride();

		ws->friend_getFinalOverride()->setNextOverride(wsOverride);
	} else {
		throw INI_INVALID_DATA;
	}

	WeatherSetting* weatherSet = (WeatherSetting*) (TheWeatherSetting.getNonOverloadedPointer());
	weatherSet = (WeatherSetting*) (weatherSet->friend_getFinalOverride());
	// parse the data
	ini->initFromINI( weatherSet, TheWeatherSetting->getFieldParse() );

	if (TheSnowManager)
		TheSnowManager->updateIniSettings();

	if (ini->getLoadType() == INI_LOAD_CREATE_OVERRIDES) {
		// Check to see if we overrode any textures.
		// If we did, then we need to replace them in the model.
	}
}
