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

// Tiberium Project @feature Meshes drawn with their SAGE 2 effect (see sage2material.h)

#include "sage2material.h"

#include <ctype.h>
#include <map>
#include <stdlib.h>
#include <string>
#include <string.h>
#include <vector>

#include "assetmgr.h"
#include "damagelook.h"
#include "dx8caps.h"
#include "dx8polygonrenderer.h"
#include "dx8vertexbuffer.h"
#include "dx8wrapper.h"
#include "htree.h"
#include "mesh.h"
#include "meshmdl.h"
#include "sage2builtin.h"
#include "sage2effect.h"
#include "sage2globals.h"
#include "sage2scene.h"
#include "sage2shadow.h"
#include "sage2terrain.h"
#include "texture.h"
#include "textureloader.h"
#include "vertmaterial.h"
#include "ww3d.h"
#include "WWLib/ffactory.h"
#include "WWLib/WWFILE.h"

namespace
{
	enum InitState { NOT_TRIED, READY, UNAVAILABLE };
	InitState s_state = NOT_TRIED;

	const char* EFFECT_DIRECTORY = "Art\\Shaders\\";
	const unsigned SIDE_STREAM = 1;
	const unsigned SIDE_STRIDE = 32;	// tangent 3, binormal 3, blend indices 4 bytes, colour 4 bytes

	//------------------------------------------------------------------------------------ effects
	struct EffectEntry
	{
		Sage2EffectClass* effect;	// nullptr: the file is missing or broken
	};
	std::map<std::string, EffectEntry> s_effects;

	std::string Lower(const char* s)
	{
		std::string out(s);
		for (size_t i = 0; i < out.size(); ++i)
			out[i] = (char)tolower((unsigned char)out[i]);
		return out;
	}

	Sage2EffectClass* Load_Effect(const std::string& name)
	{
		std::map<std::string, EffectEntry>::iterator it = s_effects.find(name);
		if (it != s_effects.end())
			return it->second.effect;
		EffectEntry entry;
		entry.effect = nullptr;
		std::string path = EFFECT_DIRECTORY + name + ".fxo";
		file_auto_ptr file(_TheFileFactory, path.c_str());
		if (file->Is_Available() && file->Open())
		{
			std::vector<unsigned char> data((size_t)file->Size());
			if (!data.empty() && file->Read(&data[0], (int)data.size()) == (int)data.size())
			{
				Sage2EffectClass* effect = new Sage2EffectClass;
				if (effect->Load(DX8Wrapper::_Get_D3D_Device8()->Get_D3D9(), &data[0], data.size(), name.c_str()))
				{
					Sage2GlobalsClass::Resolve_All(*effect);
					entry.effect = effect;
					Sage2_Log("effect %s: loaded, %d parameters, %d techniques", path.c_str(), effect->Get_Param_Count(), effect->Get_Technique_Count());
				}
				else
				{
					Sage2_Log("effect %s: %s", path.c_str(), effect->Get_Error().c_str());
					delete effect;
				}
			}
			else
				Sage2_Log("effect %s: could not read %u bytes", path.c_str(), (unsigned)data.size());
			file->Close();
		}
		else
		{
			Sage2_Log("effect %s: not found", path.c_str());
		}
		s_effects[name] = entry;
		return entry.effect;
	}

	//---------------------------------------------------------------------------- mesh materials
	struct MaterialTexture { int param; TextureClass* texture; };
	struct MaterialValue { int param; std::vector<float> values; };
	struct MaterialStandIn { int param; int binding; };	// Tiberium Project @feature "Key=*white"
	struct MeshMaterial
	{
		Sage2EffectClass* effect;
		int technique;			// the material's technique (deferred-lit when it is a High one)
		int forwardTechnique;	// its "_M" variant (per-pixel lighting without the deferred light buffers), or the same
		int prepassTechnique;	// _CreateDepthNormalMap, or -1
		int shadowTechnique;	// _CreateShadowMap (the mesh as a shadow caster), or -1
		bool treadScroll;		// a tread effect: the vertex colour's alpha scrolls the texture's U
		bool showsDamage;		// Tiberium Project: a procedural-damage effect (it has a DamagedTexture)
		std::string effectName;	// Tiberium Project: its effect's file name (lower case)
		std::vector<MaterialTexture> textures;
		std::vector<MaterialValue> values;
		std::vector<MaterialStandIn> standIns;
		MeshMaterial() : effect(nullptr), technique(-1), forwardTechnique(-1), prepassTechnique(-1), shadowTechnique(-1), treadScroll(false), showsDamage(false) {}
	};
	// mesh model (held) -> its material; a model without one is entered with effect == nullptr
	std::map<MeshModelClass*, MeshMaterial> s_materials;
	// Tiberium Project @feature C&C4's shader overrides (its ShaderOverrides.xml): one's own stealthed object
	// (ShaderOverride_Stealth), the structure being placed (ShaderOverride_BuildPlacementCursor), a disabled object
	// (ShaderOverride_EMP); for each, mesh model
	// (held by s_materials) -> its material drawn by the effect the override puts in its own's place
	enum OverrideLook { LOOK_STEALTH, LOOK_PLACEMENT, LOOK_DISABLED, LOOK_COUNT };
	std::map<MeshModelClass*, MeshMaterial> s_overrideMaterials[LOOK_COUNT];

	void Trim(std::string& s)
	{
		size_t a = 0, b = s.size();
		while (a < b && isspace((unsigned char)s[a])) ++a;
		while (b > a && isspace((unsigned char)s[b - 1])) --b;
		s = s.substr(a, b - a);
	}

	bool Parse_Number_List(const std::string& text, std::vector<float>& out)
	{
		out.clear();
		std::string lower = Lower(text.c_str());
		if (lower == "true" || lower == "yes") { out.push_back(1.0f); return true; }
		if (lower == "false" || lower == "no") { out.push_back(0.0f); return true; }
		const char* p = text.c_str();
		while (*p)
		{
			while (*p && (isspace((unsigned char)*p) || *p == ',' || *p == ';'))
				++p;
			if (!*p)
				break;
			char* end = nullptr;
			float v = (float)strtod(p, &end);
			if (end == p)
				return false;
			out.push_back(v);
			p = end;
		}
		return !out.empty();
	}

	void Build_Material(MeshModelClass* model, MeshMaterial& mat, const char* overrideEffect);

	const MeshMaterial& Find_Material(MeshModelClass* model)
	{
		std::map<MeshModelClass*, MeshMaterial>::iterator it = s_materials.find(model);
		if (it != s_materials.end())
			return it->second;
		model->Add_Ref();
		MeshMaterial& mat = s_materials[model];
		Build_Material(model, mat, nullptr);
		return mat;
	}

