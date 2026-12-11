#include "General.h"
#include "../Utils/Helpers.h"
#include "../Utils/D3DTypes.h"
#include "../GP4MemLib/GP4MemLib.h"

using namespace GP4MemLib;
using namespace GP4PP;

namespace General
{
	//General settings variables
	bool disableCDCheck = false;
	bool fix3DWheelsTreadMapping = false;
	bool fix3DWheelsCockpitView = false;
	bool showOpponentsFuelLaps = false;
	bool opponentsFuelLapsPatched = false;
	bool fixProjectedShadows = false;

	//Target Addresses
	DWORD wheelShaderSetMatrixStartAddress = 0x00488661;	// SetupPartForDraw?, wheels without rotateViaTexture: lea ecx, [esp+0xdc]
	BYTE wheelShaderSetMatrixBytes[] = { 0x8d, 0x8c, 0x24, 0xdc, 0x00, 0x00, 0x00 };
	DWORD wheelShaderRotateCheck = 0x0046a2a8;				// CGP4WheelShader::Render: mov al, [esi + rotateViaTexture_0xb4]
	BYTE wheelShaderRotateCheckBytes[] = { 0x8a, 0x86, 0xb4, 0x00, 0x00, 0x00 };
	BYTE wheelShaderRotatePatch[] = { 0xb0, 0x01, 0x90, 0x90, 0x90, 0x90 };	// mov al, 1 - nop x4
	DWORD cdCheckResult = 0x0053712a;						// FindLegacyCdDrive: mov eax, 0 (no CD found)
	BYTE cdCheckResultBytes[] = { 0xb8, 0x00, 0x00, 0x00, 0x00 };

	//Projected shadows: the shadow map covers +-3.45 around the car origin (RenderProjectedShadowMap) and its decal +-3.5
	//(BuildCarShadowDecals), so the shadow of a longer car is cut off at the map edge. Fix: coverage 6.9 and the two projected
	//decal size reads (mov edx, [g_carShadowDecalSize]) repointed to g_float7 (0x005f06d8, 7.0); the static read at 0x00491a62 keeps 3.5
	DWORD shadowDecalSizeOperands[] = { 0x0049199b, 0x00491a0c };	//projected + blur, projected unblurred
	BYTE shadowDecalSizeOldBytes[] = { 0xb8, 0x50, 0x64, 0x00 };	//g_carShadowDecalSize (0x006450b8)
	BYTE shadowDecalSizeNewBytes[] = { 0xd8, 0x06, 0x5f, 0x00 };	//g_float7 (0x005f06d8)
	DWORD shadowMapCoverage = 0x005f09d4;
	BYTE shadowMapCoverageOldBytes[] = { 0xcc, 0xcc, 0x5c, 0x40 };	//3.45
	BYTE shadowMapCoverageNewBytes[] = { 0xcd, 0xcc, 0xdc, 0x40 };	//6.9

	//Jump Back Addresses
	DWORD wheelShaderSetMatrixJumpBackAddress = 0x00488668;

	//Vars and Data Addresses
	DWORD d3dMatrixAddr_0xb8 = 0x00a4ca50;	// g_wheelTexScrollMatrix
	DWORD d3dMatrixAddr_0xbc = 0x00a4ca10;	// g_wheelTexRotateBackMatrix
	DWORD d3dMatrixAddr_0xc0 = 0x00a4d5a0;	// g_wheelTexRotateMatrix

	DWORD ptrCockpitWheels = 0x00a4d684;	// ptr_CockpitWheels

	//Structure offsets
	const DWORD WHEEL_SHADER_MATRIX_B8 = 0xb8;	// CGP4WheelShader d3dMatrix?_0xb8 .. _0xc0
	const DWORD WHEEL_SHADER_MATRIX_BC = 0xbc;
	const DWORD WHEEL_SHADER_MATRIX_C0 = 0xc0;

	//LcdWriteFuel: jnz to the fuel display when not in a race, falling through to the opponents' "--.-" checks
	DWORD opponentsFuelLapsJump = 0x0051518e;
	BYTE opponentsFuelLapsJumpBytes[] = { 0x0f, 0x85, 0xa9, 0x00, 0x00, 0x00 };
	DWORD opponentsFuelLapsTarget = 0x0051523d;

	//_ftell_lk (GP4's CRT), its text-mode end of file branch: test byte ptr [edi + 0xd], 0x20 (_IOCTRLZ) - jmp 0x005dcd6b
	DWORD ftellCtrlZTest = 0x005dcd31;
	BYTE ftellCtrlZTestBytes[] = { 0xf6, 0x47, 0x0d, 0x20, 0xeb, 0x34 };
	DWORD ftellCtrlZTestJumpBack = 0x005dcd6b;
	DWORD wadFilePtr = 0x00a03a18;		// PTR_WadFile: the one FILE every file opened from a wad shares

	//Tyre Tread Variables
	D3DMATRIX *d3dMatrix_0xc0, *d3dMatrix_0xbc, *d3dMatrix_0xb8;

	DWORD ptrMeshContainer = 0x0;
	int collisionMeshIndex = 0;
	BYTE* wheelShader = NULL;

