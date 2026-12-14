#pragma once

#include <windows.h>
#include <string.h>
#include <string>
#include <vector>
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

	// GP4's open wad (OpenWad / CloseWad, one at a time): OpenFile reads from it before the disk
	const DWORD IsWadOpen = 0x00a05c28;				// int
	const DWORD PTR_WadFile = 0x00a03a18;			// FILE*
	const DWORD nFilesInWad = 0x00a03a1c;			// entries of PTR_WadFileStruct
	const DWORD PTR_WadFileStruct = 0x00a03a20;		// WAD_ENTRY_SIZE per entry: name, offset, size
	const DWORD WAD_ENTRY_SIZE = 0x88;
	const DWORD WAD_ENTRY_NAME_SIZE = 0x80;
	const DWORD WAD_ENTRY_OFFSET = 0x80;			// int, from the start of the wad file
	const DWORD WAD_ENTRY_LENGTH = 0x84;			// int, in bytes
	const DWORD g_wadFolder = 0x00a03610;			// char[MAX_PATH], the current directory when OpenWad opened the wad
	const DWORD s_trackWadFormat = 0x0064a08c;		// "%s.wad"

	// The selected track's wad, <track>.wad, named as GP4 names it (D3D_MenuToGameInit, LoadAnimWad)
	inline std::string trackWadName()
	{
		char name[MAX_PATH];
		int trackIndex = GP4MemLib::MemUtils::addressToValue<int>(g_selectedTrackIndex);

		GP4SprintfFunc(name, reinterpret_cast<const char*>(s_trackWadFormat), reinterpret_cast<const char*>(arr_TrackWadNames + trackIndex * TRACK_WAD_NAME_SIZE));

		return name;
	}

	// Files of the open wad directly in folder ("maps\monza2001\", without case), without the folder; empty when no wad is open
	inline std::vector<std::string> wadFileNames(const std::string& folder)
	{
		std::vector<std::string> names;
		BYTE* entries = GP4MemLib::MemUtils::addressToValue<BYTE*>(PTR_WadFileStruct);
		DWORD numEntries = GP4MemLib::MemUtils::addressToValue<DWORD>(nFilesInWad);

		if (GP4MemLib::MemUtils::addressToValue<int>(IsWadOpen) == 0 || GP4MemLib::MemUtils::addressToValue<void*>(PTR_WadFile) == NULL || entries == NULL)
		{
			return names;
		}

		for (DWORD i = 0; i < numEntries; i++)
		{
			const char* name = reinterpret_cast<const char*>(entries + i * WAD_ENTRY_SIZE);
			size_t length = strnlen(name, WAD_ENTRY_NAME_SIZE);

			if (length > folder.size() && _strnicmp(name, folder.c_str(), folder.size()) == 0 && memchr(name + folder.size(), '\\', length - folder.size()) == NULL)
			{
				names.push_back(std::string(name + folder.size(), length - folder.size()));
			}
		}

		return names;
	}

	// A whole file of the open track wad ("maps\monza2001\x.ini", without case), read from the wad on disk rather than through
	// GP4's shared FILE, whose position and text mode stay as they are. Only while the track wad is the open one. False when missing
	inline bool trackWadFileText(const std::string& fileName, std::string& text)
	{
		BYTE* entries = GP4MemLib::MemUtils::addressToValue<BYTE*>(PTR_WadFileStruct);
		DWORD numEntries = GP4MemLib::MemUtils::addressToValue<DWORD>(nFilesInWad);

		if (GP4MemLib::MemUtils::addressToValue<int>(IsWadOpen) == 0 || GP4MemLib::MemUtils::addressToValue<void*>(PTR_WadFile) == NULL || entries == NULL)
		{
			return false;
		}

		for (DWORD i = 0; i < numEntries; i++)
		{
			BYTE* entry = entries + i * WAD_ENTRY_SIZE;
			std::string name(reinterpret_cast<const char*>(entry), strnlen(reinterpret_cast<const char*>(entry), WAD_ENTRY_NAME_SIZE));

			if (_stricmp(name.c_str(), fileName.c_str()) != 0)
			{
				continue;
			}

			int offset = *reinterpret_cast<int*>(entry + WAD_ENTRY_OFFSET);
			int length = *reinterpret_cast<int*>(entry + WAD_ENTRY_LENGTH);
			const char* wadFolder = reinterpret_cast<const char*>(g_wadFolder);
			std::string wadPath = std::string(wadFolder, strnlen(wadFolder, MAX_PATH)) + "\\" + trackWadName();
			HANDLE file = CreateFileA(wadPath.c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);

			if (offset < 0 || length < 0 || file == INVALID_HANDLE_VALUE)
			{
				if (file != INVALID_HANDLE_VALUE)
				{
					CloseHandle(file);
				}

				return false;
			}

			DWORD read = 0;

			text.resize(length);

			bool readWhole = SetFilePointer(file, offset, NULL, FILE_BEGIN) != INVALID_SET_FILE_POINTER && (length == 0 || ReadFile(file, &text[0], length, &read, NULL)) && read == static_cast<DWORD>(length);

			CloseHandle(file);

			return readWhole;
		}

		return false;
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
