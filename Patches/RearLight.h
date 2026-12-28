#pragma once
#include "../IniLib/IniLib.h"
#include<chrono>
#include<cstdint>
#include<random>
#include<vector>
#include<string>
#include<cstring>
#include<algorithm>
#include<iterator>
#include "../Utils/BGRA.h"


using namespace IniLib;

namespace RearLight
{
	enum REAR_LIGHT_STATE
	{
		OFF,
		WET,
		BRAKE,
		PIT_LIMITER,
		CHARGE_ERS,
		SLOW,			// warnings, as the mirror lights of F1 cars from 2026: a slow car on track, a car in neutral on the grid
		GRID_NEUTRAL,
		RUNNING,		// glare only: lit by the running light alone, no other state on or a blink in its off phase
		NUM_REAR_LIGHT_STATES

	};

	const uint32_t ERS_ON_DELAY_MS = 100;	// ERS charging condition held this long before the light shows it
	const uint32_t ERS_HOLD_MS = 300;		// and kept this long after it ends

	// A glare's point in car space, metres
	struct GlarePoint
	{
		float xyz[3];
		float size = 0.0f;	// GlareSize<n>, multiplier of GP4's size: 0 = the car's GlareSize
	};

	const int GP4_BLINK_PERIOD_MS = 67;		// GP4's pit limiter blink: 4 frames on, 4 off, ~67 ms each at 60 fps
	const char* const GP4_REAR_LIGHT_OBJECT = "rear_light_on";	// GP4's lamp object in the car models
	const int REAR_LIGHT_LODS = 4;			// SetupPartForDraw? draws the lamp below LOD 4

	// An object's index in each body LOD of a car (-1 = not there), found for that car object (cars are rebuilt each session)
	struct ObjectIndices
	{
		const BYTE* carObject = nullptr;
		int lod[REAR_LIGHT_LODS] = { -1, -1, -1, -1 };
	};

	// A section's glare positions: for every car (the set's section) or for one car (its section in the per-car file)
	struct GlarePositions
	{
		bool autoSet = false;		// GlareAutoPosition present
		bool autoPosition = false;
		float size = 0.0f;			// a car section's GlareSize, 0 = not set (the set's own is LightSetSettings::glareSize)
		std::vector<GlarePoint> points;	// with their GlareSize<n>
	};

	// A light set's settings, from its ini section: its states, intensities and glare. The defaults describe GP4's own rear light
	struct LightSetSettings
	{
		std::string name = "Rear Light";		// for the log: "Rear Light", or "Rear Light <name>" for [RearLight.<Name>]
		bool named = false;						// a [RearLight.<Name>] set

		// States. A blink period is the time on, then the time off, so a rate of n Hz is a period of 500 / n ms. For reference,
		// F1 rear lights blink at:
		// - 4 Hz (125 ms) in the wet, for visibility
		// - 2 Hz (250 ms) while harvesting energy (ERS) or with the pit limiter on
		// - 2 Hz (250 ms) for 10 s after a Safety Car / VSC period
		bool wetWeather = true;
		bool wetWeatherBlinking = false;
		int wetWeatherPeriodMs = 250;
		bool brake = false;
		short brakeThreshold = 5;				// %
		unsigned short minBrakeValue = 0x333;	// brakeThreshold of GP4's full brake
		bool pitLimiter = true;					// GP4 blinks the light in the pit lane while its limiter is on
		bool pitLimiterBlinking = true;
		int pitLimiterPeriodMs = GP4_BLINK_PERIOD_MS;
		bool chargeERS = false;
		bool chargeERSBlinking = true;
		int chargeERSPeriodMs = 500;
		bool runningLight = false;				// GP4 has none

		// Warning states, none in GP4
		bool slow = false;
		int slowSpeedKmh = 20;
		int32_t slowSpeed = 0;					// resolved: slowSpeedKmh in GP4's speed units
		bool slowBlinking = true;
		int slowPeriodMs = 250;
		bool gridNeutral = false;
		bool gridNeutralBlinking = true;
		int gridNeutralPeriodMs = 250;

		// Intensity per state, of the glare (multiplier of GP4's) and of the lamp (the same, up to GP4's full brightness)
		float intensity[NUM_REAR_LIGHT_STATES] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.3f };	// per REAR_LIGHT_STATE

		// Lamp: the car models' object lit as the rear light
		std::string lampObject = GP4_REAR_LIGHT_OBJECT;
		bool lampUsed = false;					// resolved: a named set's lamp object, set and not the main rear light's