	// Tiberium Project @feature the effect a C&C4 shader override puts in place of a mesh's own (the first of its rules
	// that matches): nullptr keeps the mesh's own, "" draws it not at all (C&C4's Null.fx)
	const char* Override_Effect(int look, const std::string& own)
	{
		const bool factionDamage = own == "cnc4_object_gdi_proceduraldamage" || own == "cnc4_object_nod_proceduraldamage";
		switch (look)
		{
		case LOOK_STEALTH:
			// its effects for glows and beams, its plain W3D meshes and its terrain props keep their own; its
			// procedural-damage object effects take CNC4_Stealth_ProceduralDamage, every other CNC4_Stealth
			if (own == "cnc4_vfx" || own == "defaultw3d" || own == "cnc4_terrain_object")
				return nullptr;
			return (factionDamage || own == "cnc4_object_proceduraldamage") ? "cnc4_stealth_proceduraldamage" : "cnc4_stealth";
		case LOOK_PLACEMENT:
			// its plain W3D meshes and the buildings' damage fill are not drawn; GDI's and Nod's procedural-damage
			// object effects take CNC4_Placement_ProceduralDamage, every other CNC4_Placement
			if (own == "defaultw3d" || own == "buildingsgenericdamagefill")
				return "";
			return factionDamage ? "cnc4_placement_proceduraldamage" : "cnc4_placement";
		case LOOK_DISABLED:
			// its glows and plain W3D meshes take CNC4_VFX_Disabled, Mirror Plating its own disabled effect, the
			// procedural-damage object effects the EMP effect's procedural-damage form, every other the EMP effect
			if (own == "cnc4_vfx" || own == "defaultw3d")
				return "cnc4_vfx_disabled";
			if (own == "cnc4_object_gdi_mirrorplating")
				return "cnc4_object_gdi_mirrorplating_disabled";
			return (factionDamage || own == "cnc4_object_proceduraldamage") ? "cnc4_object_temp_emp_test_proceduraldamage" : "cnc4_object_temp_emp_test";
		}
		return nullptr;
	}

	// Tiberium Project @feature the mesh's material under a C&C4 shader override: the override's effect with the mesh's
	// own textures and values. nullptr when the rule keeps the mesh's own or the effect is missing (the mesh is then
	// drawn by its own)
	const MeshMaterial* Find_Override_Material(MeshModelClass* model, const MeshMaterial& own, int look)
	{
		const char* effect = Override_Effect(look, own.effectName);
		if (effect == nullptr || *effect == 0)
			return nullptr;
		std::map<MeshModelClass*, MeshMaterial>& materials = s_overrideMaterials[look];
		std::map<MeshModelClass*, MeshMaterial>::iterator it = materials.find(model);
		if (it == materials.end())
		{
			MeshMaterial& mat = materials[model];
			Build_Material(model, mat, effect);
			it = materials.find(model);
		}
		return it->second.effect != nullptr ? &it->second : nullptr;
	}

	void Build_Material(MeshModelClass* model, MeshMaterial& mat, const char* overrideEffect)
	{
		const char* text = model->Get_User_Text();
		if (text == nullptr || strstr(text, "Sage2Effect") == nullptr)
			return;

		// first pass: the effect
		std::string effectName, techniqueName = "Default";
		std::vector<std::pair<std::string, std::string> > lines;
		const char* p = text;
		while (*p)
		{
			const char* nl = strchr(p, '\n');
			std::string line = nl ? std::string(p, nl - p) : std::string(p);
			p = nl ? nl + 1 : p + strlen(p);
			size_t eq = line.find('=');
			if (eq == std::string::npos)
				continue;
			std::string key = line.substr(0, eq), value = line.substr(eq + 1);
			Trim(key);
			Trim(value);
			if (key == "Sage2Effect")
				effectName = Lower(value.c_str());
			else if (key == "Sage2Technique")
				techniqueName = value;
			else
				lines.push_back(std::make_pair(key, value));
		}
		if (effectName.empty())
			return;
		// Tiberium Project @feature another effect in its place (C&C4's shader overrides), with its Default technique
		if (overrideEffect != nullptr)
		{
			effectName = overrideEffect;
			techniqueName = "Default";
		}
		mat.effectName = effectName;	// Tiberium Project: kept when the effect is missing too (the overrides' rules read it)
		Sage2EffectClass* effect = Load_Effect(effectName);
		if (effect == nullptr)
			return;
		int technique = effect->Find_Technique(techniqueName.c_str());
		if (technique < 0)
			technique = effect->Find_Technique("Default");
		if (technique < 0)
			technique = 0;

		// second pass: the material's own parameters
		for (size_t i = 0; i < lines.size(); ++i)
		{
			int param = effect->Find_Param(lines[i].first.c_str());
			if (param < 0)
				continue;
			const Sage2EffectClass::Param& pr = effect->Get_Param(param);
			if (pr.type >= Sage2EffectClass::TYPE_TEXTURE && pr.type <= Sage2EffectClass::TYPE_TEXTURECUBE
				&& !lines[i].second.empty() && lines[i].second[0] == '*')
			{
				// Tiberium Project @feature one of the scene's stand-ins ("*white"): a converted Kane's
				// Wrath material drawn by a C&C4 effect whose house colour takes no C&C4 scroll
				MaterialStandIn si;
				si.param = param;
				si.binding = Sage2GlobalsClass::Stand_In_Binding(lines[i].second.c_str() + 1);
				if (si.binding != SAGE2_BIND_NONE)
					mat.standIns.push_back(si);
			}
			else if (pr.type >= Sage2EffectClass::TYPE_TEXTURE && pr.type <= Sage2EffectClass::TYPE_TEXTURECUBE)
			{
				MaterialTexture mt;
				mt.param = param;
				mt.texture = WW3DAssetManager::Get_Instance()->Get_Texture(lines[i].second.c_str());
				if (mt.texture != nullptr)
					mat.textures.push_back(mt);
			}
			else if (pr.paramClass <= Sage2EffectClass::CLASS_MATRIX_COLS)
			{
				MaterialValue mv;
				mv.param = param;
				if (Parse_Number_List(lines[i].second, mv.values))
					mat.values.push_back(mv);
			}
		}
		mat.effect = effect;
		mat.technique = technique;
		mat.treadScroll = effectName.find("tread") != std::string::npos;	// CNC4_Object_Tread*: SUPPORT_TREAD_SCROLLING
		// Tiberium Project @bugfix only C&C4's procedural-damage effects (SUPPORT_DAMAGETEXTURE) read the
		// bone's opacity as how intact the mesh is; the others take it as the mesh's opacity, so a damaged
		// unit's other meshes (lights, glass, a Kane's Wrath body) would fade out with its health
		mat.showsDamage = effect->Find_Param("DamagedTexture") >= 0;
		// the High techniques light from the deferred light buffers; until the scene renders those,
		// the Medium ones (forward per-pixel lighting) give the look
		std::string forward = std::string(effect->Get_Technique_Name(technique)) + "_M";
		mat.forwardTechnique = effect->Find_Technique(forward.c_str());
		if (mat.forwardTechnique < 0)
			mat.forwardTechnique = technique;
		mat.prepassTechnique = mat.forwardTechnique != technique ? effect->Find_Technique("_CreateDepthNormalMap") : -1;
		mat.shadowTechnique = effect->Find_Technique("_CreateShadowMap");
		Sage2_Log("mesh %s: %s, technique %s (forward %s, pre-pass %d), %u textures, %u values", model->Get_Name(), effectName.c_str(),
			effect->Get_Technique_Name(technique), effect->Get_Technique_Name(mat.forwardTechnique), mat.prepassTechnique,
			(unsigned)mat.textures.size(), (unsigned)mat.values.size());
	}

	//-------------------------------------------------------------------- Zero Hour's own meshes
	// Tiberium Project @feature A plain W3D mesh (one texture, lit by the material's colours, opaque
	// or alpha-tested) can be drawn by the effect C&C4 itself drew such meshes with, BasicW3D: lit by
	// the same lights as the C&C4-style terrain, under its shadow map and clouds, and deferred-lit
	// with it when Sage2ObjectShaders = deferred.
	int s_legacyMode = Sage2MaterialClass::LEGACY_OFF;
	bool s_legacyTried = false;
	MeshMaterial s_legacy;		// effect nullptr: BasicW3D is missing
	struct LegacyParams
	{
		int texture, ambient, diffuse, specular, emissive, shininess, alphaTest, culling, depthWrite, blendMode;
	} s_legacyParams;

