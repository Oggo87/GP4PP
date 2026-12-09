#include "Assets.h"
#include "../Utils/Helpers.h"
#include "../Utils/GP4Mesh.h"
#include "../Utils/GP4Cars.h"
#include "../Utils/GP4Files.h"
#include "../GP4MemLib/GP4MemLib.h"
#include "../IniLib/IniLib.h"

using namespace std;
using namespace GP4MemLib;
using namespace IniLib;
using namespace GP4PP;

namespace Assets
{
	enum ASSET_ID
	{
		FRONT_WHEELS,
		REAR_WHEELS,
		HELMETS,
		COCKPITS,
		CARS,
		COLLISION_MESH,
		HELMET_1,
		HELMET_2,
		COCKPIT_TEX
	};

	const int NUM_ASSETS = 9;

	//General Settings
	bool trackFolders = false;

	//Enable/Disable Individual Meshes for Front Wheels, Rear Wheels, Helmets and Cockpits
	bool individualMeshesEnabled[] = { false, false, false, false, true, true };
	bool lod0Only[] = { false, false, false, false, false };
	bool perTeam[] = { false, false, false, false, false, false, false, false, true };
	bool perDriver[] = { false, false, false, false, true, false, true, true, false };
	bool perTrack[] = { false, false, false, false, false, false, false, false, false };

	vector<int> defaultTracks = { 1,2,3,4,5,6,7,8,9,10,11,12,13,14,15,16,17 };
	vector<int> tracks[9];

	string assetNames[] = { "Front Wheels", "Rear Wheels", "Helmets", "Cockpits", "Cars", "Collision Mesh", "Helmet 2", "Helmet 1", "Cockpit" };
	string assetIDs[] = { "FrontWheels", "RearWheels", "Helmets", "Cockpits", "Cars", "CollisionMesh", "HelmetTextures", "HelmetTextures", "CockpitTextures" };
	string defaultFileNames[] = { "CAR_Wheel_Front_LOD_{lod}", "CAR_Wheel_Rear_LOD_{lod}", "CAR_Helmet_0{lod}", "CAR_Cockpit_0{lod}", "CAR_{teamname}_CAR{car}_LOD_{lod}", "car_collision_mesh.ct", "Driver{driver}_1.tex", "Driver{driver}_2.tex", "cp_{teamname}.tex" };
	string filePartialNames[] = { "Wheel_Front", "Wheel_Rear", "Helmet", "Cockpit", "Car", "collision_mesh", "Driver", "Driver", "cp" };

	//Array of mesh and textures filenames
	string fileNames[9];

	// GP4's car mesh tables, per mesh type: front wheels, rear wheels, helmets, cockpits, cars
	DWORD b_LoadSingleMeshForAllCars = 0x0064428c;	// bool[5], one shared mesh for all cars
	DWORD arr_NLodsPerMeshType = 0x00644294;		// uint[5]
	DWORD arr_LodsPerMeshType = 0x006442a8;			// uint[5][5], LOD file per LOD level
	const int NUM_MESH_TYPES = 5;					// fixed in GP4.exe's data
	const int NUM_LODS = 5;
	const int MAX_LOD = NUM_LODS - 1;				// GP4 ships LOD files 0-4 per mesh type
	const int NUM_SHARED_MESH_TYPES = 4;			// cars are always individual

	// Readers, the fail-closed check that the tables are still there
	DWORD singleMeshRead = 0x00485f2b;			// CGP4Car::CGP4Car: mov al, [esi + b_LoadSingleMeshForAllCars]
	BYTE singleMeshReadBytes[] = { 0x8a, 0x86, 0x8c, 0x42, 0x64, 0x00 };
	DWORD numLodsRead = 0x00486fae;				// LoadCarRelatedMesh: mov ecx, [eax * 4 + arr_NLodsPerMeshType]
	BYTE numLodsReadBytes[] = { 0x8b, 0x0c, 0x85, 0x94, 0x42, 0x64, 0x00 };
	DWORD lodTableRead = 0x0048706a;			// LoadCarRelatedMesh: lea esi, [eax * 4 + arr_LodsPerMeshType]
	BYTE lodTableReadBytes[] = { 0x8d, 0x34, 0x85, 0xa8, 0x42, 0x64, 0x00 };

	// LOD table settings, only for the rows the INI sets (LODTable or LOD0Only); the others stay GP4's
	bool lodTableSet[NUM_MESH_TYPES] = {};
	DWORD lodTable[NUM_MESH_TYPES][NUM_LODS] = {};
	DWORD numLods[NUM_MESH_TYPES] = {};

