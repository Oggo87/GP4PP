#pragma once

#include <windows.h>

// GP4's current session, shared by the patches (names as in Ghidra)

namespace GP4PP
{
	const DWORD g_sessionType = 0x007c2ea9;			// byte, SessionType

	// SessionType
	const BYTE SESSION_UNLIMITED_PRACTICE = 0x00;
	const BYTE SESSION_FREE_PRACTICE_1 = 0x01;
	const BYTE SESSION_WARM_UP = 0x02;
	const BYTE SESSION_FREE_PRACTICE_2 = 0x03;
	const BYTE SESSION_QUALIFYING = 0x44;
	const BYTE SESSION_RACE = 0x80;

	const DWORD g_raceClockMs = 0x0066d814;				// dword, GP4's race clock in ms, stops while paused
	const DWORD g_raceStartSequenceStep = 0x0066d88c;	// byte, g_raceStartSequenceStep?: 0 outside the start
	const DWORD g_startLightsLit = 0x0066d88d;			// byte, red start lights on, 0..5

	// g_raceStartSequenceStep (live checked, race only)
	const BYTE START_STEP_SOUND = 1;					// start sound
	const BYTE START_STEP_ENGINES = 3;					// engines start, each car at its own time
	const BYTE START_STEP_LIGHTS = 4;					// red lights coming on one by one
	const BYTE START_STEP_ALL_LIGHTS = 5;				// all lights on, until they go out
	const BYTE START_STEP_LIGHTS_OUT = 6;				// 1.5 s after the lights go out, then 0

	inline BYTE currentSession()
	{
		return *reinterpret_cast<BYTE*>(g_sessionType);
	}

	inline DWORD raceClockMs()
	{
		return *reinterpret_cast<DWORD*>(g_raceClockMs);
	}

	inline BYTE raceStartStep()
	{
		return *reinterpret_cast<BYTE*>(g_raceStartSequenceStep);
	}

	inline BYTE startLightsLit()
	{
		return *reinterpret_cast<BYTE*>(g_startLightsLit);
	}

	// A race's start sequence, from the start sound up to lastStep
	inline bool inRaceStart(BYTE lastStep)
	{
		BYTE step = raceStartStep();

		return currentSession() == SESSION_RACE && step >= START_STEP_SOUND && step <= lastStep;
	}
}