	const MeshMaterial* Legacy_Material()
	{
		if (!s_legacyTried)
		{
			s_legacyTried = true;
			Sage2EffectClass* effect = Load_Effect("basicw3d");
			if (effect != nullptr)
			{
				s_legacyParams.texture = effect->Find_Param("Texture_0");
				s_legacyParams.ambient = effect->Find_Param("ColorAmbient");
				s_legacyParams.diffuse = effect->Find_Param("ColorDiffuse");
				s_legacyParams.specular = effect->Find_Param("ColorSpecular");
				s_legacyParams.emissive = effect->Find_Param("ColorEmissive");
				s_legacyParams.shininess = effect->Find_Param("Shininess");
				s_legacyParams.alphaTest = effect->Find_Param("AlphaTestEnable");
				s_legacyParams.culling = effect->Find_Param("CullingEnable");
				s_legacyParams.depthWrite = effect->Find_Param("DepthWriteEnable");
				s_legacyParams.blendMode = effect->Find_Param("BlendMode");
				s_legacy.technique = effect->Find_Technique("Default");
				s_legacy.forwardTechnique = effect->Find_Technique("Default_M");
				s_legacy.prepassTechnique = effect->Find_Technique("_CreateDepthNormalMap");
				s_legacy.shadowTechnique = -1;	// casters keep W3D's fixed-function draw
				if (s_legacy.technique >= 0 && s_legacy.forwardTechnique >= 0 && s_legacyParams.texture >= 0)
					s_legacy.effect = effect;
				Sage2_Log("Zero Hour meshes: %s", s_legacy.effect != nullptr ? "drawn with basicw3d where they qualify" : "basicw3d lacks its techniques, fixed-function draw kept");
			}
		}
		return s_legacy.effect != nullptr ? &s_legacy : nullptr;
	}

	// why a Zero Hour mesh keeps W3D's draw (counted for Sage2.log)
	enum LegacyRejection
	{
		REJECT_TEXTURE, REJECT_STAGE_1, REJECT_UNLIT, REJECT_TRANSLUCENT, REJECT_MAPPER, REJECT_COLOR_SOURCE,
		REJECT_GEOMETRY, REJECT_BLEND, REJECT_SHADER, ACCEPTED, LEGACY_OUTCOMES
	};
	unsigned s_legacyOutcomes[LEGACY_OUTCOMES];
	unsigned s_legacyCalls = 0;

	LegacyRejection Legacy_Check(MeshModelClass* model, TextureClass* base, TextureClass* stage1, const VertexMaterialClass* material)
	{
		if (base == nullptr || material == nullptr)
			return REJECT_TEXTURE;
		if (stage1 != nullptr)
			return REJECT_STAGE_1;
		VertexMaterialClass* vm = const_cast<VertexMaterialClass*>(material);	// the getters below aren't const
		if (!vm->Get_Lighting())
			return REJECT_UNLIT;
		if (vm->Get_Opacity() < 0.99f)
			return REJECT_TRANSLUCENT;
		if (vm->Peek_Mapper(0) != nullptr)
			return REJECT_MAPPER;
		if (vm->Get_Diffuse_Color_Source() != VertexMaterialClass::MATERIAL
			|| vm->Get_Ambient_Color_Source() != VertexMaterialClass::MATERIAL
			|| vm->Get_Emissive_Color_Source() != VertexMaterialClass::MATERIAL)
			return REJECT_COLOR_SOURCE;
		if (!model->Needs_Vertex_Normals() || model->Get_UV_Array_Count() < 1)
			return REJECT_GEOMETRY;
		ShaderClass shader;
		DX8Wrapper::Get_Shader(shader);
		if (shader.Get_Src_Blend_Func() != ShaderClass::SRCBLEND_ONE || shader.Get_Dst_Blend_Func() != ShaderClass::DSTBLEND_ZERO)
			return REJECT_BLEND;
		if (shader.Get_Texturing() != ShaderClass::TEXTURING_ENABLE || shader.Get_Primary_Gradient() != ShaderClass::GRADIENT_MODULATE
			|| shader.Get_Post_Detail_Color_Func() != ShaderClass::DETAILCOLOR_DISABLE)
			return REJECT_SHADER;
		return ACCEPTED;
	}

	/// A mesh BasicW3D draws as W3D would: one texture without a mapper, lit, colours from the
	/// material, and W3D's shader writing it opaque or alpha-tested. Everything else (glows, scrolling
	/// treads, vertex-coloured or detail-textured meshes, translucent ones) keeps W3D's own draw.
	bool Legacy_Eligible(MeshModelClass* model, TextureClass* base, TextureClass* stage1, const VertexMaterialClass* material)
	{
		if (s_legacyMode == Sage2MaterialClass::LEGACY_OFF)
			return false;
		LegacyRejection outcome = Legacy_Check(model, base, stage1, material);
		++s_legacyOutcomes[outcome];
		// what Zero Hour's meshes turned out to be, once, for Sage2.log
		if (++s_legacyCalls == 20000)
		{
			const unsigned* n = s_legacyOutcomes;
			Sage2_Log("Zero Hour meshes, first 20000 draws: %u through basicw3d; kept on W3D's draw: %u without a texture, %u with a second"
				" texture, %u unlit, %u translucent, %u with a texture mapper, %u vertex-coloured, %u without normals or UVs,"
				" %u blended, %u with another shader", n[ACCEPTED], n[REJECT_TEXTURE], n[REJECT_STAGE_1], n[REJECT_UNLIT],
				n[REJECT_TRANSLUCENT], n[REJECT_MAPPER], n[REJECT_COLOR_SOURCE], n[REJECT_GEOMETRY], n[REJECT_BLEND], n[REJECT_SHADER]);
		}
		return outcome == ACCEPTED;
	}

	//------------------------------------------------------------------------------ side streams
	// W3D's vertex buffers hold position, normal, colour and texture coordinates. The second
	// stream adds, per vertex of the same shared buffer, the tangent frame and the blend index.
	struct SideVertex
	{
		float tangent[3];
		float binormal[3];
		unsigned char blendIndices[4];
		DWORD color;			// opaque white: the effects read the vertex alpha as "how intact"
	};
	struct SideStream
	{
		IDirect3DVertexBuffer9* buffer;
		unsigned vertexCount;
		std::map<MeshModelClass*, unsigned> filled;	// model -> base vertex offset it was written at
		SideStream() : buffer(nullptr), vertexCount(0) {}
	};
	std::map<VertexBufferClass*, SideStream> s_sideStreams;	// shared vertex buffer (held) -> side stream
	std::map<MeshModelClass*, std::vector<SideVertex> > s_bindFrames;	// model -> its tangent frame at rest
	const unsigned VERTEX_BUFFER_OVERFLOW_OFFSET = 0xffff;	// dx8renderer: the skin did not fit this frame

