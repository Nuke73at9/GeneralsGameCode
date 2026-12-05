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

// FILE: W3DScene.cpp /////////////////////////////////////////////////////////
//
// Scene manger for display using W3DDispaly.  A scene manager can customize
// the rendering process, culling, material passes ...
//
// Author: Colin Day, April 2001
//
///////////////////////////////////////////////////////////////////////////////

// SYSTEM INCLUDES ////////////////////////////////////////////////////////////
#include <stdlib.h>

// USER INCLUDES //////////////////////////////////////////////////////////////
#include "Common/GameUtility.h"
#include "Common/GlobalData.h"
#include "Common/PerfTimer.h"
#include "Common/Player.h"
#include "Common/PlayerList.h"
#include "GameLogic/Object.h"
#include "GameLogic/GameLogic.h"
#include "GameClient/Drawable.h"
#include "GameClient/ParticleSys.h"
#include "GameClient/Color.h"
#include "GameClient/View.h"
#include "W3DDevice/GameClient/HeightMap.h"
#include "W3DDevice/GameClient/W3DScene.h"
#include "W3DDevice/GameClient/W3DDynamicLight.h"
#include "W3DDevice/GameClient/W3DShadow.h"
#include "W3DDevice/GameClient/W3DStatusCircle.h"
#include "W3DDevice/GameClient/W3DCustomScene.h"
#include "W3DDevice/GameClient/W3DShroud.h"
#include "WW3D2/camera.h"
#include "WW3D2/dx8renderer.h"
#include "WW3D2/sortingrenderer.h"
#include "WW3D2/dx8wrapper.h"
#include "WW3D2/light.h"
#include "WW3D2/matpass.h"
#include "WW3D2/shader.h"
#include "WW3D2/dx8caps.h"
#include "WW3D2/colorspace.h"

#include "WW3D2/shdlib.h"

///////////////////////////////////////////////////////////////////////////////
// DEFINITIONS ////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///@todo: Remove these globals since we no longer need W3D to call them for us.
extern void PrepareShadows();
extern void DoTrees(RenderInfoClass & rinfo);
extern void DoShadows(RenderInfoClass & rinfo, Bool stencilPass);
extern void DoDecals(RenderInfoClass & rinfo);	// Tiberium Project @bugfix
#ifdef RTS_RENDERER_D3D9
#include "WW3D2/sage2/sage2shadow.h"	// Tiberium Project @feature C&C4's shadow map
#include "WW3D2/sage2/sage2scene.h"	// Tiberium Project @feature point lights in the deferred pass
#include "WW3D2/sage2/sage2ssao.h"	// Tiberium Project @feature screen-space ambient occlusion
#include "WW3D2/sage2/sage2shroud.h"	// Tiberium Project @feature C&C4's shroud
#include "WW3D2/sage2/sage2distortion.h"	// Tiberium Project @feature C&C4's distortion pass
#include "W3DDevice/GameClient/W3DParticleSys.h"
#include "W3DDevice/GameClient/Module/W3DLaserDraw.h"	// Tiberium Project @feature distortion lasers
#include "WW3D2/sage2/sage2outline.h"	// Tiberium Project @feature C&C4's selection outline
#include "WW3D2/sage2/sage2lighting.h"
#include "GameClient/InGameUI.h"
#include "GameLogic/Module/SquadMemberUpdate.h"
#include "Common/ThingTemplate.h"	// Tiberium Project: night lights
#include "GameClient/GameClient.h"
#include "W3DDevice/GameClient/Module/W3DModelDraw.h"
#include "WW3D2/mesh.h"
#include "WW3D2/meshmdl.h"
#endif

extern void DoParticles(RenderInfoClass & rinfo);

// No texturing, no zbuffer reading/writing, primary gradient, no
// blending, no fogging - mostly for use in solid-colored opaque objects.
#define SC_PLAYER_COLOR ( SHADE_CNST(ShaderClass::PASS_ALWAYS, ShaderClass::DEPTH_WRITE_DISABLE, ShaderClass::COLOR_WRITE_ENABLE, \
	ShaderClass::SRCBLEND_ONE, ShaderClass::DSTBLEND_ZERO, ShaderClass::FOG_DISABLE, ShaderClass::GRADIENT_MODULATE, ShaderClass::SECONDARY_GRADIENT_DISABLE, \
	ShaderClass::TEXTURING_DISABLE, ShaderClass::ALPHATEST_DISABLE, ShaderClass::CULL_MODE_ENABLE, \
	ShaderClass::DETAILCOLOR_DISABLE, ShaderClass::DETAILALPHA_DISABLE) )
static ShaderClass PlayerColorShader(SC_PLAYER_COLOR);

// Tiberium Project @feature whether a drawable goes with the translucent objects: those not fully opaque, but for one
// whose see-through look C&C4's stealth effect draws itself (its render object's stealth look, W3DModelDraw BuffLooks)
// while stealth is all that makes it so, and for the structure being placed with C&C4's placement look: drawn with the
// others, its effect blends it (Zero Hour's translucent draw would keep it from the effect)
static Bool drawsTranslucent(const Drawable *draw, const RenderObjClass *robj)
{
	if (draw->getEffectiveOpacity() == 1.0f)
		return FALSE;
	if (robj->Get_Placement_Look() > 0.0f)
		return FALSE;	// the structure being placed with C&C4's placement look: its effects blend it
	return !(robj->Get_Stealth_Look() && draw->getExplicitOpacity() == 1.0f);
}

//=============================================================================
// RTS3DScene::RTS3DScene
//=============================================================================
/** */
//=============================================================================
RTS3DScene::RTS3DScene()
{
	setName("RTS3DScene");
	m_drawTerrainOnly = false;
	m_numGlobalLights=0;
	Int i=0;
	for (; i<LightEnvironmentClass::MAX_LIGHTS; i++)
	{
		m_globalLight[i]=nullptr;
		m_infantryLight[i]=NEW_REF( LightClass, (LightClass::DIRECTIONAL) );
	}

	m_scratchLight = NEW_REF( LightClass, (LightClass::DIRECTIONAL) );
//	REF_PTR_SET(m_globalLight[lightIndex], pLight);

#if ENABLE_CONFIGURABLE_SHROUD
	if (TheGlobalData->m_shroudOn)
		m_shroudMaterialPass = NEW_REF(W3DShroudMaterialPassClass,());
	else
		m_shroudMaterialPass = nullptr;
#else
	m_shroudMaterialPass = NEW_REF(W3DShroudMaterialPassClass,());
#endif

	m_maskMaterialPass = NEW_REF(W3DMaskMaterialPassClass,());
	m_customPassMode = SCENE_PASS_DEFAULT;

	m_heatVisionMaterialPass = NEW_REF(MaterialPassClass,());
	m_heatVisionOnlyPass = NEW_REF(MaterialPassClass,());
	VertexMaterialClass *heatVisionMtl = NEW_REF(VertexMaterialClass,());
	heatVisionMtl->Set_Lighting(true);
	heatVisionMtl->Set_Ambient(0,0,0);
	heatVisionMtl->Set_Diffuse(0.02f,0.01f,0.00f);
	heatVisionMtl->Set_Emissive(0.5f,0.2f,0.0f);
	m_heatVisionMaterialPass->Set_Material(heatVisionMtl);
	ShaderClass heatVisionShader=ShaderClass::_PresetAdditiveSolidShader;
	heatVisionShader.Set_Depth_Compare(ShaderClass::PASS_EQUAL);
	m_heatVisionMaterialPass->Set_Shader(heatVisionShader);
	heatVisionMtl->Release_Ref();
	heatVisionShader.Set_Depth_Compare(ShaderClass::PASS_LEQUAL);
	heatVisionShader.Set_Depth_Mask(ShaderClass::DEPTH_WRITE_DISABLE);
	m_heatVisionOnlyPass->Set_Material(heatVisionMtl);
	m_heatVisionOnlyPass->Set_Shader(heatVisionShader);


//	VertexMaterialClass *frenzyMtl = NEW_REF(VertexMaterialClass,());
//	frenzyMtl->Set_Lighting(TRUE);
//	frenzyMtl->Set_Ambient(  0, 0, 0 );
//	frenzyMtl->Set_Diffuse(  1.0f, 0.0f, 0.0f );
//	frenzyMtl->Set_Emissive( 1.0f, 0.0f, 0.0f );
//	m_frenzyMaterialPass = NEW_REF(MaterialPassClass,());
//	m_frenzyMaterialPass->Set_Material(frenzyMtl);
//	frenzyMtl->Release_Ref();
//	ShaderClass frenzyShader=ShaderClass::_PresetMultiplicativeShader;
//	frenzyShader.Set_Depth_Compare(ShaderClass::PASS_EQUAL);
//	frenzyShader.Set_Depth_Mask(ShaderClass::DEPTH_WRITE_DISABLE);
//	m_frenzyMaterialPass->Set_Shader(frenzyShader);


	//Allocate memory to hold queue of visible render objects that need to be drawn last
	//because they are forced translucent.
	m_translucentObjectsCount = 0;
	if (TheGlobalData->m_maxVisibleTranslucentObjects > 0)
		m_translucentObjectsBuffer = NEW RenderObjClass* [TheGlobalData->m_maxVisibleTranslucentObjects];
	else
		m_translucentObjectsBuffer = nullptr;

	m_numPotentialOccluders=0;
	m_numPotentialOccludees=0;
	m_numNonOccluderOrOccludee=0;
	m_occludedObjectsCount=0;

	if (TheGlobalData->m_maxVisibleOccluderObjects > 0)
		m_potentialOccluders = NEW RenderObjClass* [TheGlobalData->m_maxVisibleOccluderObjects];
	else
		m_potentialOccluders = nullptr;

	if (TheGlobalData->m_maxVisibleOccludeeObjects > 0)
		m_potentialOccludees = NEW RenderObjClass* [TheGlobalData->m_maxVisibleOccludeeObjects];
	else
		m_potentialOccludees = nullptr;

	if (TheGlobalData->m_maxVisibleNonOccluderOrOccludeeObjects > 0)
		m_nonOccludersOrOccludees = NEW RenderObjClass* [TheGlobalData->m_maxVisibleNonOccluderOrOccludeeObjects];
	else
		m_nonOccludersOrOccludees = nullptr;

	//Modify the shader to make occlusion transparent
	ShaderClass shader = PlayerColorShader;
	shader.Set_Src_Blend_Func(ShaderClass::SRCBLEND_SRC_ALPHA);
	shader.Set_Dst_Blend_Func(ShaderClass::DSTBLEND_ONE_MINUS_SRC_ALPHA);

#ifdef USE_NON_STENCIL_OCCLUSION
	for (i=0; i<MAX_PLAYER_COUNT; i++)
	{
		m_occludedMaterialPass[i]=NEW_REF(MaterialPassClass,());
		VertexMaterialClass * vmtl = NEW_REF(VertexMaterialClass,());
		vmtl->Set_Lighting(true);
		vmtl->Set_Ambient(0,0,0);	//we're only using emissive so kill all other lights.
		vmtl->Set_Diffuse(0,0,0);
		m_occludedMaterialPass[i]->Set_Material(vmtl);
		m_occludedMaterialPass[i]->Set_Shader(shader);
		vmtl->Release_Ref();	//material pass is holding the pointer so release ref.
	}
#else
	for (i=0; i<MAX_PLAYER_COUNT; i++)
		m_occludedMaterialPass[i]=nullptr;
#endif

}

//=============================================================================
// RTS3DScene::~RTS3DScene
//=============================================================================
/** */
//=============================================================================
RTS3DScene::~RTS3DScene()
{
	Int i=0;
	for (; i<LightEnvironmentClass::MAX_LIGHTS; i++)
	{
		REF_PTR_RELEASE(m_globalLight[i]);
		REF_PTR_RELEASE(m_infantryLight[i]);
	}

	REF_PTR_RELEASE(m_scratchLight);

	REF_PTR_RELEASE(m_shroudMaterialPass);

	REF_PTR_RELEASE(m_maskMaterialPass);

	REF_PTR_RELEASE(m_heatVisionMaterialPass);

	REF_PTR_RELEASE(m_heatVisionOnlyPass);

	delete [] m_translucentObjectsBuffer;
	delete [] m_nonOccludersOrOccludees;
	delete [] m_potentialOccludees;
	delete [] m_potentialOccluders;

	for (i=0; i<MAX_PLAYER_COUNT; i++)
	{
		REF_PTR_RELEASE(m_occludedMaterialPass[i]);
	}
}


void	RTS3DScene::setGlobalLight(LightClass *pLight, Int lightIndex)
{
	if (m_numGlobalLights < (lightIndex+1))
		m_numGlobalLights=(lightIndex+1);
	REF_PTR_SET(m_globalLight[lightIndex], pLight);
}

/**Find all objects which need to be drawn in a special way because they are occluded by other
objects.
@todo:  Need some kind of scene subdivision or find way to use Partition manger to speed up the ray
intersection tests.  Maybe truncate the ray to terrain length before using it?
*/
void RTS3DScene::flagOccludedObjects(CameraClass * camera)
{
	Vector3 camPosition=camera->Get_Position();

	//Find which objects are actually occluded
	RenderObjClass **occludee=m_potentialOccludees;
	LineSegClass lineseg;
	CastResultStruct result;
	Bool hit=FALSE;
	Vector3 newEndPoint;
	result.ComputeContactPoint=false;
	RayCollisionTestClass raytest(lineseg,&result,COLL_TYPE_ALL,false,false);
	raytest.CollisionType=COLL_TYPE_ALL;

	m_occludedObjectsCount=0;

	for (Int i=0; i<m_numPotentialOccludees; i++,occludee++)
	{
		raytest.Ray.Set(camPosition,(*occludee)->Get_Position());

		RenderObjClass **occluder=m_potentialOccluders;

		//Check this object against all other possible blocking objects
		for (Int j=0; j<m_numPotentialOccluders; j++,occluder++)
		{
			// Do a quick ray-sphere test (Graphics Gems I,  p388)
			RenderObjClass *robj=*occluder;

			const SphereClass *sphere = &robj->Get_Bounding_Sphere();

			// make a vector from the ray origin to the sphere center
			Vector3 sphere_vector(sphere->Center - raytest.Ray.Get_P0());

			// get the dot product between the sphere_vector and the ray vector
			Real Alpha = Vector3::Dot_Product(sphere_vector, raytest.Ray.Get_Dir());

			Real Beta = sphere->Radius * sphere->Radius - (Vector3::Dot_Product(sphere_vector, sphere_vector) - Alpha * Alpha);

			if(Beta < 0.0f)
				continue;	//no intersection

			//Do a more accurate test against object geometry
			if (robj->Cast_Ray(raytest))
			{
				//Found an object closer than last closest object
				//Adjust our results and refine search
				raytest.CollidedRenderObj = robj;
				hit=TRUE;
				//reset the result space for next test
				result.StartBad = false;
				result.Fraction = 1.0f;
				break;
			}
		}
		if (hit)
		{
			//occludee was blocked by something so flag it for custom rendering
			DrawableInfo *drawInfo=(DrawableInfo *)(*occludee)->Get_User_Data();
			drawInfo->m_flags |= DrawableInfo::ERF_IS_OCCLUDED;
			m_potentialOccludees[m_occludedObjectsCount++] = *occludee;
		}
	}
}

