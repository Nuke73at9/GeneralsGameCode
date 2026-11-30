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

// Tiberium Project @feature C&C4's selection outline (see sage2outline.h)

#include "sage2outline.h"

#include <vector>

#include "camera.h"
#include "dx8wrapper.h"
#include "hlod.h"
#include "mesh.h"
#include "meshmdl.h"
#include "sage2globals.h"

#include "../shaders/outline_fill_ps.h"	// from shaders/outline_*.asm (shaders/d3dasm.py)
#include "../shaders/outline_blur_ps.h"
#include "../shaders/outline_draw_ps.h"

namespace
{
	enum InitState { NOT_TRIED, READY, UNAVAILABLE };

	// C&C4's values (its Outlines.fx): the box blur's taps, how thick the spread may be before it
	// counts as the object's edge, and how much more solid the line is drawn
	const float TAP_DISTANCE = 1.5f;		// TEXEL_DISTANCE_FROM_CENTER, in the frame's texels
	const float ALPHA_CUTOFF = 0.35f;		// OUTLINE_ALPHA_CUTOFF
	const float ALPHA_MULTIPLIER = 6.0f;	// OUTLINE_ALPHA_MULTIPLIER
	const DWORD KIND_BITS = 0x3;			// STENCIL_BITS_ALL_SELECT_MODES
	// the marking draws the meshes' own geometry, not their materials: pulled this much nearer, so a
	// mesh its effect transformed a hair differently still passes the scene's depth test where it is seen
	const float MARK_DEPTH_BIAS = -0.00002f;
	const float MARK_SLOPE_BIAS = -1.0f;

	InitState s_state = NOT_TRIED;
	IDirect3DPixelShader9* s_fillShader = nullptr;
	IDirect3DPixelShader9* s_blurShader = nullptr;
	IDirect3DPixelShader9* s_drawShader = nullptr;
	IDirect3DStateBlock9* s_savedState = nullptr;
	IDirect3DTexture9* s_fill = nullptr;			// the kinds' colours, the frame's size
	IDirect3DSurface9* s_fillMultisample = nullptr;	// drawn into first when the frame is multisampled
	IDirect3DTexture9* s_spread = nullptr;			// the blurred fill, half size (C&C4's TextureSize)
	UINT s_width = 0, s_height = 0;
	D3DMULTISAMPLE_TYPE s_multisample = D3DMULTISAMPLE_NONE;
	DWORD s_multisampleQuality = 0;

	// while marking: the frame's target and depth buffer, and the scene's viewport
	bool s_marking = false;
	bool s_pending = false;		// the fill and its spread made, to be drawn over the frame
	IDirect3DSurface9* s_frame = nullptr;
	IDirect3DSurface9* s_depth = nullptr;
	D3DVIEWPORT9 s_viewport;
	bool s_loggedOn = false;
	std::vector<Vector3> s_skin;		// a skin's vertices, deformed

	template <class T> void Release(T*& p) { if (p) { p->Release(); p = nullptr; } }

	IDirect3DDevice9* Device() { return DX8Wrapper::_Get_D3D_Device8()->Get_D3D9(); }

	IDirect3DSurface9* Surface(IDirect3DTexture9* t)
	{
		IDirect3DSurface9* s = nullptr;
		if (t) t->GetSurfaceLevel(0, &s);
		return s;
	}

	bool Init(IDirect3DDevice9* device)
	{
		s_state = UNAVAILABLE;
		if (FAILED(device->CreatePixelShader(OutlineFillPixelShader, &s_fillShader))
			|| FAILED(device->CreatePixelShader(OutlineBlurPixelShader, &s_blurShader))
			|| FAILED(device->CreatePixelShader(OutlineDrawPixelShader, &s_drawShader)))
		{
			Release(s_fillShader);
			Release(s_blurShader);
			Release(s_drawShader);
			Sage2_Log("outline: the shaders could not be made; no selection outlines");
			return false;
		}
		s_state = READY;
		return true;
	}