	// LoadCarRelatedMesh: call sprintf, GP4's mesh file name (CARS\ + arr_MeshFileNames[type] + .gp4)
	DWORD genericMeshName = 0x00487107;			// sprintf(out, format, lod)
	DWORD individualMeshName = 0x00487085;		// sprintf(out, format, teamName, car, lod), then GP4's default car if missing
	const SIZE_T MESH_FILE_NAME_SIZE = 1024;	// LoadCarRelatedMesh's meshFileName256[1024]

	// sprintf's arguments (the hook's frame)
	const DWORD NAME_OUTPUT = 0x0;
	const DWORD NAME_FORMAT = 0x4;
	const DWORD GENERIC_LOD = 0x8;
	const DWORD INDIVIDUAL_TEAM_NAME = 0x8;
	const DWORD INDIVIDUAL_CAR = 0xc;
	const DWORD INDIVIDUAL_LOD = 0x10;

	// LoadCarRelatedMesh's arguments, above its 0x454 bytes of locals, 4 saved registers and the return address
	const DWORD LCRM_ARGS = 0x468;
	const DWORD LCRM_MESH_INDEX = 0x4;
	const DWORD LCRM_TEAM_INDEX = 0x8;
	const DWORD LCRM_NUM_ARGS = 4;

	// CGP4Car::CGP4Car's frame, above LoadCarRelatedMesh's arguments (individual path only: the per-car call)
	const DWORD CAR_CTOR_SAVED_ESI = 0x4;		// D3D_LoadCars' car slot, saved by the constructor
	const DWORD CAR_CTOR_DRIVER_NUMBER = 0x2e8;	// driverNumber argument (byte)
	const DWORD CAR_CTOR_TEAM_INDEX = 0x2fc;		// teamIndex argument
	const DWORD CAR_CTOR_FIRST_DRIVER_INDEX = 0x300;	// firstDriverIndex argument

	// CGP4Car::CGP4Car: call sprintf, GP4's texture names, then GetTextureIndex (base path cars\)
	DWORD cockpitTextureName = 0x00486b8b;		// sprintf(out, "cp_%s.tga", teamName)
	DWORD helmetTexture1Name = 0x00486c1b;		// sprintf(out, "Driver%d_1.tga", driverNumber), car loaded normally
	DWORD helmetTexture2Name = 0x00486c5c;		// sprintf(out, "Driver%d_2.tga", driverNumber or 18 for GP4's default car)
	const SIZE_T TEXTURE_FILE_NAME_SIZE = 512;	// the constructor's textureName[512]

	const DWORD TEXTURE_NAME_ARG = 0x8;			// teamName (cockpit), driver number (helmets)
	const DWORD TEXTURE_NAME_ARGS_SIZE = 3 * sizeof(DWORD);

	DWORD DAT_00a4d689 = 0x00a4d689;	// byte, LoadCarRelatedMesh: the car's LOD 0 fell back to GP4's default car (reset per car at 0x00485f22)

	DWORD arr_TeamNames = 0x00643ba8;				// string[32][11]
	const int NUM_TEAM_NAMES = 11;					// fixed in GP4.exe's data
	const DWORD TEAM_NAME_SIZE = 0x20;

	// CGP4Car::CGP4Car: push <collision mesh name>, then OpenFile(name, "rb")
	DWORD collisionMeshName = 0x00485feb;
	DWORD collisionMeshNameJumpBack = 0x00485ff0;
	BYTE collisionMeshNameBytes[] = { 0x68, 0x44, 0x4e, 0x64, 0x00 };	// push s_CARS\CAR_COLLISION_MESH.CT
	DWORD s_CARS_CAR_COLLISION_MESH_CT = 0x00644e44;
	const DWORD COLLISION_NAME_ARGS_SIZE = sizeof(DWORD);			// GP4's push "rb", above the constructor's frame

	// Cockpit mirror (CGP4Car::CGP4Car)
	DWORD genericCockpitMirror = 0x00485e55;		// mov ecx, [ptr_CGP4Cockpit], before GetMirrorRenderTexture
	DWORD genericCockpitMirrorJumpBack = 0x00485e5b;
	DWORD genericCockpitMirrorSkip = 0x00485e90;	// after SetTextureSlot?, GP4's own skip target
	BYTE genericCockpitMirrorBytes[] = { 0x8b, 0x0d, 0xc8, 0xfc, 0xa4, 0x00 };

	DWORD carMeshLoad = 0x00485f43;				// call LoadCarRelatedMesh, per car, individual mesh types
	DWORD carMeshLoadJumpBack = 0x00485f53;		// GP4's jmp target after the call
	DWORD carMeshLoadJmp = 0x00485f48;
	BYTE carMeshLoadJmpBytes[] = { 0xeb, 0x09 };	// jmp 0x00485f53