	void Build_Tangent_Frame(MeshModelClass* model, std::vector<SideVertex>& out)
	{
		int nv = model->Get_Vertex_Count();
		const Vector3* pos = model->Get_Vertex_Array();
		const Vector3* nrm = model->Get_Vertex_Normal_Array();
		const Vector2* uv = model->Get_UV_Array_Count() > 0 ? model->Get_UV_Array(0, 0) : nullptr;
		const TriIndex* tris = model->Get_Polygon_Array();
		int np = model->Get_Polygon_Count();
		std::vector<Vector3> du((size_t)nv, Vector3(0, 0, 0)), dv((size_t)nv, Vector3(0, 0, 0));
		if (uv != nullptr)
		{
			for (int t = 0; t < np; ++t)
			{
				unsigned a = tris[t].I, b = tris[t].J, c = tris[t].K;
				if (a >= (unsigned)nv || b >= (unsigned)nv || c >= (unsigned)nv)
					continue;
				Vector3 e1 = pos[b] - pos[a], e2 = pos[c] - pos[a];
				Vector2 d1 = uv[b] - uv[a], d2 = uv[c] - uv[a];
				float det = d1.X * d2.Y - d2.X * d1.Y;
				if (WWMath::Fabs(det) < 1e-12f)
					continue;
				float r = 1.0f / det;
				Vector3 tu = (e1 * d2.Y - e2 * d1.Y) * r;	// dP/du
				Vector3 tv = (e2 * d1.X - e1 * d2.X) * r;	// dP/dv
				du[a] += tu; du[b] += tu; du[c] += tu;
				dv[a] += tv; dv[b] += tv; dv[c] += tv;
			}
		}
		out.resize((size_t)nv);
		for (int i = 0; i < nv; ++i)
		{
			Vector3 n = nrm ? nrm[i] : Vector3(0, 0, 1);
			// C&C4 art stores dP/dv as the "tangent" and dP/du as the "binormal" (its shaders build
			// the tangent frame as (-binormal, -tangent, normal)); keep to that
			Vector3 t = dv[i] - n * Vector3::Dot_Product(n, dv[i]);
			Vector3 b = du[i] - n * Vector3::Dot_Product(n, du[i]);
			if (t.Length2() < 1e-12f || b.Length2() < 1e-12f)
			{
				// no usable texture mapping: any frame around the normal
				Vector3 helper = WWMath::Fabs(n.Z) < 0.9f ? Vector3(0, 0, 1) : Vector3(1, 0, 0);
				Vector3::Cross_Product(n, helper, &b);
				Vector3::Cross_Product(b, n, &t);
			}
			t.Normalize();
			b.Normalize();
			out[i].tangent[0] = t.X; out[i].tangent[1] = t.Y; out[i].tangent[2] = t.Z;
			out[i].binormal[0] = b.X; out[i].binormal[1] = b.Y; out[i].binormal[2] = b.Z;
			out[i].blendIndices[0] = out[i].blendIndices[1] = out[i].blendIndices[2] = out[i].blendIndices[3] = 0;
			out[i].color = 0xFFFFFFFF;
		}
	}

	const std::vector<SideVertex>& Bind_Frame(MeshModelClass* model)
	{
		std::map<MeshModelClass*, std::vector<SideVertex> >::iterator it = s_bindFrames.find(model);
		if (it == s_bindFrames.end())
		{
			it = s_bindFrames.insert(std::make_pair(model, std::vector<SideVertex>())).first;
			Build_Tangent_Frame(model, it->second);
		}
		return it->second;
	}

	// Skins are deformed on the CPU into a dynamic buffer every frame (world = identity); their
	// tangent frame turns with the bones the same way.
	void Deformed_Frame(MeshModelClass* model, const HTreeClass* htree, std::vector<SideVertex>& out)
	{
		const std::vector<SideVertex>& rest = Bind_Frame(model);
		const uint16* bones = model->Get_Vertex_Bone_Links();
		out = rest;
		if (bones == nullptr || htree == nullptr)
			return;
		for (size_t i = 0; i < out.size(); ++i)
		{
			const Matrix3D& tm = htree->Get_Transform(bones[i]);
			Vector3 t = tm.Rotate_Vector(Vector3(rest[i].tangent[0], rest[i].tangent[1], rest[i].tangent[2]));
			Vector3 b = tm.Rotate_Vector(Vector3(rest[i].binormal[0], rest[i].binormal[1], rest[i].binormal[2]));
			out[i].tangent[0] = t.X; out[i].tangent[1] = t.Y; out[i].tangent[2] = t.Z;
			out[i].binormal[0] = b.X; out[i].binormal[1] = b.Y; out[i].binormal[2] = b.Z;
		}
	}

	// Tiberium Project @feature the treads' scroll per model (render object), by bone, as its draw
	// module last set it (see Sage2MaterialClass::Set_Bone_Scroll)
	struct BoneScroll
	{
		unsigned frame;		// WW3D's frame count when set
		std::vector<std::pair<int, float> > bones;
	};
	std::map<const RenderObjClass*, BoneScroll> s_boneScrolls;

	const BoneScroll* Find_Bone_Scroll(const RenderObjClass* model)
	{
		std::map<const RenderObjClass*, BoneScroll>::const_iterator it = s_boneScrolls.find(model);
		if (it == s_boneScrolls.end() || WW3D::Get_Frame_Count() - it->second.frame > 2)
			return nullptr;	// not set lately: a model whose draw module stopped updating it
		return &it->second;
	}

	/// The skin's vertices bound to a scrolled bone carry its offset in their colour's alpha
	void Apply_Bone_Scroll(MeshModelClass* model, const BoneScroll& scroll, std::vector<SideVertex>& frame)
	{
		const uint16* links = model->Get_Vertex_Bone_Links();
		if (links == nullptr)
			return;
		static std::map<MeshModelClass*, bool> s_logged;
		if (!s_logged[model])
		{
			s_logged[model] = true;
			unsigned bound = 0;
			for (size_t i = 0; i < frame.size(); ++i)
				for (size_t b = 0; b < scroll.bones.size(); ++b)
					if (scroll.bones[b].first == (int)links[i])
					{
						++bound;
						break;
					}
			Sage2_Log("mesh %s: treads scrolled, %u of %u vertices on %u bones", model->Get_Name(), bound, (unsigned)frame.size(),
				(unsigned)scroll.bones.size());
		}
		for (size_t i = 0; i < frame.size(); ++i)
		{
			for (size_t b = 0; b < scroll.bones.size(); ++b)
			{
				if (scroll.bones[b].first == (int)links[i])
				{
					float offset = scroll.bones[b].second;
					offset -= (float)(int)offset;
					if (offset < 0.0f)
						offset += 1.0f;
					DWORD alpha = (DWORD)(offset * 255.0f + 0.5f);
					frame[i].color = (frame[i].color & 0x00FFFFFF) | ((alpha > 255 ? 255 : alpha) << 24);
					break;
				}
			}
		}
	}

	/// The side stream for the shared vertex buffer the mesh sits in, with the mesh's vertices
	/// written at its offset (a skin's every frame, with its current pose; a rigid mesh's once).
	IDirect3DVertexBuffer9* Side_Stream_For(VertexBufferClass* vb, MeshModelClass* model, unsigned baseVertex, const HTreeClass* skinTree, bool dynamic,
		const BoneScroll* scroll = nullptr)
	{
		if (vb == nullptr)
			return nullptr;
		std::map<VertexBufferClass*, SideStream>::iterator it = s_sideStreams.find(vb);
		if (it == s_sideStreams.end())
		{
			vb->Add_Ref();
			it = s_sideStreams.insert(std::make_pair(vb, SideStream())).first;
		}
		SideStream& side = it->second;
		unsigned count = vb->Get_Vertex_Count();
		if (side.buffer == nullptr || side.vertexCount != count)
		{
			if (side.buffer) side.buffer->Release();
			side.buffer = nullptr;
			side.filled.clear();
			side.vertexCount = count;
			IDirect3DDevice9* device = DX8Wrapper::_Get_D3D_Device8()->Get_D3D9();
			if (FAILED(device->CreateVertexBuffer(count * SIDE_STRIDE, D3DUSAGE_WRITEONLY, 0, D3DPOOL_MANAGED, &side.buffer, nullptr)))
			{
				side.buffer = nullptr;
				return nullptr;
			}
		}
		unsigned nv = (unsigned)model->Get_Vertex_Count();
		if (baseVertex + nv > count)
			return nullptr;
		std::map<MeshModelClass*, unsigned>::iterator f = side.filled.find(model);
		if (dynamic || f == side.filled.end() || f->second != baseVertex)
		{
			std::vector<SideVertex> frame;
			if (skinTree != nullptr)
				Deformed_Frame(model, skinTree, frame);
			else
				frame = Bind_Frame(model);
			if (scroll != nullptr)
				Apply_Bone_Scroll(model, *scroll, frame);
			void* p = nullptr;
			if (FAILED(side.buffer->Lock(baseVertex * SIDE_STRIDE, nv * SIDE_STRIDE, &p, 0)))
				return nullptr;
			memcpy(p, &frame[0], nv * SIDE_STRIDE);
			side.buffer->Unlock();
			side.filled[model] = baseVertex;
		}
		return side.buffer;
	}

