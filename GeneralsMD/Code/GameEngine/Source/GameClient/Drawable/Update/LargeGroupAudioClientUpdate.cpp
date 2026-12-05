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

// FILE: LargeGroupAudioClientUpdate.cpp //////////////////////////////////////////////////////////
// Tiberium Project @feature (08.25) a unit's part in the group sounds (see LargeGroupAudioClientUpdate.h)
///////////////////////////////////////////////////////////////////////////////////////////////////

#include "PreRTS.h"	// This must go first in EVERY cpp file in the GameEngine

#include "GameClient/Module/LargeGroupAudioClientUpdate.h"

#include "Common/INI.h"
#include "Common/Xfer.h"
#include "GameClient/Drawable.h"
#include "GameClient/LargeGroupAudio.h"

//-------------------------------------------------------------------------------------------------
LargeGroupAudioClientUpdateModuleData::LargeGroupAudioClientUpdateModuleData() :
	m_unitWeight( 1 ),
	m_framesBetweenUpdatesMin( 3 ),
	m_framesBetweenUpdatesVariation( 2 )
{
}

//-------------------------------------------------------------------------------------------------
/// "Key = A B ...": the keys the unit is heard under (more lines add more)
void LargeGroupAudioClientUpdateModuleData::parseKey( INI *ini, void *instance, void * /*store*/, const void * /*userData*/ )
{
	LargeGroupAudioClientUpdateModuleData *self = (LargeGroupAudioClientUpdateModuleData *)instance;
	for( const char *token = ini->getNextTokenOrNull(); token != nullptr; token = ini->getNextTokenOrNull() )
		self->m_keys.push_back( AsciiString( token ) );
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudioClientUpdateModuleData::buildFieldParse( MultiIniFieldParse& p )
{
	ClientUpdateModuleData::buildFieldParse( p );
	static const FieldParse dataFieldParse[] =
	{
		{ "Key",														parseKey,								nullptr, 0 },
		{ "UnitWeight",											INI::parseUnsignedInt,	nullptr, offsetof( LargeGroupAudioClientUpdateModuleData, m_unitWeight ) },
		{ "FramesBetweenUpdatesMin",				INI::parseUnsignedInt,	nullptr, offsetof( LargeGroupAudioClientUpdateModuleData, m_framesBetweenUpdatesMin ) },
		{ "FramesBetweenUpdatesVariation",	INI::parseUnsignedInt,	nullptr, offsetof( LargeGroupAudioClientUpdateModuleData, m_framesBetweenUpdatesVariation ) },
		{ nullptr, nullptr, nullptr, 0 }
	};
	p.add( dataFieldParse );
}

//-------------------------------------------------------------------------------------------------
LargeGroupAudioClientUpdate::LargeGroupAudioClientUpdate( Thing *thing, const ModuleData* moduleData ) :
	ClientUpdateModule( thing, moduleData ),
	m_registeredID( INVALID_DRAWABLE_ID )
{
}

//-------------------------------------------------------------------------------------------------
LargeGroupAudioClientUpdate::~LargeGroupAudioClientUpdate()
{
	if( m_registeredID != INVALID_DRAWABLE_ID && TheLargeGroupAudio != nullptr )
		TheLargeGroupAudio->removeMember( m_registeredID );
}

//-------------------------------------------------------------------------------------------------
/// the unit joins the group sounds' units on its first update (its drawable has its ID by then)
void LargeGroupAudioClientUpdate::clientUpdate()
{
	if( m_registeredID != INVALID_DRAWABLE_ID || TheLargeGroupAudio == nullptr )
		return;
	const Drawable *draw = getDrawable();
	if( draw == nullptr || draw->getID() == INVALID_DRAWABLE_ID )
		return;
	const LargeGroupAudioClientUpdateModuleData *data = getLargeGroupAudioClientUpdateModuleData();
	m_registeredID = draw->getID();
	TheLargeGroupAudio->addMember( m_registeredID, &data->m_keys, data->m_unitWeight );
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudioClientUpdate::crc( Xfer *xfer )
{
	ClientUpdateModule::crc( xfer );
}

//-------------------------------------------------------------------------------------------------
// Xfer method
// Version Info:
// 1: Initial version (nothing of its own is saved: the unit joins the group sounds again as it is loaded)
//-------------------------------------------------------------------------------------------------
void LargeGroupAudioClientUpdate::xfer( Xfer *xfer )
{
	XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );
	ClientUpdateModule::xfer( xfer );
}

//-------------------------------------------------------------------------------------------------
void LargeGroupAudioClientUpdate::loadPostProcess()
{
	ClientUpdateModule::loadPostProcess();
}
