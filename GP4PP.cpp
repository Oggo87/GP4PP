#include "Patches/General.h"
#include "Patches/D3D.h"
#include "Patches/CockpitVisor.h"
#include "Patches/HelmetVisor.h"
#include "Patches/Assets.h"
#include "Patches/Pitcrew.h"
#include "Patches/RearLight.h"
#include "Patches/SteeringWheels.h"
#include "Patches/TrackAnimations.h"
#include "Patches/CarModel.h"
#include "Utils/CarDraw.h"
#include "Utils/Tweaker.h"
#include "Utils/Helpers.h"
#include "IniLib/IniLib.h"
#include <string>
#include <windows.h>

using namespace std;
using namespace IniLib;
using namespace GP4PP;


DWORD WINAPI MainThread(LPVOID param)
{

	//Get the DLL path (whatever its file name) and use it to load the ini file
	char currentPath[MAX_PATH];
	DWORD length = GetModuleFileNameA((HMODULE)param, currentPath, MAX_PATH);

	IniFile iniSettings;
	string basePath;
	bool iniLoaded = false;

	if (length == 0 || length >= MAX_PATH)
	{
		OutputGP4PPDebugString("Failed to get the GP4++ folder");
	}
	else
	{
		string path(currentPath, length);
		basePath = path.substr(0, path.find_last_of("\\/") + 1);

		iniLoaded = iniSettings.load(basePath + "GP4PP.ini");
	}

	// Load settings from ini file
	if (iniLoaded)
	{
		// Load Pitcrew Settings
		Pitcrew::LoadSettings(iniSettings);

		// Load General Settings
		General::LoadSettings(iniSettings);

		// Load Track Animations Settings
		TrackAnimations::LoadSettings(iniSettings);

		// Load D3D Settings
		D3D::LoadSettings(iniSettings);

		// Load Cockpit Visor Settings
		CockpitVisor::LoadSettings(iniSettings, basePath);

		// Load Helmet Visor Settings
		HelmetVisor::LoadSettings(iniSettings, basePath);

		// Load Asset Settings
		Assets::LoadSettings(iniSettings);

		// Load Rear Light Settings
		RearLight::LoadSettings(iniSettings, basePath);

		// Load Steering Wheels Settings
		SteeringWheels::LoadSettings(iniSettings, basePath);

		// Load Car Model Settings
		CarModel::LoadSettings(iniSettings);

		//Initialize Tweaker Hook
		Tweaker::Hook(iniSettings);

	}
	else
	{
		OutputGP4PPDebugString("Failed to open INI file");

		Assets::DefaultSettings();
	}

	//Apply General patches
	General::ApplyPatches();

	//Apply D3D patches
	D3D::ApplyPatches();

	//Apply Asset patches
	Assets::ApplyPatches();

	//Apply Pitcrew patches
	Pitcrew::ApplyPatches();

	//Apply Cockpit Visor patches
	CockpitVisor::ApplyPatches();

	//Apply Helmet Visor patches
	HelmetVisor::ApplyPatches();

	//Apply Rear Light patches
	RearLight::ApplyPatches();

	//Apply Steering Wheels patches
	SteeringWheels::ApplyPatches();

	//Apply Track Animations patches
	TrackAnimations::ApplyPatches();

	//Apply Car Model patches
	CarModel::ApplyPatches();

	//Apply the car draw hook, after every patch that uses it
	CarDraw::ApplyPatches();

	return 0;
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD ul_reason_for_call, LPVOID lpReserved)
{
	switch (ul_reason_for_call)
	{
	case DLL_PROCESS_ATTACH:
	{
		OutputGP4PPDebugString("Attaching to process");

		// No thread attach / detach notifications: GP4++ doesn't use them
		DisableThreadLibraryCalls(hModule);

		HANDLE thread = CreateThread(NULL, 0, MainThread, hModule, 0, NULL);

		if (thread)
			CloseHandle(thread);
		else
			OutputGP4PPDebugString("Failed to start, no patches applied");

		break;
	}
	case DLL_PROCESS_DETACH:
		OutputGP4PPDebugString("Detaching from process");
		break;
	}
	return TRUE;
}