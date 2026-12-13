#include "TrackAnimations.h"
#include "../Utils/Helpers.h"
#include "../Utils/GP4Files.h"
#include "../Utils/GP4Mesh.h"
#include "../GP4MemLib/GP4MemLib.h"
#include "../IniLib/IniLib.h"
#include <windows.h>
#include <mmsystem.h>
#include <ctype.h>
#include <stdio.h>
#include <map>
#include <string>
#include <vector>

#pragma comment(lib, "winmm.lib")

using namespace std;
using namespace GP4MemLib;
using namespace IniLib;
using namespace GP4PP;

// GP4++ track animations: replaces GP4's CGP4FlagManager (10 animations, 15 frames, 58 built-in names, flag* objects only)
// with any number of atx_<name><number>.tex sequences in the track folder, on any track object, timed by the track's TrackAnimations.ini
namespace TrackAnimations
{
	// Settings variables
	bool trackAnimations = false;

	// GP4's CGP4FlagManager calls: create (D3D_MenuToGameInit), update (RenderGameFrame), release (D3D_GameToMenuUnInit)
	DWORD flagManagerCreate = 0x004976db;
	DWORD flagManagerUpdate = 0x0049e91d;
	DWORD flagManagerRelease = 0x00498022;
	const DWORD FlagManagerCtor = 0x0046d690;		// CGP4FlagManager(trackMesh), RET 4
	const DWORD FlagManagerUpdateFlags = 0x0046ded0;	// UpdateFlags?
	const DWORD FlagManagerDtor = 0x0046de50;		// ~CGP4FlagManager
	const DWORD FLAG_MANAGER_LOADED = 0x51;			// loaded_0x51, GP4's manager does nothing while it is 0

	// Vars and Data Addresses
	const DWORD g_sessionType = 0x007c2ea9;			// byte
	const DWORD g_trackFolderPrefix = 0x00a539c4;	// char[]
	const DWORD arr_TrackWadNames = 0x00645720;		// char[0x18] per track
	const DWORD TRACK_WAD_NAME_SIZE = 0x18;
	const DWORD s_trackFolderFormat = 0x00640ae4;	// "maps\%s%s\"
	const BYTE SESSION_UNLIMITED_PRACTICE = 0;
	const BYTE SESSION_FREE_PRACTICE_1 = 1;
	const BYTE SESSION_FREE_PRACTICE_2 = 3;

	// CGP4Mesh, CGP4Device, CGP4Manager, CGP4Texture fields
	const DWORD MESH_VERSION = 0x14;				// MVersion_0x14, GP4's flag manager needs above 6
	const int MIN_MESH_VERSION = 6;
	const DWORD MESH_DEVICE = 0x1ac;				// cgp4Device_0x1ac
	const DWORD MESH_NUM_TEXTURES = 0x208;			// numTextures_0x208
	const DWORD MESH_TEXTURE_INDICES = 0x20c;		// arrTextureIndices_0x20c, int*: one texture index per mesh texture slot
	const DWORD DEVICE_MANAGER = 0x4;				// cgp4manager_0x4
	const DWORD MANAGER_TEXTURES = 0x24;			// cgp4TextureArray_0x24
	const DWORD TEXTURE_SIZE = 0x4c;
	const DWORD TEXTURE_FILE_NAME = 0x4;			// fileName_0x4, full path, NULL without a file
	const DWORD TEXTURE_FLAG_SHARED = 2;			// GetTextureIndex: reuse a loaded texture with the same path
	const DWORD D3DFMT_DEFAULT = 0x7fffffff;		// GetTextureIndex: the manager's default (depth) format

