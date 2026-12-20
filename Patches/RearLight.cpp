#include "RearLight.h"
#include "../Utils/Helpers.h"
#include "../Utils/CarDynamicData.h"
#include "../Utils/PitLimiter.h"
#include "../Utils/GP4Cars.h"
#include "../GP4MemLib/GP4MemLib.h"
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

	//Jump Back Addresses
	DWORD rearLightFunctionJumpBackAddress = 0x005108f9;

	//Function Addresses
	DWORD IsRearLightOn = 0x00510778;	// IsCarRearLightOn?(ESI = CarDynamicData, EAX = car index): GP4's pit limiter blink, else its rain light

	//Parameters
	unsigned short maxBrakeValue = 0x4000;
	unsigned short minBrakeValue = 0x333;
	const int32_t ONE_FOOT_PER_SECOND = 0x400000;	// CarDynamicData speed units
	const int GP4_BLINK_PERIOD_MS = 67;		// GP4's pit limiter blink: 4 frames on, 4 off, ~67 ms each at 60 fps

	//Data Variables
	unsigned int rearLightOn = 0;

	unsigned int carIndex = 0;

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

	//static Random Number Generator for random time offsets
	std::mt19937 Blinker::rng(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));

	vector<RearLight> rearLights;		// one per car, sized with GP4's car count

	// GP4's own rear light: steady on with its rain light, blinking in the pit lane while its limiter is on. The defaults describe it;
	// any other setting hooks the light and GP4++ decides it alone
	bool differsFromGP4()
	{
		return !wetWeatherLight || RearLight::wetWeatherBlinking || brakeLight || chargeERSLight ||
			!pitLimiterLight || !RearLight::pitLimiterBlinking || RearLight::pitLimiterPeriodMs != GP4_BLINK_PERIOD_MS;
	}

	int calcRearLightState(unsigned int car, CarDynamicData* carDynData)
	{
		// GP4's rain light (IsCarRainLightOn?): set once a car's wheels are wet, kept for the rest of the session
		bool wet = carDynData->flags_0x230.rainLightOn;

		// Only if GP4's car is not one of the cars read at load: GP4's rain light
		if (car >= rearLights.size())
		{
			return wet ? 1 : 0;
		}

		RearLight& light = rearLights[car];

		if (brakeLight && (carDynData->brake > minBrakeValue))
		{
			light.setState(BRAKE);
		}
		else if (pitLimiterLight && PitLimiter::isActive(carDynData))
		{
			light.setState(PIT_LIMITER);
		}
		// charging when speed > 1ft/s (~1km/h) and either throttle not pressed or brake pressed
		else if (chargeERSLight && (static_cast<int32_t>(carDynData->speed.speedInt) > ONE_FOOT_PER_SECOND) && ((carDynData->throttle == 0) || (carDynData->brake > 0)))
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

		return light.update();
	}

	__declspec(naked) void rearLightFunction()
	{
		RegUtils::saveVolatileRegisters();

		__asm mov carIndex, EAX
		__asm mov carDynDataAddress, ESI

		// GP4++ decides the light alone: GP4's IsCarRearLightOn? is not called
		rearLightOn = calcRearLightState(carIndex, MemUtils::addressToPtr<CarDynamicData>(carDynDataAddress));

		RegUtils::restoreVolatileRegisters();

		__asm mov EAX, rearLightOn

		__asm jmp rearLightFunctionJumpBackAddress //jump back into regular flow
	}

	void LoadSettings(IniFile iniSettings)
	{
		//Utility string builder
		std::ostringstream messageBuilder;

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
	}



	void ApplyPatches()
	{
		if (!differsFromGP4())
		{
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
	}
}