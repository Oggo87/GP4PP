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

	inline BYTE currentSession()
	{
		return *reinterpret_cast<BYTE*>(g_sessionType);
	}
}
