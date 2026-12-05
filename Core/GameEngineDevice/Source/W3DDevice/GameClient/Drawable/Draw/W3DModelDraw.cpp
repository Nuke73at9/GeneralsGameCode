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

// FILE: W3DModelDraw.cpp ///////////////////////////////////////////////////////////////////////
// Author: Colin Day, November 2001
// Desc:   Default w3d draw module
///////////////////////////////////////////////////////////////////////////////////////////////////

// INCLUDES ///////////////////////////////////////////////////////////////////////////////////////

#define DEFINE_W3DANIMMODE_NAMES
#define DEFINE_WEAPONSLOTTYPE_NAMES

#define NO_DEBUG_CRC

#include <windows.h>

#include "Common/crc.h"
#include "Common/CRCDebug.h"
#include "Common/GameState.h"
#include "Common/GlobalData.h"
#include "Common/PerfTimer.h"
#include "Common/RandomValue.h"
#include "Common/ThingTemplate.h"
#include "Common/GameLOD.h"
#include "Common/Xfer.h"
#include "GameClient/Drawable.h"
#include "GameClient/FXList.h"
#include "GameClient/GameClient.h"	// Tiberium Project @feature spotlights (the client frame)
#include "GameClient/InGameUI.h"	// Tiberium Project @feature what an aimed power would reach
#include "GameClient/Shadow.h"
#if RTS_ZEROHOUR
#include "Common/Player.h"	// Tiberium Project @feature (10.22) a placed model's ring in our colour
#include "Common/PlayerList.h"
#include "GameClient/TiberiumSettings.h"	// Tiberium Project @feature (10.22) the ground rings' setting
#include "GameLogic/TerrainLogic.h"	// Tiberium Project @feature (10.22) a ring's height above the ground
#endif
#include "GameLogic/GameLogic.h"		// for real-time frame
#include "Common/FramePacer.h"	// Tiberium Project (turrets drawn between logic frames)
#include "Common/TiberiumTest.h"	// Tiberium Project (the test: the turret angle drawn)
#include "GameLogic/Object.h"
#include "GameLogic/Module/BodyModule.h"
#include "GameLogic/WeaponSet.h"
#include "GameLogic/Weapon.h"	// Tiberium Project (WeaponBones)
#include "GameLogic/FPUControl.h"
#include "GameLogic/Module/AIUpdate.h"
#include "GameLogic/Module/PhysicsUpdate.h"
#include "W3DDevice/GameClient/Module/W3DModelDraw.h"
#include "W3DDevice/GameClient/W3DAssetManager.h"
#include "W3DDevice/GameClient/W3DDisplay.h"
#include "W3DDevice/GameClient/W3DScene.h"
#include "W3DDevice/GameClient/W3DShadow.h"
#include "W3DDevice/GameClient/W3DTerrainTracks.h"
#include "W3DDevice/GameClient/WorldHeightMap.h"
#include "WW3D2/hanim.h"
#include "WW3D2/hlod.h"
#include "WW3D2/htree.h"	// Tiberium Project
#include "WW3D2/rendobj.h"
#include "WW3D2/mesh.h"
#include "WW3D2/meshmdl.h"
#include "WW3D2/ww3d.h"
#include "Common/BitFlagsIO.h"
#include <algorithm>	// Tiberium Project (std::find)
#ifdef RTS_RENDERER_D3D9
#include "WW3D2/sage2/sage2material.h"	// Tiberium Project @feature scrolling treads
#include "WW3D2/sage2/sage2distortion.h"	// Tiberium Project @feature distortion meshes
#endif