	DWORD ptr_ArrayGenericMeshes = 0x00a4d670;		// CGP4CarRelatedMeshContainer*[5], shared mesh per type (null if individual)
	DWORD renderTextureManager = 0x00a51f9c;

	// CGP4CarRelatedMeshContainer fields
	const DWORD MESH_CONTAINER_LOD0_MESH = 0x4;		// cgp4meshLodsArray_0x4[0]
	const DWORD MESH_CONTAINER_MIRROR_SLOT = 0x58;	// swapTextureIndices_0x54[0].texture2Index_0x4

	//Function Addresses
	DWORD LoadCarRelatedMesh = 0x00486f60;

	//Function Pointers
	typedef int(__thiscall* GetMirrorRenderTextureType)(BYTE*);
	typedef int(__thiscall* GetRenderTextureIndexType)(BYTE*, int);
	const GetMirrorRenderTextureType GetMirrorRenderTextureFunc = (GetMirrorRenderTextureType)0x00470d70;	// CGP4Cockpit::GetMirrorRenderTexture
	const GetRenderTextureIndexType GetRenderTextureIndexFunc = (GetRenderTextureIndexType)0x0045e770;	// RenderTextureManager::GetRenderTextureIndex?

	// The name GP4's check needs: meshes as they are; textures under CARS\, .tga as .tex (GP4 loads the .tex)
	static string checkName(int asset, const string& path)
	{
		if (asset <= ASSET_ID::COLLISION_MESH)
			return path;

		string name = path;
		size_t extension = name.find(".tga");

		if (extension != string::npos)
			name.replace(extension, 4, ".tex");

		return MemUtils::addressToPtr<char>(s_CARS) + name;
	}

	// cars folder (meshes, collision mesh) + pattern with variables + .gp4 (meshes)
	static string assetPath(int asset, const string& pattern, const map<string, string>& vars)
	{
		string path = asset <= ASSET_ID::COLLISION_MESH ? MemUtils::addressToPtr<char>(s_CARS) : "";

		path += replaceVariables(pattern, vars);

		if (asset <= ASSET_ID::CARS)
			path += MemUtils::addressToPtr<char>(s_gp4);

		return path;
	}

	// After GP4's sprintf: GP4++'s name if its file exists, else with the fallback track, else GP4's own
	static void assetFileName(char* gp4Name, int asset, map<string, string>& vars, SIZE_T bufferSize)
	{
		if (asset < 0 || asset >= NUM_ASSETS || fileNames[asset] == defaultFileNames[asset])
			return;

		int trackIndex = MemUtils::addressToValue<int>(g_selectedTrackIndex);

		vars["track"] = to_string(trackIndex + 1);
		string path = assetPath(asset, fileNames[asset], vars);
		OutputGP4PPDebugString(path);

		if (assetFileMissing(checkName(asset, path)))
		{
			string fallback;

			if (trackIndex >= 0 && trackIndex < (int)tracks[asset].size())
			{
				vars["track"] = to_string(tracks[asset][trackIndex]);
				fallback = assetPath(asset, fileNames[asset], vars);
			}

			// Only a different file: without {track} it's the same name
			if (!fallback.empty() && fallback != path)
			{
				OutputGP4PPDebugString("Reverting to default track [" + fallback + "]");
				path = assetFileMissing(checkName(asset, fallback)) ? "" : fallback;
			}
			else
			{
				path = "";
			}
		}

		if (path.empty())
		{
			OutputGP4PPDebugString("Reverting to GP4's file name [" + string(gp4Name) + "]");
			return;
		}

		if (path.size() >= bufferSize)
		{
			OutputGP4PPDebugString("File name too long, GP4's kept [" + path + "]");
			return;
		}

		memcpy(gp4Name, path.c_str(), path.size() + 1);
	}

	static void __cdecl genericMeshFileName(BYTE* frame)
	{
		char* out = MemUtils::field<char*>(frame, NAME_OUTPUT);
		int lod = MemUtils::field<int>(frame, GENERIC_LOD);

		// GP4's own name first
		GP4SprintfFunc(out, MemUtils::field<char*>(frame, NAME_FORMAT), lod);

		BYTE* args = frame + 3 * sizeof(DWORD) + LCRM_ARGS;

		map<string, string> vars;
		vars["lod"] = to_string(lod);

		assetFileName(out, MemUtils::field<int>(args, LCRM_MESH_INDEX), vars, MESH_FILE_NAME_SIZE);
	}