//=============================================================================
// RTS3DScene::castRay
//=============================================================================
/** Does a ray intersection test against objects in our scene.
	By default, it only tests objects determined to be visible to the user.
	Setting testAll forces it to test all objects in the scene.
	CollisionType is used as a mask to ignore certain types of objects.
 */
//=============================================================================
Bool RTS3DScene::castRay(RayCollisionTestClass & raytest, Bool testAll, Int collisionType)
{
// this shouldn't be necessary here, and would be an undesirable performance hit.
// if you ever add or modify code here, it MIGHT become necessary... so do so with caution. (srj)
//#ifdef DIRTY_CONDITION_FLAGS
//	StDrawableDirtyStuffLocker lockDirtyStuff;
//#endif

	//temporary results for each object tested
	CastResultStruct result;
	RayCollisionTestClass tempRayTest(raytest.Ray,&result);
	Vector3 newEndPoint;
	Bool hit=FALSE;

	tempRayTest.CollisionType = COLL_TYPE_ALL;
	//check if a mesh is translucent before colliding with it. Skips headlights, etc.
	tempRayTest.CheckTranslucent = true;

	RefRenderObjListIterator it(&RenderList);

	// select the first object
	it.First();

	while (!it.Is_Done())
	{
		// get the render object
		RenderObjClass * robj = it.Peek_Obj();
		it.Next();

		// only intersect if it was visible or if we must test all
		if(robj->Get_Collision_Type() & collisionType && (testAll || robj->Is_Really_Visible()))
		{
			// Do a quick ray-sphere test (Graphics Gems I,  p388)
			const SphereClass *sphere = &robj->Get_Bounding_Sphere();

			// make a vector from the ray origin to the sphere center
			Vector3 sphere_vector(sphere->Center - tempRayTest.Ray.Get_P0());

			// get the dot product between the sphere_vector and the ray vector
			Real Alpha = Vector3::Dot_Product(sphere_vector, tempRayTest.Ray.Get_Dir());

			Real Beta = sphere->Radius * sphere->Radius - (Vector3::Dot_Product(sphere_vector, sphere_vector) - Alpha * Alpha);

			if(Beta < 0.0f)
				continue;	//no intersection

			//Do a more accurate test against object geometry
			if (robj->Cast_Ray(tempRayTest))
			{
				//Found an object closer than last closest object
				//Adjust our results and refine search
				raytest.CollidedRenderObj = robj;
				hit=TRUE;
				//Refine search by making ray shorter
				tempRayTest.Ray.Compute_Point(tempRayTest.Result->Fraction,&newEndPoint);
				tempRayTest.Ray.Set(raytest.Ray.Get_P0(),newEndPoint);
				//intersection point is at the end of shortened ray, so adjust fraction to 1.0
				tempRayTest.Result->Fraction=1.0f;
			}
		}
	}

	//Store results of ray intersection test including a clipped ray that ends on object.
	raytest.Ray=tempRayTest.Ray;
	return hit;
}

//=============================================================================
// RTS3DScene::Visibility_Check
//=============================================================================
/** Custom visibility check method for the RTS3DScene, we can put optimized
  * culling methods in here */
//=============================================================================
void RTS3DScene::Visibility_Check(CameraClass * camera)
{
#ifdef DIRTY_CONDITION_FLAGS
	StDrawableDirtyStuffLocker lockDirtyStuff;
#endif

	RefRenderObjListIterator it(&RenderList);
	DrawableInfo *drawInfo = nullptr;
	Drawable	*draw = nullptr;
	RenderObjClass * robj;

	m_numPotentialOccluders=0;
	m_numPotentialOccludees=0;
	m_translucentObjectsCount=0;
	m_numNonOccluderOrOccludee=0;

	Int currentFrame = TheGameLogic ? TheGameLogic->getFrame() : 0;
	if (currentFrame <= TheGlobalData->m_defaultOcclusionDelay)
		currentFrame = TheGlobalData->m_defaultOcclusionDelay+1;	//make sure occlusion is enabled when game starts (frame 0).

	if (ShaderClass::Is_Backface_Culling_Inverted())
	{
		//we are rendering reflections
		///@todo: Have better flag to detect reflection pass

		// Loop over all top-level RenderObjects in this scene. If the bounding sphere is not in front
		// of all the frustum planes, it is invisible.
		for (it.First(); !it.Is_Done(); it.Next()) {

			robj = it.Peek_Obj();

			draw=nullptr;
			drawInfo = (DrawableInfo *)robj->Get_User_Data();
			if (drawInfo)
				draw=drawInfo->m_drawable;

			if( draw )
			{
				if (robj->Is_Force_Visible()) {
					robj->Set_Visible(true);
				} else {
					robj->Set_Visible(draw->getDrawsInMirror() && !camera->Cull_Sphere(robj->Get_Bounding_Sphere()));
				}
			}
			else
			{
				//perform normal culling on non-drawables
				if (robj->Is_Force_Visible()) {
					robj->Set_Visible(true);
				} else {
					robj->Set_Visible(!camera->Cull_Sphere(robj->Get_Bounding_Sphere()));
				}
			}
		}
	}
	else
	{

		// Loop over all top-level RenderObjects in this scene. If the bounding sphere is not in front
		// of all the frustum planes, it is invisible.
		for (it.First(); !it.Is_Done(); it.Next()) {

			robj = it.Peek_Obj();

			if (robj->Is_Force_Visible()) {
				robj->Set_Visible(true);
			} else if (robj->Is_Hidden()) {
				robj->Set_Visible(false);
			} else {

				bool isVisible=!camera->Cull_Sphere(robj->Get_Bounding_Sphere());

				if (isVisible)
				{
					//need to keep track of occluders and occludees for subsequent code.
					drawInfo = (DrawableInfo *)robj->Get_User_Data();
					if (drawInfo && (draw=drawInfo->m_drawable) != nullptr)
					{
						if (draw->isDrawableEffectivelyHidden() || draw->getFullyObscuredByShroud())
						{
							isVisible = FALSE;
						  robj->Set_Visible(isVisible);
            }
						//assume normal rendering.
						drawInfo->m_flags = DrawableInfo::ERF_IS_NORMAL;	//clear any rendering flags that may be in effect.

            if ( ! isVisible )
              continue;

						if (drawsTranslucent(draw, robj) && m_translucentObjectsCount < TheGlobalData->m_maxVisibleTranslucentObjects)
						{
							drawInfo->m_flags |= DrawableInfo::ERF_IS_TRANSLUCENT;
							m_translucentObjectsBuffer[m_translucentObjectsCount++] = robj;
						}
						if (TheGlobalData->m_enableBehindBuildingMarkers && TheGameLogic && TheGameLogic->getShowBehindBuildingMarkers())
						{
							const Bool isTranslucent = (drawInfo->m_flags & DrawableInfo::ERF_IS_TRANSLUCENT) != 0;
							//visible drawable. Check if it's either an occluder or occludee
							if (draw->isKindOf(KINDOF_STRUCTURE) && m_numPotentialOccluders < TheGlobalData->m_maxVisibleOccluderObjects)
							{
								//object which could occlude other objects that need to be visible.
								//Make sure this object is not translucent so it's not rendered twice (from m_potentialOccluders and m_translucentObjectsBuffer)
								if (!isTranslucent)
									m_potentialOccluders[m_numPotentialOccluders++]=robj;
								drawInfo->m_flags |= DrawableInfo::ERF_POTENTIAL_OCCLUDER;
							}
							else if (draw->getObject() &&
									(draw->isKindOf(KINDOF_SCORE) || draw->isKindOf(KINDOF_SCORE_CREATE) || draw->isKindOf(KINDOF_SCORE_DESTROY) || draw->isKindOf(KINDOF_MP_COUNT_FOR_VICTORY)) &&
									(draw->getObject()->getSafeOcclusionFrame()) <= currentFrame && m_numPotentialOccludees < TheGlobalData->m_maxVisibleOccludeeObjects)
							{
								//object which could be occluded but still needs to be visible.
								//We process translucent units twice (also in m_translucentObjectsBuffer) because we need to see them when occluded.
								m_potentialOccludees[m_numPotentialOccludees++]=robj;
								drawInfo->m_flags |= DrawableInfo::ERF_POTENTIAL_OCCLUDEE;
							}
							else if (drawInfo->m_flags == DrawableInfo::ERF_IS_NORMAL && m_numNonOccluderOrOccludee < TheGlobalData->m_maxVisibleNonOccluderOrOccludeeObjects)
							{
								//regular object with no custom effects but still needs to be delayed to get the occlusion feature to work correctly.
								//Make sure this object is not translucent so it's not rendered twice (from m_nonOccludersOrOccludees and m_translucentObjectsBuffer)
								if (!isTranslucent)
									m_nonOccludersOrOccludees[m_numNonOccluderOrOccludee++]=robj;
								drawInfo->m_flags |= DrawableInfo::ERF_IS_NON_OCCLUDER_OR_OCCLUDEE;
							}
						}
					}
				}

				robj->Set_Visible(isVisible);
			}

			///@todo: We're not using LOD yet so I disabled this code. MW
			// Also, should check how multiple passes (reflections) get along
			// with the LOD manager - we're rendering double the load it thinks we are.
			// Prepare visible objects for LOD:
			//	if (robj->Is_Really_Visible()) {
			//			robj->Prepare_LOD(*camera);
			//		}
		}
	}

   Visibility_Checked = true;
}

//============================================================================
// RTS3DScene::renderSingleDrawable
//=============================================================================
/** Renders a single drawable entity. */
//=============================================================================
void RTS3DScene::renderSpecificDrawables(RenderInfoClass &rinfo, Int numDrawable, Drawable **theDrawables)
{
#ifdef DIRTY_CONDITION_FLAGS
	StDrawableDirtyStuffLocker lockDirtyStuff;
#endif
	const Int localPlayerIndex = rts::getObservedOrLocalPlayerIndex_Safe();
	RefRenderObjListIterator it(&UpdateList);
	// loop through all render objects in the list:
	for (it.First(&RenderList); !it.Is_Done();)
	{
		RenderObjClass *robj;
		// get the render object
		robj = it.Peek_Obj();

		it.Next();	//advance to next object in case this one gets deleted during renderOneObject().

		DrawableInfo *drawInfo = (DrawableInfo *)robj->Get_User_Data();
		Drawable *draw=nullptr;
		if (drawInfo)
			draw = drawInfo->m_drawable;
		if (!draw) continue;
		Bool match = false;
		for (Int i = 0; i<numDrawable; i++) {
			if (theDrawables[i] == draw) {
				match = true;
				break;
			}
		}
		if (match) {
			renderOneObject(rinfo, robj, localPlayerIndex);
		}
	}
}

