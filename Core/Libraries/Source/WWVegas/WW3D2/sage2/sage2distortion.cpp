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

// Tiberium Project @feature C&C4's distortion pass (see sage2distortion.h)
#include "sage2distortion.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <vector>
#include "camera.h"
#include "dx8caps.h"
#include "dx8wrapper.h"
#include "mesh.h"
#include "meshmdl.h"
#include "sage2globals.h"
#include "sage2scene.h"
#include "sage2ssao.h"
#include "sage2texture.h"
#include <string>
#include "ww3d.h"
#include "WWMath/wwmath.h"
#include "../shaders/distortion_apply_ps.h"		// from shaders/distortion_apply.asm (shaders/d3dasm.py)
#include "../shaders/distortion_particle_ps.h"	// from shaders/distortion_particle.asm
#include "../shaders/distortion_beam_ps.h"		// from shaders/distortion_beam.asm
#include "../shaders/distortion_object_ps.h"	// from shaders/distortion_object.asm

namespace
{
	enum InitState { NOT_TRIED, READY, UNAVAILABLE };

	// C&C4's values: PostFX_Distortion.scrapeh (the cleared shift: 0.5, 0.5, 1 stored as 127, 127, 255) and
	// GPUParticleDistortion.fx with CommonParticle.fxh (PARTICLE_VOLUME_SCALE: the soft edge over a fifth of the size)
	const D3DCOLOR NO_SHIFT = D3DCOLOR_ARGB(255, 127, 127, 255);
	const float SOFT_VOLUME = 5.0f;
	const float CORNERS[4][2] = { { -0.5f, -0.5f }, { 0.5f, -0.5f }, { 0.5f, 0.5f }, { -0.5f, 0.5f } };

	bool s_enabled = false;
	bool s_debug = false;
	InitState s_state = NOT_TRIED;
	IDirect3DPixelShader9* s_particleShader = nullptr;
	IDirect3DPixelShader9* s_applyShader = nullptr;
	IDirect3DPixelShader9* s_beamShader = nullptr;
	IDirect3DPixelShader9* s_objectShader = nullptr;
	IDirect3DTexture9* s_frameCopy = nullptr;		// the frame as the scene left it
	IDirect3DTexture9* s_shifts = nullptr;			// the shifts, copied out of the target
	UINT s_targetWidth = 0, s_targetHeight = 0;
	IDirect3DStateBlock9* s_savedState = nullptr;
	bool s_drawing = false;
	bool s_loggedOn = false;
	unsigned s_particlesDrawn = 0;
	unsigned s_beamsDrawn = 0;
	bool s_loggedBeams = false;
	unsigned s_meshesDrawn = 0;
	bool s_loggedMeshes = false;

	// the pass's view: set by Begin
	D3DVIEWPORT9 s_view;
	float s_viewProjection[16];		// row vectors, as Direct3D's
	float s_right[3], s_up[3], s_forward[3], s_eye[3];
	UINT s_frameWidth = 0, s_frameHeight = 0;
	IDirect3DTexture9* s_sceneDepth = nullptr;	// the scene's linear depth (soft edges), not owned

	struct ParticleVertex
	{
		float x, y, z, rhw;
		float t0[4];	// u, v, cos, sin
		float t1[4];	// red shift, green shift, alpha, view depth
		float t2[4];	// u, v on the frame, 5 / size, 1 for hard edges
	};
	std::vector<ParticleVertex> s_vertices;
	std::vector<unsigned short> s_indices;

	struct BeamVertex
	{
		float x, y, z, rhw;
		float t0[2];	// the first texture's u, v
		float t1[2];	// the second's
		float t2[2];	// the beam's x in the view: across it (right, up)
		float t3[2];	// its y: along it, towards the target
		float t4[2];	// its z: its facing
	};

	struct MeshVertex
	{
		float x, y, z, rhw;
		float t0[2];	// the normal map's u, v, tiled and scrolled
		float t1[2];	// the tangent frame's x in the view (right, up), times the vertex's strength
		float t2[2];	// its y
		float t3[3];	// its z, and the vertex's opacity
	};
	std::vector<MeshVertex> s_meshVertices;
	std::vector<unsigned short> s_meshIndices;
	std::vector<Vector3> s_meshPoints, s_meshNormals, s_meshAlongU, s_meshAlongV;
	std::vector<unsigned char> s_meshInFront;

	// C&C4's DistortingObject.fx: a vertex 300 away from the camera as strong as Kane's Wrath's, nearer stronger
	const float CNC4_STRENGTH = 500.0f;
	const float CNC4_STRENGTH_DISTANCE = 200.0f;

	template <class T> void Release(T*& p) { if (p) { p->Release(); p = nullptr; } }

	bool Init(IDirect3DDevice9* device)
	{
		s_state = UNAVAILABLE;
		if (DX8Wrapper::Get_Current_Caps()->Get_Pixel_Shader_Major_Version() < 2)
		{
			Sage2_Log("distortion: no pixel shader 2.0; none drawn");
			return false;
		}
		if (FAILED(device->CreatePixelShader(DistortionParticlePixelShader, &s_particleShader))
			|| FAILED(device->CreatePixelShader(DistortionApplyPixelShader, &s_applyShader))
			|| FAILED(device->CreatePixelShader(DistortionBeamPixelShader, &s_beamShader))
			|| FAILED(device->CreatePixelShader(DistortionObjectPixelShader, &s_objectShader)))
		{
			Release(s_particleShader);
			Release(s_applyShader);
			Release(s_beamShader);
			Release(s_objectShader);
			Sage2_Log("distortion: the shaders could not be made; none drawn");
			return false;
		}
		s_state = READY;
		return true;
	}