	static void __cdecl individualMeshFileName(BYTE* frame)
	{
		char* out = MemUtils::field<char*>(frame, NAME_OUTPUT);
		char* teamName = MemUtils::field<char*>(frame, INDIVIDUAL_TEAM_NAME);
		int car = MemUtils::field<int>(frame, INDIVIDUAL_CAR);
		int lod = MemUtils::field<int>(frame, INDIVIDUAL_LOD);

		// GP4's own name first
		GP4SprintfFunc(out, MemUtils::field<char*>(frame, NAME_FORMAT), teamName, car, lod);

		BYTE* args = frame + 5 * sizeof(DWORD) + LCRM_ARGS;
		BYTE* carCtor = args + LCRM_NUM_ARGS * sizeof(DWORD);

		map<string, string> vars;
		vars["teamname"] = teamName;
		vars["car"] = to_string(car);
		vars["lod"] = to_string(lod);
		vars["team"] = to_string(MemUtils::field<int>(args, LCRM_TEAM_INDEX) + 1);
		vars["driver"] = to_string(MemUtils::field<BYTE>(carCtor, CAR_CTOR_DRIVER_NUMBER));
		vars["driverindex"] = to_string(MemUtils::field<int>(carCtor, CAR_CTOR_SAVED_ESI) + 1);

		assetFileName(out, MemUtils::field<int>(args, LCRM_MESH_INDEX), vars, MESH_FILE_NAME_SIZE);
	}

	// Called in place of GP4's call sprintf: [esp + 4] is sprintf's arguments
	__declspec(naked) void genericMeshFileNameHook()
	{
		__asm
		{
			lea eax, [esp + 4]
			push eax
			call genericMeshFileName
			add esp, 4
			ret
		}
	}

	__declspec(naked) void individualMeshFileNameHook()
	{
		__asm
		{
			lea eax, [esp + 4]
			push eax
			call individualMeshFileName
			add esp, 4
			ret
		}
	}

	// Variables shared by the car's textures and collision mesh, from the constructor's frame
	static map<string, string> carVariables(BYTE* carCtor)
	{
		map<string, string> vars;
		vars["car"] = to_string(MemUtils::field<int>(carCtor, CAR_CTOR_FIRST_DRIVER_INDEX) + 1);
		vars["team"] = to_string(MemUtils::field<int>(carCtor, CAR_CTOR_TEAM_INDEX) + 1);
		vars["driverindex"] = to_string(MemUtils::field<int>(carCtor, CAR_CTOR_SAVED_ESI) + 1);
		return vars;
	}

	static void __cdecl cockpitTextureFileName(BYTE* frame)
	{
		char* out = MemUtils::field<char*>(frame, NAME_OUTPUT);
		char* teamName = MemUtils::field<char*>(frame, TEXTURE_NAME_ARG);

		// GP4's own name first
		GP4SprintfFunc(out, MemUtils::field<char*>(frame, NAME_FORMAT), teamName);

		BYTE* carCtor = frame + TEXTURE_NAME_ARGS_SIZE;

		map<string, string> vars = carVariables(carCtor);
		vars["teamname"] = teamName;
		vars["driver"] = to_string(MemUtils::field<BYTE>(carCtor, CAR_CTOR_DRIVER_NUMBER));

		assetFileName(out, COCKPIT_TEX, vars, TEXTURE_FILE_NAME_SIZE);
	}

	static void helmetTextureFileName(BYTE* frame, int asset)
	{
		char* out = MemUtils::field<char*>(frame, NAME_OUTPUT);
		int driver = MemUtils::field<int>(frame, TEXTURE_NAME_ARG);	// GP4's: the driver's, or 18 for the default car

		// GP4's own name first
		GP4SprintfFunc(out, MemUtils::field<char*>(frame, NAME_FORMAT), driver);

		// GP4's default car: GP4's default helmets (Driver18), like helmet 1's own call
		if (MemUtils::addressToValue<BYTE>(DAT_00a4d689) != 0)
			return;

		BYTE* carCtor = frame + TEXTURE_NAME_ARGS_SIZE;
		int teamIndex = MemUtils::field<int>(carCtor, CAR_CTOR_TEAM_INDEX);

		// Only for a team in GP4's table: otherwise GP4's name
		if (teamIndex < 0 || teamIndex >= NUM_TEAM_NAMES)
			return;

		map<string, string> vars = carVariables(carCtor);
		vars["teamname"] = MemUtils::addressToPtr<char>(arr_TeamNames + teamIndex * TEAM_NAME_SIZE);
		vars["driver"] = to_string(driver);

		assetFileName(out, asset, vars, TEXTURE_FILE_NAME_SIZE);
	}

	static void __cdecl helmetTexture1FileName(BYTE* frame) { helmetTextureFileName(frame, HELMET_1); }
	static void __cdecl helmetTexture2FileName(BYTE* frame) { helmetTextureFileName(frame, HELMET_2); }

