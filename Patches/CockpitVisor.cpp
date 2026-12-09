#include "CockpitVisor.h"
#include "../Utils/Helpers.h"
#include "../Utils/BGRA.h"
#include "../Utils/CGP4Glass.h"
#include "../Utils/GP4Mesh.h"
#include "../Utils/GP4Cars.h"
#include "../Utils/GP4Device.h"
#include "../Utils/D3DTypes.h"
#include "../GP4MemLib/GP4MemLib.h"
#include "../IniLib/IniLib.h"

using namespace std;
using namespace GP4MemLib;
using namespace IniLib;
using namespace GP4PP;

namespace CockpitVisor
{
	// Settings variables
	bool cockpitVisor = false;
	bool fixVisorShader = false;

	//Target Addresses
	DWORD cockpitVisorStartAddress = 0x004858f9;
	DWORD cockpitVisorStartAddress2 = 0x00487a61;
	DWORD zCockpitVisorStartAddress = 0x00487e9c;

	//Jump Back Addresses
	DWORD cockpitVisorJumpBackAddress = 0x004858fe;
	DWORD cockpitVisorJumpBackAddress2 = 0x00488a0b;
	DWORD zCockpitVisorJumpBackAddress = 0x00487ea9;

	//Vars and Data Addresses
	DWORD cockpitMesh = 0x00a4d5ec;
	DWORD visorSpecMapTextureIndex = 0x00644274;	// VisorSpecMapTextureIndex
	DWORD cameraForward = 0x00a53294;				// g_cameraForward x, y, z

	//Structure offsets
	const DWORD CAR_DRIVER_INDEX = 0x1c;			// CGP4Car driverIndex_0x1c
	const DWORD CAR_FORWARD_X = 0x354;				// zAxis of the root part matrix (collisionPartsArray_0x164[0] d3dMatrix_0x1d0)
	const DWORD CAR_FORWARD_Z = 0x35c;
	const BYTE VISOR_SHADER = 0x11;					// CGP4VisorShader

	//Original code at the hooks
	BYTE cockpitVisorJumpBytes[] = { 0xe9, 0xa0, 0x0f, 0x00, 0x00 };	// after the second call: jmp 0x00488a0b
	BYTE zCockpitVisorBytes[] = { 0xc7, 0x40, 0x04, 0x9a, 0x99, 0x99, 0x3e, 0xc7, 0x00, 0x80, 0x80, 0x80, 0x00 };	// mov [eax+4], 0.3 - mov [eax], 0x808080

	// CGP4VisorShader::Render, pass 0: push 0 - push 0x2f (D3DRS_ZBIAS) - call QueueRenderState
	DWORD visorPass0ZBiasCall = 0x0046935d;
	BYTE visorPass0ZBiasArgs[] = { 0x6a, 0x00, 0x6a, 0x2f };	// at 0x00469359

	//Function Addresses
	DWORD SetMirrorShaderParameters = 0x00485080;

	//Cockpit Glass Object Variables
	string visorObjectName = "Visor";
	bool individualVisorColours = false;
	int visorObjectIndex = -1;
	std::vector<CGP4Glass> visorGlassData;

	//Z Cockpit Glass Object Variables
	bool individualZCockpitVisorColours = false;
	std::vector<CGP4Glass> zGlassData;

	//Storage variables
	DWORD cGP4CarAddress = NULL;
	DWORD zShaderParams = NULL;
	BYTE* visorMesh = NULL;

	int driverIndex = 0;