//-------------------------------------------------------------------------------------------------
static inline Bool isValidTimeToCalcLogicStuff()
{
	return (TheGameLogic && TheGameLogic->isInGameLogicUpdate()) ||
		(TheGameState && TheGameState->isInLoadGame());
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------

#if defined(DEBUG_CRC) && defined(RTS_DEBUG)
#include <cstdarg>
class LogClass
{
public:
	LogClass(const char *fname);
	~LogClass();
	void log(const char *fmt, ...);
	void dumpMatrix3D(const Matrix3D *m, AsciiString name, AsciiString fname, Int line);
	void dumpReal(Real r, AsciiString name, AsciiString fname, Int line);

protected:
	FILE *m_fp;
};

LogClass::LogClass(const char *fname)
{
	char buffer[ _MAX_PATH ];
	GetModuleFileName( nullptr, buffer, sizeof( buffer ) );
	if (char *pEnd = strrchr(buffer, '\\'))
	{
		*pEnd = 0;
	}
	// TheSuperHackers @fix Caball009 03/06/2025 Don't use AsciiString here anymore because its memory allocator may not have been initialized yet.
	const std::string fullPath = std::string(buffer) + "\\" + fname;
	m_fp = fopen(fullPath.c_str(), "wt");
}

LogClass::~LogClass()
{
	if (m_fp)
	{
		fclose(m_fp);
	}
}

void LogClass::log(const char *fmt, ...)
{
	DEBUG_ASSERTCRASH(isValidTimeToCalcLogicStuff(), ("Calc'ing logic bone pos in client!!!"));
	if (!m_fp /*|| !isValidTimeToCalcLogicStuff()*/)
		return;
	static char buf[1024];
	static Int lastFrame = 0;
	static Int lastIndex = 0;
	if (lastFrame != TheGameLogic->getFrame())
	{
		lastFrame = TheGameLogic->getFrame();
		lastIndex = 0;
	}

	va_list va;
	va_start( va, fmt );
	vsnprintf(buf, 1024, fmt, va );
	va_end( va );

	char *tmp = buf;
	while (tmp && *tmp)
	{
		if (*tmp == '\r' || *tmp == '\n')
		{
			*tmp = ' ';
		}
		++tmp;
	}

	fprintf(m_fp, "%d:%d %s\n", lastFrame, lastIndex++, buf);
	fflush(m_fp);
}

void LogClass::dumpMatrix3D(const Matrix3D *m, AsciiString name, AsciiString fname, Int line)
{
	fname.toLower();
	fname = fname.reverseFind('\\') + 1;
	const Real *matrix = (const Real *)m;
	log("dumpMatrix3D() %s:%d %s",
		fname.str(), line, name.str());
	for (Int i=0; i<3; ++i)
		log("      0x%08X 0x%08X 0x%08X 0x%08X",
			AS_INT(matrix[(i<<2)+0]), AS_INT(matrix[(i<<2)+1]), AS_INT(matrix[(i<<2)+2]), AS_INT(matrix[(i<<2)+3]));
}

void LogClass::dumpReal(Real r, AsciiString name, AsciiString fname, Int line)
{
	if (!m_fp || !isValidTimeToCalcLogicStuff())
		return;
	fname.toLower();
	fname = fname.reverseFind('\\') + 1;
	log("dumpReal() %s:%d %s %8.8X (%f)",
		fname.str(), line, name.str(), AS_INT(r), r);
}

LogClass BonePosLog("bonePositions.txt");

#define BONEPOS_LOG(x) BonePosLog.log x
#define BONEPOS_DUMPMATRIX3D(x) BONEPOS_DUMPMATRIX3DNAMED(x, #x)
#define BONEPOS_DUMPMATRIX3DNAMED(x, y) BonePosLog.dumpMatrix3D(x, y, __FILE__, __LINE__)
#define BONEPOS_DUMPREAL(x) BONEPOS_DUMPREALNAMED(x, #x)
#define BONEPOS_DUMPREALNAMED(x, y) BonePosLog.dumpReal(x, y, __FILE__, __LINE__)

#else // DEBUG_CRC

#define BONEPOS_LOG(x)
#define BONEPOS_DUMPMATRIX3D(x)
#define BONEPOS_DUMPMATRIX3DNAMED(x, y)
#define BONEPOS_DUMPREAL(x)
#define BONEPOS_DUMPREALNAMED(x, y)

#endif // DEBUG_CRC

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------

#if defined(RTS_DEBUG) || defined(DEBUG_CRASHING)
extern AsciiString TheThingTemplateBeingParsedName;
#endif

#if defined(RTS_DEBUG)
extern Real TheSkateDistOverride;
#endif

// flags that aren't read directly from INI, but set in response to various other situations
enum INIReadFlagsType CPP_11(: Int)
{
	ANIMS_COPIED_FROM_DEFAULT_STATE = 0,
	GOT_NONIDLE_ANIMS,
	GOT_IDLE_ANIMS,
};

enum ACBits CPP_11(: Int)
{
	RANDOMIZE_START_FRAME = 0,
	START_FRAME_FIRST,
	START_FRAME_LAST,
	ADJUST_HEIGHT_BY_CONSTRUCTION_PERCENT,
	PRISTINE_BONE_POS_IN_FINAL_FRAME,
	MAINTAIN_FRAME_ACROSS_STATES,
	RESTART_ANIM_WHEN_COMPLETE,
	MAINTAIN_FRAME_ACROSS_STATES2,
	MAINTAIN_FRAME_ACROSS_STATES3,
	MAINTAIN_FRAME_ACROSS_STATES4,
	ANIMATE_BY_CONSTRUCTION_PERCENT,	///< Tiberium Project @feature the animation's frame follows the construction (a build-up)
	DO_NOT_PLAY_WHEN_UNPOWERED,				///< Tiberium Project @feature (C&C4's) the animation stands still while the object is unpowered
	KEEP_ANIMATION_SPEED,							///< Tiberium Project @feature the animation plays at its own speed, never fitted to a time (a pre-attack's)

	AC_BITS_COUNT
};

static const char *const ACBitsNames[] =
{
	"RANDOMSTART",
	"START_FRAME_FIRST",
	"START_FRAME_LAST",
	"ADJUST_HEIGHT_BY_CONSTRUCTION_PERCENT",
	"PRISTINE_BONE_POS_IN_FINAL_FRAME",
	"MAINTAIN_FRAME_ACROSS_STATES",
	"RESTART_ANIM_WHEN_COMPLETE",
	"MAINTAIN_FRAME_ACROSS_STATES2",
	"MAINTAIN_FRAME_ACROSS_STATES3",
	"MAINTAIN_FRAME_ACROSS_STATES4",
	"ANIMATE_BY_CONSTRUCTION_PERCENT",
	"DO_NOT_PLAY_WHEN_UNPOWERED",
	"KEEP_ANIMATION_SPEED",

	nullptr
};
static_assert(ARRAY_SIZE(ACBitsNames) == AC_BITS_COUNT + 1, "Incorrect array size");

static const Int ALL_MAINTAIN_FRAME_FLAGS =
	(1<<MAINTAIN_FRAME_ACROSS_STATES) |
	(1<<MAINTAIN_FRAME_ACROSS_STATES2) |
	(1<<MAINTAIN_FRAME_ACROSS_STATES3) |
	(1<<MAINTAIN_FRAME_ACROSS_STATES4);

inline Bool isAnyMaintainFrameFlagSet(Int flags)
{
	return (flags & ALL_MAINTAIN_FRAME_FLAGS) != 0;
}

inline Bool isCommonMaintainFrameFlagSet(Int a, Int b)
{
	a &= ALL_MAINTAIN_FRAME_FLAGS;
	b &= ALL_MAINTAIN_FRAME_FLAGS;
	return (a & b) != 0;
}


/** @todo: Move this to some kind of INI file*/
//
// Note: these values are saved in save files, so you MUST NOT REMOVE OR CHANGE
// existing values!
//
static const char *TerrainDecalTextureName[TERRAIN_DECAL_MAX]=
{
#ifdef ALLOW_DEMORALIZE
	"DM_RING",//demoralized
#else
	"TERRAIN_DECAL_DEMORALIZED_OBSOLETE",
#endif
	"EXHorde",//enthusiastic
	"EXHorde_UP", //enthusiastic with nationalism
	"EXHordeB",//enthusiastic vehicle
	"EXHordeB_UP", //enthusiastic vehicle with nationalism
	"EXJunkCrate",//Marks a crate as special
#if RTS_GENERALS && RETAIL_COMPATIBLE_XFER_SAVE
	"", //dummy entry for TERRAIN_DECAL_NONE
	"EXHordeC_UP", //enthusiastic with fanaticism
	"EXChemSuit", //Marks a unit as having chemical suit on
#else
	"EXHordeC_UP", //enthusiastic with fanaticism
	"EXChemSuit", //Marks a unit as having chemical suit on
	"", //dummy entry for TERRAIN_DECAL_NONE
#endif
	"" //dummy entry for TERRAIN_DECAL_SHADOW_TEXTURE
};

const UnsignedInt NO_NEXT_DURATION = 0xffffffff;

//-------------------------------------------------------------------------------------------------
W3DAnimationInfo::W3DAnimationInfo(const AsciiString& name, Bool isIdle, Real distanceCovered) :
#ifdef RETAIN_ANIM_HANDLES
	m_handle(nullptr),
	m_naturalDurationInMsec(0),
#else
	m_naturalDurationInMsec(-1),
#endif
	m_name(name),
	m_isIdleAnim(isIdle),
	m_distanceCovered(distanceCovered)
{
}

//-------------------------------------------------------------------------------------------------
W3DAnimationInfo::W3DAnimationInfo( const W3DAnimationInfo &r ) :
	m_name(r.m_name),
#ifdef RETAIN_ANIM_HANDLES
	m_handle(r.m_handle),
#endif
	m_distanceCovered(r.m_distanceCovered),
	m_isIdleAnim(r.m_isIdleAnim),
	m_naturalDurationInMsec(r.m_naturalDurationInMsec)
{
#ifdef RETAIN_ANIM_HANDLES
	if (m_handle)
		m_handle->Add_Ref();
#endif
}

//-------------------------------------------------------------------------------------------------
W3DAnimationInfo& W3DAnimationInfo::operator=(const W3DAnimationInfo &r)
{
	m_name = r.m_name;
	m_distanceCovered = r.m_distanceCovered;
	m_naturalDurationInMsec = r.m_naturalDurationInMsec;
	m_isIdleAnim = r.m_isIdleAnim;

#ifdef RETAIN_ANIM_HANDLES
	REF_PTR_RELEASE(m_handle);
	m_handle = r.m_handle;
	if (m_handle)
		m_handle->Add_Ref();
#endif

	return (*this);
}


//-------------------------------------------------------------------------------------------------
// note that this now returns an ADDREFED handle, which must be released by the caller!
HAnimClass* W3DAnimationInfo::getAnimHandle() const
{
#ifdef RETAIN_ANIM_HANDLES
	if (m_handle == nullptr)
	{
		// Get_HAnim addrefs it, so we'll have to release it in our dtor.
		m_handle = W3DDisplay::m_assetManager->Get_HAnim(m_name.str());
		DEBUG_ASSERTCRASH(m_handle, ("*** ASSET ERROR: animation %s not found",m_name.str()));
		if (m_handle)
		{
			m_naturalDurationInMsec = m_handle->Get_Num_Frames() * 1000.0f / m_handle->Get_Frame_Rate();
		}
	}
	// since we have it locally, must addref.
	if (m_handle)
		m_handle->Add_Ref();
	return m_handle;
#else
	HAnimClass* handle = W3DDisplay::m_assetManager->Get_HAnim(m_name.str());
	DEBUG_ASSERTCRASH(handle, ("*** ASSET ERROR: animation %s not found",m_name.str()));
	if (handle != nullptr && m_naturalDurationInMsec < 0)
	{
		m_naturalDurationInMsec = handle->Get_Num_Frames() * 1000.0f / handle->Get_Frame_Rate();
	}
	// since Get_HAnim() returns an addrefed handle, we must NOT addref here.
	//if (handle)
	//	handle->Add_Ref();
	return handle;
#endif
}

//-------------------------------------------------------------------------------------------------
W3DAnimationInfo::~W3DAnimationInfo()
{
#ifdef RETAIN_ANIM_HANDLES
	REF_PTR_RELEASE(m_handle);
	m_handle = nullptr;
#endif
}

//-------------------------------------------------------------------------------------------------
void ModelConditionInfo::preloadAssets( TimeOfDay timeOfDay, Real scale )
{
	// load this asset
	if( m_modelName.isEmpty() == FALSE )
	{
		TheDisplay->preloadModelAssets( m_modelName );
	}

	// this can be called from the client, which is problematic
//	validateStuff(nullptr, getDrawable()->getScale());
	//validateCachedBones(nullptr, scale);
	//validateTurretInfo();
	//validateWeaponBarrelInfo();
}

//-------------------------------------------------------------------------------------------------
void ModelConditionInfo::addPublicBone(const AsciiString& boneName) const
{
	if (boneName.isEmpty() || boneName.isNone())
		return;

	AsciiString tmp = boneName;
	tmp.toLower();
	if (std::find(m_publicBones.begin(), m_publicBones.end(), tmp) == m_publicBones.end())
	{
		m_publicBones.push_back(tmp);
	}
}

//-------------------------------------------------------------------------------------------------
Bool ModelConditionInfo::matchesMode(Bool night, Bool snowy) const
{
	for (std::vector<ModelConditionFlags>::const_iterator it = m_conditionsYesVec.begin();
				it != m_conditionsYesVec.end();
				++it)
	{
		if (it->test(MODELCONDITION_NIGHT) == (night) &&
				it->test(MODELCONDITION_SNOW) == (snowy))
		{
			return true;
		}
	}
	return false;
}

//-------------------------------------------------------------------------------------------------
inline Bool testFlagBit(Int flags, Int bit)
{
	return (flags & (1<<bit)) != 0;
}

//-------------------------------------------------------------------------------------------------
static Bool findSingleBone(RenderObjClass* robj, const AsciiString& boneName, Matrix3D& mtx, Int& boneIndex)
{
	if (boneName.isNone() || boneName.isEmpty())
		return false;

	boneIndex = robj->Get_Bone_Index(boneName.str());
	if (boneIndex != 0)
	{
		mtx = robj->Get_Bone_Transform(boneIndex);
		return true;
	}
	else
	{
		return false;
	}
}

//-------------------------------------------------------------------------------------------------
static Bool findSingleSubObj(RenderObjClass* robj, const AsciiString& boneName, Matrix3D& mtx, Int& boneIndex)
{
	if (boneName.isNone() || boneName.isEmpty())
		return false;

	RenderObjClass* childObject = robj->Get_Sub_Object_By_Name(boneName.str());
	if (childObject)
	{
		mtx = childObject->Get_Transform();

		// you'd think this would work, but, it does not. do it the hard way.
		// boneIndex = childObject->Get_Sub_Object_Bone_Index(childObject);

		for (Int subObj = 0; subObj < robj->Get_Num_Sub_Objects(); subObj++)
		{
			RenderObjClass* test = robj->Get_Sub_Object(subObj);
			if (test == childObject)
			{
				boneIndex = robj->Get_Sub_Object_Bone_Index(0, subObj);
#if defined(RTS_DEBUG)
				test->Release_Ref();
				test = robj->Get_Sub_Object_On_Bone(0, boneIndex);
				DEBUG_ASSERTCRASH(test != nullptr && test == childObject, ("*** ASSET ERROR: Hmm, bone problem"));
#endif
			}
			if (test) test->Release_Ref();
		}

		childObject->Release_Ref();

		return true;
	}
	else
	{
		return false;
	}
}

//-------------------------------------------------------------------------------------------------
static Bool doSingleBoneName(RenderObjClass* robj, const AsciiString& boneName, PristineBoneInfoMap& map)
{
	Bool foundAsBone = false;
	Bool foundAsSubObj = false;

	PristineBoneInfo info;
	AsciiString tmp;

	AsciiString boneNameTmp = boneName;
	boneNameTmp.toLower();	// convert to all-lowercase to avoid case sens issues later

	setFPMode();

	if (findSingleBone(robj, boneNameTmp, info.mtx, info.boneIndex))
	{
//DEBUG_LOG(("added bone %s",boneNameTmp.str()));
		BONEPOS_LOG(("Caching bone %s (index %d)", boneNameTmp.str(), info.boneIndex));
		BONEPOS_DUMPMATRIX3D(&(info.mtx));

		map[NAMEKEY(boneNameTmp)] = info;
		foundAsBone = true;
	}

	for (Int i = 1; i <= 99; ++i)
	{
		tmp.format("%s%02d", boneNameTmp.str(), i);
		if (findSingleBone(robj, tmp, info.mtx, info.boneIndex))
		{
//DEBUG_LOG(("added bone %s",tmp.str()));
			BONEPOS_LOG(("Caching bone %s (index %d)", tmp.str(), info.boneIndex));
			BONEPOS_DUMPMATRIX3D(&(info.mtx));
			map[NAMEKEY(tmp)] = info;
			foundAsBone = true;
		}
		else
		{
			break;
		}
	}

	if (!foundAsBone)
	{
		if (findSingleSubObj(robj, boneNameTmp, info.mtx, info.boneIndex))
		{
//DEBUG_LOG(("added subobj %s",boneNameTmp.str()));
			BONEPOS_LOG(("Caching bone from subobject %s (index %d)", boneNameTmp.str(), info.boneIndex));
			BONEPOS_DUMPMATRIX3D(&(info.mtx));
			map[NAMEKEY(boneNameTmp)] = info;
			foundAsSubObj = true;
		}

		for (Int i = 1; i <= 99; ++i)
		{
			tmp.format("%s%02d", boneNameTmp.str(), i);
			if (findSingleSubObj(robj, tmp, info.mtx, info.boneIndex))
			{
//DEBUG_LOG(("added subobj %s",tmp.str()));
				BONEPOS_LOG(("Caching bone from subobject %s (index %d)", tmp.str(), info.boneIndex));
				BONEPOS_DUMPMATRIX3D(&(info.mtx));
				map[NAMEKEY(tmp)] = info;
				foundAsSubObj = true;
			}
			else
			{
				break;
			}
		}
	}

	return foundAsBone || foundAsSubObj;
}

//-------------------------------------------------------------------------------------------------
void ModelConditionInfo::validateStuff(RenderObjClass* robj, Real scale, const std::vector<AsciiString>& extraPublicBones) const
{
// srj sez: hm, this doesn't make sense; I think we really do need to validate transition states.
//	if (m_transition != NO_TRANSITION)
//		return;

	loadAnimations();
	if (!(m_validStuff & PUBLIC_BONES_VALID) && isValidTimeToCalcLogicStuff())
	{
		for (std::vector<AsciiString>::const_iterator bone_it = extraPublicBones.begin(); bone_it != extraPublicBones.end(); ++bone_it)
		{
			addPublicBone(*bone_it);
		}
		m_validStuff |= PUBLIC_BONES_VALID;
	}
	validateCachedBones(robj, scale);
	validateTurretInfo();
	validateWeaponBarrelInfo();
}

//-------------------------------------------------------------------------------------------------
void ModelConditionInfo::validateCachedBones(RenderObjClass* robj, Real scale) const
{
	//DEBUG_ASSERTCRASH(isValidTimeToCalcLogicStuff(), ("calling validateCachedBones() from in GameClient!"));
	if (m_validStuff & PRISTINE_BONES_VALID)
		return;

	if (!isValidTimeToCalcLogicStuff())
	{
		m_pristineBones.clear();
		m_validStuff &= ~PRISTINE_BONES_VALID;
		return;
	}

	setFPMode();

	BONEPOS_LOG(("Validating bones for %s: %s", m_modelName.str(), getDescription().str()));
	//BONEPOS_LOG(("Passing in valid render obj: %d", (robj != 0)));
	BONEPOS_DUMPREAL(scale);

	m_pristineBones.clear();

	// go ahead and set this here, in case we return early.
	m_validStuff |= PRISTINE_BONES_VALID;

	Bool tossRobj = false;
	if (robj == nullptr)
	{
		if (m_modelName.isEmpty())
		{
			//BONEPOS_LOG(("Bailing: model name is empty"));
			return;
		}

		robj = W3DDisplay::m_assetManager->Create_Render_Obj(m_modelName.str(), scale, 0);
		DEBUG_ASSERTCRASH(robj, ("*** ASSET ERROR: Model %s not found!",m_modelName.str()));
		if (!robj)
		{
			//BONEPOS_LOG(("Bailing: could not load render object"));
			return;
		}
		tossRobj = true;
	}

	Matrix3D			originalTransform = robj->Get_Transform();	// save the transform
	HLodClass*		hlod = nullptr;
	HAnimClass*		curAnim = nullptr;
	int						numFrames = 0;
	float					frame = 0.0f;
	int						mode = 0;
	float					mult = 1.0f;

	if (robj->Class_ID() == RenderObjClass::CLASSID_HLOD)
	{
		hlod = (HLodClass*)robj;
		curAnim = hlod->Peek_Animation_And_Info(frame, numFrames, mode, mult);
	}

	// if we have any animations in this state, always choose the first, since the animations
	// vary on a per-client basis.
	HAnimClass* animToUse;
	if (!m_animations.empty())
	{
		animToUse = m_animations.front().getAnimHandle();	// return an AddRef'ed handle
	}
	else
	{
		animToUse = curAnim;	// Peek_Animation_And_Info does not addref, so we must do so here
		if (animToUse)
			animToUse->Add_Ref();
	}
	if (animToUse != nullptr)
	{
		// make sure we're in frame zero.
		Int whichFrame = testFlagBit(m_flags, PRISTINE_BONE_POS_IN_FINAL_FRAME) ? animToUse->Get_Num_Frames()-1 : 0;
		// Tiberium Project @feature or the frame the state names
		if (m_pristineBoneFrame >= 0)
			whichFrame = m_pristineBoneFrame < animToUse->Get_Num_Frames() ? m_pristineBoneFrame : animToUse->Get_Num_Frames() - 1;
		robj->Set_Animation(animToUse, whichFrame, RenderObjClass::ANIM_MODE_MANUAL);
		// must balance the addref, above
		REF_PTR_RELEASE(animToUse);
		animToUse = nullptr;
	}

	Matrix3D tmp(true);
	tmp.Scale(scale);
	robj->Set_Transform(tmp);					// set to identity transform

	if (TheGlobalData)
	{
		for (std::vector<AsciiString>::const_iterator it = TheGlobalData->m_standardPublicBones.begin(); it != TheGlobalData->m_standardPublicBones.end(); ++it)
		{
			if (!doSingleBoneName(robj, *it, m_pristineBones))
			{
				// don't crash here, since these are catch-all global bones and won't be present in most models.
				//DEBUG_CRASH(("public bone %s (and variations thereof) not found in model %s!",it->str(),m_modelName.str()));
			}
			//else
			//{
			//	DEBUG_LOG(("global bone %s (or variations thereof) found in model %s",it->str(),m_modelName.str()));
			//}
		}
	}
	for (std::vector<AsciiString>::const_iterator it = m_publicBones.begin(); it != m_publicBones.end(); ++it)
	{
		if (!doSingleBoneName(robj, *it, m_pristineBones))
		{
			// DO crash here, since we specifically requested this bone for this model
			DEBUG_CRASH(("*** ASSET ERROR: public bone '%s' (and variations thereof) not found in model %s!",it->str(),m_modelName.str()));
		}
		//else
		//{
		//	DEBUG_LOG(("extra bone %s (or variations thereof) found in model %s",it->str(),m_modelName.str()));
		//}
	}

	robj->Set_Transform(originalTransform);			// restore previous transform
	if (curAnim != nullptr)
	{
		robj->Set_Animation(curAnim, frame, mode);
		hlod->Set_Animation_Frame_Rate_Multiplier(mult);
	}

	if (tossRobj)
	{
		REF_PTR_RELEASE(robj);
	}
}

//-------------------------------------------------------------------------------------------------
void ModelConditionInfo::validateWeaponBarrelInfo() const
{
	//DEBUG_ASSERTCRASH(isValidTimeToCalcLogicStuff(), ("calling validateWeaponBarrelInfo() from in GameClient!"));
	if (m_validStuff & BARRELS_VALID)
		return;

	if (!isValidTimeToCalcLogicStuff())
	{
		return;
	}

	setFPMode();

	for (int wslot = 0; wslot < WEAPONSLOT_COUNT; ++wslot)
	{
		m_weaponBarrelInfoVec[wslot].clear();
		m_hasRecoilBonesOrMuzzleFlashes[wslot] = false;

		const AsciiString& fxBoneName = m_weaponFireFXBoneName[wslot];
		const AsciiString& recoilBoneName = m_weaponRecoilBoneName[wslot];
		const AsciiString& mfName = m_weaponMuzzleFlashName[wslot];
		const AsciiString& plbName = m_weaponProjectileLaunchBoneName[wslot];

// a useful tool for finding missing INI entries in the weapon-bone block
// since this class has no idea which object it refers to, it must assume that the projectilelaunchbonename
// is required if the fxBoneName is specified
// this is not always true, since some weapons have no launched projectiles, hence the caveat in the assert message
//#if defined(RTS_DEBUG)
//    if (
//          ( m_modelName.startsWith("UV") || m_modelName.startsWith("NV") || m_modelName.startsWith("AV") ||
//            m_modelName.startsWith("uv") || m_modelName.startsWith("nv") || m_modelName.startsWith("av")
//          )
//
//          && fxBoneName.isNotEmpty()
//
//      )
//    DEBUG_ASSERTCRASH( plbName.isNotEmpty(), ("You appear to have a missing projectilelaunchbonename. \n Promptly ignore this assert if this model is used by a non-projectile-weapon-bearing unit\nModel name = %s.", m_modelName.str()) );
//#endif

		// Tiberium Project @feature a slot named with several bones (see parseWeaponBoneName)
		if (fxBoneName.find(' ') != nullptr || recoilBoneName.find(' ') != nullptr || mfName.find(' ') != nullptr
			|| plbName.find(' ') != nullptr)
		{
			validateMultiBoneBarrels(wslot);
			continue;
		}

		if (fxBoneName.isNotEmpty() || recoilBoneName.isNotEmpty() || mfName.isNotEmpty() || plbName.isNotEmpty())
		{
			Int prevFxBone = 0;
			char buffer[256];
			for (Int i = 1; i <= 99; ++i)
			{
				WeaponBarrelInfo info;
				info.m_projectileOffsetMtx.Make_Identity();

				if (!recoilBoneName.isEmpty())
				{
					snprintf(buffer, ARRAY_SIZE(buffer), "%s%02d", recoilBoneName.str(), i);
					findPristineBone(NAMEKEY(buffer), &info.m_recoilBone);
				}
				if (!mfName.isEmpty())
				{
					snprintf(buffer, ARRAY_SIZE(buffer), "%s%02d", mfName.str(), i);
					findPristineBone(NAMEKEY(buffer), &info.m_muzzleFlashBone);
#if defined(RTS_DEBUG) || defined(DEBUG_CRASHING)
					if (info.m_muzzleFlashBone)
						info.m_muzzleFlashBoneName = buffer;
#endif
				}
				if (!fxBoneName.isEmpty())
				{
					snprintf(buffer, ARRAY_SIZE(buffer), "%s%02d", fxBoneName.str(), i);
					findPristineBone(NAMEKEY(buffer), &info.m_fxBone);
					// special case: if we have multiple muzzleflashes, but only one fxbone, use that fxbone for everything.
					if (info.m_fxBone == 0 && info.m_muzzleFlashBone != 0)
						info.m_fxBone = prevFxBone;
				}

				Int plbBoneIndex = 0;
				if (!plbName.isEmpty())
				{
					snprintf(buffer, ARRAY_SIZE(buffer), "%s%02d", plbName.str(), i);
					const Matrix3D* mtx = findPristineBone(NAMEKEY(buffer), &plbBoneIndex);
					if (mtx != nullptr)
						info.m_projectileOffsetMtx = *mtx;
				}

				if (info.m_fxBone == 0 && info.m_recoilBone == 0 && info.m_muzzleFlashBone == 0 && plbBoneIndex == 0)
					break;

				CRCDEBUG_LOG(("validateWeaponBarrelInfo() - model name %s wslot %d", m_modelName.str(), wslot));
				DUMPMATRIX3D(&(info.m_projectileOffsetMtx));
				BONEPOS_LOG(("validateWeaponBarrelInfo() - model name %s wslot %d", m_modelName.str(), wslot));
				BONEPOS_DUMPMATRIX3D(&(info.m_projectileOffsetMtx));
				m_weaponBarrelInfoVec[wslot].push_back(info);

				if (info.m_recoilBone != 0 || info.m_muzzleFlashBone != 0)
					m_hasRecoilBonesOrMuzzleFlashes[wslot] = true;

				prevFxBone = info.m_fxBone;
			}

			if (m_weaponBarrelInfoVec[wslot].empty())
			{
				// try the unadorned names
				WeaponBarrelInfo info;
				if (!recoilBoneName.isEmpty())
					findPristineBone(NAMEKEY(recoilBoneName), &info.m_recoilBone);

				if (!mfName.isEmpty())
					findPristineBone(NAMEKEY(mfName), &info.m_muzzleFlashBone);

#if defined(RTS_DEBUG) || defined(DEBUG_CRASHING)
				if (info.m_muzzleFlashBone)
					info.m_muzzleFlashBoneName = mfName;
#endif

				const Matrix3D* plbMtx = plbName.isEmpty() ? nullptr : findPristineBone(NAMEKEY(plbName), nullptr);
				if (plbMtx != nullptr)
					info.m_projectileOffsetMtx = *plbMtx;
				else
					info.m_projectileOffsetMtx.Make_Identity();

				if (!fxBoneName.isEmpty())
					findPristineBone(NAMEKEY(fxBoneName), &info.m_fxBone);

				if (info.m_fxBone != 0 || info.m_recoilBone != 0 || info.m_muzzleFlashBone != 0 || plbMtx != nullptr)
				{
					CRCDEBUG_LOG(("validateWeaponBarrelInfo() - model name %s (unadorned) wslot %d", m_modelName.str(), wslot));
					DUMPMATRIX3D(&(info.m_projectileOffsetMtx));
					BONEPOS_LOG(("validateWeaponBarrelInfo() - model name %s (unadorned) wslot %d", m_modelName.str(), wslot));
					BONEPOS_DUMPMATRIX3D(&(info.m_projectileOffsetMtx));
					m_weaponBarrelInfoVec[wslot].push_back(info);
					if (info.m_recoilBone != 0 || info.m_muzzleFlashBone != 0)
						m_hasRecoilBonesOrMuzzleFlashes[wslot] = true;
				}
				else
				{
					CRCDEBUG_LOG(("validateWeaponBarrelInfo() - model name %s (unadorned) found nothing", m_modelName.str()));
					BONEPOS_LOG(("validateWeaponBarrelInfo() - model name %s (unadorned) found nothing", m_modelName.str()));
				}
			}

			DEBUG_ASSERTCRASH(!(m_modelName.isNotEmpty() && m_weaponBarrelInfoVec[wslot].empty()), ("*** ASSET ERROR: No fx bone named '%s' found in model %s!",fxBoneName.str(),m_modelName.str()));
		}
	}
	// Tiberium Project @feature the barrels of each weapon's own bones in its slot (WeaponBones)
	for (std::vector<WeaponBoneSet>::const_iterator it = m_weaponBoneSets.begin(); it != m_weaponBoneSets.end(); ++it)
	{
		buildBarrels(it->m_fxBoneName, it->m_recoilBoneName, it->m_muzzleFlashName, it->m_launchBoneName,
			it->m_barrels, it->m_hasRecoilBonesOrMuzzleFlashes);
	}
	m_validStuff |= BARRELS_VALID;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the barrels of a slot with the weapon the object holds in it (WeaponBones), else the
// slot's own: the MARV's gun of each squad on a tread fires from its own muzzle
const ModelConditionInfo::WeaponBarrelInfoVec& ModelConditionInfo::getBarrelsFor(Int wslot, const Object* obj, Bool* hasRecoilOrFlash) const
{
	if (!m_weaponBoneSets.empty() && obj != nullptr)
	{
		const Weapon* weapon = obj->getWeaponInWeaponSlot((WeaponSlotType)wslot);
		if (weapon != nullptr && weapon->getTemplate() != nullptr)
		{
			const NameKeyType key = weapon->getTemplate()->getNameKey();
			for (std::vector<WeaponBoneSet>::const_iterator it = m_weaponBoneSets.begin(); it != m_weaponBoneSets.end(); ++it)
			{
				if (it->m_slot == wslot && it->m_weaponKey == key)
				{
					if (hasRecoilOrFlash != nullptr)
						*hasRecoilOrFlash = it->m_hasRecoilBonesOrMuzzleFlashes;
					return it->m_barrels;
				}
			}
		}
	}
	if (hasRecoilOrFlash != nullptr)
		*hasRecoilOrFlash = m_hasRecoilBonesOrMuzzleFlashes[wslot];
	return m_weaponBarrelInfoVec[wslot];
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project: the most barrels the slot has with any of its weapons (its recoil records)
size_t ModelConditionInfo::getMostBarrelsFor(Int wslot) const
{
	size_t most = m_weaponBarrelInfoVec[wslot].size();
	for (std::vector<WeaponBoneSet>::const_iterator it = m_weaponBoneSets.begin(); it != m_weaponBoneSets.end(); ++it)
	{
		if (it->m_slot == wslot && it->m_barrels.size() > most)
			most = it->m_barrels.size();
	}
	return most;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the bones a weapon bone entry names, in order: for each name its numbered
// bones (name01, name02 ...), or the bone itself when it has none
void ModelConditionInfo::expandWeaponBoneNames(const AsciiString& names, std::vector<Int>& bones, std::vector<const Matrix3D*>* matrices) const
{
	bones.clear();
	if (matrices != nullptr)
		matrices->clear();
	char token[256];
	const char* p = names.str();
	while (*p != '\0')
	{
		while (*p == ' ')
			++p;
		Int len = 0;
		while (p[len] != '\0' && p[len] != ' ')
			++len;
		if (len == 0)
			break;
		if (len >= (Int)sizeof(token) - 3)
			len = (Int)sizeof(token) - 4;
		memcpy(token, p, len);
		token[len] = '\0';
		p += len;

		Bool numbered = false;
		char buffer[256];
		for (Int i = 1; i <= 99; ++i)
		{
			snprintf(buffer, ARRAY_SIZE(buffer), "%s%02d", token, i);
			Int index = 0;
			const Matrix3D* mtx = findPristineBone(NAMEKEY(buffer), &index);
			if (mtx == nullptr && index == 0)
				break;
			numbered = true;
			bones.push_back(index);
			if (matrices != nullptr)
				matrices->push_back(mtx);
		}
		if (!numbered)
		{
			Int index = 0;
			const Matrix3D* mtx = findPristineBone(NAMEKEY(token), &index);
			if (mtx != nullptr || index != 0)
			{
				bones.push_back(index);
				if (matrices != nullptr)
					matrices->push_back(mtx);
			}
		}
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the barrels of a slot named with several bones: barrel k takes the k-th
// bone of each kind; fewer effect or launch bones than barrels repeat in turn, as one effect bone
// serves every muzzle flash in Zero Hour's own case
void ModelConditionInfo::validateMultiBoneBarrels(Int wslot) const
{
	buildBarrels(m_weaponFireFXBoneName[wslot], m_weaponRecoilBoneName[wslot], m_weaponMuzzleFlashName[wslot],
		m_weaponProjectileLaunchBoneName[wslot], m_weaponBarrelInfoVec[wslot], m_hasRecoilBonesOrMuzzleFlashes[wslot]);
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project: barrels from bone names (each kind's names apart by spaces), as validateMultiBoneBarrels has them
void ModelConditionInfo::buildBarrels(const AsciiString& fxNames, const AsciiString& recoilNames, const AsciiString& flashNames,
	const AsciiString& launchNames, WeaponBarrelInfoVec& barrels, Bool& hasRecoilOrFlash) const
{
	barrels.clear();
	hasRecoilOrFlash = false;
	std::vector<Int> fx, recoil, flash, launch;
	std::vector<const Matrix3D*> launchMatrices;
	expandWeaponBoneNames(fxNames, fx, nullptr);
	expandWeaponBoneNames(recoilNames, recoil, nullptr);
	expandWeaponBoneNames(flashNames, flash, nullptr);
	expandWeaponBoneNames(launchNames, launch, &launchMatrices);
	size_t count = fx.size();
	if (recoil.size() > count) count = recoil.size();
	if (flash.size() > count) count = flash.size();
	if (launch.size() > count) count = launch.size();
	for (size_t k = 0; k < count; ++k)
	{
		WeaponBarrelInfo info;
		info.m_projectileOffsetMtx.Make_Identity();
		if (!fx.empty())
			info.m_fxBone = fx[k % fx.size()];
		if (k < recoil.size())
			info.m_recoilBone = recoil[k];
		if (k < flash.size())
			info.m_muzzleFlashBone = flash[k];
		if (!launch.empty() && launchMatrices[k % launch.size()] != nullptr)
			info.m_projectileOffsetMtx = *launchMatrices[k % launch.size()];
		barrels.push_back(info);
		if (info.m_recoilBone != 0 || info.m_muzzleFlashBone != 0)
			hasRecoilOrFlash = true;
	}
}

//-------------------------------------------------------------------------------------------------
void ModelConditionInfo::validateTurretInfo() const
{
	//DEBUG_ASSERTCRASH(isValidTimeToCalcLogicStuff(), ("calling validateTurretInfo() from in GameClient!"));
	if (m_validStuff & TURRETS_VALID)
		return;

	setFPMode();

	for (int tslot = 0; tslot < MAX_TURRETS; ++tslot)
	{
		TurretInfo& tur = m_turrets[tslot];
		if (!isValidTimeToCalcLogicStuff() || m_modelName.isEmpty())
		{
			tur.m_turretAngleBone = 0;
			tur.m_turretPitchBone = 0;
			tur.m_twinAngleBone = 0;
			tur.m_twinPitchBone = 0;
			continue;
		}

		// Tiberium Project @feature the twin bones turn with the turret; one missing is left still
		tur.m_twinAngleBone = 0;
		tur.m_twinPitchBone = 0;
		if (tur.m_twinAngleNameKey != NAMEKEY_INVALID && findPristineBone(tur.m_twinAngleNameKey, &tur.m_twinAngleBone) == nullptr)
			tur.m_twinAngleBone = 0;
		if (tur.m_twinPitchNameKey != NAMEKEY_INVALID && findPristineBone(tur.m_twinPitchNameKey, &tur.m_twinPitchBone) == nullptr)
			tur.m_twinPitchBone = 0;

		if (tur.m_turretAngleNameKey != NAMEKEY_INVALID)
		{
			if (findPristineBone(tur.m_turretAngleNameKey, &tur.m_turretAngleBone) == nullptr)
			{
				DEBUG_CRASH(("*** ASSET ERROR: TurretBone %s not found! (%s)",KEYNAME(tur.m_turretAngleNameKey).str(),m_modelName.str()));
				tur.m_turretAngleBone = 0;
			}
		}
		else
		{
			tur.m_turretAngleBone = 0;
		}

		if (tur.m_turretPitchNameKey != NAMEKEY_INVALID)
		{
			if (findPristineBone(tur.m_turretPitchNameKey, &tur.m_turretPitchBone) == nullptr)
			{
				DEBUG_CRASH(("*** ASSET ERROR: TurretBone %s not found! (%s)",KEYNAME(tur.m_turretPitchNameKey).str(),m_modelName.str()));
				tur.m_turretPitchBone = 0;
			}
		}
		else
		{
			tur.m_turretPitchBone = 0;
		}
	}

	// Tiberium Project @feature the more bones the turrets turn alike; one missing is left still
	for (std::vector<ExtraTwinBone>::iterator it = m_extraTwinBones.begin(); it != m_extraTwinBones.end(); ++it)
	{
		it->m_bone = 0;
		if (isValidTimeToCalcLogicStuff() && m_modelName.isNotEmpty() && it->m_nameKey != NAMEKEY_INVALID
			&& findPristineBone(it->m_nameKey, &it->m_bone) == nullptr)
			it->m_bone = 0;
	}

	if (isValidTimeToCalcLogicStuff())
	{
		m_validStuff |= TURRETS_VALID;
	}
}

//-------------------------------------------------------------------------------------------------
const Matrix3D* ModelConditionInfo::findPristineBone(NameKeyType boneName, Int* boneIndex) const
{
	DEBUG_ASSERTCRASH((m_validStuff & PRISTINE_BONES_VALID), ("*** ASSET ERROR: bones are not valid"));
	if (!(m_validStuff & PRISTINE_BONES_VALID))
	{
		// set it to zero, some callers rely on this
		if (boneIndex)
			*boneIndex = 0;
		return nullptr;
	}

	if (boneName == NAMEKEY_INVALID)
	{
		// set it to zero, some callers rely on this
		if (boneIndex)
			*boneIndex = 0;
		return nullptr;
	}

	PristineBoneInfoMap::const_iterator it = m_pristineBones.find(boneName);
	if (it != m_pristineBones.end())
	{
		if (boneIndex)
			*boneIndex = it->second.boneIndex;
		return &it->second.mtx;
	}
	else
	{
		// set it to zero -- some callers rely on this!
		if (boneIndex)
			*boneIndex = 0;
		return nullptr;
	}
}

//-------------------------------------------------------------------------------------------------
Bool ModelConditionInfo::findPristineBonePos(NameKeyType boneName, Coord3D& pos) const
{
	const Matrix3D* mtx = findPristineBone(boneName, nullptr);
	if (mtx)
	{
		Vector3 v = mtx->Get_Translation();
		pos.x = v.X;
		pos.y = v.Y;
		pos.z = v.Z;
		return true;
	}
	else
	{
		pos.zero();
		return false;
	}
}

//-------------------------------------------------------------------------------------------------
void ModelConditionInfo::loadAnimations() const
{
#ifdef RETAIN_ANIM_HANDLES
	for (W3DAnimationVector::const_iterator it2 = m_animations.begin(); it2 != m_animations.end(); ++it2)
	{
		HAnimClass* h = it2->getAnimHandle();	// just force it to get loaded
		REF_PTR_RELEASE(h);
		h = nullptr;
	}
#else
	// srj sez: I think there is no real reason to preload these all anymore. things that need the anims
	// (for bones) will force an implicit load anyway, but there's no point in forcibly loading the anims
	// that don't contain interesting logical bones.
#endif
}

//-------------------------------------------------------------------------------------------------
void ModelConditionInfo::clear()
{
	int i;
#if RTS_ZEROHOUR
	m_decal.m_texture.clear();	// Tiberium Project @feature (10.22)
	m_decal.m_additive = TRUE;
	m_decal.m_sizeX = m_decal.m_sizeY = 0.0f;
	m_decal.m_opacity = 1.0f;
	m_decal.m_houseColor = FALSE;
	m_decal.m_selectedOnly = FALSE;
	m_decal.m_placementOnly = FALSE;
	m_decal.m_localPlayerOnly = FALSE;
	m_decal.m_maxHeight = 0.0f;
#endif
#if defined(RTS_DEBUG)
	m_description.clear();
#endif
	m_conditionsYesVec.clear();
	m_modelName.clear();
	for (i = 0; i < MAX_TURRETS; ++i)
	{
		m_turrets[i].clear();
	}
	m_hideShowVec.clear();
	for (i = 0; i < WEAPONSLOT_COUNT; ++i)
	{
		m_weaponFireFXBoneName[i].clear();
		m_weaponRecoilBoneName[i].clear();
		m_weaponMuzzleFlashName[i].clear();
		m_weaponProjectileLaunchBoneName[i].clear();
		m_weaponBarrelInfoVec[i].clear();
		m_hasRecoilBonesOrMuzzleFlashes[i] = false;
	}
	m_extraTwinBones.clear();	// Tiberium Project
	m_weaponBoneSets.clear();	// Tiberium Project
	m_fxEvents.clear();				// Tiberium Project
	m_spins.clear();					// Tiberium Project
	m_particleSysBones.clear();
	m_animations.clear();
	m_flags = 0;
	m_transitionKey = NAMEKEY_INVALID;
	m_allowToFinishKey = NAMEKEY_INVALID;
	m_iniReadFlags = 0;
	m_mode = RenderObjClass::ANIM_MODE_ONCE;
	m_transitionSig = NO_TRANSITION;
	m_animMinSpeedFactor = 1.0f;
	m_animBlendTime = 0.0f;
	m_pristineBoneFrame = -1;	// Tiberium Project
	m_animMaxSpeedFactor = 1.0f;
	m_pristineBones.clear();
	m_validStuff = 0;
}

//-------------------------------------------------------------------------------------------------
W3DModelDrawModuleData::W3DModelDrawModuleData() :
	m_validated(0),
	m_okToChangeModelColor(false),
	m_proceduralDamage(false),
	m_buffLooks(false),
	m_invertStealthOpacity(false),
	m_spotlightRefreshFrames(0),
	m_spotlightSweepFrames(0),
  m_particlesAttachedToAnimatedBones(false),
	m_animationsRequirePower(true),
#ifdef CACHE_ATTACH_BONE
	m_attachToDrawableBoneOffsetValid(false),
#endif
	m_minLODRequired(STATIC_GAME_LOD_LOW),
	m_defaultState(-1)
{
	const Real MAX_SHIFT = 3.0f;
	const Real INITIAL_RECOIL_RATE = 2.0f;
	const Real RECOIL_DAMPING = 0.4f;
	const Real SETTLE_RATE = 0.065f;

	m_projectileBoneFeedbackEnabledSlots = 0;
	m_initialRecoil = INITIAL_RECOIL_RATE;
	m_maxRecoil = MAX_SHIFT;
	m_recoilDamping = RECOIL_DAMPING;
	m_recoilSettle = SETTLE_RATE;


  m_receivesDynamicLights = TRUE;

	// m_ignoreConditionStates defaults to all zero, which is what we want
}

//-------------------------------------------------------------------------------------------------
void W3DModelDrawModuleData::validateStuffForTimeAndWeather(const Drawable* draw, Bool night, Bool snowy) const
{
	if (!isValidTimeToCalcLogicStuff())
		return;

	enum
	{
		NORMAL			= 0x0001,
		NIGHT				= 0x0002,
		SNOWY				= 0x0004,
		NIGHT_SNOWY	= 0x0008
	};

	Int mode;
	if (night)
	{
		mode = (snowy) ? NIGHT_SNOWY : NIGHT;
	}
	else
	{
		mode = (snowy) ? SNOWY : NORMAL;
	}

	if (m_validated & mode)
		return;

	m_validated |= mode;

	ModelConditionVector::iterator c_it = m_conditionStates.begin();
	for (; c_it != m_conditionStates.end(); ++c_it)
	{
		if (!c_it->matchesMode(false, false) && !c_it->matchesMode(night, snowy))
			continue;

		c_it->validateStuff(nullptr, draw->getScale(), m_extraPublicBones);
	}

	for (TransitionMap::iterator t_it = m_transitionMap.begin(); t_it != m_transitionMap.end(); ++t_it)
	{
		// here's the tricky part: only want to load the anims for this one if there is at least one
		// source AND at least one dest state that matches the current mode
		NameKeyType src = recoverSrcState(t_it->first);
		NameKeyType dst = recoverDstState(t_it->first);

		Bool a = false;
		Bool b = false;
		for (c_it = m_conditionStates.begin(); c_it != m_conditionStates.end(); ++c_it)
		{

			if (!a && c_it->m_transitionKey == src && c_it->matchesMode(night, snowy))
				a = true;

			if (!b && c_it->m_transitionKey == dst && c_it->matchesMode(night, snowy))
				b = true;

		}
		// Tiberium Project: or a transition with that key (a chained transition starts where one ends)
		for (TransitionMap::const_iterator u_it = m_transitionMap.begin(); !a && u_it != m_transitionMap.end(); ++u_it)
		{
			if (u_it->second.m_transitionKey == src)
				a = true;
		}
		if (a && b)
		{
			t_it->second.loadAnimations();
			// nope -- transition states don't get public bones.
			//it->addPublicBone(m_extraPublicBones);

		// srj sez: hm, this doesn't make sense; I think we really do need to validate transition states.
			t_it->second.validateStuff(nullptr, draw->getScale(), m_extraPublicBones);
		}
	}
}

//-------------------------------------------------------------------------------------------------
W3DModelDrawModuleData::~W3DModelDrawModuleData()
{
	m_conditionStateMap.clear();
}

//-------------------------------------------------------------------------------------------------
void W3DModelDrawModuleData::preloadAssets( TimeOfDay timeOfDay, Real scale ) const
{

	for( ModelConditionVector::iterator it = m_conditionStates.begin();
			 it != m_conditionStates.end();
			 ++it )
	{

		it->preloadAssets( timeOfDay, scale );

	}

}

//-------------------------------------------------------------------------------------------------
AsciiString W3DModelDrawModuleData::getBestModelNameForWB(const ModelConditionFlags& c) const
{
	const ModelConditionInfo* info = findBestInfo(c);
	if (info)
		return info->m_modelName;
	return AsciiString::TheEmptyString;
}

#ifdef CACHE_ATTACH_BONE
//-------------------------------------------------------------------------------------------------
const Vector3* W3DModelDrawModuleData::getAttachToDrawableBoneOffset(const Drawable* draw) const
{
	if (m_attachToDrawableBone.isEmpty())
	{
		return nullptr;
	}
	else
	{
		if (!m_attachToDrawableBoneOffsetValid)
		{
		// must use pristine bone here since the result is used by logic
			Matrix3D boneMtx;
			if (draw->getPristineBonePositions(m_attachToDrawableBone.str(), 0, nullptr, &boneMtx, 1) == 1)
			{
				m_attachToDrawableBoneOffset = boneMtx.Get_Translation();
			}
			else
			{
				m_attachToDrawableBoneOffset.X = 0;
				m_attachToDrawableBoneOffset.Y = 0;
				m_attachToDrawableBoneOffset.Z = 0;
			}
			m_attachToDrawableBoneOffsetValid = true;
		}
		return &m_attachToDrawableBoneOffset;
	}
}
#endif

//-------------------------------------------------------------------------------------------------
enum ParseCondStateType CPP_11(: Int)
{
	PARSE_NORMAL,
	PARSE_DEFAULT,
	PARSE_TRANSITION,
	PARSE_ALIAS
};

//-------------------------------------------------------------------------------------------------
static void parseAsciiStringLC( INI* ini, void * /*instance*/, void *store, const void* /*userData*/ )
{
	AsciiString* asciiString = (AsciiString *)store;
	*asciiString = ini->getNextAsciiString();
	asciiString->toLower();
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature TreadScroll = LeftBone RightBone Multiplier [DriveSpeedFraction]
void W3DModelDrawModuleData::parseTreadScroll(INI* ini, void* instance, void* /*store*/, const void* /*userData*/)
{
	W3DModelDrawModuleData* self = (W3DModelDrawModuleData*)instance;
	TreadScrollInfo info;
	info.m_leftBone = ini->getNextAsciiString();
	info.m_rightBone = ini->getNextAsciiString();
	info.m_multiplier = INI::scanReal(ini->getNextToken());
	const char* fraction = ini->getNextTokenOrNull();
	info.m_driveSpeedFraction = fraction != nullptr ? INI::scanPercentToReal(fraction) : 0.05f;
	self->m_treadScrolls.push_back(info);
}

//-------------------------------------------------------------------------------------------------
void W3DModelDrawModuleData::buildFieldParse(MultiIniFieldParse& p)
{
  ModuleData::buildFieldParse(p);

	static const FieldParse dataFieldParse[] =
	{
		{ "InitialRecoilSpeed",	INI::parseVelocityReal, nullptr, offsetof(W3DModelDrawModuleData, m_initialRecoil) },
		{ "MaxRecoilDistance",	INI::parseReal, nullptr, offsetof(W3DModelDrawModuleData, m_maxRecoil) },
		{ "RecoilDamping",	INI::parseReal, nullptr, offsetof(W3DModelDrawModuleData, m_recoilDamping) },
		{ "RecoilSettleSpeed",	INI::parseVelocityReal, nullptr, offsetof(W3DModelDrawModuleData, m_recoilSettle) },
		{ "OkToChangeModelColor",	INI::parseBool, nullptr, offsetof(W3DModelDrawModuleData, m_okToChangeModelColor) },
		{ "ProceduralDamage",	INI::parseBool, nullptr, offsetof(W3DModelDrawModuleData, m_proceduralDamage) },	// Tiberium Project
		{ "BuffLooks",	INI::parseBool, nullptr, offsetof(W3DModelDrawModuleData, m_buffLooks) },	// Tiberium Project
		{ "InvertStealthOpacity",	INI::parseBool, nullptr, offsetof(W3DModelDrawModuleData, m_invertStealthOpacity) },	// Tiberium Project
		{ "TreadScroll",	W3DModelDrawModuleData::parseTreadScroll, nullptr, 0 },	// Tiberium Project
		{ "SpotlightRefreshTime",	INI::parseDurationUnsignedInt, nullptr, offsetof(W3DModelDrawModuleData, m_spotlightRefreshFrames) },	// Tiberium Project
		{ "SpotlightSweepTime",	INI::parseDurationUnsignedInt, nullptr, offsetof(W3DModelDrawModuleData, m_spotlightSweepFrames) },	// Tiberium Project
		{ "AnimationsRequirePower",	INI::parseBool, nullptr, offsetof(W3DModelDrawModuleData, m_animationsRequirePower) },
		{ "ParticlesAttachedToAnimatedBones",	INI::parseBool, nullptr, offsetof(W3DModelDrawModuleData, m_particlesAttachedToAnimatedBones) },
		{ "MinLODRequired",		INI::parseStaticGameLODLevel,	nullptr,	offsetof(W3DModelDrawModuleData, m_minLODRequired) },
		{ "ProjectileBoneFeedbackEnabledSlots", INI::parseBitString32, TheWeaponSlotTypeNames, offsetof(W3DModelDrawModuleData, m_projectileBoneFeedbackEnabledSlots) },
		{ "DefaultConditionState", W3DModelDrawModuleData::parseConditionState, (void*)PARSE_DEFAULT, 0 },
		{ "ConditionState", W3DModelDrawModuleData::parseConditionState, (void*)PARSE_NORMAL, 0 },
		{ "AliasConditionState", W3DModelDrawModuleData::parseConditionState, (void*)PARSE_ALIAS, 0 },
		{ "TransitionState", W3DModelDrawModuleData::parseConditionState, (void*)PARSE_TRANSITION, 0 },
		{ "TrackMarks", parseAsciiStringLC, nullptr, offsetof(W3DModelDrawModuleData, m_trackFile) },
		{ "ExtraPublicBone", INI::parseAsciiStringVectorAppend, nullptr, offsetof(W3DModelDrawModuleData, m_extraPublicBones) },
		{ "AttachToBoneInAnotherModule", parseAsciiStringLC, nullptr, offsetof(W3DModelDrawModuleData, m_attachToDrawableBone) },
		{ "IgnoreConditionStates", ModelConditionFlags::parseFromINI, nullptr, offsetof(W3DModelDrawModuleData, m_ignoreConditionStates) },
		{ "ReceivesDynamicLights", INI::parseBool, nullptr, offsetof(W3DModelDrawModuleData, m_receivesDynamicLights) },
		{ nullptr, nullptr, nullptr, 0 }
	};
  p.add(dataFieldParse);

}

//-------------------------------------------------------------------------------------------------
enum AnimParseType CPP_11(: Int)
{
	ANIM_NORMAL,
	ANIM_IDLE
};

//-------------------------------------------------------------------------------------------------
static void parseAnimation(INI* ini, void *instance, void * /*store*/, const void* userData)
{
	// GeneralsX @bugfix BenderAI 13/02/2026 Use uintptr_t for pointer cast (fighter19 64-bit pattern)
	AnimParseType animType = (AnimParseType)(uintptr_t)userData;

	AsciiString animName = ini->getNextAsciiString();
	animName.toLower();

	const char* distanceCoveredToken = ini->getNextTokenOrNull();
	Real distanceCovered = distanceCoveredToken ? INI::scanReal(distanceCoveredToken) : 0;
	DEBUG_ASSERTCRASH(!(animType == ANIM_IDLE && distanceCovered != 0), ("You should not specify nonzero DistanceCovered values for Idle Anims"));

	const char* timesToRepeatToken = ini->getNextTokenOrNull();
	Int timesToRepeat = timesToRepeatToken ? INI::scanInt(timesToRepeatToken) : 1;
	if (timesToRepeat < 1) timesToRepeat = 1;

	W3DAnimationInfo animInfo(animName, (animType == ANIM_IDLE), distanceCovered);

	ModelConditionInfo* self = (ModelConditionInfo*)instance;
	if (self->m_iniReadFlags & (1<<ANIMS_COPIED_FROM_DEFAULT_STATE))
	{
		self->m_iniReadFlags &= ~((1<<ANIMS_COPIED_FROM_DEFAULT_STATE)|(1<<GOT_IDLE_ANIMS)|(1<<GOT_NONIDLE_ANIMS));
		self->m_animations.clear();
	}

	if (animInfo.isIdleAnim())
		self->m_iniReadFlags |= (1<<GOT_IDLE_ANIMS);
	else
		self->m_iniReadFlags |= (1<<GOT_NONIDLE_ANIMS);

	if (!animName.isEmpty() && !animName.isNone())
	{
		while (timesToRepeat--)
			self->m_animations.push_back(animInfo);
	}
}

//-------------------------------------------------------------------------------------------------
static void parseShowHideSubObject(INI* ini, void *instance, void *store, const void* userData)
{
	std::vector<ModelConditionInfo::HideShowSubObjInfo>* vec = (std::vector<ModelConditionInfo::HideShowSubObjInfo>*)store;
	AsciiString subObjName = ini->getNextAsciiString();
	subObjName.toLower();

	// handle "None"
	if (subObjName.isNone())
	{
		vec->clear();
		return;
	}

	while (subObjName.isNotEmpty())
	{
		Bool found = false;
		for (std::vector<ModelConditionInfo::HideShowSubObjInfo>::iterator it = vec->begin(); it != vec->end(); ++it)
		{
			if (stricmp(it->subObjName.str(), subObjName.str()) == 0)
			{
				it->hide = (userData != nullptr);
				found = true;
			}
		}

		if (!found)
		{
			ModelConditionInfo::HideShowSubObjInfo info;
			info.subObjName = subObjName;
			info.hide = (userData != nullptr);
			vec->push_back(info);
		}
		subObjName = ini->getNextAsciiString();
		subObjName.toLower();
	}
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::showSubObject( const AsciiString& name, Bool show )
{
	if( name.isNotEmpty() )
	{
		Bool found = false;
		for( std::vector<ModelConditionInfo::HideShowSubObjInfo>::iterator it = m_subObjectVec.begin(); it != m_subObjectVec.end(); ++it )
		{
			if( stricmp( it->subObjName.str(), name.str() ) == 0 )
			{
				it->hide = !show;
				found = true;
			}
		}

		if( !found )
		{
			ModelConditionInfo::HideShowSubObjInfo info;
			info.subObjName = name;
			info.hide = !show;
			m_subObjectVec.push_back( info );
		}
	}
}



//-------------------------------------------------------------------------------------------------
static void parseWeaponBoneName(INI* ini, void *instance, void * store, const void* /*userData*/)
{
	ModelConditionInfo* self = (ModelConditionInfo*)instance;
	AsciiString* arr = (AsciiString*)store;

	WeaponSlotType wslot = (WeaponSlotType)INI::scanIndexList(ini->getNextToken(), TheWeaponSlotTypeNames);
	arr[wslot] = ini->getNextAsciiString();
	arr[wslot].toLower();
	if (arr[wslot].isNone())
		arr[wslot].clear();

	if (self)
		self->addPublicBone(arr[wslot]);

	// Tiberium Project @feature more bone names for the slot: its barrels are each name's numbered bones
	// (or the bone itself) in turn, as C&C4's weapons fire from several differently named bones (left and
	// right missile pods, a cannon and a machine gun). Kept as one string, the names apart by spaces
	if (arr[wslot].isNotEmpty())
	{
		for (const char* token = ini->getNextTokenOrNull(); token != nullptr; token = ini->getNextTokenOrNull())
		{
			AsciiString extra = token;
			extra.toLower();
			arr[wslot].concat(' ');
			arr[wslot].concat(extra);
			if (self)
				self->addPublicBone(extra);
		}
	}
}

//-------------------------------------------------------------------------------------------------
static void parseParticleSysBone(INI* ini, void *instance, void * store, const void * /*userData*/)
{
	ParticleSysBoneInfo info;
	info.boneName = ini->getNextAsciiString();
	info.boneName.toLower();
	ini->parseParticleSystemTemplate(ini, instance, &(info.particleSystemTemplate), nullptr);
	ModelConditionInfo *self = (ModelConditionInfo *)instance;
	self->m_particleSysBones.push_back(info);
}

//-------------------------------------------------------------------------------------------------
static void parseRealRange( INI *ini, void *instance, void *store, const void* /*userData*/ )
{
	ModelConditionInfo *self = (ModelConditionInfo *)instance;

	const char *token = ini->getNextToken();
	self->m_animMinSpeedFactor = ini->scanReal( token );
	token = ini->getNextToken();
	self->m_animMaxSpeedFactor = ini->scanReal( token );
}

//-------------------------------------------------------------------------------------------------
static void parseLowercaseNameKey(INI* ini, void *instance, void * store, const void * /*userData*/)
{
	NameKeyType* key = (NameKeyType*)store;

	AsciiString tmp = ini->getNextToken();
	tmp.toLower();

	*key = NAMEKEY(tmp.str());
}

//-------------------------------------------------------------------------------------------------
#if RTS_ZEROHOUR
//-------------------------------------------------------------------------------------------------
/** Tiberium Project: AnimationBlendTime = msec, kept in seconds */
static void parseAnimBlendTime(INI* ini, void * /*instance*/, void * store, const void * /*userData*/)
{
	*(Real *)store = INI::scanReal(ini->getNextToken()) / 1000.0f;
}

// Tiberium Project @feature FXEvent = <frame> <FXList> [<bone> | NONE] [SKIPPED]
static void parseFXEvent(INI* ini, void *instance, void * /*store*/, const void * /*userData*/)
{
	ModelConditionInfo* self = (ModelConditionInfo*)instance;
	ModelConditionInfo::FXEventInfo ev;
	ev.m_frame = INI::scanReal(ini->getNextToken());
	ev.m_fxName = ini->getNextToken();
	ev.m_fx = TheFXListStore->findFXList(ev.m_fxName.str());
	DEBUG_ASSERTCRASH(ev.m_fx != nullptr || stricmp(ev.m_fxName.str(), "None") == 0, ("FXList %s not found!", ev.m_fxName.str()));
	ev.m_whenSkipped = FALSE;
	for (const char* token = ini->getNextTokenOrNull(); token != nullptr; token = ini->getNextTokenOrNull())
	{
		if (stricmp(token, "SKIPPED") == 0)
			ev.m_whenSkipped = TRUE;
		else if (stricmp(token, "NONE") != 0)
			ev.m_bone = token;
	}
	if (ev.m_fx != nullptr)
		self->m_fxEvents.push_back(ev);
}

#if RTS_ZEROHOUR
// Tiberium Project @feature (10.22) Decal = <texture> <ADDITIVE | ALPHA> <size x> <size y> [HOUSECOLOR] [SELECTED]
// [PLACEMENT] [LOCALPLAYER] [OPACITY <percent>] [MAXHEIGHT <height>]: C&C4's ShadowInfo in a model condition (a sensor's
// or detector's ring, the shield's ring, the Rig's)
static void parseDecal(INI* ini, void *instance, void * /*store*/, const void * /*userData*/)
{
	ModelConditionInfo* self = (ModelConditionInfo*)instance;
	ModelConditionInfo::DecalInfo &d = self->m_decal;
	d.m_texture = ini->getNextToken();
	d.m_additive = stricmp(ini->getNextToken(), "ALPHA") != 0;
	d.m_sizeX = INI::scanReal(ini->getNextToken());
	d.m_sizeY = INI::scanReal(ini->getNextToken());
	d.m_opacity = 1.0f;
	d.m_houseColor = FALSE;
	d.m_selectedOnly = FALSE;
	d.m_placementOnly = FALSE;
	d.m_localPlayerOnly = FALSE;
	d.m_maxHeight = 0.0f;
	for (const char* token = ini->getNextTokenOrNull(); token != nullptr; token = ini->getNextTokenOrNull())
	{
		if (stricmp(token, "HOUSECOLOR") == 0)
			d.m_houseColor = TRUE;
		else if (stricmp(token, "SELECTED") == 0)
			d.m_selectedOnly = TRUE;
		else if (stricmp(token, "PLACEMENT") == 0)
			d.m_placementOnly = TRUE;
		else if (stricmp(token, "LOCALPLAYER") == 0)
			d.m_localPlayerOnly = TRUE;
		else if (stricmp(token, "MAXHEIGHT") == 0)
		{
			const char* value = ini->getNextTokenOrNull();
			if (value != nullptr)
				d.m_maxHeight = INI::scanReal(value);
		}
		else if (stricmp(token, "OPACITY") == 0)
		{
			const char* value = ini->getNextTokenOrNull();
			if (value != nullptr)
				d.m_opacity = INI::scanPercentToReal(value);
		}
	}
}
#endif

// Tiberium Project @feature SpinBone = <bone> <X | Y | Z> <degrees a second>
static void parseSpinBone(INI* ini, void *instance, void * /*store*/, const void * /*userData*/)
{
	ModelConditionInfo* self = (ModelConditionInfo*)instance;
	ModelConditionInfo::SpinInfo spin;
	spin.m_bone = ini->getNextToken();
	const char* axis = ini->getNextToken();
	spin.m_axis = (axis[0] == 'X' || axis[0] == 'x') ? 0 : ((axis[0] == 'Y' || axis[0] == 'y') ? 1 : 2);
	spin.m_degreesPerSecond = INI::scanReal(ini->getNextToken());
	self->m_spins.push_back(spin);
}
#endif

static void parseBoneNameKey(INI* ini, void *instance, void * store, const void * /*userData*/)
{
	ModelConditionInfo* self = (ModelConditionInfo*)instance;
	NameKeyType* key = (NameKeyType*)store;

	AsciiString tmp = ini->getNextToken();
	tmp.toLower();

	if (self)
		self->addPublicBone(tmp);

	if (tmp.isEmpty() || tmp.isNone())
		*key = NAMEKEY_INVALID;
	else
		*key = NAMEKEY(tmp.str());
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature a turret's twin field (userData: the turret twice, plus one for pitch): its first bone as
// before, any more names more bones the turret turns (or pitches) alike. A state's own line replaces those it took
// from the default state.
static void parseTurretTwin(INI* ini, void *instance, void * store, const void * userData)
{
	parseBoneNameKey(ini, instance, store, nullptr);
	ModelConditionInfo* self = (ModelConditionInfo*)instance;
	if (self == nullptr)
		return;
	const Int code = (Int)(uintptr_t)userData;
	const Int turret = code >> 1;
	const Bool pitch = (code & 1) != 0;
	for (std::vector<ModelConditionInfo::ExtraTwinBone>::iterator it = self->m_extraTwinBones.begin(); it != self->m_extraTwinBones.end(); )
	{
		if (it->m_turret == turret && it->m_pitch == pitch)
			it = self->m_extraTwinBones.erase(it);
		else
			++it;
	}
	for (const char* token = ini->getNextTokenOrNull(); token != nullptr; token = ini->getNextTokenOrNull())
	{
		AsciiString name = token;
		name.toLower();
		if (name.isEmpty() || name.isNone())
			continue;
		self->addPublicBone(name);
		ModelConditionInfo::ExtraTwinBone extra;
		extra.m_turret = turret;
		extra.m_pitch = pitch;
		extra.m_nameKey = NAMEKEY(name);
		extra.m_bone = 0;
		self->m_extraTwinBones.push_back(extra);
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature WeaponBones = <slot> <weapon> FireFX:<bone> Launch:<bone> Recoil:<bone> MuzzleFlash:<bone>: the
// bones the slot uses while it holds that weapon (a kind named again adds names: its barrels in turn). A state's own
// line for a slot and weapon replaces the one it took from the default state.
static void parseWeaponBones(INI* ini, void *instance, void * /*store*/, const void * /*userData*/)
{
	ModelConditionInfo* self = (ModelConditionInfo*)instance;
	ModelConditionInfo::WeaponBoneSet set;
	set.m_slot = INI::scanIndexList(ini->getNextToken(), TheWeaponSlotTypeNames);
	set.m_weaponKey = NAMEKEY(ini->getNextToken());
	set.m_hasRecoilBonesOrMuzzleFlashes = false;
	for (const char* token = ini->getNextTokenOrNull(); token != nullptr; token = ini->getNextTokenOrNull())
	{
		const char* colon = strchr(token, ':');
		if (colon == nullptr || colon == token || colon[1] == '\0')
			throw INI_INVALID_DATA;
		char kind[32];
		const size_t len = (size_t)(colon - token) < sizeof(kind) - 1 ? (size_t)(colon - token) : sizeof(kind) - 1;
		memcpy(kind, token, len);
		kind[len] = '\0';
		AsciiString name = colon + 1;
		name.toLower();
		if (name.isNone())
			continue;
		AsciiString* field = nullptr;
		if (stricmp(kind, "FireFX") == 0)
			field = &set.m_fxBoneName;
		else if (stricmp(kind, "Launch") == 0)
			field = &set.m_launchBoneName;
		else if (stricmp(kind, "Recoil") == 0)
			field = &set.m_recoilBoneName;
		else if (stricmp(kind, "MuzzleFlash") == 0)
			field = &set.m_muzzleFlashName;
		else
			throw INI_INVALID_DATA;
		if (field->isNotEmpty())
			field->concat(' ');
		field->concat(name);
		if (self)
			self->addPublicBone(name);
	}
	if (self == nullptr)
		return;
	for (std::vector<ModelConditionInfo::WeaponBoneSet>::iterator it = self->m_weaponBoneSets.begin(); it != self->m_weaponBoneSets.end(); ++it)
	{
		if (it->m_slot == set.m_slot && it->m_weaponKey == set.m_weaponKey)
		{
			*it = set;
			return;
		}
	}
	self->m_weaponBoneSets.push_back(set);
}

//-------------------------------------------------------------------------------------------------
static Bool doesStateExist(const ModelConditionVector& v, const ModelConditionFlags& f)
{
	for (ModelConditionVector::const_iterator it = v.begin(); it != v.end(); ++it)
	{
		for (Int i = it->getConditionsYesCount()-1; i >= 0; --i)
		{
			if (f == it->getNthConditionsYes(i))
				return true;
		}
	}
	return false;
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @tweak a release build says what was wrong with a draw's condition state as well
// (DEBUG_CRASH is compiled out there, and the INI error alone names only the line)
static void assetError( INI *ini, const char *what )
{
	fprintf( stderr, "[W3DModelDraw] ASSET ERROR at line %d of %s: %s\n", (int)ini->getLineNum(), ini->getFilename().str(), what );
	fflush( stderr );
}

//-------------------------------------------------------------------------------------------------
void W3DModelDrawModuleData::parseConditionState(INI* ini, void *instance, void * /*store*/, const void* userData)
{
	static const FieldParse myFieldParse[] =
	{
		{ "Model",	parseAsciiStringLC, nullptr, offsetof(ModelConditionInfo, m_modelName) },
		{ "Turret",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[0].m_turretAngleNameKey) },
		{ "TurretArtAngle", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[0].m_turretArtAngle) },
		{ "TurretPitch",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[0].m_turretPitchNameKey) },
		{ "TurretArtPitch", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[0].m_turretArtPitch) },
		{ "AltTurret",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[1].m_turretAngleNameKey) },
		{ "AltTurretArtAngle", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[1].m_turretArtAngle) },
		{ "AltTurretPitch",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[1].m_turretPitchNameKey) },
		{ "AltTurretArtPitch", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[1].m_turretArtPitch) },
#if RTS_ZEROHOUR
		// Tiberium Project @feature the time (msec) this state's animation fades in from the previous one's
		{ "AnimationBlendTime", parseAnimBlendTime, nullptr, offsetof(ModelConditionInfo, m_animBlendTime) },
		// Tiberium Project @feature the frame of the state's animation its weapons' bones are taken at (C&C4 and Kane's Wrath's
		// FrameForPristineBonePositions: a soldier's muzzle where the gun is up, not where its attack begins)
		{ "PristineBoneFrame", INI::parseInt, nullptr, offsetof(ModelConditionInfo, m_pristineBoneFrame) },
		// Tiberium Project @feature C&C4's frame events and procedural spins
		{ "FXEvent", parseFXEvent, nullptr, 0 },
		{ "SpinBone", parseSpinBone, nullptr, 0 },
		{ "Decal", parseDecal, nullptr, 0 },	// Tiberium Project @feature (10.22)
#endif
		// Tiberium Project @feature a second bone each turret turns and pitches alike (twin gun pods)
		{ "TurretTwin",	parseTurretTwin, (void*)(uintptr_t)0, offsetof(ModelConditionInfo, m_turrets[0].m_twinAngleNameKey) },
		{ "TurretTwinPitch",	parseTurretTwin, (void*)(uintptr_t)1, offsetof(ModelConditionInfo, m_turrets[0].m_twinPitchNameKey) },
		{ "AltTurretTwin",	parseTurretTwin, (void*)(uintptr_t)2, offsetof(ModelConditionInfo, m_turrets[1].m_twinAngleNameKey) },
		{ "AltTurretTwinPitch",	parseTurretTwin, (void*)(uintptr_t)3, offsetof(ModelConditionInfo, m_turrets[1].m_twinPitchNameKey) },
#if RTS_ZEROHOUR
		// Tiberium Project @feature further turrets (Turret3 to Turret8), the same fields as Turret's
		{ "Turret3",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[2].m_turretAngleNameKey) },
		{ "Turret3ArtAngle", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[2].m_turretArtAngle) },
		{ "Turret3Pitch",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[2].m_turretPitchNameKey) },
		{ "Turret3ArtPitch", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[2].m_turretArtPitch) },
		{ "Turret3Twin",	parseTurretTwin, (void*)(uintptr_t)4, offsetof(ModelConditionInfo, m_turrets[2].m_twinAngleNameKey) },
		{ "Turret3TwinPitch",	parseTurretTwin, (void*)(uintptr_t)5, offsetof(ModelConditionInfo, m_turrets[2].m_twinPitchNameKey) },
		{ "Turret4",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[3].m_turretAngleNameKey) },
		{ "Turret4ArtAngle", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[3].m_turretArtAngle) },
		{ "Turret4Pitch",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[3].m_turretPitchNameKey) },
		{ "Turret4ArtPitch", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[3].m_turretArtPitch) },
		{ "Turret4Twin",	parseTurretTwin, (void*)(uintptr_t)6, offsetof(ModelConditionInfo, m_turrets[3].m_twinAngleNameKey) },
		{ "Turret4TwinPitch",	parseTurretTwin, (void*)(uintptr_t)7, offsetof(ModelConditionInfo, m_turrets[3].m_twinPitchNameKey) },
		{ "Turret5",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[4].m_turretAngleNameKey) },
		{ "Turret5ArtAngle", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[4].m_turretArtAngle) },
		{ "Turret5Pitch",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[4].m_turretPitchNameKey) },
		{ "Turret5ArtPitch", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[4].m_turretArtPitch) },
		{ "Turret5Twin",	parseTurretTwin, (void*)(uintptr_t)8, offsetof(ModelConditionInfo, m_turrets[4].m_twinAngleNameKey) },
		{ "Turret5TwinPitch",	parseTurretTwin, (void*)(uintptr_t)9, offsetof(ModelConditionInfo, m_turrets[4].m_twinPitchNameKey) },
		{ "Turret6",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[5].m_turretAngleNameKey) },
		{ "Turret6ArtAngle", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[5].m_turretArtAngle) },
		{ "Turret6Pitch",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[5].m_turretPitchNameKey) },
		{ "Turret6ArtPitch", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[5].m_turretArtPitch) },
		{ "Turret6Twin",	parseTurretTwin, (void*)(uintptr_t)10, offsetof(ModelConditionInfo, m_turrets[5].m_twinAngleNameKey) },
		{ "Turret6TwinPitch",	parseTurretTwin, (void*)(uintptr_t)11, offsetof(ModelConditionInfo, m_turrets[5].m_twinPitchNameKey) },
		{ "Turret7",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[6].m_turretAngleNameKey) },
		{ "Turret7ArtAngle", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[6].m_turretArtAngle) },
		{ "Turret7Pitch",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[6].m_turretPitchNameKey) },
		{ "Turret7ArtPitch", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[6].m_turretArtPitch) },
		{ "Turret7Twin",	parseTurretTwin, (void*)(uintptr_t)12, offsetof(ModelConditionInfo, m_turrets[6].m_twinAngleNameKey) },
		{ "Turret7TwinPitch",	parseTurretTwin, (void*)(uintptr_t)13, offsetof(ModelConditionInfo, m_turrets[6].m_twinPitchNameKey) },
		{ "Turret8",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[7].m_turretAngleNameKey) },
		{ "Turret8ArtAngle", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[7].m_turretArtAngle) },
		{ "Turret8Pitch",	parseBoneNameKey, nullptr, offsetof(ModelConditionInfo, m_turrets[7].m_turretPitchNameKey) },
		{ "Turret8ArtPitch", INI::parseAngleReal, nullptr, offsetof(ModelConditionInfo, m_turrets[7].m_turretArtPitch) },
		{ "Turret8Twin",	parseTurretTwin, (void*)(uintptr_t)14, offsetof(ModelConditionInfo, m_turrets[7].m_twinAngleNameKey) },
		{ "Turret8TwinPitch",	parseTurretTwin, (void*)(uintptr_t)15, offsetof(ModelConditionInfo, m_turrets[7].m_twinPitchNameKey) },