	// Called in place of GP4's call sprintf: [esp + 4] is sprintf's arguments
	__declspec(naked) void cockpitTextureFileNameHook()
	{
		__asm
		{
			lea eax, [esp + 4]
			push eax
			call cockpitTextureFileName
			add esp, 4
			ret
		}
	}

	__declspec(naked) void helmetTexture1FileNameHook()
	{
		__asm
		{
			lea eax, [esp + 4]
			push eax
			call helmetTexture1FileName
			add esp, 4
			ret
		}
	}

	__declspec(naked) void helmetTexture2FileNameHook()
	{
		__asm
		{
			lea eax, [esp + 4]
			push eax
			call helmetTexture2FileName
			add esp, 4
			ret
		}
	}

	// GP4's mirror texture for a cockpit mesh (0x00485e55 - 0x00485e8b), for a car's own cockpit
	static void __cdecl applyCockpitMirror(BYTE* meshContainer)
	{
		if (meshContainer == NULL)
			return;

		int renderTexture = GetMirrorRenderTextureFunc(MemUtils::addressToValue<BYTE*>(ptr_CGP4Cockpit));
		if (renderTexture == -1)
			return;

		int textureIndex = GetRenderTextureIndexFunc(MemUtils::addressToValue<BYTE*>(renderTextureManager), renderTexture);
		if (textureIndex == -1)
			return;

		int slot = MemUtils::field<int>(meshContainer, MESH_CONTAINER_MIRROR_SLOT);
		if (slot == -1)
			return;

		SetTextureSlotFunc(MemUtils::field<BYTE*>(meshContainer, MESH_CONTAINER_LOD0_MESH), slot, textureIndex, true);
	}

	// No shared cockpit (individual cockpits): skip GP4's mirror block instead of reading the null mesh
	__declspec(naked) void genericCockpitMirrorHook()
	{
		__asm
		{
			mov ecx, ptr_ArrayGenericMeshes
			cmp dword ptr [ecx + 0xc], 0		// [COCKPITS]
			je noGenericCockpit

			mov ecx, ptr_CGP4Cockpit
			mov ecx, dword ptr [ecx]			// original: mov ecx, [ptr_CGP4Cockpit]
			jmp genericCockpitMirrorJumpBack

		noGenericCockpit:
			jmp genericCockpitMirrorSkip
		}
	}

	// Per car, individual mesh types: GP4's load, then the mirror on the car's own cockpit
	__declspec(naked) void carMeshLoadHook()
	{
		__asm
		{
			call LoadCarRelatedMesh				// original, GP4's arguments (__thiscall, RET 0x10)

			cmp esi, 3							// mesh type: COCKPITS
			jne done
			push dword ptr [edi]				// the car's CGP4CarRelatedMeshContainer*
			call applyCockpitMirror
			add esp, 4

		done:
			jmp carMeshLoadJumpBack
		}
	}

	// OpenFile's name: GP4++'s if its file exists, else with the fallback track, else GP4's own
	static char collisionMeshFileNameBuffer[MAX_PATH];

	static const char* __cdecl collisionMeshFileName(BYTE* frame)
	{
		const char* gp4Name = MemUtils::addressToPtr<char>(s_CARS_CAR_COLLISION_MESH_CT);

		BYTE* carCtor = frame + COLLISION_NAME_ARGS_SIZE;
		int teamIndex = MemUtils::field<int>(carCtor, CAR_CTOR_TEAM_INDEX);

		// Only for a team in GP4's table, and a GP4 name that fits: otherwise GP4's name
		if (teamIndex < 0 || teamIndex >= NUM_TEAM_NAMES || strcpy_s(collisionMeshFileNameBuffer, gp4Name) != 0)
			return gp4Name;

		map<string, string> vars = carVariables(carCtor);
		vars["teamname"] = MemUtils::addressToPtr<char>(arr_TeamNames + teamIndex * TEAM_NAME_SIZE);
		vars["driver"] = to_string(MemUtils::field<BYTE>(carCtor, CAR_CTOR_DRIVER_NUMBER));

		assetFileName(collisionMeshFileNameBuffer, COLLISION_MESH, vars, sizeof(collisionMeshFileNameBuffer));

		return collisionMeshFileNameBuffer;
	}

	// In place of GP4's push <name>: pushes the name to use
	__declspec(naked) void collisionMeshFileNameHook()
	{
		__asm
		{
			mov eax, esp
			push eax					// GP4's frame: push "rb", then the constructor's
			call collisionMeshFileName
			add esp, 4
			push eax					// OpenFile's name
			jmp collisionMeshNameJumpBack
		}
	}

