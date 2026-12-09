#pragma once

#include <windows.h>
#include <string>

namespace GP4PP
{
	// GP4's asset check, cars.wad and disk: 0 when found (LoadCarRelatedMesh tests it at 0x0048709f)
	typedef int(__stdcall* AssetFileExistsType)(char*, int);
	const DWORD AssetFileExists = 0x0046af40;
	const AssetFileExistsType AssetFileExistsFunc = (AssetFileExistsType)AssetFileExists;

	// GP4's CRT sprintf
	typedef int(__cdecl* GP4SprintfType)(char*, const char*, ...);
	const DWORD GP4Sprintf = 0x005db088;
	const GP4SprintfType GP4SprintfFunc = (GP4SprintfType)GP4Sprintf;

	const DWORD s_CARS = 0x00644ee4;				// "CARS\"
	const DWORD s_gp4 = 0x0063ee08;					// ".gp4"
	const DWORD g_selectedTrackIndex = 0x007ad894;	// 0-based

	// GP4's check on a copy: true when the file is missing (or the name too long to check)
	inline bool assetFileMissing(const std::string& fileName)
	{
		char fileNameBuffer[MAX_PATH];

		if (strcpy_s(fileNameBuffer, fileName.c_str()) != 0)
		{
			return true;
		}

		return AssetFileExistsFunc(fileNameBuffer, 0) != 0;
	}
}