//============================================================================
// RTS3DScene::renderOneObject
//=============================================================================
/** Renders a single drawable entity. */
//=============================================================================
void RTS3DScene::renderOneObject(RenderInfoClass &rinfo, RenderObjClass *robj, Int localPlayerIndex)
{
	Drawable *draw = nullptr;
	DrawableInfo *drawInfo = nullptr;
	Bool drawableHidden=FALSE;
	Object* obj = nullptr;
	ObjectShroudStatus ss=OBJECTSHROUD_INVALID;
	Bool doExtraMaterialPop=FALSE;
	Bool doExtraFlagsPop=FALSE;
	LightClass **sceneLights=m_globalLight;

	if (robj->Class_ID() == RenderObjClass::CLASSID_IMAGE3D	)
	{
		robj->Render(rinfo);	//notify decals system that this track is visible
		return;	//decals are not lit by this system yet so skip rest of lighting
	}

	LightEnvironmentClass lightEnv;
	SphereClass sph = robj->Get_Bounding_Sphere();
	drawInfo = (DrawableInfo *)robj->Get_User_Data();
	if (drawInfo)
	{
		draw = drawInfo->m_drawable;
		//If we have a drawInfo but not drawable, we must be dealing with
		//a ghost object which is always fogged.
		if (!draw)
			ss = OBJECTSHROUD_FOGGED;
	}

	// all this ambient business no longer handles the tinting and flashing stuff,
	// but it does still light the drawable explicitly, and can be fudged like this
	// infantry test does, here...
	// the tint has been delegated to the getTint() stuff, below... MLorenzen
	Vector3 ambient = Get_Ambient_Light();
	if (draw && (drawableHidden=draw->isDrawableEffectivelyHidden()) != TRUE)
	{
#ifdef NOT_IN_USE
		const Vector3* drawAmbient = draw->getAmbientLight();
		if (drawAmbient)
			ambient.Add(ambient, *drawAmbient, &ambient);
#endif
		obj = draw->getObject();
		if (obj) {
			ss = obj->getShroudedStatus(localPlayerIndex);
			// For objects like planes, that pop out of the shroud, fire, then head back,
			// we keep drawing them for 2 seconds after they return to the fogged area,
			// so the player can see them and missiles chasing them.  jba.
			if (ss == OBJECTSHROUD_CLEAR) {
				draw->setShroudClearFrame(TheGameLogic->getFrame());
			}	else if (ss >= OBJECTSHROUD_FOGGED && draw->getShroudClearFrame() != InvalidShroudClearFrame) {
				UnsignedInt limit = 2*LOGICFRAMES_PER_SECOND;
				if (obj->isEffectivelyDead()) {
					limit += 3*LOGICFRAMES_PER_SECOND;
				}
				if (TheGameLogic->getFrame() < limit + draw->getShroudClearFrame()) {
					// It's been less than 2 seconds since we could see them clear, so keep showing them.
					ss = OBJECTSHROUD_PARTIAL_CLEAR;
				}
			}
 			if (!robj->Peek_Scene())
 				return;	//this object was removed by the getShroudedStatus() call.
		}
		else
		{
			//drawable with no object so no way to know if it's shrouded.
			ss = OBJECTSHROUD_CLEAR;	//assume not shrouded/fogged.
			//Check to see if there is another unrelated object which controls the shroud status
			//(Hack for prison camps which contain enemy prisoner drawables)
			if (drawInfo->m_shroudStatusObjectID != INVALID_ID)
			{
				Object *shroudObject=TheGameLogic->findObjectByID(drawInfo->m_shroudStatusObjectID);
				if (shroudObject && shroudObject->getShroudedStatus(localPlayerIndex) >= OBJECTSHROUD_FOGGED)
					ss = OBJECTSHROUD_SHROUDED;	//we will assume that drawables without objects are 'particle' like and therefore don't need drawing if fogged/shrouded.
			}
		}

		if (draw->isKindOf(KINDOF_INFANTRY))
		{
			//ambient = m_infantryAmbient;  //has no effect - see comment on m_infantryAmbient
			sceneLights = m_infantryLight;
		}

		lightEnv.Reset(sph.Center, ambient);


		// HANDLE THE SPECIAL DRAWABLE-LEVEL COLORING SETTINGS FIRST

		const Vector3 *tintColor = nullptr;
		const Vector3 *selectionColor = nullptr;

		tintColor			 = draw->getTintColor();
		selectionColor = draw->getSelectionColor();

		if ( tintColor || selectionColor )
		{
			Vector3 sumTint, temp, restore;

			sumTint.Set(0,0,0);

			if (tintColor)
				Vector3::Add(sumTint, *tintColor, &sumTint);
			if (selectionColor)
				Vector3::Add(sumTint, *selectionColor, &sumTint);

			for (Int globalLightIndex = 0; globalLightIndex < m_numGlobalLights; globalLightIndex++)
			{
				sceneLights[globalLightIndex]->Get_Diffuse( &temp );
				restore = temp;

				Vector3::Add(temp, sumTint, &temp);

				sceneLights[globalLightIndex]->Set_Diffuse( temp );
				lightEnv.Add_Light(*sceneLights[globalLightIndex]);
				sceneLights[globalLightIndex]->Set_Diffuse( restore );

			}

			temp = lightEnv.Get_Equivalent_Ambient();
			Vector3::Add(sumTint, temp, &temp );

			lightEnv.Set_Output_Ambient( temp );

		}
		else // no funny coloring going on, so just add the lights normally
		{
			for (Int globalLightIndex = 0; globalLightIndex < m_numGlobalLights; globalLightIndex++)
			{
				lightEnv.Add_Light(*sceneLights[globalLightIndex]);
			}
		}

		//Apply custom render pass for any drawables with heatvision enabled
		if (draw->getSecondMaterialPassOpacity() != 0 )
		{
			rinfo.materialPassEmissiveOverride = draw->getSecondMaterialPassOpacity();

      //if ( draw->testTintStatus( TINT_STATUS_FRENZY ) )
      //{
			//	rinfo.Push_Material_Pass(m_heatVisionMaterialPass);
      //}
			//else
      if (draw->getStealthLook() == STEALTHLOOK_VISIBLE_DETECTED )
			{
			  rinfo.materialPassEmissiveOverride = draw->getSecondMaterialPassOpacity();
				// THIS WILL EXPLICITLY SKIP THE FIRST PASS SO THAT HEATVISION ONLY WILL RENDER
				rinfo.Push_Override_Flags(RenderInfoClass::RINFO_OVERRIDE_ADDITIONAL_PASSES_ONLY);
				rinfo.Push_Material_Pass(m_heatVisionOnlyPass);
        doExtraFlagsPop = TRUE;
			}
			else
			{
				//THIS CALLS FOR THE HEATVISION TO RENDER
			  rinfo.materialPassEmissiveOverride = draw->getSecondMaterialPassOpacity();
				rinfo.Push_Material_Pass(m_heatVisionMaterialPass);
			}

			doExtraMaterialPop = TRUE;
		}
	}
	else
	{
		//either no drawable or it is hidden
		if (drawableHidden)
			return;	//don't bother with anything else

		//Render object without a drawable.  Must be either some fluff/debug object or a ghostObject.
		if (ss == OBJECTSHROUD_FOGGED)
		{
			//Must be ghost object because we don't fog normal things.  Fogged objects always have a predefined
			//lighting environment applied which emulates the look of fog.
			rinfo.light_environment = &m_foggedLightEnv;
			robj->Render(rinfo);
			rinfo.light_environment = nullptr;
			return;
		}
		else
		{
			lightEnv.Reset(sph.Center, ambient);
			for (Int globalLightIndex = 0; globalLightIndex < m_numGlobalLights; globalLightIndex++)
				lightEnv.Add_Light(*m_globalLight[globalLightIndex]);
		}
	}

	if (!drawableHidden)
	{
		//standard scene lights
		RefRenderObjListIterator it2(&LightList);
		for (it2.First(); !it2.Is_Done(); it2.Next())
		{
			LightClass *pLight = (LightClass*)it2.Peek_Obj();
			SphereClass lSph = pLight->Get_Bounding_Sphere();
			Bool cull = (pLight->Get_Type() == LightClass::POINT && !Spheres_Intersect(sph, lSph));
			if (!cull) {
				lightEnv.Add_Light(*pLight);
			}
		}

    if( draw && draw->getReceivesDynamicLights() )
    {
		  // dynamic lights
		  RefRenderObjListIterator dynaLightIt(&m_dynamicLightList);
		  for (dynaLightIt.First(); !dynaLightIt.Is_Done(); dynaLightIt.Next())
		  {
			  W3DDynamicLight* pDyna = (W3DDynamicLight*)dynaLightIt.Peek_Obj();
			  if (!pDyna->isEnabled()) {
				  continue;
			  }
			  SphereClass lSph = pDyna->Get_Bounding_Sphere();
			  if (pDyna->Get_Type() == LightClass::POINT && !Spheres_Intersect(sph, lSph)) {
				  continue;
			  }
			  lightEnv.Add_Light(*(LightClass*)dynaLightIt.Peek_Obj());
		  }
    }

		lightEnv.Pre_Render_Update(rinfo.Camera.Get_Transform());
		rinfo.light_environment = &lightEnv;

		if (drawInfo)
		{
#if ENABLE_CONFIGURABLE_SHROUD
			if (!TheGlobalData->m_shroudOn)
				ss = OBJECTSHROUD_CLEAR;
#endif

			if (m_customPassMode == SCENE_PASS_DEFAULT)
			{
				if (ss <= OBJECTSHROUD_CLEAR)
				{
					robj->Render(rinfo);
				}
				else
				{
					rinfo.Push_Material_Pass(m_shroudMaterialPass);
					robj->Render(rinfo);
					rinfo.Pop_Material_Pass();
				}
			}
			else if (m_maskMaterialPass)
			{
				rinfo.Push_Material_Pass(m_maskMaterialPass);
				rinfo.Push_Override_Flags(RenderInfoClass::RINFO_OVERRIDE_ADDITIONAL_PASSES_ONLY);
				robj->Render(rinfo);
				rinfo.Pop_Override_Flags();
				rinfo.Pop_Material_Pass();
			}
		}
		else
		{
			robj->Render(rinfo);
		}
	}

	rinfo.light_environment = nullptr;
	if (doExtraMaterialPop)	//check if there is an extra material on the stack from the added material effect.
		rinfo.Pop_Material_Pass();
	if (doExtraFlagsPop)
		rinfo.Pop_Override_Flags();	//flags used to disable base pass and only render custom heat vision pass.
}

//DECLARE_PERF_TIMER(translucentRender)

/**Draw everything that was submitted from this scene*/
void RTS3DScene::Flush(RenderInfoClass & rinfo)
{
	// TheSuperHackers @bugfix Now always prepares shadows to guarantee correct state before doing any
	// shadow draw calls. Originally just drawing shadows for trees would not properly prepare shadows.
	PrepareShadows();

#ifdef RTS_RENDERER_D3D9
	// Tiberium Project @feature With C&C4's shadow map the lighting passes shade everything; Zero
	// Hour's own decal and stencil shadows stay off, and nothing of theirs draws into the map
	const Bool zhShadows = !Sage2ShadowClass::Is_Rendering() && !Sage2ShadowClass::Is_Available();
#else
	const Bool zhShadows = TRUE;
#endif
	//don't draw shadows in this mode because they interfere with destination alpha or are invisible (wireframe)
	if (m_customPassMode == SCENE_PASS_DEFAULT && Get_Extra_Pass_Polygon_Mode() == EXTRA_PASS_DISABLE)
	{
		if (zhShadows)
			DoShadows(rinfo, false);	//draw all non-stencil shadows (decals) since they fall under other objects.
#ifdef RTS_RENDERER_D3D9
		else if (!Sage2ShadowClass::Is_Rendering())
			DoDecals(rinfo);	// Tiberium Project @bugfix the ground decals still draw under C&C4's shadow map
#endif
	}

#ifdef RTS_RENDERER_D3D9
	if (!Sage2ShadowClass::Is_Rendering())
		D3D8On9_Set_Draw_Phase("opaque objects");	// Tiberium Project @feature draw statistics
#endif
	TheDX8MeshRenderer.Flush();	//draw all non-translucent objects.

	//draw all non-translucent objects which were separated because they are hidden and need custom rendering.
#ifdef USE_NON_STENCIL_OCCLUSION
	flushOccludedObjects(rinfo);
#else
	if (DX8Wrapper::Has_Stencil())
		flushOccludedObjectsIntoStencil(rinfo);
#endif

	// (gth) CNC3 Flush the shader meshes
	SHD_FLUSH;

	// Draw the trees last so they alpha blend onto everything correctly.
#ifdef RTS_RENDERER_D3D9
	if (!Sage2ShadowClass::Is_Rendering())
		D3D8On9_Set_Draw_Phase("trees");
#endif
	DoTrees(rinfo);

#ifdef RTS_RENDERER_D3D9
	// Tiberium Project @feature the opaque scene is drawn (the ground, the objects, the trees): its
	// ambient occlusion goes onto it before the water, the shadows' decals and everything translucent
	if (m_customPassMode == SCENE_PASS_DEFAULT && Get_Extra_Pass_Polygon_Mode() == EXTRA_PASS_DISABLE
		&& !Sage2ShadowClass::Is_Rendering() && !ShaderClass::Is_Backface_Culling_Inverted())
		Sage2SSAOClass::Apply();
#endif

	//don't draw shadows in this mode because they interfere with destination alpha
	if (zhShadows && m_customPassMode == SCENE_PASS_DEFAULT && Get_Extra_Pass_Polygon_Mode() == EXTRA_PASS_DISABLE)
		DoShadows(rinfo, true);	//draw all stencil shadows

#ifdef RTS_RENDERER_D3D9
	if (!Sage2ShadowClass::Is_Rendering())
		D3D8On9_Set_Draw_Phase("water and sorted lists");
#endif
	WW3D::Render_And_Clear_Static_Sort_Lists(rinfo);	//draws things like water

	if (m_customPassMode == SCENE_PASS_DEFAULT && Get_Extra_Pass_Polygon_Mode() == EXTRA_PASS_DISABLE)
	{
#ifdef RTS_RENDERER_D3D9
		if (!Sage2ShadowClass::Is_Rendering())
			D3D8On9_Set_Draw_Phase("translucent objects");
#endif
		flushTranslucentObjects(rinfo);	//draw all translucent meshes which don't need per-polygon sorting.
	}

	{
		//USE_PERF_TIMER(translucentRender)

		//don't draw transparent in this mode because they interfere with destination alpha
		if (m_customPassMode == SCENE_PASS_DEFAULT && Get_Extra_Pass_Polygon_Mode() == EXTRA_PASS_DISABLE
#ifdef RTS_RENDERER_D3D9
			&& !Sage2ShadowClass::Is_Rendering()	// Tiberium Project: particles cast no shadow
#endif
			)
			DoParticles(rinfo);	//queue up particles for rendering.

#ifdef RTS_RENDERER_D3D9
		if (!Sage2ShadowClass::Is_Rendering())
			D3D8On9_Set_Draw_Phase("particles and sorted polygons");
#endif
		SortingRendererClass::Flush();	//draw sorted translucent polygons like particles.
	}
#ifdef RTS_RENDERER_D3D9
	// Tiberium Project @feature C&C4's shroud, over the finished scene, its particles included (C&C4 draws
	// it after its particles and effects, before its post effects)
	if (m_customPassMode == SCENE_PASS_DEFAULT && Get_Extra_Pass_Polygon_Mode() == EXTRA_PASS_DISABLE
		&& !Sage2ShadowClass::Is_Rendering() && !ShaderClass::Is_Backface_Culling_Inverted())
	{
		const bool shroudDrawn = Sage2ShroudClass::Apply(rinfo.Camera);
		// Tiberium Project @feature C&C4's distortion pass, after its shroud and before its post effects, with the heat
		// effects (Zero Hour's setting for its own heat haze): the models' distortion meshes, its distortion particles,
		// the distortion lasers and the shroud's edges bend what is behind them
		if (TheGlobalData != nullptr && TheGlobalData->m_useHeatEffects && !TheGlobalData->m_headless && Sage2DistortionClass::Is_Enabled())
		{
			W3DParticleSystemManager* particles = static_cast<W3DParticleSystemManager*>(TheParticleSystemManager);
			const bool particlesInView = particles != nullptr && particles->hasDistortionInView();
			const bool shroudEdges = shroudDrawn && Sage2ShroudClass::Has_Distortion();
			const bool lasers = W3DLaserDraw::hasDistortionToDraw() != FALSE;
			const bool meshes = W3DModelDraw::hasDistortionToDraw() != FALSE;
			if ((particlesInView || lasers || meshes || shroudEdges) && Sage2DistortionClass::Begin(rinfo.Camera))
			{
				if (meshes)
					W3DModelDraw::renderDistortion();
				if (particlesInView)
					particles->renderDistortion();
				if (lasers)
					W3DLaserDraw::renderDistortion();
				if (shroudEdges)
					Sage2ShroudClass::Draw_Distortion();
				Sage2DistortionClass::End();
			}
		}
		W3DModelDraw::endDistortionFrame();	// Tiberium Project @feature (the draws drawn this frame)
	}
#endif
#ifdef RTS_RENDERER_D3D9
	// Tiberium Project @feature C&C4's selection outline, over the finished scene
	if (m_customPassMode == SCENE_PASS_DEFAULT && Get_Extra_Pass_Polygon_Mode() == EXTRA_PASS_DISABLE
		&& !Sage2ShadowClass::Is_Rendering() && !ShaderClass::Is_Backface_Culling_Inverted())
		drawOutlines(rinfo);
#endif
	TheDX8MeshRenderer.Clear_Pending_Delete_Lists();
}

#ifdef RTS_RENDERER_D3D9
//=============================================================================
/** Tiberium Project @feature which outline a drawable takes (Sage2OutlineClass's kinds): selected, or
	* under the cursor (one's own, or an enemy). A soldier of a squad goes with its squad. */