	bool Make_Targets(IDirect3DDevice9* device, UINT width, UINT height)
	{
		if (s_frameCopy != nullptr && s_shifts != nullptr && width == s_targetWidth && height == s_targetHeight)
			return true;
		Release(s_frameCopy);
		Release(s_shifts);
		if (FAILED(device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &s_frameCopy, nullptr))
			|| FAILED(device->CreateTexture(width, height, 1, D3DUSAGE_RENDERTARGET, D3DFMT_A8R8G8B8, D3DPOOL_DEFAULT, &s_shifts, nullptr)))
		{
			Release(s_frameCopy);
			Release(s_shifts);
			return false;
		}
		s_targetWidth = width;
		s_targetHeight = height;
		return true;
	}

	IDirect3DSurface9* Surface(IDirect3DTexture9* texture)
	{
		IDirect3DSurface9* surface = nullptr;
		if (texture == nullptr || FAILED(texture->GetSurfaceLevel(0, &surface)))
			return nullptr;
		return surface;
	}

	void Bind(IDirect3DDevice9* device, DWORD stage, IDirect3DBaseTexture9* texture, D3DTEXTUREFILTERTYPE filter, D3DTEXTUREFILTERTYPE mip,
		D3DTEXTUREADDRESS address)
	{
		device->SetTexture(stage, texture);
		device->SetSamplerState(stage, D3DSAMP_MINFILTER, filter);
		device->SetSamplerState(stage, D3DSAMP_MAGFILTER, filter);
		device->SetSamplerState(stage, D3DSAMP_MIPFILTER, mip);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSU, address);
		device->SetSamplerState(stage, D3DSAMP_ADDRESSV, address);
		device->SetSamplerState(stage, D3DSAMP_SRGBTEXTURE, FALSE);
	}

	// the texture coordinates as given, not generated or transformed (passes before leave theirs on the stages)
	void Plain_Coordinates(IDirect3DDevice9* device, DWORD stages)
	{
		for (DWORD s = 0; s < stages; ++s)
		{
			device->SetTextureStageState(s, D3DTSS_TEXCOORDINDEX, s);
			device->SetTextureStageState(s, D3DTSS_TEXTURETRANSFORMFLAGS, D3DTTFF_DISABLE);
		}
	}

	// a normal map by its name (Art\Textures\<name>.dds; a three-letter ending such as ".tga" dropped), or none
	IDirect3DBaseTexture9* Normal_Map(const char* named)
	{
		if (named == nullptr || named[0] == '\0')
			return nullptr;
		std::string name(named);
		const size_t dot = name.rfind('.');
		if (dot != std::string::npos && dot + 4 == name.size())
			name.erase(dot);
		return Sage2TextureClass::Get(name.c_str());
	}

	// a point in the world on the screen as Direct3D 9 draws a transformed vertex (see Draw_Particles); false behind
	// the camera
	bool To_Screen(const float world[3], float& x, float& y, float& z, float& rhw)
	{
		const float* m = s_viewProjection;
		const float cxp = world[0] * m[0] + world[1] * m[4] + world[2] * m[8] + m[12];
		const float cyp = world[0] * m[1] + world[1] * m[5] + world[2] * m[9] + m[13];
		const float czp = world[0] * m[2] + world[1] * m[6] + world[2] * m[10] + m[14];
		const float cwp = world[0] * m[3] + world[1] * m[7] + world[2] * m[11] + m[15];
		if (cwp <= 1.0e-4f)
			return false;
		rhw = 1.0f / cwp;
		x = (float)s_view.X + (cxp * rhw + 1.0f) * 0.5f * (float)s_view.Width - 0.5f;
		y = (float)s_view.Y + (1.0f - cyp * rhw) * 0.5f * (float)s_view.Height - 0.5f;
		z = s_view.MinZ + czp * rhw * (s_view.MaxZ - s_view.MinZ);
		return true;
	}

	// a unit vector at right angles to n
	Vector3 Any_Perpendicular(const Vector3& n)
	{
		Vector3 p;
		Vector3::Cross_Product(n, fabsf(n.Z) < 0.9f ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(1.0f, 0.0f, 0.0f), &p);
		p.Normalize();
		return p;
	}

	// a direction along the surface: its part at right angles to the normal, normalised; fallback when none is left
	Vector3 Along_Surface(const Vector3& direction, const Vector3& normal, const Vector3& fallback)
	{
		Vector3 d = direction - normal * Vector3::Dot_Product(normal, direction);
		const float length2 = d.Length2();
		if (length2 < 1.0e-12f)
			return fallback;
		return d * (1.0f / WWMath::Sqrt(length2));
	}
}

//-------------------------------------------------------------------------------------------------
void Sage2DistortionClass::Set_Enabled(bool enabled) { s_enabled = enabled; }
bool Sage2DistortionClass::Is_Enabled() { return s_enabled; }
void Sage2DistortionClass::Set_Debug(bool debug) { s_debug = debug; }