	void SetCockpitVisorShaderParameters()
	{
		BYTE* mesh = MemUtils::addressToValue<BYTE*>(cockpitMesh);

		if (visorGlassData.empty() || visorObjectIndex < 0 || visorObjectIndex >= MemUtils::field<int>(mesh, MESH_NUM_OBJECTS))
		{
			return;
		}

		driverIndex = (cGP4CarAddress != NULL && individualVisorColours) ? MemUtils::addressToValue<int>(cGP4CarAddress + CAR_DRIVER_INDEX) : 0;

		// Out of range only if GP4's car is not one of the cars read at load: the first entry
		if (driverIndex < 0 || driverIndex >= (int)visorGlassData.size())
		{
			driverIndex = 0;
		}

		// The visor's shader slot
		BYTE* record = MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) + visorObjectIndex * MESH_OBJECT_SIZE;
		BYTE* data = MemUtils::field<BYTE*>(record, MESH_OBJECT_DATA);
		CGP4MeshShaderData& shaderData = MemUtils::field<CGP4MeshShaderData*>(data, OBJECT_DATA_SHADER_DATA)[MemUtils::field<int>(record, MESH_OBJECT_INDEX)];
		VisorShaderParams* params = reinterpret_cast<VisorShaderParams*>(shaderData.params);
		const CGP4Glass& glass = visorGlassData[driverIndex];

		params->tintColour = glass.colour;
		params->tintAlpha = glass.transparencyMultiplier;
		params->overlayColour = 0xffffff;
		params->overlayAlpha = glass.transparencyMultiplier;
		params->overlayTexture = MemUtils::addressToValue<DWORD>(visorSpecMapTextureIndex);
		params->overlayUShift = 0.0f;