	bool Make_Targets(IDirect3DDevice9* device, UINT w, UINT h, D3DMULTISAMPLE_TYPE multisample, DWORD quality)
	{
		if (s_fill != nullptr && s_width == w && s_height == h && s_multisample == multisample && s_multisampleQuality == quality)
			return true;
		Sage2OutlineClass::Release_Resources();
		s_width = w;
		s_height = h;
		s_multisample = multisample;
		s_multisampleQuality = quality;
		const UINT sw = w / 2 > 0 ? w / 2 : 1, sh = h / 2 > 0 ? h / 2 : 1;
		if (FAILED(device->CreateTexture(w, h, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &s_fill, nullptr))
			|| FAILED(device->CreateTexture(sw, sh, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &s_spread, nullptr))
			|| (multisample != D3DMULTISAMPLE_NONE
				&& FAILED(device->CreateRenderTarget(w, h, D3DFMT_A8R8G8B8, multisample, quality, FALSE, &s_fillMultisample, nullptr))))
		{
			Sage2OutlineClass::Release_Resources();
			Sage2_Log("outline: could not make the %ux%u targets", (unsigned)w, (unsigned)h);
			return false;
		}
		return true;
	}

	// a rectangle over the whole target (pretransformed: pixel centres on the texels' centres), with
	// one or four sets of texture coordinates, each offset by (dx, dy)
	void Draw_Rect(IDirect3DDevice9* device, UINT w, UINT h, int taps, const float offsets[4][2])
	{
		struct Vertex { float x, y, z, rhw; float uv[4][2]; };
		Vertex v[4];
		const float x0 = -0.5f, y0 = -0.5f, x1 = (float)w - 0.5f, y1 = (float)h - 0.5f;
		const float corners[4][4] = { { x0, y0, 0.0f, 0.0f }, { x1, y0, 1.0f, 0.0f }, { x0, y1, 0.0f, 1.0f }, { x1, y1, 1.0f, 1.0f } };
		for (int i = 0; i < 4; ++i)
		{
			v[i].x = corners[i][0];
			v[i].y = corners[i][1];
			v[i].z = 0.0f;
			v[i].rhw = 1.0f;
			for (int t = 0; t < 4; ++t)
			{
				v[i].uv[t][0] = corners[i][2] + (t < taps ? offsets[t][0] : 0.0f);
				v[i].uv[t][1] = corners[i][3] + (t < taps ? offsets[t][1] : 0.0f);
			}
		}
		device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX4);
		device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, v, sizeof(Vertex));
	}

	void Bind_Texture(IDirect3DDevice9* device, DWORD stage, IDirect3DTexture9* texture, D3DTEXTUREFILTERTYPE filter)
	{
		device->SetTexture(stage, texture);
		device->SetSamplerState(stage, D3DSAMP_MINFILTER, filter);
		device->SetSamplerState(stage, D3DSAMP_MAGFILTER, filter);
		device->SetSamplerState(stage, D3DSAMP_MIPFILTER, D3DTEXF_NONE);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
		device->SetSamplerState(stage, D3DSAMP_SRGBTEXTURE, FALSE);
	}

	// the states every rectangle here draws with
	void Quad_States(IDirect3DDevice9* device)
	{
		device->SetVertexShader(nullptr);
		device->SetRenderState(D3DRS_ZENABLE, FALSE);
		device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
		device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
		device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		device->SetRenderState(D3DRS_FOGENABLE, FALSE);
		device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
		device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
		device->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0F);
	}
}