//-------------------------------------------------------------------------------------------------
bool Sage2DistortionClass::Begin(CameraClass& camera)
{
	if (!s_enabled || s_drawing)
		return false;
	IDirect3DDevice8* device8 = DX8Wrapper::_Get_D3D_Device8();
	if (device8 == nullptr)
		return false;
	IDirect3DDevice9* device = device8->Get_D3D9();
	if (s_state == NOT_TRIED)
		Init(device);
	if (s_state != READY)
		return false;
	IDirect3DSurface9* frame = nullptr;
	if (FAILED(device->GetRenderTarget(0, &frame)) || frame == nullptr)
		return false;
	D3DSURFACE_DESC desc;
	frame->GetDesc(&desc);
	IDirect3DSurface9* copy = nullptr;
	if (!Make_Targets(device, desc.Width, desc.Height) || (copy = Surface(s_frameCopy)) == nullptr)
	{
		frame->Release();
		return false;
	}
	if (s_savedState == nullptr && FAILED(device->CreateStateBlock(D3DSBT_ALL, &s_savedState)))
	{
		s_savedState = nullptr;
		copy->Release();
		frame->Release();
		return false;
	}
	s_frameWidth = desc.Width;
	s_frameHeight = desc.Height;

	// the scene's view and its camera's transforms, as the shroud's pass takes them (row vectors)
	device->GetViewport(&s_view);
	Matrix4x4 projectionMatrix;
	camera.Get_D3D_Projection_Matrix(&projectionMatrix);
	projectionMatrix = projectionMatrix.Transpose();
	Matrix3D cameraView;
	camera.Get_View_Matrix(&cameraView);
	const Matrix4x4 viewMatrix = Matrix4x4(cameraView).Transpose();
	const float* v = (const float*)&viewMatrix;
	const float* p = (const float*)&projectionMatrix;
	for (int r = 0; r < 4; ++r)
		for (int c = 0; c < 4; ++c)
			s_viewProjection[r * 4 + c] = v[r * 4 + 0] * p[0 * 4 + c] + v[r * 4 + 1] * p[1 * 4 + c] + v[r * 4 + 2] * p[2 * 4 + c] + v[r * 4 + 3] * p[3 * 4 + c];
	// the camera's right, up and the way it looks, in the world (W3D's camera looks down its -Z)
	const Matrix3D& transform = camera.Get_Transform();
	for (int i = 0; i < 3; ++i)
	{
		s_right[i] = transform[i][0];
		s_up[i] = transform[i][1];
		s_forward[i] = -transform[i][2];
		s_eye[i] = transform[i][3];
	}
	// the scene's linear depth for the soft edges (SSAO's, or else the deferred pre-pass's); none: hard edges
	s_sceneDepth = Sage2SSAOClass::Get_Scene_Depth_Texture();
	if (s_sceneDepth == nullptr)
		s_sceneDepth = Sage2SceneClass::Get_Linear_Depth_Texture();

	s_savedState->Capture();
	// the frame kept; its view cleared to no shift, the depth left for the distorters to be tested against
	device->StretchRect(frame, nullptr, copy, nullptr, D3DTEXF_NONE);
	copy->Release();
	frame->Release();
	device->Clear(0, nullptr, D3DCLEAR_TARGET, NO_SHIFT, 1.0f, 0);

	device->SetVertexShader(nullptr);
	device->SetRenderState(D3DRS_ZENABLE, D3DZB_TRUE);
	device->SetRenderState(D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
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
	device->SetRenderState(D3DRS_COLORWRITEENABLE, 0x0F);
	s_particlesDrawn = 0;
	s_beamsDrawn = 0;
	s_meshesDrawn = 0;
	s_drawing = true;
	return true;
}

//-------------------------------------------------------------------------------------------------
void Sage2DistortionClass::Draw_Particles(const Sage2DistortionParticle* particles, int count, const char* normalMap)
{
	if (!s_drawing || particles == nullptr || count <= 0 || normalMap == nullptr)
		return;
	IDirect3DBaseTexture9* texture = Normal_Map(normalMap);
	if (texture == nullptr)
		return;
	IDirect3DDevice9* device = DX8Wrapper::_Get_D3D_Device8()->Get_D3D9();

	// each particle a quad facing the camera, put on the screen here, as C&C4's vertex shader puts it: its corners
	// turned by mul(corner, [cos -sin; sin cos]) along the camera's right and up, the texture's v down the quad
	const float* m = s_viewProjection;
	const float halfW = 0.5f * (float)s_view.Width, halfH = 0.5f * (float)s_view.Height;
	const bool depthHere = s_sceneDepth != nullptr;
	s_vertices.clear();
	s_indices.clear();
	for (int i = 0; i < count; ++i)
	{
		const Sage2DistortionParticle& q = particles[i];
		if (q.size <= 0.0f || q.alpha <= 0.0f)
			continue;
		const float depth = (q.x - s_eye[0]) * s_forward[0] + (q.y - s_eye[1]) * s_forward[1] + (q.z - s_eye[2]) * s_forward[2];
		if (depth <= 0.0f)
			continue;
		const float c = WWMath::Cos(q.angle), s = WWMath::Sin(q.angle);
		ParticleVertex corner[4];
		bool behind = false;
		for (int k = 0; k < 4; ++k)
		{
			const float cx = CORNERS[k][0], cy = CORNERS[k][1];
			const float rx = (cx * c + cy * s) * q.size, ry = (-cx * s + cy * c) * q.size;
			const float wx = q.x + rx * s_right[0] + ry * s_up[0];
			const float wy = q.y + rx * s_right[1] + ry * s_up[1];
			const float wz = q.z + rx * s_right[2] + ry * s_up[2];
			const float cxp = wx * m[0] + wy * m[4] + wz * m[8] + m[12];
			const float cyp = wx * m[1] + wy * m[5] + wz * m[9] + m[13];
			const float czp = wx * m[2] + wy * m[6] + wz * m[10] + m[14];
			const float cwp = wx * m[3] + wy * m[7] + wz * m[11] + m[15];
			if (cwp <= 1.0e-4f)
			{
				behind = true;
				break;
			}
			const float rhw = 1.0f / cwp;
			// the pixel's continuous place (pixel centres at .5), and the vertex half a pixel before it, as Direct3D 9
			// samples at whole pixel coordinates
			const float px = (float)s_view.X + (cxp * rhw + 1.0f) * halfW;
			const float py = (float)s_view.Y + (1.0f - cyp * rhw) * halfH;
			ParticleVertex& vtx = corner[k];
			vtx.x = px - 0.5f;
			vtx.y = py - 0.5f;
			vtx.z = s_view.MinZ + czp * rhw * (s_view.MaxZ - s_view.MinZ);
			vtx.rhw = rhw;
			vtx.t0[0] = q.u0 + (cx + 0.5f) * q.cell;
			vtx.t0[1] = q.v0 + (0.5f - cy) * q.cell;
			vtx.t0[2] = c;
			vtx.t0[3] = s;
			vtx.t1[0] = q.shiftX;
			vtx.t1[1] = q.shiftY;
			vtx.t1[2] = q.alpha;
			vtx.t1[3] = depth;
			vtx.t2[0] = px / (float)s_frameWidth;
			vtx.t2[1] = py / (float)s_frameHeight;
			vtx.t2[2] = SOFT_VOLUME / q.size;
			vtx.t2[3] = q.soft && depthHere ? 0.0f : 1.0f;
		}
		if (behind || s_vertices.size() + 4 > 65535)
			continue;
		const unsigned short base = (unsigned short)s_vertices.size();
		for (int k = 0; k < 4; ++k)
			s_vertices.push_back(corner[k]);
		const unsigned short quad[6] = { base, (unsigned short)(base + 1), (unsigned short)(base + 2), base, (unsigned short)(base + 2), (unsigned short)(base + 3) };
		s_indices.insert(s_indices.end(), quad, quad + 6);
	}
	if (s_vertices.empty())
		return;

	device->SetPixelShader(s_particleShader);
	Bind(device, 0, texture, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTADDRESS_WRAP);
	Bind(device, 1, s_sceneDepth, D3DTEXF_POINT, D3DTEXF_NONE, D3DTADDRESS_CLAMP);
	Plain_Coordinates(device, 3);
	device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX3 | D3DFVF_TEXCOORDSIZE4(0) | D3DFVF_TEXCOORDSIZE4(1) | D3DFVF_TEXCOORDSIZE4(2));
	device->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, (UINT)s_vertices.size(), (UINT)(s_indices.size() / 3), &s_indices[0],
		D3DFMT_INDEX16, &s_vertices[0], sizeof(ParticleVertex));
	s_particlesDrawn += (unsigned)(s_vertices.size() / 4);
}

