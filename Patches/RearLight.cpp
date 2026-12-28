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
#include "../Utils/GP4Session.h"
#include "../GP4MemLib/GP4MemLib.h"
#include<algorithm>
#include<vector>

using namespace GP4MemLib;
using namespace GP4PP;
using namespace std;
using namespace chrono;

namespace RearLight
{
	// The [RearLight] set, and the [RearLight.<Name>] ones: reserved before they are read and never grown after, so the cars'
	// pointers to them stay valid
	LightSetSettings mainSet;
	vector<LightSetSettings> namedSets;
	const size_t MAX_NAMED_SETS = 4;
	const string NAMED_SET_PREFIX = "rearlight.";	// section names come lowercase from IniLib

	//Target Addresses
	DWORD rearLightFunctionAddress = 0x005108f4;
	DWORD updateCarRainLightAddress = 0x0040b5f1;	// UpdateCarRainLight?(ESI = CarDynamicData), one car per tick from UpdateRoundRobinCar?
	const BYTE updateCarRainLightBytes[] = { 0x53, 0x8b, 0x86, 0x40, 0x02, 0x00, 0x00 };	// push ebx; mov eax, [esi+0x240]
	DWORD rearLightObjectDrawnAddress = 0x00487aaf;	// SetupPartForDraw?: SetObjectDrawn?(LOD mesh, lamp on, rearLightObjectIndex_0x49a8)
	const BYTE rearLightObjectDrawnBytes[] = { 0x8b, 0x8d, 0xa8, 0x49, 0x00, 0x00, 0x51 };	// mov ecx, [ebp+0x49a8]; push ecx
	DWORD lampNamePushAddress = 0x004866a1;			// CGP4Car::CGP4Car: push "rear_light_on" for GetObjectIndexByName (rearLightObjectIndex_0x49a8)
	const BYTE lampNamePushBytes[] = { 0x68, 0x34, 0x4e, 0x64, 0x00 };	// push 0x00644e34
	DWORD lampMaterialAddress = 0x00486889;			// CGP4Car::CGP4Car, per body LOD after the lamp material: mov eax, [ebp+0x49a8]; cmp eax, -1
	const BYTE lampMaterialBytes[] = { 0x8b, 0x85, 0xa8, 0x49, 0x00, 0x00, 0x83, 0xf8, 0xff };	// ESI = the LOD mesh, EDI = its lamp material slot
	DWORD glareFlushCall = 0x0048d584;				// DrawCarRearLightGlows: call FlushQueuedStates before the glare draw
	DWORD glareLightingRestoreCall = 0x0048d5ab;	// DrawCarRearLightGlows: QueueRenderState(D3DRS_LIGHTING, old value) after the draw
	DWORD glareColourAddress = 0x0048cf03;			// DrawCarRearLightGlows: fld [esp+0x1c]; mov edi, eax; shl edi, 24; or edi, 0xffffff (vertex colour)
	const BYTE glareColourBytes[] = { 0xd9, 0x44, 0x24, 0x1c, 0x8b, 0xf8, 0xc1, 0xe7, 0x18, 0x81, 0xcf, 0xff, 0xff, 0xff, 0x00 };
	DWORD glareSizeAddress = 0x0048cf5d;			// DrawCarRearLightGlows: fadd [0.2]; fstp [esp+0x18] (quad half-size w + 0.2)
	const BYTE glareSizeBytes[] = { 0xd8, 0x05, 0xdc, 0x04, 0x5f, 0x00, 0xd9, 0x5c, 0x24, 0x18 };
	DWORD glareDrawCall = 0x0049b998;				// RenderView?: call DrawCarRearLightGlows(device, -1, 0)
	DWORD glareReflectionDrawCall = 0x00499d7f;		// DrawWetReflections?: call DrawCarRearLightGlows(device, -1, 1)
	DWORD glareFacingAddress = 0x0048cd3a;			// DrawCarRearLightGlows: fcomp [0.0], the car's facing (ST0, also at [esp+0x1c]) against 0
	const BYTE glareFacingBytes[] = { 0xd8, 0x1d, 0x20, 0x04, 0x5f, 0x00 };
	DWORD glareAnchorAddress = 0x0048ce07;			// DrawCarRearLightGlows: the anchor (0, -0.1, -2.27) to [esp+0x38..0x40], test al, al in between
	const BYTE glareAnchorBytes[] = { 0xc7, 0x44, 0x24, 0x38, 0x00, 0x00, 0x00, 0x00, 0x84, 0xc0, 0xc7, 0x44, 0x24, 0x3c, 0xcd, 0xcc, 0xcc, 0xbd,
		0xc7, 0x44, 0x24, 0x40, 0xae, 0x47, 0x11, 0xc0 };

	//Jump Back Addresses
	DWORD rearLightFunctionJumpBackAddress = 0x005108f9;
	DWORD glareColourJumpBack = 0x0048cf12;
	DWORD glareSizeJumpBack = 0x0048cf67;
	DWORD glareAnchorJumpBack = 0x0048ce21;
	DWORD glareFacingJumpBack = 0x0048cd40;
	DWORD rearLightObjectDrawnJumpBack = 0x00487ab6;
	DWORD rearLightObjectDrawnSkip = 0x00487ac0;	// past the call: the brake glows
	DWORD lampMaterialJumpBack = 0x00486892;		// GP4's jz past its own lamp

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
	const int32_t ONE_FOOT_PER_SECOND = 0x400000;	// CarDynamicData speed units

	// ERS charging, from GP4's own driving (measured over 3 laps, 3 AI cars: on about a third of the lap, in 7..9 periods of about 3 s)
	const int32_t ERS_MIN_SPEED = static_cast<int32_t>(80 / 1.09728 * ONE_FOOT_PER_SECOND);	// 80 km/h
	const uint16_t FULL_THROTTLE = 0x4000;
	const uint16_t ERS_PARTIAL_THROTTLE = 0x3000;	// below 75% throttle
	const int16_t ERS_FLAT_SPEED_DELTA = 2;			// full throttle in top gear, speed no longer rising: end of a straight
	const uint8_t RAIN_LIGHT_ON_WATER = 0x30;	// GP4's rain light threshold on wheel 0's water (UpdateCarRainLight?)
	const uint8_t RAIN_LIGHT_OFF_WATER = 0x24;	// one wetting step lower, so the light does not flicker around the threshold

	//Data Variables
	unsigned int rearLightOn = 0;

	DWORD carDynDataAddress = 0;