//-------------------------------------------------------------------------------------------------
bool Sage2OutlineClass::Begin_Marking(CameraClass& camera)
{
	s_pending = false;
	if (s_marking || !DX8Wrapper::Has_Stencil())
		return false;
	IDirect3DDevice9* device = Device();
	if (device == nullptr || (s_state == NOT_TRIED && !Init(device)) || s_state != READY)
		return false;
	device->GetRenderTarget(0, &s_frame);
	device->GetDepthStencilSurface(&s_depth);
	if (s_frame == nullptr || s_depth == nullptr)
	{
		Release(s_frame);
		Release(s_depth);
		return false;
	}
	D3DSURFACE_DESC frameDesc, depthDesc;
	s_frame->GetDesc(&frameDesc);
	s_depth->GetDesc(&depthDesc);
	if (depthDesc.Width < frameDesc.Width || depthDesc.Height < frameDesc.Height
		|| !Make_Targets(device, frameDesc.Width, frameDesc.Height, depthDesc.MultiSampleType, depthDesc.MultiSampleQuality))
	{
		Release(s_frame);
		Release(s_depth);
		return false;
	}
	if (!s_loggedOn)
	{
		s_loggedOn = true;
		Sage2_Log("outline: on, %ux%u (spread at %ux%u)%s", (unsigned)s_width, (unsigned)s_height,
			(unsigned)(s_width / 2), (unsigned)(s_height / 2), s_fillMultisample != nullptr ? ", multisampled" : "");
	}

	if ((s_savedState == nullptr && FAILED(device->CreateStateBlock(D3DSBT_ALL, &s_savedState))) || s_savedState == nullptr)
	{
		Release(s_frame);
		Release(s_depth);
		return false;
	}

	// the meshes' geometry alone, depth-tested against the scene's (so only what is seen marks the
	// stencil), no colour. The whole stencil is cleared: Zero Hour's shadows and behind-building
	// markers are done with it by now. Everything set here goes back in End_Marking.
	s_savedState->Capture();
	device->GetViewport(&s_viewport);
	const D3DVIEWPORT9 whole = { 0, 0, s_width, s_height, 0.0f, 1.0f };
	device->SetViewport(&whole);
	device->Clear(0, nullptr, D3DCLEAR_STENCIL, 0, 1.0f, 0);
	device->SetViewport(&s_viewport);

	Matrix4x4 projection;
	camera.Get_D3D_Projection_Matrix(&projection);
	projection = projection.Transpose();
	Matrix3D view;
	camera.Get_View_Matrix(&view);
	Matrix4x4 view4 = Matrix4x4(view).Transpose();
	device->SetTransform(D3DTS_PROJECTION, (const D3DMATRIX*)&projection);
	device->SetTransform(D3DTS_VIEW, (const D3DMATRIX*)&view4);
	device->SetVertexShader(nullptr);
	device->SetPixelShader(nullptr);
	device->SetFVF(D3DFVF_XYZ);
	device->SetRenderState(D3DRS_LIGHTING, FALSE);
	device->SetRenderState(D3DRS_FOGENABLE, FALSE);
	device->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
	device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
	device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZWRITEENABLE, FALSE);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
	const float bias = MARK_DEPTH_BIAS, slope = MARK_SLOPE_BIAS;
	device->SetRenderState(D3DRS_DEPTHBIAS, *(const DWORD*)&bias);
	device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, *(const DWORD*)&slope);
	device->SetRenderState(D3DRS_STENCILENABLE, TRUE);
	device->SetRenderState(D3DRS_TWOSIDEDSTENCILMODE, FALSE);
	device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_ALWAYS);
	device->SetRenderState(D3DRS_STENCILPASS, D3DSTENCILOP_REPLACE);
	device->SetRenderState(D3DRS_STENCILFAIL, D3DSTENCILOP_KEEP);
	device->SetRenderState(D3DRS_STENCILZFAIL, D3DSTENCILOP_KEEP);
	device->SetRenderState(D3DRS_STENCILMASK, 0xFFFFFFFF);
	device->SetRenderState(D3DRS_STENCILWRITEMASK, KIND_BITS);
	device->SetRenderState(D3DRS_STENCILREF, 0);
	s_marking = true;
	return true;
}