	// GP4's functions
	typedef int(__thiscall* GetTextureIndexType)(BYTE*, const char*, DWORD, DWORD, DWORD, DWORD, DWORD, DWORD);
	typedef void(__thiscall* ReleaseTextureType)(BYTE*, int);
	typedef void(__thiscall* TextureBasePathType)(BYTE*);
	typedef void(__thiscall* SetTextureBasePathType)(BYTE*, const char*);
	typedef int(__cdecl* GP4RandType)();
	const GetTextureIndexType GetTextureIndexFunc = (GetTextureIndexType)0x00450710;
	const ReleaseTextureType ReleaseTextureFunc = (ReleaseTextureType)0x00451220;
	const TextureBasePathType BackupTextureBasePathFunc = (TextureBasePathType)0x0044f5c0;
	const TextureBasePathType RestoreTextureBasePathFunc = (TextureBasePathType)0x0044f5e0;
	const SetTextureBasePathType SetTextureBasePathFunc = (SetTextureBasePathType)0x0044f4f0;
	const GP4RandType GP4RandFunc = (GP4RandType)0x005db0e7;
	const int GP4_RAND_MAX = 0x7fff;

	// Track files and frame rates
	const char* ANIMATION_FILES = "atx*.tex";
	const char* TRACK_INI = "TrackAnimations.ini";
	const float MIN_FPS = 1.0f;
	const float MAX_FPS = 60.0f;
	const size_t MAX_FRAME_DIGITS = 9;

	struct Animation
	{
		string name;				// lower case, without the frame number and trailing '_'
		vector<string> frameFiles;	// in frame number order
		vector<int> textures;		// -1 when not loaded (or failed)
		bool used;
		bool gp4Fps;				// no Fps for it: GP4's 7 or 8
		float minFps;
		float maxFps;
	};

	struct AnimatedSlot
	{
		int slot;					// mesh texture slot
		size_t animation;
		size_t frame;
		DWORD frameMs;
		DWORD elapsedMs;
	};

	// Mesh texture slot showing a frame of an animation, and the texture it had
	struct SlotMatch
	{
		int slot;
		size_t animation;
		size_t frame;
		int originalTexture;
	};

	BYTE* trackMesh = NULL;
	BYTE* textureManager = NULL;
	vector<Animation> animations;
	vector<AnimatedSlot> animatedSlots;
	DWORD lastTimeMs = 0;

	string lowerCase(string text)
	{
		for (size_t i = 0; i < text.size(); i++)
		{
			text[i] = (char)tolower((unsigned char)text[i]);
		}

		return text;
	}

	// atx_<name><number>.tex: the animation is everything before the trailing number (without a trailing '_'), the frame its number
	bool splitFrameName(const string& fileName, string& animationName, unsigned long& frameNumber)
	{
		string name = lowerCase(fileName);

		if (name.size() <= 4 || name.compare(name.size() - 4, 4, ".tex") != 0)
		{
			return false;
		}

		size_t end = name.size() - 4;
		size_t start = end;

		while (start > 0 && isdigit((unsigned char)name[start - 1]))
		{
			start--;
		}

		if (start == end || end - start > MAX_FRAME_DIGITS)
		{
			return false;
		}

		frameNumber = strtoul(name.substr(start, end - start).c_str(), NULL, 10);
		animationName = name.substr(0, start);

		while (!animationName.empty() && animationName[animationName.size() - 1] == '_')
		{
			animationName.erase(animationName.size() - 1);
		}

		return !animationName.empty();
	}

	// Every atx*.tex frame sequence in the current directory (the track folder), false when there is no atx*.tex file at all
	bool findAnimations()
	{
		map<string, map<unsigned long, string> > found;
		WIN32_FIND_DATAA findData;
		HANDLE find = FindFirstFileA(ANIMATION_FILES, &findData);

		if (find == INVALID_HANDLE_VALUE)
		{
			return false;
		}

		do
		{
			string animationName;
			unsigned long frameNumber;

			if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0 && splitFrameName(findData.cFileName, animationName, frameNumber))
			{
				if (!found[animationName].insert(make_pair(frameNumber, lowerCase(findData.cFileName))).second)
				{
					OutputGP4PPDebugString("Track Animations : frame " + to_string(frameNumber) + " of " + animationName + " found twice, " + findData.cFileName + " ignored");
				}
			}
		} while (FindNextFileA(find, &findData));

		FindClose(find);

		for (map<string, map<unsigned long, string> >::const_iterator it = found.begin(); it != found.end(); ++it)
		{
			Animation animation;
			animation.name = it->first;
			animation.used = false;
			animation.gp4Fps = true;
			animation.minFps = animation.maxFps = 0.0f;

			for (map<unsigned long, string>::const_iterator frame = it->second.begin(); frame != it->second.end(); ++frame)
			{
				animation.frameFiles.push_back(frame->second);
			}

			animations.push_back(animation);
		}