//=============================================================================
static Int outlineKind(const Drawable *draw, const Player *localPlayer, DrawableID hovered)
{
	const Object *obj = draw->getObject();
	if (obj == nullptr || obj->isEffectivelyDead())
		return Sage2OutlineClass::KIND_NONE;
	const Object *standIn = SquadMemberUpdate::getSelectionStandIn( obj );
	const Drawable *picked = standIn->getDrawable() != nullptr ? standIn->getDrawable() : draw;
	// Tiberium Project @feature what an aimed power would reach: C&C4's red, over the selection's green (the 21 Nov Nod
	// recording, 12:35)
	if (TheInGameUI->isAimedPowerTarget(obj->getID()))
		return Sage2OutlineClass::KIND_HOVER_ATTACK;
	if (picked->isSelected() || draw->isSelected())
		return Sage2OutlineClass::KIND_SELECTED;
	if (hovered == INVALID_DRAWABLE_ID || (picked->getID() != hovered && draw->getID() != hovered) || localPlayer == nullptr)
		return Sage2OutlineClass::KIND_NONE;
	if (standIn->getControllingPlayer() == localPlayer)
		return Sage2OutlineClass::KIND_HOVER_SELECT;
	if (localPlayer->getRelationship(standIn->getTeam()) == ENEMIES)
		return Sage2OutlineClass::KIND_HOVER_ATTACK;
	return Sage2OutlineClass::KIND_NONE;
}

//=============================================================================
/** Tiberium Project @feature C&C4's selection outline (TiberiumGameData SelectionOutline): what is selected,
	* and what is under the cursor, marked by kind where it is seen, then outlined (Sage2OutlineClass).
	* Drawing only. */
//=============================================================================
void RTS3DScene::drawOutlines(RenderInfoClass & rinfo)
{
	if (!TheGlobalData->m_selectionOutline || TheInGameUI == nullptr || ThePlayerList == nullptr || m_drawTerrainOnly)
		return;
	const Player *localPlayer = ThePlayerList->getLocalPlayer();
	const DrawableID hovered = TheInGameUI->getMousedOverDrawableID();
	unsigned kinds = 0;
	Bool marking = FALSE;
	RefRenderObjListIterator it(&RenderList);
	for (it.First(); !it.Is_Done(); it.Next())
	{
		RenderObjClass *robj = it.Peek_Obj();
		if (robj->Class_ID() == RenderObjClass::CLASSID_TILEMAP || !robj->Is_Really_Visible())
			continue;
		const DrawableInfo *drawInfo = (const DrawableInfo *)robj->Get_User_Data();
		const Drawable *draw = drawInfo != nullptr ? drawInfo->m_drawable : nullptr;
		if (draw == nullptr || draw->isDrawableEffectivelyHidden())
			continue;
		const Int kind = outlineKind(draw, localPlayer, hovered);
		if (kind == Sage2OutlineClass::KIND_NONE)
			continue;
		if (!marking)
		{
			if (!Sage2OutlineClass::Begin_Marking(rinfo.Camera))
				return;
			marking = TRUE;
		}
		Sage2OutlineClass::Mark(robj, kind);
		kinds |= 1u << kind;
	}
	if (!marking)
		return;
	// the colours: the mod's, else C&C4's (green; Red Alert 3's yellow under its look), white and red
	float colors[Sage2OutlineClass::KIND_COUNT][3] = { { 0.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 1.0f, 1.0f, 1.0f }, { 1.0f, 0.0f, 0.0f } };
	if (Sage2LightingClass::Is_RA3_Look())
		colors[Sage2OutlineClass::KIND_SELECTED][0] = 1.0f;
	const Color custom[Sage2OutlineClass::KIND_COUNT] = { 0, TheGlobalData->m_selectionOutlineColor,
		TheGlobalData->m_hoverSelectOutlineColor, TheGlobalData->m_hoverAttackOutlineColor };
	for (Int k = Sage2OutlineClass::KIND_SELECTED; k < Sage2OutlineClass::KIND_COUNT; ++k)
	{
		if (custom[k] == 0)
			continue;
		colors[k][0] = ((custom[k] >> 16) & 0xFF) / 255.0f;
		colors[k][1] = ((custom[k] >> 8) & 0xFF) / 255.0f;
		colors[k][2] = (custom[k] & 0xFF) / 255.0f;
	}
	Sage2OutlineClass::End_Marking(colors, kinds, TheGlobalData->m_selectionOutlineIntensity);
}
#endif

/**Generate a predefined light environment(s) that will be applied to many objects.  Useful for things like totally fogged
objects and most generic map objects that are not lit by dynamic lights.*/
void RTS3DScene::updateFixedLightEnvironments(RenderInfoClass & rinfo)
{
	//Figure out how dimly lit fogged objects should be compared to fully lit.
	Real foggedLightFrac = (Real)TheGlobalData->m_fogAlpha/(Real)TheGlobalData->m_clearAlpha;
#ifdef RTS_RENDERER_D3D9
	// Tiberium Project @feature C&C4's shroud, drawn over the scene, darkens the fogged ghosts with the
	// ground under them: lit as anything else, they are not darkened twice
	if (TheTerrainRenderObject && TheTerrainRenderObject->getShroud() && TheTerrainRenderObject->getShroud()->isDrawnOverScene())
		foggedLightFrac = 1.0f;
#endif
	Real infantryLightScale;
	if( TheGlobalData->m_scriptOverrideInfantryLightScale != -1.0f )
		infantryLightScale = TheGlobalData->m_scriptOverrideInfantryLightScale;
	else
		infantryLightScale = TheGlobalData->m_infantryLightScale[TheGlobalData->m_timeOfDay];

	//Generate the default light environment
	m_defaultLightEnv.Reset(Vector3(0,0,0), Get_Ambient_Light());
	m_foggedLightEnv.Reset(Vector3(0,0,0), Get_Ambient_Light()*foggedLightFrac);

	Vector3 oldDiffuse, oldAmbient;
	for (Int globalLightIndex = 0; globalLightIndex < m_numGlobalLights; globalLightIndex++)
	{
		m_defaultLightEnv.Add_Light(*m_globalLight[globalLightIndex]);
		//copy default lighting for infantry so we can tweak it.
		*m_infantryLight[globalLightIndex]=*m_globalLight[globalLightIndex];
		m_infantryLight[globalLightIndex]->Set_Transform(m_globalLight[globalLightIndex]->Get_Transform());

		m_globalLight[globalLightIndex]->Get_Diffuse(&oldDiffuse);
		m_globalLight[globalLightIndex]->Get_Ambient(&oldAmbient);
    oldDiffuse *= infantryLightScale;
    oldAmbient *= infantryLightScale;
    static Vector3 id (1.0f, 1.0f, 1.0f);
    oldDiffuse.Cap_Absolute_To(id);
    oldAmbient.Cap_Absolute_To(id);
		m_infantryLight[globalLightIndex]->Set_Ambient(oldAmbient);//CLAMPED
		m_infantryLight[globalLightIndex]->Set_Diffuse(oldDiffuse);//CLAMPED

		//copy the normal light for fog so we can modify it
		m_scratchLight->Set_Transform(m_globalLight[globalLightIndex]->Get_Transform());
		//modify light with attenuated value to adjust for fog.
		m_globalLight[globalLightIndex]->Get_Diffuse(&oldDiffuse);
		m_scratchLight->Set_Diffuse(oldDiffuse*foggedLightFrac);
		m_globalLight[globalLightIndex]->Get_Ambient(&oldAmbient);
		m_scratchLight->Set_Ambient(oldAmbient*foggedLightFrac);
		m_foggedLightEnv.Add_Light(*m_scratchLight);
	}

	m_defaultLightEnv.Pre_Render_Update(rinfo.Camera.Get_Transform());
	m_foggedLightEnv.Pre_Render_Update(rinfo.Camera.Get_Transform());

	m_infantryAmbient = Get_Ambient_Light();// * infantryLightScale;	//for now don't adjust ambient so that we don't lose directional lighting.
}

/**Generate custom rendering passes for each potential player color.  This is currently only used
to render occluded objects using the color of the player*/
void RTS3DScene::updatePlayerColorPasses()
{
#ifdef USE_NON_STENCIL_OCCLUSION
	Vector3 hsv,rgb;

	if (TheGlobalData->m_enableBehindBuildingMarkers && TheGameLogic->getShowBehindBuildingMarkers())
	{
		Int numPlayers=ThePlayerList->getPlayerCount();

		for (Int i=0; i<numPlayers; i++)
		{	Player *player=ThePlayerList->getNthPlayer(i);
			Int playerIndex=player->getPlayerIndex();
			Real red,green,blue,alpha;
			GameGetColorComponentsReal(player->getPlayerColor(),&red,&green,&blue,&alpha);
			RGB_To_HSV(hsv,Vector3(red,green,blue));
			hsv.Z*=TheGlobalData->m_occludedLuminanceScale;
			HSV_To_RGB(rgb,hsv);
			VertexMaterialClass *vmat=m_occludedMaterialPass[playerIndex]->Peek_Material();
			vmat->Set_Emissive(rgb);
		}
	}
#endif
}

#define ZBias 0.0001f

//DECLARE_PERF_TIMER(NonTerrainRender)
void RTS3DScene::Render(RenderInfoClass & rinfo)
{
	//USE_PERF_TIMER(NonTerrainRender)
	DX8Wrapper::Set_Fog(FogEnabled, FogColor, FogStart, FogEnd);

	//Override the behind building selection if it's not available on current hardware (needs stencil).
	TheWritableGlobalData->m_enableBehindBuildingMarkers = TheWritableGlobalData->m_enableBehindBuildingMarkers && DX8Wrapper::Has_Stencil();

	if (Get_Extra_Pass_Polygon_Mode() == EXTRA_PASS_DISABLE)
	{
		if (m_customPassMode == SCENE_PASS_DEFAULT)
		{
			//Regular rendering pass with no effects
			updatePlayerColorPasses();///@todo: this probably doesn't need to be done each frame.
			updateFixedLightEnvironments(rinfo);
			Customized_Render(rinfo);
			Flush(rinfo);
		}
		else if (m_customPassMode == SCENE_PASS_ALPHA_MASK)
		{
			//a projected alpha texture which will later be used to determine where
			//wireframe should be visible.
			///@todo: Clearing to black may not be needed if the scene already did the clear.
			DX8Wrapper::Set_DX8_Render_State(D3DRS_COLORWRITEENABLE,D3DCOLORWRITEENABLE_ALPHA);
			DX8Wrapper::Set_DX8_Render_State (D3DRS_ZBIAS, 0);
			//Since all objects will be rendered with same material, disable resetting until all are done.
			m_maskMaterialPass->setAllowUninstall(FALSE);

			Customized_Render(rinfo);	//render mask into alpha channel and fill z-buffer with depth values.
			Flush(rinfo);
			m_maskMaterialPass->setAllowUninstall(TRUE);
			m_maskMaterialPass->UnInstall_Materials();

			DX8Wrapper::Set_DX8_Render_State(D3DRS_COLORWRITEENABLE,D3DCOLORWRITEENABLE_BLUE|D3DCOLORWRITEENABLE_GREEN|D3DCOLORWRITEENABLE_RED);

			ShaderClass::Invalidate();
		}
	}
	else
	{
		Bool old_enable=WW3D::Is_Texturing_Enabled();
		if (Get_Extra_Pass_Polygon_Mode() == EXTRA_PASS_CLEAR_LINE)
		{
			//render scene with solid black color but have destination alpha store
			//a projected alpha texture which will later be used to determine where
			//wireframe should be visible.
			///@todo: Clearing to black may not be needed if the scene already did the clear.
			DX8Wrapper::Clear(true, false, Vector3(0.0f,0.0f,0.0f),1.0f);	// Clear color but not z
			DX8Wrapper::Set_DX8_Render_State(D3DRS_COLORWRITEENABLE,D3DCOLORWRITEENABLE_ALPHA);
			DX8Wrapper::Set_DX8_Render_State (D3DRS_ZBIAS, 0);

			//We're only filling the z-buffer so ignore normal textures and state changes to speed things up.
			m_customPassMode = SCENE_PASS_ALPHA_MASK;
			m_maskMaterialPass->setAllowUninstall(FALSE);

			Customized_Render(rinfo);	//render mask into alpha channel and fill z-buffer with depth values.
			Flush(rinfo);

			m_maskMaterialPass->setAllowUninstall(TRUE);
			m_maskMaterialPass->UnInstall_Materials();

			DX8Wrapper::Set_DX8_Render_State(D3DRS_COLORWRITEENABLE,D3DCOLORWRITEENABLE_BLUE|D3DCOLORWRITEENABLE_GREEN|D3DCOLORWRITEENABLE_RED);
			WW3D::Enable_Coloring(0xff008000);
			WW3D::Enable_Texturing(false);
			DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE,D3DFILL_WIREFRAME);

			//Move maximum z-buffer value in a little to shift all z-values closer
			//and thus forcing line to appear on top of previous pass.
			Real nearZ,farZ;
			rinfo.Camera.Get_Zbuffer_Range(nearZ, farZ);
			rinfo.Camera.Set_Zbuffer_Range(nearZ, farZ-ZBias);
			rinfo.Camera.Apply();

//			DX8Wrapper::Set_DX8_Render_State (D3DRS_ZBIAS, 4);
			Customized_Render(rinfo);	//render wireframe where z-test passes
			Flush(rinfo);
			DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE,D3DFILL_SOLID);

			rinfo.Camera.Set_Zbuffer_Range(nearZ, farZ);
			rinfo.Camera.Apply();

//			DX8Wrapper::Set_DX8_Render_State (D3DRS_ZBIAS, 0);
			WW3D::Enable_Texturing(old_enable);
			WW3D::Enable_Coloring(0);

			ShaderClass::Invalidate();
		}
		else
		{
			//old W3D custom rendering code.

			//Disable writes to color buffer to save memory bandwidth - we only need Z.
			DX8Wrapper::Set_DX8_Render_State(D3DRS_COLORWRITEENABLE,0);
			DX8Wrapper::Set_DX8_Render_State (D3DRS_ZBIAS, 0);
			Customized_Render(rinfo);
			Flush(rinfo);
			//Re-enable writes to color buffer.
			DX8Wrapper::Set_DX8_Render_State(D3DRS_COLORWRITEENABLE,D3DCOLORWRITEENABLE_BLUE|D3DCOLORWRITEENABLE_GREEN|D3DCOLORWRITEENABLE_RED);

			switch (Get_Extra_Pass_Polygon_Mode()) {
			case EXTRA_PASS_LINE:
				WW3D::Enable_Texturing(false);
				DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE,D3DFILL_WIREFRAME);
				DX8Wrapper::Set_DX8_Render_State (D3DRS_ZBIAS, 7);
				Customized_Render(rinfo);
				break;
			case EXTRA_PASS_CLEAR_LINE:
				DX8Wrapper::Clear(true, false, Vector3(0.0f,0.0f,0.0f), 0.0f);	// Clear color but not z
				WW3D::Enable_Texturing(false);
				WW3D::Enable_Coloring(0xff008000);
				DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE,D3DFILL_WIREFRAME);
				DX8Wrapper::Set_DX8_Render_State (D3DRS_ZBIAS, 7);
				Customized_Render(rinfo);
				break;
			}
			Flush(rinfo);
			DX8Wrapper::Set_DX8_Render_State(D3DRS_FILLMODE,D3DFILL_SOLID);
			DX8Wrapper::Set_DX8_Render_State (D3DRS_ZBIAS, 0);
			WW3D::Enable_Texturing(old_enable);
			WW3D::Enable_Coloring(0);
			ShaderClass::Invalidate();
		}
	}
}