	//static Random Number Generator for random time offsets
	std::mt19937 Blinker::rng(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));

	// [set][car]: set 0 is [RearLight], then the named sets in order. Sized with GP4's car count; each light points at its set
	vector<vector<RearLight>> lights(1);
	const size_t MAIN_SET = 0;

	DWORD glareSavedFog = 0;

	// Glare: the colour mode, GP4's size offset
	const DWORD D3DTOP_SELECTARG2 = 3;
	const DWORD D3DTOP_MODULATE = 4;
	const float GP4_GLARE_SIZE_OFFSET = 0.2f;	// GP4's quad half-size w + 0.2

	// The lamp: GP4 draws rear_light_on with an emissive material, so both car shaders use its object's glow value,
	// TEXTUREFACTOR grey = (1 - value) * 255. GP4 writes that value for the brake glows only, so the lamp is always at full
	const DWORD CAR_REAR_LIGHT_OBJECT = 0x49a8;	// rearLightObjectIndex_0x49a8, looked up in LOD 0 and used by GP4 for every LOD
	const DWORD CAR_GP4_LIGHTS_FIRST = 0x49ac;	// GP4's other light and cockpit objects' indices (LOD 0's): the 4 brake glows,
	const DWORD CAR_GP4_LIGHTS_LAST = 0x49c8;	// z_cockpit_insert, the visor and the mirrors
	const DWORD CAR_REAR_LIGHT_ON = 0x49d0;		// rearLightOn_0x49d0, byte: DrawCarRearLightGlows draws the car's glare when set

	// Glare positions: GP4 draws one glare per car at a fixed point. More are drawn by calling its glare draw once per position,
	// with the cars that have fewer positions switched off for that pass
	const int MAX_GLARE_POSITIONS = 32;
	const float GP4_GLARE_ANCHOR[3] = { 0.0f, -0.1f, -2.27f };	// car space, metres
	const float MAX_GLARE_OFFSET = 100.0f;		// sanity limit on the lamp's centre, metres
	const string REAR_LIGHT_SECTION = "RearLight";

	size_t currentSet = MAIN_SET;				// the set drawn by the current call of GP4's glare draw (lights' index)
	size_t glarePass = 0;						// the position drawn by the current call of GP4's glare draw
	float currentGlareSize = 1.0f;				// the glare being built: its GlareSize<n>, else its car's GlareSize, else the set's
	BYTE glareFadeOff = 0;						// the set being drawn has GlareFade off (a byte for the facing hook, which can't call C++)
	const float GLARE_ZERO = 0.0f;

	bool lampCentre(unsigned int car, RearLight& light, float* centre);

	// The settings of the set being drawn
	const LightSetSettings& passSet()
	{
		return currentSet == MAIN_SET ? mainSet : namedSets[currentSet - MAIN_SET - 1];
	}

	// The glare's vertex colour: GP4's alpha times the intensity of the car's state, its set's colour or GP4's white
	DWORD __cdecl glareVertexColour(DWORD car, DWORD alpha)
	{
		vector<RearLight>& setLights = lights[currentSet];
		const LightSetSettings& lightSet = passSet();
		float intensity = (car < setLights.size()) ? lightSet.intensity[setLights[car].getShownState()] : 1.0f;
		DWORD a = static_cast<DWORD>((std::min)(255.0f, alpha * intensity));
		DWORD rgb = lightSet.glareColourSet ? (lightSet.glareColour.getColour() & 0xffffff) : 0xffffff;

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

	// GP4's facing (view direction . car's forward axis: 1 from behind, 0 side-on, negative from the front) hides the glare at 0
	// or less and fades its alpha with it. With GlareFade off it is 1: full strength from every direction (the distance fade stays).
	// ST0 = the facing, the FPU's only value, so no C++ call here
	__declspec(naked) void glareFacingFunction()
	{
		__asm cmp glareFadeOff, 0
		__asm je keep
		__asm fstp st(0)
		__asm fld1
		__asm fst dword ptr [esp + 0x1c]	// GP4's facing, also used for the alpha and the quad's spin
	keep:
		__asm fcomp GLARE_ZERO				// GP4's compare, redone
		__asm jmp glareFacingJumpBack
	}

	// A car's glares in the set being drawn: one on its lamp when auto positioned and the lamp is found, else its positions,
	// else for the main set GP4's single glare (a named set never uses GP4's point)
	size_t carGlareCount(unsigned int car)
	{
		GlarePoint centre;
		vector<RearLight>& setLights = lights[currentSet];
		size_t minimum = currentSet == MAIN_SET ? 1 : 0;

		if (car >= setLights.size())
		{
			return minimum;
		}

		if (setLights[car].isGlareAuto() && lampCentre(car, setLights[car], centre.xyz))
		{
			return 1;
		}

		return (std::max)(minimum, setLights[car].getGlarePoints().size());
	}

	// The glare's point for this pass, in car space: GP4 then moves it with the car (and mirrors it for the reflections).
	// Also its size, for the size hook further on in the same car's glare
	void __cdecl glareAnchor(DWORD car, float* anchor)
	{
		currentGlareSize = passSet().glareSize;

		vector<RearLight>& setLights = lights[currentSet];

		if (car < setLights.size())
		{
			const vector<GlarePoint>& points = setLights[car].getGlarePoints();

			currentGlareSize = setLights[car].getGlareSize();

			if (setLights[car].isGlareAuto() && glarePass == 0 && lampCentre(car, setLights[car], anchor))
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

	// GP4's glare draw, once per set and glare position. GP4 draws a car's glare when its rear light flag is set, so for each pass
	// the flag is the set's light (GP4's own for the main set), cleared for a car with fewer glares than the pass; GP4's flags
	// are restored after the last pass
	void __cdecl drawRearLightGlowsFunc(BYTE* device, int skipCar, char reflected)
	{
		size_t numCars = lights[MAIN_SET].size();
		vector<size_t> glareCounts(numCars);

		savedRearLightOn.assign(numCars, 0);

		for (unsigned int car = 0; car < numCars; car++)
		{
			BYTE* carObject = MemUtils::addressToValue<BYTE*>(ARR_CARS + car * sizeof(DWORD));

			if (carObject != NULL)
			{
				savedRearLightOn[car] = MemUtils::field<BYTE>(carObject, CAR_REAR_LIGHT_ON);
			}
		}

		for (currentSet = MAIN_SET; currentSet < lights.size(); currentSet++)
		{
			for (unsigned int car = 0; car < numCars; car++)
			{
				glareCounts[car] = carGlareCount(car);
			}

			glareFadeOff = passSet().glareFade ? 0 : 1;

			for (glarePass = 0; glarePass < passSet().maxGlares; glarePass++)
			{
				for (unsigned int car = 0; car < numCars; car++)
				{
					BYTE* carObject = MemUtils::addressToValue<BYTE*>(ARR_CARS + car * sizeof(DWORD));

					if (carObject != NULL)
					{
						bool on = currentSet == MAIN_SET ? savedRearLightOn[car] != 0 : (car < lights[currentSet].size() && lights[currentSet][car].isLit());

						MemUtils::field<BYTE>(carObject, CAR_REAR_LIGHT_ON) = (on && glarePass < glareCounts[car]) ? 1 : 0;
					}
				}

				DrawCarRearLightGlowsFunc(device, skipCar, reflected);
			}
		}

		for (unsigned int car = 0; car < numCars; car++)
		{
			BYTE* carObject = MemUtils::addressToValue<BYTE*>(ARR_CARS + car * sizeof(DWORD));

			if (carObject != NULL)
			{
				MemUtils::field<BYTE>(carObject, CAR_REAR_LIGHT_ON) = savedRearLightOn[car];
			}
		}

		currentSet = MAIN_SET;
		glarePass = 0;
		glareFadeOff = mainSet.glareFade ? 0 : 1;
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

	// Each car's glares, first match wins: its own auto, its own positions, the global auto, the global positions, GP4's point
	// (the main set only). Sizes the set's lights and gives every car its set: harmless when nothing is hooked, as only the hooks read them
	void resolveGlarePositions(LightSetSettings& lightSet, vector<RearLight>& setLights, int numCars)
	{
		setLights.resize(numCars > 0 ? numCars : 0);
		lightSet.maxGlares = lightSet.named ? 0 : 1;

		// A named set's per-car lines carry its name: "Rear Light - mirror RearLight3"
		string setLabel = lightSet.named ? lightSet.name.substr(string("Rear Light ").size()) + " " : "";

		const GlarePositions& setPositions = lightSet.glarePositions;
		bool globalSet = setPositions.autoPosition || !setPositions.points.empty();
		bool anyCarSet = false;

		for (int car = 0; car < numCars; car++)
		{
			string section = REAR_LIGHT_SECTION + to_string(car + 1);
			GlarePositions positions;

			if (lightSet.carIniLoaded && lightSet.carIni.hasSection(section))
			{
				positions = readGlarePositions(lightSet.carIni, section, setLabel + section, true);
			}

			bool carSet = positions.autoSet || !positions.points.empty() || positions.size > 0.0f;

			setLights[car].setSettings(lightSet);

			// The points carry the GlareSize<n> of their own section; the car's GlareSize, else the set's, sizes the rest
			setLights[car].setGlarePositions(positions.autoSet ? positions.autoPosition : (positions.points.empty() && setPositions.autoPosition),
				!positions.points.empty() ? positions.points : setPositions.points,
				positions.size > 0.0f ? positions.size : lightSet.glareSize);
			lightSet.maxGlares = (std::max)(lightSet.maxGlares, (std::max)(static_cast<size_t>(setLights[car].isGlareAuto() ? 1 : 0),
				setLights[car].getGlarePoints().size()));
			anyCarSet = anyCarSet || carSet;

			if (carSet)
			{
				OutputGP4PPDebugString("Rear Light - " + setLabel + section + " : " + describeGlarePositions(positions));
			}
		}

		lightSet.glareLayoutSet = globalSet || anyCarSet;
	}

	// Glare fog fix: GP4 draws the glare with whatever fog state the previous draw left (on or off from frame to frame, so spray
	// greys it at random). It is a light, drawn among effects GP4 draws without fog, so it is drawn without fog here, reflections included
	void __fastcall glareFlushFunc(BYTE* device, void* /*edx*/)
	{
		DeviceGetRenderStateFunc(device, D3DRS_FOGENABLE, &glareSavedFog);
		DeviceQueueRenderStateFunc(device, D3DRS_FOGENABLE, FALSE);

		if (passSet().glareColourSet)
		{
			DeviceQueueTextureStageStateFunc(device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG2);	// colour from the vertices, shape from the texture's alpha
		}

		DeviceFlushQueuedStatesFunc(device);
	}

	// After the glare draw: GP4's own restore, then the fog state as it was, so what follows draws as in GP4
	int __fastcall glareLightingRestoreFunc(BYTE* device, void* /*edx*/, DWORD state, DWORD value)
	{
		DeviceQueueRenderStateFunc(device, state, value);

		if (passSet().glareColourSet)
		{
			DeviceQueueTextureStageStateFunc(device, 0, D3DTSS_COLOROP, D3DTOP_MODULATE);	// GP4's own, as it set it
		}

		return DeviceQueueRenderStateFunc(device, D3DRS_FOGENABLE, glareSavedFog);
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

	void __cdecl hideSetLampsAtDraw(BYTE* carObject, BYTE* mesh, int lod);

	// Missing rear light fix: GP4 shows / hides the car's rear_light_on without checking it was found, and an index of -1
	// shows / hides every object of the body LOD with the light. A car without the object keeps its body. EBP = the car,
	// EAX = the lamp on, EDI = the body mesh container, EBX = the LOD; GP4 Tweaker's RearLightBrake handler also comes back here.
	// Named sets' lamps that are off are hidden first, on every car
	__declspec(naked) void rearLightObjectDrawnFunction()
	{
		__asm pushad
		__asm push ebx
		__asm push dword ptr [edi + ebx * 4 + 4]
		__asm push ebp
		__asm call hideSetLampsAtDraw
		__asm add esp, 12
		__asm popad
		__asm mov ecx, [ebp + 0x49a8]
		__asm cmp ecx, -1
		__asm je skip
		__asm push ecx
		__asm jmp rearLightObjectDrawnJumpBack
	skip:
		__asm jmp rearLightObjectDrawnSkip
	}

	// ERS charging condition, from GP4's own driving: above 80 km/h and braking, below 75% throttle, slowing, or flat out in top gear
	// with the speed no longer rising (end of a straight). RearLight smooths it on the race clock
	bool isChargingConditionERS(CarDynamicData* carDynData)
	{
		return static_cast<int32_t>(carDynData->speed.speedInt) > ERS_MIN_SPEED &&
			(carDynData->brake > 0 || carDynData->throttle < ERS_PARTIAL_THROTTLE || carDynData->speedDelta < 0 ||
				(carDynData->throttle >= FULL_THROTTLE && carDynData->gear == carDynData->numGears && carDynData->speedDelta <= ERS_FLAT_SPEED_DELTA));
	}

	// A car's body LOD meshes, NULL when its pointers do not check out
	BYTE* carBodyMeshes(unsigned int car, BYTE*& carObject)
	{
		carObject = MemUtils::addressToValue<BYTE*>(ARR_CARS + car * sizeof(DWORD));

		return carObject != NULL ? MemUtils::field<BYTE*>(carObject, CAR_BODY_MESHES) : NULL;
	}

	BYTE* bodyLod(BYTE* meshes, int lod)
	{
		return MemUtils::field<BYTE*>(meshes, MESH_CONTAINER_LODS + lod * sizeof(DWORD));
	}

	// One of GP4's own light or cockpit objects (the brake glows, z_cockpit_insert, the visor, the mirrors), from its LOD 0 index:
	// GP4 shows / hides them itself, the brake glows after GP4++'s draw-time hide, so they can't be a named set's lamp
	bool isGP4Light(BYTE* carObject, int lod0Index)
	{
		for (DWORD offset = CAR_GP4_LIGHTS_FIRST; lod0Index != -1 && offset <= CAR_GP4_LIGHTS_LAST; offset += sizeof(int))
		{
			if (MemUtils::field<int>(carObject, offset) == lod0Index)
			{
				return true;
			}
		}

		return false;
	}

	// An object's index in each body LOD, found again when the car object changes (cars are rebuilt each session).
	// True when they were just found
	bool updateObjectIndices(BYTE* carObject, BYTE* meshes, const char* name, ObjectIndices& indices)
	{
		if (indices.carObject == carObject)
		{
			return false;
		}

		indices.carObject = carObject;

		for (int lod = 0; lod < REAR_LIGHT_LODS; lod++)
		{
			BYTE* mesh = bodyLod(meshes, lod);

			indices.lod[lod] = mesh != NULL ? static_cast<int>(GetObjectIndexByNameFunc(mesh, name)) : -1;
		}

		return true;
	}

	// An object's record in a mesh, NULL when out of range or without its data
	BYTE* objectRecord(BYTE* mesh, int objectIndex)
	{
		if (MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) == NULL || (DWORD)objectIndex >= MemUtils::field<DWORD>(mesh, MESH_NUM_OBJECTS))
		{
			return NULL;
		}

		BYTE* record = MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) + objectIndex * MESH_OBJECT_SIZE;

		return MemUtils::field<BYTE*>(record, MESH_OBJECT_DATA) != NULL ? record : NULL;
	}

	// A lamp-material object's brightness: both car shaders draw it at full brightness less (1 - intensity)
	void setObjectIntensity(BYTE* record, float intensity)
	{
		CGP4MeshShaderData* shaderData = MemUtils::field<CGP4MeshShaderData*>(MemUtils::field<BYTE*>(record, MESH_OBJECT_DATA), OBJECT_DATA_SHADER_DATA);

		if (shaderData == NULL)
		{
			return;
		}

		float invGlow = 1.0f - (std::min)(1.0f, intensity);
		CGP4MeshShaderData& object = shaderData[MemUtils::field<int>(record, MESH_OBJECT_INDEX)];

		// Each car shader reads only its own value
		memcpy(&object.params[CAR_PARAM_ADVANCED_INV_GLOW], &invGlow, sizeof(float));
		memcpy(&object.params[CAR_PARAM_INV_GLOW], &invGlow, sizeof(float));
	}

	// The car's body meshes and its lamp's object index (LOD 0's), false when the car's pointers do not check out
	bool carRearLightObject(unsigned int car, BYTE*& meshes, int& objectIndex)
	{
		BYTE* carObject = MemUtils::addressToValue<BYTE*>(ARR_CARS + car * sizeof(DWORD));

		meshes = carObject != NULL ? MemUtils::field<BYTE*>(carObject, CAR_BODY_MESHES) : NULL;
		objectIndex = carObject != NULL ? MemUtils::field<int>(carObject, CAR_REAR_LIGHT_OBJECT) : -1;

		return meshes != NULL && objectIndex >= 0;
	}

	// The lamp's object record in a LOD's mesh, NULL when that mesh has no lamp object (LampObject) at the index
	BYTE* rearLightRecord(BYTE* meshes, int lod, int objectIndex)
	{
		BYTE* mesh = bodyLod(meshes, lod);
		BYTE* record = mesh != NULL ? objectRecord(mesh, objectIndex) : NULL;

		if (record == NULL)
		{
			return NULL;
		}

		// GP4 uses LOD 0's index on every LOD: only the lamp itself, should a LOD have its objects in another order
		const char* name = meshObjectName(mesh, objectIndex);

		return name != NULL && _stricmp(name, mainSet.lampObject.c_str()) == 0 ? record : NULL;
	}

	// An object's centre in car space (its bounds centre, already in the frame the body is drawn in), false when not found
	bool objectCentre(BYTE* record, float* centre)
	{
		BYTE* bounds = record != NULL ? MemUtils::field<BYTE*>(MemUtils::field<BYTE*>(record, MESH_OBJECT_DATA), OBJECT_DATA_BOUNDS) : NULL;

		if (bounds == NULL)
		{
			return false;
		}

		memcpy(centre, bounds + MemUtils::field<int>(record, MESH_OBJECT_INDEX) * OBJECT_BOUNDS_SIZE + OBJECT_BOUNDS_CENTRE, sizeof(GlarePoint::xyz));

		return std::all_of(centre, centre + 3, [](float value) { return fabsf(value) < MAX_GLARE_OFFSET; });
	}

	// The centre of a light's lamp in LOD 0, false when not found: the main set's is GP4's lamp, a named set's its own lamp
	// (once found for this car, so not GP4's own lights)
	bool lampCentre(unsigned int car, RearLight& light, float* centre)
	{
		BYTE* meshes;
		int objectIndex;

		if (!light.getSettings().named)
		{
			return objectCentre(carRearLightObject(car, meshes, objectIndex) ? rearLightRecord(meshes, 0, objectIndex) : NULL, centre);
		}

		BYTE* carObject;
		const ObjectIndices& lamp = light.getLampObjects();

		meshes = carBodyMeshes(car, carObject);

		if (meshes == NULL || lamp.carObject != carObject || lamp.lod[0] == -1 || bodyLod(meshes, 0) == NULL)
		{
			return false;
		}

		return objectCentre(objectRecord(bodyLod(meshes, 0), lamp.lod[0]), centre);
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

		for (int lod = 0; lod < REAR_LIGHT_LODS; lod++)
		{
			BYTE* record = rearLightRecord(meshes, lod, objectIndex);

			if (record != NULL)
			{
				setObjectIntensity(record, intensity);
			}
		}
	}

	// Another object is the lamp: GP4's rear_light_on keeps the car's own material and drawn state, so it would always show lit.
	// It is hidden on each LOD the lamp is drawn on; its indices are found once per car per session (cars are rebuilt each
	// session), when a car without the lamp object is also logged
	void hideGP4Lamp(unsigned int car, ObjectIndices& gp4Lamp)
	{
		BYTE* carObject;
		BYTE* meshes = carBodyMeshes(car, carObject);

		if (meshes == NULL)
		{
			return;
		}

		if (updateObjectIndices(carObject, meshes, GP4_REAR_LIGHT_OBJECT, gp4Lamp) && MemUtils::field<int>(carObject, CAR_REAR_LIGHT_OBJECT) == -1)
		{
			OutputGP4PPDebugString("Rear Light - car " + to_string(car + 1) + " : lamp object '" + mainSet.lampObject + "' not found, glare only");
		}

		for (int lod = 0; lod < REAR_LIGHT_LODS; lod++)
		{
			BYTE* mesh = bodyLod(meshes, lod);

			if (mesh != NULL && gp4Lamp.lod[lod] != -1)
			{
				SetObjectVisibleFunc(mesh, FALSE, gp4Lamp.lod[lod]);
			}
		}
	}

	// Slow: below SlowSpeed on track. Not in the pit lane or the qualifying garage, nor in a race from the start sound until the
	// cars are under way, 1.5 s after the lights go out
	bool isSlowCondition(CarDynamicData* carDynData, const LightSetSettings& lightSet)
	{
		if (carDynData->pitFlags.inPitLane || carDynData->flags_0x07B.inQualifyingGarage || GP4PP::inRaceStart(GP4PP::START_STEP_LIGHTS_OUT))
		{
			return false;
		}

		int32_t speed = static_cast<int32_t>(carDynData->speed.speedInt);	// negative when reversing

		return speed > -lightSet.slowSpeed && speed < lightSet.slowSpeed;
	}

	// Grid neutral: in a race, from the car's engine start (GP4 starts each car's at its own time after the start sound) until it
	// engages first gear. GP4 keeps AI cars in gear all along, so they engage it as the first red light comes on; human cars when
	// they do, at the latest when the lights go out. Not from the pit lane
	bool isGridNeutral(CarDynamicData* carDynData)
	{
		if (!GP4PP::inRaceStart(GP4PP::START_STEP_ALL_LIGHTS) || !carDynData->flags_0x07B.engineRunning || carDynData->pitFlags.inPitLane)
		{
			return false;
		}

		return carDynData->flags_0x0E5.CC ? GP4PP::startLightsLit() == 0 : static_cast<int8_t>(carDynData->currentGear) == 0;
	}

	// A light's state from its own set's settings, highest first; true when it is lit
	bool updateLight(RearLight& light, CarDynamicData* carDynData, bool wet)
	{
		const LightSetSettings& lightSet = light.getSettings();

		// Before the priority chain, so the ERS timing keeps running while a higher state shows
		bool chargingERS = lightSet.chargeERS && light.updateChargingERS(isChargingConditionERS(carDynData), GP4PP::raceClockMs());

		if (lightSet.slow && isSlowCondition(carDynData, lightSet))
		{
			light.setState(SLOW);
		}
		else if (lightSet.gridNeutral && isGridNeutral(carDynData))
		{
			light.setState(GRID_NEUTRAL);
		}
		else if (lightSet.brake && (carDynData->brake > lightSet.minBrakeValue))
		{
			light.setState(BRAKE);
		}
		else if (lightSet.pitLimiter && PitLimiter::isActive(carDynData))
		{
			light.setState(PIT_LIMITER);
		}
		else if (chargingERS)
		{
			light.setState(CHARGE_ERS);
		}
		else if (lightSet.wetWeather && wet)
		{
			light.setState(WET);
		}
		else
		{
			light.setState(OFF);
		}

		return light.update();
	}

	// A named set's lamp: shown with its light on each body LOD that has it, at its state's intensity (GP4 never sets these
	// objects' glow, so it is written whenever they show). It goes with the body, not with GP4's rear-part damage
	void showSetLamp(unsigned int car, RearLight& light, bool on)
	{
		const LightSetSettings& lightSet = light.getSettings();
		BYTE* carObject = NULL;
		BYTE* meshes = lightSet.lampUsed ? carBodyMeshes(car, carObject) : NULL;

		if (meshes == NULL)
		{
			return;
		}

		ObjectIndices& lamp = light.getLampObjects();

		if (updateObjectIndices(carObject, meshes, lightSet.lampObject.c_str(), lamp))
		{
			if (isGP4Light(carObject, lamp.lod[0]))
			{
				std::fill(std::begin(lamp.lod), std::end(lamp.lod), -1);
				OutputGP4PPDebugString(lightSet.name + " - car " + to_string(car + 1) + " : lamp object '" + lightSet.lampObject + "' is one of GP4's own lights, glare only");
			}
			else if (std::all_of(std::begin(lamp.lod), std::end(lamp.lod), [](int index) { return index == -1; }))
			{
				OutputGP4PPDebugString(lightSet.name + " - car " + to_string(car + 1) + " : lamp object '" + lightSet.lampObject + "' not found, glare only");
			}
		}

		for (int lod = 0; lod < REAR_LIGHT_LODS; lod++)
		{
			BYTE* mesh = bodyLod(meshes, lod);
			BYTE* record = (mesh != NULL && lamp.lod[lod] != -1) ? objectRecord(mesh, lamp.lod[lod]) : NULL;

			if (record == NULL)
			{
				continue;
			}

			SetObjectVisibleFunc(mesh, on, lamp.lod[lod]);

			if (on)
			{
				setObjectIntensity(record, lightSet.intensity[light.getShownState()]);
			}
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
		vector<RearLight>& mainLights = lights[MAIN_SET];

		if (car >= mainLights.size() || carDynData->flags_0x07A.parkedInGarage)
		{
			return wet ? 1 : 0;
		}

		RearLight& light = mainLights[car];
		const LightSetSettings& lightSet = light.getSettings();
		bool on = updateLight(light, carDynData, wet);

		if (!lightSet.lampIsGP4s())
		{
			hideGP4Lamp(car, light.getLampObjects());
		}

		// Off, GP4 does not draw the lamp
		if (on && lightSet.intensityDiffersFromGP4())
		{
			setLampIntensity(car, lightSet.intensity[light.getShownState()]);
		}

		// Named sets: their own state and lamp for the same car
		for (size_t set = MAIN_SET + 1; set < lights.size(); set++)
		{
			if (car < lights[set].size())
			{
				bool setOn = updateLight(lights[set][car], carDynData, wet);

				// For its glare passes, and for its lamp: shown here, when off hidden again as the body is drawn (hideSetLampsAtDraw)
				lights[set][car].setLit(setOn);
				showSetLamp(car, lights[set][car], setOn);
			}
		}

		return on;	// the main set's: GP4's rearLightOn_0x49d0, its lamp and glare
	}

	// Named sets' lamps that are off, hidden again as the car's body LOD is drawn: GP4's Draw? shows the car parts' objects
	// (wings, fins, sidepods, ...) after the race update, so a part used as a lamp would always show. Hiding only, so a lamp
	// on a part still goes with its part
	void __cdecl hideSetLampsAtDraw(BYTE* carObject, BYTE* mesh, int lod)
	{
		if (mesh == NULL || lod < 0 || lod >= REAR_LIGHT_LODS)
		{
			return;
		}

		for (size_t set = MAIN_SET + 1; set < lights.size(); set++)
		{
			for (RearLight& light : lights[set])
			{
				const ObjectIndices& lamp = light.getLampObjects();

				if (lamp.carObject == carObject)
				{
					if (!light.isLit() && lamp.lod[lod] != -1)
					{
						SetObjectVisibleFunc(mesh, FALSE, lamp.lod[lod]);
					}

					break;
				}
			}
		}
	}

	// Named sets' lamps get the lamp material GP4 has just made for this body LOD: unlit, so they stay bright at night and take
	// the intensity. Each set's object is looked up in this LOD; GP4's own lights are left alone (checked on LOD 0, as GP4 keeps them)
	void __cdecl assignSetLampMaterial(BYTE* carObject, BYTE* mesh, int slot)
	{
		BYTE* meshes = MemUtils::field<BYTE*>(carObject, CAR_BODY_MESHES);
		BYTE* lod0 = meshes != NULL ? bodyLod(meshes, 0) : NULL;

		for (const LightSetSettings& lightSet : namedSets)
		{
			int index = lightSet.lampUsed ? static_cast<int>(GetObjectIndexByNameFunc(mesh, lightSet.lampObject.c_str())) : -1;
			int lod0Index = (index != -1 && lod0 != NULL) ? static_cast<int>(GetObjectIndexByNameFunc(lod0, lightSet.lampObject.c_str())) : -1;

			if (index != -1 && !isGP4Light(carObject, lod0Index))
			{
				SetObjectMaterialSlotFunc(mesh, index, slot);
			}
		}
	}

	// ESI = the body LOD mesh, EDI = its lamp material slot, EBP = the car; GP4's mov / cmp redone, its jz is the jump back
	__declspec(naked) void lampMaterialFunction()
	{
		__asm pushad
		__asm push edi
		__asm push esi
		__asm push ebp
		__asm call assignSetLampMaterial
		__asm add esp, 12
		__asm popad
		__asm mov eax, [ebp + 0x49a8]
		__asm cmp eax, -1
		__asm jmp lampMaterialJumpBack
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

	// A light set's settings from its section, logged as "<logName> - <key>"; its per-car file relative to basePath
	void readLightSetSettings(IniFile& ini, const string& section, const string& logName, const string& basePath, LightSetSettings& lightSet)
	{
		//Utility string builder
		std::ostringstream messageBuilder;
		string logPrefix = logName + " - ";

		// Running light: always on at a lower intensity, the states raise it
		try
		{
			lightSet.runningLight = ini[section]["RunningLight"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString(logPrefix + "Running Light : " + string(lightSet.runningLight ? "Enabled" : "Disabled"));

		//Wet weather rear light
		try
		{
			lightSet.wetWeather = ini[section]["WetWeather"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString(logPrefix + "Wet Weather : " + string(lightSet.wetWeather ? "Enabled" : "Disabled"));

		if (lightSet.wetWeather)
		{
			//Wet weather rear light blinking
			try
			{
				lightSet.wetWeatherBlinking = ini[section]["WetWeatherBlinking"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString(logPrefix + "Wet Weather Blinking : " + string(lightSet.wetWeatherBlinking ? "Enabled" : "Disabled"));

			if (lightSet.wetWeatherBlinking)
			{
				try
				{
					lightSet.wetWeatherPeriodMs = ini[section]["WetWeatherPeriod"].getAs<int>();
				}
				catch (exception ex) {}

				OutputGP4PPDebugString(logPrefix + "Wet Weather Period : " + to_string(lightSet.wetWeatherPeriodMs) + " ms");
			}
		}

		//Brake rear light
		try
		{
			lightSet.brake = ini[section]["Brake"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString(logPrefix + "Brake : " + string(lightSet.brake ? "Enabled" : "Disabled"));

		if (lightSet.brake)
		{
			try
			{
				lightSet.brakeThreshold = ini[section]["BrakeThreshold"].getAs<short>();
			}
			catch (exception ex) {}

			messageBuilder.str(string());

			messageBuilder << logPrefix << "Brake Threshold : " << lightSet.brakeThreshold << " %";

			if (lightSet.brakeThreshold > 100)
			{
				messageBuilder << " (Clamped to 100 %)";
				lightSet.brakeThreshold = 100;
			}
			else if (lightSet.brakeThreshold < 0)
			{
				messageBuilder << " (Clamped to 0 %)";
				lightSet.brakeThreshold = 0;
			}

			lightSet.minBrakeValue = static_cast<unsigned short>((lightSet.brakeThreshold / 100.0f) * maxBrakeValue);

			OutputGP4PPDebugString(messageBuilder.str());
		}

		// Pit Limiter rear light
		try
		{
			lightSet.pitLimiter = ini[section]["PitLimiter"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString(logPrefix + "Pit Limiter : " + string(lightSet.pitLimiter ? "Enabled" : "Disabled"));

		if (lightSet.pitLimiter)
		{
			//Pit Limiter rear light blinking
			try
			{
				lightSet.pitLimiterBlinking = ini[section]["PitLimiterBlinking"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString(logPrefix + "Pit Limiter Blinking : " + string(lightSet.pitLimiterBlinking ? "Enabled" : "Disabled"));

			if (lightSet.pitLimiterBlinking)
			{
				try
				{
					lightSet.pitLimiterPeriodMs = ini[section]["PitLimiterPeriod"].getAs<int>();
				}
				catch (exception ex) {}

				OutputGP4PPDebugString(logPrefix + "Pit Limiter Period : " + to_string(lightSet.pitLimiterPeriodMs) + " ms");
			}
		}

		// Charge ERS rear light
		try 
		{
			lightSet.chargeERS = ini[section]["ChargeERS"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString(logPrefix + "Charge ERS : " + string(lightSet.chargeERS ? "Enabled" : "Disabled"));

		if (lightSet.chargeERS)
		{
			//Charge ERS rear light blinking
			try
			{
				lightSet.chargeERSBlinking = ini[section]["ChargeERSBlinking"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString(logPrefix + "Charge ERS Blinking : " + string(lightSet.chargeERSBlinking ? "Enabled" : "Disabled"));

			if (lightSet.chargeERSBlinking)
			{
				try
				{
					lightSet.chargeERSPeriodMs = ini[section]["ChargeERSPeriod"].getAs<int>();
				}
				catch (exception ex) {}

				OutputGP4PPDebugString(logPrefix + "Charge ERS Period : " + to_string(lightSet.chargeERSPeriodMs) + " ms");
			}
		}

		// Warning states: enabled, blinking, period, as the states above
		auto readWarningState = [&](const string& key, const string& label, bool& enabled, bool& blinking, int& periodMs)
		{
			try
			{
				enabled = ini[section][key].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString(logPrefix + label + " : " + string(enabled ? "Enabled" : "Disabled"));

			if (!enabled)
			{
				return;
			}

			try
			{
				blinking = ini[section][key + "Blinking"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString(logPrefix + label + " Blinking : " + string(blinking ? "Enabled" : "Disabled"));

			if (blinking)
			{
				try
				{
					periodMs = ini[section][key + "Period"].getAs<int>();
				}
				catch (exception ex) {}

				OutputGP4PPDebugString(logPrefix + label + " Period : " + to_string(periodMs) + " ms");
			}
		};

		readWarningState("Slow", "Slow", lightSet.slow, lightSet.slowBlinking, lightSet.slowPeriodMs);

		if (lightSet.slow)
		{
			try
			{
				int read = ini[section]["SlowSpeed"].getAs<int>();

				if (read > 0)
				{
					lightSet.slowSpeedKmh = read;
				}
			}
			catch (exception ex) {}

			OutputGP4PPDebugString(logPrefix + "Slow Speed : " + to_string(lightSet.slowSpeedKmh) + " km/h");
		}

		lightSet.slowSpeed = static_cast<int32_t>(lightSet.slowSpeedKmh / 1.09728 * ONE_FOOT_PER_SECOND);

		readWarningState("GridNeutral", "Grid Neutral", lightSet.gridNeutral, lightSet.gridNeutralBlinking, lightSet.gridNeutralPeriodMs);

		// Lamp object: empty = GP4's for the main set, none (glare only) for a named set
		if (ini.hasKey(section, "LampObject") && ini.get(section, "LampObject").length() > 0)
		{
			lightSet.lampObject = ini.get(section, "LampObject").getString();
		}

		OutputGP4PPDebugString(logPrefix + "Lamp Object : " + (lightSet.lampObject.empty() ? string("none (glare only)") : lightSet.lampObject));

		// Glare colour: 0-255 BGR, empty = the colour of GP4's brakeglow.tex
		try
		{
			vector<short> values = ini[section]["GlareColour"].getVectorAs<short>();

			if (values.size() >= 3)
			{
				lightSet.glareColour = BGRA(values[0], values[1], values[2], 0);
				lightSet.glareColourSet = true;
			}
		}
		catch (exception ex) {}

		OutputGP4PPDebugString(logPrefix + "Glare Colour : " + (lightSet.glareColourSet ? to_string(lightSet.glareColour.getB()) + ", " +
			to_string(lightSet.glareColour.getG()) + ", " + to_string(lightSet.glareColour.getR()) + " (BGR)" : string("GP4's")));

		// Glare fade: GP4 fades the glare as the car turns side-on and doesn't draw it from the front; off = full strength from every direction
		try
		{
			lightSet.glareFade = ini[section]["GlareFade"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString(logPrefix + "Glare Fade : " + string(lightSet.glareFade ? "Enabled" : "Disabled"));

		// Glare size and light intensities: multipliers of GP4's own, values of 0 or less ignored (the lamp stops at GP4's full brightness)
		auto readMultiplier = [&](const string& key, float& value)
		{
			try
			{
				float read = ini[section][key].getAs<float>();

				if (read > 0.0f)
				{
					value = read;
				}
			}
			catch (exception ex) {}

			OutputGP4PPDebugString(logPrefix + key + " : " + to_string(value));
		};

		readMultiplier("GlareSize", lightSet.glareSize);
		readMultiplier("WetWeatherIntensity", lightSet.intensity[WET]);
		readMultiplier("BrakeIntensity", lightSet.intensity[BRAKE]);
		readMultiplier("PitLimiterIntensity", lightSet.intensity[PIT_LIMITER]);
		readMultiplier("ChargeERSIntensity", lightSet.intensity[CHARGE_ERS]);
		readMultiplier("SlowIntensity", lightSet.intensity[SLOW]);
		readMultiplier("GridNeutralIntensity", lightSet.intensity[GRID_NEUTRAL]);
		readMultiplier("RunningLightIntensity", lightSet.intensity[RUNNING]);

		// Glare positions for every car, then the per-car file with each car's own
		lightSet.glarePositions = readGlarePositions(ini, section, section, false);

		OutputGP4PPDebugString(logPrefix + "Glare Positions : " + describeGlarePositions(lightSet.glarePositions));

		if (ini.hasKey(section, "Ini") && ini.get(section, "Ini").length() > 0)
		{
			lightSet.carIniName = ini.get(section, "Ini").getString();
		}

		// A named set has no per-car file unless it names one
		if (lightSet.carIniName.empty())
		{
			OutputGP4PPDebugString(logPrefix + "Per-car INI : none");
			return;
		}

		lightSet.carIniLoaded = lightSet.carIni.load(basePath + lightSet.carIniName);

		OutputGP4PPDebugString(string(lightSet.carIniLoaded ? "Loaded " : "Failed to open ") + "Rear Lights INI: " + lightSet.carIniName);
	}

	// The [RearLight.<Name>] sets, in alphabetical order (IniLib keeps no file order), at most MAX_NAMED_SETS
	void readNamedSets(IniFile& ini, const string& basePath)
	{
		vector<string> sections;

		for (const string& section : ini.sectionNames())
		{
			if (section.compare(0, NAMED_SET_PREFIX.size(), NAMED_SET_PREFIX) == 0)
			{
				sections.push_back(section);
			}
		}

		std::sort(sections.begin(), sections.end());

		namedSets.clear();
		namedSets.reserve(MAX_NAMED_SETS);

		string names;

		for (const string& section : sections)
		{
			string setName = section.substr(NAMED_SET_PREFIX.size());

			if (setName.empty())
			{
				OutputGP4PPDebugString("Rear Light - [" + section + "] : ignored (no set name)");
				continue;
			}

			if (namedSets.size() == MAX_NAMED_SETS)
			{
				OutputGP4PPDebugString("Rear Light - [" + section + "] and later : ignored (at most " + to_string(MAX_NAMED_SETS) + " sets)");
				break;
			}

			namedSets.emplace_back();
			namedSets.back().setNamedDefaults("Rear Light " + setName);
			readLightSetSettings(ini, section, namedSets.back().name, basePath, namedSets.back());

			names += (names.empty() ? "" : ", ") + setName;
		}

		OutputGP4PPDebugString("Rear Light Sets : " + to_string(namedSets.size()) + (names.empty() ? "" : " (" + names + ")"));
	}

	void LoadSettings(IniFile iniSettings, string basePath)
	{
		readLightSetSettings(iniSettings, REAR_LIGHT_SECTION, "Rear Light", basePath, mainSet);
		readNamedSets(iniSettings, basePath);

		currentGlareSize = mainSet.glareSize;	// every glare's size, until per-car or per-glare sizes are hooked
		glareFadeOff = mainSet.glareFade ? 0 : 1;	// outside the glare passes, the main set's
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

		// Missing rear light fix, always: a car without rear_light_on no longer loses its body while its rear light is off
		bool rearLightObjectCode = MemUtils::bytesMatch(rearLightObjectDrawnAddress, rearLightObjectDrawnBytes);

		if (rearLightObjectCode)
		{
			MemUtils::rerouteFunction(rearLightObjectDrawnAddress, PtrToUlong(rearLightObjectDrawnFunction), sizeof(rearLightObjectDrawnBytes),
				VAR_NAME(rearLightObjectDrawnFunction));
		}

		OutputGP4PPDebugString("Rear Light Object Fix : " + string(rearLightObjectCode ? "Applied" : "Not applied"));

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

		lights.assign(1 + namedSets.size(), vector<RearLight>());

		resolveGlarePositions(mainSet, lights[MAIN_SET], numCars);

		for (size_t set = 0; set < namedSets.size(); set++)
		{
			resolveGlarePositions(namedSets[set], lights[MAIN_SET + 1 + set], numCars);
		}

		// Named sets also take the light over
		if (!mainSet.differsFromGP4() && namedSets.empty())
		{
			OutputGP4PPDebugString("Rear Light patch : Not needed (settings match GP4)");
			return;
		}

		bool rearLightCall = numCars > 0 && MemUtils::isCallTo(rearLightFunctionAddress, IsRearLightOn);

		if (rearLightCall)
		{
			MemUtils::rerouteFunction(rearLightFunctionAddress, PtrToUlong(rearLightFunction), VAR_NAME(rearLightFunction));
		}

		rearLightPatched = rearLightCall;

		// Lamp object: GP4's car constructor looks the lamp up by name, then gives it the lamp material and shows, hides and
		// damages it as its own. Needs the rear light patch, which hides rear_light_on
		if (rearLightCall && !mainSet.lampIsGP4s())
		{
			bool lampCode = MemUtils::bytesMatch(lampNamePushAddress, lampNamePushBytes);

			if (lampCode)
			{
				MemUtils::patchValue<DWORD>(lampNamePushAddress + 1, PtrToUlong(mainSet.lampObject.c_str()));
			}
			else
			{
				mainSet.lampObject = GP4_REAR_LIGHT_OBJECT;	// GP4's lamp, left alone
			}

			OutputGP4PPDebugString("Rear Light Lamp Object : " + string(lampCode ? "Applied" : "Not applied"));
		}

		// Named sets' lamps: not the main rear light's object, which GP4 shows and hides itself
		bool anySetLamp = false;

		for (LightSetSettings& lightSet : namedSets)
		{
			lightSet.lampUsed = rearLightCall && !lightSet.lampObject.empty() && _stricmp(lightSet.lampObject.c_str(), mainSet.lampObject.c_str()) != 0;
			anySetLamp = anySetLamp || lightSet.lampUsed;

			if (rearLightCall && !lightSet.lampObject.empty() && !lightSet.lampUsed)
			{
				OutputGP4PPDebugString(lightSet.name + " - Lamp Object : the main rear light's, ignored");
			}
		}

		if (anySetLamp)
		{
			bool materialCode = MemUtils::bytesMatch(lampMaterialAddress, lampMaterialBytes);

			if (materialCode)
			{
				MemUtils::rerouteFunction(lampMaterialAddress, PtrToUlong(lampMaterialFunction), sizeof(lampMaterialBytes), VAR_NAME(lampMaterialFunction));
			}

			// Without the material the lamps are still shown and hidden, lit by the scene as modelled
			OutputGP4PPDebugString("Rear Light Set Lamps : " + string(materialCode ? "Applied" : "Not applied (no glow)"));
		}

		OutputGP4PPDebugString("Rear Light patch : " + string(rearLightCall ? "Applied" : "Not applied"));

		// Named sets' glares: only from their auto position or positions, never GP4's point
		bool setGlares = false;

		for (const LightSetSettings& lightSet : namedSets)
		{
			setGlares = setGlares || (rearLightCall && lightSet.maxGlares > 0);

			OutputGP4PPDebugString(lightSet.name + " - Glares : " + (lightSet.maxGlares > 0 ? "up to " + to_string(lightSet.maxGlares) + " per car" :
				string("none (no GlareAutoPosition or GlarePosition)")));
		}

		// Glare colour, size and intensity per state: needs GP4++'s rear light states and the glare fog fix hooks (colour mode)
		if (mainSet.glareDiffersFromGP4() || setGlares)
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
				mainSet.glareColourSet = false;		// GP4's own glare, so the colour mode is not switched either
			}

			glarePatched = glareCode;

			OutputGP4PPDebugString("Rear Light Glare patch : " + string(glareCode ? "Applied" : "Not applied"));

			// Glare fade off, for any set that draws glares
			bool fadeOff = !mainSet.glareFade;

			for (const LightSetSettings& lightSet : namedSets)
			{
				fadeOff = fadeOff || (!lightSet.glareFade && lightSet.maxGlares > 0);
			}

			if (fadeOff)
			{
				bool facingCode = glareCode && MemUtils::bytesMatch(glareFacingAddress, glareFacingBytes);

				if (facingCode)
				{
					MemUtils::rerouteFunction(glareFacingAddress, PtrToUlong(glareFacingFunction), sizeof(glareFacingBytes), VAR_NAME(glareFacingFunction));
				}

				OutputGP4PPDebugString("Rear Light Glare Fade : " + string(facingCode ? "Applied" : "Not applied"));
			}

			// Glare positions and named sets: GP4's glare draw once per set and position, each pass with its own anchor
			if (mainSet.glareLayoutSet || setGlares)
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

				size_t numPasses = mainSet.maxGlares;

				for (const LightSetSettings& lightSet : namedSets)
				{
					numPasses += lightSet.maxGlares;
				}

				OutputGP4PPDebugString("Rear Light Glares : " + string(positionsCode ? "Applied" : "Not applied") +
					(positionsCode ? " (up to " + to_string(numPasses) + " passes)" : ""));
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