//-------------------------------------------------------------------------------------------------
void Sage2OutlineClass::Mark(RenderObjClass* model, int kind)
{
	if (!s_marking || model == nullptr || !model->Is_Not_Hidden_At_All())
		return;
	IDirect3DDevice9* device = Device();
	if (model->Class_ID() == RenderObjClass::CLASSID_MESH)
	{
		MeshClass* mesh = static_cast<MeshClass*>(model);
		MeshModelClass* data = mesh->Peek_Model();
		const int vertices = data != nullptr ? data->Get_Vertex_Count() : 0;
		const int triangles = data != nullptr ? (int)data->Get_Polygon_Count() : 0;
		// what is blended over the frame (glows, light cones, dust) has no outline; camera-facing parts
		// are drawn turned, so they are left out too
		if (vertices <= 0 || vertices > 65535 || triangles <= 0
			|| data->Get_Flag(MeshGeometryClass::ALIGNED) || data->Get_Flag(MeshGeometryClass::ORIENTED)
			|| data->Get_Single_Shader().Get_Dst_Blend_Func() != ShaderClass::DSTBLEND_ZERO)
			return;
		const Vector3* points = nullptr;
		Matrix3D world(true);
		if (data->Get_Flag(MeshGeometryClass::SKIN))
		{
			// a skin's vertices as its draw deforms them, in the world
			if (mesh->Get_Container() == nullptr || mesh->Get_Container()->Get_HTree() == nullptr)
				return;
			s_skin.resize((size_t)vertices);
			mesh->Get_Deformed_Vertices(&s_skin[0]);
			points = &s_skin[0];
		}
		else
		{
			points = data->Get_Vertex_Array();
			world = mesh->Get_Transform();
		}
		if (points == nullptr)
			return;
		Matrix4x4 world4 = Matrix4x4(world).Transpose();
		device->SetTransform(D3DTS_WORLD, (const D3DMATRIX*)&world4);
		device->SetRenderState(D3DRS_STENCILREF, (DWORD)kind & KIND_BITS);
		device->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, (UINT)vertices, (UINT)triangles, data->Get_Polygon_Array(),
			D3DFMT_INDEX16, points, sizeof(Vector3));
		return;
	}
	if (model->Class_ID() == RenderObjClass::CLASSID_HLOD)
	{
		// the level of detail drawn, and what is added to every level
		HLodClass* hlod = static_cast<HLodClass*>(model);
		const int lod = hlod->Get_LOD_Level();
		for (int i = 0; i < hlod->Get_Lod_Model_Count(lod); ++i)
			Mark(hlod->Peek_Lod_Model(lod, i), kind);
		for (int i = 0; i < hlod->Get_Additional_Model_Count(); ++i)
			Mark(hlod->Peek_Additional_Model(i), kind);
		return;
	}
	for (int i = 0; i < model->Get_Num_Sub_Objects(); ++i)
	{
		RenderObjClass* sub = model->Get_Sub_Object(i);
		if (sub != nullptr)
		{
			Mark(sub, kind);
			sub->Release_Ref();
		}
	}
}

//-------------------------------------------------------------------------------------------------
void Sage2OutlineClass::End_Marking(const float colors[KIND_COUNT][3], unsigned kinds, float intensity)
{
	if (!s_marking)
		return;
	s_marking = false;
	s_pending = false;
	IDirect3DDevice9* device = Device();

	if (kinds != 0)
	{
		Quad_States(device);
		device->SetRenderState(D3DRS_DEPTHBIAS, 0);
		device->SetRenderState(D3DRS_SLOPESCALEDEPTHBIAS, 0);
		device->SetRenderState(D3DRS_STENCILWRITEMASK, 0);
		device->SetRenderState(D3DRS_STENCILMASK, KIND_BITS);
		device->SetRenderState(D3DRS_STENCILFUNC, D3DCMP_EQUAL);

		// 1. each kind's pixels in its colour (C&C4's FillSelected, FillHoverSelect, FillHoverAttack)
		IDirect3DSurface9* fill = s_fillMultisample;
		if (fill != nullptr)
			fill->AddRef();
		else
			fill = Surface(s_fill);
		device->SetRenderTarget(0, fill);
		Release(fill);
		const D3DVIEWPORT9 whole = { 0, 0, s_width, s_height, 0.0f, 1.0f };
		device->SetViewport(&whole);
		device->Clear(0, nullptr, D3DCLEAR_TARGET, 0, 1.0f, 0);
		device->SetRenderState(D3DRS_STENCILENABLE, TRUE);
		device->SetPixelShader(s_fillShader);
		for (int kind = KIND_SELECTED; kind < KIND_COUNT; ++kind)
		{
			if ((kinds & (1u << kind)) == 0)
				continue;
			const float color[4] = { colors[kind][0], colors[kind][1], colors[kind][2], 1.0f };
			device->SetPixelShaderConstantF(0, color, 1);
			device->SetRenderState(D3DRS_STENCILREF, (DWORD)kind);
			Draw_Rect(device, s_width, s_height, 0, nullptr);
		}
		IDirect3DSurface9* fillSurface = Surface(s_fill);
		if (s_fillMultisample != nullptr)
			device->StretchRect(s_fillMultisample, nullptr, fillSurface, nullptr, D3DTEXF_NONE);
		Release(fillSurface);

		// 2. spread at half size: four taps a texel and a half away diagonally (C&C4's BlurBox)
		IDirect3DSurface9* spreadSurface = Surface(s_spread);
		const UINT sw = s_width / 2 > 0 ? s_width / 2 : 1, sh = s_height / 2 > 0 ? s_height / 2 : 1;
		device->SetRenderTarget(0, spreadSurface);
		Release(spreadSurface);
		device->SetDepthStencilSurface(nullptr);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetPixelShader(s_blurShader);
		const float scale[4] = { intensity * 0.25f, intensity * 0.25f, intensity * 0.25f, 0.25f };
		device->SetPixelShaderConstantF(0, scale, 1);
		Bind_Texture(device, 0, s_fill, D3DTEXF_LINEAR);
		const float dx = TAP_DISTANCE / (float)s_width, dy = TAP_DISTANCE / (float)s_height;
		const float taps[4][2] = { { -dx, -dy }, { -dx, dy }, { dx, -dy }, { dx, dy } };
		Draw_Rect(device, sw, sh, 4, taps);
		device->SetTexture(0, nullptr);
		s_pending = true;
	}

	// everything as the scene left it (the state block taken as the marking began)
	device->SetRenderTarget(0, s_frame);
	device->SetDepthStencilSurface(s_depth);
	s_savedState->Apply();
	DX8Wrapper::Invalidate_Shader_Constants();
	Release(s_frame);
	Release(s_depth);
}

