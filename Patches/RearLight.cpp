#include "RearLight.h"
#include "../Utils/Helpers.h"
#include "../Utils/CarDynamicData.h"
#include "../Utils/PitLimiter.h"
#include "../Utils/GP4Cars.h"
#include "../Utils/GP4Device.h"
#include "../Utils/GP4Mesh.h"
#include "../Utils/D3DTypes.h"
#include "../Utils/BGRA.h"
#include "../GP4MemLib/GP4MemLib.h"
#include<algorithm>
#include<vector>

using namespace GP4MemLib;
using namespace GP4PP;
using namespace std;
using namespace chrono;

namespace RearLight
{
	//General Settings
	bool wetWeatherLight = true;
	bool brakeLight = false;
	bool chargeERSLight = false;

	short brakeThreshold = 5; //%
	bool pitLimiterLight = true;	// GP4 blinks the light in the pit lane while its limiter is on

	//Target Addresses
	DWORD rearLightFunctionAddress = 0x005108f4;
	DWORD updateCarRainLightAddress = 0x0040b5f1;	// UpdateCarRainLight?(ESI = CarDynamicData), one car per tick from UpdateRoundRobinCar?
	const BYTE updateCarRainLightBytes[] = { 0x53, 0x8b, 0x86, 0x40, 0x02, 0x00, 0x00 };	// push ebx; mov eax, [esi+0x240]
	DWORD glareFlushCall = 0x0048d584;				// DrawCarRearLightGlows: call FlushQueuedStates before the glare draw
	DWORD glareLightingRestoreCall = 0x0048d5ab;	// DrawCarRearLightGlows: QueueRenderState(D3DRS_LIGHTING, old value) after the draw
	DWORD glareColourAddress = 0x0048cf03;			// DrawCarRearLightGlows: fld [esp+0x1c]; mov edi, eax; shl edi, 24; or edi, 0xffffff (vertex colour)
	const BYTE glareColourBytes[] = { 0xd9, 0x44, 0x24, 0x1c, 0x8b, 0xf8, 0xc1, 0xe7, 0x18, 0x81, 0xcf, 0xff, 0xff, 0xff, 0x00 };
	DWORD glareSizeAddress = 0x0048cf5d;			// DrawCarRearLightGlows: fadd [0.2]; fstp [esp+0x18] (quad half-size w + 0.2)
	const BYTE glareSizeBytes[] = { 0xd8, 0x05, 0xdc, 0x04, 0x5f, 0x00, 0xd9, 0x5c, 0x24, 0x18 };

	//Jump Back Addresses
	DWORD rearLightFunctionJumpBackAddress = 0x005108f9;
	DWORD glareColourJumpBack = 0x0048cf12;
	DWORD glareSizeJumpBack = 0x0048cf67;

	//Function Addresses
	DWORD IsRearLightOn = 0x00510778;	// IsCarRearLightOn?(ESI = CarDynamicData, EAX = car index): GP4's pit limiter blink, else its rain light
	DWORD DeviceFlushQueuedStates = 0x0044d440;	// CGP4Device::FlushQueuedStates, __thiscall

	typedef void(__thiscall* DeviceFlushQueuedStatesType)(BYTE*);
	const DeviceFlushQueuedStatesType DeviceFlushQueuedStatesFunc = (DeviceFlushQueuedStatesType)DeviceFlushQueuedStates;

	//Parameters
	unsigned short maxBrakeValue = 0x4000;
	unsigned short minBrakeValue = 0x333;
	const int32_t ONE_FOOT_PER_SECOND = 0x400000;	// CarDynamicData speed units
	const DWORD RACE_CLOCK_MS = 0x0066d814;			// g_raceClockMs: GP4's race clock, stops while paused

	// ERS charging, from GP4's own driving (measured over 3 laps, 3 AI cars: on about a third of the lap, in 7..9 periods of about 3 s)
	const int32_t ERS_MIN_SPEED = static_cast<int32_t>(80 / 1.09728 * ONE_FOOT_PER_SECOND);	// 80 km/h
	const uint16_t FULL_THROTTLE = 0x4000;
	const uint16_t ERS_PARTIAL_THROTTLE = 0x3000;	// below 75% throttle
	const int16_t ERS_FLAT_SPEED_DELTA = 2;			// full throttle in top gear, speed no longer rising: end of a straight
	const int GP4_BLINK_PERIOD_MS = 67;		// GP4's pit limiter blink: 4 frames on, 4 off, ~67 ms each at 60 fps
	const uint8_t RAIN_LIGHT_ON_WATER = 0x30;	// GP4's rain light threshold on wheel 0's water (UpdateCarRainLight?)
	const uint8_t RAIN_LIGHT_OFF_WATER = 0x24;	// one wetting step lower, so the light does not flicker around the threshold

