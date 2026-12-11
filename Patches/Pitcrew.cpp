#include "Pitcrew.h"
#include "../Utils/Helpers.h"
#include "../Utils/GP4Device.h"
#include "../Utils/D3DTypes.h"
#include "../GP4MemLib/GP4MemLib.h"
#include "../IniLib/IniLib.h"
#include <windows.h>

using namespace std;
using namespace GP4MemLib;
using namespace IniLib;
using namespace GP4PP;

namespace Pitcrew
{
	// Settings variables
	bool hiResMeshes = false;
	bool individualTextures = false;
	bool individualMeshes = false;
	bool allCrews = false;
	bool sceneAmbient = false;
	bool propTextureMipmaps = false;
	DWORD d3dBufferSize = 0x4000;

	// Vars and Data Addresses
	DWORD BOOL_useRaceAnimFolder = 0x00aa1b54;	// race sessions: one anim slot per team (11), otherwise one per car (22)
	DWORD g_crewSkinnedPositions = 0x00a9f560;	// D3DVECTOR[400]
	DWORD g_crewSkinnedNormals = 0x00aa0828;	// D3DVECTOR[400]
	const SIZE_T CREW_SKINNED_BUFFER_SIZE = 65536 * 3 * sizeof(float);

	// AnimSetData fields
	const DWORD ANIMSET_NUM_MDB_MODELS = 0x174;	// numMDBModels_0x174, models alternate hi-res / low-res
	const DWORD ANIMSET_IS_HI_RES_SLOT = 0x204;	// isHiResSlotArray_0x204, bool per anim slot
	const DWORD ANIMSET_NUM_TEAM_SLOTS = 0x34;	// numTeamAnimSlots?_0x34: 22 (one per car), 11 in races (SetupResources?)
	const DWORD ANIMSET_NUM_SKIN_TEXTURES = 0x1e0;	// numSkinTextures_0x1e0, entries of d3d8TexturesArray_0x1e8
	const DWORD ANIMSET_TEXTURES = 0x1e8;		// d3d8TexturesArray_0x1e8

	// Hi-res meshes: immediates that hold GP4's skinned buffers (FirstRunAnimRender, SecondRunAnimRender)
	struct BufferRef { DWORD address; DWORD original; };
	const BufferRef crewPositionsRefs[] = { { 0x004f92a1, 0x00a9f560 }, { 0x004f8187, 0x00a9f560 }, { 0x004f92d8, 0x00a9f560 },
		{ 0x004f92e4, 0x00a9f564 }, { 0x004f81ab, 0x00a9f564 }, { 0x004f92ed, 0x00a9f568 } };
	const BufferRef crewNormalsRefs[] = { { 0x004f929a, 0x00aa0828 }, { 0x004f92f5, 0x00aa0828 },
		{ 0x004f92fe, 0x00aa082c }, { 0x004f9307, 0x00aa0830 } };

	DWORD crewDynamicVBSize = 0x004f2ca6;		// CreateCrewDynamicVB?: push 0x4000, CreateVertexBuffer's size
	DWORD crewDynamicVBMaxVertices = 0x004f2c77;	// mov [esi + 0x14], 0x200: D3DDynamicVB maxVertices
	DWORD crewDynamicVBSizeField = 0x004f2c8e;	// mov [esi + 0x8], 0x4000: D3DDynamicVB size
	BYTE crewDynamicVBMaxVerticesBytes[] = { 0xc7, 0x46, 0x14, 0x00, 0x02, 0x00, 0x00 };
	BYTE crewDynamicVBSizeFieldBytes[] = { 0xc7, 0x46, 0x08, 0x00, 0x40, 0x00, 0x00 };
	const DWORD CREW_DYNAMIC_VB_SIZE = 0x4000;
	const DWORD CREW_VERTEX_STRIDE = 0x20;
	DWORD offsetBoneSubtreeChildren = 0x004f21b6;	// OffsetBoneSubtree?: jz, skip the children when there are none
	const BYTE JZ_SHORT = 0x74;
	const BYTE JMP_SHORT = 0xeb;

