#pragma once
#include "../IniLib/IniLib.h"
#include<chrono>
#include<cstdint>
#include<random>
#include<vector>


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

	public:

		static bool wetWeatherBlinking;
		static int wetWeatherPeriodMs;
		static bool pitLimiterBlinking;
		static int pitLimiterPeriodMs;
		static bool chargeERSBlinking;
		static int chargeERSPeriodMs;
		static bool runningLight;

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
					if (wetWeatherBlinking)
					{
						blinker.enable(wetWeatherPeriodMs);
					}
					else
					{
						blinker.disable();
						lightOn = true;
					}
					break;
				case BRAKE:
					blinker.disable();
					lightOn = true;
					break;
				case PIT_LIMITER:
					if (pitLimiterBlinking)
					{
						blinker.enable(pitLimiterPeriodMs);
					}
					else
					{
						blinker.disable();
						lightOn = true;
					}
					break;
				case CHARGE_ERS:
					if (chargeERSBlinking)
					{
						blinker.enable(chargeERSPeriodMs);
					}
					else
					{
						blinker.disable();
						lightOn = true;
					}
					break;
				}
			}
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
			runningOnly = !lightOn && runningLight;

			return lightOn || runningLight;
		}
	};

	void LoadSettings(IniFile iniSettings, std::string basePath);

	void ApplyPatches();

	// Once GP4 Tweaker has loaded: its rear light tweaks give way to the parts of the rear light GP4++ controls
	void TweakerOverride();
};