	//------------------------------------------------------------------------------ declarations
	// one per fixed-function vertex format: its elements on stream 0, the side stream on stream 1
	std::map<DWORD, IDirect3DVertexDeclaration9*> s_declarations;

	IDirect3DVertexDeclaration9* Declaration_For(DWORD fvf)
	{
		std::map<DWORD, IDirect3DVertexDeclaration9*>::iterator it = s_declarations.find(fvf);
		if (it != s_declarations.end())
			return it->second;
		std::vector<D3DVERTEXELEMENT9> el;
		WORD offset = 0;
		D3DVERTEXELEMENT9 e;
		e.Stream = 0; e.Method = D3DDECLMETHOD_DEFAULT; e.UsageIndex = 0;
		DWORD position = fvf & D3DFVF_POSITION_MASK;
		if (position == D3DFVF_XYZ) { e.Offset = offset; e.Type = D3DDECLTYPE_FLOAT3; e.Usage = D3DDECLUSAGE_POSITION; el.push_back(e); offset += 12; }
		else if (position == D3DFVF_XYZRHW) { e.Offset = offset; e.Type = D3DDECLTYPE_FLOAT4; e.Usage = D3DDECLUSAGE_POSITIONT; el.push_back(e); offset += 16; }
		else { e.Offset = offset; e.Type = D3DDECLTYPE_FLOAT3; e.Usage = D3DDECLUSAGE_POSITION; el.push_back(e); offset += 12; offset += (WORD)(4 * ((position - D3DFVF_XYZB1) / 2 + 1)); }
		if (fvf & D3DFVF_NORMAL) { e.Offset = offset; e.Type = D3DDECLTYPE_FLOAT3; e.Usage = D3DDECLUSAGE_NORMAL; el.push_back(e); offset += 12; }
		if (fvf & D3DFVF_PSIZE) { e.Offset = offset; e.Type = D3DDECLTYPE_FLOAT1; e.Usage = D3DDECLUSAGE_PSIZE; el.push_back(e); offset += 4; }
		// W3D's diffuse colour is skipped: the effects read COLOR0's alpha as the damage blend, and
		// that must be 1 whatever W3D put there (the side stream provides it), and a missing input
		// would be whatever the driver defaults to
		if (fvf & D3DFVF_DIFFUSE) offset += 4;
		if (fvf & D3DFVF_SPECULAR) { e.Offset = offset; e.Type = D3DDECLTYPE_D3DCOLOR; e.Usage = D3DDECLUSAGE_COLOR; e.UsageIndex = 1; el.push_back(e); offset += 4; }
		unsigned texCount = (fvf & D3DFVF_TEXCOUNT_MASK) >> D3DFVF_TEXCOUNT_SHIFT;
		for (unsigned t = 0; t < texCount; ++t)
		{
			unsigned size = (fvf >> (16 + t * 2)) & 3;	// D3DFVF_TEXCOORDSIZEn: 0 = 2 floats, 3 = 1, 1 = 3, 2 = 4
			static const BYTE types[4] = { D3DDECLTYPE_FLOAT2, D3DDECLTYPE_FLOAT3, D3DDECLTYPE_FLOAT4, D3DDECLTYPE_FLOAT1 };
			static const WORD sizes[4] = { 8, 12, 16, 4 };
			e.Offset = offset; e.Type = types[size]; e.Usage = D3DDECLUSAGE_TEXCOORD; e.UsageIndex = (BYTE)t;
			el.push_back(e);
			offset += sizes[size];
		}
		// a mesh with one set of texture coordinates still has to feed TEXCOORD1 (damage): the same set
		if (texCount == 1)
		{
			e = el.back(); e.UsageIndex = 1; el.push_back(e);
		}
		e.Stream = SIDE_STREAM; e.UsageIndex = 0;
		e.Offset = 0; e.Type = D3DDECLTYPE_FLOAT3; e.Usage = D3DDECLUSAGE_TANGENT; el.push_back(e);
		e.Offset = 12; e.Type = D3DDECLTYPE_FLOAT3; e.Usage = D3DDECLUSAGE_BINORMAL; el.push_back(e);
		e.Offset = 24; e.Type = D3DDECLTYPE_UBYTE4; e.Usage = D3DDECLUSAGE_BLENDINDICES; el.push_back(e);
		e.Offset = 28; e.Type = D3DDECLTYPE_D3DCOLOR; e.Usage = D3DDECLUSAGE_COLOR; e.UsageIndex = 0; el.push_back(e);
		D3DVERTEXELEMENT9 end = D3DDECL_END();
		el.push_back(end);
		IDirect3DVertexDeclaration9* decl = nullptr;
		if (FAILED(DX8Wrapper::_Get_D3D_Device8()->Get_D3D9()->CreateVertexDeclaration(&el[0], &decl)))
			decl = nullptr;
		s_declarations[fvf] = decl;
		return decl;
	}

	//---------------------------------------------------------------------------------- the draw
	bool s_builtin = false;		// the current draw went to the built-in approximation
	bool s_srgb = false;		// the current draw writes sRGB
	Sage2EffectClass* s_current = nullptr;
	int s_currentTechnique = -1, s_currentPass = -1;	// Tiberium Project: its technique and pass

	bool Init()
	{
		s_state = UNAVAILABLE;
		IDirect3DDevice8* device = DX8Wrapper::_Get_D3D_Device8();
		Sage2_Log("device %p, pixel shader %d.x, vertex shader %d.x, deferred %s, sRGB write %s", (void*)device,
			device ? DX8Wrapper::Get_Current_Caps()->Get_Pixel_Shader_Major_Version() : 0,
			device ? DX8Wrapper::Get_Current_Caps()->Get_Vertex_Shader_Major_Version() : 0,
			device && Sage2SceneClass::Is_Available() ? "available" : "unavailable",
			device && Sage2SceneClass::Supports_SRGB_Write() ? "yes" : "no");
		if (device == nullptr
			|| DX8Wrapper::Get_Current_Caps()->Get_Pixel_Shader_Major_Version() < 3
			|| DX8Wrapper::Get_Current_Caps()->Get_Vertex_Shader_Major_Version() < 3)
			return false;
		s_state = READY;
		return true;
	}

	IDirect3DBaseTexture9* D3D_Texture(TextureClass* texture)
	{
		if (texture == nullptr)
			return nullptr;
		if (!texture->Is_Initialized())
			TextureLoader::Request_Foreground_Loading(texture);
		return texture->Peek_D3D_Base_Texture();
	}