//=============================================================================
// RTS3DScene::Customized_Renderer
//=============================================================================
/** Custom render method for the RTS3DScene, custom render properties for our
  * particular game go here */
//=============================================================================
void RTS3DScene::Customized_Render( RenderInfoClass &rinfo )
{
#ifdef RTS_RENDERER_D3D9
	if (!Sage2ShadowClass::Is_Rendering())
		D3D8On9_Set_Draw_Phase("terrain and scene list");	// Tiberium Project @feature draw statistics
#endif
#ifdef DIRTY_CONDITION_FLAGS
	StDrawableDirtyStuffLocker lockDirtyStuff;
#endif

	RenderObjClass *terrainObject=nullptr,*robj;
	m_translucentObjectsCount = 0;	//start of new frame so no translucent objects
	m_occludedObjectsCount = 0;

	const Int localPlayerIndex = rts::getObservedOrLocalPlayerIndex_Safe();

#define USE_LIGHT_ENV 1

   if (!Visibility_Checked) {
      // set the visibility bit in all render objects in all layers.
	   Visibility_Check(&rinfo.Camera);
#ifdef USE_NON_STENCIL_OCCLUSION
	   flagOccludedObjects(&rinfo.Camera);
#endif
   }
   Visibility_Checked = false;


	RefRenderObjListIterator it(&UpdateList);
	// allow all objects in the update list to do their "every frame" processing
	for (it.First(); !it.Is_Done(); it.Next()) {
		RenderObjClass * robj = it.Peek_Obj();
		if (robj->Class_ID() == RenderObjClass::CLASSID_TILEMAP)
			terrainObject=robj;	//found terrain object, store for later.
		if (!ShaderClass::Is_Backface_Culling_Inverted()
#ifdef RTS_RENDERER_D3D9
			&& !Sage2ShadowClass::Is_Rendering()	// Tiberium Project: the shadow map pass is another render of the same frame
#endif
			) {
			// If we are doing water mirror, we draw with backface culling inverted.  In this case,
			// we only want to call On_Frame_Update if we aren't drawing water, as otherwise
			// we get 2 frame updates per frame, and it screws up the particle emitters.
			it.Peek_Obj()->On_Frame_Update();
		}
	}

#ifdef RTS_RENDERER_D3D9
	// Tiberium Project @feature this frame's light pulses (explosions, muzzle flashes, ...) for the
	// SAGE 2 deferred light pass, which lights the ground and deferred meshes with them
	if (!ShaderClass::Is_Backface_Culling_Inverted() && !Sage2ShadowClass::Is_Rendering())
		gatherSage2PointLights();
#endif

	//terrain needs to be rendered first
	if (terrainObject)	// Don't check visibility - terrain is always visible. jba.
	{
		robj=terrainObject;
		rinfo.light_environment = nullptr;		// Terrain is self lit.
		rinfo.Camera.Set_User_Data(this);	//pass the scene to terrain via user data.
		if (m_customPassMode == SCENE_PASS_DEFAULT && m_shroudMaterialPass)
		{
			rinfo.Push_Material_Pass(m_shroudMaterialPass);
			robj->Render(rinfo);
			rinfo.Pop_Material_Pass();
		}
		else if (m_customPassMode == SCENE_PASS_ALPHA_MASK && m_maskMaterialPass)
		{
			rinfo.Push_Material_Pass(m_maskMaterialPass);
			robj->Render(rinfo);
			rinfo.Pop_Material_Pass();
		}
		else
		robj->Render(rinfo);
	}

	if (m_drawTerrainOnly) {
		return;
	}
#ifdef EXTENDED_STATS
	if (DX8Wrapper::stats.m_disableObjects) {
		return;
	}
#endif

	// loop through all render objects in the list:
	for (it.First(&RenderList); !it.Is_Done();)
	{
		// get the render object
		robj = it.Peek_Obj();
 		it.Next();	//advance to next object in case this one gets deleted during renderOneObject().

		if (robj->Class_ID() == RenderObjClass::CLASSID_TILEMAP)
			continue;	//we already rendered terrain

		if (robj->Is_Really_Visible()) {
			DrawableInfo *drawInfo = (DrawableInfo *)robj->Get_User_Data();
			Drawable *draw=nullptr;
			if (drawInfo)
				draw = drawInfo->m_drawable;
#ifdef USE_NON_STENCIL_OCCLUSION
			if (!(draw && drawInfo->m_flags & DrawableInfo::ERF_DELAYED_RENDER))	//model rendering is delayed for some reason until end of normal scene
#else
			if (!(draw && drawInfo->m_flags & (DrawableInfo::ERF_DELAYED_RENDER|DrawableInfo::ERF_POTENTIAL_OCCLUDER|DrawableInfo::ERF_IS_NON_OCCLUDER_OR_OCCLUDEE)))	//in this mode we delay almost all objects in order to do correct sorting with stencil.
#endif
				renderOneObject(rinfo, robj, localPlayerIndex);
		}
	}

	//Tell shadow manager to render shadows at the end of this frame
	//Don't draw shadows if there is no terrain present.
	if (TheW3DShadowManager && terrainObject && !ShaderClass::Is_Backface_Culling_Inverted() &&
		Get_Extra_Pass_Polygon_Mode() == EXTRA_PASS_DISABLE)
	{
		TheW3DShadowManager->queueShadows(TRUE);
	}

	// only render particles once per frame
	if (terrainObject != nullptr && TheParticleSystemManager != nullptr &&
		Get_Extra_Pass_Polygon_Mode() == EXTRA_PASS_DISABLE)
	{
		TheParticleSystemManager->queueParticleRender();
	}
}

/**Convert a player index to a color index, we use this because color indices are
assigned in left-right binary flipped fashion so as not to occupy lower bits unless
necessary.  This is used because lower bits are free for use by stencil shadow
rendering*/
#define NUMBER_PLAYER_COLOR_BITS 4	//need 4 bits to encode 8 players because indices start at 1 (not 0).
Int playerIndexToColorIndex(Int playerIndex)
{
	Int tmp=playerIndex;
	Int result=0;
	Int flippedPosition;

	//Player index is stored in 4 bits
	for (Int i=0; i<NUMBER_PLAYER_COLOR_BITS; i++)
	{
		flippedPosition = NUMBER_PLAYER_COLOR_BITS-1-i;	//correct position of bit after it's flipped left/right

		if (flippedPosition > i)
		{
			//shifting left
			result |= (tmp & (1<<i))<<(flippedPosition-i);
		}
		else
		{
			//shifting right
			result |= (tmp & (1<<i))>>(i-flippedPosition);
		}
	}
	return result;
}

/**Utility function used to render a full screen quad with the specified color and
stencil mask*/
void renderStenciledPlayerColor( UnsignedInt color, UnsignedInt stencilRef, Bool clear=FALSE)
{
	struct _TRANSLITVERTEX {
	    Vector4 p;
		DWORD color;   // diffuse color
	} v[4];

	Int xpos, ypos, width, height;

	TheTacticalView->getOrigin(&xpos,&ypos);
	width=TheTacticalView->getWidth();
	height=TheTacticalView->getHeight();

    v[0].p.Set(xpos+width, ypos+height, 0.0f, 1.0f );
    v[1].p.Set(xpos+width, 0, 0.0f, 1.0f );
    v[2].p.Set(xpos, ypos+height, 0.0f, 1.0f );
    v[3].p.Set(xpos,  0, 0.0f, 1.0f );
    v[0].color = color;
    v[1].color = color;
    v[2].color = color;
    v[3].color = color;

	DX8Wrapper::Set_Shader(PlayerColorShader);
	VertexMaterialClass *vmat=VertexMaterialClass::Get_Preset(VertexMaterialClass::PRELIT_DIFFUSE);
	DX8Wrapper::Set_Material(vmat);
	REF_PTR_RELEASE(vmat);
	DX8Wrapper::Apply_Render_State_Changes();	//force update all render states

	LPDIRECT3DDEVICE8 m_pDev=DX8Wrapper::_Get_D3D_Device8();

	if (!m_pDev)
		return;	//need device to render anything.

	//draw polygons like this is very inefficient but for only 2 triangles, it's
	//not worth bothering with index/vertex buffers.
	m_pDev->SetVertexShader(D3DFVF_XYZRHW | D3DFVF_DIFFUSE);

	// Set stencil states
	DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILENABLE, TRUE );
	DX8Wrapper::Set_DX8_Render_State(D3DRS_ZENABLE, TRUE );
	DWORD	oldColorWriteEnable=0x12345678;
	if (clear)
	{
		//we want to clear the stencil buffer to some known value wherever a player index is stored
		Int occludedMask=TheW3DShadowManager->getStencilShadowMask();
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILREF,      0x80808080 );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILMASK,     occludedMask );	//isolate bits containing occluder|playerIndex
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILWRITEMASK,0xffffffff );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFUNC,  D3DCMP_LESS );	//only draw to pixels that match the reference value
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILZFAIL, D3DSTENCILOP_REPLACE );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILPASS,  D3DSTENCILOP_REPLACE );	//pixels which had occluded player colors, get MSB set.
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFAIL,  D3DSTENCILOP_ZERO );	//pixels which had no occluded player colors are cleared.
		DX8Wrapper::Set_DX8_Render_State(D3DRS_ZFUNC, D3DCMP_NEVER  );	//fail all access to the frame buffer to improve memory bandwidth

		//disable writes to color buffer
		if (DX8Wrapper::Get_Current_Caps()->Get_DX8_Caps().PrimitiveMiscCaps & D3DPMISCCAPS_COLORWRITEENABLE)
		{
			DX8Wrapper::_Get_D3D_Device8()->GetRenderState(D3DRS_COLORWRITEENABLE, &oldColorWriteEnable);
			DX8Wrapper::Set_DX8_Render_State(D3DRS_COLORWRITEENABLE,0);
		}
		else
		{
			//device does not support disabling writes to color buffer so fake it through alpha blending
			DX8Wrapper::Set_DX8_Render_State(D3DRS_ALPHABLENDENABLE, TRUE);
			DX8Wrapper::Set_DX8_Render_State(D3DRS_SRCBLEND, D3DBLEND_ZERO );
			DX8Wrapper::Set_DX8_Render_State(D3DRS_DESTBLEND, D3DBLEND_ONE );
		}
	}
	else
	{
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILREF,      stencilRef );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILMASK,     0xffffffff );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILWRITEMASK,0xffffffff );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFUNC,  D3DCMP_EQUAL );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILPASS,  D3DSTENCILOP_KEEP );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFAIL,  D3DSTENCILOP_KEEP );

		//Make occluded pixels transparent
		DX8Wrapper::Set_DX8_Render_State(D3DRS_ALPHABLENDENABLE, TRUE);
		DX8Wrapper::Set_DX8_Render_State(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA );
	}

	if (DX8Wrapper::_Is_Triangle_Draw_Enabled())
		m_pDev->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(_TRANSLITVERTEX));

	// turn off the stencil buffer
	DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILENABLE, FALSE );
	DX8Wrapper::Set_DX8_Render_State(D3DRS_ALPHABLENDENABLE, FALSE);	//restore shader state
	DX8Wrapper::Set_DX8_Render_State(D3DRS_SRCBLEND, D3DBLEND_ONE );
	DX8Wrapper::Set_DX8_Render_State(D3DRS_DESTBLEND, D3DBLEND_ZERO );
	DX8Wrapper::Set_DX8_Render_State(D3DRS_ZFUNC, D3DCMP_ALWAYS);

	if (oldColorWriteEnable != 0x12345678)
		DX8Wrapper::Set_DX8_Render_State(D3DRS_COLORWRITEENABLE,oldColorWriteEnable);

}