//-------------------------------------------------------------------------------------------------
void Sage2DistortionClass::Draw_Beams(const Sage2DistortionBeam* beams, int count)
{
	if (!s_drawing || beams == nullptr || count <= 0)
		return;
	IDirect3DDevice9* device = DX8Wrapper::_Get_D3D_Device8()->Get_D3D9();
	bool set = false;
	for (int i = 0; i < count; ++i)
	{
		const Sage2DistortionBeam& b = beams[i];
		IDirect3DBaseTexture9* texture1 = Normal_Map(b.texture1);
		IDirect3DBaseTexture9* texture2 = Normal_Map(b.texture2);
		if (texture1 == nullptr || texture2 == nullptr || b.width <= 0.0f)
			continue;

		// the strip a laser draws: from the muzzle to the target, as wide as the beam across it as it faces the camera
		float along[3] = { b.to[0] - b.from[0], b.to[1] - b.from[1], b.to[2] - b.from[2] };
		const float length = WWMath::Sqrt(along[0] * along[0] + along[1] * along[1] + along[2] * along[2]);
		if (length < 1.0e-3f)
			continue;
		for (int k = 0; k < 3; ++k)
			along[k] /= length;
		float toCamera[3];
		for (int k = 0; k < 3; ++k)
			toCamera[k] = s_eye[k] - 0.5f * (b.from[k] + b.to[k]);
		float across[3] = { along[1] * toCamera[2] - along[2] * toCamera[1], along[2] * toCamera[0] - along[0] * toCamera[2],
			along[0] * toCamera[1] - along[1] * toCamera[0] };
		const float acrossLength = WWMath::Sqrt(across[0] * across[0] + across[1] * across[1] + across[2] * across[2]);
		if (acrossLength < 1.0e-4f)
			continue;	// end on to the camera: no strip to see
		for (int k = 0; k < 3; ++k)
			across[k] /= acrossLength;
		const float facing[3] = { across[1] * along[2] - across[2] * along[1], across[2] * along[0] - across[0] * along[2],
			across[0] * along[1] - across[1] * along[0] };

		// LaserDistortion.fx turns the textures' normal by the beam's frame (its float3x3(-binormal, -tangent, normal)):
		// taken here from the textures' layout on the beam, as C&C4's normal maps are read on its particles: x along
		// the first texture's u (across the beam), y against its v (towards the target), z the beam's facing; each
		// as the view's right and up have it
		const float frame[3][2] =
		{
			{ across[0] * s_right[0] + across[1] * s_right[1] + across[2] * s_right[2], across[0] * s_up[0] + across[1] * s_up[1] + across[2] * s_up[2] },
			{ along[0] * s_right[0] + along[1] * s_right[1] + along[2] * s_right[2], along[0] * s_up[0] + along[1] * s_up[1] + along[2] * s_up[2] },
			{ facing[0] * s_right[0] + facing[1] * s_right[1] + facing[2] * s_right[2], facing[0] * s_up[0] + facing[1] * s_up[1] + facing[2] * s_up[2] },
		};

		// its corners, as a strip: the muzzle's two sides, then the target's
		BeamVertex corner[4];
		bool behind = false;
		const float half = 0.5f * b.width;
		for (int k = 0; k < 4 && !behind; ++k)
		{
			const float* end = k < 2 ? b.from : b.to;
			const float side = (k & 1) ? half : -half;
			const float world[3] = { end[0] + across[0] * side, end[1] + across[1] * side, end[2] + across[2] * side };
			BeamVertex& vtx = corner[k];
			behind = !To_Screen(world, vtx.x, vtx.y, vtx.z, vtx.rhw);
			vtx.t0[0] = b.u1[k & 1];
			vtx.t0[1] = b.v1[k >> 1];
			vtx.t1[0] = b.u2[k & 1];
			vtx.t1[1] = b.v2[k >> 1];
			for (int c = 0; c < 2; ++c)
			{
				vtx.t2[c] = frame[0][c];
				vtx.t3[c] = frame[1][c];
				vtx.t4[c] = frame[2][c];
			}
		}
		if (behind)
			continue;

		if (!set)
		{
			set = true;
			device->SetPixelShader(s_beamShader);
			Plain_Coordinates(device, 5);
			device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX5 | D3DFVF_TEXCOORDSIZE2(0) | D3DFVF_TEXCOORDSIZE2(1) | D3DFVF_TEXCOORDSIZE2(2)
				| D3DFVF_TEXCOORDSIZE2(3) | D3DFVF_TEXCOORDSIZE2(4));
		}
		Bind(device, 0, texture1, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTADDRESS_WRAP);
		Bind(device, 1, texture2, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTADDRESS_WRAP);
		device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, corner, sizeof(BeamVertex));
		++s_beamsDrawn;
	}
}