	// Engineer textures: GP4's texture selection, anim slot (races) or anim slot / 2 (36 bytes each, called, then NOPs)
	DWORD firstRunCrewTexture = 0x004f8a39;		// mov al, [BOOL_useRaceAnimFolder] ... mov ecx, [edx + eax * 4]
	DWORD secondRunCrewTexture = 0x004f7911;	// mov al, [BOOL_useRaceAnimFolder] ... mov ecx, [ecx + eax * 4]
	BYTE firstRunCrewTextureBytes[] = { 0xa0, 0x54, 0x1b, 0xaa, 0x00, 0x84, 0xc0, 0x74, 0x0b, 0x8b, 0x8d, 0xe8, 0x01, 0x00, 0x00, 0x8b, 0x0c, 0xb1,
		0xeb, 0x10, 0x8b, 0xc6, 0x99, 0x2b, 0xc2, 0x8b, 0x95, 0xe8, 0x01, 0x00, 0x00, 0xd1, 0xf8, 0x8b, 0x0c, 0x82 };
	BYTE secondRunCrewTextureBytes[] = { 0xa0, 0x54, 0x1b, 0xaa, 0x00, 0x84, 0xc0, 0x74, 0x0b, 0x8b, 0x85, 0xe8, 0x01, 0x00, 0x00, 0x8b, 0x0c, 0x98,
		0xeb, 0x10, 0x8b, 0x8d, 0xe8, 0x01, 0x00, 0x00, 0x8b, 0xc3, 0x99, 0x2b, 0xc2, 0xd1, 0xf8, 0x8b, 0x0c, 0x81 };
	const SIZE_T CREW_TEXTURE_HOOK_SIZE = 36;

	// Marshal and race director textures (9 bytes each, called, then NOPs)
	DWORD firstRunMarshalTexture1 = 0x004f89ac;	// mov dl, [eax + 0x1f9c] - mov ecx, [ecx + 0x2c]
	DWORD firstRunMarshalTexture2 = 0x004f89fa;
	DWORD secondRunMarshalTexture = 0x004f78c6;	// mov eax, [ebp + 0x1e8] - mov ecx, [eax + 0x2c]
	DWORD firstRunDirectorTexture = 0x004f896b;	// mov eax, [ebp + 0x1e8] - mov ecx, [eax + 0x30]
	DWORD secondRunDirectorTexture = 0x004f7878;
	BYTE marshalTextureEcxBytes[] = { 0x8a, 0x90, 0x9c, 0x1f, 0x00, 0x00, 0x8b, 0x49, 0x2c };
	BYTE marshalTextureEaxBytes[] = { 0x8b, 0x85, 0xe8, 0x01, 0x00, 0x00, 0x8b, 0x48, 0x2c };
	BYTE directorTextureEaxBytes[] = { 0x8b, 0x85, 0xe8, 0x01, 0x00, 0x00, 0x8b, 0x48, 0x30 };
	const SIZE_T TEXTURE_HOOK_SIZE = 9;
	const int GP4_MARSHAL_TEXTURE = 11;
	const int GP4_DIRECTOR_TEXTURE = 12;

	// Individual meshes: GP4's crew mesh slot, 0 (hi-res) / 1 (low-res) for every team (19 bytes each)
	DWORD firstRunMeshSlot = 0x004f8a89;		// ... mov [esp + 0x20], ecx
	DWORD firstRunMeshSlotJumpBack = 0x004f8a9c;
	DWORD secondRunMeshSlot = 0x004f7961;		// ... mov [esp + 0x28], eax
	DWORD secondRunMeshSlotJumpBack = 0x004f7974;
	BYTE firstRunMeshSlotBytes[] = { 0x8b, 0x85, 0x04, 0x02, 0x00, 0x00, 0x33, 0xc9, 0x80, 0x3c, 0x06, 0x00, 0x0f, 0x94, 0xc1, 0x89, 0x4c, 0x24, 0x20 };
	BYTE secondRunMeshSlotBytes[] = { 0x8b, 0x95, 0x04, 0x02, 0x00, 0x00, 0x33, 0xc0, 0x80, 0x3c, 0x13, 0x00, 0x0f, 0x94, 0xc0, 0x89, 0x44, 0x24, 0x28 };
	const SIZE_T MESH_SLOT_HOOK_SIZE = 19;

	// Marshal mesh slot: GP4's 3 - isHiRes (2 / 3), after the teams' pairs (16 bytes each, called, then NOPs)
	DWORD firstRunMarshalMeshSlot1 = 0x004f89d5;	// mov edx, [ebp + 0x204] ... add eax, 3
	DWORD firstRunMarshalMeshSlot2 = 0x004f8a23;
	DWORD secondRunMarshalMeshSlot1 = 0x004f78ad;	// mov ecx, [ebp + 0x204] ... add edx, 3
	DWORD secondRunMarshalMeshSlot2 = 0x004f78fb;
	BYTE firstRunMarshalMeshSlotBytes[] = { 0x8b, 0x95, 0x04, 0x02, 0x00, 0x00, 0x8a, 0x04, 0x16, 0xf6, 0xd8, 0x1b, 0xc0, 0x83, 0xc0, 0x03 };
	BYTE secondRunMarshalMeshSlotBytes[] = { 0x8b, 0x8d, 0x04, 0x02, 0x00, 0x00, 0x8a, 0x14, 0x0b, 0xf6, 0xda, 0x1b, 0xd2, 0x83, 0xc2, 0x03 };
	const SIZE_T MARSHAL_MESH_SLOT_HOOK_SIZE = 16;
	const int GP4_MARSHAL_MESH_SLOT = 2;		// hi-res, low-res is + 1