#endif
		{ "ShowSubObject", parseShowHideSubObject, (void*)nullptr, offsetof(ModelConditionInfo, m_hideShowVec) },
		{ "HideSubObject", parseShowHideSubObject, (void*)1, offsetof(ModelConditionInfo, m_hideShowVec) },
		{ "WeaponFireFXBone", parseWeaponBoneName, nullptr, offsetof(ModelConditionInfo, m_weaponFireFXBoneName[0]) },
		{ "WeaponRecoilBone", parseWeaponBoneName, nullptr, offsetof(ModelConditionInfo, m_weaponRecoilBoneName[0]) },
		{ "WeaponMuzzleFlash", parseWeaponBoneName, nullptr, offsetof(ModelConditionInfo, m_weaponMuzzleFlashName[0]) },
		{ "WeaponLaunchBone", parseWeaponBoneName, nullptr, offsetof(ModelConditionInfo, m_weaponProjectileLaunchBoneName[0]) },
		{ "WeaponHideShowBone", parseWeaponBoneName, nullptr, offsetof(ModelConditionInfo, m_weaponProjectileHideShowName[0]) },
		{ "WeaponBones", parseWeaponBones, nullptr, 0 },	// Tiberium Project
		{ "Animation", parseAnimation, (void*)ANIM_NORMAL, offsetof(ModelConditionInfo, m_animations) },
		{ "IdleAnimation", parseAnimation, (void*)ANIM_IDLE, offsetof(ModelConditionInfo, m_animations) },
		{ "AnimationMode", INI::parseIndexList, TheAnimModeNames, offsetof(ModelConditionInfo, m_mode) },
		{ "TransitionKey", parseLowercaseNameKey, nullptr, offsetof(ModelConditionInfo, m_transitionKey) },
		{ "WaitForStateToFinishIfPossible", parseLowercaseNameKey, nullptr, offsetof(ModelConditionInfo, m_allowToFinishKey) },
		{ "Flags", INI::parseBitString32, ACBitsNames, offsetof(ModelConditionInfo, m_flags) },
		{ "ParticleSysBone", parseParticleSysBone, nullptr, 0 },
		{ "AnimationSpeedFactorRange", parseRealRange, nullptr, 0 },
		{ nullptr, nullptr, nullptr, 0 }
	};

	ModelConditionInfo info;
	W3DModelDrawModuleData* self = (W3DModelDrawModuleData*)instance;
	// GeneralsX @bugfix BenderAI 13/02/2026 Use uintptr_t for pointer cast (fighter19 64-bit pattern)
	ParseCondStateType cst = (ParseCondStateType)(uintptr_t)userData;
	switch (cst)
	{
		case PARSE_DEFAULT:
		{
			if (self->m_defaultState >= 0)
			{
				DEBUG_CRASH(("*** ASSET ERROR: you may have only one default state!"));
				assetError( ini, "you may have only one default state!" );
				throw INI_INVALID_DATA;
			}
			else if (ini->getNextTokenOrNull())
			{
				DEBUG_CRASH(("*** ASSET ERROR: unknown keyword"));
				assetError( ini, "unknown keyword" );
				throw INI_INVALID_DATA;
			}
			else
			{
				if (!self->m_conditionStates.empty())
				{
					DEBUG_CRASH(("*** ASSET ERROR: when using DefaultConditionState, it must be the first state listed (%s)",TheThingTemplateBeingParsedName.str()));
					assetError( ini, "when using DefaultConditionState, it must be the first state listed" );
					throw INI_INVALID_DATA;
				}

				// note, this is size(), not size()-1, since we haven't actually modified the list yet
				self->m_defaultState = self->m_conditionStates.size();
				//DEBUG_LOG(("set default state to %d",self->m_defaultState));

				// add an empty conditionstateflag set
				ModelConditionFlags blankConditions;
				info.m_conditionsYesVec.clear();
				info.m_conditionsYesVec.push_back(blankConditions);

	#if defined(RTS_DEBUG)
				info.m_description.clear();
				info.m_description.concat(TheThingTemplateBeingParsedName);
				info.m_description.concat(" DEFAULT");
	#endif
			}
		}
		break;

		case PARSE_TRANSITION:
		{
			AsciiString firstNm = ini->getNextToken();
			AsciiString secondNm = ini->getNextToken();
			firstNm.toLower();
			secondNm.toLower();
			NameKeyType firstKey = NAMEKEY(firstNm);
			NameKeyType secondKey = NAMEKEY(secondNm);

			if (firstKey == secondKey)
			{
				DEBUG_CRASH(("*** ASSET ERROR: You may not declare a transition between two identical states"));
				assetError( ini, "You may not declare a transition between two identical states" );
				throw INI_INVALID_DATA;
			}

			if (self->m_defaultState >= 0)
			{
				info = self->m_conditionStates.at(self->m_defaultState);
				info.m_iniReadFlags |= (1<<ANIMS_COPIED_FROM_DEFAULT_STATE);
				info.m_transitionKey = NAMEKEY_INVALID;
				info.m_allowToFinishKey = NAMEKEY_INVALID;
			}

			info.m_transitionSig = buildTransitionSig(firstKey, secondKey);
	#if defined(RTS_DEBUG)
			info.m_description.clear();
			info.m_description.concat(TheThingTemplateBeingParsedName);
			info.m_description.concat(" TRANSITION: ");
			info.m_description.concat(firstNm);
			info.m_description.concat(" ");
			info.m_description.concat(secondNm);
	#endif

		}
		break;

		case PARSE_ALIAS:
		{
			if (self->m_conditionStates.empty())
			{
				DEBUG_CRASH(("*** ASSET ERROR: AliasConditionState must refer to the previous state!"));
				assetError( ini, "AliasConditionState must refer to the previous state!" );
				throw INI_INVALID_DATA;
			}

			ModelConditionInfo& prevState = self->m_conditionStates.at(self->m_conditionStates.size()-1);

			ModelConditionFlags conditionsYes;

	#if defined(RTS_DEBUG)
			AsciiString description;
			conditionsYes.parse(ini, &description);

			prevState.m_description.concat("\nAKA: ");
			prevState.m_description.concat(description);
	#else
			conditionsYes.parse(ini, nullptr);
	#endif

			if (conditionsYes.anyIntersectionWith(self->m_ignoreConditionStates))
			{
				DEBUG_CRASH(("You should not specify bits in a state once they are used in IgnoreConditionStates (%s)", TheThingTemplateBeingParsedName.str()));
				assetError( ini, "You should not specify bits in a state once they are used in IgnoreConditionStates" );
				throw INI_INVALID_DATA;
			}

			if (doesStateExist(self->m_conditionStates, conditionsYes))
			{
				DEBUG_CRASH(("*** ASSET ERROR: duplicate condition states are not currently allowed"));
				assetError( ini, "duplicate condition states are not currently allowed" );
				throw INI_INVALID_DATA;
			}


			if (!conditionsYes.any() && self->m_defaultState >= 0)
			{
				DEBUG_CRASH(("*** ASSET ERROR: you may not specify both a Default state and a Conditions=None state"));
				assetError( ini, "you may not specify both a Default state and a Conditions=None state" );
				throw INI_INVALID_DATA;
			}

			prevState.m_conditionsYesVec.push_back(conditionsYes);

			// yes, return, NOT break!
			return;
		}

		case PARSE_NORMAL:
		{
			if (self->m_defaultState >= 0 && cst != PARSE_ALIAS)
			{
				info = self->m_conditionStates.at(self->m_defaultState);
				info.m_iniReadFlags |= (1<<ANIMS_COPIED_FROM_DEFAULT_STATE);
				info.m_conditionsYesVec.clear();
			}
	// no, we do not currently require a default state, cuz it would break the exiting INI
	// files too badly. maybe someday.
	//	else
	//	{
	//		DEBUG_CRASH(("*** ASSET ERROR: you must specify a default state"));
	//		throw INI_INVALID_DATA;
	//	}

			ModelConditionFlags conditionsYes;
	#if defined(RTS_DEBUG) || defined(DEBUG_CRASHING)
			AsciiString description;
			conditionsYes.parse(ini, &description);

			info.m_description.clear();
			info.m_description.concat(TheThingTemplateBeingParsedName);
			info.m_description.concat("\n         ");
			info.m_description.concat(description);
	#else
			conditionsYes.parse(ini, nullptr);
	#endif

			if (conditionsYes.anyIntersectionWith(self->m_ignoreConditionStates))
			{
				DEBUG_CRASH(("You should not specify bits in a state once they are used in IgnoreConditionStates (%s)", TheThingTemplateBeingParsedName.str()));
				assetError( ini, "You should not specify bits in a state once they are used in IgnoreConditionStates" );
				throw INI_INVALID_DATA;
			}

			if (self->m_defaultState < 0 && self->m_conditionStates.empty() && conditionsYes.any())
			{
				// it doesn't actually NEED to be first, but it does need to be present, and this is the simplest way to enforce...
				DEBUG_CRASH(("*** ASSET ERROR: when not using DefaultConditionState, the first ConditionState must be for NONE (%s)",TheThingTemplateBeingParsedName.str()));
				assetError( ini, "when not using DefaultConditionState, the first ConditionState must be for NONE" );
				throw INI_INVALID_DATA;
			}

			if (!conditionsYes.any() && self->m_defaultState >= 0)
			{
				DEBUG_CRASH(("*** ASSET ERROR: you may not specify both a Default state and a Conditions=None state"));
				assetError( ini, "you may not specify both a Default state and a Conditions=None state" );
				throw INI_INVALID_DATA;
			}

			if (doesStateExist(self->m_conditionStates, conditionsYes))
			{
				DEBUG_CRASH(("*** ASSET ERROR: duplicate condition states are not currently allowed (%s)",info.m_description.str()));
				assetError( ini, "duplicate condition states are not currently allowed" );
				throw INI_INVALID_DATA;
			}

			DEBUG_ASSERTCRASH(info.m_conditionsYesVec.empty(), ("*** ASSET ERROR: nonempty m_conditionsYesVec.size(), see srj"));
			info.m_conditionsYesVec.clear();
			info.m_conditionsYesVec.push_back(conditionsYes);
		}
		break;
	}

	ini->initFromINI(&info, myFieldParse);

	if (info.m_modelName.isEmpty())
	{
		DEBUG_CRASH(("*** ASSET ERROR: you must specify a model name"));
		assetError( ini, "you must specify a model name" );
		throw INI_INVALID_DATA;
	}
	else if (info.m_modelName.isNone())
	{
		info.m_modelName.clear();
	}

	if ((info.m_iniReadFlags & (1<<GOT_IDLE_ANIMS)) && (info.m_iniReadFlags & (1<<GOT_NONIDLE_ANIMS)))
	{
		DEBUG_CRASH(("*** ASSET ERROR: you should not specify both Animations and IdleAnimations for the same state"));
		assetError( ini, "you should not specify both Animations and IdleAnimations for the same state" );
		throw INI_INVALID_DATA;
	}

	if ((info.m_iniReadFlags & (1<<GOT_IDLE_ANIMS)) && (info.m_mode != RenderObjClass::ANIM_MODE_ONCE && info.m_mode != RenderObjClass::ANIM_MODE_ONCE_BACKWARDS))
	{
		DEBUG_CRASH(("*** ASSET ERROR: Idle Anims should always use ONCE or ONCE_BACKWARDS (%s)",TheThingTemplateBeingParsedName.str()));
		assetError( ini, "Idle Anims should always use ONCE or ONCE_BACKWARDS" );
		throw INI_INVALID_DATA;
	}

	info.m_validStuff &= ~ModelConditionInfo::HAS_PROJECTILE_BONES;
	for (int wslot = 0; wslot < WEAPONSLOT_COUNT; ++wslot)
	{
		if (info.m_weaponProjectileLaunchBoneName[wslot].isNotEmpty())
		{
			info.m_validStuff |= ModelConditionInfo::HAS_PROJECTILE_BONES;
			break;
		}
	}

	if (cst == PARSE_TRANSITION)
	{
		if (info.m_iniReadFlags & (1<<GOT_IDLE_ANIMS))
		{
			DEBUG_CRASH(("*** ASSET ERROR: Transition States should not specify Idle anims"));
			assetError( ini, "Transition States should not specify Idle anims" );
			throw INI_INVALID_DATA;
		}

		if (info.m_mode != RenderObjClass::ANIM_MODE_ONCE && info.m_mode != RenderObjClass::ANIM_MODE_ONCE_BACKWARDS)
		{
			DEBUG_CRASH(("*** ASSET ERROR: Transition States should always use ONCE or ONCE_BACKWARDS"));
			assetError( ini, "Transition States should always use ONCE or ONCE_BACKWARDS" );
			throw INI_INVALID_DATA;
		}

		// Tiberium Project @feature a transition may have a TransitionKey of its own: when it ends, the
		// transition from it to the state that follows plays next (SAGE 2's draws chain their transitions:
		// a C&C4 unit stands down, then settles into its idle)
		if (info.m_allowToFinishKey != NAMEKEY_INVALID)
		{
			DEBUG_CRASH(("*** ASSET ERROR: Transition States must not have m_allowToFinishKey"));
			assetError( ini, "Transition States must not have m_allowToFinishKey" );
			throw INI_INVALID_DATA;
		}

		self->m_transitionMap[info.m_transitionSig] = info;
	}
	else
	{
		self->m_conditionStates.push_back(info);
	}
}