	/// BasicW3D's material values from W3D's: the texture, the material's colours and W3D's states
	void Apply_Legacy_Values(Sage2EffectClass& effect, TextureClass* base, const VertexMaterialClass* material)
	{
		const LegacyParams& p = s_legacyParams;
		ShaderClass shader;
		DX8Wrapper::Get_Shader(shader);
		effect.Set_Texture(p.texture, D3D_Texture(base));
		Vector3 c;
		material->Get_Ambient(&c);
		effect.Set_Float(p.ambient, &c.X, 3);
		material->Get_Diffuse(&c);
		effect.Set_Float(p.diffuse, &c.X, 3);
		// Tiberium Project @bugfix W3D adds the material's specular only where the shader turns the
		// secondary gradient on (D3DRS_SPECULARENABLE); most of Zero Hour's meshes leave it off and
		// were never glossy. Passed as it was, it lit their flat parts white under a low sun.
		material->Get_Specular(&c);
		if (shader.Get_Secondary_Gradient() != ShaderClass::SECONDARY_GRADIENT_ENABLE)
			c.Set(0.0f, 0.0f, 0.0f);
		effect.Set_Float(p.specular, &c.X, 3);
		material->Get_Emissive(&c);
		effect.Set_Float(p.emissive, &c.X, 3);
		// W3D's specular power; C&C4 leaves BasicW3D's at 1 when an artist didn't set it
		float shininess = material->Get_Shininess();
		if (shininess < 1.0f)
			shininess = 1.0f;
		effect.Set_Float(p.shininess, &shininess, 1);
		// the effect's passes leave these states to the engine: W3D's shader has set them already,
		// and the values tell the shaders the same
		float v = shader.Get_Alpha_Test() == ShaderClass::ALPHATEST_ENABLE ? 1.0f : 0.0f;
		effect.Set_Float(p.alphaTest, &v, 1);
		v = shader.Get_Cull_Mode() == ShaderClass::CULL_MODE_ENABLE ? 1.0f : 0.0f;
		effect.Set_Float(p.culling, &v, 1);
		v = shader.Get_Depth_Mask() == ShaderClass::DEPTH_WRITE_ENABLE ? 1.0f : 0.0f;
		effect.Set_Float(p.depthWrite, &v, 1);
		v = 0.0f;	// opaque
		effect.Set_Float(p.blendMode, &v, 1);
	}
}

namespace
{
	bool Begin(MeshClass* mesh, TextureClass* base, TextureClass* damageSheet, const VertexMaterialClass* material, DX8PolygonRendererClass* renderer);
	bool Next_Pass();
	void End();

	// Tiberium Project @feature the mesh's top render object (the model that holds it)
	const RenderObjClass* Top_Of(const MeshClass* mesh)
	{
		const RenderObjClass* top = mesh;
		while (top->Get_Container() != nullptr)
			top = top->Get_Container();
		return top;
	}

	// Tiberium Project @feature whether a C&C4 shader override draws this mesh not at all (the structure being placed:
	// its plain W3D meshes and damage fill). Not when it is drawn as a shadow caster
	bool Hidden_By_Override(MeshClass* mesh)
	{
		if (mesh == nullptr || mesh->Peek_Model() == nullptr || Sage2ShadowClass::Is_Rendering() || Top_Of(mesh)->Get_Placement_Look() <= 0.0f)
			return false;
		if (s_state == NOT_TRIED)
			Init();
		if (s_state != READY)
			return false;
		const char* effect = Override_Effect(LOOK_PLACEMENT, Find_Material(mesh->Peek_Model()).effectName);
		return effect != nullptr && *effect == 0;
	}
}

//-------------------------------------------------------------------------------------------------
Sage2EffectClass* Sage2MaterialClass::Get_Effect(const char* name)
{
	if (DX8Wrapper::_Get_D3D_Device8() == nullptr)
		return nullptr;
	return Load_Effect(Lower(name));
}

//-------------------------------------------------------------------------------------------------
bool Sage2MaterialClass::Shrouds_Itself(MeshClass* mesh)
{
	if (mesh == nullptr || s_state != READY || Sage2TerrainClass::Get_Object_Shroud().texture == nullptr)
		return false;
	MeshModelClass* model = mesh->Peek_Model();
	if (model == nullptr)
		return false;
	const MeshMaterial& mat = Find_Material(model);
	if (mat.effect == nullptr)
		return false;
	// as Begin(): a skin that cannot be posed falls back to the built-in look, which has no shroud
	if (model->Get_Flag(MeshGeometryClass::SKIN) != 0
		&& (mesh->Get_Container() == nullptr || mesh->Get_Container()->Get_HTree() == nullptr
			|| (unsigned)mesh->Get_Base_Vertex_Offset() == VERTEX_BUFFER_OVERFLOW_OFFSET))
		return false;
	for (int i = 0; i < mat.effect->Get_Param_Count(); ++i)
		if (mat.effect->Get_Param(i).binding == SAGE2_BIND_TEXTURE_SHROUD)
			return true;
	return false;
}

bool Sage2MaterialClass::Render(MeshClass* mesh, TextureClass* base, TextureClass* damageSheet, const VertexMaterialClass* material,
	DX8PolygonRendererClass* renderer)
{
	if (Hidden_By_Override(mesh))
		return true;	// Tiberium Project: not drawn under a C&C4 shader override (its Null.fx)
	if (!Begin(mesh, base, damageSheet, material, renderer))
		return false;
	renderer->Render(mesh->Get_Base_Vertex_Offset());
	// Tiberium Project @bugfix the technique's further passes: C&C4's stealth and placement effects for its
	// procedural-damage meshes write the depth first, then blend the colour (only the depth was drawn)
	while (Next_Pass())
		renderer->Render(mesh->Get_Base_Vertex_Offset());
	End();
	return true;
}