	// All crews: LoadAnimWad's call of SetupResources?, which fills the crew limits per detail setting
	DWORD setupResourcesCall = 0x00495e53;
	const DWORD SetupResources = 0x004fa330;	// AnimSetData::SetupResources?, HRESULT __thiscall (10 dwords), RET 0x28
	typedef HRESULT(__thiscall* SetupResourcesType)(BYTE*, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);
	const DWORD ANIMSET_PASS_LIMITS = 0x580;	// crewPassLimits_0x580, CrewPassLimits[5]
	const DWORD PASS_LIMITS_SIZE = 0x20;
	const DWORD LIMITS_MAX_HI_RES = 0x0;		// maxHiResSlots_0x0
	const DWORD LIMITS_MAX_DRAWN = 0x4;			// maxDrawnSlots_0x4
	const DWORD LIMITS_FULL_POSE = 0x8;			// numBlendedSlots_0x8, the others get a simple pose
	const int MAIN_VIEW_PASSES[] = { 0, 4 };	// the main view and the second main view; mirrors, haze and video wall keep GP4's

	// Scene ambient: FirstRunAnimRender / SecondRunAnimRender, push 0xffaaaaaa - push 0x8b (D3DRS_AMBIENT) - call QueueRenderState
	DWORD firstRunAmbientCall = 0x004f85ca;
	DWORD secondRunAmbientCall = 0x004f7491;
	BYTE crewAmbientArgs[] = { 0x68, 0xaa, 0xaa, 0xaa, 0xff, 0x68, 0x8b, 0x00, 0x00, 0x00 };
	const DWORD GP4_CREW_AMBIENT = 0xaa;		// GP4's crew ambient grey
	const DWORD GP4_SCENE_AMBIENT_MAX = 0x7f;	// the scene's in full sun with the stock weather.wdt (AmbientLevelRebalance 0.5)

	// Prop texture mipmaps: PropSys::ReadPropTexture?, CreateTextureFromFileEx's
	// push 1 (mip filter NONE) - 2 (filter) - 1 (pool) - 0x15 (format) - 0 (usage) - 1 (mip levels) - -1 - -1
	DWORD propTextureArgs = 0x004eb86c;
	BYTE propTextureArgsBytes[] = { 0x6a, 0x01, 0x6a, 0x02, 0x6a, 0x01, 0x6a, 0x15, 0x6a, 0x00, 0x6a, 0x01, 0x6a, 0xff, 0x6a, 0xff };
	DWORD propMipFilter = 0x004eb86d;
	DWORD propMipLevels = 0x004eb877;
	const BYTE D3DX_FILTER_BOX = 5;
	const BYTE FULL_MIP_CHAIN = 0;

	// Lock guards: on a failed vertex buffer lock GP4 writes the vertices through NULL; GP4's own "not drawn" path instead
	struct LockSite { DWORD address; const BYTE* bytes; SIZE_T size; DWORD target; };
	BYTE crewLockFirstRunBytes[] = { 0x74, 0x08, 0xc7, 0x44, 0x24, 0x2c, 0x00, 0x00, 0x00, 0x00 };	// jz - mov [esp + 0x2c], 0
	BYTE crewLockSecondRunBytes[] = { 0x74, 0x08, 0xc7, 0x44, 0x24, 0x30, 0x00, 0x00, 0x00, 0x00 };	// jz - mov [esp + 0x30], 0
	BYTE flagLockNoOverwriteBytes[] = { 0x74, 0x04, 0x33, 0xd2, 0xeb, 0x04 };							// jz - xor edx, edx - jmp
	const LockSite lockSites[] = {
		{ 0x004f8b5f, crewLockFirstRunBytes, sizeof(crewLockFirstRunBytes), 0x004f93e5 },		// FirstRunAnimRender: next member
		{ 0x004f8b9e, crewLockFirstRunBytes, sizeof(crewLockFirstRunBytes), 0x004f93e5 },
		{ 0x004f7a40, crewLockSecondRunBytes, sizeof(crewLockSecondRunBytes), 0x004f82c2 },	// SecondRunAnimRender: next member
		{ 0x004f7a8c, crewLockSecondRunBytes, sizeof(crewLockSecondRunBytes), 0x004f82c2 },
		{ 0x004ef87e, flagLockNoOverwriteBytes, sizeof(flagLockNoOverwriteBytes), 0x004ef838 } };	// DrawFlags?: to its DISCARD failure path

	DWORD flagLockFailure = 0x004ef838;		// DrawFlags?, DISCARD lock failed: xor edx, edx ... (12 bytes)
	BYTE flagLockFailureBytes[] = { 0x33, 0xd2, 0xc7, 0x46, 0x1c, 0x4c, 0x02, 0x00, 0x00, 0x89, 0x56, 0x20 };
	DWORD drawFlagsReturn = 0x004efd42;		// DrawFlags?: pop esi - pop ebp - xor eax, eax - pop ebx - add esp, 0x58 - ret
	const BYTE POP_EDI = 0x5f;