#define MAX_VISIBLE_OCCLUDED_PLAYER_OBJECTS	512 //maximum number of occluded objects permitted per player
void RTS3DScene::flushOccludedObjectsIntoStencil(RenderInfoClass & rinfo)
{
	RenderObjClass *robj;
	Drawable *draw;
	RenderObjClass *playerObjects[MAX_PLAYER_COUNT][MAX_VISIBLE_OCCLUDED_PLAYER_OBJECTS];
	RenderObjClass **lastPlayerObject[MAX_PLAYER_COUNT];
	Int playerColorIndex[MAX_PLAYER_COUNT];
	Int visiblePlayerColors[MAX_PLAYER_COUNT];	///<color assigned to each of the visible players
	Int numObjects;
	Vector3 hsv,rgb;

	Int usedPlayerColorIndex=1;
	Int numVisiblePlayerColors=0;

	//Clear pointers into temporary arrays where each player's objects will be stored.
	//We do this so that all objects are sorted by color which reduces the number of
	//state changes needed when drawing them.
	for (Int i=0; i<MAX_PLAYER_COUNT; i++)
	{
		lastPlayerObject[i]=&playerObjects[i][0];
		playerColorIndex[i]=-1;
	}

	//Assume no player colors are visible and all stencil bits are free for use by shadows.
	TheW3DShadowManager->setStencilShadowMask(0);

	const Int localPlayerIndex = rts::getObservedOrLocalPlayerIndex_Safe();

	if (m_numPotentialOccludees && m_numPotentialOccluders)
	{
		//bucket sort all possibly occluded objects by player index/color.
		Int k=0;
		for (; k<m_numPotentialOccludees; k++)
		{
			robj=m_potentialOccludees[k];

			draw = ((DrawableInfo *)robj->Get_User_Data())->m_drawable;
			Object *object=draw->getObject();

			Int index=object->getControllingPlayer()->getPlayerIndex();

			if ((lastPlayerObject[index]-&playerObjects[index][0]) >= MAX_VISIBLE_OCCLUDED_PLAYER_OBJECTS)
			{
				DEBUG_CRASH(("Exceeded Maximum Number of potentially occluded models"));
				continue;
			}

			*lastPlayerObject[index] = robj;
			lastPlayerObject[index]++;	//increment to next object
		}

		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILENABLE, TRUE );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_ZENABLE, TRUE );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILMASK, 0xffffffff);
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILWRITEMASK, 0xffffffff);
		//Always store player index into stencil unless it is occluded by another
		//player's potentially occluded objects.
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFUNC,  D3DCMP_ALWAYS );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFAIL,  D3DSTENCILOP_KEEP );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILPASS,  D3DSTENCILOP_REPLACE );

		//Find out which player indices are actually used and remap them to
		//a color index.  Render all objects using the same color index at once.
		//We render potential occludees first because this allows them to z-sort correctly
		//when they are behind an occluder.
		for (k=0; k<MAX_PLAYER_COUNT; k++)
		{
			if ((numObjects=lastPlayerObject[k]-&playerObjects[k][0]) != 0)
			{
				//this player has some objects so draw them using his color index.
				if (playerColorIndex[k]==-1)	//color index not assigned yet?
				{
					//assign a new color index to this player
					playerColorIndex[k]=playerIndexToColorIndex(usedPlayerColorIndex++);
					//assign a color to this index by copying it from the controlling player
					//of all objects in this list.
					draw = ((DrawableInfo *)playerObjects[k][0]->Get_User_Data())->m_drawable;
					Object *object=draw->getObject();

					Int color=object->getControllingPlayer()->getPlayerColor();
					RGB_To_HSV(hsv,Vector3(((color>>16)&0xff)/255.0f,((color>>8)&0xff)/255.0f,(color &0xff)/255.0f));
					hsv.Z*=TheGlobalData->m_occludedLuminanceScale;
					HSV_To_RGB(rgb,hsv);
					visiblePlayerColors[numVisiblePlayerColors++]=DX8Wrapper::Convert_Color(rgb,0.5f);
				}

				Int thisPlayerColorIndex=playerColorIndex[k];

				//Store this object's color index into bits 3-6 of stencil buffer
				DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILREF, thisPlayerColorIndex<<3);

				//Render all of this player's objects for which we care when they are occluded.
				RenderObjClass **renderList=&playerObjects[k][0];
				for (Int j=0; j<numObjects; j++)
				{
					DrawableInfo *drawInfo=((DrawableInfo *)(*renderList)->Get_User_Data());
					if (drawInfo->m_flags & DrawableInfo::ERF_IS_TRANSLUCENT)
					{
						// TheSuperHackers @info This only draws the occlusion of translucent objects.
						TheDX8MeshRenderer.Flush();	//render all the submitted meshes using current stencil function
						SHD_FLUSH;
						//Disable writing to color buffer since translucent objects are rendered at end of frame.
						DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFUNC,  D3DCMP_NEVER );	//never allow frame buffer writes.
						DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFAIL,  D3DSTENCILOP_REPLACE );	//always replace existing stencil value
						renderOneObject(rinfo, (*renderList), localPlayerIndex);
						TheDX8MeshRenderer.Flush();	//render all the submitted meshes using current stencil function
						SHD_FLUSH;
						DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFAIL,  D3DSTENCILOP_KEEP );
						DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFUNC,  D3DCMP_ALWAYS );
					}
					else
					{
						renderOneObject(rinfo, (*renderList), localPlayerIndex);
					}
					renderList++;	//advance to next object
				}

				TheDX8MeshRenderer.Flush();	//render all the submitted meshes using current stencil function
			}
		}
		//Stencil buffer is now filled with color indices of potentially occluded objects.  We now draw
		//non-occluder or occludee objects such as small rocks, shrubs, etc. which we don't care about
		//but need to render here so that they don't interfere with building occlusion.
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILENABLE, FALSE );	//these objects are not stored in stencil
		RenderObjClass **nonOccluderOrOccludeeList=m_nonOccludersOrOccludees;
		for (k=0; k<m_numNonOccluderOrOccludee; k++)
		{
			renderOneObject(rinfo, (*nonOccluderOrOccludeeList), localPlayerIndex);
			nonOccluderOrOccludeeList++;	//advance to next one
		}
		TheDX8MeshRenderer.Flush();	//render all the submitted meshes using current stencil function

		//Stencil buffer is now filled with color indices of potentially occluded objects.  We now draw
		//occluder objects so they cover up and modify stencil MSB wherever they are in front of other objects.
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILENABLE, TRUE );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_ZENABLE, TRUE );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILREF, 0xffffffff);
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILMASK, 0xffffffff);	//isolate lowest player color
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILWRITEMASK, 0x80);	//only write to MSB
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFUNC,  D3DCMP_ALWAYS );	//check if player colors stored in pixel
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFAIL,  D3DSTENCILOP_KEEP );
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILPASS,  D3DSTENCILOP_REPLACE );

		//Render all potential occluders on top of already rendered potential occludees.
		RenderObjClass **occluderList=m_potentialOccluders;
		for (k=0; k<m_numPotentialOccluders; k++)
		{
			renderOneObject(rinfo, (*occluderList), localPlayerIndex);
			occluderList++;	//advance to next one
		}

		TheDX8MeshRenderer.Flush();	//render all the submitted meshes using current stencil function

		//We now have a stencil buffer where pixels that are occluded have a bit pattern of 1INDX000.
		//INDX contains the occluded player's color index.  We walk through all the player colors and
		//draw them wherever the stencil matches the color's index.
		Int usedPlayerColorBits=0;
		for (k=0; k<numVisiblePlayerColors; k++)
		{
			Int color=visiblePlayerColors[k];
			Int stencilRef=(playerIndexToColorIndex(k+1)<<3)|0x80;
			renderStenciledPlayerColor(color,stencilRef);
			usedPlayerColorBits |= stencilRef;	//keep track of all bits used for occlusion/player colors.
		}

		TheW3DShadowManager->setStencilShadowMask(usedPlayerColorBits);
		if (numVisiblePlayerColors >= 8 && TheGlobalData->m_useShadowVolumes)
		{
			//for cases where we have 8 or more visible players, we're only left with 3 bits to store
			//stencil shadows.  That's probably not enough since it will only allow 7 overlapping shadows.
			//So we clear the stencil buffer, leaving only the MSB set on any occluded player pixels so that
			//shadow code knows not to overwrite these pixels.
			renderStenciledPlayerColor(0,0, TRUE);
			TheW3DShadowManager->setStencilShadowMask(0x80808080);	//msb indicates occluded player pixels so ignore it when filling screen with shadow
		}

		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILENABLE, FALSE );
	}
	else
	if (m_numNonOccluderOrOccludee || m_numPotentialOccluders || m_numPotentialOccludees)
	{
		//no occluded objects so don't need to render anything special.  Just draw the queued up
		//objects like normal because they were skipped in the main scene traversal.

		RenderObjClass **occludeeList=m_potentialOccludees;
		Int k=0;
		for (; k<m_numPotentialOccludees; k++)
		{
			// TheSuperHackers @bugfix xezon 18/10/2025 No longer draws translucent objects
			// as non-translucent ones here. They are drawn in another pass.
			DrawableInfo *drawInfo = static_cast<DrawableInfo *>((*occludeeList)->Get_User_Data());
			if ((drawInfo->m_flags & DrawableInfo::ERF_IS_TRANSLUCENT) == 0)
			{
				renderOneObject(rinfo, (*occludeeList), localPlayerIndex);
			}
			occludeeList++;	//advance to next one
		}

		RenderObjClass **occluderList=m_potentialOccluders;
		for (k=0; k<m_numPotentialOccluders; k++)
		{
			renderOneObject(rinfo, (*occluderList), localPlayerIndex);
			occluderList++;	//advance to next one
		}

		RenderObjClass **nonOccluderOrOccludeeList=m_nonOccludersOrOccludees;
		for (k=0; k<m_numNonOccluderOrOccludee; k++)
		{
			renderOneObject(rinfo, (*nonOccluderOrOccludeeList), localPlayerIndex);
			nonOccluderOrOccludeeList++;	//advance to next one
		}
		TheDX8MeshRenderer.Flush();	//render all the submitted meshes using current stencil function
	}

	//Reset scene ambient because we sometimes mess around with it to make objects
	//glow, etc. when processing drawables.  This is a good place to do it because this
	//function gets called right after we flush regular render objects.
	DX8Wrapper::Set_DX8_Render_State(D3DRS_AMBIENT,DX8Wrapper::Convert_Color(this->Get_Ambient_Light(),0.0f));
}

/*Version which does not require stencil buffer*/
void RTS3DScene::flushOccludedObjects(RenderInfoClass & rinfo)
{
	RenderObjClass *robj;
	Drawable *draw;

	TheW3DShadowManager->setStencilShadowMask(0);

	if (m_occludedObjectsCount)
	{
		const Int localPlayerIndex = rts::getObservedOrLocalPlayerIndex_Safe();

		if (DX8Wrapper::Has_Stencil())	//just in case we have shadows, disable them over occluded pixels.
		{
			//Set all stencil pixels of potentially occluded objects to 128.
			DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILENABLE, TRUE );
			DX8Wrapper::Set_DX8_Render_State(D3DRS_ZENABLE, TRUE );
			DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILREF,      128 );
			DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILMASK,     0xffffffff );
			DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILWRITEMASK,0xffffffff );
			DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP );
			DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFAIL,  D3DSTENCILOP_KEEP );
			DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILPASS,  D3DSTENCILOP_REPLACE );
			DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILFUNC,  D3DCMP_ALWAYS );
		}

		//First draw all the solid colored models
		///@todo: Optimize this so that the extra passes don't actually install the material since it's all the same.
		rinfo.Push_Override_Flags(RenderInfoClass::RINFO_OVERRIDE_ADDITIONAL_PASSES_ONLY);	//disable textures
		Int i=0;
		for (; i<m_occludedObjectsCount; i++)
		{
			robj=m_potentialOccludees[i];

			draw = ((DrawableInfo *)robj->Get_User_Data())->m_drawable;
			Object *object=draw->getObject();

			Int index=object->getControllingPlayer()->getPlayerIndex();

			rinfo.Push_Material_Pass(m_occludedMaterialPass[index]);
			robj->Render(rinfo);
			rinfo.Pop_Material_Pass();
		}
		rinfo.Pop_Override_Flags();
		TheDX8MeshRenderer.Flush();

		//Now draw the normal models so they cover up the colored models on any pixels that

		//Now draw the normal models so they cover up the colored models on any pixels that
		//Normal models will clear stencil value from 128 back to 0 where the object pixels are
		//not occluded but will leave  128 in stencil where still occluded.
		if (DX8Wrapper::Has_Stencil())
			DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILREF,      0 );

		for (i=0; i<m_occludedObjectsCount; i++)
		{
			robj=m_potentialOccludees[i];
			renderOneObject(rinfo, robj, localPlayerIndex);//WW3D::Render(*robj,rinfo);
		}

		//Flush all the submitted translucent objects.
		TheDX8MeshRenderer.Flush();
		m_occludedObjectsCount = 0;
		DX8Wrapper::Set_DX8_Render_State(D3DRS_STENCILENABLE, FALSE );
		TheW3DShadowManager->setStencilShadowMask(0x80808080);	//upper MSB always contains flag indicating occluded player color.
	}

	//Reset scene ambient because we sometimes mess around with it to make objects
	//glow, etc. when processing drawables.  This is a good place to do it because this
	//function gets called right after we flush regular render objects.
	DX8Wrapper::Set_DX8_Render_State(D3DRS_AMBIENT,DX8Wrapper::Convert_Color(this->Get_Ambient_Light(),0.0f));
}

void RTS3DScene::flushTranslucentObjects(RenderInfoClass & rinfo)
{
	RenderObjClass *robj;
	Drawable *draw;

	if (m_translucentObjectsCount)
	{
		const Int localPlayerIndex = rts::getObservedOrLocalPlayerIndex_Safe();

		for (Int i=0; i<m_translucentObjectsCount; i++)
		{
			robj=m_translucentObjectsBuffer[i];
			draw = ((DrawableInfo *)robj->Get_User_Data())->m_drawable;

			rinfo.alphaOverride = draw->getEffectiveOpacity();

			renderOneObject(rinfo, robj, localPlayerIndex);//WW3D::Render(*robj,rinfo);
		}

		//Flush all the submitted translucent objects.
		TheDX8MeshRenderer.Flush();
		WW3D::Render_And_Clear_Static_Sort_Lists(rinfo);	//draws things like water
		rinfo.alphaOverride = 1.0f;	//disable forced alpha
		m_translucentObjectsCount = 0;
	}

	//Reset scene ambient because we sometimes mess around with it to make objects
	//glow, etc. when processing drawables.  This is a good place to do it because this
	//function gets called right after we flush regular render objects.
	DX8Wrapper::Set_DX8_Render_State(D3DRS_AMBIENT,DX8Wrapper::Convert_Color(this->Get_Ambient_Light(),0.0f));
}

//=============================================================================
// RTS3DScene::createLightsIterator
//=============================================================================
/** Returns an iterator of the lights in the scene. */
//=============================================================================
RefRenderObjListIterator * RTS3DScene::createLightsIterator()
{
	RefRenderObjListIterator * it = NEW RefRenderObjListIterator(&LightList);	// poolify
	return it;
}


//=============================================================================
// RTS3DScene::destroyLightsIterator
//=============================================================================
/** Destroys the iterator returned by createLightsIterator. */
//=============================================================================
void RTS3DScene::destroyLightsIterator(RefRenderObjListIterator * it)
{
	delete it;
}


//=============================================================================
// RTS3DScene::addDynamicLight
//=============================================================================
/** Adds a dynamic light. */
//=============================================================================
void RTS3DScene::addDynamicLight(W3DDynamicLight * obj)
{
	m_dynamicLightList.Add(obj);
	UpdateList.Add(obj);
}

//=============================================================================
// RTS3DScene::addDynamicLight
//=============================================================================
/** Adds a dynamic light. */
//=============================================================================

#ifdef RTS_RENDERER_D3D9
//=============================================================================
// RTS3DScene::gatherSage2PointLights
//=============================================================================
/** Tiberium Project @feature The enabled light pulses, as plain point lights for the SAGE 2 deferred
	light pass: position, diffuse colour by intensity, and the far attenuation range Zero Hour lights
	the ground over (full strength to its start, nothing past its end). Visual only. */
//=============================================================================
void RTS3DScene::gatherSage2PointLights()
{
	Sage2SceneClass::Clear_Point_Lights();
	if (Sage2SceneClass::Get_Point_Light_Strength() <= 0.0f)
		return;
	RefRenderObjListIterator lightIt(&m_dynamicLightList);
	for (lightIt.First(); !lightIt.Is_Done(); lightIt.Next())
	{
		W3DDynamicLight *light = (W3DDynamicLight *)lightIt.Peek_Obj();
		if (!light->isEnabled())
			continue;
		Vector3 diffuse;
		light->Get_Diffuse(&diffuse);
		const Real intensity = light->Get_Intensity();
		double attenStart = 0.0, attenEnd = 0.0;
		light->Get_Far_Attenuation_Range(attenStart, attenEnd);
		if (attenEnd <= 0.0 || (diffuse.X <= 0.0f && diffuse.Y <= 0.0f && diffuse.Z <= 0.0f))
			continue;
		const Vector3 position = light->Get_Position();
		Sage2SceneClass::PointLight point;
		point.position[0] = position.X;
		point.position[1] = position.Y;
		point.position[2] = position.Z;
		point.lightsObjects = false;	// the light environment adds a pulse's ambient to the objects it reaches
		// Tiberium Project @tweak Zero Hour's vertex lighting let a pulse fade from its start radius to its
		// end radius in a straight line. C&C4's point light keeps nearly full strength over most of the
		// way and drops near the end: one light became a bright disc with an edge, blown to white on snow
		// at night. Three nested lights, each a third of the colour and ending a third further out, add
		// up to Zero Hour's fade. The pulses take their own strength (Sage2PulseLights) in place of the
		// point lights' (which the light pass multiplies every light by).
		const int RINGS = 3;
		const float strength = Sage2SceneClass::Get_Pulse_Light_Strength() / Sage2SceneClass::Get_Point_Light_Strength();
		const float scale = intensity * strength / (float)RINGS;
		if (scale <= 0.0f)
			continue;
		point.color[0] = diffuse.X * scale;
		point.color[1] = diffuse.Y * scale;
		point.color[2] = diffuse.Z * scale;
		point.innerRadius = (float)attenStart;
		for (Int ring = 0; ring < RINGS; ++ring)
		{
			point.outerRadius = (float)(attenStart + (attenEnd - attenStart) * (RINGS - ring) / RINGS);
			Sage2SceneClass::Add_Point_Light(point);
		}
	}
	gatherSage2FireLights();
	gatherSage2NightLights();
}

