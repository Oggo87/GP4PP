#include "TrackAnimations.h"
#include "../Utils/Helpers.h"
#include "../Utils/GP4Files.h"
#include "../Utils/GP4Mesh.h"
#include "../Utils/GP4Session.h"
#include "../Utils/GP4Textures.h"
#include "../GP4MemLib/GP4MemLib.h"
#include "../IniLib/IniLib.h"
#include <windows.h>
#include <mmsystem.h>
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
	const int MIN_MESH_VERSION = 6;					// GP4's flag manager needs a track mesh version above 6

	// Track files and frame rates
	const char* ANIMATION_FILES = "atx*.tex";
	const char* ANIMATION_PREFIX = "atx";
	const char* TRACK_INI = "TrackAnimations.ini";
	const float MIN_FPS = 1.0f;
	const float MAX_FPS = 60.0f;
	const size_t MAX_FRAME_DIGITS = 9;

	// GP4's crowd (CrowdManager::LoadCrowd?): the dry / wet crowd textures stay still, one frame per slot, and the atx slots
	// of the CROWD* objects are its own
	const char* CROWD_ANIMATIONS[] = { "atx_d", "atx_w" };
	const char* CROWD_OBJECT_PREFIX = "crowd";

	struct Animation
	{
		string name;				// lower case, without the frame number and trailing '_'
		vector<string> frameFiles;	// in frame number order
		vector<int> textures;		// every frame, -1 when not loaded: released at the end
		vector<size_t> playable;	// the frames of textures that loaded, in order: the ones shown
		bool used;
		bool gp4Fps;				// no Fps for it: GP4's 7 or 8
		float minFps;
		float maxFps;
	};

	struct AnimatedSlot
	{
		int slot;					// mesh texture slot
		size_t animation;
		size_t frame;				// index in the animation's playable frames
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

	// atx_<name><number>.tex: the animation is everything before the trailing number (without a trailing '_'), the frame its number
	bool splitFrameName(const string& fileName, string& animationName, unsigned long& frameNumber)
	{
		string name = toLowerCase(fileName);

		if (name.size() <= 4 || name.compare(name.size() - 4, 4, ".tex") != 0 || name.compare(0, strlen(ANIMATION_PREFIX), ANIMATION_PREFIX) != 0)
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

	bool isCrowdAnimation(const string& animationName)
	{
		for (size_t i = 0; i < sizeof(CROWD_ANIMATIONS) / sizeof(CROWD_ANIMATIONS[0]); i++)
		{
			if (animationName == CROWD_ANIMATIONS[i])
			{
				return true;
			}
		}

		return false;
	}

	// Every atx frame sequence of the track, in its wad (GP4 reads it first) and in its folder (the current directory),
	// GP4's crowd textures left out. False when there is no atx frame file at all
	bool findAnimations(const string& folder)
	{
		vector<string> fileNames = wadFileNames(folder);
		WIN32_FIND_DATAA findData;
		HANDLE find = FindFirstFileA(ANIMATION_FILES, &findData);

		if (find != INVALID_HANDLE_VALUE)
		{
			do
			{
				if ((findData.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) == 0)
				{
					fileNames.push_back(findData.cFileName);
				}
			} while (FindNextFileA(find, &findData));

			FindClose(find);
		}

		bool hasAnimationFiles = false;
		map<string, map<unsigned long, string> > found;
		map<string, size_t> crowdFrames;

		for (size_t i = 0; i < fileNames.size(); i++)
		{
			string animationName;
			unsigned long frameNumber;

			if (!splitFrameName(fileNames[i], animationName, frameNumber))
			{
				continue;
			}

			hasAnimationFiles = true;

			if (isCrowdAnimation(animationName))
			{
				crowdFrames[animationName]++;
				continue;
			}

			// The same file in the wad and the folder is one frame (GP4 opens the wad's)
			string fileName = toLowerCase(fileNames[i]);
			pair<map<unsigned long, string>::iterator, bool> inserted = found[animationName].insert(make_pair(frameNumber, fileName));

			if (!inserted.second && inserted.first->second != fileName)
			{
				OutputGP4PPDebugString("Track Animations : frame " + to_string(frameNumber) + " of " + animationName + " found twice, " + fileNames[i] + " ignored");
			}
		}

		for (map<string, size_t>::const_iterator it = crowdFrames.begin(); it != crowdFrames.end(); ++it)
		{
			OutputGP4PPDebugString("Track Animations : " + it->first + " is GP4's crowd, not animated");
		}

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

		return hasAnimationFiles;
	}

	// "12" or "6-10", between MIN_FPS and MAX_FPS
	bool parseFps(const string& text, float& minFps, float& maxFps)
	{
		return parseRange(text, minFps, maxFps) && minFps >= MIN_FPS && maxFps <= MAX_FPS;
	}

	// The track's TrackAnimations.ini: the wad's copy, as for the frames, or the folder's
	bool loadTrackIni(const string& folder, IniFile& trackIni)
	{
		string text;

		if (trackWadFileText(folder + TRACK_INI, text) && trackIni.loadFromString(text))
		{
			OutputGP4PPDebugString("Track Animations : " + string(TRACK_INI) + " read from " + trackWadName());
			return true;
		}

		if (trackIni.load(TRACK_INI))
		{
			OutputGP4PPDebugString("Track Animations : " + string(TRACK_INI) + " read from " + folder);
			return true;
		}

		return false;
	}

	string fpsText(float minFps, float maxFps)
	{
		char text[32];

		sprintf_s(text, minFps == maxFps ? "%g fps" : "%g-%g fps", minFps, maxFps);

		return text;
	}

	// [Default] and per animation Fps from the track's TrackAnimations.ini; no file, section or valid value: GP4's 7 or 8
	void readFrameRates(const string& folder)
	{
		IniFile trackIni;

		if (!loadTrackIni(folder, trackIni))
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

			bool ownFps = !fps.empty() && parseFps(fps, animation.minFps, animation.maxFps);

			if (ownFps)
			{
				animation.gp4Fps = false;
			}
			else
			{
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

			if (animation.used && !animation.gp4Fps)
			{
				OutputGP4PPDebugString("Track Animations : " + animation.name + " at " + fpsText(animation.minFps, animation.maxFps) + (ownFps ? "" : " (Default)"));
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
		BYTE session = currentSession();
		bool practice = session == SESSION_UNLIMITED_PRACTICE || session == SESSION_FREE_PRACTICE_1 || session == SESSION_FREE_PRACTICE_2;
		DWORD numObjects = MemUtils::field<DWORD>(mesh, MESH_NUM_OBJECTS);

		for (DWORD objectIndex = 0; MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) != NULL && numObjects <= MAX_MESH_OBJECTS && objectIndex < numObjects; objectIndex++)
		{
			const char* name = meshObjectName(mesh, (int)objectIndex);

			if (name == NULL)
			{
				continue;
			}

			string lowerName = toLowerCase(name);

			if (lowerName.find("flag") != string::npos)
			{
				SetObjectVisibleFunc(mesh, (practice && lowerName.find("big_agip") == string::npos) ? 0 : 1, (int)objectIndex);
			}
		}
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

		// The texture slots of the CROWD* objects (any stage) are left to GP4's crowd
		DWORD numObjects = MemUtils::field<DWORD>(trackMesh, MESH_NUM_OBJECTS);
		vector<bool> crowdObjects(MemUtils::field<BYTE*>(trackMesh, MESH_OBJECTS) != NULL && numObjects <= MAX_MESH_OBJECTS ? numObjects : 0, false);

		for (size_t objectIndex = 0; objectIndex < crowdObjects.size(); objectIndex++)
		{
			const char* name = meshObjectName(trackMesh, (int)objectIndex);
			crowdObjects[objectIndex] = name != NULL && _strnicmp(name, CROWD_OBJECT_PREFIX, strlen(CROWD_OBJECT_PREFIX)) == 0;
		}

		vector<bool> crowdSlots = textureSlotsOfObjects(trackMesh, crowdObjects);
		size_t crowdMatches = 0;

		int numSlots = MemUtils::field<int>(trackMesh, MESH_NUM_TEXTURES);
		int* textureIndices = MemUtils::field<int*>(trackMesh, MESH_TEXTURE_INDICES);

		for (int slot = 0; textureIndices != NULL && slot < numSlots; slot++)
		{
			const char* fileName = textureFileName(textureManager, textureIndices[slot]);

			if (fileName == NULL)
			{
				continue;
			}

			map<string, pair<size_t, size_t> >::const_iterator frame = frames.find(toLowerCase(fileName));

			if (frame != frames.end() && (size_t)slot < crowdSlots.size() && crowdSlots[slot])
			{
				crowdMatches++;
			}
			else if (frame != frames.end())
			{
				SlotMatch match = { slot, frame->second.first, frame->second.second, textureIndices[slot] };
				matches.push_back(match);
				animations[frame->second.first].used = true;
			}
		}

		if (crowdMatches > 0)
		{
			OutputGP4PPDebugString("Track Animations : " + to_string(crowdMatches) + " texture slots of CROWD objects left to GP4's crowd");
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
				int textureIndex = animation.used ? GetTextureIndexFunc(textureManager, animation.frameFiles[frame].c_str(), TEXTURE_FLAG_SHARED, D3DFMT_DEFAULT, D3DFMT_DEFAULT, 0, 0, 0) : -1;

				// Kept either way, as GP4 does: the slot is reserved and released at the end. A failed frame is skipped, as if missing
				if (animation.used && !textureLoaded(textureManager, textureIndex))
				{
					OutputGP4PPDebugString("Track Animations : " + animation.frameFiles[frame] + " failed to load, skipped");
				}
				else if (animation.used)
				{
					animation.playable.push_back(animation.textures.size());
				}

				animation.textures.push_back(textureIndex);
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
			const Animation& animation = animations[animatedSlot.animation];

			animatedSlot.elapsedMs += elapsed;

			if (animatedSlot.elapsedMs >= animatedSlot.frameMs)
			{
				animatedSlot.frame = (animatedSlot.frame + animatedSlot.elapsedMs / animatedSlot.frameMs) % animation.playable.size();
				animatedSlot.elapsedMs %= animatedSlot.frameMs;
			}

			SetTextureSlotFunc(trackMesh, animatedSlot.slot, animation.textures[animation.playable[animatedSlot.frame]], false);
		}
	}

	// Replaces GP4's CGP4FlagManager ctor (__thiscall, RET 4): GP4's block stays allocated but empty
	BYTE* __fastcall createAnimations(BYTE* gp4FlagManager, DWORD, BYTE* mesh)
	{
		MemUtils::field<bool>(gp4FlagManager, FLAG_MANAGER_LOADED) = false;
		releaseAnimations();

		if (mesh == NULL || MemUtils::field<int>(mesh, MESH_VERSION) <= MIN_MESH_VERSION || meshTextureManager(mesh) == NULL)
		{
			return gp4FlagManager;
		}

		trackMesh = mesh;
		textureManager = meshTextureManager(mesh);

		// As GP4: texture base path and current directory on maps\<prefix><track>\ while the files are read
		string folder = trackFolder();
		char savedCurrentDir[MAX_PATH];

		GetCurrentDirectoryA(MAX_PATH, savedCurrentDir);
		BackupTextureBasePathFunc(textureManager);
		SetTextureBasePathFunc(textureManager, folder.c_str());
		SetCurrentDirectoryA(folder.c_str());

		bool hasAnimationFiles = findAnimations(folder);
		vector<SlotMatch> matches;

		if (hasAnimationFiles)
		{
			matches = matchSlots();
			readFrameRates(folder);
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
			const Animation& animation = animations[matches[i].animation];

			// Nothing loaded: the slot keeps its own texture
			if (animation.playable.empty())
			{
				continue;
			}

			// The matched frame, or the next one that loaded
			size_t start = 0;

			while (start < animation.playable.size() && animation.playable[start] < matches[i].frame)
			{
				start++;
			}

			AnimatedSlot animatedSlot = { matches[i].slot, matches[i].animation, start % animation.playable.size(), pickFrameMs(animation), 0 };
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