//-------------------------------------------------------------------------------------------------
bool Sage2DistortionClass::Read_Mesh(MeshClass* mesh, Sage2DistortionMeshInfo& info)
{
	MeshModelClass* model = mesh != nullptr ? mesh->Peek_Model() : nullptr;
	const char* text = model != nullptr ? model->Get_User_Text() : nullptr;
	if (text == nullptr || strstr(text, "Sage2Distortion=") == nullptr)
		return false;
	info.normalMap[0] = '\0';
	info.tiling[0] = info.tiling[1] = 1.0f;
	info.scroll[0] = info.scroll[1] = 0.0f;
	info.bumpScale = 1.0f;
	info.cnc4 = false;
	for (const char* p = text; *p != '\0';)
	{
		const char* end = strchr(p, '\n');
		const size_t length = end != nullptr ? (size_t)(end - p) : strlen(p);
		char line[256];
		const size_t kept = length < sizeof(line) - 1 ? length : sizeof(line) - 1;
		memcpy(line, p, kept);
		line[kept] = '\0';
		p += length;
		if (*p == '\n')
			++p;
		char* value = strchr(line, '=');
		if (value == nullptr)
			continue;
		*value++ = '\0';
		while (*value == ' ' || *value == '\t')
			++value;
		for (char* back = value + strlen(value); back > value && (back[-1] == ' ' || back[-1] == '\t' || back[-1] == '\r'); --back)
			back[-1] = '\0';
		if (strcmp(line, "Sage2Game") == 0)
			info.cnc4 = strcmp(value, "C4") == 0;
		else if (strcmp(line, "NormalMap") == 0)
		{
			strncpy(info.normalMap, value, sizeof(info.normalMap) - 1);
			info.normalMap[sizeof(info.normalMap) - 1] = '\0';
		}
		else if (strcmp(line, "BumpScale") == 0)
			info.bumpScale = (float)strtod(value, nullptr);
		else if (strcmp(line, "TexCoordTransform_0") == 0)
		{
			float v[4] = { 1.0f, 1.0f, 0.0f, 0.0f };
			char* at = value;
			for (int i = 0; i < 4; ++i)
			{
				char* next = nullptr;
				const float f = (float)strtod(at, &next);
				if (next == at)
					break;
				v[i] = f;
				at = next;
			}
			info.tiling[0] = v[0];
			info.tiling[1] = v[1];
			info.scroll[0] = v[2];
			info.scroll[1] = v[3];
		}
	}
	return info.normalMap[0] != '\0';
}

