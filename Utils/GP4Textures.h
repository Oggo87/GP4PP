#pragma once

#include <windows.h>
#include <string.h>
#include "../GP4MemLib/GP4MemLib.h"

// CGP4Manager's textures: layout, GP4's texture functions and helpers, shared by the patches (names as in Ghidra)

namespace GP4PP
{
	// CGP4Manager
	const DWORD MANAGER_NUM_TEXTURES = 0x08;		// numTextures_0x8, the used part of the texture array
	const DWORD MANAGER_TEXTURES = 0x24;			// cgp4TextureArray_0x24, TEXTURE_SIZE per texture

	// CGP4Texture
	const DWORD TEXTURE_SIZE = 0x4c;
	const DWORD TEXTURE_FILE_NAME = 0x04;			// fileName_0x4, full path, NULL without a file
	const DWORD TEXTURE_D3D_TEXTURE = 0x38;			// d3dTexture_0x38, NULL when loading failed

	// GetTextureIndex arguments
	const DWORD TEXTURE_FLAG_SHARED = 2;			// reuse a loaded texture with the same path, adding a reference
	const DWORD D3DFMT_DEFAULT = 0x7fffffff;		// the manager's default format / depth format

	// Function Pointer Types
	typedef int(__thiscall* GetTextureIndexType)(BYTE*, const char*, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);
	typedef void(__thiscall* ReleaseTextureType)(BYTE*, int);
	typedef void(__thiscall* TextureBasePathType)(BYTE*);
	typedef void(__thiscall* SetTextureBasePathType)(BYTE*, const char*);

	// Function Pointers
	const GetTextureIndexType GetTextureIndexFunc = (GetTextureIndexType)0x00450710;	// CGP4Manager::GetTextureIndex(fileName, flags, format, depthFormat, usage, width, height), relative to the base path
	const ReleaseTextureType ReleaseTextureFunc = (ReleaseTextureType)0x00451220;		// CGP4Manager::ReleaseTexture(textureIndex), -1 ignored
	const TextureBasePathType BackupTextureBasePathFunc = (TextureBasePathType)0x0044f5c0;	// one level only
	const TextureBasePathType RestoreTextureBasePathFunc = (TextureBasePathType)0x0044f5e0;
	const SetTextureBasePathType SetTextureBasePathFunc = (SetTextureBasePathType)0x0044f4f0;

	// A texture of the manager, NULL when the index is outside the used array
	inline BYTE* textureAt(BYTE* manager, int textureIndex)
	{
		if (manager == NULL || textureIndex < 0 || (DWORD)textureIndex >= GP4MemLib::MemUtils::field<DWORD>(manager, MANAGER_NUM_TEXTURES))
		{
			return NULL;
		}

		BYTE* textures = GP4MemLib::MemUtils::field<BYTE*>(manager, MANAGER_TEXTURES);

		return textures != NULL ? textures + textureIndex * TEXTURE_SIZE : NULL;
	}

	// File name of a texture, after the last '\', NULL when it has none
	inline const char* textureFileName(BYTE* manager, int textureIndex)
	{
		BYTE* texture = textureAt(manager, textureIndex);
		const char* path = texture != NULL ? GP4MemLib::MemUtils::field<const char*>(texture, TEXTURE_FILE_NAME) : NULL;

		if (path == NULL)
		{
			return NULL;
		}

		const char* fileName = strrchr(path, '\\');

		return fileName != NULL ? fileName + 1 : path;
	}

	// GetTextureIndex reserves a slot even when loading fails: true when the texture has its D3D texture
	inline bool textureLoaded(BYTE* manager, int textureIndex)
	{
		BYTE* texture = textureAt(manager, textureIndex);

		return texture != NULL && GP4MemLib::MemUtils::field<void*>(texture, TEXTURE_D3D_TEXTURE) != NULL;
	}
}
