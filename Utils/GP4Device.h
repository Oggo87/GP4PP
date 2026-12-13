#pragma once

#include <windows.h>

namespace GP4PP
{
	// CGP4Device
	const DWORD DEVICE_MANAGER = 0x4;				// cgp4manager_0x4, the texture manager (CGP4Manager)

	// CGP4Device's render state functions, __thiscall
	typedef int(__thiscall* DeviceGetRenderStateType)(BYTE*, DWORD, DWORD*);
	typedef int(__thiscall* DeviceQueueRenderStateType)(BYTE*, DWORD, DWORD);
	typedef int(__thiscall* DeviceQueueTextureStageStateType)(BYTE*, DWORD, DWORD, DWORD);

	const DWORD DeviceGetRenderState = 0x0044d3b0;
	const DWORD DeviceQueueRenderState = 0x0044d290;			// CGP4Device::QueueRenderState(state, value), RET 8, applied by FlushQueuedStates
	const DWORD DeviceQueueTextureStageState = 0x0044d310;

	const DeviceGetRenderStateType DeviceGetRenderStateFunc = (DeviceGetRenderStateType)DeviceGetRenderState;
	const DeviceQueueRenderStateType DeviceQueueRenderStateFunc = (DeviceQueueRenderStateType)DeviceQueueRenderState;
	const DeviceQueueTextureStageStateType DeviceQueueTextureStageStateFunc = (DeviceQueueTextureStageStateType)DeviceQueueTextureStageState;
}