	// The jump targets: GP4's register reloads after a drawn member, and DrawFlags? return 0
	BYTE firstRunNextMemberBytes[] = { 0x8b, 0x7c, 0x24, 0x14, 0x8b, 0x74, 0x24, 0x24 };
	BYTE secondRunNextMemberBytes[] = { 0x8b, 0x7c, 0x24, 0x10, 0x8b, 0x5c, 0x24, 0x24, 0x8b, 0x74, 0x24, 0x20 };
	BYTE drawFlagsReturnBytes[] = { 0x5e, 0x5d, 0x33, 0xc0, 0x5b, 0x83, 0xc4, 0x58, 0xc3 };

	static bool ApplyHiResMeshesPatch()
	{
		bool original = MemUtils::addressToValue<DWORD>(crewDynamicVBSize) == CREW_DYNAMIC_VB_SIZE
			&& MemUtils::bytesMatch(crewDynamicVBMaxVertices, crewDynamicVBMaxVerticesBytes)
			&& MemUtils::bytesMatch(crewDynamicVBSizeField, crewDynamicVBSizeFieldBytes)
			&& MemUtils::addressToValue<BYTE>(offsetBoneSubtreeChildren) == JZ_SHORT;

		for (const BufferRef& ref : crewPositionsRefs)
			original = original && MemUtils::addressToValue<DWORD>(ref.address) == ref.original;
		for (const BufferRef& ref : crewNormalsRefs)
			original = original && MemUtils::addressToValue<DWORD>(ref.address) == ref.original;

		if (!original)
		{
			OutputGP4PPDebugString("Hi-Res Pitcrews: unexpected bytes (skinned buffers / CreateCrewDynamicVB? / OffsetBoneSubtree?)");
			return false;
		}

		LPBYTE positions = (LPBYTE)VirtualAlloc(NULL, CREW_SKINNED_BUFFER_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
		LPBYTE normals = (LPBYTE)VirtualAlloc(NULL, CREW_SKINNED_BUFFER_SIZE, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);

		if (!positions || !normals)
		{
			if (positions) VirtualFree(positions, 0, MEM_RELEASE);
			if (normals) VirtualFree(normals, 0, MEM_RELEASE);
			OutputGP4PPDebugString("Hi-Res Pitcrews: error allocating the skinned buffers");
			return false;
		}

		// Same offset into the new buffer as into GP4's (x / y / z)
		for (const BufferRef& ref : crewPositionsRefs)
			MemUtils::patchValue(ref.address, PtrToUlong(positions) + (ref.original - g_crewSkinnedPositions));
		for (const BufferRef& ref : crewNormalsRefs)
			MemUtils::patchValue(ref.address, PtrToUlong(normals) + (ref.original - g_crewSkinnedNormals));

		// Larger dynamic crew vertex buffer, and GP4's own limits for it, so crew members share the whole buffer
		MemUtils::patchValue(crewDynamicVBSize, d3dBufferSize);
		MemUtils::patchValue(crewDynamicVBMaxVertices + 3, d3dBufferSize / CREW_VERTEX_STRIDE);
		MemUtils::patchValue(crewDynamicVBSizeField + 3, d3dBufferSize);

		// Avoids the recursion CTD: the jump is always taken, children are not offset
		MemUtils::patchValue(offsetBoneSubtreeChildren, JMP_SHORT);

		OutputGP4PPDebugString("Hi-Res Pitcrews: skinned positions at " + MemUtils::dwordToString(PtrToUlong(positions)) + ", normals at " + MemUtils::dwordToString(PtrToUlong(normals)));

		return true;
	}

	void LoadSettings(IniFile iniSettings)
	{
		// Hi-Res Pitcrews
		try
		{
			hiResMeshes = iniSettings["Pitcrews"]["HiResMeshes"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Hi-Res Pitcrews : " + string(hiResMeshes ? "Enabled" : "Disabled"));

		if (hiResMeshes)
		{
			// Pitcrews Buffer Size: at least GP4's, whole vertices
			int bufferSize = CREW_DYNAMIC_VB_SIZE;

			try
			{
				bufferSize = iniSettings["Pitcrews"]["CustomD3DBufferSize"].getAs<int>();
			}
			catch (exception ex) {}

			if (bufferSize < (int)CREW_DYNAMIC_VB_SIZE)
			{
				OutputGP4PPDebugString("Pitcrews D3D Buffer Size: " + to_string(bufferSize) + " is below GP4's, raised to " + to_string(CREW_DYNAMIC_VB_SIZE));
				bufferSize = CREW_DYNAMIC_VB_SIZE;
			}

			d3dBufferSize = bufferSize - bufferSize % CREW_VERTEX_STRIDE;

			OutputGP4PPDebugString("Pitcrews D3D Buffer Size: " + to_string(d3dBufferSize));
		}

		// Individual Pitcrew Textures
		try
		{
			individualTextures = iniSettings["Pitcrews"]["IndividualTextures"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Individual Pitcrew Textures : " + string(individualTextures ? "Enabled" : "Disabled"));

		// Individual Pitcrew Meshes
		try
		{
			individualMeshes = iniSettings["Pitcrews"]["IndividualMeshes"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Individual Pitcrew Meshes : " + string(individualMeshes ? "Enabled" : "Disabled"));

		// All Pitcrews
		try
		{
			allCrews = iniSettings["Pitcrews"]["AllCrews"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("All Pitcrews : " + string(allCrews ? "Enabled" : "Disabled"));

		// Pitcrew Scene Ambient
		try
		{
			sceneAmbient = iniSettings["Pitcrews"]["SceneAmbient"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Pitcrew Scene Ambient : " + string(sceneAmbient ? "Enabled" : "Disabled"));

		// Prop Texture Mipmaps
		try
		{
			propTextureMipmaps = iniSettings["Pitcrews"]["PropTextureMipmaps"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Prop Texture Mipmaps : " + string(propTextureMipmaps ? "Enabled" : "Disabled"));
	};

	// LoadAnimWad's call of SetupResources?: GP4's limits per detail setting, then every slot drawn, hi-res and fully
	// animated on the main views. GP4's distances for the detail setting still limit them
	static HRESULT __fastcall setupResourcesHook(BYTE* animSetData, void* /*edx*/, DWORD a1, DWORD a2, DWORD a3, DWORD a4, DWORD a5,
		DWORD a6, DWORD a7, DWORD a8, DWORD a9, DWORD a10)
	{
		HRESULT result = ((SetupResourcesType)SetupResources)(animSetData, a1, a2, a3, a4, a5, a6, a7, a8, a9, a10);

		if (SUCCEEDED(result))
		{
			int slots = MemUtils::field<int>(animSetData, ANIMSET_NUM_TEAM_SLOTS);

			for (int pass : MAIN_VIEW_PASSES)
			{
				BYTE* limits = animSetData + ANIMSET_PASS_LIMITS + pass * PASS_LIMITS_SIZE;

				MemUtils::field<int>(limits, LIMITS_MAX_DRAWN) = slots;
				MemUtils::field<int>(limits, LIMITS_MAX_HI_RES) = slots;
				MemUtils::field<int>(limits, LIMITS_FULL_POSE) = slots;
			}
		}

		return result;
	}

	// The crews' ambient: the scene's, which follows the weather, scaled so full sun gives GP4's
	static int __fastcall crewAmbient(BYTE* device, void* /*edx*/, DWORD state, DWORD /*value*/)
	{
		DWORD scene = 0;
		DWORD ambient = 0xff000000;

		DeviceGetRenderStateFunc(device, D3DRS_AMBIENT, &scene);

		for (int shift = 0; shift < 24; shift += 8)
		{
			DWORD channel = ((scene >> shift) & 0xff) * GP4_CREW_AMBIENT / GP4_SCENE_AMBIENT_MAX;
			ambient |= (channel > 0xff ? 0xff : channel) << shift;
		}

		return DeviceQueueRenderStateFunc(device, state, ambient);
	}

	// Mesh slot for a crew anim slot; GP4's own (0 / 1) if the anim WAD doesn't have the model
	static int __cdecl crewMeshSlot(BYTE* animSetData, int animSlot)
	{
		int lod = MemUtils::field<bool*>(animSetData, ANIMSET_IS_HI_RES_SLOT)[animSlot] ? 0 : 1;

		// race: one anim slot per team; otherwise one per car (two per team)
		int team = MemUtils::addressToValue<bool>(BOOL_useRaceAnimFolder) ? animSlot : animSlot / 2;
		UINT slot = team * 2 + lod;

		return slot < MemUtils::field<UINT>(animSetData, ANIMSET_NUM_MDB_MODELS) ? slot : lod;
	}

	// Teams in the anim set: one anim slot per team in races, one per car otherwise
	static int crewTeams(BYTE* animSetData)
	{
		int slots = MemUtils::field<int>(animSetData, ANIMSET_NUM_TEAM_SLOTS);

		return MemUtils::addressToValue<bool>(BOOL_useRaceAnimFolder) ? slots : slots / 2;
	}

	// One texture per anim slot only if the anim set has them all, plus the marshal's; otherwise GP4's per-team textures
	static bool perSlotTextures(BYTE* animSetData)
	{
		return MemUtils::field<int>(animSetData, ANIMSET_NUM_SKIN_TEXTURES) > MemUtils::field<int>(animSetData, ANIMSET_NUM_TEAM_SLOTS);
	}

	static void* crewTextureAt(BYTE* animSetData, int index)
	{
		return MemUtils::field<void**>(animSetData, ANIMSET_TEXTURES)[index];
	}

	// Engineer texture for an anim slot
	static void* __cdecl crewTexture(BYTE* animSetData, int animSlot)
	{
		bool race = MemUtils::addressToValue<bool>(BOOL_useRaceAnimFolder);

		return crewTextureAt(animSetData, race || perSlotTextures(animSetData) ? animSlot : animSlot / 2);
	}

	// Marshal (offset 0) or race director (offset 1) texture: after the anim slots' textures, or GP4's own index
	static void* __cdecl extraTexture(BYTE* animSetData, int gp4Index, int offset)
	{
		int index = MemUtils::field<int>(animSetData, ANIMSET_NUM_TEAM_SLOTS) + offset;
		bool inRange = perSlotTextures(animSetData) && index < MemUtils::field<int>(animSetData, ANIMSET_NUM_SKIN_TEXTURES);

		return crewTextureAt(animSetData, inRange ? index : gp4Index);
	}

	// Marshal mesh slot: the pair after the teams' pairs, or GP4's 2 / 3 if the anim WAD doesn't have it
	static int __cdecl marshalMeshSlot(BYTE* animSetData, int animSlot)
	{
		int lod = MemUtils::field<bool*>(animSetData, ANIMSET_IS_HI_RES_SLOT)[animSlot] ? 0 : 1;
		UINT slot = crewTeams(animSetData) * 2 + lod;

		return slot < MemUtils::field<UINT>(animSetData, ANIMSET_NUM_MDB_MODELS) ? slot : GP4_MARSHAL_MESH_SLOT + lod;
	}

	__declspec(naked) void firstRunMeshSlotHook()
	{
		__asm
		{
			push esi					// anim slot
			push ebp					// AnimSetData
			call crewMeshSlot
			add esp, 8
			mov dword ptr [esp + 0x20], eax

			// GP4's registers after the replaced code (EDX is overwritten next)
			mov eax, dword ptr [ebp + 0x204]
			xor ecx, ecx
			cmp byte ptr [esi + eax], 0
			setz cl

			jmp firstRunMeshSlotJumpBack
		}
	}

	__declspec(naked) void secondRunMeshSlotHook()
	{
		__asm
		{
			push ebx					// anim slot
			push ebp					// AnimSetData
			call crewMeshSlot
			add esp, 8
			mov dword ptr [esp + 0x28], eax

			// GP4's registers after the replaced code (ECX is overwritten next)
			mov edx, dword ptr [ebp + 0x204]
			xor eax, eax
			cmp byte ptr [ebx + edx], 0
			setz al

			jmp secondRunMeshSlotJumpBack
		}
	}

	// FirstRunAnimRender 0x004f8a39 (ECX = texture; EAX and EDX are overwritten next)
	__declspec(naked) void firstRunCrewTextureHook()
	{
		__asm
		{
			push esi					// anim slot
			push ebp					// AnimSetData
			call crewTexture
			add esp, 8
			mov ecx, eax
			ret
		}
	}

	// SecondRunAnimRender 0x004f7911 (ECX = texture; EAX and EDX are overwritten next)
	__declspec(naked) void secondRunCrewTextureHook()
	{
		__asm
		{
			push ebx					// anim slot
			push ebp					// AnimSetData
			call crewTexture
			add esp, 8
			mov ecx, eax
			ret
		}
	}

	// FirstRunAnimRender 0x004f89ac / 0x004f89fa (EAX = device stays live, DL = its texture flags; flags are reset by test dl, dl next)
	__declspec(naked) void marshalTextureEcx()
	{
		__asm
		{
			push eax
			push 0						// marshal
			push GP4_MARSHAL_TEXTURE
			push ebp					// AnimSetData
			call extraTexture
			add esp, 12
			mov ecx, eax
			pop eax
			mov dl, byte ptr [eax + 0x1f9c]		// original
			ret
		}
	}

	// SecondRunAnimRender 0x004f78c6 (ECX = texture; EAX and EDX are overwritten next)
	__declspec(naked) void marshalTextureEax()
	{
		__asm
		{
			push 0						// marshal
			push GP4_MARSHAL_TEXTURE
			push ebp					// AnimSetData
			call extraTexture
			add esp, 12
			mov ecx, eax
			ret
		}
	}

	// FirstRunAnimRender 0x004f896b, SecondRunAnimRender 0x004f7878 (ECX = texture; EAX and EDX are overwritten next)
	__declspec(naked) void directorTextureEax()
	{
		__asm
		{
			push 1						// race director
			push GP4_DIRECTOR_TEXTURE
			push ebp					// AnimSetData
			call extraTexture
			add esp, 12
			mov ecx, eax
			ret
		}
	}

	// FirstRunAnimRender 0x004f89d5 / 0x004f8a23 (EAX = slot, EDX = isHiResSlotArray; ECX = texture stays live)
	__declspec(naked) void firstRunMarshalMeshSlotHook()
	{
		__asm
		{
			push ecx
			push esi					// anim slot
			push ebp					// AnimSetData
			call marshalMeshSlot
			add esp, 8
			pop ecx
			mov edx, dword ptr [ebp + 0x204]
			ret
		}
	}

	// SecondRunAnimRender 0x004f78ad / 0x004f78fb (EDX = slot, ECX = isHiResSlotArray; EAX = device stays live)
	__declspec(naked) void secondRunMarshalMeshSlotHook()
	{
		__asm
		{
			push eax
			push ebx					// anim slot
			push ebp					// AnimSetData
			call marshalMeshSlot
			add esp, 8
			mov edx, eax
			pop eax
			mov ecx, dword ptr [ebp + 0x204]
			ret
		}
	}

	void ApplyPatches()
	{
		if (hiResMeshes)
		{
			OutputGP4PPDebugString("Hi-Res Pitcrews patch : " + string(ApplyHiResMeshesPatch() ? "Applied" : "Not applied"));
		}

		if (individualTextures)
		{
			bool original = MemUtils::bytesMatch(firstRunCrewTexture, firstRunCrewTextureBytes)
				&& MemUtils::bytesMatch(secondRunCrewTexture, secondRunCrewTextureBytes)
				&& MemUtils::bytesMatch(firstRunMarshalTexture1, marshalTextureEcxBytes)
				&& MemUtils::bytesMatch(firstRunMarshalTexture2, marshalTextureEcxBytes)
				&& MemUtils::bytesMatch(secondRunMarshalTexture, marshalTextureEaxBytes)
				&& MemUtils::bytesMatch(firstRunDirectorTexture, directorTextureEaxBytes)
				&& MemUtils::bytesMatch(secondRunDirectorTexture, directorTextureEaxBytes);

			if (original)
			{
				// Engineers: one texture per anim slot when the anim set has them, else GP4's per team
				MemUtils::injectFunctionCall(firstRunCrewTexture, PtrToUlong(firstRunCrewTextureHook), CREW_TEXTURE_HOOK_SIZE, VAR_NAME(firstRunCrewTextureHook));
				MemUtils::injectFunctionCall(secondRunCrewTexture, PtrToUlong(secondRunCrewTextureHook), CREW_TEXTURE_HOOK_SIZE, VAR_NAME(secondRunCrewTextureHook));

				// Marshal and race director: after the anim slots' textures, else GP4's 11 / 12
				MemUtils::injectFunctionCall(firstRunMarshalTexture1, PtrToUlong(marshalTextureEcx), TEXTURE_HOOK_SIZE, VAR_NAME(marshalTextureEcx));
				MemUtils::injectFunctionCall(firstRunMarshalTexture2, PtrToUlong(marshalTextureEcx), TEXTURE_HOOK_SIZE, VAR_NAME(marshalTextureEcx));
				MemUtils::injectFunctionCall(secondRunMarshalTexture, PtrToUlong(marshalTextureEax), TEXTURE_HOOK_SIZE, VAR_NAME(marshalTextureEax));
				MemUtils::injectFunctionCall(firstRunDirectorTexture, PtrToUlong(directorTextureEax), TEXTURE_HOOK_SIZE, VAR_NAME(directorTextureEax));
				MemUtils::injectFunctionCall(secondRunDirectorTexture, PtrToUlong(directorTextureEax), TEXTURE_HOOK_SIZE, VAR_NAME(directorTextureEax));
			}

			OutputGP4PPDebugString("Individual Pitcrew Textures patch : " + string(original ? "Applied" : "Not applied"));
		}

		if (individualMeshes)
		{
			bool original = MemUtils::bytesMatch(firstRunMeshSlot, firstRunMeshSlotBytes)
				&& MemUtils::bytesMatch(secondRunMeshSlot, secondRunMeshSlotBytes)
				&& MemUtils::bytesMatch(firstRunMarshalMeshSlot1, firstRunMarshalMeshSlotBytes)
				&& MemUtils::bytesMatch(firstRunMarshalMeshSlot2, firstRunMarshalMeshSlotBytes)
				&& MemUtils::bytesMatch(secondRunMarshalMeshSlot1, secondRunMarshalMeshSlotBytes)
				&& MemUtils::bytesMatch(secondRunMarshalMeshSlot2, secondRunMarshalMeshSlotBytes);

			if (original)
			{
				MemUtils::rerouteFunction(firstRunMeshSlot, PtrToUlong(firstRunMeshSlotHook), MESH_SLOT_HOOK_SIZE, VAR_NAME(firstRunMeshSlotHook));
				MemUtils::rerouteFunction(secondRunMeshSlot, PtrToUlong(secondRunMeshSlotHook), MESH_SLOT_HOOK_SIZE, VAR_NAME(secondRunMeshSlotHook));

				// Marshal: the pair after the teams' pairs, else GP4's 2 / 3
				MemUtils::injectFunctionCall(firstRunMarshalMeshSlot1, PtrToUlong(firstRunMarshalMeshSlotHook), MARSHAL_MESH_SLOT_HOOK_SIZE, VAR_NAME(firstRunMarshalMeshSlotHook));
				MemUtils::injectFunctionCall(firstRunMarshalMeshSlot2, PtrToUlong(firstRunMarshalMeshSlotHook), MARSHAL_MESH_SLOT_HOOK_SIZE, VAR_NAME(firstRunMarshalMeshSlotHook));
				MemUtils::injectFunctionCall(secondRunMarshalMeshSlot1, PtrToUlong(secondRunMarshalMeshSlotHook), MARSHAL_MESH_SLOT_HOOK_SIZE, VAR_NAME(secondRunMarshalMeshSlotHook));
				MemUtils::injectFunctionCall(secondRunMarshalMeshSlot2, PtrToUlong(secondRunMarshalMeshSlotHook), MARSHAL_MESH_SLOT_HOOK_SIZE, VAR_NAME(secondRunMarshalMeshSlotHook));
			}

			OutputGP4PPDebugString("Individual Pitcrew Meshes patch : " + string(original ? "Applied" : "Not applied"));
		}

		if (allCrews)
		{
			bool setupCall = MemUtils::isCallTo(setupResourcesCall, SetupResources);

			if (setupCall)
			{
				MemUtils::injectFunctionCall(setupResourcesCall, PtrToUlong(setupResourcesHook), VAR_NAME(setupResourcesHook));
			}

			OutputGP4PPDebugString("All Pitcrews patch : " + string(setupCall ? "Applied" : "Not applied"));
		}

		if (sceneAmbient)
		{
			bool ambientCalls = MemUtils::bytesMatch(firstRunAmbientCall - sizeof(crewAmbientArgs), crewAmbientArgs)
				&& MemUtils::bytesMatch(secondRunAmbientCall - sizeof(crewAmbientArgs), crewAmbientArgs)
				&& MemUtils::isCallTo(firstRunAmbientCall, DeviceQueueRenderState)
				&& MemUtils::isCallTo(secondRunAmbientCall, DeviceQueueRenderState);

			if (ambientCalls)
			{
				MemUtils::injectFunctionCall(firstRunAmbientCall, PtrToUlong(crewAmbient), VAR_NAME(crewAmbient));
				MemUtils::injectFunctionCall(secondRunAmbientCall, PtrToUlong(crewAmbient), VAR_NAME(crewAmbient));
			}

			OutputGP4PPDebugString("Pitcrew Scene Ambient patch : " + string(ambientCalls ? "Applied" : "Not applied"));
		}

		if (propTextureMipmaps)
		{
			bool original = MemUtils::bytesMatch(propTextureArgs, propTextureArgsBytes);

			if (original)
			{
				MemUtils::patchValue(propMipFilter, D3DX_FILTER_BOX);
				MemUtils::patchValue(propMipLevels, FULL_MIP_CHAIN);
			}

			OutputGP4PPDebugString("Prop Texture Mipmaps patch : " + string(original ? "Applied" : "Not applied"));
		}

		// Lock guards, always: a failed lock skips the draw instead of writing through NULL
		bool lockOriginal = MemUtils::bytesMatch(flagLockFailure, flagLockFailureBytes)
			&& MemUtils::bytesMatch(lockSites[0].target, firstRunNextMemberBytes)
			&& MemUtils::bytesMatch(lockSites[2].target, secondRunNextMemberBytes)
			&& MemUtils::bytesMatch(drawFlagsReturn, drawFlagsReturnBytes);

		for (const LockSite& site : lockSites)
			lockOriginal = lockOriginal && MemUtils::bytesMatch(site.address, site.bytes, site.size);

		if (lockOriginal)
		{
			for (const LockSite& site : lockSites)
				MemUtils::patchConditionalJump(site.address, MemUtils::JNZ, site.target, site.size);

			// DrawFlags? pushed EDI after the registers its return pops: pop it, then GP4's return 0
			MemUtils::patchValue(flagLockFailure, POP_EDI);
			MemUtils::rerouteFunction(flagLockFailure + 1, drawFlagsReturn, sizeof(flagLockFailureBytes) - 1, "DrawFlags? return 0");
		}

		OutputGP4PPDebugString("Vertex Buffer Lock Guards : " + string(lockOriginal ? "Applied" : "Not applied"));
	}
};
