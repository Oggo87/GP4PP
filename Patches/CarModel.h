#pragma once
#include "../IniLib/IniLib.h"

using namespace IniLib;

namespace CarModel
{
	void LoadSettings(IniFile iniSettings);

	void ApplyPatches();
};
