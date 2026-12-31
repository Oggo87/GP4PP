#include "CarDraw.h"
#include "Helpers.h"
#include "GP4Mesh.h"
#include "../GP4MemLib/GP4MemLib.h"
#include <vector>

using namespace GP4MemLib;
using namespace GP4PP;
using namespace std;

namespace CarDraw
{
	// CGP4Car::SetupPartForDraw?: the reflection setup that every part's path ends at, after GP4 has set the part's objects.
	// EBP = the car, EDI = the part's mesh container, EBX = the LOD, [esp + 0x1ec] = the part (live checked)
	DWORD partSetupEndAddress = 0x00488a35;
	const BYTE partSetupEndBytes[] = { 0x8b, 0x85, 0x30, 0x4a, 0x00, 0x00 };	// mov eax, [ebp+0x4a30]
	DWORD partSetupEndJumpBack = 0x00488a3b;

	vector<PartCallback> callbacks;

	void addPartCallback(PartCallback callback)
	{
		callbacks.push_back(callback);
	}

	void __cdecl runPartCallbacks(BYTE* carObject, BYTE* meshContainer, int lod, int part)
	{
		if (carObject == NULL || meshContainer == NULL || lod < 0 || lod >= MESH_CONTAINER_NUM_LODS)
		{
			return;
		}

		BYTE* mesh = MemUtils::field<BYTE*>(meshContainer, MESH_CONTAINER_LODS + lod * sizeof(DWORD));

		if (mesh == NULL)
		{
			return;
		}

		for (PartCallback callback : callbacks)
		{
			callback(carObject, mesh, lod, part);
		}
	}

	__declspec(naked) void partSetupEndFunction()
	{
		__asm pushad
		__asm push dword ptr [esp + 0x20 + 0x1ec]	// the part, past the pushad
		__asm push ebx
		__asm push edi
		__asm push ebp
		__asm call runPartCallbacks
		__asm add esp, 16
		__asm popad
		__asm mov eax, [ebp + 0x4a30]
		__asm jmp partSetupEndJumpBack
	}

	bool available()
	{
		return MemUtils::bytesMatch(partSetupEndAddress, partSetupEndBytes);
	}

	void ApplyPatches()
	{
		if (callbacks.empty())
		{
			return;
		}

		bool partSetupCode = available();

		if (partSetupCode)
		{
			MemUtils::rerouteFunction(partSetupEndAddress, PtrToUlong(partSetupEndFunction), sizeof(partSetupEndBytes), VAR_NAME(partSetupEndFunction));
		}
		else
		{
			OutputGP4PPDebugString("Car Draw: unexpected bytes at " + MemUtils::dwordToString(partSetupEndAddress) + " (SetupPartForDraw?), objects not hidden at draw time");
		}

		OutputGP4PPDebugString("Car Draw hook : " + string(partSetupCode ? "Applied" : "Not applied"));
	}
}