//-------------------------------------------------------------------------------------------------
void Sage2OutlineClass::Draw_Pending()
{
	if (!s_pending)
		return;
	s_pending = false;
	IDirect3DDevice9* device = Device();
	IDirect3DSurface9* frame = nullptr;
	if (device == nullptr || s_savedState == nullptr || FAILED(device->GetRenderTarget(0, &frame)) || frame == nullptr)
		return;
	D3DSURFACE_DESC desc;
	frame->GetDesc(&desc);
	if (desc.Width == s_width && desc.Height == s_height)
	{
		// 3. over the frame where no marked object is (the fill, in place of C&C4's stencil test),
		// leaving out the thick part (C&C4's DrawWithStencil)
		s_savedState->Capture();
		Quad_States(device);
		const D3DVIEWPORT9 whole = { 0, 0, s_width, s_height, 0.0f, 1.0f };
		device->SetViewport(&whole);
		device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, TRUE);
		device->SetRenderState(D3DRS_SRCBLEND, D3DBLEND_SRCALPHA);
		device->SetRenderState(D3DRS_DESTBLEND, D3DBLEND_INVSRCALPHA);
		device->SetRenderState(D3DRS_BLENDOP, D3DBLENDOP_ADD);
		device->SetPixelShader(s_drawShader);
		const float cut[4] = { ALPHA_CUTOFF, ALPHA_MULTIPLIER, 0.5f, 0.0f };
		device->SetPixelShaderConstantF(0, cut, 1);
		Bind_Texture(device, 0, s_spread, D3DTEXF_LINEAR);
		Bind_Texture(device, 1, s_fill, D3DTEXF_POINT);
		Draw_Rect(device, s_width, s_height, 0, nullptr);
		device->SetTexture(0, nullptr);
		device->SetTexture(1, nullptr);
		s_savedState->Apply();
		DX8Wrapper::Invalidate_Shader_Constants();
	}
	frame->Release();
}

//-------------------------------------------------------------------------------------------------
void Sage2OutlineClass::Release_Resources()
{
	s_pending = false;
	Release(s_fill);
	Release(s_fillMultisample);
	Release(s_spread);
	Release(s_savedState);
	s_width = s_height = 0;
}

//-------------------------------------------------------------------------------------------------
void Sage2OutlineClass::Shutdown()
{
	Release_Resources();
	Release(s_fillShader);
	Release(s_blurShader);
	Release(s_drawShader);
	s_state = NOT_TRIED;
}