	void LoadSettings(IniFile iniSettings)
	{
		//Utility string builders
		ostringstream messageBuilder;
		ostringstream fileNameBuilder;

		// Track Folders
		try
		{
			trackFolders = iniSettings["Settings"]["TrackFolders"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Track Folders : " + string(trackFolders ? "Enabled" : "Disabled"));

		for (int assetIndex = 0; assetIndex < 9; assetIndex++)
		{

			if (assetIndex < 4)
			{
				try
				{
					individualMeshesEnabled[assetIndex] = iniSettings["IndividualMeshes"][assetIDs[assetIndex]].getAs<bool>();
				}
				catch (exception ex) {}

				OutputGP4PPDebugString("Individual " + assetNames[assetIndex] + ": " + (individualMeshesEnabled[assetIndex] ? "Enabled" : "Disabled"));
			}

			if (assetIndex < 5)
			{
				//Check if LOD 0 Only is enabled
				try
				{
					lod0Only[assetIndex] = iniSettings[assetIDs[assetIndex]]["LOD0Only"].getAs<bool>();
				}
				catch (exception ex) {}

				OutputGP4PPDebugString("LOD 0 Only " + assetNames[assetIndex] + ": " + (lod0Only[assetIndex] ? "Enabled" : "Disabled"));

				vector<int> lodEntries;

				//If not LOD 0 Only, read LOD Table
				if (!lod0Only[assetIndex])
				{
					try
					{
						lodEntries = iniSettings["LODTable"][assetIDs[assetIndex]].getVectorAs<int>();
					}
					catch (exception ex) {}
				}

				// LOD 0 Only: GP4's single LOD row (0, 0, 0, 0, 0); no entries: GP4's own row
				lodTableSet[assetIndex] = lod0Only[assetIndex] || !lodEntries.empty();

				// Only LOD files GP4 has (0-4): otherwise GP4's own row
				for (int lodIndex = 0; lodTableSet[assetIndex] && lodIndex < NUM_LODS && lodIndex < (int)lodEntries.size(); lodIndex++)
				{
					if (lodEntries[lodIndex] < 0 || lodEntries[lodIndex] > MAX_LOD)
					{
						lodTableSet[assetIndex] = false;

						OutputGP4PPDebugString("LOD Table for " + assetNames[assetIndex] + ": invalid entry " + to_string(lodEntries[lodIndex]) + " (0-" + to_string(MAX_LOD) + "), GP4's kept");
					}
				}

				if (lodTableSet[assetIndex])
				{
					messageBuilder.str(string());
					messageBuilder << "LOD Table for " + assetNames[assetIndex] + ": ";

					for (int lodIndex = 0; lodIndex < NUM_LODS; lodIndex++)
					{
						lodTable[assetIndex][lodIndex] = lodIndex < (int)lodEntries.size() ? lodEntries[lodIndex] : 0;

						messageBuilder << (lodIndex > 0 ? ", " : "") << lodTable[assetIndex][lodIndex];
					}

					if (lodEntries.size() > NUM_LODS)
						messageBuilder << " (only the first " << NUM_LODS << " used)";

					OutputGP4PPDebugString(messageBuilder.str());

					//Calculate LODs per Mesh: LOD 0, then each following non-zero entry
					for (numLods[assetIndex] = 1; numLods[assetIndex] < NUM_LODS && lodTable[assetIndex][numLods[assetIndex]] > 0; numLods[assetIndex]++);

					OutputGP4PPDebugString("Number LODs for " + assetNames[assetIndex] + ": " + to_string(numLods[assetIndex]));
				}
				else if (lodEntries.empty())
				{
					OutputGP4PPDebugString("LOD Table for " + assetNames[assetIndex] + ": GP4's");
				}
			}

			//Check if AutoName
			bool autoName = false;

			try
			{
				autoName = iniSettings[assetIDs[assetIndex]]["AutoName"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("AutoName " + assetNames[assetIndex] + ": " + (autoName ? "Enabled" : "Disabled"));

			//Check if per Team
			try
			{
				perTeam[assetIndex] = iniSettings[assetIDs[assetIndex]]["PerTeam"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("Per Team " + assetNames[assetIndex] + ": " + (perTeam[assetIndex] ? "Enabled" : "Disabled"));

			//Check if per Driver
			try
			{
				perDriver[assetIndex] = iniSettings[assetIDs[assetIndex]]["PerDriver"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("Per Driver " + assetNames[assetIndex] + ": " + (perDriver[assetIndex] ? "Enabled" : "Disabled"));

			//Check if per Track
			try
			{
				perTrack[assetIndex] = iniSettings[assetIDs[assetIndex]]["PerTrack"].getAs<bool>();
			}
			catch (exception ex) {}

			OutputGP4PPDebugString("Per Track " + assetNames[assetIndex] + ": " + (perTrack[assetIndex] ? "Enabled" : "Disabled"));

			//Load Track Table
			try
			{
				tracks[assetIndex] = iniSettings[assetIDs[assetIndex]]["Tracks"].getVectorAs<int>();
			}
			catch (exception ex) {}

			// Compute file name
			if (autoName)
			{
				fileNameBuilder.str(string());

				if (perTrack[assetIndex] && trackFolders)
				{
					fileNameBuilder << "Track{track}\\";
				}

				if (assetIndex < ASSET_ID::HELMET_1)
				{

					fileNameBuilder << "car_";

					if (individualMeshesEnabled[assetIndex] && (perTeam[assetIndex] || perDriver[assetIndex]))
					{
						fileNameBuilder << "{teamname}_";
					}

					fileNameBuilder << filePartialNames[assetIndex];

					if (perDriver[assetIndex] && individualMeshesEnabled[assetIndex])
					{
						fileNameBuilder << "{car}";
					}

					if (assetIndex > ASSET_ID::REAR_WHEELS && assetIndex < ASSET_ID::CARS)
					{
						fileNameBuilder << "_0{lod}";
					}
					else if (assetIndex < ASSET_ID::COLLISION_MESH)
					{
						fileNameBuilder << "_LOD_{lod}";
					}

					if (perTrack[assetIndex] && !trackFolders)
					{
						fileNameBuilder << "_track_{track}";
					}

					if (assetIndex == ASSET_ID::COLLISION_MESH)
					{
						fileNameBuilder << ".ct";
					}
				}
				else
				{
					fileNameBuilder << filePartialNames[assetIndex];

					if (perDriver[assetIndex])
					{
						fileNameBuilder << "{driver}";
					}
					if (perTeam[assetIndex])
					{
						fileNameBuilder << "_{teamname}";
					}
					if (perTrack[assetIndex] && !trackFolders)
					{
						fileNameBuilder << "_track_{track}";
					}
					if (assetIndex < ASSET_ID::COCKPIT_TEX)
					{
						fileNameBuilder << "_" << assetIndex - (ASSET_ID::HELMET_1 - 1);
					}
					fileNameBuilder << ".tex";
				}

				fileNames[assetIndex] = fileNameBuilder.str().c_str();

				OutputGP4PPDebugString("File name computed for " + assetNames[assetIndex] + ": " + fileNames[assetIndex]);
			}
			else //If not, load the specified file name
			{
				string key = "FileName";
				if (assetIndex == ASSET_ID::HELMET_1)
				{
					key += "1";
				}
				else if (assetIndex == ASSET_ID::HELMET_2)
				{
					key += "2";
				}
				try
				{
					fileNames[assetIndex] = iniSettings[assetIDs[assetIndex]][key].getAs<string>();
				}
				catch (exception ex) {}

				OutputGP4PPDebugString("File name loaded for " + assetNames[assetIndex] + ": " + fileNames[assetIndex]);
			}

			//Fall back to default name
			if (fileNames[assetIndex].empty())
			{
				fileNames[assetIndex] = defaultFileNames[assetIndex];

				OutputGP4PPDebugString("Reverting to default file name for " + assetNames[assetIndex] + ": " + fileNames[assetIndex]);
			}

		}
	}

	void DefaultSettings()
	{
		//Fall back to default names for all assets
		for (int assetIndex = 0; assetIndex < 9; assetIndex++)
		{
			fileNames[assetIndex] = defaultFileNames[assetIndex];

			OutputGP4PPDebugString("Using default file name for " + assetNames[assetIndex] + ": " + fileNames[assetIndex]);

		}
	}

	void ApplyPatches()
	{

		//fill track tables if necessary
		for (int assetIndex = 0; assetIndex < NUM_ASSETS; assetIndex++)
		{
			if (tracks[assetIndex].empty())
			{
				tracks[assetIndex] = defaultTracks;
			}
			if (tracks[assetIndex].size() < 17)
			{
				for (int i = tracks[assetIndex].size(); tracks[assetIndex].size() < 17; i++)
				{
					tracks[assetIndex].push_back(1);
				}
			}
		}

		// GP4's car mesh tables: only the types the settings change
		bool tablesNeeded = false;
		for (int meshType = 0; meshType < NUM_MESH_TYPES; meshType++)
			tablesNeeded = tablesNeeded || lodTableSet[meshType] || (meshType < NUM_SHARED_MESH_TYPES && individualMeshesEnabled[meshType]);

		bool tablesApplied = false;

		if (tablesNeeded)
		{
			tablesApplied = MemUtils::bytesMatch(singleMeshRead, singleMeshReadBytes)
				&& MemUtils::bytesMatch(numLodsRead, numLodsReadBytes)
				&& MemUtils::bytesMatch(lodTableRead, lodTableReadBytes);

			if (tablesApplied)
			{
				for (int meshType = 0; meshType < NUM_MESH_TYPES; meshType++)
				{
					if (meshType < NUM_SHARED_MESH_TYPES && individualMeshesEnabled[meshType])
						MemUtils::patchValue(b_LoadSingleMeshForAllCars + meshType, false);

					if (lodTableSet[meshType])
					{
						MemUtils::patchValue(arr_NLodsPerMeshType + meshType * sizeof(DWORD), numLods[meshType]);
						MemUtils::patchValue(arr_LodsPerMeshType + meshType * NUM_LODS * sizeof(DWORD), lodTable[meshType]);
					}
				}
			}

			OutputGP4PPDebugString("Car Mesh Tables patch : " + string(tablesApplied ? "Applied" : "Not applied"));
		}

		// Cockpit mirrors: only with individual cockpits, where GP4 has no shared cockpit
		if (individualMeshesEnabled[COCKPITS] && tablesApplied)
		{
			bool mirrorCode = MemUtils::bytesMatch(genericCockpitMirror, genericCockpitMirrorBytes)
				&& MemUtils::isCallTo(carMeshLoad, LoadCarRelatedMesh)
				&& MemUtils::bytesMatch(carMeshLoadJmp, carMeshLoadJmpBytes);

			if (mirrorCode)
			{
				MemUtils::rerouteFunction(genericCockpitMirror, PtrToUlong(genericCockpitMirrorHook), 6, VAR_NAME(genericCockpitMirrorHook));
				MemUtils::rerouteFunction(carMeshLoad, PtrToUlong(carMeshLoadHook), VAR_NAME(carMeshLoadHook));
			}

			OutputGP4PPDebugString("Cockpit Mirrors patch : " + string(mirrorCode ? "Applied" : "Not applied"));
		}

		// Mesh file names: only for the types whose name isn't GP4's
		bool genericNames = false, individualNames = false;
		for (int meshType = 0; meshType <= CARS; meshType++)
		{
			bool custom = fileNames[meshType] != defaultFileNames[meshType];
			genericNames = genericNames || (custom && meshType < NUM_SHARED_MESH_TYPES);
			individualNames = individualNames || custom;
		}

		if (genericNames)
		{
			bool nameCall = MemUtils::isCallTo(genericMeshName, GP4Sprintf);
			if (nameCall)
				MemUtils::injectFunctionCall(genericMeshName, PtrToUlong(genericMeshFileNameHook), VAR_NAME(genericMeshFileNameHook));
			OutputGP4PPDebugString("Generic Mesh File Names patch : " + string(nameCall ? "Applied" : "Not applied"));
		}

		if (individualNames)
		{
			bool nameCall = MemUtils::isCallTo(individualMeshName, GP4Sprintf);
			if (nameCall)
				MemUtils::injectFunctionCall(individualMeshName, PtrToUlong(individualMeshFileNameHook), VAR_NAME(individualMeshFileNameHook));
			OutputGP4PPDebugString("Individual Mesh File Names patch : " + string(nameCall ? "Applied" : "Not applied"));
		}

		// Texture file names: only those that aren't GP4's
		struct NameHook { DWORD site; DWORD hook; int asset; const char* name; };
		const NameHook textureNames[] = {
			{ cockpitTextureName, PtrToUlong(cockpitTextureFileNameHook), COCKPIT_TEX, "Cockpit Texture" },
			{ helmetTexture1Name, PtrToUlong(helmetTexture1FileNameHook), HELMET_1, "Helmet Texture 1" },
			{ helmetTexture2Name, PtrToUlong(helmetTexture2FileNameHook), HELMET_2, "Helmet Texture 2" } };

		for (const NameHook& name : textureNames)
		{
			if (fileNames[name.asset] == defaultFileNames[name.asset])
				continue;

			bool nameCall = MemUtils::isCallTo(name.site, GP4Sprintf);
			if (nameCall)
				MemUtils::injectFunctionCall(name.site, name.hook, string(name.name) + " name");
			OutputGP4PPDebugString(string(name.name) + " File Name patch : " + (nameCall ? "Applied" : "Not applied"));
		}

		// Collision mesh file name: only if it isn't GP4's
		if (fileNames[COLLISION_MESH] != defaultFileNames[COLLISION_MESH])
		{
			bool namePush = MemUtils::bytesMatch(collisionMeshName, collisionMeshNameBytes);
			if (namePush)
				MemUtils::rerouteFunction(collisionMeshName, PtrToUlong(collisionMeshFileNameHook), VAR_NAME(collisionMeshFileNameHook));
			OutputGP4PPDebugString("Collision Mesh File Name patch : " + string(namePush ? "Applied" : "Not applied"));
		}
	};
};