//-------------------------------------------------------------------------------------------------
static Int countOnBits(UnsignedInt val)
{
	Int count = 0;
	for (Int i = 0; i < 32; ++i)
	{
		if (val & 1)
			++count;
		val >>= 1;
	}
	return count;
}

//-------------------------------------------------------------------------------------------------
const ModelConditionInfo* W3DModelDrawModuleData::findBestInfo(const ModelConditionFlags& c) const
{
	ModelConditionFlags bits = c;
	bits.clear(m_ignoreConditionStates);
	return m_conditionStateMap.findBestInfo(m_conditionStates, bits);
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
W3DModelDraw::W3DModelDraw(Thing *thing, const ModuleData* moduleData) : DrawModule(thing, moduleData)
{
	int i;
	m_animationMode = RenderObjClass::ANIM_MODE_LOOP;
	m_hideHeadlights = true;
	m_pauseAnimation = false;
	m_curState = nullptr;
	m_hexColor = 0;
	m_renderObject = nullptr;
	m_distortionMeshes = nullptr;	// Tiberium Project @feature distortion meshes
	m_damageLook = 0.0f;
	for (Int i = 0; i < 8; ++i)
		m_buffLook[i] = 0.0f;
	m_fxEventState = nullptr;
	m_fxEventAnim = nullptr;
	m_fxEventFrame = -1.0f;
	m_spinRobj = nullptr;
	m_spinBones.clear();
	for (Int i = 0; i < 4; ++i)
		m_spinAngle[i] = 0.0f;
	m_animSpeedFactor = 1.0f;
	m_pausedUnpowered = false;
	m_treadScrollRobj = nullptr;
	m_treadScrollLastAngle = 0.0f;
	// Tiberium Project @feature (turrets drawn between logic frames: not drawn yet)
	for (Int turret = 0; turret < MAX_TURRETS; ++turret)
	{
		m_turretDrawnFromAngle[turret] = m_turretDrawnToAngle[turret] = 0.0f;
		m_turretDrawnFromPitch[turret] = m_turretDrawnToPitch[turret] = 0.0f;
	}
	m_turretDrawnLogicFrame = TURRET_NOT_DRAWN_YET;
	m_shadow = nullptr;
	m_shadowEnabled = TRUE;
	m_terrainDecal = nullptr;
#if RTS_ZEROHOUR
	m_conditionDecal = nullptr;	// Tiberium Project @feature (10.22)
	m_conditionDecalOf = nullptr;
	m_nextDecalDraw = nullptr;
	m_prevDecalDraw = nullptr;
	m_isDecalDraw = FALSE;
	{
		// a draw whose states have decals is listed, to have them shown or not each frame (refreshConditionDecals)
		const W3DModelDrawModuleData* data = getW3DModelDrawModuleData();
		for (ModelConditionVector::const_iterator it = data->m_conditionStates.begin(); it != data->m_conditionStates.end() && !m_isDecalDraw; ++it)
			m_isDecalDraw = it->m_decal.m_texture.isNotEmpty();
		for (TransitionMap::const_iterator it = data->m_transitionMap.begin(); it != data->m_transitionMap.end() && !m_isDecalDraw; ++it)
			m_isDecalDraw = it->second.m_decal.m_texture.isNotEmpty();
		if (m_isDecalDraw)
		{
			m_nextDecalDraw = s_firstDecalDraw;
			if (s_firstDecalDraw != nullptr)
				s_firstDecalDraw->m_prevDecalDraw = this;
			s_firstDecalDraw = this;
		}
	}
#endif
	m_trackRenderObject = nullptr;
	m_whichAnimInCurState = -1;
	m_nextState = nullptr;
	m_nextStateAnimLoopDuration = NO_NEXT_DURATION;
	for (i = 0; i < WEAPONSLOT_COUNT; ++i)
	{
		m_weaponRecoilInfoVec[i].clear();
	}
	m_needRecalcBoneParticleSystems = false;
	m_fullyObscuredByShroud = false;

	// only validate the current time-of-day and weather conditions by default.
	getW3DModelDrawModuleData()->validateStuffForTimeAndWeather(getDrawable(),
											TheGlobalData->m_timeOfDay == TIME_OF_DAY_NIGHT,
											TheGlobalData->m_weather == WEATHER_SNOWY);

	ModelConditionFlags emptyFlags;
	const ModelConditionInfo* info = findBestInfo(emptyFlags);
	if (!info)
	{
		DEBUG_CRASH(("*** ASSET ERROR: all draw modules must have an IDLE state"));
		throw INI_INVALID_DATA;
	}

	Drawable* draw = getDrawable();

  if ( draw )
  {
	  Object* obj = draw->getObject();
	  if (obj)
	  {
		  if (TheGlobalData->m_timeOfDay == TIME_OF_DAY_NIGHT)
			  m_hexColor = obj->getNightIndicatorColor();
		  else
			  m_hexColor = obj->getIndicatorColor();
	  }

    // THE VAST MAJORITY OF THESE SHOULD BE TRUE
    if ( ! getW3DModelDrawModuleData()->m_receivesDynamicLights)
    {
      draw->setReceivesDynamicLights( FALSE );
		  DEBUG_LOG(("setReceivesDynamicLights = FALSE: %s", draw->getTemplate()->getName().str()));
    }
  }

	setModelState(info);
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
void W3DModelDraw::onDrawableBoundToObject()
{
	getW3DModelDrawModuleData()->validateStuffForTimeAndWeather(getDrawable(),
											TheGlobalData->m_timeOfDay == TIME_OF_DAY_NIGHT,
											TheGlobalData->m_weather == WEATHER_SNOWY);
}

//-------------------------------------------------------------------------------------------------
//-------------------------------------------------------------------------------------------------
W3DModelDraw::~W3DModelDraw()
{
#if RTS_ZEROHOUR
	if (m_isDecalDraw)	// Tiberium Project @feature (10.22) off the list of draws with decals
	{
		if (m_prevDecalDraw != nullptr)
			m_prevDecalDraw->m_nextDecalDraw = m_nextDecalDraw;
		else
			s_firstDecalDraw = m_nextDecalDraw;
		if (m_nextDecalDraw != nullptr)
			m_nextDecalDraw->m_prevDecalDraw = m_prevDecalDraw;
		m_isDecalDraw = FALSE;
	}
#endif
	if (m_trackRenderObject && TheTerrainTracksRenderObjClassSystem)
	{
		TheTerrainTracksRenderObjClassSystem->unbindTrack(m_trackRenderObject);
		m_trackRenderObject = nullptr;
	}

	nukeCurrentRender(nullptr);
	releaseDistortionMeshes();	// Tiberium Project @feature (off the registry in any case)
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::doStartOrStopParticleSys()
{
	Bool hidden = getDrawable()->isDrawableEffectivelyHidden() || m_fullyObscuredByShroud;

	for (std::vector<ParticleSysTrackerType>::const_iterator it = m_particleSystemIDs.begin(); it != m_particleSystemIDs.end(); ++it)
	//for (std::vector<ParticleSystemID>::const_iterator it = m_particleSystemIDs.begin(); it != m_particleSystemIDs.end(); ++it)
	{
		ParticleSystem *sys = TheParticleSystemManager->findParticleSystem((*it).id);
		if (sys != nullptr) {
			// this can be null
			if (hidden) {
				sys->stop();
			} else {
				sys->start();
			}
		}
	}
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::setHidden(Bool hidden)
{
	if (m_renderObject)
		m_renderObject->Set_Hidden(hidden);

	if (m_shadow)
		m_shadow->enableShadowRender(!hidden);

	m_shadowEnabled = hidden;

	if (m_terrainDecal)
		m_terrainDecal->enableShadowRender(!hidden);

	if (m_trackRenderObject && hidden)
	{	const Coord3D* pos = getDrawable()->getPosition();
		m_trackRenderObject->addCapEdgeToTrack(pos->x,pos->y);
	}

	doStartOrStopParticleSys();
}

/**Free all data used by this model's shadow.  This is used to dynamically enable/disable shadows by the options screen*/
void W3DModelDraw::releaseShadows()	///< frees all shadow resources used by this module - used by Options screen.
{
	if (m_shadow)
		m_shadow->release();
	m_shadow = nullptr;
}

/** Create shadow resources if not already present. This is used to dynamically enable/disable shadows by the options screen*/
void W3DModelDraw::allocateShadows()
{
	const ThingTemplate *tmplate=getDrawable()->getTemplate();

	//Check if we don't already have a shadow but need one for this type of model.
	if (m_shadow == nullptr && m_renderObject && TheW3DShadowManager && tmplate->getShadowType() != SHADOW_NONE)
	{
		Shadow::ShadowTypeInfo shadowInfo;
		strlcpy(shadowInfo.m_ShadowName, tmplate->getShadowTextureName().str(), ARRAY_SIZE(shadowInfo.m_ShadowName));
		DEBUG_ASSERTCRASH(shadowInfo.m_ShadowName[0] != '\0', ("this should be validated in ThingTemplate now"));
		shadowInfo.allowUpdates			= FALSE;		//shadow image will never update
		shadowInfo.allowWorldAlign	= TRUE;	//shadow image will wrap around world objects
		shadowInfo.m_type						= (ShadowType)tmplate->getShadowType();
		shadowInfo.m_sizeX					= tmplate->getShadowSizeX();
		shadowInfo.m_sizeY					= tmplate->getShadowSizeY();
		shadowInfo.m_offsetX				= tmplate->getShadowOffsetX();
		shadowInfo.m_offsetY				= tmplate->getShadowOffsetY();
  		m_shadow = TheW3DShadowManager->addShadow(m_renderObject, &shadowInfo);
		if (m_shadow)
		{	m_shadow->enableShadowInvisible(m_fullyObscuredByShroud);
			if (m_renderObject->Is_Hidden() || !m_shadowEnabled)
				m_shadow->enableShadowRender(FALSE);
		}
	}
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::setShadowsEnabled(Bool enable)
{
	if (m_shadow)
		m_shadow->enableShadowRender(enable);
	m_shadowEnabled = enable;
}

/**collect some stats about the rendering cost of this draw module */
#if defined(RTS_DEBUG)
void W3DModelDraw::getRenderCost(RenderCost & rc) const
{
	getRenderCostRecursive(rc,m_renderObject);
	if (m_shadow)
		m_shadow->getRenderCost(rc);
}
#endif //RTS_DEBUG


/**recurse through sub-objs to collect stats about the rendering cost of this draw module */
#if defined(RTS_DEBUG)
void W3DModelDraw::getRenderCostRecursive(RenderCost & rc,RenderObjClass * robj) const
{
	if (robj == nullptr) return;

	// recurse through sub-objects
	for (int i=0; i<robj->Get_Num_Sub_Objects(); i++) {
		RenderObjClass * sub_obj = robj->Get_Sub_Object(i);
		getRenderCostRecursive(rc,sub_obj);
		REF_PTR_RELEASE(sub_obj);
	}

	// Only consider visible sub-objects.  Some vehicles have hidden headlight cones for example
	// that are not normally rendered.
	if (robj->Is_Not_Hidden_At_All()) {

		// collect stats from meshes
		if (robj->Class_ID() == RenderObjClass::CLASSID_MESH) {
			MeshClass * mesh = (MeshClass*)robj;
			MeshModelClass * model = mesh->Peek_Model();
			if (model != nullptr)
			{	if (model->Get_Flag(MeshGeometryClass::SORT))
					rc.addSortedMeshes(1);
				if (model->Get_Flag(MeshGeometryClass::SKIN))
					rc.addSkinMeshes(1);
			}

			rc.addDrawCalls(mesh->Get_Draw_Call_Count());
		}

		// collect bone stats.
		const HTreeClass * htree = robj->Get_HTree();
		if (htree != nullptr) {
			rc.addBones(htree->Num_Pivots());
		}
	}
}
#endif //RTS_DEBUG

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::setFullyObscuredByShroud(Bool fullyObscured)
{
	if (m_fullyObscuredByShroud != fullyObscured)
	{
		m_fullyObscuredByShroud = fullyObscured;

		if (m_shadow)
			m_shadow->enableShadowInvisible(m_fullyObscuredByShroud);
		if (m_terrainDecal)
			m_terrainDecal->enableShadowInvisible(m_fullyObscuredByShroud);
#if RTS_ZEROHOUR
		if (m_conditionDecal)
			m_conditionDecal->enableShadowInvisible(m_fullyObscuredByShroud);	// Tiberium Project @feature (10.22)
#endif

		doStartOrStopParticleSys();
	}
}

//-------------------------------------------------------------------------------------------------
static Bool isAnimationComplete(RenderObjClass* r)
{
	if (r && r->Class_ID() == RenderObjClass::CLASSID_HLOD)
	{
		HLodClass *hlod = (HLodClass*)r;
		return hlod->Is_Animation_Complete();
	}

	return true;
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::adjustAnimSpeedToMovementSpeed()
{
	// if the cur animation has a "distance covered" number, try to throttle
	// the animation rate to match our actual speed.
	Real dist = getCurAnimDistanceCovered();
	if (dist > 0.0f)
	{
		const Object *obj = getDrawable()->getObject();
		if (obj)
		{
			const PhysicsBehavior* physics = obj->getPhysics();
			if (physics)
			{
				Real speed = physics->getVelocityMagnitude();	// in dist/frame
				if (speed > 0.0f)
				{
					// if distance-covered is specified for this anim, adjust the frame rate
					// so it appears to sync with our unit speed
					Real desiredDurationInMsec = dist / speed * MSEC_PER_LOGICFRAME_REAL;
					setCurAnimDurationInMsec(desiredDurationInMsec);
				}
			}
		}
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature ANIMATE_BY_CONSTRUCTION_PERCENT: a structure's build-up animation (the
// SAGE 2 games unfold a building in one) shown at the frame its construction has reached, so it
// unfolds as the dozer builds, and holds while the building waits for one. Drawing only.
void W3DModelDraw::adjustAnimFrameToConstruction()
{
	if (m_curState == nullptr || m_renderObject == nullptr || !testFlagBit(m_curState->m_flags, ANIMATE_BY_CONSTRUCTION_PERCENT)
		|| m_renderObject->Class_ID() != RenderObjClass::CLASSID_HLOD)
		return;
	const Object* obj = getDrawable()->getObject();
	if (obj == nullptr)
		return;
	const Real pct = obj->getConstructionPercent();
	if (pct < 0.0f)
		return;
	HLodClass* hlod = (HLodClass*)m_renderObject;
	HAnimClass* anim = hlod->Peek_Animation();
	if (anim == nullptr || anim->Get_Num_Frames() < 1)
		return;
	Real frame = (pct / 100.0f) * INT_TO_REAL(anim->Get_Num_Frames() - 1);
	if (frame < 0.0f)
		frame = 0.0f;
	hlod->Set_Animation(anim, frame, RenderObjClass::ANIM_MODE_MANUAL);
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::adjustTransformMtx(Matrix3D& mtx) const
{
	const W3DModelDrawModuleData* d = getW3DModelDrawModuleData();

#ifdef CACHE_ATTACH_BONE
	const Vector3* offset = d->getAttachToDrawableBoneOffset(getDrawable());
	if (offset)
	{
		Vector3 tmp = mtx.Rotate_Vector(*offset);
		mtx.Adjust_X_Translation(tmp.X);
		mtx.Adjust_Y_Translation(tmp.Y);
		mtx.Adjust_Z_Translation(tmp.Z);
	}
#else
	if (d->m_attachToDrawableBone.isNotEmpty())
	{
		// override the mtx in this case. yes, call drawable, since the bone in question is
		// likely to be in another module!
		Matrix3D boneMtx;
		if (getDrawable()->getCurrentWorldspaceClientBonePositions(d->m_attachToDrawableBone.str(), boneMtx))
		{
			mtx = boneMtx;
		}
		else
		{
			DEBUG_LOG(("m_attachToDrawableBone %s not found",getW3DModelDrawModuleData()->m_attachToDrawableBone.str()));
		}
	}
#endif

	if (m_curState->m_flags & (1<<ADJUST_HEIGHT_BY_CONSTRUCTION_PERCENT))
	{
		const Object *obj = getDrawable()->getObject();
		if (obj)
		{
			Real pct = obj->getConstructionPercent();
			if (pct >= 0.0f)
			{
				Real height = obj->getGeometryInfo().getMaxHeightAbovePosition();
				mtx.Translate_Z(-height + (height * pct / 100.0f));
			}
		}
	}
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature a spotlight (C&C3's and Kane's Wrath's SpotlightDraw: the searchlights of their stealth
// detectors) stands at its bone as the bone is turned (the beam's tilt; the logic's cached offset keeps only where
// the bone is) and sweeps round the world's up axis there: every SpotlightRefreshTime it turns to a new heading,
// easing there over SpotlightSweepTime by the shorter way round. Each heading is picked from the drawable and the
// sweep's count, so no random number is drawn and no state is kept. Visual only.
static Real spotlightHeading(UnsignedInt drawableID, UnsignedInt sweep)
{
	UnsignedInt seed = drawableID * 2654435761u + sweep * 0x9E3779B9u;
	seed ^= seed >> 16;
	seed *= 0x85EBCA6Bu;
	seed ^= seed >> 13;
	return (Real)(seed & 0xFFFF) / 65536.0f * 2.0f * PI;
}

void W3DModelDraw::adjustSpotlight(Matrix3D& mtx) const
{
	const W3DModelDrawModuleData* d = getW3DModelDrawModuleData();
	const UnsignedInt refresh = d->m_spotlightRefreshFrames;
	const UnsignedInt frame = TheGameClient != nullptr ? TheGameClient->getFrame() : 0;
	const UnsignedInt id = (UnsignedInt)getDrawable()->getID();
	const UnsignedInt sweep = frame / refresh;
	const UnsignedInt into = frame - sweep * refresh;
	const Real from = spotlightHeading(id, sweep - 1);
	const Real to = spotlightHeading(id, sweep);
	Real t = d->m_spotlightSweepFrames > 0 ? (Real)into / (Real)d->m_spotlightSweepFrames : 1.0f;
	if (t > 1.0f)
		t = 1.0f;
	t = t * t * (3.0f - 2.0f * t);
	Real turn = to - from;
	while (turn > PI)
		turn -= 2.0f * PI;
	while (turn < -PI)
		turn += 2.0f * PI;
	Matrix3D boneMtx;
	if (d->m_attachToDrawableBone.isNotEmpty() && getDrawable()->getCurrentWorldspaceClientBonePositions(d->m_attachToDrawableBone.str(), boneMtx))
		mtx = boneMtx;
	// turned about the world's up axis where it stands
	const Vector3 at = mtx.Get_Translation();
	Matrix3D orientation = mtx;
	orientation.Set_Translation(Vector3(0.0f, 0.0f, 0.0f));
	Matrix3D sweepMtx(true);
	sweepMtx.Rotate_Z(from + turn * t);
	Matrix3D::Multiply(sweepMtx, orientation, &mtx);
	mtx.Set_Translation(at);
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @tweak the render object stood at the draw transform (already scaled): out of doDrawModule, for
// clientOnly_placeModelAt to do the same before a draw
void W3DModelDraw::placeRenderObject(const Matrix3D* transformMtx)
{
	if (m_renderObject)
	{
		Matrix3D mtx = *transformMtx;
		adjustTransformMtx(mtx);
		if (getW3DModelDrawModuleData()->m_spotlightRefreshFrames > 0)
			adjustSpotlight(mtx);
		m_renderObject->Set_Transform(mtx);
	}
}

#if RTS_ZEROHOUR
//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature (client only) the model stood where a draw with this transform will put it: a bone asked
// of the model between two draws (a beam's start at a muzzle) is then where it will be drawn, not where the last draw
// or the logic left the model
void W3DModelDraw::clientOnly_placeModelAt(const Matrix3D* transformMtx)
{
	Matrix3D scaledTransform;
	if (getDrawable()->getInstanceScale() != 1.0f)
	{
		scaledTransform = *transformMtx;
		scaledTransform.Scale(getDrawable()->getInstanceScale());
		transformMtx = &scaledTransform;
	}
	placeRenderObject(transformMtx);
}
#endif

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::doDrawModule(const Matrix3D* transformMtx)
{
	// update whether or not we should be animating.
	setPauseAnimation( !getDrawable()->getShouldAnimate(getW3DModelDrawModuleData()->m_animationsRequirePower) );

	Matrix3D scaledTransform;
	if (getDrawable()->getInstanceScale() != 1.0f)
	{
		// do custom scaling of the W3D model.
		scaledTransform = *transformMtx;
		scaledTransform.Scale(getDrawable()->getInstanceScale());
		transformMtx = &scaledTransform;
		if (m_renderObject)
			m_renderObject->Set_ObjectScale(getDrawable()->getInstanceScale());
	}

	if (isAnimationComplete(m_renderObject))
	{
		if (m_curState != nullptr && m_nextState != nullptr)
		{
			//DEBUG_LOG(("transition %s is complete",m_curState->m_description.str()));
			const ModelConditionInfo* nextState = m_nextState;
			UnsignedInt nextDuration = m_nextStateAnimLoopDuration;
			m_nextState = nullptr;
			m_nextStateAnimLoopDuration = NO_NEXT_DURATION;
			setModelState(nextState);
			if (nextDuration != NO_NEXT_DURATION)
			{
				//DEBUG_LOG(("restoring pending duration of %d frames",nextDuration));
				setAnimationLoopDuration(nextDuration);
			}
		}

		if (m_renderObject &&
					m_curState != nullptr &&
					m_whichAnimInCurState != -1)
		{
			if (m_curState->m_animations[m_whichAnimInCurState].isIdleAnim())
			{
				//DEBUG_LOG(("randomly switching to new idle state!"));

				// state hasn't changed, if it's been awhile, switch the idle anim
				// (yes, that's right: pass curState for prevState)
				adjustAnimation(m_curState, -1.0);
			}
			else if (testFlagBit(m_curState->m_flags, RESTART_ANIM_WHEN_COMPLETE))
			{
				adjustAnimation(m_curState, -1.0);
			}
		}
	}

	adjustAnimSpeedToMovementSpeed();
	adjustAnimFrameToConstruction();	// Tiberium Project @feature

	// set our position in the render object to our position of the drawable
	placeRenderObject(transformMtx);

	handleClientTurretPositioning();
	recalcBonesForClientParticleSystems();

  const W3DModelDrawModuleData *modData = getW3DModelDrawModuleData();
  if ( modData->m_particlesAttachedToAnimatedBones )
    updateBonesForClientParticleSystems();// LORENZEN ADDED THIS
                                          // IT REPOSITIONS PARTICLESYSTEMS TO TSTAY IN SYNC WITH ANIMATED BONES

  handleClientRecoil();

	// Tiberium Project @feature ProceduralDamage: tell the renderer how damaged the unit looks. The shown
	// damage eases toward the real damage, so new scorching spreads instead of popping in. Visual only:
	// reads the health, changes nothing in the game.
	if (modData->m_proceduralDamage && m_renderObject)
	{
		const Object* obj = getDrawable()->getObject();
		const BodyModuleInterface* body = obj ? obj->getBodyModule() : nullptr;
		Real target = 0.0f;
		if (body && body->getMaxHealth() > 0.0f)
			target = 1.0f - body->getHealth() / body->getMaxHealth();
		if (target < 0.0f) target = 0.0f;
		if (target > 1.0f) target = 1.0f;
		const Real EASE = 0.06f;
		m_damageLook += (target - m_damageLook) * EASE;
		m_renderObject->Set_Damage_Look(m_damageLook);
	}

#if RTS_ZEROHOUR
	handleAnimationExtras();	// Tiberium Project @feature frame events, spins, the unpowered pause

	// Tiberium Project @feature C&C4's buff looks and upgrade flash (BuffLooks): what its object effects draw over the
	// model (RenderBuffEffectA and B, FlashPct). EMP's grey for an object EMP'd, subdued or being sold (its
	// effects' EMP buff, under the disabled look below); the looks of its attribute modifiers (RenderBuff); the flash of an upgrade that showed parts.
	// Each look eases in and out. Visual only: reads the object, changes nothing in the game.
	if (modData->m_buffLooks && m_renderObject)
	{
		const Object* obj = getDrawable()->getObject();
		Real target[8] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };
		if (obj != nullptr)
		{
			if (obj->isDisabledByType(DISABLED_EMP) || obj->isDisabledByType(DISABLED_SUBDUED) || obj->testStatus(OBJECT_STATUS_SOLD))
				target[0] = 1.0f;
			const UnsignedInt looks = obj->getAttributeModifierRenderBuff();
			target[1] = (looks & (1u << MODIFIER_RENDER_VEIN_DETONATION)) ? 1.0f : 0.0f;
			target[2] = (looks & (1u << MODIFIER_RENDER_INCINERATOR)) ? 1.0f : 0.0f;
			target[4] = (looks & (1u << MODIFIER_RENDER_MIRROR_COAT)) ? 1.0f : 0.0f;
			target[5] = (looks & (1u << MODIFIER_RENDER_PERSONAL_SHIELDS)) ? 1.0f : 0.0f;
		}
		float look[8];
		const Real EASE = 0.15f;
		for (Int i = 0; i < 8; ++i)
		{
			m_buffLook[i] += (target[i] - m_buffLook[i]) * EASE;
			if (fabs(m_buffLook[i] - target[i]) < 0.01f)
				m_buffLook[i] = target[i];
			look[i] = m_buffLook[i];
		}
		m_renderObject->Set_Buff_Look(look);
		m_renderObject->Set_Flash_Pct(getDrawable()->getUpgradeFlashPct());
		// Tiberium Project @feature C&C4's stealth look on one's own (and allies') stealthed object, as Zero Hour's
		// see-through look is given (the 18 Nov recording: a red, see-through ghost)
		const StealthLookType stealthLook = getDrawable()->getStealthLook();
		m_renderObject->Set_Stealth_Look(stealthLook == STEALTHLOOK_VISIBLE_FRIENDLY || stealthLook == STEALTHLOOK_VISIBLE_FRIENDLY_DETECTED);
		// Tiberium Project @feature and C&C4's tint while an aimed power would reach it
		m_renderObject->Set_Target_Look(obj != nullptr && TheInGameUI != nullptr && TheInGameUI->isAimedPowerTarget(obj->getID()));
		// Tiberium Project @feature and C&C4's look for the structure being placed (its ShaderOverride_BuildPlacementCursor),
		// see-through as Zero Hour's (ObjectPlacementOpacity)
		const Bool placing = obj == nullptr && TheInGameUI != nullptr && TheInGameUI->isPlacementIcon(getDrawable());
		m_renderObject->Set_Placement_Look(placing ? max(getDrawable()->getExplicitOpacity(), 0.01f) : 0.0f);
		// Tiberium Project @feature and C&C4's disabled look (its ShaderOverride_EMP) while it is EMP'd (a Crawler being
		// decommissioned too), subdued, being sold, or paralyzed (C&C4's stasis field), as the 21 Nov recordings show
		// decommissioned units and structures in stasis: dark, their house-coloured panels glowing
		const Bool disabledLook = obj != nullptr && (target[0] > 0.0f || obj->isDisabledByType(DISABLED_PARALYZED));
		m_renderObject->Set_Disabled_Look(disabledLook);
		getDrawable()->setDrawsDisabledLook(disabledLook);	// (Zero Hour's lightning not over it)
	}
#endif

	if (!modData->m_treadScrolls.empty())
		updateTreadScroll();

	if (m_distortionMeshes != nullptr)
		noteDistortionDrawn();	// Tiberium Project @feature distortion meshes
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature C&C4's scrolling treads (its TreadScrollDraw): each TreadScroll's left and
// right treads scroll by the distance driven this draw (forward or back along the facing) times its
// multiplier; turning in place, the two sides scroll opposite, by the turn times half the unit's
// width. Below the drive fraction of the locomotor's speed the treads rest. The renderer carries
// the offsets to the tread effects (Sage2MaterialClass::Set_Bone_Scroll). Visual only.
void W3DModelDraw::updateTreadScroll()
{
	const W3DModelDrawModuleData* d = getW3DModelDrawModuleData();
	if (m_renderObject == nullptr)
		return;
	const size_t count = d->m_treadScrolls.size() * 2;
	if (m_treadScrollRobj != m_renderObject || m_treadScrollBones.size() != count)
	{
#ifdef RTS_RENDERER_D3D9
		if (m_treadScrollRobj != nullptr)
			Sage2MaterialClass::Clear_Bone_Scroll(m_treadScrollRobj);
#endif
		m_treadScrollRobj = m_renderObject;
		m_treadScrollBones.assign(count, 0);
		m_treadScrollOffsets.assign(count, 0.0f);
		for (size_t i = 0; i < d->m_treadScrolls.size(); ++i)
		{
			m_treadScrollBones[i * 2] = m_renderObject->Get_Bone_Index(d->m_treadScrolls[i].m_leftBone.str());
			m_treadScrollBones[i * 2 + 1] = m_renderObject->Get_Bone_Index(d->m_treadScrolls[i].m_rightBone.str());
		}
		const Object* obj = getDrawable()->getObject();
		m_treadScrollLastAngle = obj != nullptr ? obj->getOrientation() : 0.0f;
	}

	const Object* obj = getDrawable()->getObject();
	const PhysicsBehavior* physics = obj != nullptr ? obj->getPhysics() : nullptr;
	if (physics == nullptr)
		return;
	const Real seconds = WW3D::Get_Sync_Frame_Time() * 0.001f;
	if (seconds <= 0.0f)
		return;
	// the drive: the velocity along the facing (units per logic frame) over the time this draw covers
	Coord3D dir;
	obj->getUnitDirectionVector2D(dir);
	const Coord3D* vel = physics->getVelocity();
	const Real along = (vel->x * dir.x + vel->y * dir.y) * LOGICFRAMES_PER_SECOND * seconds;
	const AIUpdateInterface* ai = obj->getAIUpdateInterface();
	const Real maxSpeed = ai != nullptr ? ai->getCurLocomotorSpeed() : 0.0f;
	const Real speedFraction = maxSpeed > 0.0f ? physics->getVelocityMagnitude() / maxSpeed : 0.0f;
	// the turn since the last draw, the treads' run along half the unit's width
	Real turn = obj->getOrientation() - m_treadScrollLastAngle;
	m_treadScrollLastAngle = obj->getOrientation();
	if (turn > PI) turn -= 2.0f * PI;
	if (turn < -PI) turn += 2.0f * PI;
	const Real halfWidth = obj->getGeometryInfo().getMinorRadius();
	const Real pivot = turn * halfWidth;
	for (size_t i = 0; i < d->m_treadScrolls.size(); ++i)
	{
		const W3DModelDrawModuleData::TreadScrollInfo& t = d->m_treadScrolls[i];
		Real left = 0.0f, right = 0.0f;
		if (speedFraction >= t.m_driveSpeedFraction)
			left = right = along;
		// a left turn (positive angle) runs the right tread forward and the left back
		left -= pivot;
		right += pivot;
		Real& l = m_treadScrollOffsets[i * 2];
		Real& r = m_treadScrollOffsets[i * 2 + 1];
		l += left * t.m_multiplier;
		r += right * t.m_multiplier;
		l -= WWMath::Floor(l);
		r -= WWMath::Floor(r);
	}
#ifdef RTS_RENDERER_D3D9
	Sage2MaterialClass::Set_Bone_Scroll(m_renderObject, &m_treadScrollBones[0], &m_treadScrollOffsets[0], (int)count);
#endif
}

//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature distortion meshes (C&C3's, Kane's Wrath's and C&C4's DistortingObject.fx): the render object's
// meshes the distortion pass draws (Sage2DistortionClass::Draw_Mesh), each drawn while its draw is: noted in
// doDrawModule (the drawable drawn this frame: not hidden, unseen through stealth or under the shroud), cleared after
// the pass. The registry holds the draws that have any. Visual only.
struct W3DModelDraw::DistortionMeshes
{
	std::vector<MeshClass*> meshes;		///< (held by the render object)
#ifdef RTS_RENDERER_D3D9
	std::vector<Sage2DistortionMeshInfo> materials;
#endif
	Real opacity;						///< how strong this frame
	Bool drawn;							///< drawn this frame
};

namespace
{
	std::vector<W3DModelDraw*> s_distortionDraws;
}

void W3DModelDraw::findDistortionMeshes()
{
	releaseDistortionMeshes();
#ifdef RTS_RENDERER_D3D9
	if (m_renderObject == nullptr)
		return;
	std::vector<MeshClass*> meshes;
	std::vector<Sage2DistortionMeshInfo> materials;
	Sage2DistortionClass::Find_Meshes(m_renderObject, meshes, materials);
	if (meshes.empty())
		return;
	m_distortionMeshes = NEW DistortionMeshes;
	m_distortionMeshes->meshes.swap(meshes);
	m_distortionMeshes->materials.swap(materials);
	m_distortionMeshes->opacity = 0.0f;
	m_distortionMeshes->drawn = FALSE;
	s_distortionDraws.push_back(this);
#endif
}

void W3DModelDraw::releaseDistortionMeshes()
{
	if (m_distortionMeshes == nullptr)
		return;
	delete m_distortionMeshes;
	m_distortionMeshes = nullptr;
	std::vector<W3DModelDraw*>::iterator it = std::find(s_distortionDraws.begin(), s_distortionDraws.end(), this);
	if (it != s_distortionDraws.end())
	{
		*it = s_distortionDraws.back();
		s_distortionDraws.pop_back();
	}
}

void W3DModelDraw::noteDistortionDrawn()
{
	// as strong as the drawable is seen; with InvertStealthOpacity, as it is unseen through its stealth (its own fade,
	// setDrawableOpacity's, still taken: the shimmer fades with it)
	Drawable* draw = getDrawable();
	Real opacity = draw->getEffectiveOpacity();
	if (getW3DModelDrawModuleData()->m_invertStealthOpacity)
		opacity = draw->friend_getExplicitOpacity() * (1.0f - draw->friend_getEffectiveStealthOpacity());
	m_distortionMeshes->opacity = opacity;
	m_distortionMeshes->drawn = TRUE;
}

Bool W3DModelDraw::hasDistortionToDraw()
{
	for (size_t i = 0; i < s_distortionDraws.size(); ++i)
	{
		const DistortionMeshes* d = s_distortionDraws[i]->m_distortionMeshes;
		if (d != nullptr && d->drawn && d->opacity > 0.004f)
			return TRUE;
	}
	return FALSE;
}

void W3DModelDraw::renderDistortion()
{
#ifdef RTS_RENDERER_D3D9
	for (size_t i = 0; i < s_distortionDraws.size(); ++i)
	{
		const DistortionMeshes* d = s_distortionDraws[i]->m_distortionMeshes;
		if (d == nullptr || !d->drawn || d->opacity <= 0.004f)
			continue;
		for (size_t m = 0; m < d->meshes.size(); ++m)
			Sage2DistortionClass::Draw_Mesh(*d->meshes[m], d->materials[m], d->opacity);
	}
#endif
}

void W3DModelDraw::endDistortionFrame()
{
	for (size_t i = 0; i < s_distortionDraws.size(); ++i)
	{
		DistortionMeshes* d = s_distortionDraws[i]->m_distortionMeshes;
		if (d != nullptr)
			d->drawn = FALSE;
	}
}

//-------------------------------------------------------------------------------------------------
const ModelConditionInfo* W3DModelDraw::findTransitionForSig(TransitionSig sig) const
{
	const TransitionMap& transitionMap = getW3DModelDrawModuleData()->m_transitionMap;
	TransitionMap::const_iterator it = transitionMap.find(sig);
	if (it != transitionMap.end())
	{
		return &(*it).second;
	}
	return nullptr;
}

//-------------------------------------------------------------------------------------------------
Real W3DModelDraw::getCurrentAnimFraction() const
{
	if (m_curState != nullptr &&
			isAnyMaintainFrameFlagSet(m_curState->m_flags) &&
			m_renderObject != nullptr &&
			m_renderObject->Class_ID() == RenderObjClass::CLASSID_HLOD)
	{
		float framenum, dummy;
		int mode, numFrames;

		HLodClass* hlod = (HLodClass*)m_renderObject;
		/*HAnimClass* anim =*/ hlod->Peek_Animation_And_Info(framenum, numFrames, mode, dummy);
		if (framenum < 0.0)
			return 0.0;
		else if (framenum >= numFrames)
			return 1.0;
		else
			return (Real)framenum / ((Real)numFrames - 1);
	}
	else
	{
		return -1.0;
	}
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::adjustAnimation(const ModelConditionInfo* prevState, Real prevAnimFraction)
{
	if (!m_curState)
		return;

	// if the current state has m_animations associated, do the right thing
	Int numAnims = m_curState->m_animations.size();
	if (numAnims > 0)
	{
		if (numAnims == 1)
		{
			m_whichAnimInCurState = 0;
		}
		else if (prevState == m_curState)
		{
			// select an idle anim different than the currently playing one
			Int animToAvoid = m_whichAnimInCurState;
			while (m_whichAnimInCurState == animToAvoid)
				m_whichAnimInCurState = GameClientRandomValue(0, numAnims-1);
		}
		else
		{
			m_whichAnimInCurState = GameClientRandomValue(0, numAnims-1);
		}

		const W3DAnimationInfo& animInfo = m_curState->m_animations[m_whichAnimInCurState];

		if (m_renderObject)
		{
			HAnimClass* animHandle = animInfo.getAnimHandle();	// note that this now returns an ADDREFED handle, which must be released by the caller!
			if (animHandle)
			{
				Int startFrame = 0;
				if (m_curState->m_mode == RenderObjClass::ANIM_MODE_ONCE_BACKWARDS ||
						m_curState->m_mode == RenderObjClass::ANIM_MODE_LOOP_BACKWARDS)
				{
					startFrame = animHandle->Get_Num_Frames()-1;
				}

				if (testFlagBit(m_curState->m_flags, RANDOMIZE_START_FRAME))
				{
					startFrame = GameClientRandomValue(0, animHandle->Get_Num_Frames()-1);
				}
				else if (testFlagBit(m_curState->m_flags, START_FRAME_FIRST))
				{
					startFrame = 0;
				}
				else if (testFlagBit(m_curState->m_flags, START_FRAME_LAST))
				{
					startFrame = animHandle->Get_Num_Frames()-1;
				}
				// order is important here: MAINTAIN_FRAME_ACROSS_STATES is overridden by the other bits, above.
				else if (isAnyMaintainFrameFlagSet(m_curState->m_flags) &&
						prevState &&
						prevState != m_curState &&
						isAnyMaintainFrameFlagSet(prevState->m_flags) &&
						isCommonMaintainFrameFlagSet(m_curState->m_flags, prevState->m_flags) &&
						prevAnimFraction >= 0.0)
				{
					startFrame = REAL_TO_INT(prevAnimFraction * animHandle->Get_Num_Frames()-1);
				}

#if RTS_ZEROHOUR
				// Tiberium Project @feature fade in from the animation playing (a state's AnimationBlendTime)
				if (m_curState->m_animBlendTime > 0.0f && m_renderObject->Class_ID() == RenderObjClass::CLASSID_HLOD)
					((HLodClass*)m_renderObject)->Set_Animation_Blend_Time(m_curState->m_animBlendTime);
#endif
				m_renderObject->Set_Animation(animHandle, startFrame, m_curState->m_mode);
				REF_PTR_RELEASE(animHandle);
				animHandle = nullptr;

				if (m_renderObject->Class_ID() == RenderObjClass::CLASSID_HLOD)
				{
					HLodClass *hlod = (HLodClass*)m_renderObject;
					Real factor = GameClientRandomValueReal( m_curState->m_animMinSpeedFactor, m_curState->m_animMaxSpeedFactor );
					hlod->Set_Animation_Frame_Rate_Multiplier( factor );
					m_animSpeedFactor = factor;	// Tiberium Project (the unpowered pause puts it back)
					m_pausedUnpowered = false;
				}
			}
		}
	}
	else
	{
		m_whichAnimInCurState = -1;
	}

}

//-------------------------------------------------------------------------------------------------
Bool W3DModelDraw::setCurAnimDurationInMsec(Real desiredDurationInMsec)
{
	if (m_renderObject && m_renderObject->Class_ID() == RenderObjClass::CLASSID_HLOD)
	{
		HLodClass* hlod = (HLodClass*)m_renderObject;
		HAnimClass* anim = hlod->Peek_Animation();
		if (anim)
		{
			Real naturalDurationInMsec = anim->Get_Num_Frames() * 1000.0f / anim->Get_Frame_Rate();
			if (naturalDurationInMsec > 0.0f && desiredDurationInMsec > 0.0f)
			{
				Real multiplier = naturalDurationInMsec / desiredDurationInMsec;
				hlod->Set_Animation_Frame_Rate_Multiplier(multiplier);
				return true;
			}
		}
	}

	return false;
}

//-------------------------------------------------------------------------------------------------
Real W3DModelDraw::getCurAnimDistanceCovered() const
{
	if (m_curState != nullptr && m_whichAnimInCurState >= 0)
	{
		const W3DAnimationInfo& animInfo = m_curState->m_animations[m_whichAnimInCurState];
	#if defined(RTS_DEBUG)
		if (TheSkateDistOverride != 0.0f)
			return TheSkateDistOverride;
	#endif
		return animInfo.getDistanceCovered();
	}
	return 0.0f;
}

//-------------------------------------------------------------------------------------------------
/**
	Utility function to make it easier to recursively hide all objects connected to a certain bone.
	We will hide all objects connected to bones which are children of boneIdx
*/
static void doHideShowBoneSubObjs(Bool state, Int numSubObjects, Int boneIdx, RenderObjClass *fullObject, const HTreeClass *htree)
{
	// Tiberium Project @bugfix Hiding a sub-object also hides every sub-object on a child bone
	// (a turret takes its barrel with it). Skinned meshes are attached to the root bone, so hiding
	// one (e.g. a C&C4 Crawler's upgrade armor) would hide every rigid part of the model. A part on
	// the root bone has no bone-children of its own, so don't cascade from the root.
	if (boneIdx == 0)
		return;

#if 1	//(gth) fixed and tested this version
	for (Int i=0; i < numSubObjects; i++)
	{
		bool is_child = false;
		Int parentBoneIndex = fullObject->Get_Sub_Object_Bone_Index(0, i);

		while (parentBoneIndex != 0)
		{
			parentBoneIndex = htree->Get_Parent_Index(parentBoneIndex);

			if (parentBoneIndex == boneIdx)
			{
				is_child = true;
				break;
			}
		}

		if (is_child)
		{
			RenderObjClass* childObject = fullObject->Get_Sub_Object(i);
			childObject->Set_Hidden(state);
			childObject->Release_Ref();
		}
	}
#endif
#if 0	//old slow version

  for (Int i=0; i < numSubObjects; i++)
  {
  	Int childBoneIndex = fullObject->Get_Sub_Object_Bone_Index(0, i);
  	Int parentIndex = htree->Get_Parent_Index(childBoneIndex);
  	if (childBoneIndex == parentIndex)
  		continue;

  	if (parentIndex == boneIdx)	// this object has our subobject as parent so copy hide state
  	{
  		RenderObjClass* childObject = fullObject->Get_Sub_Object(i);
  		// recurse down the hierarchy to hide all sub-children
  		doHideShowBoneSubObjs(state, numSubObjects, childBoneIndex, fullObject, htree);
		childObject->Set_Hidden(state);
  		childObject->Release_Ref();
  	}
  }
#endif
}

//-------------------------------------------------------------------------------------------------
void ModelConditionInfo::WeaponBarrelInfo::setMuzzleFlashHidden(RenderObjClass *fullObject, Bool hide) const
{
	if (fullObject)
	{
		RenderObjClass* childObject = fullObject->Get_Sub_Object_On_Bone(0, m_muzzleFlashBone);
		if (childObject)
		{
			childObject->Set_Hidden(hide);
			childObject->Release_Ref();
		}
		else
		{
			DEBUG_CRASH(("*** ASSET ERROR: childObject %s not found in setMuzzleFlashHidden()",m_muzzleFlashBoneName.str()));
		}
	}
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::doHideShowSubObjs(const std::vector<ModelConditionInfo::HideShowSubObjInfo>* vec)
{
	if (!m_renderObject)
		return;

	if (!vec->empty())
	{
		for (std::vector<ModelConditionInfo::HideShowSubObjInfo>::const_iterator it = vec->begin(); it != vec->end(); ++it)
		{
			Int objIndex;
			RenderObjClass* subObj;

			if ((subObj = m_renderObject->Get_Sub_Object_By_Name(it->subObjName.str(), &objIndex)) != nullptr)
			{
				subObj->Set_Hidden(it->hide);

				const HTreeClass *htree = m_renderObject->Get_HTree();
				if (htree)
				{
					//get the bone of this subobject so we can hide all other child objects that use this bone
					//as a parent.
					Int boneIdx = m_renderObject->Get_Sub_Object_Bone_Index(0, objIndex);
					doHideShowBoneSubObjs(it->hide, m_renderObject->Get_Num_Sub_Objects(), boneIdx, m_renderObject, htree);
				}
				subObj->Release_Ref();
			}
			else
			{
				DEBUG_CRASH(("*** ASSET ERROR: SubObject %s not found (%s)!",it->subObjName.str(),getDrawable()->getTemplate()->getName().str()));
			}
		}
	}

	//Kris (added Aug 2002)
	//This is really important as it allows a person to override modelcondition show/hide objects. Used by the A10 strike
	//September 2002 -- now used by the UpgradeSubObject system.
	if( !m_subObjectVec.empty() )
	{
		updateSubObjects();
	}
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::stopClientParticleSystems()
{
	for (std::vector<ParticleSysTrackerType>::const_iterator it = m_particleSystemIDs.begin(); it != m_particleSystemIDs.end(); ++it)
	//for (std::vector<ParticleSystemID>::const_iterator it = m_particleSystemIDs.begin(); it != m_particleSystemIDs.end(); ++it)
	{
		ParticleSystem *sys = TheParticleSystemManager->findParticleSystem((*it).id);
		if (sys != nullptr)
		{
			// this can be null
			sys->destroy();
		}
	}
	m_particleSystemIDs.clear();
}

//-------------------------------------------------------------------------------------------------
/*
	DANGER WARNING READ ME
	DANGER WARNING READ ME
	DANGER WARNING READ ME

	This function must not EVER do ANYTHING which can in any way, shape, or form
	affect GameLogic in any way; if it does, net desyncs will occur and we
	will all lose our jobs. This must remain pure-client-only, and ensure
	that nothing it does can be detected, even in read-only form, by GameLogic!

	DANGER WARNING READ ME
	DANGER WARNING READ ME
	DANGER WARNING READ ME
*/
//-------------------------------------------------------------------------------------------------
// Tiberium Project @bugfix a turret bone turns about the object's axis (up for its turn, across for its pitch),
// whatever way its own axes lie: about its own axis that is the object's at rest. C&C4's and Kane's Wrath's
// Juggernauts' pitch bones lie a third of a turn round, so pitching about their own across axis spun the gun
// head round its barrel. A bone whose axes are the object's turns as before.
//-------------------------------------------------------------------------------------------------
#if RTS_ZEROHOUR
//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature C&C4's animation extras, drawn only (they read the object, change nothing in the game):
	- DO_NOT_PLAY_WHEN_UNPOWERED: the state's animation stands still while the object is unpowered;
	- FXEvent: an effect as the animation passes a frame, at a bone (stepped over by more than two frames, only when
	  it fires when skipped);
	- SpinBone: bones turned on their own, at so many degrees a second of the game (still while it is paused). */
void W3DModelDraw::handleAnimationExtras()
{
	if (m_curState == nullptr || m_renderObject == nullptr || m_renderObject->Class_ID() != RenderObjClass::CLASSID_HLOD)
		return;
	HLodClass* hlod = (HLodClass*)m_renderObject;
	const Object* obj = getDrawable()->getObject();

	// the unpowered pause
	const Bool unpowered = obj != nullptr && testFlagBit(m_curState->m_flags, DO_NOT_PLAY_WHEN_UNPOWERED)
		&& obj->isDisabledByType(DISABLED_UNDERPOWERED);
	if (unpowered != m_pausedUnpowered)
	{
		hlod->Set_Animation_Frame_Rate_Multiplier(unpowered ? 0.0f : m_animSpeedFactor);
		m_pausedUnpowered = unpowered;
		if (TiberiumTest::isActive())
			TiberiumTest::log("anim %s unpowered: the animation %s", getDrawable()->getTemplate()->getName().str(), unpowered ? "stops" : "plays");
	}

	// the frame events
	if (!m_curState->m_fxEvents.empty())
	{
		float frame = 0.0f, mult = 1.0f;
		int numFrames = 0, mode = 0;
		const HAnimClass* anim = hlod->Peek_Animation_And_Info(frame, numFrames, mode, mult);
		if (anim != nullptr && numFrames > 0)
		{
			if (m_fxEventState != m_curState || m_fxEventAnim != anim)
			{
				m_fxEventState = m_curState;
				m_fxEventAnim = anim;
				m_fxEventFrame = -1.0f;
			}
			const Real last = m_fxEventFrame;
			const Bool wrapped = frame < last;
			const Real stepped = wrapped ? (numFrames - last) + frame : frame - last;
			for (size_t i = 0; i < m_curState->m_fxEvents.size(); ++i)
			{
				const ModelConditionInfo::FXEventInfo& ev = m_curState->m_fxEvents[i];
				const Bool crossed = wrapped ? (ev.m_frame > last || ev.m_frame <= frame) : (ev.m_frame > last && ev.m_frame <= frame);
				if (!crossed || (!ev.m_whenSkipped && last >= 0.0f && stepped > 2.0f))
					continue;
				Coord3D pos = *getDrawable()->getPosition();
				Matrix3D mtx = *getDrawable()->getTransformMatrix();
				if (ev.m_bone.isNotEmpty())
				{
					const Int bone = m_renderObject->Get_Bone_Index(ev.m_bone.str());
					if (bone > 0)
					{
						mtx = m_renderObject->Get_Bone_Transform(bone);
						const Vector3 at = mtx.Get_Translation();
						pos.set(at.X, at.Y, at.Z);
					}
				}
				FXList::doFXPos(ev.m_fx, &pos, &mtx);
				if (TiberiumTest::isActive())
					TiberiumTest::log("anim %s fxevent at frame %g (frame %g of %d, from %g) %s at %s (%.0f %.0f %.0f)", getDrawable()->getTemplate()->getName().str(),
						ev.m_frame, frame, numFrames, last, ev.m_fxName.str(), ev.m_bone.isNotEmpty() ? ev.m_bone.str() : "the object", pos.x, pos.y, pos.z);
			}
			m_fxEventFrame = frame;
		}
	}

	// the spins: the bones held in this model, let go of when the state has none for them
	if (m_spinRobj != m_renderObject)
	{
		m_spinRobj = m_renderObject;
		m_spinBones.clear();
	}
	std::vector<Int> spun;
	if (!m_curState->m_spins.empty())
	{
		Real seconds = TheFramePacer != nullptr ? TheFramePacer->getUpdateTime() : 1.0f / LOGICFRAMES_PER_SECOND;
		if (TheGameLogic != nullptr && TheGameLogic->isGamePaused())
			seconds = 0.0f;
		for (size_t i = 0; i < m_curState->m_spins.size() && i < 4; ++i)
		{
			const ModelConditionInfo::SpinInfo& spin = m_curState->m_spins[i];
			const Int bone = m_renderObject->Get_Bone_Index(spin.m_bone.str());
			if (bone <= 0)
				continue;
			m_spinAngle[i] += spin.m_degreesPerSecond * seconds * (PI / 180.0f);
			if (m_spinAngle[i] > 2.0f * PI || m_spinAngle[i] < -2.0f * PI)
				m_spinAngle[i] = fmod(m_spinAngle[i], 2.0f * PI);
			Matrix3D turn(1);
			if (spin.m_axis == 0)
				turn.Rotate_X(m_spinAngle[i]);
			else if (spin.m_axis == 1)
				turn.Rotate_Y(m_spinAngle[i]);
			else
				turn.Rotate_Z(m_spinAngle[i]);
			m_renderObject->Capture_Bone(bone);
			m_renderObject->Control_Bone(bone, turn);
			spun.push_back(bone);
			if (TiberiumTest::isActive() && std::find(m_spinBones.begin(), m_spinBones.end(), bone) == m_spinBones.end())
				TiberiumTest::log("anim %s spins %s on %c at %g a second", getDrawable()->getTemplate()->getName().str(), spin.m_bone.str(), "XYZ"[spin.m_axis], spin.m_degreesPerSecond);
		}
	}
	for (size_t i = 0; i < m_spinBones.size(); ++i)
	{
		if (std::find(spun.begin(), spun.end(), m_spinBones[i]) == spun.end())
			m_renderObject->Release_Bone(m_spinBones[i]);
	}
	m_spinBones.swap(spun);
}
#endif

//-------------------------------------------------------------------------------------------------
static Matrix3D turretBoneRotation( const HTreeClass *tree, Int bone, const Vector3 &objectAxis, Real angle )
{
	Vector3 axis = objectAxis;
	if( tree != nullptr && bone > 0 && bone < tree->Num_Pivots() )
	{
		// the bone's rest pose in the object: its parents' rest poses, the root's first
		Matrix3D rest( 1 );
		for( Int b = bone, guard = 0; b > 0 && guard < 64; b = tree->Get_Parent_Index( b ), ++guard )
		{
			Matrix3D up;
			Matrix3D::Multiply( tree->Get_Base_Transform( b ), rest, &up );
			rest = up;
		}
		Vector3 local;
		Matrix3D::Inverse_Rotate_Vector( rest, objectAxis, &local );
		if( local.Length2() > 0.0001f )
		{
			local.Normalize();
			axis = local;
		}
	}
	Matrix3D out( 1 );
	out.Set( axis, angle );
	return out;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature the angles to draw the turrets at: given the logic's, between each turret's angle at the
	logic frame before the last and at the last, by how far the frame being drawn reaches into the logic frame, as the
	drawable itself is drawn (Drawable::interpolateDrawnTransform): the turret turns at every drawn frame, up to one
	logic frame behind the logic. A turn of more than a quarter circle in a frame is a jump (a reset), not a turn. */
//-------------------------------------------------------------------------------------------------
void W3DModelDraw::interpolateDrawnTurrets(Real* angle, Real* pitch)
{
	if (TheFramePacer == nullptr || !TheFramePacer->isInterpolatingDrawables() || TheGameLogic == nullptr)
		return;

	// (the most logic frames between two draws that are still bridged, as for the drawable)
	const UnsignedInt MAX_FRAMES_BRIDGED = 8;
	const Real MAX_TURN = PI * 0.5f;
	const UnsignedInt logicFrame = TheGameLogic->getFrame();
	if (m_turretDrawnLogicFrame != logicFrame)
	{
		const UnsignedInt frames = logicFrame - m_turretDrawnLogicFrame;
		for (Int turret = 0; turret < MAX_TURRETS; ++turret)
		{
			if (m_turretDrawnLogicFrame == TURRET_NOT_DRAWN_YET || frames > MAX_FRAMES_BRIDGED)
			{
				m_turretDrawnFromAngle[turret] = angle[turret];
				m_turretDrawnFromPitch[turret] = pitch[turret];
			}
			else if (frames == 1)
			{
				m_turretDrawnFromAngle[turret] = m_turretDrawnToAngle[turret];
				m_turretDrawnFromPitch[turret] = m_turretDrawnToPitch[turret];
			}
			else
			{
				// drawn more slowly than the logic runs: one logic frame back, on the way from where it was last drawn
				const Real share = (Real)(frames - 1) / (Real)frames;
				m_turretDrawnFromAngle[turret] = m_turretDrawnToAngle[turret] + normalizeAngle(angle[turret] - m_turretDrawnToAngle[turret]) * share;
				m_turretDrawnFromPitch[turret] = m_turretDrawnToPitch[turret] + (pitch[turret] - m_turretDrawnToPitch[turret]) * share;
			}
			m_turretDrawnToAngle[turret] = angle[turret];
			m_turretDrawnToPitch[turret] = pitch[turret];
		}
		m_turretDrawnLogicFrame = logicFrame;
	}

	const Real t = TheFramePacer->getLogicFramePhase();
	if (t >= 1.0f)
		return;
	for (Int turret = 0; turret < MAX_TURRETS; ++turret)
	{
		const Real turn = normalizeAngle(m_turretDrawnToAngle[turret] - m_turretDrawnFromAngle[turret]);
		if (fabs(turn) > MAX_TURN)
		{
			m_turretDrawnFromAngle[turret] = m_turretDrawnToAngle[turret];
			m_turretDrawnFromPitch[turret] = m_turretDrawnToPitch[turret];
			continue;
		}
		angle[turret] = m_turretDrawnFromAngle[turret] + turn * t;
		pitch[turret] = m_turretDrawnFromPitch[turret] + (m_turretDrawnToPitch[turret] - m_turretDrawnFromPitch[turret]) * t;
	}
}

void W3DModelDraw::handleClientTurretPositioning()
{
	if (!m_curState || !(m_curState->m_validStuff & ModelConditionInfo::TURRETS_VALID))
		return;

	// Tiberium Project @feature each turret's angle and pitch as drawn: the logic's, or between its last two logic
	// frames' (interpolateDrawnTurrets)
	Real turretRot[MAX_TURRETS];
	Real turretTilt[MAX_TURRETS];
	{
		const Object *obj = getDrawable()->getObject();
		const AIUpdateInterface* ai = obj ? obj->getAIUpdateInterface() : nullptr;
		for (int s = 0; s < MAX_TURRETS; ++s)
		{
			turretRot[s] = 0.0f;
			turretTilt[s] = 0.0f;
			if (ai && (m_curState->m_turrets[s].m_turretAngleBone || m_curState->m_turrets[s].m_turretPitchBone))
				ai->getTurretRotAndPitch((WhichTurretType)s, &turretRot[s], &turretTilt[s]);
		}
		interpolateDrawnTurrets(turretRot, turretTilt);
		if (m_curState->m_turrets[TURRET_MAIN].m_turretAngleBone != 0)
			TiberiumTest::noteDrawnTurret(getDrawable(), turretRot[TURRET_MAIN]);	// (the test's trace)
	}

	// Tiberium Project @feature a turret on a turret (C&C4's hierarchical turrets): its bone hangs under
	// the other turret's bone, so it already turns with that one; it is turned by the difference, so it
	// points where its own (object-relative) angle says. Each turret's angle as drawn, first.
	Real drawnAngle[MAX_TURRETS];
	for (int s = 0; s < MAX_TURRETS; ++s)
	{
		drawnAngle[s] = 0.0f;
		const Object *obj = getDrawable()->getObject();
		const AIUpdateInterface* ai = obj ? obj->getAIUpdateInterface() : nullptr;
		if (ai && m_curState->m_turrets[s].m_turretAngleBone != 0)
		{
			drawnAngle[s] = turretRot[s] + m_curState->m_turrets[s].m_turretArtAngle;
		}
	}
	const HTreeClass *tree = m_renderObject ? m_renderObject->Get_HTree() : nullptr;

	for (int tslot = 0; tslot < MAX_TURRETS; ++tslot)
	{
		const ModelConditionInfo::TurretInfo& tur = m_curState->m_turrets[tslot];
		Real turretAngle = 0;
		Real turretPitch = 0;
		if (tur.m_turretAngleBone || tur.m_turretPitchBone)
		{
			// (Tiberium Project: as read and drawn between logic frames above)
			turretAngle = turretRot[tslot];
			turretPitch = turretTilt[tslot];

			// do turret, if any
			if (tur.m_turretAngleBone != 0)
			{
				if (m_curState)
					turretAngle += tur.m_turretArtAngle;
				// Tiberium Project: less the turret it hangs under, if any (the nearest up its bone's parents)
				if (tree != nullptr && tur.m_turretAngleBone < tree->Num_Pivots())
				{
					Int parentSlot = -1;
					for (Int bone = tree->Get_Parent_Index(tur.m_turretAngleBone), guard = 0; bone > 0 && parentSlot < 0 && guard < 64; bone = tree->Get_Parent_Index(bone), ++guard)
					{
						for (Int s = 0; s < MAX_TURRETS; ++s)
						{
							if (s != tslot && m_curState->m_turrets[s].m_turretAngleBone == bone)
							{
								parentSlot = s;
								break;
							}
						}
					}
					if (parentSlot >= 0)
						turretAngle -= drawnAngle[parentSlot];
				}
				// (about the object's up axis, however the bone lies: Tiberium Project)
				const Matrix3D turretXfrm = turretBoneRotation( tree, tur.m_turretAngleBone, Vector3( 0.0f, 0.0f, 1.0f ), turretAngle );
				if (m_renderObject)
				{
					m_renderObject->Capture_Bone( tur.m_turretAngleBone );
					m_renderObject->Control_Bone( tur.m_turretAngleBone, turretXfrm );
					if (tur.m_twinAngleBone != 0)	// Tiberium Project
					{
						m_renderObject->Capture_Bone( tur.m_twinAngleBone );
						m_renderObject->Control_Bone( tur.m_twinAngleBone, turretBoneRotation( tree, tur.m_twinAngleBone, Vector3( 0.0f, 0.0f, 1.0f ), turretAngle ) );
					}
					// Tiberium Project: the more bones it turns alike
					for (std::vector<ModelConditionInfo::ExtraTwinBone>::const_iterator et = m_curState->m_extraTwinBones.begin(); et != m_curState->m_extraTwinBones.end(); ++et)
					{
						if (et->m_turret != tslot || et->m_pitch || et->m_bone == 0)
							continue;
						m_renderObject->Capture_Bone( et->m_bone );
						m_renderObject->Control_Bone( et->m_bone, turretBoneRotation( tree, et->m_bone, Vector3( 0.0f, 0.0f, 1.0f ), turretAngle ) );
					}
				}
			}

			// do turret pitch, if any
			if (tur.m_turretPitchBone != 0)
			{
				if (m_curState)
					turretPitch += tur.m_turretArtPitch;
				// (about the object's across axis, however the bone lies: Tiberium Project)
				const Matrix3D turretPitchXfrm = turretBoneRotation( tree, tur.m_turretPitchBone, Vector3( 0.0f, 1.0f, 0.0f ), -turretPitch );
				if (m_renderObject)
				{
					m_renderObject->Capture_Bone( tur.m_turretPitchBone );
					m_renderObject->Control_Bone( tur.m_turretPitchBone, turretPitchXfrm );
					if (tur.m_twinPitchBone != 0)	// Tiberium Project
					{
						m_renderObject->Capture_Bone( tur.m_twinPitchBone );
						m_renderObject->Control_Bone( tur.m_twinPitchBone, turretBoneRotation( tree, tur.m_twinPitchBone, Vector3( 0.0f, 1.0f, 0.0f ), -turretPitch ) );
					}
					// Tiberium Project: the more bones it pitches alike
					for (std::vector<ModelConditionInfo::ExtraTwinBone>::const_iterator et = m_curState->m_extraTwinBones.begin(); et != m_curState->m_extraTwinBones.end(); ++et)
					{
						if (et->m_turret != tslot || !et->m_pitch || et->m_bone == 0)
							continue;
						m_renderObject->Capture_Bone( et->m_bone );
						m_renderObject->Control_Bone( et->m_bone, turretBoneRotation( tree, et->m_bone, Vector3( 0.0f, 1.0f, 0.0f ), -turretPitch ) );
					}
				}
			}
		}
	}
}


//void W3DModelDraw::handleClientFlagPositioning()
//{
//	const ModelConditionInfo::TurretInfo& tur = m_curState->m_turrets[tslot];
//	Real turretAngle = TheGlobalData->m_downwindAngle;
//	if (tur.m_flagAngleBone )
//	{
//		Matrix3D turretXfrm(1);
//		turretXfrm.Rotate_Z(turretAngle);
//		if (m_renderObject)
//		{
//			m_renderObject->Capture_Bone( tur.m_turretAngleBone );
//			m_renderObject->Control_Bone( tur.m_turretAngleBone, turretXfrm );
//		}
//	}
//}

//-------------------------------------------------------------------------------------------------
/*
	Note that, strictly speaking this code is WRONG, since it assumes it will get called every frame,
	but in fact, will only get called every frame that it is visible. In practice, this isn't a big problem,
	but...

	@todo fix me someday (srj)
*/
void W3DModelDraw::handleClientRecoil()
{
	if (!m_curState || !(m_curState->m_validStuff & ModelConditionInfo::BARRELS_VALID))
	{
		return;
	}

	const W3DModelDrawModuleData* d = getW3DModelDrawModuleData();

	// do recoil, if any
	// (Tiberium Project: with the bones of the weapon the slot holds, WeaponBones)
	const Object* logicObject = getDrawable()->getObject();
	for (int wslot = 0; wslot < WEAPONSLOT_COUNT; ++wslot)
	{
		Bool hasRecoilOrFlash = false;
		const ModelConditionInfo::WeaponBarrelInfoVec& barrels = m_curState->getBarrelsFor(wslot, logicObject, &hasRecoilOrFlash);
		if (!hasRecoilOrFlash)
			continue;

		WeaponRecoilInfoVec& recoils = m_weaponRecoilInfoVec[wslot];
		Int count = barrels.size();
		Int recoilCount = recoils.size();
		DEBUG_ASSERTCRASH(count == recoilCount, ("Barrel count != recoil count!"));
		count = (count>recoilCount)?recoilCount:count;
		for (Int i = 0; i < count; ++i)
		{
			if (barrels[i].m_muzzleFlashBone != 0)
			{
				Bool hidden = recoils[i].m_state != WeaponRecoilInfo::RECOIL_START;
				//DEBUG_LOG(("adjust muzzleflash %08lx for Draw %08lx state %s to %d at frame %d",subObjToHide,this,m_curState->m_description.str(),hidden?1:0,TheGameLogic->getFrame()));
				barrels[i].setMuzzleFlashHidden(m_renderObject, hidden);
			}

			const Real TINY_RECOIL = 0.01f;
			if (barrels[i].m_recoilBone != 0)
			{
				switch (recoils[i].m_state )
				{
					case WeaponRecoilInfo::IDLE:
						// nothing
						break;

					case WeaponRecoilInfo::RECOIL_START:
					case WeaponRecoilInfo::RECOIL:
						recoils[i].m_shift += recoils[i].m_recoilRate;
						recoils[i].m_recoilRate *= d->m_recoilDamping;			// recoil decelerates
						if (recoils[i].m_shift >= d->m_maxRecoil)
						{
							recoils[i].m_shift = d->m_maxRecoil;
							recoils[i].m_state = WeaponRecoilInfo::SETTLE;
						}
						else if (fabs(recoils[i].m_recoilRate) < TINY_RECOIL)
						{
							recoils[i].m_state = WeaponRecoilInfo::SETTLE;
						}
						break;

					case WeaponRecoilInfo::SETTLE:
						recoils[i].m_shift -= d->m_recoilSettle;
						if (recoils[i].m_shift <= 0.0f)
						{
							recoils[i].m_shift = 0.0f;
							recoils[i].m_state = WeaponRecoilInfo::IDLE;
						}
						break;
				}

				Matrix3D gunXfrm;
				gunXfrm.Make_Identity();
				gunXfrm.Translate_X( -recoils[i].m_shift );
				//DEBUG_ASSERTLOG(recoils[i].m_shift==0.0f,("adjust bone %d by %f",recoils[i].m_recoilBone,recoils[i].m_shift));

				if (m_renderObject)
				{
					m_renderObject->Capture_Bone( barrels[i].m_recoilBone );
					m_renderObject->Control_Bone( barrels[i].m_recoilBone, gunXfrm );
				}
			}
			else
			{
				recoils[i].m_state = WeaponRecoilInfo::IDLE;
				//DEBUG_LOG(("reset Draw %08lx state %08lx",this,m_curState));
			}
		}
	}
}

//-------------------------------------------------------------------------------------------------
/*
	DANGER WARNING READ ME
	DANGER WARNING READ ME
	DANGER WARNING READ ME

	This function must not EVER do ANYTHING which can in any way, shape, or form
	affect GameLogic in any way; if it does, net desyncs will occur and we
	will all lose our jobs. This must remain pure-client-only, and ensure
	that nothing it does can be detected, even in read-only form, by GameLogic!

	DANGER WARNING READ ME
	DANGER WARNING READ ME
	DANGER WARNING READ ME
*/
void W3DModelDraw::recalcBonesForClientParticleSystems()
{
	if (m_needRecalcBoneParticleSystems)
	{
		const Drawable* drawable = getDrawable();
		if (drawable != nullptr )
		{

			if( m_curState != nullptr && drawable->testDrawableStatus( DRAWABLE_STATUS_NO_STATE_PARTICLES ) == FALSE )
			{
				for (std::vector<ParticleSysBoneInfo>::const_iterator it = m_curState->m_particleSysBones.begin(); it != m_curState->m_particleSysBones.end(); ++it)
				{
					ParticleSystem *sys = TheParticleSystemManager->createParticleSystem(it->particleSystemTemplate);
					if (sys != nullptr)
					{
						Coord3D pos;
						pos.zero();
						Real rotation = 0.0f;

						Int boneIndex = m_renderObject ? m_renderObject->Get_Bone_Index(it->boneName.str()) : 0;
						if (boneIndex != 0)
						{
							// ugh... kill the mtx so we get it in modelspace, not world space
							Matrix3D originalTransform = m_renderObject->Get_Transform();	// save the transform
							Matrix3D tmp(true);
							tmp.Scale(getDrawable()->getScale());
							m_renderObject->Set_Transform(tmp);					// set to identity transform

							const Matrix3D& boneTransform = m_renderObject->Get_Bone_Transform(boneIndex);
							Vector3 vpos = boneTransform.Get_Translation();
							rotation = boneTransform.Get_Z_Rotation();

							m_renderObject->Set_Transform(originalTransform);					// restore it

							pos.x = vpos.X;
							pos.y = vpos.Y;
							pos.z = vpos.Z;
						}

						// got the bone position...
						sys->setPosition(&pos);

						// and the direction, so that the system is oriented like the bone is
						sys->rotateLocalTransformZ(rotation);

						// Attach it to the object...
						sys->attachToDrawable(drawable);

						// important: mark it as do-not-save, since we'll just re-create it when we reload.
						sys->setSaveable(FALSE);

						if (drawable->isDrawableEffectivelyHidden() || m_fullyObscuredByShroud)
						{
							sys->stop(); // don't start the systems for drawables that are hidden.
						}

						// store the particle system id so we can kill it later.

						ParticleSysTrackerType tracker;
						tracker.id = sys->getSystemID();
						tracker.boneIndex = boneIndex;

						m_particleSystemIDs.push_back( tracker );
					}
				}
			}
		}
		m_needRecalcBoneParticleSystems = false;
	}
}



//-------------------------------------------------------------------------------------------------
/*
	DANGER WARNING READ ME
	DANGER WARNING READ ME
	DANGER WARNING READ ME

	This function must not EVER do ANYTHING which can in any way, shape, or form
	affect GameLogic in any way; if it does, net desyncs will occur and we
	will all lose our jobs. This must remain pure-client-only, and ensure
	that nothing it does can be detected, even in read-only form, by GameLogic!

	DANGER WARNING READ ME
	DANGER WARNING READ ME
	DANGER WARNING READ ME
*/
Bool W3DModelDraw::updateBonesForClientParticleSystems()
{
	const Drawable* drawable = getDrawable();
	if (drawable != nullptr && m_curState != nullptr && m_renderObject != nullptr )
	{
		for (std::vector<ParticleSysTrackerType>::const_iterator it = m_particleSystemIDs.begin(); it != m_particleSystemIDs.end(); ++it)
		{
			ParticleSystem *sys = TheParticleSystemManager->findParticleSystem((*it).id);
			Int boneIndex = (*it).boneIndex;
			if ( (sys != nullptr) && (boneIndex != 0)  )
			{
    		const Matrix3D& boneTransform = m_renderObject->Get_Bone_Transform(boneIndex);// just a little worried about state changes

        Vector3 vpos = boneTransform.Get_Translation();

        Coord3D pos;
				pos.x = vpos.X;
				pos.y = vpos.Y;
				pos.z = vpos.Z;

				sys->setPosition(&pos);

        Real orientation = boneTransform.Get_Z_Rotation();
				sys->rotateLocalTransformZ(orientation);

        sys->setLocalTransform(&boneTransform);
        sys->setSkipParentXfrm(true);

			}
		}

	}

	return TRUE;

}




//-------------------------------------------------------------------------------------------------
void W3DModelDraw::setTerrainDecal(TerrainDecalType type)
{
	if (m_terrainDecal)
		m_terrainDecal->release();

	m_terrainDecal = nullptr;

	if (type == TERRAIN_DECAL_NONE || type >= TERRAIN_DECAL_MAX)
		//turning off decals on this object. (or bad value.)
		return;

	const ThingTemplate *tmplate=getDrawable()->getTemplate();

	//create a new terrain decal
	Shadow::ShadowTypeInfo decalInfo;
	decalInfo.allowUpdates = FALSE;	//shadow image will never update
	decalInfo.allowWorldAlign = TRUE;	//shadow image will wrap around world objects
	decalInfo.m_type = SHADOW_ALPHA_DECAL;

	//decalInfo.m_type = SHADOW_ADDITIVE_DECAL;//temporary kluge to test graphics

	if (type == TERRAIN_DECAL_SHADOW_TEXTURE)
		strlcpy(decalInfo.m_ShadowName, tmplate->getShadowTextureName().str(), ARRAY_SIZE(decalInfo.m_ShadowName));
	else
		strlcpy(decalInfo.m_ShadowName, TerrainDecalTextureName[type], ARRAY_SIZE(decalInfo.m_ShadowName));
	decalInfo.m_sizeX = tmplate->getShadowSizeX();
	decalInfo.m_sizeY = tmplate->getShadowSizeY();
	decalInfo.m_offsetX = tmplate->getShadowOffsetX();
	decalInfo.m_offsetY = tmplate->getShadowOffsetY();
	if (TheProjectedShadowManager)
		m_terrainDecal = TheProjectedShadowManager->addDecal(m_renderObject,&decalInfo);
	if (m_terrainDecal)
	{	m_terrainDecal->enableShadowInvisible(m_fullyObscuredByShroud);
		m_terrainDecal->enableShadowRender(m_shadowEnabled);
	}
}

#if RTS_ZEROHOUR
W3DModelDraw* W3DModelDraw::s_firstDecalDraw = nullptr;

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (10.22) the current state's decal (C&C4's ShadowInfo in a model condition): made as the
	state with one is set, following the render object, released as the state changes or the render object goes */
//-------------------------------------------------------------------------------------------------
void W3DModelDraw::updateConditionDecal()
{
	const ModelConditionInfo* state = m_curState;
	const Bool has = state != nullptr && state->m_decal.m_texture.isNotEmpty() && m_renderObject != nullptr && TheProjectedShadowManager != nullptr;
	if (m_conditionDecal != nullptr && (!has || m_conditionDecalOf != state))
		releaseConditionDecal();
	if (!has || m_conditionDecal != nullptr)
		return;
	const ModelConditionInfo::DecalInfo& d = state->m_decal;
	Shadow::ShadowTypeInfo info;
	info.allowUpdates = FALSE;
	info.allowWorldAlign = TRUE;
	info.m_type = d.m_additive ? SHADOW_ADDITIVE_DECAL : SHADOW_ALPHA_DECAL;
	strlcpy(info.m_ShadowName, d.m_texture.str(), ARRAY_SIZE(info.m_ShadowName));
	info.m_sizeX = d.m_sizeX;
	info.m_sizeY = d.m_sizeY;
	m_conditionDecal = TheProjectedShadowManager->addDecal(m_renderObject, &info);
	if (m_conditionDecal == nullptr)
		return;
	m_conditionDecalOf = state;
	m_conditionDecal->enableShadowInvisible(m_fullyObscuredByShroud);
	m_conditionDecal->setDrawnBeyondObject(TRUE);
	refreshConditionDecal();
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (10.22) the state's decal released */
//-------------------------------------------------------------------------------------------------
void W3DModelDraw::releaseConditionDecal()
{
	if (m_conditionDecal == nullptr)
		return;
	m_conditionDecal->release();
	m_conditionDecal = nullptr;
	m_conditionDecalOf = nullptr;
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (10.22) the state's decal drawn while its object is (not hidden, contained or stealthed
	from us; not dying); a unit's or structure's as Options.ini's GroundRings says (all, the selected ones', none), a
	marker's that no one selects (a power's target) always; the SELECTED ones while the object is selected, C&C4's
	BUILD_PLACEMENT_CURSOR ones only on the model being placed, its LocalPlayerOnly ones only under our own objects,
	none higher above the ground than its MaxHeight; in the owner's colour when it says so (an additive decal's
	brightness its opacity, an alpha decal's alpha) */
//-------------------------------------------------------------------------------------------------
void W3DModelDraw::refreshConditionDecal()
{
	const ModelConditionInfo::DecalInfo& d = m_conditionDecalOf->m_decal;
	const Drawable* draw = getDrawable();
	const Object* obj = draw->getObject();
	Bool shown = m_renderObject != nullptr && !m_renderObject->Is_Hidden();
	if (shown && (obj == nullptr || obj->isKindOf(KINDOF_SELECTABLE)))
	{
		const Int rings = TiberiumSettings::getGroundRings();
		shown = rings == TiberiumSettings::RINGS_ALL || (rings == TiberiumSettings::RINGS_SELECTED && (obj == nullptr || draw->isSelected()));
	}
	if (shown && d.m_selectedOnly)
		shown = draw->isSelected();
	if (shown && d.m_placementOnly)
		shown = obj == nullptr;
	if (shown && obj != nullptr)
		shown = !obj->isEffectivelyDead();
	if (shown && d.m_localPlayerOnly && obj != nullptr)
		shown = ThePlayerList != nullptr && obj->getControllingPlayer() == ThePlayerList->getLocalPlayer();
	if (shown && d.m_maxHeight > 0.0f && TheTerrainLogic != nullptr)
	{
		const Coord3D* pos = draw->getPosition();
		shown = pos->z - TheTerrainLogic->getGroundHeight(pos->x, pos->y) <= d.m_maxHeight;
	}
	m_conditionDecal->enableShadowRender(shown);
	if (!shown)
		return;
	Color c = GameMakeColor(255, 255, 255, 255);
	if (d.m_houseColor)
	{
		if (obj != nullptr)
			c = obj->getIndicatorColor();
		else if (ThePlayerList != nullptr && ThePlayerList->getLocalPlayer() != nullptr)
			c = ThePlayerList->getLocalPlayer()->getPlayerColor();
	}
	UnsignedByte r, g, b, a;
	GameGetColorComponents(c, &r, &g, &b, &a);
	const Real o = d.m_opacity < 0.0f ? 0.0f : (d.m_opacity > 1.0f ? 1.0f : d.m_opacity);
	if (d.m_additive)
		m_conditionDecal->setDiffuseDirect(0xFF000000u | ((UnsignedInt)(r * o) << 16) | ((UnsignedInt)(g * o) << 8) | (UnsignedInt)(b * o));
	else
		m_conditionDecal->setDiffuseDirect(((UnsignedInt)(255.0f * o) << 24) | ((UnsignedInt)r << 16) | ((UnsignedInt)g << 8) | (UnsignedInt)b);
}

//-------------------------------------------------------------------------------------------------
/** Tiberium Project @feature (10.22) each frame (the view's update): every draw with decals in the state its drawable
	is in, its decal shown or not, its object drawn or not (a large ring reaches the screen from a unit off it, selected
	or let go there: the drawable takes its new state, its SELECTED, only as it is next drawn or moved) */
//-------------------------------------------------------------------------------------------------
void W3DModelDraw::refreshConditionDecals()
{
	for (W3DModelDraw* draw = s_firstDecalDraw; draw != nullptr; draw = draw->m_nextDecalDraw)
	{
		draw->getDrawable()->getDrawModules();	// (a state it has yet to take, taken)
		if (draw->m_conditionDecal != nullptr)
			draw->refreshConditionDecal();
	}
}
#endif

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::setTerrainDecalSize(Real x, Real y)
{
	if (m_terrainDecal)
	{
		m_terrainDecal->setSize(x,y);
	}
}
//-------------------------------------------------------------------------------------------------
void W3DModelDraw::setTerrainDecalOpacity(Real o)
{
	if (m_terrainDecal)
	{
		m_terrainDecal->setOpacity((Int)(255.0f * o));
	}
}


//-------------------------------------------------------------------------------------------------
void W3DModelDraw::nukeCurrentRender(Matrix3D* xform)
{
	// this needs to be "dirtied" so that the new pausing of the animation will be triggered.
	m_pauseAnimation = false;

	// changing geometry, so we need to remove shadow if present
	if (m_shadow)
		m_shadow->release();
	m_shadow = nullptr;

	if(m_terrainDecal)
		m_terrainDecal->release();
	m_terrainDecal = nullptr;

#if RTS_ZEROHOUR
	releaseConditionDecal();	// Tiberium Project @feature (10.22) it goes with the render object: made again for the next
#endif

	// remove existing render object from the scene
	if (m_renderObject)
	{
		// save the transform for the new model
		if (xform)
			*xform = m_renderObject->Get_Transform();
		if (W3DDisplay::m_3DScene != nullptr)
			W3DDisplay::m_3DScene->Remove_Render_Object(m_renderObject);
		releaseDistortionMeshes();	// Tiberium Project @feature (held by the render object)
#ifdef RTS_RENDERER_D3D9
		if (m_treadScrollRobj != nullptr)
			Sage2MaterialClass::Clear_Bone_Scroll(m_treadScrollRobj);	// Tiberium Project
#endif
		m_treadScrollRobj = nullptr;
		REF_PTR_RELEASE(m_renderObject);
		m_renderObject = nullptr;
	}
	else
	{
		if (xform)
		{
			*xform = *getDrawable()->getTransformMatrix();
		}
	}
}

//-------------------------------------------------------------------------------------------------
#if defined(RTS_DEBUG)	//art wants to see buildings without flags as a test.
void W3DModelDraw::hideGarrisonFlags(Bool hide)
{
	if (!m_renderObject)
		return;

	Int objIndex;
	RenderObjClass* subObj;

	if ((subObj = m_renderObject->Get_Sub_Object_By_Name("POLE", &objIndex)) != nullptr)
	{
		subObj->Set_Hidden(hide);

		const HTreeClass *htree = m_renderObject->Get_HTree();
		if (htree)
		{
			//get the bone of this subobject so we can hide all other child objects that use this bone
			//as a parent.
			Int boneIdx = m_renderObject->Get_Sub_Object_Bone_Index(0, objIndex);
			doHideShowBoneSubObjs(hide, m_renderObject->Get_Num_Sub_Objects(), boneIdx, m_renderObject, htree);
		}
		subObj->Release_Ref();
	}
}
#endif

//-------------------------------------------------------------------------------------------------
/** Hides all subobjects which are headlights.  Used to disable lights on models during the day.*/
void W3DModelDraw::hideAllHeadlights(Bool hide)
{
	if (m_renderObject)
	{
		for (Int subObj = 0; subObj < m_renderObject->Get_Num_Sub_Objects(); subObj++)
		{
			RenderObjClass* test = m_renderObject->Get_Sub_Object(subObj);
			if (strstr(test->Get_Name(),"HEADLIGHT"))
			{
				test->Set_Hidden(hide);
			}
			test->Release_Ref();
		}
	}
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::hideAllMuzzleFlashes(const ModelConditionInfo* state, RenderObjClass* renderObject)
{
	if (!state || !renderObject)
		return;

	if (!(state->m_validStuff & ModelConditionInfo::BARRELS_VALID))
	{
		return;
	}

	for (int wslot = 0; wslot < WEAPONSLOT_COUNT; ++wslot)
	{
		if (!state->m_hasRecoilBonesOrMuzzleFlashes[wslot])
			continue;

		const ModelConditionInfo::WeaponBarrelInfoVec& barrels = state->m_weaponBarrelInfoVec[wslot];
		for (ModelConditionInfo::WeaponBarrelInfoVec::const_iterator it = barrels.begin(); it != barrels.end(); ++it)
		{
			if (it->m_muzzleFlashBone != 0)
			{
				it->setMuzzleFlashHidden(renderObject, true);
			}
		}
	}

	// Tiberium Project: each weapon's own muzzle flashes too (WeaponBones)
	for (std::vector<ModelConditionInfo::WeaponBoneSet>::const_iterator set = state->m_weaponBoneSets.begin(); set != state->m_weaponBoneSets.end(); ++set)
	{
		if (!set->m_hasRecoilBonesOrMuzzleFlashes)
			continue;
		for (ModelConditionInfo::WeaponBarrelInfoVec::const_iterator it = set->m_barrels.begin(); it != set->m_barrels.end(); ++it)
		{
			if (it->m_muzzleFlashBone != 0)
				it->setMuzzleFlashHidden(renderObject, true);
		}
	}
}

//-------------------------------------------------------------------------------------------------
static Bool turretNamesDiffer(const ModelConditionInfo* a, const ModelConditionInfo* b)
{
	if (!(a->m_validStuff & ModelConditionInfo::TURRETS_VALID) || !(b->m_validStuff & ModelConditionInfo::TURRETS_VALID))
	{
		return true;
	}
	for (int i = 0; i < MAX_TURRETS; ++i)
		if (a->m_turrets[i].m_turretAngleNameKey != b->m_turrets[i].m_turretAngleNameKey ||
				a->m_turrets[i].m_turretPitchNameKey != b->m_turrets[i].m_turretPitchNameKey ||
				a->m_turrets[i].m_twinAngleNameKey != b->m_turrets[i].m_twinAngleNameKey ||
				a->m_turrets[i].m_twinPitchNameKey != b->m_turrets[i].m_twinPitchNameKey)
			return true;

	// Tiberium Project: the more bones the turrets turn alike
	if (a->m_extraTwinBones.size() != b->m_extraTwinBones.size())
		return true;
	for (size_t k = 0; k < a->m_extraTwinBones.size(); ++k)
	{
		if (a->m_extraTwinBones[k].m_turret != b->m_extraTwinBones[k].m_turret ||
				a->m_extraTwinBones[k].m_pitch != b->m_extraTwinBones[k].m_pitch ||
				a->m_extraTwinBones[k].m_nameKey != b->m_extraTwinBones[k].m_nameKey)
			return true;
	}

	return false;
}

//-------------------------------------------------------------------------------------------------
/** Change the model for this drawable. If color is non-zero, it will also apply team color to the
	model */
//-------------------------------------------------------------------------------------------------
void W3DModelDraw::setModelState(const ModelConditionInfo* newState)
{
	DEBUG_ASSERTCRASH(newState, ("invalid state in W3DModelDraw::setModelState"));

#ifdef DEBUG_OBJECT_ID_EXISTS
	if (getDrawable() && getDrawable()->getObject() && getDrawable()->getObject()->getID() == TheObjectIDToDebug)
	{
		DEBUG_LOG(("REQUEST switching to state %s for obj %s %d",newState->m_description.str(),getDrawable()->getObject()->getTemplate()->getName().str(),getDrawable()->getObject()->getID()));
	}
#endif
	const ModelConditionInfo* nextState = nullptr;
	if (m_curState != nullptr && newState != nullptr)
	{
		// if the requested state is the current state (and nothing is pending),
		// or if the requested state is pending, just punt.
		//
		// note that if the requested state matches the current state AND
		// we also have a pending state, then we nuke both of 'em. This sounds
		// weird, but is deliberate: nextState and newState will always be "real" states (or null),
		// leaving us these possibilities:
		//
		// -- curState is a transition state
		//		--in this case, new state should take precedence (unless there's a wait-to-finish marking,
		//		which would be handled by the else clause)
		//
		// -- curState is a real state, nextState is a real state with a wait-to-finish clause
		//		-- if curState == newState, presume that we should restart curState, thus punting thepending nextState
		//		-- if curState != newState, presume we should switch to it, thus punting curState and nextState
		//
		// -- curState is a real state, nextState is a real state without a wait-to-finish clause
		//		-- should be impossible!

		if ((m_curState == newState && m_nextState == nullptr) ||
				(m_curState != nullptr && m_nextState == newState))
		{
#ifdef DEBUG_OBJECT_ID_EXISTS
			if (getDrawable() && getDrawable()->getObject() && getDrawable()->getObject()->getID() == TheObjectIDToDebug)
			{
				DEBUG_LOG(("IGNORE duplicate state %s for obj %s %d",newState->m_description.str(),getDrawable()->getObject()->getTemplate()->getName().str(),getDrawable()->getObject()->getID()));
			}
#endif
			// I don't think he'll be interested...
			// he's already got one, you see
			return;
		}
		// check for allow-to-finish implicit transitions
		else if (newState != m_curState &&
							newState->m_allowToFinishKey != NAMEKEY_INVALID &&
							newState->m_allowToFinishKey == m_curState->m_transitionKey &&
							m_renderObject &&
							!isAnimationComplete(m_renderObject))
		{
#ifdef DEBUG_OBJECT_ID_EXISTS
			if (getDrawable() && getDrawable()->getObject() && getDrawable()->getObject()->getID() == TheObjectIDToDebug)
			{
				DEBUG_LOG(("ALLOW_TO_FINISH state %s for obj %s %d",newState->m_description.str(),getDrawable()->getObject()->getTemplate()->getName().str(),getDrawable()->getObject()->getID()));
			}
#endif
			m_nextState = newState;
			m_nextStateAnimLoopDuration = NO_NEXT_DURATION;
			return;
		}
		// check for a normal->normal state transition
		else if (newState != m_curState &&
					m_curState->m_transitionKey != NAMEKEY_INVALID &&
					newState->m_transitionKey != NAMEKEY_INVALID)
		{
			TransitionSig sig = buildTransitionSig(m_curState->m_transitionKey, newState->m_transitionKey);
			const ModelConditionInfo* transState = findTransitionForSig(sig);
			if (transState != nullptr)
			{
#ifdef DEBUG_OBJECT_ID_EXISTS
				if (getDrawable() && getDrawable()->getObject() && getDrawable()->getObject()->getID() == TheObjectIDToDebug)
				{
					DEBUG_LOG(("using TRANSITION state %s before requested state %s for obj %s %d",transState->m_description.str(),newState->m_description.str(),getDrawable()->getObject()->getTemplate()->getName().str(),getDrawable()->getObject()->getID()));
				}
#endif
				nextState = newState;
				newState = transState;
			}
		}
	}

	// get this here, before we change anything... we'll need it to pass to adjustAnimation (srj)
	Real prevAnimFraction = getCurrentAnimFraction();

	//
	// Set up any particle effects for the new model.  Also stop the old ones, note that we
	// will never allow the placement of new ones if the status bit is set that tells us
	// we should not automatically create particle systems for the model condition states
	//
	if( getDrawable()->testDrawableStatus( DRAWABLE_STATUS_NO_STATE_PARTICLES ) == FALSE )
		m_needRecalcBoneParticleSystems = true;

	// always stop particle systems now
	stopClientParticleSystems();

	// and always hide muzzle flashes, in case modelstate and model have crossed at the same time
	hideAllMuzzleFlashes(newState, m_renderObject);

	// note that different states might use the same model; for these, don't go thru the
	// expense of creating a new render-object. (exception: if color is changing, or subobjs are changing,
	// or a few other things...)
	if (m_curState == nullptr ||
			newState->m_modelName != m_curState->m_modelName ||
			turretNamesDiffer(newState, m_curState)
			// srj sez: I'm not sure why we want to do the "hard stuff" if we have projectile bones; I think
			// it is a holdover from days gone by when bones were handled quite differently, rather than being cached.
			// but doing this hard stuff is a lot more work, and I think it's unnecessary, so let's remove this.
			//|| (newState->m_validStuff & ModelConditionInfo::HAS_PROJECTILE_BONES)
		)
	{
		Matrix3D transform;
		nukeCurrentRender(&transform);
		Drawable* draw = getDrawable();

		// create a new render object and set into drawable
		if (newState->m_modelName.isEmpty())
		{
			m_renderObject = nullptr;
		}
		else
		{
			m_renderObject = W3DDisplay::m_assetManager->Create_Render_Obj(newState->m_modelName.str(), draw->getScale(), m_hexColor);
			DEBUG_ASSERTCRASH(m_renderObject, ("*** ASSET ERROR: Model %s not found!",newState->m_modelName.str()));
		}

		//BONEPOS_LOG(("validateStuff() from within W3DModelDraw::setModelState()"));
		//BONEPOS_DUMPREAL(draw->getScale());

		newState->validateStuff(m_renderObject, draw->getScale(), getW3DModelDrawModuleData()->m_extraPublicBones);
		// ensure that any muzzle flashes from the *new* state, start out hidden...
//		hideAllMuzzleFlashes(newState, m_renderObject);//moved to above
		rebuildWeaponRecoilInfo(newState);
		doHideShowSubObjs(&newState->m_hideShowVec);

#if defined(RTS_DEBUG)	//art wants to see buildings without flags as a test.
		if (TheGlobalData->m_hideGarrisonFlags && draw->isKindOf(KINDOF_STRUCTURE))
			hideGarrisonFlags(TRUE);
#endif

		const ThingTemplate *tmplate = draw->getTemplate();

		// set up tracks, if not already set.
		if (m_renderObject &&
				TheGlobalData->m_makeTrackMarks &&
				!m_trackRenderObject &&
				TheTerrainTracksRenderObjClassSystem != nullptr &&
				!getW3DModelDrawModuleData()->m_trackFile.isEmpty())
		{
			m_trackRenderObject = TheTerrainTracksRenderObjClassSystem->bindTrack(m_renderObject, 1.0f*MAP_XY_FACTOR, getW3DModelDrawModuleData()->m_trackFile.str());
			if (draw && m_trackRenderObject)
				m_trackRenderObject->setOwnerDrawable(draw);
		}

		// set up shadows
		if (m_renderObject && TheW3DShadowManager && tmplate->getShadowType() != SHADOW_NONE)
		{
			Shadow::ShadowTypeInfo shadowInfo;
			strlcpy(shadowInfo.m_ShadowName, tmplate->getShadowTextureName().str(), ARRAY_SIZE(shadowInfo.m_ShadowName));
			DEBUG_ASSERTCRASH(shadowInfo.m_ShadowName[0] != '\0', ("this should be validated in ThingTemplate now"));
			shadowInfo.allowUpdates			= FALSE;		//shadow image will never update
			shadowInfo.allowWorldAlign	= TRUE;	//shadow image will wrap around world objects
			shadowInfo.m_type						= (ShadowType)tmplate->getShadowType();
			shadowInfo.m_sizeX					= tmplate->getShadowSizeX();
			shadowInfo.m_sizeY					= tmplate->getShadowSizeY();
			shadowInfo.m_offsetX				= tmplate->getShadowOffsetX();
			shadowInfo.m_offsetY				= tmplate->getShadowOffsetY();

			DEBUG_ASSERTCRASH(m_shadow == nullptr, ("m_shadow is not null"));
			m_shadow = TheW3DShadowManager->addShadow(m_renderObject, &shadowInfo, draw);
			if (m_shadow)
			{	m_shadow->enableShadowInvisible(m_fullyObscuredByShroud);
				m_shadow->enableShadowRender(m_shadowEnabled);
			}
		}

		if( m_renderObject )
		{
			// set collision type for render object.  Used by WW3D2 collision code.
			// @fix Accumulate pick types instead of replacing sequentially,
			// so that objects with multiple KindOf flags (e.g. SELECTABLE + FORCEATTACKABLE)
			// are pickable by any matching pick type query.
			{
				int collType = 0;
				if (tmplate->isKindOf(KINDOF_SELECTABLE))
					collType |= PICK_TYPE_SELECTABLE;
				if (tmplate->isKindOf(KINDOF_SHRUBBERY))
					collType |= PICK_TYPE_SHRUBBERY;
				if (tmplate->isKindOf(KINDOF_MINE))
					collType |= PICK_TYPE_MINES;
				if (tmplate->isKindOf(KINDOF_FORCEATTACKABLE))
					collType |= PICK_TYPE_FORCEATTACKABLE;
				if (tmplate->isKindOf(KINDOF_CLICK_THROUGH))
					collType = 0;
				m_renderObject->Set_Collision_Type( collType );
			}

			Object *obj = draw->getObject();
 			if( obj )
   		{

				// for non bridge objects we adjust some collision types
				if( obj->isKindOf( KINDOF_BRIDGE ) == FALSE &&
						obj->isKindOf( KINDOF_BRIDGE_TOWER ) == FALSE )
				{

					if( obj->isKindOf( KINDOF_STRUCTURE ) && draw->getModelConditionFlags().test( MODELCONDITION_RUBBLE ) )
					{
	 					//A dead building, -- don't allow the user to click on rubble! Treat it as a location instead.
	   				m_renderObject->Set_Collision_Type( 0 );
					}
					else if( obj->isEffectivelyDead() )
					{
 						//A dead object, -- don't allow the user to click on rubble/hulks! Treat it as a location instead.
	   				m_renderObject->Set_Collision_Type( 0 );
					}
				}
   		}

			// add render object to our scene
			if (W3DDisplay::m_3DScene != nullptr)
				W3DDisplay::m_3DScene->Add_Render_Object(m_renderObject);

			// tie in our drawable as the user data pointer in the render object
			m_renderObject->Set_User_Data(draw->getDrawableInfo());

			//We created a new render object so we need to preserve the visibility state
			//of the previous render object.
			if (draw->isDrawableEffectivelyHidden())
			{
				m_renderObject->Set_Hidden(TRUE);
				if (m_shadow)
					m_shadow->enableShadowRender(FALSE);
				m_shadowEnabled = FALSE;
			}

			//
			// set the transform for the new model to that we saved before, we do this so that the
			// model transition is smooth and will immediately appear at the same orientation and location
			// as the previous one
			//
			m_renderObject->Set_Transform(transform);
			findDistortionMeshes();	// Tiberium Project @feature distortion meshes
			onRenderObjRecreated();
		}
	}
	else
	{

		//BONEPOS_LOG(("validateStuff() from within W3DModelDraw::setModelState()"));
		//BONEPOS_DUMPREAL(getDrawable()->getScale());

		newState->validateStuff(m_renderObject, getDrawable()->getScale(), getW3DModelDrawModuleData()->m_extraPublicBones);
		rebuildWeaponRecoilInfo(newState);

		// ensure that any muzzle flashes from the *previous* state, are hidden...
//		hideAllMuzzleFlashes(m_curState, m_renderObject);// moved to above

		doHideShowSubObjs(&newState->m_hideShowVec);
	}
	hideAllHeadlights(m_hideHeadlights);

	const ModelConditionInfo* prevState = m_curState;	// save, to pass to adjustAnimation (could be null)
	m_curState = newState;
	m_nextState = nextState;
	m_nextStateAnimLoopDuration = NO_NEXT_DURATION;
	adjustAnimation(prevState, prevAnimFraction);
#if RTS_ZEROHOUR
	updateConditionDecal();	// Tiberium Project @feature (10.22)
#endif
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::replaceModelConditionState(const ModelConditionFlags& c)
{
	m_hideHeadlights = c.test(MODELCONDITION_NIGHT) ? false : true;

	const ModelConditionInfo* info = findBestInfo(c);
	if (info)
		setModelState(info);

	hideAllHeadlights(m_hideHeadlights);
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::setSelectable(Bool selectable)
{
	// set collision type for render object.  Used by WW3D2 collision code.
	if( m_renderObject )
	{
		int current = m_renderObject->Get_Collision_Type();
		if (selectable) {
			current |= PICK_TYPE_SELECTABLE;
		} else {
			current &= ~PICK_TYPE_SELECTABLE;
		}
		m_renderObject->Set_Collision_Type(current);
	}
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::replaceIndicatorColor(Color color)
{
	if (!getW3DModelDrawModuleData()->m_okToChangeModelColor)
		return;

	if (getRenderObject())
	{
		Int newColor = (color == 0) ? 0 : (color | 0xFF000000);
		if (newColor != m_hexColor)
		{
			m_hexColor = newColor;

			// set these to nullptr to force a regen of everything in setModelState.
			const ModelConditionInfo* tmp = m_curState;
			m_curState = nullptr;
			m_nextState = nullptr;
			m_nextStateAnimLoopDuration = NO_NEXT_DURATION;
			setModelState(tmp);
		}
	}
}

//-------------------------------------------------------------------------------------------------
// this method must ONLY be called from the client, NEVER From the logic, not even indirectly.
Bool W3DModelDraw::clientOnly_getRenderObjInfo(Coord3D* pos, Real* boundingSphereRadius, Matrix3D* transform) const
{
	if (!m_renderObject)
		return false;

	Vector3 objPos = m_renderObject->Get_Position();	//get position of object
	pos->x = objPos.X;
	pos->y = objPos.Y;
	pos->z = objPos.Z;

	*transform = m_renderObject->Get_Transform();
	*boundingSphereRadius = m_renderObject->Get_Bounding_Sphere().Radius;

	return true;
}

#if RTS_ZEROHOUR
//-------------------------------------------------------------------------------------------------
// Tiberium Project @feature the animation playing now and its frame (client only: sounds on frames)
Bool W3DModelDraw::clientOnly_getAnimationFrame(AsciiString* name, Real* frame, Bool* backwards, Int* frameCount) const
{
	if (m_renderObject == nullptr || m_renderObject->Class_ID() != RenderObjClass::CLASSID_HLOD)
		return false;
	float framenum, mult;
	int mode, numFrames;
	HAnimClass* anim = ((HLodClass*)m_renderObject)->Peek_Animation_And_Info(framenum, numFrames, mode, mult);
	if (anim == nullptr || anim->Get_Name() == nullptr)
		return false;
	*name = anim->Get_Name();
	name->toUpper();
	*frame = framenum;
	// (Tiberium Project 4/12: which way it plays, and how long it is)
	if (backwards != nullptr)
		*backwards = mode == RenderObjClass::ANIM_MODE_ONCE_BACKWARDS || mode == RenderObjClass::ANIM_MODE_LOOP_BACKWARDS;
	if (frameCount != nullptr)
		*frameCount = numFrames;
	return true;
}
#endif

//-------------------------------------------------------------------------------------------------
Bool W3DModelDraw::getProjectileLaunchOffset(
	const ModelConditionFlags& condition,
	WeaponSlotType wslot,
	Int specificBarrelToUse,
	Matrix3D* launchPos,
	WhichTurretType tur,
	Coord3D* turretRotPos,
	Coord3D* turretPitchPos
) const
{
	/*
		Note, this recalcs the state every time, rather than using m_curState,
		because m_curState could be a transition state, and we really need
		to get the pristine bone(s) for the state that logic believes to be current,
		not the one the client might currently be using...
	*/
	const ModelConditionInfo* stateToUse = findBestInfo(condition);
	if (!stateToUse)
	{
		CRCDEBUG_LOG(("can't find best info"));
		//BONEPOS_LOG(("can't find best info"));
		return false;
	}
#if defined(RTS_DEBUG)
	CRCDEBUG_LOG(("W3DModelDraw::getProjectileLaunchOffset() for %s",
		stateToUse->getDescription().str()));
#endif

#ifdef INTENSE_DEBUG
	AsciiString flags;
	for (Int i=0; i<condition.size(); ++i)
	{
		if (condition.test(i))
		{
			if (flags.isNotEmpty())
				flags.concat(',');
			flags.concat(condition.getNameFromSingleBit(i));
		}
	}
#endif // INTENSE_DEBUG

	const W3DModelDrawModuleData* d = getW3DModelDrawModuleData();
	//CRCDEBUG_LOG(("validateStuffs() from within W3DModelDraw::getProjectileLaunchOffset()"));
	//DUMPREAL(getDrawable()->getScale());
	//BONEPOS_LOG(("validateStuffs() from within W3DModelDraw::getProjectileLaunchOffset()"));
	//BONEPOS_DUMPREAL(getDrawable()->getScale());
	stateToUse->validateStuff(nullptr, getDrawable()->getScale(), d->m_extraPublicBones);

	DEBUG_ASSERTCRASH(stateToUse->m_transitionSig == NO_TRANSITION,
		("It is never legal to getProjectileLaunchOffset from a Transition state (they vary on a per-client basis)... however, we can fix this (see srj)\n"));

	DEBUG_ASSERTCRASH(specificBarrelToUse >= 0, ("specificBarrelToUse should now always be explicit"));

#ifdef CACHE_ATTACH_BONE
#else
	Coord3D techOffset;
	techOffset.zero();
	// must use pristine bone here since the result is used by logic
	Matrix3D pivot;
	if (d->m_attachToDrawableBone.isNotEmpty() &&
			getDrawable()->getPristineBonePositions( d->m_attachToDrawableBone.str(), 0, nullptr, &pivot, 1 ) == 1)
	{
		pivot.Pre_Rotate_Z(getDrawable()->getOrientation());
		techOffset.x = pivot.Get_X_Translation();
		techOffset.y = pivot.Get_Y_Translation();
		techOffset.z = pivot.Get_Z_Translation();
	}
#endif

	CRCDEBUG_LOG(("wslot = %d", wslot));
	// (Tiberium Project: the bones of the weapon the slot holds, WeaponBones)
	const ModelConditionInfo::WeaponBarrelInfoVec& wbvec = stateToUse->getBarrelsFor(wslot, getDrawable()->getObject());
	if( wbvec.empty() )
	{
		// Can't find the launch pos, but they might still want the other info they asked for
		CRCDEBUG_LOG(("empty wbvec"));
		//BONEPOS_LOG(("empty wbvec"));
		launchPos = nullptr;
	}
	else
	{
		if (specificBarrelToUse < 0 || specificBarrelToUse >= wbvec.size())
			specificBarrelToUse = 0;

		if (launchPos)
		{
			CRCDEBUG_LOG(("specificBarrelToUse = %d", specificBarrelToUse));
			*launchPos = wbvec[specificBarrelToUse].m_projectileOffsetMtx;

			if (tur != TURRET_INVALID)
			{
				launchPos->Pre_Rotate_Z(stateToUse->m_turrets[tur].m_turretArtAngle);
				launchPos->Pre_Rotate_Y(-stateToUse->m_turrets[tur].m_turretArtPitch);
			}
#ifdef CACHE_ATTACH_BONE
#else
			launchPos->Adjust_Translation( Vector3( techOffset.x, techOffset.y, techOffset.z ) );
#endif

			DUMPMATRIX3D(launchPos);
		}
	}

	if (turretRotPos)
		turretRotPos->zero();
	if (turretPitchPos)
		turretPitchPos->zero();

	if (tur != TURRET_INVALID)
	{
#ifdef CACHE_ATTACH_BONE
		const Vector3* offset = d->getAttachToDrawableBoneOffset(getDrawable());
#endif
		const ModelConditionInfo::TurretInfo& turInfo = stateToUse->m_turrets[tur];
		if (turretRotPos)
		{
			if (turInfo.m_turretAngleNameKey != NAMEKEY_INVALID &&
					!stateToUse->findPristineBonePos(turInfo.m_turretAngleNameKey, *turretRotPos))
			{
				DEBUG_CRASH(("*** ASSET ERROR: TurretBone %s not found!",KEYNAME(turInfo.m_turretAngleNameKey).str()));
			}
#ifdef CACHE_ATTACH_BONE
			if (offset)
			{
				turretRotPos->x += offset->X;
				turretRotPos->y += offset->Y;
				turretRotPos->z += offset->Z;
			}
#endif
		}
		if (turretPitchPos)
		{
			if (turInfo.m_turretPitchNameKey != NAMEKEY_INVALID &&
					!stateToUse->findPristineBonePos(turInfo.m_turretPitchNameKey, *turretPitchPos))
			{
				DEBUG_CRASH(("*** ASSET ERROR: TurretBone %s not found!",KEYNAME(turInfo.m_turretPitchNameKey).str()));
			}
#ifdef CACHE_ATTACH_BONE
			if (offset)
			{
				turretPitchPos->x += offset->X;
				turretPitchPos->y += offset->Y;
				turretPitchPos->z += offset->Z;
			}
#endif
		}
	}
	return launchPos != nullptr;// return if LaunchPos is valid or not
}

//-------------------------------------------------------------------------------------------------
Int W3DModelDraw::getPristineBonePositionsForConditionState(
	const ModelConditionFlags& condition,
	const char* boneNamePrefix,
	Int startIndex,
	Coord3D* positions,
	Matrix3D* transforms,
	Int maxBones
) const
{
	/*
		Note, this recalcs the state every time, rather than using m_curState,
		because m_curState could be a transition state, and we really need
		to get the pristine bone(s) for the state that logic believes to be current,
		not the one the client might currently be using...
	*/
	const ModelConditionInfo* stateToUse = findBestInfo(condition);
	if (!stateToUse)
		return 0;

//	if (isValidTimeToCalcLogicStuff())
//	{
//		CRCDEBUG_LOG(("W3DModelDraw::getPristineBonePositionsForConditionState() - state = '%s'",
//			stateToUse->getDescription().str()));
//		//CRCDEBUG_LOG(("renderObject == nullptr: %d", (stateToUse==m_curState)?(m_renderObject == nullptr):1));
//	}

	//BONEPOS_LOG(("validateStuff() from within W3DModelDraw::getPristineBonePositionsForConditionState()"));
	//BONEPOS_DUMPREAL(getDrawable()->getScale());
	// we must call this every time we set m_nextState, to ensure cached bones are happy
	stateToUse->validateStuff(
		// if the state is the current state, pass in the current render object
		// so that we don't have to re-create it!
		stateToUse == m_curState ? m_renderObject : nullptr,
		getDrawable()->getScale(),
		getW3DModelDrawModuleData()->m_extraPublicBones);

	const int MAX_BONE_GET = 64;
	Matrix3D tmpMtx[MAX_BONE_GET];

	if (maxBones > MAX_BONE_GET)
		maxBones = MAX_BONE_GET;

	if (transforms == nullptr)
		transforms = tmpMtx;

	Int posCount = 0;
	Int endIndex = (startIndex == 0) ? 0 : 99;
	char buffer[256];
	Int i = startIndex;
	for (; i <= endIndex; ++i)
	{
		if (i == 0)
			strlcpy(buffer, boneNamePrefix, ARRAY_SIZE(buffer));
		else
			snprintf(buffer, ARRAY_SIZE(buffer), "%s%02d", boneNamePrefix, i);

		for (char *c = buffer; c && *c; ++c)
		{
			// convert to all-lowercase since that's how we filled in the map
			*c = tolower(*c);
		}

		const Matrix3D* mtx = stateToUse->findPristineBone(NAMEKEY(buffer), nullptr);
		if (mtx)
		{
			transforms[posCount] = *mtx;
//			if (isValidTimeToCalcLogicStuff())
//			{
//				DUMPMATRIX3D(mtx);
//			}
		}
		else
		{
			//DEBUG_CRASH(("*** ASSET ERROR: Bone %s not found!",buffer));
			const Object *obj = getDrawable()->getObject();
			if (obj)
				transforms[posCount] = *obj->getTransformMatrix();
			else
				transforms[posCount].Make_Identity();
			break;
		}

		++posCount;
		if (posCount >= maxBones)
			break;
	}

	if (positions && transforms)
	{
		for (i = 0; i < posCount; ++i)
		{
			Vector3 pos = transforms[i].Get_Translation();
			positions[i].x = pos.X;
			positions[i].y = pos.Y;
			positions[i].z = pos.Z;
//			if (isValidTimeToCalcLogicStuff())
//			{
//				DUMPCOORD3D(&(positions[i]));
//			}
		}
	}

//	if (isValidTimeToCalcLogicStuff())
//	{
//		CRCDEBUG_LOG(("end of W3DModelDraw::getPristineBonePositionsForConditionState()"));
//	}

	return posCount;
}


//-------------------------------------------------------------------------------------------------
// (gth) C&C3 Added this accessor for the bounding box of a render object in a W3DModelDraw module
// this method must ONLY be called from the client, NEVER From the logic, not even indirectly.
Bool W3DModelDraw::clientOnly_getRenderObjBoundBox(OBBoxClass * boundbox) const
{
	if (!m_renderObject)
		return false;

	AABoxClass aabox;
	m_renderObject->Get_Obj_Space_Bounding_Box(aabox);

	const Matrix3D& tm = m_renderObject->Get_Transform();

	// build an OBB for this AAB,transform
	OBBoxClass box0(aabox.Center,aabox.Extent);
	OBBoxClass::Transform(tm,box0,boundbox);

	return true;
}


//-------------------------------------------------------------------------------------------------
// (gth) C&C3 Added this accessor for a bone transform in the render object
// this method must ONLY be called from the client, NEVER From the logic, not even indirectly.
Bool W3DModelDraw::clientOnly_getRenderObjBoneTransform(const AsciiString & boneName,Matrix3D * set_tm) const
{
	if (!m_renderObject) {
		return false;
	}

	int idx = m_renderObject->Get_Bone_Index(boneName.str());
	if (idx == 0) {
		set_tm->Make_Identity();
		return false;
	} else {
		*set_tm = m_renderObject->Get_Bone_Transform(idx);
		return true;
	}
}


//-------------------------------------------------------------------------------------------------
Bool W3DModelDraw::getCurrentWorldspaceClientBonePositions(const char* boneName, Matrix3D& transform) const
{
	if (!m_renderObject)
		return false;

	Int boneIndex = m_renderObject->Get_Bone_Index(boneName);
	if (boneIndex == 0)
		return false;

	transform = m_renderObject->Get_Bone_Transform(boneIndex);
	return true;
}

//-------------------------------------------------------------------------------------------------
Int W3DModelDraw::getCurrentBonePositions(
	const char* boneNamePrefix,
	Int startIndex,
	Coord3D* positions,
	Matrix3D* transforms,
	Int maxBones
) const
{
	const int MAX_BONE_GET = 64;
	Matrix3D tmpMtx[MAX_BONE_GET];

	if (maxBones > MAX_BONE_GET)
		maxBones = MAX_BONE_GET;

	if (transforms == nullptr)
		transforms = tmpMtx;

	if( !m_renderObject )
		return 0;

	// ugh... kill the mtx so we get it in modelspace, not world space
	Matrix3D originalTransform = m_renderObject->Get_Transform();	// save the transform
// which is faster: slamming the xform (and invalidating the objects xforms)
// or inverting it ourself? gotta profile to see. (srj)
#define DO_INV
#ifdef DO_INV
	Matrix3D inverse;
	originalTransform.Get_Orthogonal_Inverse(inverse);
	inverse.Scale(getDrawable()->getScale());
#else
	Matrix3D tmp(true);
	tmp.Scale(getDrawable()->getScale());
	m_renderObject->Set_Transform(tmp);					// set to identity transform
#endif

	Int posCount = 0;
	Int endIndex = (startIndex == 0) ? 0 : 99;
	char buffer[256];
	Int i = startIndex;
	for (; i <= endIndex; ++i)
	{
		if (i == 0)
			strlcpy(buffer, boneNamePrefix, ARRAY_SIZE(buffer));
		else
			snprintf(buffer, ARRAY_SIZE(buffer), "%s%02d", boneNamePrefix, i);

		Int boneIndex = m_renderObject->Get_Bone_Index(buffer);
		if (boneIndex == 0)
			break;

		transforms[posCount] = m_renderObject->Get_Bone_Transform(boneIndex);
#ifdef DO_INV
		transforms[posCount].preMul(inverse);
#endif
		//DEBUG_ASSERTCRASH(!m_renderObject->Is_Bone_Captured(boneIndex), ("bone is captured!"));

		++posCount;
		if (posCount >= maxBones)
			break;
	}

	if (positions && transforms)
	{
		for (i = 0; i < posCount; ++i)
		{
			Vector3 pos = transforms[i].Get_Translation();
			positions[i].x = pos.X;
			positions[i].y = pos.Y;
			positions[i].z = pos.Z;
		}
	}

#ifdef DO_INV
#else
	m_renderObject->Set_Transform(originalTransform);					// restore it
#endif

	return posCount;
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::reactToTransformChange( const Matrix3D* oldMtx,
																					 const Coord3D* oldPos,
																					 Real oldAngle )
{

	// set the position of our render object
	if( m_renderObject )
	{
		Matrix3D mtx = *getDrawable()->getTransformMatrix();
		adjustTransformMtx(mtx);
		m_renderObject->Set_Transform(mtx);
	}

	// Abram's Personal Test @bugfix a model with no object (a unit's model following the cursor, the cheats'
	// spawn menu) lays no tracks: the track code read the missing object and crashed
	if (m_trackRenderObject && getDrawable()->getObject() != nullptr)
	{
		Object *obj = getDrawable()->getObject();
		const Coord3D* pos = getDrawable()->getPosition();

		if ( m_fullyObscuredByShroud || obj->testStatus( OBJECT_STATUS_STEALTHED ) == TRUE )
		{
				m_trackRenderObject->addCapEdgeToTrack(pos->x, pos->y);
		}
		else
		{
			if (obj && obj->isSignificantlyAboveTerrain())
			{
				m_trackRenderObject->setAirborne();
			}
			m_trackRenderObject->addEdgeToTrack(pos->x, pos->y);
		}
	}
}

//-------------------------------------------------------------------------------------------------
const ModelConditionInfo* W3DModelDraw::findBestInfo(const ModelConditionFlags& c) const
{
	return getW3DModelDrawModuleData()->findBestInfo(c);
}

//-------------------------------------------------------------------------------------------------
Int W3DModelDraw::getBarrelCount(WeaponSlotType wslot) const
{
	// (Tiberium Project: the barrels of the weapon the slot holds, WeaponBones)
	return (m_curState && (m_curState->m_validStuff & ModelConditionInfo::BARRELS_VALID)) ?
		m_curState->getBarrelsFor(wslot, getDrawable()->getObject()).size() : 0;
}

//-------------------------------------------------------------------------------------------------
Bool W3DModelDraw::handleWeaponFireFX(WeaponSlotType wslot, Int specificBarrelToUse, const FXList* fxl, Real weaponSpeed, const Coord3D* victimPos, Real damageRadius)
{
	DEBUG_ASSERTCRASH(specificBarrelToUse >= 0, ("specificBarrelToUse should now always be explicit"));

	if (!m_curState || !(m_curState->m_validStuff & ModelConditionInfo::BARRELS_VALID))
		return false;

	// (Tiberium Project: the bones of the weapon the slot holds, WeaponBones)
	const ModelConditionInfo::WeaponBarrelInfoVec& wbvec = m_curState->getBarrelsFor(wslot, getDrawable()->getObject());
	if (wbvec.empty())
	{
		// don't do this... some other module of our drawable may have handled it.
		// just return false and let the caller sort it out.
		// FXList::doFXPos(fxl, getDrawable()->getPosition(), getDrawable()->getTransformMatrix(), weaponSpeed, victimPos);
		return false;
	}

	Bool handled = false;

	// Tiberium Project @bugfix a barrel index equal to the count read past the end
	if (specificBarrelToUse < 0 || specificBarrelToUse >= (Int)wbvec.size())
		specificBarrelToUse = 0;

	const ModelConditionInfo::WeaponBarrelInfo& info = wbvec[specificBarrelToUse];

	if (fxl)
	{
		if (info.m_fxBone && m_renderObject)
		{
			const Object *logicObject = getDrawable()->getObject();// This is slow, so store it
			if( ! m_renderObject->Is_Hidden() || (logicObject == nullptr) )
			{
				// I can ask the drawable's bone position if I am not hidden (if I have no object I have no choice)
				const Matrix3D& mtx = m_renderObject->Get_Bone_Transform(info.m_fxBone);
				Coord3D pos;
				pos.x = mtx.Get_X_Translation();
				pos.y = mtx.Get_Y_Translation();
				pos.z = mtx.Get_Z_Translation();
				FXList::doFXPos(fxl, &pos, &mtx, weaponSpeed, victimPos, damageRadius);
			}
			else
			{
				// Else, I should just use my logic position for the effect placement.
				// Things in transports regularly fire from inside (hidden), so this is not weird.
				const Matrix3D *mtx;
				Coord3D pos;
				mtx = logicObject->getTransformMatrix();
				pos = *(logicObject->getPosition());
				/** @todo Once Firepoint bones are actually implemented, this matrix will become correct.
				// Unless of course they decide to not have the tracers come out of the windows, but rather go towards the target.
				// In that case, tracers will have to be rewritten to be "point towards secondary" instead of
				// "point straight ahead" which assumes we are facing the target.
				*/
				FXList::doFXPos(fxl, &pos, mtx, weaponSpeed, victimPos, damageRadius);
			}

			handled = true;
		}
		else
		{
			DEBUG_LOG(("*** no FXBone found for a non-null FXL"));
		}
	}

	if (info.m_recoilBone || info.m_muzzleFlashBone)
	{
		// Tiberium Project @bugfix the recoil table is sized when the state is set, from the barrels
		// known then; a state whose barrels were found later (the first shot validates them, as for
		// the converted C&C4 units) had an empty table here and the first shot wrote through it
		// (Tiberium Project: room for the most barrels of any of the slot's weapons, WeaponBones)
		if ((Int)m_weaponRecoilInfoVec[wslot].size() < (Int)wbvec.size())
			rebuildWeaponRecoilInfo(m_curState);
		//DEBUG_LOG(("START muzzleflash %08lx for Draw %08lx state %s at frame %d",info.m_muzzleFlashBone,this,m_curState->m_description.str(),TheGameLogic->getFrame()));
		WeaponRecoilInfo& recoil = m_weaponRecoilInfoVec[wslot][specificBarrelToUse];
		recoil.m_state = WeaponRecoilInfo::RECOIL_START;
		recoil.m_recoilRate = getW3DModelDrawModuleData()->m_initialRecoil;
		if (info.m_muzzleFlashBone != 0)
			info.setMuzzleFlashHidden(m_renderObject, false);
	}

	return handled;
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::setAnimationLoopDuration(UnsignedInt numFrames)
{
	// Tiberium Project @feature a state that keeps its animation's own speed (C&C4's either-or weapon looks: its attack
	// animation begun with the pre-attack runs as it is through the shot)
	if (m_curState != nullptr && (m_curState->m_flags & (1 << KEEP_ANIMATION_SPEED)) != 0)
		return;
// this is never defined -- srj
#ifdef NO_DURATIONS_ON_TRANSITIONS
	if (m_curState != nullptr && m_curState->m_transition != NO_TRANSITION &&
			m_nextState != nullptr && m_nextState->m_transition == NO_TRANSITION)
	{
		DEBUG_LOG(("deferring pending duration of %d frames",numFrames));
		m_nextStateAnimLoopDuration = numFrames;
		return;
	}

	m_nextStateAnimLoopDuration = NO_NEXT_DURATION;
	DEBUG_ASSERTCRASH(m_curState != nullptr && m_curState->m_transition == NO_TRANSITION, ("Hmm, setAnimationLoopDuration on a transition state is probably not right... see srj"));
#else
	m_nextStateAnimLoopDuration = NO_NEXT_DURATION;
#endif
	Real desiredDurationInMsec = ceilf(numFrames * MSEC_PER_LOGICFRAME_REAL);
	setCurAnimDurationInMsec(desiredDurationInMsec);
}

//-------------------------------------------------------------------------------------------------
/**
	similar to the above, but assumes that the current state is a "ONCE",
	and is smart about transition states... if there is a transition state
	"in between", it is included in the completion time.
*/
void W3DModelDraw::setAnimationCompletionTime(UnsignedInt numFrames)
{
	if (m_curState != nullptr && m_curState->m_transitionSig != NO_TRANSITION && m_curState->m_animations.size() > 0 &&
			m_nextState != nullptr && m_nextState->m_transitionSig == NO_TRANSITION && m_nextState->m_animations.size() > 0)
	{
		// we have a transition; split up the time suitably.
		// note that this is just a guess, and assumes that the states
		// have only one anim each (or, if multiple, that they are
		// all pretty close in natural duration)
		const Real t1 = m_curState->m_animations.front().getNaturalDurationInMsec();
		const Real t2 = m_nextState->m_animations.front().getNaturalDurationInMsec();
		UnsignedInt transTime = REAL_TO_INT_FLOOR((numFrames * t1) / (t1 + t2));
		setAnimationLoopDuration(transTime);
		m_nextStateAnimLoopDuration = numFrames - transTime;
	}
	else
	{
		setAnimationLoopDuration(numFrames);
	}
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::setAnimationFrame( int frame )
{
	if( m_renderObject && m_whichAnimInCurState >= 0 )
	{
		const W3DAnimationInfo& animInfo = m_curState->m_animations[ m_whichAnimInCurState ];
		HAnimClass* animHandle = animInfo.getAnimHandle();	// note that this now returns an ADDREFED handle, which must be released by the caller!
		m_renderObject->Set_Animation( animHandle, frame );
		REF_PTR_RELEASE(animHandle);
	}
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::setPauseAnimation(Bool pauseAnim)
{
	if (m_pauseAnimation == pauseAnim)
	{
		return;
	}

	m_pauseAnimation = pauseAnim;

	if (m_renderObject && m_renderObject->Class_ID() == RenderObjClass::CLASSID_HLOD)
	{
		float framenum, dummy;
		int mode, numFrames;

		HLodClass* hlod = (HLodClass*)m_renderObject;
		HAnimClass* anim = hlod->Peek_Animation_And_Info(framenum, numFrames, mode, dummy);
		if (anim)
		{
			if (m_pauseAnimation)
			{
				m_animationMode = mode;
				hlod->Set_Animation(anim, framenum, RenderObjClass::ANIM_MODE_MANUAL);
			}
			else
			{
				hlod->Set_Animation(anim, framenum, m_animationMode);
			}
		}
	}
}

//-------------------------------------------------------------------------------------------------
#ifdef ALLOW_ANIM_INQUIRIES
// srj sez: not sure if this is a good idea, for net sync reasons...
Real W3DModelDraw::getAnimationScrubScalar() const
{
	return getCurAnimDistanceCovered();
}
#endif

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::rebuildWeaponRecoilInfo(const ModelConditionInfo* state)
{
	Int wslot;

	if (state == nullptr)
	{
		for (wslot = 0; wslot < WEAPONSLOT_COUNT; ++wslot)
		{
			m_weaponRecoilInfoVec[wslot].clear();
		}
	}
	else
	{
		for (wslot = 0; wslot < WEAPONSLOT_COUNT; ++wslot)
		{
			// (Tiberium Project: room for the most barrels of any weapon of the slot, WeaponBones)
			Int ncount = (Int)state->getMostBarrelsFor(wslot);
			if (m_weaponRecoilInfoVec[wslot].size() != ncount)
			{
				WeaponRecoilInfo tmp;
				m_weaponRecoilInfoVec[wslot].resize(ncount, tmp);
			}

			for (WeaponRecoilInfoVec::iterator it = m_weaponRecoilInfoVec[wslot].begin(); it != m_weaponRecoilInfoVec[wslot].end(); ++it)
			{
				it->clear();
			}
		}
	}
}

//-------------------------------------------------------------------------------------------------
/** Preload any assets for the time of day requested */
//-------------------------------------------------------------------------------------------------
void W3DModelDraw::preloadAssets( TimeOfDay timeOfDay )
{
	const W3DModelDrawModuleData *modData = getW3DModelDrawModuleData();

	if( modData )
		modData->preloadAssets( timeOfDay, getDrawable()->getScale() );
}

//-------------------------------------------------------------------------------------------------
Bool W3DModelDraw::isVisible() const
{
	return (m_renderObject && m_renderObject->Is_Really_Visible());
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::updateProjectileClipStatus( UnsignedInt shotsRemaining, UnsignedInt maxShots, WeaponSlotType slot )
{
	if ((getW3DModelDrawModuleData()->m_projectileBoneFeedbackEnabledSlots & (1 << slot)) == 0)
		return; // Only if specified.

	doHideShowProjectileObjects( shotsRemaining, maxShots, slot );// Means effectively, show m of n.
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::updateDrawModuleSupplyStatus( Int , Int currentSupply )
{
	// This level only cares if you have anything or not
	if( currentSupply > 0 )
	{
		getDrawable()->setModelConditionState( MODELCONDITION_CARRYING );
	}
	else
	{
		getDrawable()->clearModelConditionState( MODELCONDITION_CARRYING );
	}
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::doHideShowProjectileObjects( UnsignedInt showCount, UnsignedInt maxCount, WeaponSlotType slot )
{
	// Loop through the projectile bones, and start hiding off the front.  That is, 8,9 means to hide the first only.
	if (maxCount < showCount)
	{
		DEBUG_CRASH(("Someone is trying to show more projectiles than they have.") );
		return;
	}
	Int hideCount = maxCount - showCount;

	std::vector<ModelConditionInfo::HideShowSubObjInfo> showHideVector;
	ModelConditionInfo::HideShowSubObjInfo oneEntry;
	if (m_curState->m_weaponProjectileHideShowName[slot].isEmpty())
	{
		for( UnsignedInt projectileIndex = 0; projectileIndex < maxCount; projectileIndex++ )
		{
			// Tiberium Project: a slot named with several bones hides and shows its first name's
			AsciiString launchName = m_curState->m_weaponProjectileLaunchBoneName[slot];
			const char* space = launchName.find(' ');
			if (space != nullptr)
				launchName.truncateBy((Int)strlen(space));
			oneEntry.subObjName.format("%s%02d", launchName.str(), (projectileIndex + 1));
			oneEntry.hide = (projectileIndex < hideCount);
			showHideVector.push_back( oneEntry );
		}
	}
	else
	{
		oneEntry.subObjName = m_curState->m_weaponProjectileHideShowName[slot];
		oneEntry.hide = (0 < hideCount);
		showHideVector.push_back( oneEntry );
	}

	// Rather than duplicate recursive utility stuff, I will build a vector like those used by the main ShowHide setting
	doHideShowSubObjs(&showHideVector);
}

//-------------------------------------------------------------------------------------------------
void W3DModelDraw::updateSubObjects()
{
	if (!m_renderObject)
		return;

	if (!m_subObjectVec.empty())
	{
		for (std::vector<ModelConditionInfo::HideShowSubObjInfo>::const_iterator it = m_subObjectVec.begin(); it != m_subObjectVec.end(); ++it)
		{
			Int objIndex;
			RenderObjClass* subObj;

			if ((subObj = m_renderObject->Get_Sub_Object_By_Name(it->subObjName.str(), &objIndex)) != nullptr)
			{
				subObj->Set_Hidden(it->hide);

				const HTreeClass *htree = m_renderObject->Get_HTree();
				if (htree)
				{
					//get the bone of this subobject so we can hide all other child objects that use this bone
					//as a parent.
					Int boneIdx = m_renderObject->Get_Sub_Object_Bone_Index(0, objIndex);
					doHideShowBoneSubObjs( it->hide, m_renderObject->Get_Num_Sub_Objects(), boneIdx, m_renderObject, htree);
				}
				subObj->Release_Ref();
			}
			else
			{
				DEBUG_CRASH(("*** ASSET ERROR: SubObject %s not found (%s)!",it->subObjName.str(),getDrawable()->getTemplate()->getName().str()));
			}
		}
	}
}

// ------------------------------------------------------------------------------------------------
/** CRC */
// ------------------------------------------------------------------------------------------------
void W3DModelDraw::crc( Xfer *xfer )
{

	// extend base class
	DrawModule::crc( xfer );

}

// ------------------------------------------------------------------------------------------------
/** Xfer method
	* Version Info:
	* 1: Initial version
	* 2: Added animation frame (CBD)
	*/
// ------------------------------------------------------------------------------------------------
void W3DModelDraw::xfer( Xfer *xfer )
{

	// version
	const XferVersion currentVersion = 2;
	XferVersion version = currentVersion;
	xfer->xferVersion( &version, currentVersion );

	// extend base class
	DrawModule::xfer( xfer );

	// weapon recoil info vectors
	UnsignedByte recoilInfoCount;
	WeaponRecoilInfo weaponRecoilInfo;
	for( Int i = 0; i < WEAPONSLOT_COUNT; ++i )
	{

		// count of data here
		recoilInfoCount = m_weaponRecoilInfoVec[ i ].size();
		xfer->xferUnsignedByte( &recoilInfoCount );
		if( xfer->getXferMode() == XFER_SAVE )
		{

			WeaponRecoilInfoVec::const_iterator it;
			for( it = m_weaponRecoilInfoVec[ i ].begin(); it != m_weaponRecoilInfoVec[ i ].end(); ++it )
			{

				// state
				weaponRecoilInfo.m_state = (*it).m_state;
				xfer->xferUser( &weaponRecoilInfo.m_state, sizeof( WeaponRecoilInfo::RecoilState ) );

				// shift
				weaponRecoilInfo.m_shift = (*it).m_shift;
				xfer->xferReal( &weaponRecoilInfo.m_shift );

				// recoil rate
				weaponRecoilInfo.m_recoilRate = (*it).m_recoilRate;
				xfer->xferReal( &weaponRecoilInfo.m_recoilRate );

			}

		}
		else
		{

			// clear this list before loading
			m_weaponRecoilInfoVec[ i ].clear();

			// read each data item
			for( Int j = 0; j < recoilInfoCount; ++j )
			{

				// read state
				xfer->xferUser( &weaponRecoilInfo.m_state, sizeof( WeaponRecoilInfo::RecoilState ) );

				// read shift
				xfer->xferReal( &weaponRecoilInfo.m_shift );

				// read recoil rate
				xfer->xferReal( &weaponRecoilInfo.m_recoilRate );

				// stuff it in the vector
				m_weaponRecoilInfoVec[ i ].push_back( weaponRecoilInfo );

			}

		}

	}

	// sub object vector
	UnsignedByte subObjectCount = m_subObjectVec.size();
	xfer->xferUnsignedByte( &subObjectCount );
	ModelConditionInfo::HideShowSubObjInfo hideShowSubObjInfo;
	if( xfer->getXferMode() == XFER_SAVE )
	{

		std::vector<ModelConditionInfo::HideShowSubObjInfo>::const_iterator it;
		for( it = m_subObjectVec.begin(); it != m_subObjectVec.end(); ++it )
		{

			// sub object name
			hideShowSubObjInfo.subObjName = (*it).subObjName;
			xfer->xferAsciiString( &hideShowSubObjInfo.subObjName );

			// hide
			hideShowSubObjInfo.hide = (*it).hide;
			xfer->xferBool( &hideShowSubObjInfo.hide );

		}

	}
	else
	{

		// the vector must be empty
		m_subObjectVec.clear();

		// read each data item
		for( UnsignedByte i = 0; i < subObjectCount; ++i )
		{

			// name
			xfer->xferAsciiString( &hideShowSubObjInfo.subObjName );

			// hide
			xfer->xferBool( &hideShowSubObjInfo.hide );

			// stuff in vector
			m_subObjectVec.push_back( hideShowSubObjInfo );

		}

	}

	// animation
	if( version >= 2 )
	{

		if( xfer->getXferMode() == XFER_SAVE )
		{
				// srj sez: don't save info for transition states, since we can't really
				// restore them effectively.
			if ( m_renderObject &&
					m_renderObject->Class_ID() == RenderObjClass::CLASSID_HLOD &&
					m_curState &&
					m_curState->m_transitionSig == NO_TRANSITION )
			{

				// cast to HLod
				HLodClass *hlod = (HLodClass*)m_renderObject;

				// get animation info
				Int mode, numFrames;
				Real frame, dummy;
				HAnimClass *anim = hlod->Peek_Animation_And_Info( frame, numFrames, mode, dummy );

				// animation data is present
				Bool present = anim ? TRUE : FALSE;
				xfer->xferBool( &present );

				// if animation data is present
				if( anim )
				{

					// xfer mode
					xfer->xferInt( &mode );

					//
					// xfer frame as a fraction (this will allow the animations to change
					// in future patches but will still be mostly correct)
					//
					Real percent = frame / INT_TO_REAL( anim->Get_Num_Frames()-1 );
					xfer->xferReal( &percent );

				}

			}
			else
			{

				// animation data is *NOT* present
				Bool present = FALSE;
				xfer->xferBool( &present );

			}

		}
		else
		{

			// read animation present flag
			Bool present;
			xfer->xferBool( &present );

			if( present )
			{

				{
					// read mode
					Int mode;
					xfer->xferInt( &mode );		// note, this will be ignored
				}

				// read percent
				Real percent;
				xfer->xferReal( &percent );

				//
				// cast render object to HLod, if this is no longer possible we have read the
				// data already and can just ignore it
				//
				if( m_renderObject && m_renderObject->Class_ID() == RenderObjClass::CLASSID_HLOD )
				{
					HLodClass *hlod = (HLodClass *)m_renderObject;

					// get anim
					HAnimClass *anim = hlod->Peek_Animation();

					// set animation data
					if( anim )
					{

						// figure out frame number given percent written in file and total frames on anim
						Real frame = percent * INT_TO_REAL( anim->Get_Num_Frames()-1 );

						float dummy1, dummy2;
						int curMode, dummy3;
						hlod->Peek_Animation_And_Info(dummy1, dummy3, curMode, dummy2);

						// srj sez: do not change the animation mode. it's too risky, since if you change (say) a non-looping
						// to a looping, something might break since it could rely on that anim terminating.

						// set animation data
						hlod->Set_Animation( anim, frame, curMode );

					}

				}

			}

		}

	}

	// when loading, update the sub objects if we have any
	if( xfer->getXferMode() == XFER_LOAD && m_subObjectVec.empty() == FALSE )
		updateSubObjects();

}

// ------------------------------------------------------------------------------------------------
/** Load post process */
// ------------------------------------------------------------------------------------------------
void W3DModelDraw::loadPostProcess()
{

	// extend base class
	DrawModule::loadPostProcess();

}

// ------------------------------------------------------------------------------------------------
// ------------------------------------------------------------------------------------------------

// ------------------------------------------------------------------------------------------------
void W3DModelDrawModuleData::crc( Xfer *x )
{
	xfer(x);
}

// ------------------------------------------------------------------------------------------------
void W3DModelDrawModuleData::xfer( Xfer *x )
{

	// version
	const XferVersion currentVersion = 1;
	XferVersion version = currentVersion;
	x->xferVersion( &version, currentVersion );

	for (ModelConditionVector::iterator it = m_conditionStates.begin(); it != m_conditionStates.end(); ++it)
	{
		ModelConditionInfo *info = &(*it);
		x->xferByte(&(info->m_validStuff));
#if defined(RTS_DEBUG)
		x->xferAsciiString(&(info->m_description));
#endif
		if (info->m_validStuff)
		{
			for (PristineBoneInfoMap::iterator bit = info->m_pristineBones.begin(); bit != info->m_pristineBones.end(); ++bit)
			{
				PristineBoneInfo *bone = &(bit->second);
				x->xferInt(&(bone->boneIndex));
				x->xferUser(&(bone->mtx), sizeof(Matrix3D));
			}
			Int i=0;
			for (; i<MAX_TURRETS; ++i)
			{
				x->xferInt(&(info->m_turrets[i].m_turretAngleBone));
				x->xferInt(&(info->m_turrets[i].m_turretPitchBone));
			}
			for (i=0; i<WEAPONSLOT_COUNT; ++i)
			{
				for (ModelConditionInfo::WeaponBarrelInfoVec::iterator wit = info->m_weaponBarrelInfoVec[i].begin(); wit != info->m_weaponBarrelInfoVec[i].end(); ++wit)
				{
					x->xferUser(&(wit->m_projectileOffsetMtx), sizeof(Matrix3D));
				}
			}
		}
	}
}

// ------------------------------------------------------------------------------------------------
void W3DModelDrawModuleData::loadPostProcess()
{
}