		// Glare: colour, size, positions for every car, and the per-car file
		bool glareColourSet = false;
		GP4PP::BGRA glareColour;
		float glareSize = 1.0f;
		bool glareFade = true;					// GP4's: the glare fades as the car turns side-on and is not drawn from the front
		GlarePositions glarePositions;
		std::string carIniName = "RearLights.ini";
		IniFile carIni;
		bool carIniLoaded = false;
		bool glareLayoutSet = false;			// resolved: positions or per-car / per-glare sizes, global or in the per-car file
		size_t maxGlares = 1;					// resolved: the most glares a car has, one glare pass each (a named set: 0 without positions)

		// The running light's intensity only counts with the running light on, its default is not GP4's
		bool intensityDiffersFromGP4() const
		{
			return (runningLight && intensity[RUNNING] != 1.0f) ||
				std::any_of(std::begin(intensity), std::begin(intensity) + RUNNING, [](float value) { return value != 1.0f; });
		}

		// A named set does only what its section says: every state off, no lamp, no per-car file
		void setNamedDefaults(const std::string& setName)
		{
			name = setName;
			named = true;
			wetWeather = false;
			pitLimiter = false;
			lampObject = "";
			carIniName = "";
		}

		bool lampIsGP4s() const
		{
			return _stricmp(lampObject.c_str(), GP4_REAR_LIGHT_OBJECT) == 0;
		}

		bool glareDiffersFromGP4() const
		{
			return glareColourSet || glareSize != 1.0f || !glareFade || intensityDiffersFromGP4() || glareLayoutSet;
		}

