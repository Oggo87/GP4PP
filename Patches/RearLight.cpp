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
	bool pitLimiterLight = false;

	//Target Addresses
	DWORD rearLightFunctionAddress = 0x005108f4;

	//Jump Back Addresses
	DWORD rearLightFunctionJumpBackAddress = 0x005108f9;

	//Function Addresses
	DWORD IsRearLightOn = 0x00510778;	// isRearLightOn?(ESI = CarDynamicData, EAX = car index): GP4's own light, on when the track is wet

	//Parameters
	unsigned short maxBrakeValue = 0x4000;
	unsigned short minBrakeValue = 0x333;
	const int32_t ONE_FOOT_PER_SECOND = 0x400000;	// CarDynamicData speed units

	//Data Variables
	unsigned int gp4RearLightOn = 0;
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
	int RearLight::pitLimiterPeriodMs = 500;

	bool RearLight::chargeERSBlinking = true;
	int RearLight::chargeERSPeriodMs = 500;

	//static Random Number Generator for random time offsets
	std::mt19937 Blinker::rng(static_cast<unsigned>(std::chrono::steady_clock::now().time_since_epoch().count()));

	vector<RearLight> rearLights;		// one per car, sized with GP4's car count

	// GP4's own rear light: on when the track is wet. Hooked only for something it does not do
	bool differsFromGP4()
	{
		return !wetWeatherLight || RearLight::wetWeatherBlinking || brakeLight || pitLimiterLight || chargeERSLight;
	}

	int calcRearLightState(unsigned int car, CarDynamicData* carDynData, bool wet)
	{
		// Only if GP4's car is not one of the cars read at load: GP4's own light
		if (car >= rearLights.size())
		{
			return wet ? 1 : 0;
		}

		RearLight& light = rearLights[car];

		if (brakeLight && (carDynData->brake > minBrakeValue))
		{
			light.setState(BRAKE);
		}
		else if (pitLimiterLight && PitLimiter::updateSatus(carDynData))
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

		//GP4's own light, on when the track is wet, same inputs
		__asm call IsRearLightOn
		__asm mov gp4RearLightOn, EAX

		rearLightOn = calcRearLightState(carIndex, MemUtils::addressToPtr<CarDynamicData>(carDynDataAddress), gp4RearLightOn != 0);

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