//=============================================================================
// hasNightLights
//=============================================================================
/** Tiberium Project: whether a render object (a model, its sub-objects) is a night model with lit
	windows (see MeshModelClass::Has_Night_Window_Pass). */
//=============================================================================
static Bool hasNightLights(RenderObjClass *robj, Int depth)
{
	if (robj == nullptr || depth > 3)
		return FALSE;
	if (robj->Class_ID() == RenderObjClass::CLASSID_MESH)
	{
		MeshModelClass *model = ((MeshClass *)robj)->Peek_Model();
		return model != nullptr && model->Has_Night_Window_Pass();
	}
	for (Int i = 0; i < robj->Get_Num_Sub_Objects(); ++i)
	{
		RenderObjClass *sub = robj->Get_Sub_Object(i);
		const Bool lit = hasNightLights(sub, depth + 1);
		REF_PTR_RELEASE(sub);
		if (lit)
			return TRUE;
	}
	return FALSE;
}

//=============================================================================
// Night lamps
//=============================================================================
/** Tiberium Project: the lamps a night model carries (its spotlights, beacons, runway and warning
	lights: single additive meshes, see MeshModelClass::Get_Night_Lamp_Texture), by their texture: the
	colour of its bright texels (Textures.big), how strongly the lamp lights the ground and how far. */
//=============================================================================
struct NightLampKind
{
	const char *key;
	Real red, green, blue;
	Real strength;
	Real reach;
};
static const NightLampKind NIGHT_LAMP_KINDS[] =
{
	{ "spotlight",    1.00f, 0.98f, 0.60f, 0.45f, 70.0f },	// floodlights on bases
	{ "coplight4",    1.00f, 0.98f, 0.55f, 0.35f, 50.0f },	// airfield lamps
	{ "coplight3",    1.00f, 0.81f, 0.45f, 0.35f, 50.0f },
	{ "coplight2",    0.15f, 0.35f, 1.00f, 0.25f, 35.0f },
	{ "coplight",     1.00f, 0.20f, 0.15f, 0.25f, 35.0f },
	{ "yellowlite",   1.00f, 0.95f, 0.35f, 0.30f, 45.0f },
	{ "runwaylightr", 1.00f, 0.38f, 0.39f, 0.20f, 30.0f },	// before "runwaylight"
	{ "runwaylight",  0.38f, 0.85f, 1.00f, 0.20f, 30.0f },
	{ "redlight",     1.00f, 0.27f, 0.27f, 0.20f, 30.0f },
	{ "greenlight",   0.21f, 1.00f, 0.21f, 0.20f, 30.0f },
};
static const Int NIGHT_LAMP_KIND_COUNT = sizeof(NIGHT_LAMP_KINDS) / sizeof(NIGHT_LAMP_KINDS[0]);
static const Int MAX_LAMPS_PER_KIND = 32;

struct NightLampGroup
{
	Int count;
	Vector3 positions[MAX_LAMPS_PER_KIND];
};

static Int nightLampKind(const char *texture)
{
	char lower[64];
	Int i = 0;
	for (; texture[i] != '\0' && i < (Int)sizeof(lower) - 1; ++i)
		lower[i] = (char)tolower((unsigned char)texture[i]);
	lower[i] = '\0';
	for (Int k = 0; k < NIGHT_LAMP_KIND_COUNT; ++k)
		if (strstr(lower, NIGHT_LAMP_KINDS[k].key) != nullptr)
			return k;
	return -1;
}

static void collectNightLamps(RenderObjClass *robj, Int depth, NightLampGroup groups[])
{
	if (robj == nullptr || depth > 3 || robj->Is_Hidden())
		return;
	if (robj->Class_ID() == RenderObjClass::CLASSID_MESH)
	{
		MeshModelClass *model = ((MeshClass *)robj)->Peek_Model();
		const char *texture = model != nullptr ? model->Get_Night_Lamp_Texture() : nullptr;
		const Int kind = texture != nullptr ? nightLampKind(texture) : -1;
		if (kind >= 0 && groups[kind].count < MAX_LAMPS_PER_KIND)
			groups[kind].positions[groups[kind].count++] = robj->Get_Bounding_Sphere().Center;
		return;
	}
	for (Int i = 0; i < robj->Get_Num_Sub_Objects(); ++i)
	{
		RenderObjClass *sub = robj->Get_Sub_Object(i);
		collectNightLamps(sub, depth + 1, groups);
		REF_PTR_RELEASE(sub);
	}
}

//=============================================================================
// RTS3DScene::gatherSage2NightLights
//=============================================================================
/** Tiberium Project @feature Lights on at night: in the evening and at night, each visible building
	whose model has a lit-window pass (Zero Hour's night models) spills a soft warm light onto the
	ground around it and its floodlights and beacons light theirs, each street lamp lights the ground
	under it, and each vehicle with its headlight cones showing lights the ground ahead. Zero Hour drew
	the windows, lamps and cones but they lit nothing. Visual only. */
//=============================================================================
void RTS3DScene::gatherSage2NightLights()
{
	if (TheGameClient == nullptr || TheGlobalData == nullptr)
		return;
	const TimeOfDay timeOfDay = TheGlobalData->m_timeOfDay;
	if (timeOfDay != TIME_OF_DAY_NIGHT && timeOfDay != TIME_OF_DAY_EVENING)
		return;
	const Real dusk = timeOfDay == TIME_OF_DAY_NIGHT ? 1.0f : 0.6f;
	for (Drawable *draw = TheGameClient->firstDrawable(); draw != nullptr; draw = draw->getNextDrawable())
	{
		if (draw->isDrawableEffectivelyHidden() || draw->getFullyObscuredByShroud() || !draw->isVisible())
			continue;
		const ThingTemplate *tmpl = draw->getTemplate();
		if (tmpl == nullptr)
			continue;
		const GeometryInfo &geometry = tmpl->getTemplateGeometryInfo();
		const Coord3D *pos = draw->getPosition();
		const AsciiString &name = tmpl->getName();
		Sage2SceneClass::PointLight point;
		AsciiString lowerName = name;
		lowerName.toLower();
		if (strstr(lowerName.str(), "streetlight") != nullptr || strstr(lowerName.str(), "lightpost") != nullptr
			|| strstr(lowerName.str(), "lamppost") != nullptr)
		{
			// a street lamp: sodium light from its head down onto the street
			point.position[0] = pos->x;
			point.position[1] = pos->y;
			point.position[2] = pos->z + max(10.0f, geometry.getMaxHeightAbovePosition() * 0.9f);
			point.color[0] = 1.0f * 0.6f * dusk;
			point.color[1] = 0.75f * 0.6f * dusk;
			point.color[2] = 0.45f * 0.6f * dusk;
			point.innerRadius = 15.0f;
			point.outerRadius = 100.0f;
			point.lightsObjects = true;
			Sage2SceneClass::Add_Point_Light(point);
			continue;
		}
		if (draw->isKindOf(KINDOF_VEHICLE))
		{
			// a vehicle's headlights: Zero Hour shows its "HEADLIGHT" cones at night; light the
			// ground they reach, at the middle of the visible cones
			Coord3D middle = { 0.0f, 0.0f, 0.0f };
			Real reach = 0.0f;
			Int cones = 0;
			for (DrawModule **dm = draw->getDrawModules(); *dm != nullptr; ++dm)
			{
				ObjectDrawInterface *odi = (*dm)->getObjectDrawInterface();
				RenderObjClass *robj = odi != nullptr ? static_cast<W3DModelDraw *>(odi)->getRenderObject() : nullptr;
				if (robj == nullptr)
					continue;
				for (Int i = 0; i < robj->Get_Num_Sub_Objects(); ++i)
				{
					RenderObjClass *sub = robj->Get_Sub_Object(i);
					if (sub != nullptr && !sub->Is_Hidden() && strstr(sub->Get_Name(), "HEADLIGHT") != nullptr)
					{
						const SphereClass &sphere = sub->Get_Bounding_Sphere();
						middle.x += sphere.Center.X;
						middle.y += sphere.Center.Y;
						middle.z += sphere.Center.Z;
						reach = max(reach, sphere.Radius);
						++cones;
					}
					REF_PTR_RELEASE(sub);
				}
			}
			if (cones == 0)
				continue;
			// Tiberium Project @feature the headlights as a spot light (C&C4's SpotLight technique):
			// from the vehicle's nose, along its heading and tipped down onto the road, a beam that
			// reaches past its cones (it was a round pool at the cones' middle)
			const Matrix3D *transform = draw->getTransformMatrix();
			Vector3 forward = transform != nullptr ? transform->Get_X_Vector() : Vector3(1.0f, 0.0f, 0.0f);
			forward.Z = 0.0f;
			if (forward.Length2() < 0.0001f)
				forward.Set(1.0f, 0.0f, 0.0f);
			forward.Normalize();
			const Real nose = max(4.0f, geometry.getMajorRadius() * 0.8f);
			point.position[0] = pos->x + forward.X * nose;
			point.position[1] = pos->y + forward.Y * nose;
			// from higher than the lamps sit, so the beam meets the road at less of a graze (flat
			// ground lit almost edge-on hardly shows it)
			point.position[2] = pos->z + max(12.0f, geometry.getMaxHeightAbovePosition() * 0.8f);
			Vector3 beam(forward.X, forward.Y, -0.45f);
			beam.Normalize();
			point.spot = true;
			point.direction[0] = beam.X;
			point.direction[1] = beam.Y;
			point.direction[2] = beam.Z;
			// Tiberium Project @tweak a soft beam that fades from the nose and across its width: a
			// narrower full beam and a wider fade (it was a hard-edged white pool on the snow)
			point.cosInner = 0.97f;		// full within about 14 degrees of the beam
			point.cosOuter = 0.70f;		// gone past about 46
			point.color[0] = 1.0f * 0.7f * dusk;
			point.color[1] = 0.92f * 0.7f * dusk;
			point.color[2] = 0.75f * 0.7f * dusk;
			point.innerRadius = 4.0f;
			point.outerRadius = min(160.0f, reach * 2.5f + 60.0f);
			point.lightsObjects = true;
			Sage2SceneClass::Add_Point_Light(point);
			continue;
		}
		if (!draw->isKindOf(KINDOF_STRUCTURE))
			continue;
		// Tiberium Project @feature its lamps light the ground too: one light for each colour of lamp
		// it carries, at their middle, reaching past the farthest of them (a base's floodlights, an
		// airfield's runway lights; Zero Hour drew them glowing but lighting nothing)
		NightLampGroup lamps[NIGHT_LAMP_KIND_COUNT];
		for (Int k = 0; k < NIGHT_LAMP_KIND_COUNT; ++k)
			lamps[k].count = 0;
		for (DrawModule **dm = draw->getDrawModules(); *dm != nullptr; ++dm)
		{
			ObjectDrawInterface *odi = (*dm)->getObjectDrawInterface();
			if (odi != nullptr)
				collectNightLamps(static_cast<W3DModelDraw *>(odi)->getRenderObject(), 0, lamps);
		}
		for (Int k = 0; k < NIGHT_LAMP_KIND_COUNT; ++k)
		{
			const NightLampGroup &group = lamps[k];
			if (group.count == 0)
				continue;
			Vector3 middle(0.0f, 0.0f, 0.0f);
			for (Int i = 0; i < group.count; ++i)
				middle += group.positions[i];
			middle /= (Real)group.count;
			Real spread = 0.0f;
			for (Int i = 0; i < group.count; ++i)
			{
				const Real dx = group.positions[i].X - middle.X;
				const Real dy = group.positions[i].Y - middle.Y;
				spread = max(spread, WWMath::Sqrt(dx * dx + dy * dy));
			}
			const NightLampKind &kind = NIGHT_LAMP_KINDS[k];
			const Real strength = kind.strength * dusk * (group.count > 1 ? 1.25f : 1.0f);
			Sage2SceneClass::PointLight lamp;
			lamp.position[0] = middle.X;
			lamp.position[1] = middle.Y;
			lamp.position[2] = middle.Z;
			lamp.color[0] = kind.red * strength;
			lamp.color[1] = kind.green * strength;
			lamp.color[2] = kind.blue * strength;
			lamp.innerRadius = 6.0f + spread * 0.5f;
			lamp.outerRadius = min(160.0f, spread + kind.reach);
			lamp.lightsObjects = true;
			lamp.lightsParticles = false;
			Sage2SceneClass::Add_Point_Light(lamp);
		}
		// a building with its lights on: the model drawn now has a lit-window pass
		Bool lit = FALSE;
		for (DrawModule **dm = draw->getDrawModules(); *dm != nullptr && !lit; ++dm)
		{
			ObjectDrawInterface *odi = (*dm)->getObjectDrawInterface();
			if (odi != nullptr)	// only W3DModelDraw (and its subclasses) draw objects
				lit = hasNightLights(static_cast<W3DModelDraw *>(odi)->getRenderObject(), 0);
		}
		if (!lit)
			continue;
		// Tiberium Project @tweak a pool close round its walls, not a lit district: on the user's PC
		// the first, wider and stronger pools (0.35, out to radius + 60) made the night read lighter
		// than RA3's
		const Real radius = max(geometry.getMajorRadius(), geometry.getMinorRadius());
		point.position[0] = pos->x;
		point.position[1] = pos->y;
		point.position[2] = pos->z + max(8.0f, geometry.getMaxHeightAbovePosition() * 0.3f);
		point.color[0] = 1.0f * 0.25f * dusk;
		point.color[1] = 0.78f * 0.25f * dusk;
		point.color[2] = 0.5f * 0.25f * dusk;
		point.innerRadius = radius * 0.7f;
		point.outerRadius = min(200.0f, radius + 40.0f);
		point.lightsObjects = false;	// its own windows already glow; the light is for the street
		point.lightsParticles = false;
		Sage2SceneClass::Add_Point_Light(point);
	}
}