		// GP4's own rear light: steady on with its rain light, blinking in the pit lane while its limiter is on. The defaults
		// describe it; any other setting hooks the light and GP4++ decides it alone
		bool differsFromGP4() const
		{
			return !wetWeather || wetWeatherBlinking || brake || chargeERS || runningLight || slow || gridNeutral ||
				!pitLimiter || !pitLimiterBlinking || pitLimiterPeriodMs != GP4_BLINK_PERIOD_MS || !lampIsGP4s() || glareDiffersFromGP4();
		}
	};

	// A condition turned into a steady on / off: on once it has held onDelayMs, off holdMs after it ends, on a clock that stops
	// while the game is paused (GP4's race clock). The clock going back to an earlier time (a new session) resets it
	class DelayedSwitch
	{
	private:
		uint32_t onDelayMs;
		uint32_t holdMs;
		uint32_t lastClock = 0;
		bool conditionMet = false;
		uint32_t metSince = 0;
		uint32_t lastMet = 0;
		bool on = false;

	public:

		DelayedSwitch(uint32_t onDelayMilliseconds, uint32_t holdMilliseconds)
		{
			onDelayMs = onDelayMilliseconds;
			holdMs = holdMilliseconds;
		}

		bool update(bool condition, uint32_t clockMs)
		{
			if (clockMs < lastClock)
			{
				conditionMet = false;
				on = false;
			}

			lastClock = clockMs;

			if (condition)
			{
				if (!conditionMet)
				{
					conditionMet = true;
					metSince = clockMs;
				}

				lastMet = clockMs;

				if (!on && clockMs - metSince >= onDelayMs)
				{
					on = true;
				}
			}
			else
			{
				conditionMet = false;

				if (on && clockMs - lastMet > holdMs)
				{
					on = false;
				}
			}

			return on;
		}
	};

	class Blinker
	{

	private:
		int periodMs; 
		std::chrono::steady_clock::time_point lastTime;
		bool lightOn;
		bool isBlinking;

		static std::mt19937 rng;

	public:

		Blinker()
		{
			periodMs = 0;
			lastTime = std::chrono::steady_clock::now();
			lightOn = false;
			isBlinking = false;
		}

		bool enable(int periodMilliseconds)
		{
			periodMs = periodMilliseconds;
			if (!isBlinking)
			{
				auto now = std::chrono::steady_clock::now();

				std::uniform_int_distribution<int> dist(0, periodMs);

				lastTime = now + std::chrono::milliseconds(dist(rng));

				isBlinking = true;
			}
			return isBlinking;
		}

		bool disable()
		{
			isBlinking = false;
			lightOn = false;
			return isBlinking;
		}

		bool tick()
		{
			if (isBlinking)
			{
				auto currentTime = std::chrono::steady_clock::now();
				auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(currentTime - lastTime).count();
				if (elapsed >= periodMs)
				{
					lightOn = !lightOn;
					lastTime += std::chrono::milliseconds(periodMs);
				}
				return lightOn;
			}
			return false;
		}

		bool isEnabled() const
		{
			return isBlinking;
		}

		bool getLightState() const
		{
			return lightOn;
		}

	};

	class RearLight
	{
	private:
		REAR_LIGHT_STATE currentState;
		Blinker blinker;
		bool lightOn;
		bool runningOnly = false;	// lit by the running light alone
		DelayedSwitch chargingERS{ ERS_ON_DELAY_MS, ERS_HOLD_MS };	// ERS charging, smoothed so single-tick lifts and shift cuts do not flicker it
		bool glareAuto = false;					// one glare on the lamp, when it is found
		std::vector<GlarePoint> glarePoints;	// the car's entries, else the global ones; none = GP4's point
		float glareSize = 1.0f;					// the car's GlareSize, else the global one: glares without their own size
		const LightSetSettings* settings = nullptr;	// the light's set, given to every car before any hook runs
		ObjectIndices lampObjects;				// the lamp object GP4++ shows or hides for this light: a named set's lamp, or for the
												// main set rear_light_on, hidden when another object is the lamp
		bool lit = false;						// a named set's light is on: its glare passes draw it, and its lamp is hidden again as the body is drawn when not

		// A state's light: blinking with its period, or steady on
		void steadyOrBlinking(bool blinking, int periodMs)
		{
			if (blinking)
			{
				blinker.enable(periodMs);
			}
			else
			{
				blinker.disable();
				lightOn = true;
			}
		}

	public:

		RearLight()
		{
			currentState = OFF;
			lightOn = false;
		}

		void setState(REAR_LIGHT_STATE newState)
		{
			if (newState != currentState)
			{
				currentState = newState;
				switch (currentState)
				{
				case OFF:
					blinker.disable();
					lightOn = false;
					break;
				case WET:
					steadyOrBlinking(settings->wetWeatherBlinking, settings->wetWeatherPeriodMs);
					break;
				case BRAKE:
					steadyOrBlinking(false, 0);
					break;
				case PIT_LIMITER:
					steadyOrBlinking(settings->pitLimiterBlinking, settings->pitLimiterPeriodMs);
					break;
				case CHARGE_ERS:
					steadyOrBlinking(settings->chargeERSBlinking, settings->chargeERSPeriodMs);
					break;
				case SLOW:
					steadyOrBlinking(settings->slowBlinking, settings->slowPeriodMs);
					break;
				case GRID_NEUTRAL:
					steadyOrBlinking(settings->gridNeutralBlinking, settings->gridNeutralPeriodMs);
					break;
				}
			}
		}

		void setSettings(const LightSetSettings& lightSet)
		{
			settings = &lightSet;
		}

		const LightSetSettings& getSettings() const
		{
			return *settings;
		}

		ObjectIndices& getLampObjects()
		{
			return lampObjects;
		}

		void setLit(bool on)
		{
			lit = on;
		}

		bool isLit() const
		{
			return lit;
		}

		void setGlarePositions(bool autoPosition, const std::vector<GlarePoint>& points, float size)
		{
			glareAuto = autoPosition;
			glarePoints = points;
			glareSize = size;
		}

		float getGlareSize() const
		{
			return glareSize;
		}

		bool isGlareAuto() const
		{
			return glareAuto;
		}

		const std::vector<GlarePoint>& getGlarePoints() const
		{
			return glarePoints;
		}

		bool updateChargingERS(bool condition, uint32_t raceClockMs)
		{
			return chargingERS.update(condition, raceClockMs);
		}

		REAR_LIGHT_STATE getState() const
		{
			return currentState;
		}

		// The state the glare and the lamp show: the running light's when it alone lights the light
		REAR_LIGHT_STATE getShownState() const
		{
			return runningOnly ? RUNNING : currentState;
		}

		bool update()
		{
			if (blinker.isEnabled())
			{
				lightOn = blinker.tick();
			}

			// The running light never blinks: the light stays on at its intensity when no state lights it, blinks' off phases included
			runningOnly = !lightOn && settings->runningLight;

			return lightOn || settings->runningLight;
		}
	};

	void LoadSettings(IniFile iniSettings, std::string basePath);

	void ApplyPatches();

	// Once GP4 Tweaker has loaded: its rear light tweaks give way to the parts of the rear light GP4++ controls
	void TweakerOverride();
};