//-------------------------------------------------------------------------------------------------
void Sage2DistortionClass::Find_Meshes(RenderObjClass* model, std::vector<MeshClass*>& meshes, std::vector<Sage2DistortionMeshInfo>& materials)
{
	if (model == nullptr)
		return;
	if (model->Class_ID() == RenderObjClass::CLASSID_MESH)
	{
		MeshClass* mesh = static_cast<MeshClass*>(model);
		Sage2DistortionMeshInfo info;
		if (Read_Mesh(mesh, info))
		{
			meshes.push_back(mesh);
			materials.push_back(info);
		}
		return;
	}
	for (int i = 0; i < model->Get_Num_Sub_Objects(); ++i)
	{
		RenderObjClass* sub = model->Get_Sub_Object(i);
		if (sub != nullptr)
		{
			Find_Meshes(sub, meshes, materials);
			sub->Release_Ref();
		}
	}
}

//-------------------------------------------------------------------------------------------------
void Sage2DistortionClass::Draw_Mesh(MeshClass& mesh, const Sage2DistortionMeshInfo& info, float opacity)
{
	if (!s_drawing || opacity < 0.004f)
		return;
	mesh.Get_Transform();	// (its container's bones posed as they are now, and what its animation hides)
	if (mesh.Is_Animation_Hidden())
		return;
	MeshModelClass* model = mesh.Peek_Model();
	if (model == nullptr)
		return;
	const int count = model->Get_Vertex_Count();
	const int triangleCount = model->Get_Polygon_Count();
	const TriIndex* triangles = model->Get_Polygon_Array();
	const Vector2* uvs = model->Get_UV_Array(0, 0);
	if (count <= 0 || count > 65535 || triangleCount <= 0 || triangles == nullptr || uvs == nullptr)
		return;
	IDirect3DBaseTexture9* texture = Normal_Map(info.normalMap);
	if (texture == nullptr)
		return;
	IDirect3DDevice9* device = DX8Wrapper::_Get_D3D_Device8()->Get_D3D9();

	// where its vertices are now in the world, with their normals: a skin as its bones have it (W3D draws skins in
	// the world), a mesh by its transform (a model particle's copy is sized on each axis: its normals turned by the
	// transform's cofactors, its inverse transpose but for a scale)
	s_meshPoints.resize(count);
	s_meshNormals.resize(count);
	if (model->Get_Flag(MeshGeometryClass::SKIN))
	{
		const RenderObjClass* container = mesh.Get_Container();
		if (container == nullptr || container->Get_HTree() == nullptr)
			return;
		mesh.Get_Deformed_Vertices(&s_meshPoints[0], &s_meshNormals[0]);
	}
	else
	{
		const Matrix3D& tm = mesh.Get_Transform();
		const Vector3* points = model->Get_Vertex_Array();
		const Vector3* normals = model->Get_Vertex_Normal_Array();
		if (points == nullptr || normals == nullptr)
			return;
		float cof[3][3];
		cof[0][0] = tm[1][1] * tm[2][2] - tm[1][2] * tm[2][1];
		cof[0][1] = tm[1][2] * tm[2][0] - tm[1][0] * tm[2][2];
		cof[0][2] = tm[1][0] * tm[2][1] - tm[1][1] * tm[2][0];
		cof[1][0] = tm[0][2] * tm[2][1] - tm[0][1] * tm[2][2];
		cof[1][1] = tm[0][0] * tm[2][2] - tm[0][2] * tm[2][0];
		cof[1][2] = tm[0][1] * tm[2][0] - tm[0][0] * tm[2][1];
		cof[2][0] = tm[0][1] * tm[1][2] - tm[0][2] * tm[1][1];
		cof[2][1] = tm[0][2] * tm[1][0] - tm[0][0] * tm[1][2];
		cof[2][2] = tm[0][0] * tm[1][1] - tm[0][1] * tm[1][0];
		const float det = tm[0][0] * cof[0][0] + tm[0][1] * cof[0][1] + tm[0][2] * cof[0][2];
		const float side = det < 0.0f ? -1.0f : 1.0f;
		for (int i = 0; i < count; ++i)
		{
			Matrix3D::Transform_Vector(tm, points[i], &s_meshPoints[i]);
			const Vector3& n = normals[i];
			s_meshNormals[i].Set(side * (cof[0][0] * n.X + cof[0][1] * n.Y + cof[0][2] * n.Z),
				side * (cof[1][0] * n.X + cof[1][1] * n.Y + cof[1][2] * n.Z),
				side * (cof[2][0] * n.X + cof[2][1] * n.Y + cof[2][2] * n.Z));
		}
	}

	// the tangent frame, as the converted mesh's own (measured on the Stealth Tank's and the Vertigo's: its binormal
	// along the texture's u, its tangent along its v): the surface's way along u and v, summed over the triangles
	s_meshAlongU.assign(count, Vector3(0.0f, 0.0f, 0.0f));
	s_meshAlongV.assign(count, Vector3(0.0f, 0.0f, 0.0f));
	for (int t = 0; t < triangleCount; ++t)
	{
		const int a = triangles[t].I, b = triangles[t].J, c = triangles[t].K;
		if (a >= count || b >= count || c >= count)
			continue;
		const Vector3 e1 = s_meshPoints[b] - s_meshPoints[a];
		const Vector3 e2 = s_meshPoints[c] - s_meshPoints[a];
		const float du1 = uvs[b].X - uvs[a].X, dv1 = uvs[b].Y - uvs[a].Y;
		const float du2 = uvs[c].X - uvs[a].X, dv2 = uvs[c].Y - uvs[a].Y;
		const float det = du1 * dv2 - du2 * dv1;
		if (fabsf(det) < 1.0e-12f)
			continue;
		const float r = 1.0f / det;
		const Vector3 alongU = (e1 * dv2 - e2 * dv1) * r;
		const Vector3 alongV = (e2 * du1 - e1 * du2) * r;
		s_meshAlongU[a] += alongU;
		s_meshAlongU[b] += alongU;
		s_meshAlongU[c] += alongU;
		s_meshAlongV[a] += alongV;
		s_meshAlongV[b] += alongV;
		s_meshAlongV[c] += alongV;
	}

	// each vertex on the screen: the map's coordinates (DistortingObject.fx: uv * TexCoordTransform_0.xy + Time *
	// TexCoordTransform_0.zw, the time W3D's own texture scrolls take), its frame (float3x3(-binormal, -tangent,
	// normal)) as the view's right and up have it, times its strength, and its opacity
	const double seconds = (double)WW3D::Get_Sync_Time() * 0.001;
	const float scrollU = (float)fmod(seconds * (double)info.scroll[0], 1.0);
	const float scrollV = (float)fmod(seconds * (double)info.scroll[1], 1.0);
	const Vector3 right(s_right[0], s_right[1], s_right[2]);
	const Vector3 up(s_up[0], s_up[1], s_up[2]);
	const unsigned* colors = info.cnc4 ? model->Get_Color_Array(0, false) : nullptr;
	s_meshVertices.resize(count);
	s_meshInFront.resize(count);
	for (int i = 0; i < count; ++i)
	{
		Vector3 normal = s_meshNormals[i];
		const float length2 = normal.Length2();
		normal = length2 > 1.0e-12f ? normal * (1.0f / WWMath::Sqrt(length2)) : Vector3(0.0f, 0.0f, 1.0f);
		const Vector3 binormal = Along_Surface(s_meshAlongU[i], normal, Any_Perpendicular(normal));
		Vector3 crossed;
		Vector3::Cross_Product(normal, binormal, &crossed);
		const Vector3 tangent = Along_Surface(s_meshAlongV[i], normal, crossed);
		const Vector3 axes[3] = { -binormal, -tangent, normal };

		float strengthX = 1.0f, strengthY = 1.0f, alpha = opacity;
		const Vector3& point = s_meshPoints[i];
		if (info.cnc4)
		{
			const float depth = (point.X - s_eye[0]) * s_forward[0] + (point.Y - s_eye[1]) * s_forward[1] + (point.Z - s_eye[2]) * s_forward[2];
			const float strength = CNC4_STRENGTH / (CNC4_STRENGTH_DISTANCE + (depth > 0.0f ? depth : 0.0f));
			strengthX = strengthY = strength;
			if (colors != nullptr)
			{
				const unsigned color = colors[i];	// (Direct3D's ARGB)
				strengthX *= (float)((color >> 16) & 0xFF) / 255.0f;
				strengthY *= (float)((color >> 8) & 0xFF) / 255.0f;
				alpha *= (float)((color >> 24) & 0xFF) / 255.0f;
			}
		}

		MeshVertex& vtx = s_meshVertices[i];
		const float world[3] = { point.X, point.Y, point.Z };
		s_meshInFront[i] = To_Screen(world, vtx.x, vtx.y, vtx.z, vtx.rhw) ? 1 : 0;
		vtx.t0[0] = uvs[i].X * info.tiling[0] + scrollU;
		vtx.t0[1] = uvs[i].Y * info.tiling[1] + scrollV;
		float* frame[3] = { vtx.t1, vtx.t2, vtx.t3 };
		for (int k = 0; k < 3; ++k)
		{
			frame[k][0] = Vector3::Dot_Product(axes[k], right) * strengthX;
			frame[k][1] = Vector3::Dot_Product(axes[k], up) * strengthY;
		}
		vtx.t3[2] = alpha;
	}

	// its triangles in front of the camera, wound as W3D draws them
	s_meshIndices.clear();
	for (int t = 0; t < triangleCount; ++t)
	{
		const int a = triangles[t].I, b = triangles[t].J, c = triangles[t].K;
		if (a >= count || b >= count || c >= count || !s_meshInFront[a] || !s_meshInFront[b] || !s_meshInFront[c])
			continue;
		s_meshIndices.push_back((unsigned short)a);
		s_meshIndices.push_back((unsigned short)b);
		s_meshIndices.push_back((unsigned short)c);
	}
	if (s_meshIndices.empty())
		return;

	// Kane's Wrath's leaves out the back faces (CullMode CW, as W3D's own meshes), C&C4's draws both sides
	const float constants[4] = { info.bumpScale, info.bumpScale, 1.0f, 0.0f };
	device->SetPixelShader(s_objectShader);
	device->SetPixelShaderConstantF(2, constants, 1);
	Bind(device, 0, texture, D3DTEXF_LINEAR, D3DTEXF_LINEAR, D3DTADDRESS_WRAP);
	Plain_Coordinates(device, 4);
	device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX4 | D3DFVF_TEXCOORDSIZE2(0) | D3DFVF_TEXCOORDSIZE2(1) | D3DFVF_TEXCOORDSIZE2(2)
		| D3DFVF_TEXCOORDSIZE3(3));
	device->SetRenderState(D3DRS_CULLMODE, info.cnc4 ? D3DCULL_NONE : D3DCULL_CW);
	device->DrawIndexedPrimitiveUP(D3DPT_TRIANGLELIST, 0, (UINT)count, (UINT)(s_meshIndices.size() / 3), &s_meshIndices[0],
		D3DFMT_INDEX16, &s_meshVertices[0], sizeof(MeshVertex));
	device->SetRenderState(D3DRS_CULLMODE, D3DCULL_NONE);
	++s_meshesDrawn;
}