		return true;
	}

	// "12" or "6-10", between MIN_FPS and MAX_FPS
	bool parseFps(const string& text, float& minFps, float& maxFps)
	{
		char extra;

		if (sscanf_s(text.c_str(), " %f - %f %c", &minFps, &maxFps, &extra, 1) != 2)
		{
			if (sscanf_s(text.c_str(), " %f %c", &minFps, &extra, 1) != 1)
			{
				return false;
			}

			maxFps = minFps;
		}

		return minFps >= MIN_FPS && maxFps <= MAX_FPS && minFps <= maxFps;
	}

	// [Default] and per animation Fps from the track's TrackAnimations.ini; no file, section or valid value: GP4's 7 or 8
	void readFrameRates()
	{
		IniFile trackIni;

		if (!trackIni.load(TRACK_INI))
		{
			return;
		}

		bool hasDefault = false;
		float defaultMin = 0.0f;
		float defaultMax = 0.0f;
		string defaultFps = trackIni.get("Default", "Fps", "").getString();

		if (!defaultFps.empty())
		{
			hasDefault = parseFps(defaultFps, defaultMin, defaultMax);

			if (!hasDefault)
			{
				OutputGP4PPDebugString("Track Animations : invalid [Default] Fps = " + defaultFps + ", GP4's frame rate used");
			}
		}

		for (size_t i = 0; i < animations.size(); i++)
		{
			Animation& animation = animations[i];
			string fps = trackIni.get(animation.name, "Fps", "").getString();

			if (fps.empty())
			{
				fps = trackIni.get(animation.name + "_", "Fps", "").getString();
			}

			if (!fps.empty() && parseFps(fps, animation.minFps, animation.maxFps))
			{
				animation.gp4Fps = false;
				continue;
			}

			if (!fps.empty())
			{
				OutputGP4PPDebugString("Track Animations : invalid [" + animation.name + "] Fps = " + fps + ", default used");
			}

			if (hasDefault)
			{
				animation.gp4Fps = false;
				animation.minFps = defaultMin;
				animation.maxFps = defaultMax;
			}
		}
	}

	// One frame rate per slot: GP4's 7 or 8 (8 two times in three), or anywhere in the animation's range
	DWORD pickFrameMs(const Animation& animation)
	{
		float fps;
		int random = GP4RandFunc();

		if (animation.gp4Fps)
		{
			fps = 7.0f + (random < 0x2aaa ? 1.0f : 0.0f) + (random > 0x5554 ? 1.0f : 0.0f);
		}
		else
		{
			fps = animation.minFps + (animation.maxFps - animation.minFps) * ((float)random / (float)GP4_RAND_MAX);
		}

		return (DWORD)(1000.0f / fps + 0.5f);
	}

	// GP4's rule, unchanged: objects named *flag* are hidden in unlimited practice, FP1 and FP2 (but big_agip), shown otherwise
	void showFlagObjects(BYTE* mesh)
	{
		BYTE session = MemUtils::addressToValue<BYTE>(g_sessionType);
		bool practice = session == SESSION_UNLIMITED_PRACTICE || session == SESSION_FREE_PRACTICE_1 || session == SESSION_FREE_PRACTICE_2;
		DWORD numObjects = MemUtils::field<DWORD>(mesh, MESH_NUM_OBJECTS);

		for (DWORD objectIndex = 0; MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) != NULL && numObjects <= MAX_MESH_OBJECTS && objectIndex < numObjects; objectIndex++)
		{
			const char* name = meshObjectName(mesh, (int)objectIndex);

			if (name == NULL)
			{
				continue;
			}

			string lowerName = lowerCase(name);

			if (lowerName.find("flag") != string::npos)
			{
				SetObjectVisibleFunc(mesh, (practice && lowerName.find("big_agip") == string::npos) ? 0 : 1, (int)objectIndex);
			}
		}
	}

	// File name of a texture, after the last '\', NULL when it has none
	const char* textureFileName(int textureIndex)
	{
		if (textureIndex == -1)
		{
			return NULL;
		}

		const char* path = MemUtils::field<const char*>(MemUtils::field<BYTE*>(textureManager, MANAGER_TEXTURES) + textureIndex * TEXTURE_SIZE, TEXTURE_FILE_NAME);

		if (path == NULL)
		{
			return NULL;
		}

		const char* fileName = strrchr(path, '\\');

		return fileName != NULL ? fileName + 1 : path;
	}

	// Mesh texture slots showing any frame of an animation, whatever the object
	vector<SlotMatch> matchSlots()
	{
		map<string, pair<size_t, size_t> > frames;
		vector<SlotMatch> matches;

		for (size_t animation = 0; animation < animations.size(); animation++)
		{
			for (size_t frame = 0; frame < animations[animation].frameFiles.size(); frame++)
			{
				frames[animations[animation].frameFiles[frame]] = make_pair(animation, frame);
			}
		}

		int numSlots = MemUtils::field<int>(trackMesh, MESH_NUM_TEXTURES);
		int* textureIndices = MemUtils::field<int*>(trackMesh, MESH_TEXTURE_INDICES);

		for (int slot = 0; textureIndices != NULL && slot < numSlots; slot++)
		{
			const char* fileName = textureFileName(textureIndices[slot]);

			if (fileName == NULL)
			{
				continue;
			}

			map<string, pair<size_t, size_t> >::const_iterator frame = frames.find(lowerCase(fileName));

			if (frame != frames.end())
			{
				SlotMatch match = { slot, frame->second.first, frame->second.second, textureIndices[slot] };
				matches.push_back(match);
				animations[frame->second.first].used = true;
			}
		}

		return matches;
	}

	// Frame textures of the used animations, as GP4 loads its flag frames (shared, default formats)
	void loadUsedAnimations()
	{
		for (size_t i = 0; i < animations.size(); i++)
		{
			Animation& animation = animations[i];

			for (size_t frame = 0; frame < animation.frameFiles.size(); frame++)
			{
				animation.textures.push_back(animation.used ? GetTextureIndexFunc(textureManager, animation.frameFiles[frame].c_str(), TEXTURE_FLAG_SHARED, D3DFMT_DEFAULT, D3DFMT_DEFAULT, 0, 0, 0) : -1);
			}
		}
	}

	void releaseAnimations()
	{
		for (size_t i = 0; i < animations.size(); i++)
		{
			for (size_t frame = 0; frame < animations[i].textures.size(); frame++)
			{
				if (animations[i].textures[frame] != -1)
				{
					ReleaseTextureFunc(textureManager, animations[i].textures[frame]);
				}
			}
		}

		animations.clear();
		animatedSlots.clear();
		trackMesh = NULL;
		textureManager = NULL;
	}

	// Each slot on its own clock; the time over a frame carries over, so the rate doesn't depend on the game's frame rate
	void updateAnimations()
	{
		if (animatedSlots.empty())
		{
			return;
		}

		DWORD now = timeGetTime();
		DWORD elapsed = now - lastTimeMs;
		lastTimeMs = now;

		for (size_t i = 0; i < animatedSlots.size(); i++)
		{
			AnimatedSlot& animatedSlot = animatedSlots[i];
			const vector<int>& textures = animations[animatedSlot.animation].textures;

			animatedSlot.elapsedMs += elapsed;

			if (animatedSlot.elapsedMs >= animatedSlot.frameMs)
			{
				animatedSlot.frame = (animatedSlot.frame + animatedSlot.elapsedMs / animatedSlot.frameMs) % textures.size();
				animatedSlot.elapsedMs %= animatedSlot.frameMs;
			}

			if (textures[animatedSlot.frame] != -1)
			{
				SetTextureSlotFunc(trackMesh, animatedSlot.slot, textures[animatedSlot.frame], false);
			}
		}
	}

	// Replaces GP4's CGP4FlagManager ctor (__thiscall, RET 4): GP4's block stays allocated but empty
	BYTE* __fastcall createAnimations(BYTE* gp4FlagManager, DWORD, BYTE* mesh)
	{
		MemUtils::field<bool>(gp4FlagManager, FLAG_MANAGER_LOADED) = false;
		releaseAnimations();

		if (mesh == NULL || MemUtils::field<int>(mesh, MESH_VERSION) <= MIN_MESH_VERSION)
		{
			return gp4FlagManager;
		}

		trackMesh = mesh;
		textureManager = MemUtils::field<BYTE*>(MemUtils::field<BYTE*>(mesh, MESH_DEVICE), DEVICE_MANAGER);

		// As GP4: texture base path and current directory on maps\<prefix><track>\ while the files are read
		char trackFolder[MAX_PATH];
		char savedCurrentDir[MAX_PATH];
		int trackIndex = MemUtils::addressToValue<int>(g_selectedTrackIndex);
		GP4SprintfFunc(trackFolder, (const char*)s_trackFolderFormat, (const char*)g_trackFolderPrefix, (const char*)(arr_TrackWadNames + trackIndex * TRACK_WAD_NAME_SIZE));

		GetCurrentDirectoryA(MAX_PATH, savedCurrentDir);
		BackupTextureBasePathFunc(textureManager);
		SetTextureBasePathFunc(textureManager, trackFolder);
		SetCurrentDirectoryA(trackFolder);

		bool hasAnimationFiles = findAnimations();
		vector<SlotMatch> matches;

		if (hasAnimationFiles)
		{
			readFrameRates();
			matches = matchSlots();
			loadUsedAnimations();
		}

		RestoreTextureBasePathFunc(textureManager);
		SetCurrentDirectoryA(savedCurrentDir);

		if (!hasAnimationFiles)
		{
			return gp4FlagManager;
		}

		showFlagObjects(mesh);

		// As GP4: the slot's own texture is released once it is animated (after the frames are loaded, they may share it)
		for (size_t i = 0; i < matches.size(); i++)
		{
			AnimatedSlot animatedSlot = { matches[i].slot, matches[i].animation, matches[i].frame, pickFrameMs(animations[matches[i].animation]), 0 };
			ReleaseTextureFunc(textureManager, matches[i].originalTexture);
			animatedSlots.push_back(animatedSlot);
		}

		size_t usedAnimations = 0;

		for (size_t i = 0; i < animations.size(); i++)
		{
			usedAnimations += animations[i].used ? 1 : 0;
		}

		OutputGP4PPDebugString("Track Animations : " + to_string(usedAnimations) + " of " + to_string(animations.size()) + " animations on " + to_string(animatedSlots.size()) + " texture slots");

		lastTimeMs = timeGetTime();
		updateAnimations();

		return gp4FlagManager;
	}

	// Replaces CGP4FlagManager::UpdateFlags? (__thiscall)
	void __fastcall updateAnimationsHook(BYTE*, DWORD)
	{
		updateAnimations();
	}

	// Replaces ~CGP4FlagManager (__thiscall): GP4 frees its block afterwards
	void __fastcall releaseAnimationsHook(BYTE*, DWORD)
	{
		releaseAnimations();
	}

	void LoadSettings(IniFile iniSettings)
	{
		try
		{
			trackAnimations = iniSettings["Settings"]["TrackAnimations"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Track Animations : " + string(trackAnimations ? "Enabled" : "Disabled"));
	}

	void ApplyPatches()
	{
		if (!trackAnimations)
		{
			return;
		}

		// All three or none: GP4's manager must not be half replaced
		bool calls = MemUtils::isCallTo(flagManagerCreate, FlagManagerCtor)
			&& MemUtils::isCallTo(flagManagerUpdate, FlagManagerUpdateFlags)
			&& MemUtils::isCallTo(flagManagerRelease, FlagManagerDtor);

		if (calls)
		{
			MemUtils::injectFunctionCall(flagManagerCreate, PtrToUlong(createAnimations), VAR_NAME(createAnimations));
			MemUtils::injectFunctionCall(flagManagerUpdate, PtrToUlong(updateAnimationsHook), VAR_NAME(updateAnimationsHook));
			MemUtils::injectFunctionCall(flagManagerRelease, PtrToUlong(releaseAnimationsHook), VAR_NAME(releaseAnimationsHook));
		}

		OutputGP4PPDebugString("Track Animations Patch : " + string(calls ? "Applied" : "Not applied"));
	}
}