		// The overlay follows the car's heading against the camera's, as CGP4Car::SetupPartForDraw? does
		if (cGP4CarAddress != NULL)
		{
			float carHeading = atan2f(MemUtils::addressToValue<float>(cGP4CarAddress + CAR_FORWARD_X), MemUtils::addressToValue<float>(cGP4CarAddress + CAR_FORWARD_Z));
			float cameraHeading = atan2f(MemUtils::addressToValue<float>(cameraForward), MemUtils::addressToValue<float>(cameraForward + 8));

			params->overlayUShift = (cameraHeading + 3.1415927f + carHeading + 3.1415927f) * 0.5f * 0.03183099f;
		}
	}

	// Finds the visor object of the cockpit mesh and puts it on the visor shader
	void applyVisorShader()
	{
		visorObjectIndex = (int)GetObjectIndexByNameFunc(visorMesh, visorObjectName.c_str());

		if (visorObjectIndex == -1)
		{
			return;
		}

		ApplyShaderToObjectFunc(visorMesh, GetShaderFunc(VISOR_SHADER), visorObjectIndex, 1);

		cGP4CarAddress = NULL;

		SetCockpitVisorShaderParameters();
	}

	// CGP4VisorShader's pass 0: GP4's ZBIAS 0, then the alpha test off. The shader never sets the alpha test, and its alpha
	// is the constant tint alpha, so an alpha test left on by the objects drawn before can reject the whole visor
	static int __fastcall visorPass0RenderStates(BYTE* device, void* /*edx*/, DWORD state, DWORD value)
	{
		DeviceQueueRenderStateFunc(device, state, value);

		return DeviceQueueRenderStateFunc(device, D3DRS_ALPHATESTENABLE, FALSE);
	}

	__declspec(naked) void cockpitVisorFunc()
	{
		//the cockpit mesh
		__asm mov EAX, dword ptr[EDI + ESI * 0x4 + 0x4]
		__asm mov visorMesh, EAX

		applyVisorShader();

		__asm call SetMirrorShaderParameters //original function call

		__asm jmp cockpitVisorJumpBackAddress //jump back into regular flow
	}

	__declspec(naked) void cockpitVisorFunc2()
	{
		__asm {
			mov cGP4CarAddress, EBP
		}

		SetCockpitVisorShaderParameters();

		__asm call SetMirrorShaderParameters //original function call

		__asm jmp cockpitVisorJumpBackAddress2 //jump back into regular flow
	}

	__declspec(naked) void zCockpitVisorFunc()
	{
		RegUtils::saveVolatileRegisters();

		__asm mov cGP4CarAddress, EBP

		__asm mov zShaderParams, EAX

		if (individualZCockpitVisorColours)
		{
			driverIndex = MemUtils::addressToValue<int>(cGP4CarAddress + CAR_DRIVER_INDEX);
		}
		else
		{
			driverIndex = 0;
		}

		// Out of range only if GP4's car is not one of the cars read at load: the first entry
		if (driverIndex < 0 || driverIndex >= (int)zGlassData.size())
		{
			driverIndex = 0;
		}

		//Set Shader Parameters: colour and multiplier
		reinterpret_cast<VisorShaderParams*>(zShaderParams)->tintColour = zGlassData[driverIndex].colour;
		reinterpret_cast<VisorShaderParams*>(zShaderParams)->tintAlpha = zGlassData[driverIndex].transparencyMultiplier;

		RegUtils::restoreVolatileRegisters();

		__asm jmp zCockpitVisorJumpBackAddress //jump back into regular flow
	}

	void LoadSettings(IniFile iniSettings, string basePath)
	{

		CGP4Glass defaultGlass, glass;
		string iniFileName = "VisorColours.ini";
		IniFile iniVisorSettings;
		int numCars = readNumCars();

		// Fix Visor Shader
		try
		{
			fixVisorShader = iniSettings["Settings"]["FixVisorShader"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Fix Visor Shader : " + string(fixVisorShader ? "Enabled" : "Disabled"));

		// Cockpit Visor
		try
		{
			cockpitVisor = iniSettings["Settings"]["CockpitVisor"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Cockpit Visor : " + string(cockpitVisor ? "Enabled" : "Disabled"));

		if (cockpitVisor)
		{
			defaultGlass.colour = { 128, 128, 128, 0 };
			defaultGlass.transparencyMultiplier = 0.5f;

			try
			{
				visorObjectName = iniSettings["CockpitVisor"]["ObjectName"].getString();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("Cockpit Visor Object Name: " + visorObjectName);

			try
			{
				individualVisorColours = iniSettings["CockpitVisor"]["Individual"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("Individual Cockpit Visor Colours: " + string(individualVisorColours ? "Enabled" : "Disabled"));

			defaultGlass.LoadGlassSettings(iniSettings, "Cockpit Visor", "CockpitVisor");

			if (individualVisorColours && numCars == 0)
			{
				individualVisorColours = false;

				OutputGP4PPDebugString("Cockpit Visor: unexpected bytes at " + MemUtils::dwordToString(CAR_LOOP_COMPARE) + " (D3D_LoadCars car loop), individual colours disabled");
			}

			if (individualVisorColours)
			{
				try
				{
					iniFileName = iniSettings["CockpitVisor"]["Ini"].getString();
				}
				catch (exception ex) {}

				if (iniVisorSettings.load(basePath + iniFileName))
				{
					OutputGP4PPDebugString("Loaded Cockpit Visor INI: " + iniFileName);

					for (int i = 1; i <= numCars; i++)
					{
						glass = defaultGlass;

						glass.LoadGlassSettings(iniVisorSettings, "Cockpit Visor " + to_string(i), "CockpitVisor" + to_string(i));

						visorGlassData.push_back(glass);
					}
				}
				else
				{
					individualVisorColours = false;

					OutputGP4PPDebugString("Failed to open Cockpit Visor INI: " + iniFileName);
				}
			}

			if (!individualVisorColours)
			{
				visorGlassData.push_back(defaultGlass);
			}

		}

		// Z Cockpit Visor
		defaultGlass.colour = { 128, 128, 128, 0 };
		defaultGlass.transparencyMultiplier = 0.3f;

		try
		{
			individualZCockpitVisorColours = iniSettings["ZCockpitVisor"]["Individual"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Individual Z Cockpit Visor Colours: " + string(individualZCockpitVisorColours ? "Enabled" : "Disabled"));

		defaultGlass.LoadGlassSettings(iniSettings, "Z Cockpit Visor", "ZCockpitVisor");

		if (individualZCockpitVisorColours && numCars == 0)
		{
			individualZCockpitVisorColours = false;

			OutputGP4PPDebugString("Z Cockpit Visor: unexpected bytes at " + MemUtils::dwordToString(CAR_LOOP_COMPARE) + " (D3D_LoadCars car loop), individual colours disabled");
		}

		if (individualZCockpitVisorColours)
		{
			try
			{
				iniFileName = iniSettings["ZCockpitVisor"]["Ini"].getString();
			}
			catch (exception ex) {}

			if (iniVisorSettings.load(basePath + iniFileName))
			{
				OutputGP4PPDebugString("Loaded Cockpit Visor INI: " + iniFileName);

				for (int i = 1; i <= numCars; i++)
				{
					glass = defaultGlass;

					glass.LoadGlassSettings(iniVisorSettings, "Z Cockpit Visor " + to_string(i), "ZCockpitVisor" + to_string(i));

					zGlassData.push_back(glass);
				}
			}
			else
			{
				individualZCockpitVisorColours = false;

				OutputGP4PPDebugString("Failed to open Cockpit Visor INI: " + iniFileName);
			}

		}
		if (!individualZCockpitVisorColours)
		{
			zGlassData.push_back(defaultGlass);
		}

	}

	void ApplyPatches()
	{
		// The cockpit's Visor object: only when enabled, GP4 has no such object of its own
		if (cockpitVisor)
		{
			bool visorCalls = MemUtils::isCallTo(cockpitVisorStartAddress, SetMirrorShaderParameters)
				&& MemUtils::isCallTo(cockpitVisorStartAddress2, SetMirrorShaderParameters)
				&& MemUtils::bytesMatch(cockpitVisorStartAddress2 + 5, cockpitVisorJumpBytes);

			if (visorCalls)
			{
				//Re-route for cockpit visor, over the call
				MemUtils::rerouteFunction(cockpitVisorStartAddress, PtrToUlong(cockpitVisorFunc), VAR_NAME(cockpitVisorFunc));

				//Re-route for cockpit visor 2, over the call and the jmp
				MemUtils::rerouteFunction(cockpitVisorStartAddress2, PtrToUlong(cockpitVisorFunc2), 10, VAR_NAME(cockpitVisorFunc2));
			}

			OutputGP4PPDebugString("Cockpit Visor patch : " + string(visorCalls ? "Applied" : "Not applied"));
		}

		// Visor shader: the alpha test off in its pass 0 (z_cockpit_visor, helmet visors, the cockpit's Visor object)
		if (fixVisorShader)
		{
			bool visorZBiasCall = MemUtils::bytesMatch(visorPass0ZBiasCall - sizeof(visorPass0ZBiasArgs), visorPass0ZBiasArgs)
				&& MemUtils::isCallTo(visorPass0ZBiasCall, DeviceQueueRenderState);

			if (visorZBiasCall)
			{
				MemUtils::injectFunctionCall(visorPass0ZBiasCall, PtrToUlong(visorPass0RenderStates), VAR_NAME(visorPass0RenderStates));
			}

			OutputGP4PPDebugString("Fix Visor Shader patch : " + string(visorZBiasCall ? "Applied" : "Not applied"));
		}

		// Z visor: nothing loaded without GP4PP.ini, GP4's own code then sets its 0x808080 and 0.3
		if (!zGlassData.empty())
		{
			bool zVisorCode = MemUtils::bytesMatch(zCockpitVisorStartAddress, zCockpitVisorBytes);

			if (zVisorCode)
			{
				//Re-route for z-cockpit visor, over both writes
				MemUtils::rerouteFunction(zCockpitVisorStartAddress, PtrToUlong(zCockpitVisorFunc), sizeof(zCockpitVisorBytes), VAR_NAME(zCockpitVisorFunc));
			}

			OutputGP4PPDebugString("Z Cockpit Visor patch : " + string(zVisorCode ? "Applied" : "Not applied"));
		}
	}
};
