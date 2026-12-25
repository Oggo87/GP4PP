#pragma once
#include "Tweaker.h"
#include "CarDynamicData.h"
#include "..\GP4MemLib\GP4MemLib.h"

namespace GP4PP
{
	class PitLimiter {

		PitLimiter() = delete;

		static const DWORD tweakerPitLimiterStateAddress = 0x40029658;

	public:

		/*
		*  True while GP4's pit lane speed limiter holds the car (GP4 Tweaker's own limiter for the player car when its tweak is on)
		*/
		static bool isActive(CarDynamicData* carDynData)
		{
			bool isPlayerCar = (carDynData->id >= 0x80);

			Tweaker* tweaker = Tweaker::getInstance();

			if (tweaker->isEnabled() && tweaker->getTweakState("PitLimiter") && isPlayerCar)
			{

				// Get the car index (0-based)
				// Bit 7 is set for player car, so mask it out
				byte carId = (carDynData->id & 0x7F) - 1;

				// Get the pit limiter state from Tweaker memory
				// Each bit represents the pit limiter state for a car (1 = on, 0 = off)
				// Shift the bits to get the state for the specific car
				bool tweakerPitLimiterState = GP4MemLib::MemUtils::addressToValue<DWORD>(tweakerPitLimiterStateAddress) & (1 << carId);

				return tweakerPitLimiterState;
			}

			// GP4's limiter, set in the limiter zone on every car update (FUN_004266dc); parked cars excluded, as in GP4's own blink
			return carDynData->pitFlags.inPitLane && !carDynData->flags_0x07B.onPits && carDynData->flags_0x09C.pitLimiter;
		}
	};
}
