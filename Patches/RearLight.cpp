#include "RearLight.h"
#include "../Utils/Helpers.h"
#include "../Utils/CarDynamicData.h"
#include "../Utils/PitLimiter.h"
#include "../Utils/GP4Cars.h"
#include "../Utils/GP4Device.h"
#include "../Utils/GP4Mesh.h"
#include "../Utils/D3DTypes.h"
#include "../Utils/BGRA.h"
#include "../Utils/Tweaker.h"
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
	DWORD glareDrawCall = 0x0049b998;				// RenderView?: call DrawCarRearLightGlows(device, -1, 0)
	DWORD glareReflectionDrawCall = 0x00499d7f;		// DrawWetReflections?: call DrawCarRearLightGlows(device, -1, 1)
	DWORD glareAnchorAddress = 0x0048ce07;			// DrawCarRearLightGlows: the anchor (0, -0.1, -2.27) to [esp+0x38..0x40], test al, al in between
	const BYTE glareAnchorBytes[] = { 0xc7, 0x44, 0x24, 0x38, 0x00, 0x00, 0x00, 0x00, 0x84, 0xc0, 0xc7, 0x44, 0x24, 0x3c, 0xcd, 0xcc, 0xcc, 0xbd,
		0xc7, 0x44, 0x24, 0x40, 0xae, 0x47, 0x11, 0xc0 };

	//Jump Back Addresses
	DWORD rearLightFunctionJumpBackAddress = 0x005108f9;
	DWORD glareColourJumpBack = 0x0048cf12;
	DWORD glareSizeJumpBack = 0x0048cf67;
	DWORD glareAnchorJumpBack = 0x0048ce21;

	//Function Addresses
	DWORD IsRearLightOn = 0x00510778;	// IsCarRearLightOn?(ESI = CarDynamicData, EAX = car index): GP4's pit limiter blink, else its rain light
	DWORD DeviceFlushQueuedStates = 0x0044d440;	// CGP4Device::FlushQueuedStates, __thiscall
	DWORD DrawCarRearLightGlows = 0x0048cbf0;	// DrawCarRearLightGlows(device, skipCar, reflected), __cdecl: one glare per car

	typedef void(__thiscall* DeviceFlushQueuedStatesType)(BYTE*);
	const DeviceFlushQueuedStatesType DeviceFlushQueuedStatesFunc = (DeviceFlushQueuedStatesType)DeviceFlushQueuedStates;
	typedef void(__cdecl* DrawCarRearLightGlowsType)(BYTE*, int, char);
	const DrawCarRearLightGlowsType DrawCarRearLightGlowsFunc = (DrawCarRearLightGlowsType)DrawCarRearLightGlows;

	// GP4 Tweaker's rear light tweaks (RearLightBrake, AmbientPos): patched when GP4 Tweaker loads, after GP4++, over GP4++'s glare
	// hooks. Each site gets a call to GP4 Tweaker's dispatcher; GP4's code at each one, to restore
	DWORD tweakerLampBrakeAddress = 0x00487a81;		// the rear_light_on object on braking (RearLightBrake)
	const BYTE tweakerLampBrakeBytes[] = { 0x8a, 0x85, 0xd0, 0x49, 0x00, 0x00, 0x84, 0xc0, 0x74, 0x22, 0x8a, 0x85, 0xd4, 0x13, 0x00, 0x00 };
	DWORD tweakerGlareBrakeAddress = 0x0048ccba;	// DrawCarRearLightGlows: the glare on braking (RearLightBrake, AmbientPos)
	const BYTE tweakerGlareBrakeBytes[] = { 0x8a, 0x86, 0xd0, 0x49, 0x00, 0x00, 0x84, 0xc0, 0x0f, 0x84, 0x64, 0x04, 0x00, 0x00 };
	DWORD tweakerGlareAnchorAddress = 0x0048ce00;	// DrawCarRearLightGlows: the anchor of each light (AmbientPos)
	const BYTE tweakerGlareAnchorBytes[] = { 0x8a, 0x84, 0x24, 0x9c, 0x01, 0x00, 0x00, 0xc7, 0x44, 0x24, 0x38, 0x00, 0x00, 0x00, 0x00, 0x84, 0xc0 };
	DWORD tweakerGlareLoopAddress = 0x0048d12c;		// DrawCarRearLightGlows: each car's entry once per light (AmbientPos)
	const BYTE tweakerGlareLoopBytes[] = { 0x8b, 0x44, 0x24, 0x44, 0x83, 0xc1, 0x78, 0x40, 0x89, 0x4c, 0x24, 0x2c, 0x3b, 0xc2, 0x89, 0x44, 0x24, 0x44 };
	DWORD tweakerGlareSizeAddress = 0x0048cf59;		// DrawCarRearLightGlows: the size of each light (AmbientPos), GP4++'s size hook within
	const BYTE tweakerGlareSizeBytes[] = { 0xd9, 0x44, 0x24, 0x28, 0xd8, 0x05, 0xdc, 0x04, 0x5f, 0x00, 0xd9, 0x5c, 0x24, 0x18 };
	// The transparency of each light (AmbientPos) is at GP4++'s colour hook: glareColourAddress, glareColourBytes

	// What ApplyPatches hooked, for GP4 Tweaker's override
	bool rearLightPatched = false;
	bool glarePatched = false;
	bool glarePositionsPatched = false;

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
	const DWORD CAR_REAR_LIGHT_ON = 0x49d0;		// rearLightOn_0x49d0, byte: DrawCarRearLightGlows draws the car's glare when set

	// Glare positions: GP4 draws one glare per car at a fixed point. More are drawn by calling its glare draw once per position,
	// with the cars that have fewer positions switched off for that pass
	const int MAX_GLARE_POSITIONS = 32;
	const float GP4_GLARE_ANCHOR[3] = { 0.0f, -0.1f, -2.27f };	// car space, metres
	const float MAX_GLARE_OFFSET = 100.0f;		// sanity limit on the lamp's centre, metres
	const string REAR_LIGHT_SECTION = "RearLight";

	struct GlarePositions
	{
		bool autoSet = false;		// GlareAutoPosition present
		bool autoPosition = false;
		float size = 0.0f;			// the car section's GlareSize, 0 = not set (the global one is glareSize)
		vector<GlarePoint> points;	// with their GlareSize<n>
	};

	GlarePositions globalGlarePositions;
	IniFile rearLightsIni;
	bool rearLightsIniLoaded = false;
	string rearLightsIniName = "RearLights.ini";

	size_t maxGlares = 1;
	size_t glarePass = 0;						// the position drawn by the current call of GP4's glare draw
	bool glareLayoutSet = false;				// glare positions or per-car / per-glare sizes
	float currentGlareSize = 1.0f;				// the glare being built: its GlareSize<n>, else its car's GlareSize, else the global one

	bool lampCentre(unsigned int car, float* centre);

	// The running light's intensity only counts with the running light on, its default is not GP4's
	bool intensityDiffersFromGP4()
	{
		return (RearLight::runningLight && lightIntensity[RUNNING] != 1.0f) ||
			std::any_of(std::begin(lightIntensity), std::begin(lightIntensity) + RUNNING, [](float intensity) { return intensity != 1.0f; });
	}

	bool glareDiffersFromGP4()
	{
		return glareColourSet || glareSize != 1.0f || intensityDiffersFromGP4() || glareLayoutSet;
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

	// Replaces GP4's half-size store: ST0 = w, half-size = (w + 0.2) * the glare's size (set by the glare anchor, else GlareSize)
	__declspec(naked) void glareSizeFunction()
	{
		__asm fadd GP4_GLARE_SIZE_OFFSET
		__asm fmul currentGlareSize
		__asm fstp dword ptr [esp + 0x18]
		__asm jmp glareSizeJumpBack
	}

	// A car's glares: one on its lamp when auto positioned and the lamp is found, else its positions, else GP4's single glare
	size_t carGlareCount(unsigned int car)
	{
		GlarePoint centre;

		if (car >= rearLights.size() || (rearLights[car].isGlareAuto() && lampCentre(car, centre.xyz)))
		{
			return 1;
		}

		return (std::max)(static_cast<size_t>(1), rearLights[car].getGlarePoints().size());
	}

	// The glare's point for this pass, in car space: GP4 then moves it with the car (and mirrors it for the reflections).
	// Also its size, for the size hook further on in the same car's glare
	void __cdecl glareAnchor(DWORD car, float* anchor)
	{
		currentGlareSize = glareSize;

		if (car < rearLights.size())
		{
			const vector<GlarePoint>& points = rearLights[car].getGlarePoints();

			currentGlareSize = rearLights[car].getGlareSize();

			if (rearLights[car].isGlareAuto() && glarePass == 0 && lampCentre(car, anchor))
			{
				return;
			}

			if (glarePass < points.size())
			{
				memcpy(anchor, points[glarePass].xyz, sizeof(points[glarePass].xyz));

				if (points[glarePass].size > 0.0f)
				{
					currentGlareSize = points[glarePass].size;
				}

				return;
			}
		}

		memcpy(anchor, GP4_GLARE_ANCHOR, sizeof(GP4_GLARE_ANCHOR));
	}

	// Replaces GP4's anchor stores: the glare's lod entry (car index first) at [esp+0x2c], the anchor at [esp+0x38..0x40],
	// AL = reflected for GP4's test. The FPU stack is empty here (both paths in come from calls or a branch past them)
	__declspec(naked) void glareAnchorFunction()
	{
		__asm pushad
		__asm lea eax, [esp + 0x20 + 0x38]
		__asm push eax
		__asm mov ecx, [esp + 0x24 + 0x2c]
		__asm push dword ptr [ecx]
		__asm call glareAnchor
		__asm add esp, 8
		__asm popad
		__asm test al, al	// GP4's own, moved here: the jump back is its jz
		__asm jmp glareAnchorJumpBack
	}

	vector<BYTE> savedRearLightOn;

	// GP4's glare draw, once per glare position: a car with fewer glares than the pass has its rear light flag cleared for that pass
	// only, and restored after it
	void __cdecl drawRearLightGlowsFunc(BYTE* device, int skipCar, char reflected)
	{
		size_t numCars = rearLights.size();
		vector<size_t> glareCounts(numCars);

		savedRearLightOn.resize(numCars);

		for (unsigned int car = 0; car < numCars; car++)
		{
			glareCounts[car] = carGlareCount(car);
		}

		for (glarePass = 0; glarePass < maxGlares; glarePass++)
		{
			for (unsigned int car = 0; car < numCars; car++)
			{
				BYTE* carObject = MemUtils::addressToValue<BYTE*>(ARR_CARS + car * sizeof(DWORD));

				if (carObject != NULL)
				{
					savedRearLightOn[car] = MemUtils::field<BYTE>(carObject, CAR_REAR_LIGHT_ON);

					if (glarePass >= glareCounts[car])
					{
						MemUtils::field<BYTE>(carObject, CAR_REAR_LIGHT_ON) = 0;
					}
				}
			}

			DrawCarRearLightGlowsFunc(device, skipCar, reflected);

			for (unsigned int car = 0; car < numCars; car++)
			{
				BYTE* carObject = MemUtils::addressToValue<BYTE*>(ARR_CARS + car * sizeof(DWORD));

				if (carObject != NULL)
				{
					MemUtils::field<BYTE>(carObject, CAR_REAR_LIGHT_ON) = savedRearLightOn[car];
				}
			}
		}

		glarePass = 0;
	}

	// A size key of a section: a multiplier of GP4's size, 0 when missing or invalid (logged)
	float readGlareSize(const IniFile& ini, const string& section, const string& key, const string& logName)
	{
		if (!ini.hasKey(section, key))
		{
			return 0.0f;
		}

		try
		{
			float size = ini.get(section, key).getAs<float>();

			if (size > 0.0f)
			{
				return size;
			}
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Rear Light - " + logName + " " + key + " : invalid (needs a number above 0), ignored");

		return 0.0f;
	}

	// GlareAutoPosition, GlarePosition1..32 and their GlareSize1..32 of a section, and its GlareSize for a car section (the global
	// one is read with the other multipliers). Entries end at the first missing or empty number; an entry that is not 3 numbers is
	// skipped, its size with it
	GlarePositions readGlarePositions(const IniFile& ini, const string& section, const string& logName, bool carSection)
	{
		GlarePositions positions;
		vector<bool> sized(MAX_GLARE_POSITIONS + 1, false);	// GlareSize<n> used with its position

		if (carSection)
		{
			positions.size = readGlareSize(ini, section, "GlareSize", logName);
		}

		if (ini.hasKey(section, "GlareAutoPosition"))
		{
			try
			{
				positions.autoPosition = ini.get(section, "GlareAutoPosition").getAs<bool>();
				positions.autoSet = true;
			}
			catch (exception ex)
			{
				OutputGP4PPDebugString("Rear Light - " + logName + " GlareAutoPosition : invalid, ignored");
			}
		}

		int number = 1;

		for (; number <= MAX_GLARE_POSITIONS; number++)
		{
			string key = "GlarePosition" + to_string(number);

			if (!ini.hasKey(section, key) || ini.get(section, key).length() == 0)
			{
				break;
			}

			try
			{
				vector<float> values = ini.get(section, key).getVectorAs<float>();

				if (values.size() == 3)
				{
					positions.points.push_back({ { values[0], values[1], values[2] }, readGlareSize(ini, section, "GlareSize" + to_string(number), logName) });
					sized[number] = true;
					continue;
				}
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("Rear Light - " + logName + " " + key + " : invalid (needs x, y, z), skipped");
		}

		// Numbered after the end of the list, or above the cap
		for (int later = number + 1; later <= MAX_GLARE_POSITIONS + 1; later++)
		{
			if (ini.hasKey(section, "GlarePosition" + to_string(later)))
			{
				OutputGP4PPDebugString("Rear Light - " + logName + " GlarePosition" + to_string(later) + " and later : ignored (" +
					(later > MAX_GLARE_POSITIONS ? "at most " + to_string(MAX_GLARE_POSITIONS) : "GlarePosition" + to_string(later - 1) + " missing or empty") + ")");
				break;
			}
		}

		// Sizes without a position: past the end of the list, or of a skipped entry
		for (int sizeNumber = 1; sizeNumber <= MAX_GLARE_POSITIONS; sizeNumber++)
		{
			string key = "GlareSize" + to_string(sizeNumber);

			if (!sized[sizeNumber] && ini.hasKey(section, key))
			{
				OutputGP4PPDebugString("Rear Light - " + logName + " " + key + " : ignored (no GlarePosition" + to_string(sizeNumber) + ")");
			}
		}

		return positions;
	}

	string describeGlarePositions(const GlarePositions& positions)
	{
		string autoText = positions.autoSet ? string("auto ") + (positions.autoPosition ? "on" : "off") : string("auto not set");
		string sizeText = positions.size > 0.0f ? ", size " + to_string(positions.size) : "";
		size_t numSized = std::count_if(positions.points.begin(), positions.points.end(), [](const GlarePoint& point) { return point.size > 0.0f; });

		return autoText + sizeText + ", " + to_string(positions.points.size()) + " position(s)" +
			(numSized > 0 ? " (" + to_string(numSized) + " with their own size)" : "");
	}

	// Each car's glares, first match wins: its own auto, its own positions, the global auto, the global positions, GP4's point.
	// Sizes rearLights: harmless when nothing is hooked, as only the hooks read it
	void resolveGlarePositions(int numCars)
	{
		rearLights.resize(numCars > 0 ? numCars : 0);
		maxGlares = 1;

		bool globalSet = globalGlarePositions.autoPosition || !globalGlarePositions.points.empty();
		bool anyCarSet = false;

		for (int car = 0; car < numCars; car++)
		{
			string section = REAR_LIGHT_SECTION + to_string(car + 1);
			GlarePositions positions;

			if (rearLightsIniLoaded && rearLightsIni.hasSection(section))
			{
				positions = readGlarePositions(rearLightsIni, section, section, true);
			}

			bool carSet = positions.autoSet || !positions.points.empty() || positions.size > 0.0f;

			// The points carry the GlareSize<n> of their own section; the car's GlareSize, else the global one, sizes the rest
			rearLights[car].setGlarePositions(positions.autoSet ? positions.autoPosition : (positions.points.empty() && globalGlarePositions.autoPosition),
				!positions.points.empty() ? positions.points : globalGlarePositions.points,
				positions.size > 0.0f ? positions.size : glareSize);
			maxGlares = (std::max)(maxGlares, rearLights[car].getGlarePoints().size());
			anyCarSet = anyCarSet || carSet;

			if (carSet)
			{
				OutputGP4PPDebugString("Rear Light - " + section + " : " + describeGlarePositions(positions));
			}
		}

		glareLayoutSet = globalSet || anyCarSet;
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

	// The car's body meshes and its lamp's object index (LOD 0's), false when the car's pointers do not check out
	bool carRearLightObject(unsigned int car, BYTE*& meshes, int& objectIndex)
	{
		BYTE* carObject = MemUtils::addressToValue<BYTE*>(ARR_CARS + car * sizeof(DWORD));

		meshes = carObject != NULL ? MemUtils::field<BYTE*>(carObject, CAR_BODY_MESHES) : NULL;
		objectIndex = carObject != NULL ? MemUtils::field<int>(carObject, CAR_REAR_LIGHT_OBJECT) : -1;

		return meshes != NULL && objectIndex >= 0;
	}

	// The lamp's object record in a LOD's mesh, NULL when that mesh has no rear_light_on at the index
	BYTE* rearLightRecord(BYTE* meshes, int lod, int objectIndex)
	{
		BYTE* mesh = MemUtils::field<BYTE*>(meshes, MESH_CONTAINER_LODS + lod * sizeof(DWORD));

		if (mesh == NULL || MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) == NULL || (DWORD)objectIndex >= MemUtils::field<DWORD>(mesh, MESH_NUM_OBJECTS))
		{
			return NULL;
		}

		// GP4 uses LOD 0's index on every LOD: only the lamp itself, should a LOD have its objects in another order
		const char* name = meshObjectName(mesh, objectIndex);

		if (name == NULL || _stricmp(name, REAR_LIGHT_OBJECT_NAME) != 0)
		{
			return NULL;
		}

		BYTE* record = MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) + objectIndex * MESH_OBJECT_SIZE;

		return MemUtils::field<BYTE*>(record, MESH_OBJECT_DATA) != NULL ? record : NULL;
	}

	// The lamp's centre in car space (its bounds centre in LOD 0, already in the frame the body is drawn in), false when not found
	bool lampCentre(unsigned int car, float* centre)
	{
		BYTE* meshes;
		int objectIndex;
		BYTE* record = carRearLightObject(car, meshes, objectIndex) ? rearLightRecord(meshes, 0, objectIndex) : NULL;
		BYTE* bounds = record != NULL ? MemUtils::field<BYTE*>(MemUtils::field<BYTE*>(record, MESH_OBJECT_DATA), OBJECT_DATA_BOUNDS) : NULL;

		if (bounds == NULL)
		{
			return false;
		}

		memcpy(centre, bounds + MemUtils::field<int>(record, MESH_OBJECT_INDEX) * OBJECT_BOUNDS_SIZE + OBJECT_BOUNDS_CENTRE, sizeof(GlarePoint::xyz));

		return std::all_of(centre, centre + 3, [](float value) { return fabsf(value) < MAX_GLARE_OFFSET; });
	}

	// The lamp's brightness, on each LOD that GP4 draws it on. A car whose pointers or object do not check out keeps GP4's lamp
	void setLampIntensity(unsigned int car, float intensity)
	{
		BYTE* meshes;
		int objectIndex;

		if (!carRearLightObject(car, meshes, objectIndex))
		{
			return;
		}

		float invGlow = 1.0f - (std::min)(1.0f, intensity);

		for (int lod = 0; lod < REAR_LIGHT_LODS; lod++)
		{
			BYTE* record = rearLightRecord(meshes, lod, objectIndex);

			if (record == NULL)
			{
				continue;
			}

			CGP4MeshShaderData* shaderData = MemUtils::field<CGP4MeshShaderData*>(MemUtils::field<BYTE*>(record, MESH_OBJECT_DATA), OBJECT_DATA_SHADER_DATA);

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

		// Only if GP4's car is not one of the cars read at load, or GP4 does not render this physics slot (parked in its garage,
		// as unused slots are, with the id of a car from an earlier session): GP4's rain light, the car's light is left alone
		if (car >= rearLights.size() || carDynData->flags_0x07A.parkedInGarage)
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

	void LoadSettings(IniFile iniSettings, string basePath)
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

		// Glare positions for every car, then each car's own from the per-car file
		currentGlareSize = glareSize;	// every glare's size, until per-car or per-glare sizes are hooked
		globalGlarePositions = readGlarePositions(iniSettings, REAR_LIGHT_SECTION, REAR_LIGHT_SECTION, false);

		OutputGP4PPDebugString("Rear Light - Glare Positions : " + describeGlarePositions(globalGlarePositions));

		if (iniSettings.hasKey(REAR_LIGHT_SECTION, "Ini") && iniSettings.get(REAR_LIGHT_SECTION, "Ini").length() > 0)
		{
			rearLightsIniName = iniSettings.get(REAR_LIGHT_SECTION, "Ini").getString();
		}

		rearLightsIniLoaded = rearLightsIni.load(basePath + rearLightsIniName);

		OutputGP4PPDebugString(string(rearLightsIniLoaded ? "Loaded " : "Failed to open ") + "Rear Lights INI: " + rearLightsIniName);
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

		// Before the check: per-car glare positions alone also take the light over
		int numCars = readNumCars();

		resolveGlarePositions(numCars);

		if (!differsFromGP4())
		{
			OutputGP4PPDebugString("Rear Light patch : Not needed (settings match GP4)");
			return;
		}

		bool rearLightCall = numCars > 0 && MemUtils::isCallTo(rearLightFunctionAddress, IsRearLightOn);

		if (rearLightCall)
		{
			rearLights.resize(numCars);

			MemUtils::rerouteFunction(rearLightFunctionAddress, PtrToUlong(rearLightFunction), VAR_NAME(rearLightFunction));
		}

		rearLightPatched = rearLightCall;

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

			glarePatched = glareCode;

			OutputGP4PPDebugString("Rear Light Glare patch : " + string(glareCode ? "Applied" : "Not applied"));

			// Glare positions: GP4's glare draw once per position, each pass with its own anchor
			if (glareLayoutSet)
			{
				bool positionsCode = glareCode
					&& MemUtils::isCallTo(glareDrawCall, DrawCarRearLightGlows)
					&& MemUtils::isCallTo(glareReflectionDrawCall, DrawCarRearLightGlows)
					&& MemUtils::bytesMatch(glareAnchorAddress, glareAnchorBytes);

				if (positionsCode)
				{
					MemUtils::rerouteFunction(glareAnchorAddress, PtrToUlong(glareAnchorFunction), sizeof(glareAnchorBytes), VAR_NAME(glareAnchorFunction));
					MemUtils::injectFunctionCall(glareDrawCall, PtrToUlong(drawRearLightGlowsFunc), VAR_NAME(drawRearLightGlowsFunc));
					MemUtils::injectFunctionCall(glareReflectionDrawCall, PtrToUlong(drawRearLightGlowsFunc), VAR_NAME(drawRearLightGlowsFunc));
				}

				glarePositionsPatched = positionsCode;

				OutputGP4PPDebugString("Rear Light Glare Positions : " + string(positionsCode ? "Applied" : "Not applied") +
					(positionsCode ? " (up to " + to_string(maxGlares) + " per car)" : ""));
			}
		}
	}

	// Restores GP4's code at a site GP4 Tweaker patched with a call to its dispatcher. Anything else at the site (GP4's code,
	// GP4++'s hook, another tool's patch) is left alone
	bool restoreTweakerSite(DWORD address, const BYTE* original, SIZE_T size)
	{
		bool tweakerCall = Tweaker::isPatchedAt(address, size);

		if (tweakerCall)
		{
			MemUtils::patchAddress(reinterpret_cast<LPVOID>(address), const_cast<LPBYTE>(original), size);
		}

		return tweakerCall;
	}

	void TweakerOverride()
	{
		Tweaker* tweaker = Tweaker::getInstance();

		if (tweaker == NULL || !tweaker->isEnabled())
		{
			return;
		}

		bool brakeTweak = tweaker->getTweakState("RearLightBrake");
		bool ambientTweak = tweaker->getTweakState("AmbientPos");

		// GP4 Tweaker's braking light on the rear_light_on object and on the glare goes with GP4++'s rear light states, both
		// following the car's state again, or with OverrideBrakeLight (legacy: GP4's own rear light and glare back, with the
		// default rear light settings)
		bool overrideBraking = rearLightPatched || tweaker->overridesBrakeLight();

		if (overrideBraking && (brakeTweak || ambientTweak))
		{
			bool lamp = restoreTweakerSite(tweakerLampBrakeAddress, tweakerLampBrakeBytes, sizeof(tweakerLampBrakeBytes));
			bool glare = restoreTweakerSite(tweakerGlareBrakeAddress, tweakerGlareBrakeBytes, sizeof(tweakerGlareBrakeBytes));

			OutputGP4PPDebugString("Rear Light - GP4 Tweaker braking light : " + string(!(lamp || glare) ? "Not patched by GP4 Tweaker" :
				rearLightPatched ? "Overridden by GP4++'s rear light" : "Overridden by OverrideBrakeLight"));
		}

		// GP4++'s glare: GP4 Tweaker's ambient lights (anchors, number, transparency, size) go, GP4++'s glare hooks go back.
		// Its larger glare buffers stay, they only leave room
		if (glarePatched && ambientTweak)
		{
			bool anchor = restoreTweakerSite(tweakerGlareAnchorAddress, tweakerGlareAnchorBytes, sizeof(tweakerGlareAnchorBytes));
			bool loop = restoreTweakerSite(tweakerGlareLoopAddress, tweakerGlareLoopBytes, sizeof(tweakerGlareLoopBytes));
			bool colour = restoreTweakerSite(glareColourAddress, glareColourBytes, sizeof(glareColourBytes));
			bool size = restoreTweakerSite(tweakerGlareSizeAddress, tweakerGlareSizeBytes, sizeof(tweakerGlareSizeBytes));

			if (colour)
			{
				MemUtils::rerouteFunction(glareColourAddress, PtrToUlong(glareColourFunction), sizeof(glareColourBytes), VAR_NAME(glareColourFunction));
			}

			if (size)
			{
				MemUtils::rerouteFunction(glareSizeAddress, PtrToUlong(glareSizeFunction), sizeof(glareSizeBytes), VAR_NAME(glareSizeFunction));
			}

			if (anchor && glarePositionsPatched)
			{
				MemUtils::rerouteFunction(glareAnchorAddress, PtrToUlong(glareAnchorFunction), sizeof(glareAnchorBytes), VAR_NAME(glareAnchorFunction));
			}

			OutputGP4PPDebugString("Rear Light - GP4 Tweaker AmbientPos : " +
				string(anchor || loop || colour || size ? "Overridden by GP4++'s rear light glare" : "Not patched by GP4 Tweaker"));
		}
	}
}