	void initD3DMatrixVariables()
	{
		//set matrices
		*d3dMatrix_0xc0 = *d3dMatrix_0xbc = *d3dMatrix_0xb8 = matrixIdentity();
	}

	void setD3DMatrix()
	{
		bool isCockpitMesh = (ptrMeshContainer == MemUtils::addressToValue<DWORD>(ptrCockpitWheels));

		//invert the Y axis for the tyre tread texture on the left wheels
		if (((fix3DWheelsTreadMapping && !isCockpitMesh) || (fix3DWheelsCockpitView && isCockpitMesh))
			&& (collisionMeshIndex == 0x12 || collisionMeshIndex == 0x16))
		{
			d3dMatrix_0xc0->m[1][1] = -1;
		}

		//rotate the tyre tread texture when in cockpit view
		if (fix3DWheelsCockpitView && isCockpitMesh)
		{
			d3dMatrix_0xc0->m[0][0] = -1;
			d3dMatrix_0xc0->m[1][1] = -d3dMatrix_0xc0->m[1][1];
		}
	}

	// The three texture matrices of the wheel shader: identity, then mirrored / rotated per setD3DMatrix
	void setWheelShaderMatrices()
	{
		initD3DMatrixVariables();

		setD3DMatrix();

		MemUtils::field<D3DMATRIX*>(wheelShader, WHEEL_SHADER_MATRIX_B8) = d3dMatrix_0xb8;
		MemUtils::field<D3DMATRIX*>(wheelShader, WHEEL_SHADER_MATRIX_BC) = d3dMatrix_0xbc;
		MemUtils::field<D3DMATRIX*>(wheelShader, WHEEL_SHADER_MATRIX_C0) = d3dMatrix_0xc0;
	}

	__declspec(naked) void wheelShaderSetMatrixFunc()
	{
		//EAX is pushed by GP4 right after the hook (SetupPartForDraw?'s last parameter): EAX, ECX, EDX saved, EDI untouched
		RegUtils::saveVolatileRegisters();

		//SetupPartForDraw? parameters: mesh container, collision part index; EBX - CGP4WheelShader *
		__asm mov EAX, dword ptr[ESP + 0x1e0]
		__asm mov ptrMeshContainer, EAX
		__asm mov EAX, dword ptr[ESP + 0x1ec]
		__asm mov collisionMeshIndex, EAX
		__asm mov wheelShader, EBX

		setWheelShaderMatrices();

		RegUtils::restoreVolatileRegisters();

		__asm lea ECX, [ESP + 0xdc] //original instruction

		_asm jmp wheelShaderSetMatrixJumpBackAddress //jump back into regular flow
	}

	//The wad's _IOCTRLZ is stale: set when a text read runs into a ^Z in another entry's bytes, and never cleared. With it,
	//ftell at the end of the wad is one byte short, so a set file that is the wad's last entry resumes one byte early
	//after its nested files (scripts, events) and fails to load
	__declspec(naked) void wadFtellCtrlZ()
	{
		__asm
		{
			push eax
			mov eax, wadFilePtr
			cmp edi, dword ptr [eax]
			pop eax
			jne original
			and byte ptr [edi + 0xd], 0xdf		//clear _IOCTRLZ on the wad's FILE

		original:
			test byte ptr [edi + 0xd], 0x20		//original instruction
			jmp ftellCtrlZTestJumpBack
		}
	}

