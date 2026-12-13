#pragma once

#include <windows.h>
#include <string>
#include "../GP4MemLib/GP4MemLib.h"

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

	// GP4's CRT rand, 0 to GP4_RAND_MAX, on GP4's own seed
	typedef int(__cdecl* GP4RandType)();
	const DWORD GP4Rand = 0x005db0e7;
	const GP4RandType GP4RandFunc = (GP4RandType)GP4Rand;
	const int GP4_RAND_MAX = 0x7fff;

	const DWORD s_CARS = 0x00644ee4;				// "CARS\"
	const DWORD s_gp4 = 0x0063ee08;					// ".gp4"
	const DWORD g_selectedTrackIndex = 0x007ad894;	// 0-based
	const DWORD g_trackFolderPrefix = 0x00a539c4;	// char[], the track folder prefix
	const DWORD arr_TrackWadNames = 0x00645720;		// char[TRACK_WAD_NAME_SIZE] per track
	const DWORD TRACK_WAD_NAME_SIZE = 0x18;
	const DWORD s_trackFolderFormat = 0x00640ae4;	// "maps\%s%s\"

	// The selected track's folder, maps\<prefix><track>\, built as GP4 builds it (CGP4FlagManager)
	inline std::string trackFolder()
	{
		char folder[MAX_PATH];
		int trackIndex = GP4MemLib::MemUtils::addressToValue<int>(g_selectedTrackIndex);

		GP4SprintfFunc(folder, reinterpret_cast<const char*>(s_trackFolderFormat), reinterpret_cast<const char*>(g_trackFolderPrefix), reinterpret_cast<const char*>(arr_TrackWadNames + trackIndex * TRACK_WAD_NAME_SIZE));

		return folder;
	}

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
