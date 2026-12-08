#include "Pitcrew.h"
#include "../Utils/Helpers.h"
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
	int d3dBufferSize = 0x4000;

	// Vars and Data Addresses
	DWORD BOOL_useRaceAnimFolder = 0x00aa1b54;	// race sessions: one anim slot per team (11), otherwise one per car (22)
	DWORD g_crewSkinnedPositions = 0x00a9f560;	// D3DVECTOR[400]
	DWORD g_crewSkinnedNormals = 0x00aa0828;	// D3DVECTOR[400]
	const SIZE_T CREW_SKINNED_BUFFER_SIZE = 65536 * 3 * sizeof(float);

	// AnimSetData fields
	const DWORD ANIMSET_NUM_MDB_MODELS = 0x174;	// numMDBModels_0x174, models alternate hi-res / low-res
	const DWORD ANIMSET_IS_HI_RES_SLOT = 0x204;	// isHiResSlotArray_0x204, bool per anim slot

	// Hi-res meshes: immediates that hold GP4's skinned buffers (FirstRunAnimRender, SecondRunAnimRender)
	struct BufferRef { DWORD address; DWORD original; };
	const BufferRef crewPositionsRefs[] = { { 0x004f92a1, 0x00a9f560 }, { 0x004f8187, 0x00a9f560 }, { 0x004f92d8, 0x00a9f560 },
		{ 0x004f92e4, 0x00a9f564 }, { 0x004f81ab, 0x00a9f564 }, { 0x004f92ed, 0x00a9f568 } };
	const BufferRef crewNormalsRefs[] = { { 0x004f929a, 0x00aa0828 }, { 0x004f92f5, 0x00aa0828 },
		{ 0x004f92fe, 0x00aa082c }, { 0x004f9307, 0x00aa0830 } };

	DWORD crewDynamicVBSize = 0x004f2ca6;		// CreateCrewDynamicVB?: push 0x4000, CreateVertexBuffer's size
	const DWORD CREW_DYNAMIC_VB_SIZE = 0x4000;
	DWORD offsetBoneSubtreeChildren = 0x004f21b6;	// OffsetBoneSubtree?: jz, skip the children when there are none
	const BYTE JZ_SHORT = 0x74;
	const BYTE JMP_SHORT = 0xeb;

	// Individual textures: jz on BOOL_useRaceAnimFolder, before the per-team texture index
	DWORD firstRunTextureCheck = 0x004f8a40;
	DWORD secondRunTextureCheck = 0x004f7918;
	BYTE textureCheckBytes[] = { 0x74, 0x0b };
	BYTE textureCheckPatch[] = { 0xeb, 0x00 };	// jmp to the next instruction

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

	// Individual meshes: GP4's crew mesh slot, 0 (hi-res) / 1 (low-res) for every team (19 bytes each)
	DWORD firstRunMeshSlot = 0x004f8a89;		// ... mov [esp + 0x20], ecx
	DWORD firstRunMeshSlotJumpBack = 0x004f8a9c;
	DWORD secondRunMeshSlot = 0x004f7961;		// ... mov [esp + 0x28], eax
	DWORD secondRunMeshSlotJumpBack = 0x004f7974;
	BYTE firstRunMeshSlotBytes[] = { 0x8b, 0x85, 0x04, 0x02, 0x00, 0x00, 0x33, 0xc9, 0x80, 0x3c, 0x06, 0x00, 0x0f, 0x94, 0xc1, 0x89, 0x4c, 0x24, 0x20 };
	BYTE secondRunMeshSlotBytes[] = { 0x8b, 0x95, 0x04, 0x02, 0x00, 0x00, 0x33, 0xc0, 0x80, 0x3c, 0x13, 0x00, 0x0f, 0x94, 0xc0, 0x89, 0x44, 0x24, 0x28 };
	const SIZE_T MESH_SLOT_HOOK_SIZE = 19;

	// Marshal mesh slot: GP4's 2 / 3 (hi / low), moved to 22 / 23, after the 11 teams' pairs
	struct ImmediateRef { DWORD instruction; const BYTE* bytes; SIZE_T size; DWORD immediate; };
	BYTE marshalSlotFirstRunBytes[] = { 0xc7, 0x44, 0x24, 0x24, 0x03, 0x00, 0x00, 0x00 };	// mov [esp + 0x24], 3
	BYTE marshalSlotSecondRunBytes[] = { 0xc7, 0x44, 0x24, 0x2c, 0x03, 0x00, 0x00, 0x00 };	// mov [esp + 0x2c], 3
	BYTE addEax3Bytes[] = { 0x83, 0xc0, 0x03 };
	BYTE addEdx3Bytes[] = { 0x83, 0xc2, 0x03 };
	const ImmediateRef marshalSlotRefs[] = {
		{ 0x004f8958, marshalSlotFirstRunBytes, sizeof(marshalSlotFirstRunBytes), 4 },
		{ 0x004f89e2, addEax3Bytes, sizeof(addEax3Bytes), 2 },
		{ 0x004f8a30, addEax3Bytes, sizeof(addEax3Bytes), 2 },
		{ 0x004f7865, marshalSlotSecondRunBytes, sizeof(marshalSlotSecondRunBytes), 4 },
		{ 0x004f78ba, addEdx3Bytes, sizeof(addEdx3Bytes), 2 },
		{ 0x004f7908, addEdx3Bytes, sizeof(addEdx3Bytes), 2 } };
	const BYTE LOW_RES_MARSHAL_SLOT = 0x17;	// 23

	static bool ApplyHiResMeshesPatch()
	{
		bool original = MemUtils::addressToValue<DWORD>(crewDynamicVBSize) == CREW_DYNAMIC_VB_SIZE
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

		// Larger dynamic crew vertex buffer
		MemUtils::patchValue(crewDynamicVBSize, d3dBufferSize);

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
			// Pitcrews Buffer Size
			try
			{
				d3dBufferSize = iniSettings["Pitcrews"]["CustomD3DBufferSize"].getAs<int>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("Pitcrews D3D Buffer Size: " + to_string(d3dBufferSize));
		}

		// Individual Pitcrew Textures
		try
		{
			individualTextures = iniSettings["Pitcrews"]["IndividualTextures"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Individual Engineer Textures : " + string(individualTextures ? "Enabled" : "Disabled"));

		// Individual Pitcrew Meshes
		try
		{
			individualMeshes = iniSettings["Pitcrews"]["IndividualMeshes"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Individual Pitcrews : " + string(individualMeshes ? "Enabled" : "Disabled"));
	};

	// Mesh slot for a crew anim slot; GP4's own (0 / 1) if the anim WAD doesn't have the model
	static int __cdecl crewMeshSlot(BYTE* animSetData, int animSlot)
	{
		int lod = MemUtils::field<bool*>(animSetData, ANIMSET_IS_HI_RES_SLOT)[animSlot] ? 0 : 1;

		// race: one anim slot per team; otherwise one per car (two per team)
		int team = MemUtils::addressToValue<bool>(BOOL_useRaceAnimFolder) ? animSlot : animSlot / 2;
		UINT slot = team * 2 + lod;

		return slot < MemUtils::field<UINT>(animSetData, ANIMSET_NUM_MDB_MODELS) ? slot : lod;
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

	// FirstRunAnimRender 0x004f89ac / 0x004f89fa (EAX stays live; flags are reset by test dl, dl next)
	__declspec(naked) void marshalTextureEcx()
	{
		__asm
		{
			mov dl, byte ptr [eax + 0x1f9c]		// original
			push eax
			mov eax, BOOL_useRaceAnimFolder
			cmp byte ptr [eax], 0
			pop eax
			je nonRace
			mov ecx, dword ptr [ecx + 0x2c]		// original: texture 11
			ret
		nonRace:
			mov ecx, dword ptr [ecx + 0x58]		// texture 22, after the 22 cars'
			ret
		}
	}

	// SecondRunAnimRender 0x004f78c6 (ECX is the result, free until then)
	__declspec(naked) void marshalTextureEax()
	{
		__asm
		{
			mov eax, dword ptr [ebp + 0x1e8]	// original: d3d8TexturesArray_0x1e8
			mov ecx, BOOL_useRaceAnimFolder
			cmp byte ptr [ecx], 0
			je nonRace
			mov ecx, dword ptr [eax + 0x2c]		// original: texture 11
			ret
		nonRace:
			mov ecx, dword ptr [eax + 0x58]		// texture 22
			ret
		}
	}

	// FirstRunAnimRender 0x004f896b, SecondRunAnimRender 0x004f7878 (ECX is the result, free until then)
	__declspec(naked) void directorTextureEax()
	{
		__asm
		{
			mov eax, dword ptr [ebp + 0x1e8]	// original: d3d8TexturesArray_0x1e8
			mov ecx, BOOL_useRaceAnimFolder
			cmp byte ptr [ecx], 0
			je nonRace
			mov ecx, dword ptr [eax + 0x30]		// original: texture 12
			ret
		nonRace:
			mov ecx, dword ptr [eax + 0x5c]		// texture 23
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
			bool original = MemUtils::bytesMatch(firstRunTextureCheck, textureCheckBytes)
				&& MemUtils::bytesMatch(secondRunTextureCheck, textureCheckBytes)
				&& MemUtils::bytesMatch(firstRunMarshalTexture1, marshalTextureEcxBytes)
				&& MemUtils::bytesMatch(firstRunMarshalTexture2, marshalTextureEcxBytes)
				&& MemUtils::bytesMatch(secondRunMarshalTexture, marshalTextureEaxBytes)
				&& MemUtils::bytesMatch(firstRunDirectorTexture, directorTextureEaxBytes)
				&& MemUtils::bytesMatch(secondRunDirectorTexture, directorTextureEaxBytes);

			if (original)
			{
				// Always the anim slot index as texture index: one per car outside races
				MemUtils::patchAddress((LPVOID)firstRunTextureCheck, textureCheckPatch, sizeof(textureCheckPatch));
				MemUtils::patchAddress((LPVOID)secondRunTextureCheck, textureCheckPatch, sizeof(textureCheckPatch));

				// Marshal and race director: 11 / 12 in races, 22 / 23 otherwise
				MemUtils::injectFunctionCall(firstRunMarshalTexture1, PtrToUlong(marshalTextureEcx), TEXTURE_HOOK_SIZE, VAR_NAME(marshalTextureEcx));
				MemUtils::injectFunctionCall(firstRunMarshalTexture2, PtrToUlong(marshalTextureEcx), TEXTURE_HOOK_SIZE, VAR_NAME(marshalTextureEcx));
				MemUtils::injectFunctionCall(secondRunMarshalTexture, PtrToUlong(marshalTextureEax), TEXTURE_HOOK_SIZE, VAR_NAME(marshalTextureEax));
				MemUtils::injectFunctionCall(firstRunDirectorTexture, PtrToUlong(directorTextureEax), TEXTURE_HOOK_SIZE, VAR_NAME(directorTextureEax));
				MemUtils::injectFunctionCall(secondRunDirectorTexture, PtrToUlong(directorTextureEax), TEXTURE_HOOK_SIZE, VAR_NAME(directorTextureEax));
			}

			OutputGP4PPDebugString("Individual Engineer Textures patch : " + string(original ? "Applied" : "Not applied"));
		}

		if (individualMeshes)
		{
			bool original = MemUtils::bytesMatch(firstRunMeshSlot, firstRunMeshSlotBytes)
				&& MemUtils::bytesMatch(secondRunMeshSlot, secondRunMeshSlotBytes);

			for (const ImmediateRef& ref : marshalSlotRefs)
				original = original && MemUtils::bytesMatch(ref.instruction, ref.bytes, ref.size);

			if (original)
			{
				MemUtils::rerouteFunction(firstRunMeshSlot, PtrToUlong(firstRunMeshSlotHook), MESH_SLOT_HOOK_SIZE, VAR_NAME(firstRunMeshSlotHook));
				MemUtils::rerouteFunction(secondRunMeshSlot, PtrToUlong(secondRunMeshSlotHook), MESH_SLOT_HOOK_SIZE, VAR_NAME(secondRunMeshSlotHook));

				// GP4 computes 2 / 3 as low-res - 1 / low-res: 3 -> 23
				for (const ImmediateRef& ref : marshalSlotRefs)
					MemUtils::patchValue(ref.instruction + ref.immediate, LOW_RES_MARSHAL_SLOT);
			}

			OutputGP4PPDebugString("Individual Pitcrews patch : " + string(original ? "Applied" : "Not applied"));
		}
	}
};