	void LoadSettings(IniFile iniSettings)
	{
		// CD Check Disable
		try
		{
			disableCDCheck = iniSettings["Settings"]["DisableCDCheck"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("CD Check : " + string(disableCDCheck ? "Disabled" : "Enabled"));

		// Fix 3D Wheels Tread Mapping
		try
		{
			fix3DWheelsTreadMapping = iniSettings["Settings"]["Fix3DWheels"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Fix 3D Wheels Tread Mapping : " + string(fix3DWheelsTreadMapping ? "Enabled" : "Disabled"));

		// Rotate cockpit view for front wheels (1 = enabled, 0 = disabled)
		try
		{
			fix3DWheelsCockpitView = iniSettings["Settings"]["Fix3DWheelsCockpitView"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Rotate Treads in Cockpit View : " + string(fix3DWheelsCockpitView ? "Enabled" : "Disabled"));

		// Superseded in 2.3.2 by [CockpitSteeringWheels] AdvancedCarShader, only checked to say so
		if (iniSettings.hasKey("Settings", "StWheelAdvancedCarShader"))
		{
			OutputGP4PPDebugString("StWheelAdvancedCarShader is no longer supported and is ignored, use [CockpitSteeringWheels] AdvancedCarShader instead");
		}
  
		// Show the opponents' fuel laps in a race
		try
		{
			showOpponentsFuelLaps = iniSettings["Settings"]["ShowOpponentsFuelLaps"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Show Opponents Fuel Laps : " + string(showOpponentsFuelLaps ? "Enabled" : "Disabled"));
    
		// Fix projected shadows of long cars
		try
		{
			fixProjectedShadows = iniSettings["Settings"]["FixProjectedShadows"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Fix Projected Shadows : " + string(fixProjectedShadows ? "Enabled" : "Disabled"));
	}

	bool IsOpponentsFuelLapsPatched()
	{
		return opponentsFuelLapsPatched;
	}

	void ApplyPatches()
	{
		// Apply Disable CD Check Patch
		if (disableCDCheck)
		{
			bool cdCheckCode = MemUtils::bytesMatch(cdCheckResult, cdCheckResultBytes);

			//Patch exe to always return 1 (CD found) when checking for optical drive
			if (cdCheckCode)
			{
				BYTE cdFound = 0x01;
				MemUtils::patchValue(cdCheckResult + 1, cdFound);
			}

			OutputGP4PPDebugString("Disable CD Check patch : " + string(cdCheckCode ? "Applied" : "Not applied"));
		}

		// Apply Fix 3D Wheels Tread Mapping Patch
		if (fix3DWheelsTreadMapping || fix3DWheelsCockpitView)
		{
			bool wheelCode = MemUtils::bytesMatch(wheelShaderSetMatrixStartAddress, wheelShaderSetMatrixBytes)
				&& MemUtils::bytesMatch(wheelShaderRotateCheck, wheelShaderRotateCheckBytes);

			if (wheelCode)
			{
				//Assign matrix pointers to addresses in GP4 memory
				d3dMatrix_0xb8 = MemUtils::addressToPtr<D3DMATRIX>(d3dMatrixAddr_0xb8);
				d3dMatrix_0xbc = MemUtils::addressToPtr<D3DMATRIX>(d3dMatrixAddr_0xbc);
				d3dMatrix_0xc0 = MemUtils::addressToPtr<D3DMATRIX>(d3dMatrixAddr_0xc0);

				//Re-route for wheel tread texture set matrix, over the lea
				MemUtils::rerouteFunction(wheelShaderSetMatrixStartAddress, PtrToUlong(wheelShaderSetMatrixFunc), sizeof(wheelShaderSetMatrixBytes), VAR_NAME(wheelShaderSetMatrixFunc));

				//Patch CGP4WheelShader::Render: skip the "Rotate wheels via textures" check (rotateViaTexture_0xb4), AL = 1 always
				MemUtils::patchAddress((LPVOID)wheelShaderRotateCheck, wheelShaderRotatePatch, sizeof(wheelShaderRotatePatch));
			}

			OutputGP4PPDebugString("Fix 3D Wheels patch : " + string(wheelCode ? "Applied" : "Not applied"));
		}

		// Apply Fix Projected Shadows Patch
		if (fixProjectedShadows)
		{
			//All three locations or none
			bool bytesMatch = MemUtils::bytesMatch(shadowMapCoverage, shadowMapCoverageOldBytes);

			for (DWORD operand : shadowDecalSizeOperands)
			{
				bytesMatch = bytesMatch && MemUtils::bytesMatch(operand, shadowDecalSizeOldBytes);
			}

			if (bytesMatch)
			{
				for (DWORD operand : shadowDecalSizeOperands)
				{
					MemUtils::patchAddress((LPVOID)operand, shadowDecalSizeNewBytes, sizeof(shadowDecalSizeNewBytes));
				}

				MemUtils::patchAddress((LPVOID)shadowMapCoverage, shadowMapCoverageNewBytes, sizeof(shadowMapCoverageNewBytes));

				OutputGP4PPDebugString("Fix Projected Shadows patch : Applied");
			}
			else
			{
				OutputGP4PPDebugString("Fix Projected Shadows : unexpected bytes in BuildCarShadowDecals or at the shadow map coverage, patch not applied");
			}
		}

		// Apply Show Opponents Fuel Laps Patch
		if (showOpponentsFuelLaps)
		{
			//Patch the jnz to a jmp to the same target (0x0051523d), so every car shows its fuel laps in a race too
			if (MemUtils::bytesMatch(opponentsFuelLapsJump, opponentsFuelLapsJumpBytes))
			{
				MemUtils::rerouteFunction(opponentsFuelLapsJump, opponentsFuelLapsTarget, 6, "LcdWriteFuel race branch");

				opponentsFuelLapsPatched = true;
			}
			else
			{
				OutputGP4PPDebugString("Show Opponents Fuel Laps : unexpected bytes at " + MemUtils::dwordToString(opponentsFuelLapsJump) + " (LcdWriteFuel), opponents' fuel laps stay hidden");
			}


			OutputGP4PPDebugString("Show Opponents Fuel Laps patch : " + string(opponentsFuelLapsPatched ? "Applied" : "Not applied"));
		}

		// Wad file position fix, always: ftell at the end of a wad no longer comes back one byte short
		bool ftellCode = MemUtils::bytesMatch(ftellCtrlZTest, ftellCtrlZTestBytes);

		if (ftellCode)
		{
			MemUtils::rerouteFunction(ftellCtrlZTest, PtrToUlong(wadFtellCtrlZ), sizeof(ftellCtrlZTestBytes), VAR_NAME(wadFtellCtrlZ));
		}

		OutputGP4PPDebugString("Wad File Position Fix : " + string(ftellCode ? "Applied" : "Not applied"));
	};
};