//-------------------------------------------------------------------------------------------------
void Sage2DistortionClass::End()
{
	if (!s_drawing)
		return;
	s_drawing = false;
	IDirect3DDevice8* device8 = DX8Wrapper::_Get_D3D_Device8();
	IDirect3DDevice9* device = device8->Get_D3D9();
	IDirect3DSurface9* frame = nullptr;
	IDirect3DSurface9* shifts = Surface(s_shifts);
	if (SUCCEEDED(device->GetRenderTarget(0, &frame)) && frame != nullptr && shifts != nullptr && !s_debug)
	{
		device->StretchRect(frame, nullptr, shifts, nullptr, D3DTEXF_NONE);

		// the kept frame drawn back through the shifts, over the view
		device->SetRenderState(D3DRS_ZENABLE, D3DZB_FALSE);
		device->SetRenderState(D3DRS_ALPHABLENDENABLE, FALSE);
		device->SetPixelShader(s_applyShader);
		Bind(device, 0, s_frameCopy, D3DTEXF_LINEAR, D3DTEXF_NONE, D3DTADDRESS_CLAMP);
		Bind(device, 1, s_shifts, D3DTEXF_LINEAR, D3DTEXF_NONE, D3DTADDRESS_CLAMP);
		Plain_Coordinates(device, 1);
		struct Vertex { float x, y, z, rhw; float u, v; };
		const float W = (float)s_frameWidth, H = (float)s_frameHeight;
		const float x0 = (float)s_view.X - 0.5f, y0 = (float)s_view.Y - 0.5f;
		const float x1 = (float)(s_view.X + s_view.Width) - 0.5f, y1 = (float)(s_view.Y + s_view.Height) - 0.5f;
		const float u0 = (float)s_view.X / W, v0 = (float)s_view.Y / H;
		const float u1 = (float)(s_view.X + s_view.Width) / W, v1 = (float)(s_view.Y + s_view.Height) / H;
		const Vertex quad[4] =
		{
			{ x0, y0, 0.0f, 1.0f, u0, v0 },
			{ x1, y0, 0.0f, 1.0f, u1, v0 },
			{ x0, y1, 0.0f, 1.0f, u0, v1 },
			{ x1, y1, 0.0f, 1.0f, u1, v1 },
		};
		device->SetFVF(D3DFVF_XYZRHW | D3DFVF_TEX1);
		device->DrawPrimitiveUP(D3DPT_TRIANGLESTRIP, 2, quad, sizeof(Vertex));
	}
	if (shifts != nullptr)
		shifts->Release();
	if (frame != nullptr)
		frame->Release();
	for (DWORD s = 0; s < 3; ++s)
		device->SetTexture(s, nullptr);
	s_savedState->Apply();
	DX8Wrapper::Invalidate_Shader_Constants();
	device8->Invalidate_State();

	if (!s_loggedOn)
	{
		s_loggedOn = true;
		Sage2_Log("distortion: C&C4's pass, %ux%u, first drawn with %u particles, soft edges %s", s_frameWidth, s_frameHeight,
			s_particlesDrawn, s_sceneDepth != nullptr ? "on (the scene's linear depth)" : "off (no linear depth this frame)");
	}
	if (!s_loggedBeams && s_beamsDrawn > 0)
	{
		s_loggedBeams = true;
		Sage2_Log("distortion: the first distortion lasers drawn, %u (LaserDistortion.fx)", s_beamsDrawn);
	}
	if (!s_loggedMeshes && s_meshesDrawn > 0)
	{
		s_loggedMeshes = true;
		Sage2_Log("distortion: the first distortion meshes drawn, %u (DistortingObject.fx)", s_meshesDrawn);
	}
}

//-------------------------------------------------------------------------------------------------
void Sage2DistortionClass::Release_Resources()
{
	Release(s_savedState);	// it holds references to whatever was bound
	Release(s_frameCopy);
	Release(s_shifts);
	s_targetWidth = s_targetHeight = 0;
	s_drawing = false;
}

void Sage2DistortionClass::Shutdown()
{
	Release_Resources();
	Release(s_particleShader);
	Release(s_applyShader);
	Release(s_beamShader);
	Release(s_objectShader);
	s_state = NOT_TRIED;
	s_loggedOn = false;
	s_loggedBeams = false;
	s_loggedMeshes = false;
}