namespace
{
bool Begin(MeshClass* mesh, TextureClass* base, TextureClass* damageSheet, const VertexMaterialClass* material, DX8PolygonRendererClass* renderer)
{
	if (mesh == nullptr || material == nullptr)
		return false;
	MeshModelClass* model = mesh->Peek_Model();
	if (model == nullptr)
		return false;
	if (s_state == NOT_TRIED)
		Init();
	if (s_state != READY)
		return false;

	const MeshMaterial* found = &Find_Material(model);
	bool skin = model->Get_Flag(MeshGeometryClass::SKIN) != 0;
	const HTreeClass* skinTree = (skin && mesh->Get_Container()) ? mesh->Get_Container()->Get_HTree() : nullptr;
	if (found->effect == nullptr || (skin && (skinTree == nullptr || (unsigned)mesh->Get_Base_Vertex_Offset() == VERTEX_BUFFER_OVERFLOW_OFFSET)))
	{
		if (Sage2ShadowClass::Is_Rendering())
			return false;	// a caster through W3D's fixed-function draw
		s_builtin = Sage2BuiltinMaterialClass::Begin(mesh, base, damageSheet, material);
		if (s_builtin || found->effect != nullptr)
			return s_builtin;
		// Tiberium Project @feature a plain Zero Hour mesh: BasicW3D, C&C4's effect for such meshes
		const MeshMaterial* plain = Legacy_Eligible(model, base, damageSheet, material) ? Legacy_Material() : nullptr;
		if (plain == nullptr || (skin && (skinTree == nullptr || (unsigned)mesh->Get_Base_Vertex_Offset() == VERTEX_BUFFER_OVERFLOW_OFFSET)))
			return false;
		found = plain;
	}
	// Tiberium Project @feature C&C4's shader overrides: one's own stealthed object drawn by its stealth effects, the
	// structure being placed by its placement effects, a disabled object by its EMP effects (not as a shadow caster: its
	// shadow is drawn as ever)
	bool stealthDraw = false;
	float placementOpacity = 0.0f;
	if (!Sage2ShadowClass::Is_Rendering())
	{
		const RenderObjClass* top = Top_Of(mesh);
		placementOpacity = top->Get_Placement_Look();
		const int look = placementOpacity > 0.0f ? LOOK_PLACEMENT
			: top->Get_Disabled_Look() ? LOOK_DISABLED : (top->Get_Stealth_Look() ? LOOK_STEALTH : -1);
		if (look >= 0 && found != &s_legacy && found->effect != nullptr)
		{
			const MeshMaterial* over = Find_Override_Material(model, *found, look);
			if (over != nullptr)
			{
				found = over;
				stealthDraw = look == LOOK_STEALTH;
			}
		}
	}
	const MeshMaterial& mat = *found;
	const bool legacy = found == &s_legacy;
	s_builtin = false;
	// Tiberium Project @bugfix a mesh with no caster technique, in the shadow pass: W3D's fixed-function draw writes the
	// depth, before any of the effect's textures are set (C&C4's water would copy the shadow map's target as its scene)
	if (Sage2ShadowClass::Is_Rendering() && mat.shadowTechnique < 0)
		return false;

	// W3D's own state first (textures, shader states, vertex and index buffers), so what the effect
	// sets on top is what the draw uses, and End() can put W3D's state back
	DX8Wrapper::Apply_Render_State_Changes();
	IDirect3DDevice8* device8 = DX8Wrapper::_Get_D3D_Device8();
	IDirect3DDevice9* device = device8->Get_D3D9();

	RenderStateStruct state;
	DX8Wrapper::Get_Render_State(state);
	unsigned baseVertex = (unsigned)mesh->Get_Base_Vertex_Offset();
	static const bool trace = getenv("SAGE2_TRACE") != nullptr;
	if (trace)
		printf("sage2 mesh %s: skin %d, %d verts, base %u, fvf %x, vb %p (%u verts, type %d), index base %u vba %u\n", mesh->Get_Name(),
			model->Get_Flag(MeshGeometryClass::SKIN) ? 1 : 0, model->Get_Vertex_Count(), baseVertex, (unsigned)device8->Get_Current_FVF(),
			(void*)state.vertex_buffers[0], state.vertex_buffers[0] ? (unsigned)state.vertex_buffers[0]->Get_Vertex_Count() : 0u,
			state.vertex_buffer_types[0], (unsigned)state.index_base_offset, (unsigned)state.vba_offset);
	// a skin sits in the dynamic buffer at its offset plus the accessor's; sorting (translucent)
	// meshes are copied into a dynamic buffer only when drawn, so they keep the built-in look
	bool dynamic = state.vertex_buffer_types[0] == BUFFER_TYPE_DYNAMIC_DX8;
	bool direct = dynamic || state.vertex_buffer_types[0] == BUFFER_TYPE_DX8;
	if (dynamic)
		baseVertex += (unsigned)state.vba_offset;
	// Tiberium Project @bugfix a rigid mesh shares its buffer with other models: its indices already
	// count from the buffer's start, and its vertices sit at its renderer's offset (its base offset
	// is 0). The side stream was written at 0 for every such model, so all but the first read
	// another model's tangents, or zeros: a vertex colour of 0, drawn black.
	else
		baseVertex += renderer->Get_Vertex_Offset();
	// Tiberium Project @feature a skin drawn with a tread effect: its treads' scroll (rewritten with
	// its pose every frame, as its vertex buffer is dynamic)
	const BoneScroll* scroll = (mat.treadScroll && skin && dynamic && mesh->Get_Container() != nullptr)
		? Find_Bone_Scroll(mesh->Get_Container()) : nullptr;
	IDirect3DVertexBuffer9* side = direct ? Side_Stream_For(state.vertex_buffers[0], model, baseVertex, skin ? skinTree : nullptr, dynamic, scroll) : nullptr;
	DWORD fvf = device8->Get_Current_FVF();
	IDirect3DVertexDeclaration9* decl = fvf ? Declaration_For(fvf) : nullptr;
	if (side == nullptr || decl == nullptr)
	{
		if (!legacy)
			Sage2_Log("mesh %s: no side stream (%p) or declaration (%p, fvf %x, buffer type %d)", model->Get_Name(), (void*)side, (void*)decl, (unsigned)fvf, state.vertex_buffer_types[0]);
		s_builtin = Sage2BuiltinMaterialClass::Begin(mesh, base, damageSheet, material);
		return s_builtin;
	}

	// the draw's values
	Sage2DrawState draw;
	draw.opacity = material->Get_Opacity();
	draw.damage = mat.showsDamage ? DamageLookClass::Get_Amount(mesh) : 0.0f;
	RenderObjClass* top = mesh;
	while (top->Get_Container() != nullptr)
		top = top->Get_Container();
	draw.houseColor = top->Get_ObjectColor() & 0x00FFFFFF;
	// Tiberium Project @feature the object's buff looks and upgrade flash (W3DModelDraw sets them on its model)
	const float* buff = top->Get_Buff_Look();
	for (int k = 0; k < 4; ++k)
	{
		draw.buffA[k] = buff[k];
		draw.buffB[k] = buff[4 + k];
	}
	draw.flashPct = top->Get_Flash_Pct();
	draw.targeted = top->Get_Target_Look();	// Tiberium Project
	// Tiberium Project @feature the stealth effect blends itself in its High technique; its forward-lit one blends
	// only below full opacity (the object is drawn opaque, not with the translucent objects): Zero Hour's own
	// see-through opacity for one's own stealthed units
	if (stealthDraw && draw.opacity > 0.5f)
		draw.opacity = 0.5f;
	// Tiberium Project @feature the structure being placed: see-through by its opacity (C&C4's placement effects, as its
	// object effects, blend below full opacity)
	if (placementOpacity > 0.0f && draw.opacity > placementOpacity)
		draw.opacity = placementOpacity;
	if (Sage2SceneClass::Get_Point_Light_Count() > 0)
	{
		const SphereClass& bounds = top->Get_Bounding_Sphere();
		draw.boundsCenter[0] = bounds.Center.X;
		draw.boundsCenter[1] = bounds.Center.Y;
		draw.boundsCenter[2] = bounds.Center.Z;
		draw.boundsRadius = bounds.Radius;
	}
	Sage2GlobalsClass::Apply(*mat.effect, draw);

	// the material's values
	for (size_t i = 0; i < mat.textures.size(); ++i)
		mat.effect->Set_Texture(mat.textures[i].param, D3D_Texture(mat.textures[i].texture));
	for (size_t i = 0; i < mat.values.size(); ++i)
		mat.effect->Set_Float(mat.values[i].param, &mat.values[i].values[0], (unsigned)mat.values[i].values.size());
	for (size_t i = 0; i < mat.standIns.size(); ++i)
		Sage2GlobalsClass::Apply_Stand_In(*mat.effect, mat.standIns[i].param, mat.standIns[i].binding);
	if (legacy)
		Apply_Legacy_Values(*mat.effect, base, material);

	device8->Set_Vertex_Declaration_Override(decl);
	device->SetStreamSource(SIDE_STREAM, side, 0, SIDE_STRIDE);

	// the High technique lights from the light buffers the scene computes for this mesh (in linear
	// space, so the frame buffer takes sRGB writes for it); otherwise the forward-lit one. In the
	// shadow pass the mesh is a caster: its effect's own depth-only, alpha-tested technique
	int technique = mat.forwardTechnique;
	s_srgb = false;
	if (Sage2ShadowClass::Is_Rendering())
	{
		if (mat.shadowTechnique < 0)
		{
			// no caster technique: W3D's fixed-function draw writes the depth
			device->SetStreamSource(SIDE_STREAM, nullptr, 0, 0);
			device8->Set_Vertex_Declaration_Override(nullptr);
			DX8Wrapper::Invalidate_Shader_Constants();
			return false;
		}
		technique = mat.shadowTechnique;
		Sage2ShadowClass::Count_Draw(false);
	}
	else if (mat.prepassTechnique >= 0 && (!legacy || s_legacyMode == Sage2MaterialClass::LEGACY_DEFERRED)
		&& Sage2SceneClass::Is_Enabled() && Sage2SceneClass::Supports_SRGB_Write())
	{
		IDirect3DVertexBuffer9* meshBuffer = static_cast<DX8VertexBufferClass*>(state.vertex_buffers[0])->Get_DX8_Vertex_Buffer();
		unsigned meshStride = state.vertex_buffers[0]->FVF_Info().Get_FVF_Size();
		if (Sage2SceneClass::Light_Mesh(*mat.effect, mat.prepassTechnique, mesh, renderer, meshBuffer, meshStride, decl))
		{
			technique = mat.technique;
			s_srgb = true;
			device->SetRenderState(D3DRS_SRGBWRITEENABLE, TRUE);
		}
	}
	static std::map<MeshModelClass*, int> s_loggedPath;
	static unsigned s_loggedLegacy = 0;	// Zero Hour's meshes are many: the first few only
	if (!Sage2ShadowClass::Is_Rendering() && s_loggedPath[model] != (s_srgb ? 2 : 1) && (!legacy || s_loggedLegacy++ < 12))
	{
		s_loggedPath[model] = s_srgb ? 2 : 1;
		Sage2_Log("mesh %s: drawn %s with technique %s", model->Get_Name(), s_srgb ? "deferred-lit" : "forward-lit", mat.effect->Get_Technique_Name(technique));
	}
	if (!mat.effect->Begin(device, technique, 0))
	{
		Sage2_Log("mesh %s: Begin failed for technique %s", model->Get_Name(), mat.effect->Get_Technique_Name(technique));
		if (s_srgb) device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
		s_srgb = false;
		device->SetStreamSource(SIDE_STREAM, nullptr, 0, 0);
		device8->Set_Vertex_Declaration_Override(nullptr);
		DX8Wrapper::Invalidate_Shader_Constants();
		s_builtin = Sage2BuiltinMaterialClass::Begin(mesh, base, damageSheet, material);
		return s_builtin;
	}
	s_current = mat.effect;
	s_currentTechnique = technique;
	s_currentPass = 0;
	return true;
}

// Tiberium Project @bugfix the current technique's next pass begun, if it has one (the mesh is then drawn again)
bool Next_Pass()
{
	if (s_builtin || s_current == nullptr || s_currentTechnique < 0 || s_currentPass + 1 >= s_current->Get_Pass_Count(s_currentTechnique))
		return false;
	IDirect3DDevice9* device = DX8Wrapper::_Get_D3D_Device8()->Get_D3D9();
	s_current->End(device);
	if (!s_current->Begin(device, s_currentTechnique, s_currentPass + 1))
	{
		s_currentPass = -1;
		return false;
	}
	++s_currentPass;
	return true;
}

void End()
{
	if (s_builtin)
	{
		Sage2BuiltinMaterialClass::End();
		s_builtin = false;
		return;
	}
	if (s_current == nullptr)
		return;
	IDirect3DDevice8* device8 = DX8Wrapper::_Get_D3D_Device8();
	if (s_currentPass >= 0)	// Tiberium Project: (a further pass that failed to begin has ended already)
		s_current->End(device8->Get_D3D9());
	s_currentTechnique = s_currentPass = -1;
	if (s_srgb)
		device8->Get_D3D9()->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
	s_srgb = false;
	device8->Get_D3D9()->SetStreamSource(SIDE_STREAM, nullptr, 0, 0);
	device8->Set_Vertex_Declaration_Override(nullptr);
	// the effect wrote shader constants the wrapper's cache knows nothing about
	DX8Wrapper::Invalidate_Shader_Constants();
	s_current = nullptr;
}
}	// namespace