//=============================================================================
// RTS3DScene::gatherSage2FireLights
//=============================================================================
/** Tiberium Project @feature Fires light their surroundings: every additive particle system drawn
	with one of Zero Hour's fire textures (burning buildings, trees and wrecks, flamethrowers, napalm,
	the toxin fires) becomes a point light at the middle of its visible particles, its colour their
	average colour warmed as the fire textures are, its strength and reach from how much fire there
	is (the particles' alpha times size), flickering. Particle systems are client side; visual only. */
//=============================================================================
void RTS3DScene::gatherSage2FireLights()
{
	if (TheParticleSystemManager == nullptr)
		return;
	static const char *const FIRE_TEXTURES[] = { "exfire", "exexplo", "exfthrower", "exfireball", "exsmolderingfire" };
	const Real time = (Real)(WW3D::Get_Sync_Time() % 1000000) * 0.001f;
	ParticleSystemManager::ParticleSystemList &systems = TheParticleSystemManager->getAllParticleSystems();
	for (ParticleSystemManager::ParticleSystemListIt it = systems.begin(); it != systems.end(); ++it)
	{
		ParticleSystem *sys = *it;
		if (sys == nullptr || sys->getShaderType() != ParticleSystemInfo::ADDITIVE || sys->getParticleCount() == 0)
			continue;
		const AsciiString &texture = sys->getParticleTypeName();
		Bool fire = FALSE;
		for (Int t = 0; t < (Int)(sizeof(FIRE_TEXTURES) / sizeof(FIRE_TEXTURES[0])) && !fire; ++t)
			fire = texture.startsWithNoCase(FIRE_TEXTURES[t]);
		if (!fire)
			continue;
		// the fire's weight, middle and colour from its visible particles
		Real weight = 0.0f;
		Coord3D middle = { 0.0f, 0.0f, 0.0f };
		Real red = 0.0f, green = 0.0f, blue = 0.0f;
		Real spread = 0.0f;
		for (Particle *particle = sys->getFirstParticle(); particle != nullptr; particle = particle->m_systemNext)
		{
			const Real w = particle->getAlpha() * particle->getSize();
			if (w <= 0.0f)
				continue;
			const Coord3D *pos = particle->getPosition();
			const RGBColor *color = particle->getColor();
			weight += w;
			middle.x += pos->x * w;
			middle.y += pos->y * w;
			middle.z += pos->z * w;
			red += color->red * w;
			green += color->green * w;
			blue += color->blue * w;
		}
		if (weight < 0.5f)
			continue;
		middle.x /= weight;
		middle.y /= weight;
		middle.z /= weight;
		for (Particle *particle = sys->getFirstParticle(); particle != nullptr; particle = particle->m_systemNext)
		{
			const Real w = particle->getAlpha() * particle->getSize();
			if (w <= 0.0f)
				continue;
			const Coord3D *pos = particle->getPosition();
			const Real dx = pos->x - middle.x, dy = pos->y - middle.y;
			spread += (dx * dx + dy * dy) * w;
		}
		spread = WWMath::Sqrt(spread / weight);
		// a fire's average particle colour is mostly white (the textures carry the colour): warm it
		// as the fire textures are, keeping a coloured fire's own hue (the green toxin fires)
		Real colorScale = 1.0f / weight;
		red *= colorScale; green *= colorScale; blue *= colorScale;
		const Real strength = min(1.5f, max(0.2f, weight / 300.0f));
		const UnsignedInt id = (UnsignedInt)sys->getSystemID();
		const Real phase = (Real)(id % 97) * 0.37f;
		const Real flicker = 0.85f + 0.15f * WWMath::Sin(time * 13.0f + phase) * WWMath::Sin(time * 7.3f + phase * 1.7f);
		Sage2SceneClass::PointLight point;
		point.position[0] = middle.x;
		point.position[1] = middle.y;
		point.position[2] = middle.z + 10.0f;
		point.color[0] = red * 1.0f * strength * flicker;
		point.color[1] = green * 0.62f * strength * flicker;
		point.color[2] = blue * 0.30f * strength * flicker;
		point.innerRadius = 10.0f + spread;
		point.outerRadius = min(240.0f, max(60.0f, 40.0f + spread * 2.0f + WWMath::Sqrt(weight) * 4.0f));
		point.lightsObjects = true;
		Sage2SceneClass::Add_Point_Light(point);
	}
}
#endif

W3DDynamicLight * RTS3DScene::getADynamicLight()
{
	RefRenderObjListIterator dynaLightIt(&m_dynamicLightList);
	W3DDynamicLight *pLight;
	for (dynaLightIt.First(); !dynaLightIt.Is_Done(); dynaLightIt.Next())
	{
		pLight = (W3DDynamicLight*)dynaLightIt.Peek_Obj();
		if (!pLight->isEnabled()) {
			pLight->setEnabled(true);
			return(pLight);
		}
	}
	pLight = NEW_REF(W3DDynamicLight, ());
	addDynamicLight( pLight );
	pLight->Release_Ref();
	pLight->setEnabled(true);
	return(pLight);
}

//=============================================================================
// RTS3DScene::removeDynamicLight
//=============================================================================
/** Removes a dynamic light. */
//=============================================================================
void RTS3DScene::removeDynamicLight(W3DDynamicLight * obj)
{
	m_dynamicLightList.Remove(obj);
}

//=============================================================================
// RTS3DScene::doRender
//=============================================================================
/** Render the scene */
//=============================================================================
void RTS3DScene::doRender( CameraClass * cam )
{
	m_camera = cam;
	DRAW();
	m_camera = nullptr;

}

//=============================================================================
// RTS3DScene::draw
//=============================================================================
/** Customized render for the 2d scene management */
//=============================================================================
void RTS3DScene::draw()
{
	if (m_camera == nullptr) {
		DEBUG_CRASH(("Null m_camera in RTS3DScene::draw"));
		return;
	}
	WW3D::Render( this, m_camera );
}


///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

//=============================================================================
// RTS2DScene::RTS2DScene
//=============================================================================
/** */
//=============================================================================
RTS2DScene::RTS2DScene()
{
	setName("RTS2DScene");
	m_status = NEW_REF( W3DStatusCircle, () );
	Add_Render_Object( m_status );
}

//=============================================================================
// RTS2DScene::~RTS2DScene
//=============================================================================
/** */
//=============================================================================
RTS2DScene::~RTS2DScene()
{
	this->Remove_Render_Object(m_status);
	REF_PTR_RELEASE(m_status);
}

//=============================================================================
// RTS2DScene::Custimized_Render
//=============================================================================
/** Customized render for the 2d scene management */
//=============================================================================
void RTS2DScene::Customized_Render( RenderInfoClass &rinfo )
{
	// call simple scene class renderer
	SimpleSceneClass::Customized_Render( rinfo );
}

//=============================================================================
// RTS2DScene::doRender
//=============================================================================
/** Render the scene */
//=============================================================================
void RTS2DScene::doRender( CameraClass * cam )
{
	m_camera = cam;
	DRAW();
	m_camera = nullptr;
}

//=============================================================================
// RTS2DScene::draw
//=============================================================================
/** Customized render for the 2d scene management */
//=============================================================================
void RTS2DScene::draw()
{
	if (m_camera == nullptr) {
		DEBUG_CRASH(("Null m_camera in RTS2DScene::draw"));
		return;
	}
	WW3D::Render( this, m_camera );
}



///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////
///////////////////////////////////////////////////////////////////////////////

//=============================================================================
// RTS3DInterfaceScene::RTS3DInterfaceScene
//=============================================================================
/** */
//=============================================================================
RTS3DInterfaceScene::RTS3DInterfaceScene()
{
}

//=============================================================================
// RTS3DInterfaceScene::~RTS3DInterfaceScene
//=============================================================================
/** */
//=============================================================================
RTS3DInterfaceScene::~RTS3DInterfaceScene()
{
}

//=============================================================================
// RTS3DInterfaceScene::Custimized_Render
//=============================================================================
/** Customized render for the 3d interface scene management */
//=============================================================================
void RTS3DInterfaceScene::Customized_Render( RenderInfoClass &rinfo )
{
	// call simple scene class renderer
	SimpleSceneClass::Customized_Render( rinfo );
}



/// The following is an :archive" of a partial attempt at detecting the mapshroud hack
/*
 *

void RTS3DScene::Visibility_Check(CameraClass * camera)
{
#ifdef DIRTY_CONDITION_FLAGS
	StDrawableDirtyStuffLocker lockDirtyStuff;
#endif

	RefRenderObjListIterator it(&RenderList);
	DrawableInfo *drawInfo = nullptr;
	Drawable	*draw = nullptr;
	RenderObjClass * robj;

	m_numPotentialOccluders=0;
	m_numPotentialOccludees=0;
	m_translucentObjectsCount=0;
	m_numNonOccluderOrOccludee=0;

	Int currentFrame=0;
	if (TheGameLogic) currentFrame = TheGameLogic->getFrame();
	if (currentFrame <= TheGlobalData->m_defaultOcclusionDelay)
		currentFrame = TheGlobalData->m_defaultOcclusionDelay+1;	//make sure occlusion is enabled when game starts (frame 0).


	if (ShaderClass::Is_Backface_Culling_Inverted())
	{
		//we are rendering reflections
		///@todo: Have better flag to detect reflection pass

		// Loop over all top-level RenderObjects in this scene. If the bounding sphere is not in front
		// of all the frustum planes, it is invisible.
		for (it.First(); !it.Is_Done(); it.Next()) {

			robj = it.Peek_Obj();

			draw=nullptr;
			drawInfo = (DrawableInfo *)robj->Get_User_Data();
			if (drawInfo)
				draw=drawInfo->m_drawable;

			if( draw )
			{
				if (robj->Is_Force_Visible()) {
					robj->Set_Visible(true);
				} else {
					robj->Set_Visible(draw->getDrawsInMirror() && !camera->Cull_Sphere(robj->Get_Bounding_Sphere()));
				}
			}
			else
			{
				//perform normal culling on non-drawables
				if (robj->Is_Force_Visible()) {
					robj->Set_Visible(true);
				} else {
					robj->Set_Visible(!camera->Cull_Sphere(robj->Get_Bounding_Sphere()));
				}
			}
		}
	}
	else
	{

		// Loop over all top-level RenderObjects in this scene. If the bounding sphere is not in front
		// of all the frustum planes, it is invisible.
		for (it.First(); !it.Is_Done(); it.Next()) {

			robj = it.Peek_Obj();

			if (robj->Is_Force_Visible()) {
				robj->Set_Visible(true);
			} else if (robj->Is_Hidden()) {
				robj->Set_Visible(false);
			} else {

				UnsignedByte isVisible = 0;


        //Cheater Foil
        isVisible |= (UnsignedByte)(camera->Cull_Sphere(robj->Get_Bounding_Sphere()) == FALSE);
        isVisible |= (UnsignedByte)(draw->isDrawableEffectivelyHidden());
        isVisible |= (draw->getFullyObscuredByShroudWithCheatSpy());
				robj->Set_VisibleWithCheatSpy(isVisible);
				if (robj->Is_VisibleWithCheatSpy())//this will clear for the bit set above

				{
					//need to keep track of occluders and ocludees for subsequent code.
					drawInfo = (DrawableInfo *)robj->Get_User_Data();
					if (drawInfo && (draw=drawInfo->m_drawable) != nullptr)
					{

//            now handled above in the cheater foil <<<<<<<<<<<<
//						if (draw->isDrawableEffectivelyHidden() || draw->getFullyObscuredByShroud())
//						{	robj->Set_Visible(false);
//							continue;
//						}
						//assume normal rendering.
						drawInfo->m_flags = DrawableInfo::ERF_IS_NORMAL;	//clear any rendering flags that may be in effect.


						if (drawsTranslucent(draw, robj) && m_translucentObjectsCount < TheGlobalData->m_maxVisibleTranslucentObjects)
						{	drawInfo->m_flags |= DrawableInfo::ERF_IS_TRANSLUCENT;	//object is translucent
							m_translucentObjectsBuffer[m_translucentObjectsCount++] = robj;
						}
						if (TheGlobalData->m_enableBehindBuildingMarkers && TheGameLogic->getShowBehindBuildingMarkers())
						{
							//visible drawable. Check if it's either an occluder or occludee
							if (draw->isKindOf(KINDOF_STRUCTURE) && m_numPotentialOccluders < TheGlobalData->m_maxVisibleOccluderObjects)
							{
								//object which could occlude other objects that need to be visible.
								//Make sure this object is not translucent so it's not rendered twice (from m_potentialOccluders and m_translucentObjectsBuffer)
								if (drawInfo->m_flags ^ DrawableInfo::ERF_IS_TRANSLUCENT)
									m_potentialOccluders[m_numPotentialOccluders++]=robj;
								drawInfo->m_flags |= DrawableInfo::ERF_POTENTIAL_OCCLUDER;
							}
							else
							if (draw->getObject() &&
									(draw->isKindOf(KINDOF_SCORE) || draw->isKindOf(KINDOF_SCORE_CREATE) || draw->isKindOf(KINDOF_SCORE_DESTROY) || draw->isKindOf(KINDOF_MP_COUNT_FOR_VICTORY)) &&
									(draw->getObject()->getSafeOcclusionFrame()) <= currentFrame && m_numPotentialOccludees < TheGlobalData->m_maxVisibleOccludeeObjects)
							{
								//object which could be occluded but still needs to be visible.
								//We process transucent units twice (also in m_translucentObjectsBuffer) because we need to see them when occluded.
								m_potentialOccludees[m_numPotentialOccludees++]=robj;
								drawInfo->m_flags |= DrawableInfo::ERF_POTENTIAL_OCCLUDEE;
							}
							else
							if (drawInfo->m_flags == DrawableInfo::ERF_IS_NORMAL && m_numNonOccluderOrOccludee < TheGlobalData->m_maxVisibleNonOccluderOrOccludeeObjects)
							{
								//regular object with no custom effects but still needs to be delayed to get the occlusion feature to work correctly.
								//Make sure this object is not translucent so it's not rendered twice (from m_potentialOccluders and m_translucentObjectsBuffer)
								if (drawInfo->m_flags ^ DrawableInfo::ERF_IS_TRANSLUCENT)	//make sure not translucent
									m_nonOccludersOrOccludees[m_numNonOccluderOrOccludee++]=robj;
								drawInfo->m_flags |= DrawableInfo::ERF_IS_NON_OCCLUDER_OR_OCCLUDEE;
							}
						}


					}
				}

//				robj->Set_Visible(isVisible); //now handled above in the cheater foil
			}

			///@todo: We're not using LOD yet so I disabled this code. MW
			// Also, should check how multiple passes (reflections) get along
			// with the LOD manager - we're rendering double the load it thinks we are.
			// Prepare visible objects for LOD:
			//	if (robj->Is_Really_Visible()) {
			//			robj->Prepare_LOD(*camera);
			//		}
		}
	}

   Visibility_Checked = true;
}


 *
 */

