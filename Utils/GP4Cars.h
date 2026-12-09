#pragma once

#include <windows.h>
#include "../GP4MemLib/GP4MemLib.h"

namespace GP4PP
{
	// D3D_LoadCars car loop: cmp ebx, <number of cars> (sign-extended byte)
	const DWORD CAR_LOOP_COMPARE = 0x0048d80f;
	const BYTE CAR_LOOP_COMPARE_BYTES[] = { 0x83, 0xfb };

	// CGP4Cockpit*
	const DWORD ptr_CGP4Cockpit = 0x00a4fcc8;

	// GP4's number of cars, read from its code: 0 when the code is not as expected, never a default
	inline int readNumCars()
	{
		if (!GP4MemLib::MemUtils::bytesMatch(CAR_LOOP_COMPARE, CAR_LOOP_COMPARE_BYTES))
		{
			return 0;
		}

		int count = static_cast<signed char>(GP4MemLib::MemUtils::addressToValue<BYTE>(CAR_LOOP_COMPARE + sizeof(CAR_LOOP_COMPARE_BYTES)));

		return (count > 0 && count % 2 == 0) ? count : 0;
	}
}