	//Data Variables
	unsigned int rearLightOn = 0;

	DWORD carDynDataAddress = 0;

	/*
	F1 rear lights flash at different rates (Hz) to signal conditions:
	4Hz (fast) in the wet for visibility;
	2Hz (slow) for energy harvesting (ERS recovery) or Pit Limiter use; and
	2Hz for 10 secs after Safety Car/VSC;
	*/

	bool RearLight::wetWeatherBlinking = false;
	int RearLight::wetWeatherPeriodMs = 250;

	bool RearLight::pitLimiterBlinking = true;
	int RearLight::pitLimiterPeriodMs = GP4_BLINK_PERIOD_MS;

	bool RearLight::chargeERSBlinking = true;
	int RearLight::chargeERSPeriodMs = 500;

	bool RearLight::runningLight = false;	// GP4 has none

	//static Random Number Generator for random time offsets
	std::mt19937 Blinker::rng(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));

	vector<RearLight> rearLights;		// one per car, sized with GP4's car count

	DWORD glareSavedFog = 0;

	// Glare settings: colour per light, size per light. The defaults are GP4's own glare
	const DWORD D3DTOP_SELECTARG2 = 3;
	const DWORD D3DTOP_MODULATE = 4;
	const float GP4_GLARE_SIZE_OFFSET = 0.2f;	// GP4's quad half-size w + 0.2

	bool glareColourSet = false;
	BGRA glareColour;
	float glareSize = 1.0f;

	// Intensity per state, of the glare (multiplier of GP4's) and of the lamp (the same, up to GP4's full brightness)
	float lightIntensity[NUM_REAR_LIGHT_STATES] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.3f };	// per REAR_LIGHT_STATE

	// The lamp: GP4 draws rear_light_on with an emissive material, so both car shaders use its object's glow value,
	// TEXTUREFACTOR grey = (1 - value) * 255. GP4 writes that value for the brake glows only, so the lamp is always at full
	const DWORD CAR_REAR_LIGHT_OBJECT = 0x49a8;	// rearLightObjectIndex_0x49a8, looked up in LOD 0 and used by GP4 for every LOD
	const int REAR_LIGHT_LODS = 4;				// SetupPartForDraw? draws the lamp below LOD 4
	const char* REAR_LIGHT_OBJECT_NAME = "rear_light_on";

	// The running light's intensity only counts with the running light on, its default is not GP4's
	bool intensityDiffersFromGP4()
	{
		return (RearLight::runningLight && lightIntensity[RUNNING] != 1.0f) ||
			std::any_of(std::begin(lightIntensity), std::begin(lightIntensity) + RUNNING, [](float intensity) { return intensity != 1.0f; });
	}

	bool glareDiffersFromGP4()
	{
		return glareColourSet || glareSize != 1.0f || intensityDiffersFromGP4();
	}

	// The glare's vertex colour: GP4's alpha times the intensity of the car's state, the set colour or GP4's white
	DWORD __cdecl glareVertexColour(DWORD car, DWORD alpha)
	{
		float intensity = (car < rearLights.size()) ? lightIntensity[rearLights[car].getShownState()] : 1.0f;
		DWORD a = static_cast<DWORD>((std::min)(255.0f, alpha * intensity));
		DWORD rgb = glareColourSet ? (glareColour.getColour() & 0xffffff) : 0xffffff;

		return (a << 24) | rgb;
	}

	// Replaces GP4's vertex colour build: EAX = GP4's alpha (0..255), the glare's lod entry (car index first) at [esp+0x2c];
	// the FPU stack is empty here, so C++ can be called
	__declspec(naked) void glareColourFunction()
	{
		__asm mov ecx, [esp + 0x2c]
		__asm push eax
		__asm push dword ptr [ecx]
		__asm call glareVertexColour
		__asm add esp, 8
		__asm mov edi, eax
		__asm fld dword ptr [esp + 0x1c]	// GP4's next instruction, moved here
		__asm jmp glareColourJumpBack
	}

	// Replaces GP4's half-size store: ST0 = w, half-size = (w + 0.2) * GlareSize
	__declspec(naked) void glareSizeFunction()
	{
		__asm fadd GP4_GLARE_SIZE_OFFSET
		__asm fmul glareSize
		__asm fstp dword ptr [esp + 0x18]
		__asm jmp glareSizeJumpBack
	}

	// Glare fog fix: GP4 draws the glare with whatever fog state the previous draw left (on or off from frame to frame, so spray
	// greys it at random). It is a light, drawn among effects GP4 draws without fog, so it is drawn without fog here, reflections included
	void __fastcall glareFlushFunc(BYTE* device, void* /*edx*/)
	{
		DeviceGetRenderStateFunc(device, D3DRS_FOGENABLE, &glareSavedFog);
		DeviceQueueRenderStateFunc(device, D3DRS_FOGENABLE, FALSE);

		if (glareColourSet)
		{
			DeviceQueueTextureStageStateFunc(device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);	// colour from the vertices, shape from the texture's alpha
		}

		DeviceFlushQueuedStatesFunc(device);
	}

	// After the glare draw: GP4's own restore, then the fog state as it was, so what follows draws as in GP4
	int __fastcall glareLightingRestoreFunc(BYTE* device, void* /*edx*/, DWORD state, DWORD value)
	{
		DeviceQueueRenderStateFunc(device, state, value);

		if (glareColourSet)
		{
			DeviceQueueTextureStageStateFunc(device, 0, D3DTSS_COLOROP, D3DTOP_MODULATE);	// GP4's own, as it set it
		}

		return DeviceQueueRenderStateFunc(device, D3DRS_FOGENABLE, glareSavedFog);
	}

	// GP4's own rear light: steady on with its rain light, blinking in the pit lane while its limiter is on. The defaults describe it;
	// any other setting hooks the light and GP4++ decides it alone
	bool differsFromGP4()
	{
		return !wetWeatherLight || RearLight::wetWeatherBlinking || brakeLight || chargeERSLight || RearLight::runningLight ||
			!pitLimiterLight || !RearLight::pitLimiterBlinking || RearLight::pitLimiterPeriodMs != GP4_BLINK_PERIOD_MS || glareDiffersFromGP4();
	}

	// GP4's rain light, fixed: GP4 sets it (and the teammate's) at its wheel water threshold and never clears it until the next session.
	// Now each car's own wheel 0 water sets it, and it is cleared again once the track under the car dries
	void updateRainLight(CarDynamicData* carDynData)
	{
		uint8_t water = static_cast<uint8_t>(carDynData->wheelWater & 0xFF);

		if (water >= RAIN_LIGHT_ON_WATER)
		{
			carDynData->flags_0x230.rainLightOn = 1;
		}
		else if (water < RAIN_LIGHT_OFF_WATER)
		{
			carDynData->flags_0x230.rainLightOn = 0;
		}
	}

	__declspec(naked) void updateCarRainLightFunction()
	{
		__asm pushad
		__asm push ESI
		__asm call updateRainLight
		__asm add ESP, 4
		__asm popad
		__asm ret
	}

	// ERS charging condition, from GP4's own driving: above 80 km/h and braking, below 75% throttle, slowing, or flat out in top gear
	// with the speed no longer rising (end of a straight). RearLight smooths it on the race clock
	bool isChargingConditionERS(CarDynamicData* carDynData)
	{
		return static_cast<int32_t>(carDynData->speed.speedInt) > ERS_MIN_SPEED &&
			(carDynData->brake > 0 || carDynData->throttle < ERS_PARTIAL_THROTTLE || carDynData->speedDelta < 0 ||
				(carDynData->throttle >= FULL_THROTTLE && carDynData->gear == carDynData->numGears && carDynData->speedDelta <= ERS_FLAT_SPEED_DELTA));
	}

	// The lamp's brightness, on each LOD that GP4 draws it on. A car whose pointers or object do not check out keeps GP4's lamp
	void setLampIntensity(unsigned int car, float intensity)
	{
		BYTE* carObject = MemUtils::addressToValue<BYTE*>(ARR_CARS + car * sizeof(DWORD));
		BYTE* meshes = carObject != NULL ? MemUtils::field<BYTE*>(carObject, CAR_BODY_MESHES) : NULL;
		int objectIndex = carObject != NULL ? MemUtils::field<int>(carObject, CAR_REAR_LIGHT_OBJECT) : -1;

		if (meshes == NULL || objectIndex < 0)
		{
			return;
		}

		float invGlow = 1.0f - (std::min)(1.0f, intensity);

		for (int lod = 0; lod < REAR_LIGHT_LODS; lod++)
		{
			BYTE* mesh = MemUtils::field<BYTE*>(meshes, MESH_CONTAINER_LODS + lod * sizeof(DWORD));

			if (mesh == NULL || MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) == NULL || (DWORD)objectIndex >= MemUtils::field<DWORD>(mesh, MESH_NUM_OBJECTS))
			{
				continue;
			}

			// GP4 uses LOD 0's index on every LOD: only the lamp itself, should a LOD have its objects in another order
			const char* name = meshObjectName(mesh, objectIndex);

			if (name == NULL || _stricmp(name, REAR_LIGHT_OBJECT_NAME) != 0)
			{
				continue;
			}

			BYTE* record = MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) + objectIndex * MESH_OBJECT_SIZE;
			BYTE* data = MemUtils::field<BYTE*>(record, MESH_OBJECT_DATA);
			CGP4MeshShaderData* shaderData = data != NULL ? MemUtils::field<CGP4MeshShaderData*>(data, OBJECT_DATA_SHADER_DATA) : NULL;

			if (shaderData == NULL)
			{
				continue;
			}

			CGP4MeshShaderData& lamp = shaderData[MemUtils::field<int>(record, MESH_OBJECT_INDEX)];

			// Each car shader reads only its own value
			memcpy(&lamp.params[CAR_PARAM_ADVANCED_INV_GLOW], &invGlow, sizeof(float));
			memcpy(&lamp.params[CAR_PARAM_INV_GLOW], &invGlow, sizeof(float));
		}
	}

	// car: the physics data's car in GP4's car order (arr_Cars, the glare's lod entries), as GP4's renderer matches them
	int calcRearLightState(CarDynamicData* carDynData)
	{
		unsigned int car = static_cast<unsigned int>(carDynData->id & 0x3f) - 1;

		// GP4's rain light (IsCarRainLightOn?): on while the car's wheels are wet (with GP4++'s fix)
		bool wet = carDynData->flags_0x230.rainLightOn;

		// Only if GP4's car is not one of the cars read at load: GP4's rain light
		if (car >= rearLights.size())
		{
			return wet ? 1 : 0;
		}

		RearLight& light = rearLights[car];

		// Before the priority chain, so the ERS timing keeps running while a higher state shows
		bool chargingERS = chargeERSLight &&
			light.updateChargingERS(isChargingConditionERS(carDynData), MemUtils::addressToValue<DWORD>(RACE_CLOCK_MS));

		if (brakeLight && (carDynData->brake > minBrakeValue))
		{
			light.setState(BRAKE);
		}
		else if (pitLimiterLight && PitLimiter::isActive(carDynData))
		{
			light.setState(PIT_LIMITER);
		}
		else if (chargingERS)
		{
			light.setState(CHARGE_ERS);
		}
		else if (wetWeatherLight && wet)
		{
			light.setState(WET);
		}
		else
		{
			light.setState(OFF);
		}

		bool on = light.update();

		// Off, GP4 does not draw the lamp
		if (on && intensityDiffersFromGP4())
		{
			setLampIntensity(car, lightIntensity[light.getShownState()]);
		}

		return on;
	}

	__declspec(naked) void rearLightFunction()
	{
		RegUtils::saveVolatileRegisters();

		__asm mov carDynDataAddress, ESI

		// GP4++ decides the light alone: GP4's IsCarRearLightOn? is not called
		rearLightOn = calcRearLightState(MemUtils::addressToPtr<CarDynamicData>(carDynDataAddress));

		RegUtils::restoreVolatileRegisters();

		__asm mov EAX, rearLightOn

		__asm jmp rearLightFunctionJumpBackAddress //jump back into regular flow
	}

	void LoadSettings(IniFile iniSettings)
	{
		//Utility string builder
		std::ostringstream messageBuilder;

		// Running light: always on at a lower intensity, the states raise it
		try
		{
			RearLight::runningLight = iniSettings["RearLight"]["RunningLight"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Rear Light - Running Light : " + string(RearLight::runningLight ? "Enabled" : "Disabled"));

		//Wet weather rear light
		try
		{
			wetWeatherLight = iniSettings["RearLight"]["WetWeather"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Rear Light - Wet Weather : " + string(wetWeatherLight ? "Enabled" : "Disabled"));

		if (wetWeatherLight)
		{
			//Wet weather rear light blinking
			try
			{
				RearLight::wetWeatherBlinking = iniSettings["RearLight"]["WetWeatherBlinking"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("Rear Light - Wet Weather Blinking : " + string(RearLight::wetWeatherBlinking ? "Enabled" : "Disabled"));

			if (RearLight::wetWeatherBlinking)
			{
				try
				{
					RearLight::wetWeatherPeriodMs = iniSettings["RearLight"]["WetWeatherPeriod"].getAs<int>();
				}
				catch (exception ex) {}

				OutputGP4PPDebugString("Rear Light - Wet Weather Period : " + to_string(RearLight::wetWeatherPeriodMs) + " ms");
			}
		}

		//Brake rear light
		try
		{
			brakeLight = iniSettings["RearLight"]["Brake"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Rear Light - Brake : " + string(brakeLight ? "Enabled" : "Disabled"));

		if (brakeLight)
		{
			try
			{
				brakeThreshold = iniSettings["RearLight"]["BrakeThreshold"].getAs<short>();
			}
			catch (exception ex) {}

			messageBuilder.str(string());

			messageBuilder << "Rear Light - Brake Threshold : " << brakeThreshold << " %";

			if (brakeThreshold > 100)
			{
				messageBuilder << " (Clamped to 100 %)";
				brakeThreshold = 100;
			}
			else if (brakeThreshold < 0)
			{
				messageBuilder << " (Clamped to 0 %)";
				brakeThreshold = 0;
			}

			minBrakeValue = static_cast<unsigned short>((brakeThreshold / 100.0f) * maxBrakeValue);

			OutputGP4PPDebugString(messageBuilder.str());
		}

		// Pit Limiter rear light
		try
		{
			pitLimiterLight = iniSettings["RearLight"]["PitLimiter"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Rear Light - Pit Limiter : " + string(pitLimiterLight ? "Enabled" : "Disabled"));

		if (pitLimiterLight)
		{
			//Pit Limiter rear light blinking
			try
			{
				RearLight::pitLimiterBlinking = iniSettings["RearLight"]["PitLimiterBlinking"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("Rear Light - Pit Limiter Blinking : " + string(RearLight::pitLimiterBlinking ? "Enabled" : "Disabled"));

			if (RearLight::pitLimiterBlinking)
			{
				try
				{
					RearLight::pitLimiterPeriodMs = iniSettings["RearLight"]["PitLimiterPeriod"].getAs<int>();
				}
				catch (exception ex) {}

				OutputGP4PPDebugString("Rear Light - Pit Limiter Period : " + to_string(RearLight::pitLimiterPeriodMs) + " ms");
			}
		}

		// Charge ERS rear light
		try 
		{
			chargeERSLight = iniSettings["RearLight"]["ChargeERS"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Rear Light - Charge ERS : " + string(chargeERSLight ? "Enabled" : "Disabled"));

		if (chargeERSLight)
		{
			//Charge ERS rear light blinking
			try
			{
				RearLight::chargeERSBlinking = iniSettings["RearLight"]["ChargeERSBlinking"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("Rear Light - Charge ERS Blinking : " + string(RearLight::chargeERSBlinking ? "Enabled" : "Disabled"));

			if (RearLight::chargeERSBlinking)
			{
				try
				{
					RearLight::chargeERSPeriodMs = iniSettings["RearLight"]["ChargeERSPeriod"].getAs<int>();
				}
				catch (exception ex) {}

				OutputGP4PPDebugString("Rear Light - Charge ERS Period : " + to_string(RearLight::chargeERSPeriodMs) + " ms");
			}
		}

		// Glare colour: 0-255 BGR, empty = the colour of GP4's brakeglow.tex
		try
		{
			vector<short> values = iniSettings["RearLight"]["GlareColour"].getVectorAs<short>();

			if (values.size() >= 3)
			{
				glareColour = BGRA(values[0], values[1], values[2], 0);
				glareColourSet = true;
			}
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Rear Light - Glare Colour : " + (glareColourSet ? to_string(glareColour.getB()) + ", " + to_string(glareColour.getG()) + ", " + to_string(glareColour.getR()) + " (BGR)" : string("GP4's")));

		// Glare size and light intensities: multipliers of GP4's own, values of 0 or less ignored (the lamp stops at GP4's full brightness)
		auto readMultiplier = [&](const string& key, float& value)
		{
			try
			{
				float read = iniSettings["RearLight"][key].getAs<float>();

				if (read > 0.0f)
				{
					value = read;
				}
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("Rear Light - " + key + " : " + to_string(value));
		};

		readMultiplier("GlareSize", glareSize);
		readMultiplier("WetWeatherIntensity", lightIntensity[WET]);
		readMultiplier("BrakeIntensity", lightIntensity[BRAKE]);
		readMultiplier("PitLimiterIntensity", lightIntensity[PIT_LIMITER]);
		readMultiplier("ChargeERSIntensity", lightIntensity[CHARGE_ERS]);
		readMultiplier("RunningLightIntensity", lightIntensity[RUNNING]);
	}



	void ApplyPatches()
	{
		// Rain light fix, always: GP4's rain light turns off again once the track under the car dries
		bool rainLightCode = MemUtils::bytesMatch(updateCarRainLightAddress, updateCarRainLightBytes);

		if (rainLightCode)
		{
			MemUtils::rerouteFunction(updateCarRainLightAddress, PtrToUlong(updateCarRainLightFunction), VAR_NAME(updateCarRainLightFunction));
		}

		OutputGP4PPDebugString("Rain Light Fix : " + string(rainLightCode ? "Applied" : "Not applied"));

		// Glare fog fix, always: the rear light glare is drawn without fog, instead of with whatever fog state the previous draw left
		bool glareCalls = MemUtils::isCallTo(glareFlushCall, DeviceFlushQueuedStates)
			&& MemUtils::isCallTo(glareLightingRestoreCall, DeviceQueueRenderState);

		if (glareCalls)
		{
			MemUtils::injectFunctionCall(glareFlushCall, PtrToUlong(glareFlushFunc), VAR_NAME(glareFlushFunc));
			MemUtils::injectFunctionCall(glareLightingRestoreCall, PtrToUlong(glareLightingRestoreFunc), VAR_NAME(glareLightingRestoreFunc));
		}

		OutputGP4PPDebugString("Rear Light Glare Fog Fix : " + string(glareCalls ? "Applied" : "Not applied"));

		if (!differsFromGP4())
		{
			OutputGP4PPDebugString("Rear Light patch : Not needed (settings match GP4)");
			return;
		}

		int numCars = readNumCars();
		bool rearLightCall = numCars > 0 && MemUtils::isCallTo(rearLightFunctionAddress, IsRearLightOn);

		if (rearLightCall)
		{
			rearLights.resize(numCars);

			MemUtils::rerouteFunction(rearLightFunctionAddress, PtrToUlong(rearLightFunction), VAR_NAME(rearLightFunction));
		}

		OutputGP4PPDebugString("Rear Light patch : " + string(rearLightCall ? "Applied" : "Not applied"));

		// Glare colour, size and intensity per state: needs GP4++'s rear light states and the glare fog fix hooks (colour mode)
		if (glareDiffersFromGP4())
		{
			bool glareCode = rearLightCall && glareCalls
				&& MemUtils::bytesMatch(glareColourAddress, glareColourBytes)
				&& MemUtils::bytesMatch(glareSizeAddress, glareSizeBytes);

			if (glareCode)
			{
				MemUtils::rerouteFunction(glareColourAddress, PtrToUlong(glareColourFunction), sizeof(glareColourBytes), VAR_NAME(glareColourFunction));
				MemUtils::rerouteFunction(glareSizeAddress, PtrToUlong(glareSizeFunction), sizeof(glareSizeBytes), VAR_NAME(glareSizeFunction));
			}
			else
			{
				glareColourSet = false;		// GP4's own glare, so the colour mode is not switched either
			}

			OutputGP4PPDebugString("Rear Light Glare patch : " + string(glareCode ? "Applied" : "Not applied"));
		}
	}
}