//-------------------------------------------------------------------------------------------------
void Sage2MaterialClass::Set_Legacy_Mode(LegacyMode mode)
{
	if (s_legacyMode != mode)
		Sage2_Log("Zero Hour meshes: %s", mode == LEGACY_DEFERRED ? "basicw3d, deferred-lit" : mode == LEGACY_FORWARD ? "basicw3d, forward-lit" : "W3D's own draw");
	s_legacyMode = mode;
}

Sage2MaterialClass::LegacyMode Sage2MaterialClass::Get_Legacy_Mode()
{
	return (LegacyMode)s_legacyMode;
}

//-------------------------------------------------------------------------------------------------
void Sage2MaterialClass::Set_Bone_Scroll(const RenderObjClass* model, const int* bones, const float* offsets, int count)
{
	if (model == nullptr)
		return;
	const unsigned frame = WW3D::Get_Frame_Count();
	// models whose draw modules stopped setting theirs (gone without clearing): dropped now and then
	if (s_boneScrolls.size() > 256)
	{
		for (std::map<const RenderObjClass*, BoneScroll>::iterator it = s_boneScrolls.begin(); it != s_boneScrolls.end();)
		{
			if (frame - it->second.frame > 30)
				s_boneScrolls.erase(it++);
			else
				++it;
		}
	}
	BoneScroll& scroll = s_boneScrolls[model];
	scroll.frame = frame;
	scroll.bones.clear();
	for (int i = 0; i < count; ++i)
		if (bones[i] > 0)
			scroll.bones.push_back(std::make_pair(bones[i], offsets[i]));
}

void Sage2MaterialClass::Clear_Bone_Scroll(const RenderObjClass* model)
{
	s_boneScrolls.erase(model);
}

void Sage2MaterialClass::Shutdown()
{
	s_boneScrolls.clear();
	Sage2BuiltinMaterialClass::Shutdown();
	Sage2SceneClass::Shutdown();
	Sage2GlobalsClass::Shutdown();

	for (std::map<MeshModelClass*, MeshMaterial>::iterator it = s_materials.begin(); it != s_materials.end(); ++it)
	{
		for (size_t i = 0; i < it->second.textures.size(); ++i)
			REF_PTR_RELEASE(it->second.textures[i].texture);
		it->first->Release_Ref();
	}
	s_materials.clear();
	// Tiberium Project: the override variants' textures (their models were held by s_materials)
	for (int look = 0; look < LOOK_COUNT; ++look)
	{
		for (std::map<MeshModelClass*, MeshMaterial>::iterator it = s_overrideMaterials[look].begin(); it != s_overrideMaterials[look].end(); ++it)
		{
			for (size_t i = 0; i < it->second.textures.size(); ++i)
				REF_PTR_RELEASE(it->second.textures[i].texture);
		}
		s_overrideMaterials[look].clear();
	}
	for (std::map<VertexBufferClass*, SideStream>::iterator it = s_sideStreams.begin(); it != s_sideStreams.end(); ++it)
	{
		if (it->second.buffer) it->second.buffer->Release();
		it->first->Release_Ref();
	}
	s_sideStreams.clear();
	s_bindFrames.clear();
	for (std::map<DWORD, IDirect3DVertexDeclaration9*>::iterator it = s_declarations.begin(); it != s_declarations.end(); ++it)
		if (it->second) it->second->Release();
	s_declarations.clear();
	for (std::map<std::string, EffectEntry>::iterator it = s_effects.begin(); it != s_effects.end(); ++it)
		delete it->second.effect;
	s_effects.clear();
	s_legacy = MeshMaterial();
	s_legacyTried = false;
	s_current = nullptr;
	s_builtin = false;
	s_state = NOT_TRIED;
}
