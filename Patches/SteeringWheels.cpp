#include "SteeringWheels.h"
#include "General.h"
#include "../Utils/Helpers.h"
#include "../Utils/D3DTypes.h"
#include "../Utils/Tweaker.h"
#include "../Utils/BGRA.h"
#include "../GP4MemLib/GP4MemLib.h"
#include "../IniLib/IniLib.h"
#include <algorithm>
#include <cmath>
#include <functional>
#include <vector>

using namespace std;
using namespace GP4MemLib;
using namespace IniLib;
using namespace GP4PP;

// Per-team or per-car steering wheels, for both the external wheels drawn on every car and the
// in-cockpit steering wheel mesh, and per-team or per-car cockpit dashes. Everything runs per
// car: the asset name decides whether teammates share a steering wheel or dash or not.
//
// Concept and reverse engineering from the ZaZ GP4 Tools proof of concept (Ronald Plukker).
//
// External wheels: GP4 draws all external steering wheels in one batch with the single
// "stwheel.tga" texture. A car whose CGP4Car + 0xd0 holds a texture index instead of -1 is
// drawn separately, with that texture bound to stage 1. Per-car textures are loaded right
// after GP4 loads the vanilla one, CGP4Car + 0xd0 is set for the duration of the external
// steering wheel renderer only, and just before each separate draw a texture that is ours is
// moved from stage 1 to stage 0, where the visible steering wheel texture lives.
//
// 3D external wheels ([ExternalCockpits] UseCockpitWheel): the cockpit steering wheel mesh is drawn on every car that
// would get a flat external wheel, with only its static objects and the car's rev lights, flag lights, gear, water temperature, fuel,
// position, lap, lap time, speed, driver status, warning and pit lights shown, and GP4's flat wheel is
// skipped for those cars. Each car uses the cockpit steering wheel it gets in the cockpit view,
// scaled by WheelScale. The meshes are shared with the cockpit, so the placement of the
// selected one is restored after the draw.
//
// Cockpit wheel and dash: the cockpit draws the meshes at CGP4Cockpit + 0xd8c (wheel) and
// CGP4Cockpit + 0xd88 (dash). Per-car meshes are loaded right after the vanilla cockpit meshes,
// one per distinct file, and before each cockpit update the dash and wheel of the viewed car are
// selected, together with the 294 cockpit object mappings (displays, lights, buttons) that point
// into them. The mappings depend on both meshes, so there is one per dash and wheel combination.
// Everything is restored and freed before the cockpit is destroyed.
//
// The cockpit is loaded before the cars are created, so the team and car of each car slot are
// calculated the same way D3D_LoadCars assigns them, rather than read from the cars.

namespace SteeringWheels
{
	// Settings of one steering wheel or dash asset, read from its own ini section
	struct AssetSettings
	{
		string section;
		string name;
		string perTeamFileName;
		string perDriverFileName;
		bool perTeam;
		bool perDriver;
		bool autoName;
		string fileName;
		bool enabled;
	};

	// Settings variables
	AssetSettings externalSettings = { "ExternalSteeringWheels", "External Steering Wheels", "stwheel_{teamname}.tga", "stwheel_{teamname}_car{car}.tga", false, false, true, "", false };
	AssetSettings cockpitSettings = { "CockpitSteeringWheels", "Cockpit Steering Wheels", "cockpits\\{teamname}\\cockpit_wheel.gp4", "cockpits\\{teamname}_car{car}\\cockpit_wheel.gp4", false, false, true, "", false };
	AssetSettings dashSettings = { "CockpitDashes", "Cockpit Dashes", "cockpits\\{teamname}\\cockpit_dash.gp4", "cockpits\\{teamname}_car{car}\\cockpit_dash.gp4", false, false, true, "", false };
	const string EXTERNAL_COCKPIT_SECTION = "ExternalCockpits";	// [ExternalCockpits] in GP4PP.ini, [ExternalCockpits<n>] in its Ini
	const string EXTERNAL_COCKPIT_NAME = "External Cockpits";	// for the log
	bool useCockpitMesh = false;			// [ExternalCockpits] UseCockpitWheel (GP4++ 2.3: [ExternalSteeringWheels] UseCockpitMesh)
	const float DEFAULT_COCKPIT_MESH_SCALE = 0.7f;
	float cockpitMeshScale = DEFAULT_COCKPIT_MESH_SCALE;	// [ExternalCockpits] WheelScale (GP4++ 2.3: [ExternalSteeringWheels] CockpitMeshScale)
	bool externalLcd = false;				// [ExternalCockpits] ShowLCD: LCD on the viewed car's external wheel, flat or 3D
	bool useCockpitDash = false;			// [ExternalCockpits] UseCockpitDash: the car's cockpit dash with its 3D external wheel
	float cockpitDashScale = DEFAULT_COCKPIT_MESH_SCALE;	// [ExternalCockpits] DashScale: the external dash mesh's own scale, WheelScale when missing or 0 or less
	bool advancedCarShader = false;			// [CockpitSteeringWheels] AdvancedCarShader: unlit objects on the advanced car shader, lit ones and the LCD on the cockpit shader
	bool advancedCarShaderPatched = false;
	bool glovesPosition = false;			// [ExternalCockpits] GlovesPosition: per-car glove and wrist offsets on the external wheels, flat or 3D
	bool cockpitDashPosition = false;		// [ExternalCockpits] DashPosition: per-car external dash positions
	IniFile externalCockpitIni;				// [ExternalCockpits] Ini: [ExternalCockpits<n>] per car, read once the car count is known
	bool lcdTextDepthPatched = false;
	bool externalLcdPass = false;			// CGP4LCD::Draw runs for the external wheel
	BYTE* externalLcdCar = NULL;			// car data the external wheel's LCD was last drawn for
	bool pitMenuKeepInputs = false;
	bool lcdTextZEnablePatched = false;
	bool lcdTextFlushPatched = false;
	bool lcdTextSurfaceSet = false;			// lcdTextSurface is where the text goes during our pass
	bool lcdTextDepthTest = false;			// the text of this pass is moved onto the surface and depth-tested
	float lcdTextSurface[3] = {};			// world point on the LCD surface, slightly towards the driver
	BYTE* lcdTextSurfaceMesh = NULL;		// mesh it was taken from, NULL for a flat wheel
	bool lcdTextSurfaceIsLcd = false;		// the surface is an LCD object (the wheel's or the dash's): always used, however far from the origin plane
	vector<BYTE*> lcdTextDepthLogged;
	vector<BYTE*> lcdTextSurfaceLogged;		// meshes whose external LCD text surface was logged
	AssetSettings lcdSettings = { "CockpitLCD", "Cockpit LCD", "{teamname}\\{language}.pos", "{teamname}_car{car}\\{language}.pos", false, false, true, "", false };
	bool lcdPerWheel = false;
	bool alwaysShowLcd = false;
	BGRA lcdColour = { 0, 0, 0, 0 };		// GP4's own: black
	float lcdScale = 1.0f;					// multiplier on GP4's LCD text scale
	const int GP4_LCD_FONT_SIZE = 16;
	const int GP4_LCD_FONT_WEIGHT = 700;
	const int GP4_MAX_LCD_FONT_SIZE = 23;	// without the glyph page fix
	const int MAX_LCD_FONT_SIZE = 32;		// with it: 4 pages of (256 / size)^2 glyphs, 8x cells within the 256 px DIB
	int lcdFontSize = GP4_LCD_FONT_SIZE;
	int lcdFontWeight = GP4_LCD_FONT_WEIGHT;
	bool lcdIndividual = false;
	IniFile lcdIni;							// per-car sections, read once the car count is known
	vector<DWORD> lcdCarColours;
	vector<float> lcdCarScales;
	bool lcdColourPatched = false;
	bool lcdScalePatched = false;
	bool lcdFontPatched = false;
	string lcdFontFile;
	string lcdFontFace;
	bool lcdCustomFont = false;				// FontFile registered and FontFace found
	bool glyphPagePatched = false;

	// Constants
	// Cockpit object slots: GP4's 294 cockpit object names (cockpitObjectNames, 0x006412f8), each at a fixed index, its slot, e.g.
	// 0x000 steering_wheel, 0x0d9 Gear_R, 0x107 LED01_off, 0x125 LCD. CGP4Cockpit::LoadMesh maps every slot to one mesh object:
	// the first object with that name (GetObjectIndexByName) in the dash, replaced by the wheel's when the wheel has the name too
	// (buildMapping does the same). The cockpit only ever shows and hides those mapped objects, one per slot. Every other object
	// (the dash body, other names, repeated names, a dash name the wheel took) keeps the drawn flag it was loaded with
	const int NUM_COCKPIT_OBJECTS = 0x126;
	const int VANILLA = -1;

	// Car and team counts, read from GP4's code by readCarCounts()
	int numCars = 0;
	int numTeams = 0;

	// Compare instruction closing the car creation loop of D3D_LoadCars: cmp ebx, <number of cars>
	DWORD carLoopCompare = 0x0048d80f;
	BYTE carLoopCompareBytes[] = { 0x83, 0xfb };

	// Clamp of GetCarDynamicData to the last car physics data entry: cmp eax, <number of entries - 1>
	DWORD dynamicDataClamp = 0x00408396;
	BYTE dynamicDataClampBytes[] = { 0x83, 0xf8 };

	// Target Addresses (call instructions whose target gets replaced)
	DWORD initCarSteeringWheelsCall = 0x0048d81e;
	DWORD renderCarSteeringWheelsCall = 0x0049b94a;
	DWORD individualWheelFlushCall = 0x0048ca3d;
	DWORD cockpitLoadMeshCall = 0x00495d51;
	DWORD cockpitUpdateCall = 0x0049d346;
	DWORD cockpitDestructorCall = 0x00498074;
	DWORD lcdDrawCall = 0x0049cfa6;
	DWORD lcdColourCall = 0x0047ac52;		// CGP4LCD::Draw: call SetFontColour?(0, 0)
	DWORD lcdScaleCall = 0x0047ac3a;		// CGP4LCD::Draw: call SetFontScale?(0, 4.8f, 0)
	DWORD lcdTextDrawCalls[] = { 0x0047dfbb, 0x0047dff2, 0x0047e048, 0x0047e080, 0x0047e0de, 0x0047e114 };	// GP4ScreenTextObject::Draw and DrawWithKey: call DrawTextW?(x, y, 0.01, ...)

	// Original bytes of the call instructions above, checked before patching
	BYTE initCarSteeringWheelsBytes[] = { 0xe8, 0x9d, 0xda, 0xff, 0xff };
	BYTE renderCarSteeringWheelsBytes[] = { 0xe8, 0x41, 0xfa, 0xfe, 0xff };
	BYTE individualWheelFlushBytes[] = { 0xe8, 0xfe, 0x09, 0xfc, 0xff };
	BYTE cockpitLoadMeshBytes[] = { 0xe8, 0xfa, 0x9a, 0xfd, 0xff };
	BYTE cockpitUpdateBytes[] = { 0xe8, 0xc5, 0x35, 0xfd, 0xff };
	BYTE cockpitDestructorBytes[] = { 0xe8, 0xc7, 0x74, 0xfd, 0xff };
	BYTE lcdDrawBytes[] = { 0xe8, 0x65, 0xdc, 0xfd, 0xff };
	BYTE lcdColourBytes[] = { 0xe8, 0x49, 0xcc, 0xff, 0xff };
	BYTE lcdScaleBytes[] = { 0xe8, 0x41, 0xcd, 0xff, 0xff };

	// LanguageData::CreateFonts: the LCD font (fonts_0x0[0]) calls, bitmap branch and the 6 TrueType language cases
	DWORD lcdBitmapFontCall = 0x00476602;	// CGP4Font::CGP4Font(device, "digital.tga", 700, 0xff000000)
	DWORD lcdTrueTypeFontCalls[] = { 0x00476862, 0x00476aee, 0x00476dda, 0x004770c2, 0x00477389, 0x0047764f };	// CGP4Font::Create(16, fonts, "dummy", "Arial", 'C', 700, 700, 0xff000000)

	// CGP4Font::Create: BuildGlyphPage?'s charCount is 0xff instead of glyphsPerPage, so page 0 takes chars 0..254 and,
	// from about size 24, writes past its texture (Ghidra notes B4). Pushing glyphsPerPage (already in edx) fixes it up to size 32
	DWORD glyphPageCharCountPush = 0x004725a0;
	BYTE glyphPageCharCountBytes[] = { 0x68, 0xff, 0x00, 0x00, 0x00 };		// push 0xff
	BYTE glyphPageCharCountPatch[] = { 0x52, 0x90, 0x90, 0x90, 0x90 };		// push edx

	// DrawCarSteeringWheels instructions replaced by a jump, for the gloves and arms of the 3D external wheels
	DWORD wheelIndexBlockAdd = 0x0048b4d3;		// add ecx, <offset of the last car's indices>, ecx = locked index buffer
	DWORD wheelVertexUnlock = 0x0048c32a;		// mov eax, [esi] - push esi - call [eax + 0x30], vertex buffer unlock
	BYTE wheelIndexBlockAddBytes[] = { 0x81, 0xc1 };
	BYTE wheelVertexUnlockBytes[] = { 0x8b, 0x06, 0x56, 0xff, 0x50, 0x30 };
	DWORD wheelVertexBlockAdd = 0x0048b4ce;		// add eax, <offset of the last car's vertices>, eax = locked vertex buffer
	BYTE wheelVertexBlockAddBytes[] = { 0x05 };

	// CGP4SteeringWheelShader::Render: call [edx + 0x94], SetTransform(D3DTS_TEXTURE1) of the light map, after push 0x11
	DWORD wheelLightMapTransformCall = 0x00460c81;
	BYTE wheelLightMapTransformBytes[] = { 0xff, 0x92, 0x94, 0x00, 0x00, 0x00 };
	BYTE wheelLightMapTransformArgs[] = { 0x6a, 0x11 };		// at the call - 5: push 0x11 - mov edx, [eax] - push eax

	// Jump Back Addresses
	DWORD wheelIndexBlockAddJumpBack = 0x0048b4d9;
	DWORD wheelVertexUnlockJumpBack = 0x0048c330;

	// Vars and Data Addresses
	DWORD arrCars = 0x00a51fd8;
	DWORD arrTeamNames = 0x00643ba8;
	DWORD quickLapsMode = 0x007c2e75;			// byte, non-zero in quick laps
	DWORD quickLapsCarTeams = 0x007c2b24;		// byte per car slot, team chosen in quick laps
	DWORD currentView = 0x00645950;				// 1-based
	DWORD viewCameraCar = 0x00a5110c;			// car index per view, indexed by currentView - 1
	DWORD carsFolder = 0x00644ee4;				// "CARS\"
	DWORD stWheelTextureBasePath = 0x00644ef8;	// ".\cars\"
	DWORD stWheelTextureIndex = 0x00644bbc;
	DWORD stWheelVertexBuffer = 0x00a4d698;
	DWORD cockpitObjectNames = 0x006412f8;
	DWORD cockpitWheelShaderPush = 0x0046faf2;	// push <shader id>, patched by AdvancedCarShader
	BYTE cockpitWheelShaderPushBytes[] = { 0x6a, 0x13 };	// push 0x13 (CGP4SteeringWheelShader)
	DWORD cockpitDashShaderPush = 0x0046f9bc;	// push <shader id>
	DWORD cockpitPointer = 0x00a4fcc8;			// CGP4Cockpit*
	DWORD lodManagerPointer = 0x00a4f55c;
	DWORD stWheelTeamOffsets = 0x006449f0;		// y, z per team
	DWORD stWheelY = 0x00644bf8;
	DWORD stWheelZ = 0x00644bf4;
	DWORD stWheelMaxDistance = 0x005f09a8;		// 80.0
	DWORD cockpitWheelTilt = 0x006418b8;
	DWORD carDynamicDataArray = 0x0066fef0;		// car physics data, one entry per car, not in car order
	DWORD raceClock = 0x0066d814;				// g_raceClockMs
	DWORD sessionType = 0x007c2ea9;				// byte, SESSION_RACE in a race
	DWORD metricUnits = 0x007ad8ac;				// word, negative = km/h
	DWORD playerDynamicData = 0x0066d820;		// car physics data of the player, its fuel is the only one shown in a race
	DWORD driverStatusData = 0x0066d828;		// car physics data that also gets the driver status light when driverStatusEnabled is set
	DWORD driverStatusEnabled = 0x007aafd4;		// byte
	DWORD difficultyLevel = 0x007ad89e;		// word g_difficultyLevel: 0 Rookie, 1 Amateur, 2 Semi Pro, 3 Pro, 4 Ace
	DWORD oppositionSpread = 0x007ad8a0;	// word g_oppositionSpread: 0 all the same, 1 season levels, 2 random
	DWORD bestLapOrder = 0x00675958;			// car ids by best lap, position outside a race
	DWORD numBestLapOrder = 0x0066d8ec;			// dword
	DWORD stWheelCarsDrawn = 0x00a4d6a0;		// dword, cars written to the external wheel buffers this frame
	DWORD lcdPointer = 0x00a53358;				// cgp4Lcd, CGP4LCD*
	DWORD currentCamera = 0x0066d7a4;			// byte CurrentCamera, CAMERA_COCKPIT in the cockpit
	DWORD cockpitCarData = 0x00679d2c;			// g_cockpitCar, car physics data the LCD is filled from
	DWORD viewedCarData = 0x00679d30;			// g_viewedCar, car physics data of the viewed car
	DWORD pitMenuInputsCall = 0x0051d8de;		// ReadPlayerDrivingControls: call ClearInputsInPitMenu?, last of the player's control readers
	DWORD lcdTextZEnableCall = 0x00474ef9;		// CGP4Font::EndScene: push 0 (EBX); push D3DRS_ZENABLE; call QueueRenderState, never restored
	BYTE lcdTextZEnableArgs[] = { 0x53, 0x6a, 0x07 };	// at 0x00474ef6, so only that call is replaced
	DWORD lcdTextFlushCall = 0x0047ac9c;			// CGP4LCD::Draw: call FlushAllTextBatches?(GetObjectWorldMatrix?(mesh, LCD)), the parent's matrix with useParentMatrix
	DWORD vduLiveViewActive = 0x00a53ad0;		// dword, the LCD is filled from g_viewedCar instead
	DWORD lcdForceRefresh = 0x00893cfa;			// byte, every LCD field is rewritten
	DWORD tweakerSteerPosTable = 0x4005df64;	// GP4Tweak.dll, x, y, z of the flat external wheel per driver, used by its SteerPos patch instead of the team offsets
	DWORD cockpitMeshOffsets = 0x00a4a1ec;		// g_cockpitMeshOffsets: dash x, y, z, wheel x, y, z (with GP4 Tweaker: the viewed car's only)
	DWORD cockpitMeshOffsetsGuard = 0x00a4a204;	// bit 0 once GP4 has set them
	DWORD tweakerCptSteerPosTable = 0x4005e594;	// GP4Tweak.dll, absolute cockpit wheel x, y, z per driver, 22 entries
	DWORD tweakerCptDashPosTable = 0x4005e69c;	// GP4Tweak.dll, absolute cockpit dash x, y, z per driver, 22 entries

	// Function Addresses
	DWORD InitCarSteeringWheels = 0x0048b2c0;
	DWORD RenderCarSteeringWheels = 0x0048b390;
	DWORD DeviceFlushState = 0x0044d440;
	DWORD CockpitLoadMesh = 0x0046f850;
	DWORD CockpitUpdate = 0x00470910;
	DWORD CockpitDestructor = 0x0046f540;
	DWORD LcdDraw = 0x0047ac10;
	DWORD LcdUpdate = 0x0047acb0;			// CGP4LCD::Update, thiscall
	DWORD UpdateDashData = 0x00514ab5;		// registers in, ESI changed, no stack arguments
	DWORD ClearInputsInPitMenu = 0x0051d809;	// ClearInputsInPitMenu?, In: ESI = car. In the pit menu, clears its inputs unless it is g_cockpitCar
	DWORD LanguageDrawTextW = 0x004778f0;	// LanguageData::DrawTextW?(x, y, z, font, text, unused, linearFilter), RET 0x1c
	DWORD LanguageFlushAllTextBatches = 0x00477b80;	// LanguageData::FlushAllTextBatches?(D3DMATRIX* world), thiscall, RET 4
	DWORD StringConstruct = 0x00471ce0;		// std::basic_string(const char*, const allocator&), MSVC6
	DWORD StringDestruct = 0x00471da0;		// std::~basic_string
	DWORD PosObjectLoad = 0x0047e740;		// GP4ScreenPosObject::Load(basic_string* posPath), base fields only
	DWORD SetFontColour = 0x004778a0;		// LanguageData::SetFontColour?(int font, D3DCOLOR colour)
	DWORD SetFontScale = 0x00477980;		// LanguageData::SetFontScale?(int font, float scaleY, float scaleX), scaleX 0 = scaleY
	DWORD FontCreate = 0x00472100;			// CGP4Font::Create, TrueType font, RET 0x24
	DWORD FontBitmapConstruct = 0x004754c0;	// CGP4Font::CGP4Font, .tga font, RET 0x10
	DWORD GetTextureIndex = 0x00450710;
	DWORD BackupTextureBasePath = 0x0044f5c0;
	DWORD SetTextureBasePath = 0x0044f4f0;
	DWORD RestoreTextureBasePath = 0x0044f5e0;
	DWORD AllocateMesh = 0x00450cb0;
	DWORD RemoveMesh = 0x00450e90;
	DWORD LoadGP4MeshFile = 0x004569d0;
	DWORD PrepareMesh = 0x00457810;
	DWORD GetObjectIndexByName = 0x00457200;
	DWORD SetObjectVisible = 0x00457660;
	DWORD ApplyShaderToObject = 0x00457260;
	DWORD GetShader = 0x0045ee70;
	DWORD AssetFileExists = 0x0046af40;
	DWORD MeshSetTransform = 0x004578c0;
	DWORD MeshUpdateTransforms = 0x00457e70;
	DWORD CockpitSetMeshTransforms = 0x0046fdc0;
	DWORD DeviceGetRenderState = 0x0044d3b0;
	DWORD DeviceQueueRenderState = 0x0044d290;
	DWORD DeviceQueueTextureStageState = 0x0044d310;
	DWORD CockpitDrawMeshes = 0x0046ff30;
	DWORD GetObjectShader = 0x00457510;

	// Track shadows on the advanced car shader objects of the steering wheels
	DWORD wheelShaderFlushCall = 0x00460e47;	// CGP4SteeringWheelShader::Render: call FlushQueuedStates before its draw
	DWORD cockpitDrawMeshesCall = 0x0049cf9b;	// call CGP4Cockpit::DrawMeshes(viewed car's lightMapCh3Texture)
	DWORD advCarShaderLightMapPass = 0x0063e194;	// dword, set by CGP4Car::SetupPartForDraw? for the last car part drawn
	DWORD cockpitObjectIsLit = 0x00641790;		// byte[NUM_COCKPIT_OBJECTS]
	DWORD cockpitFirstPassDraw = 0x0046ffe6;	// CGP4Cockpit::DrawMeshes, first pass: mov edx, [ecx] - call [edx + 0x10], ecx = dash then wheel mesh
	BYTE cockpitFirstPassDrawBytes[] = { 0x8b, 0x11, 0xff, 0x52, 0x10 };

	// Function Pointer Types
	typedef void(__cdecl* InitCarSteeringWheelsType)(BYTE*);
	typedef void(__cdecl* RenderCarSteeringWheelsType)(BYTE*, DWORD);
	typedef void(__thiscall* DeviceFlushStateType)(BYTE*);
	typedef void(__thiscall* CockpitLoadMeshType)(BYTE*, BYTE*);
	typedef void(__thiscall* CockpitUpdateType)(BYTE*, DWORD, int);
	typedef void(__thiscall* CockpitDestructorType)(BYTE*);
	typedef void(__thiscall* LcdDrawType)(BYTE*);
	typedef void(__thiscall* LcdUpdateType)(BYTE*);
	typedef void(__thiscall* DrawTextWType)(BYTE*, float, float, float, int, WORD*, int, char);
	typedef void(__thiscall* FlushAllTextBatchesType)(BYTE*, const D3DMATRIX*);
	typedef BYTE*(__thiscall* StringConstructType)(BYTE*, const char*, const BYTE*);
	typedef void(__thiscall* StringDestructType)(BYTE*);
	typedef bool(__thiscall* PosObjectLoadType)(BYTE*, BYTE*);
	typedef void(__thiscall* SetFontColourType)(BYTE*, int, DWORD);
	typedef void(__thiscall* SetFontScaleType)(BYTE*, int, float, float);
	typedef BYTE*(__thiscall* FontCreateType)(BYTE*, BYTE*, int, BYTE*, BYTE*, BYTE*, int, int, int, DWORD);
	typedef BYTE*(__thiscall* FontBitmapConstructType)(BYTE*, BYTE*, const char*, int, DWORD);
	typedef int(__thiscall* GetTextureIndexType)(BYTE*, const char*, int, int, int, int, int, int);
	typedef void(__thiscall* BackupTextureBasePathType)(BYTE*);
	typedef void(__thiscall* SetTextureBasePathType)(BYTE*, const char*);
	typedef void(__thiscall* RestoreTextureBasePathType)(BYTE*);
	typedef DWORD(__thiscall* AllocateMeshType)(BYTE*, int, int);
	typedef void(__thiscall* RemoveMeshType)(BYTE*, DWORD);
	typedef bool(__thiscall* LoadGP4MeshFileType)(BYTE*, const char*, int);
	typedef void(__thiscall* PrepareMeshType)(BYTE*, int, int);
	typedef DWORD(__thiscall* GetObjectIndexByNameType)(BYTE*, const char*);
	typedef void(__thiscall* SetObjectVisibleType)(BYTE*, int, int);
	typedef void(__thiscall* ApplyShaderToObjectType)(BYTE*, BYTE*, int, int);
	typedef BYTE* (__cdecl* GetShaderType)(int);
	typedef int(__stdcall* AssetFileExistsType)(char*, int);
	typedef void(__thiscall* MeshSetTransformType)(BYTE*, const D3DMATRIX*, int);
	typedef void(__thiscall* MeshUpdateTransformsType)(BYTE*, int, char);
	typedef void(__thiscall* CockpitSetMeshTransformsType)(BYTE*, BYTE*, BYTE*);
	typedef void(__thiscall* MeshDrawType)(BYTE*, int, void*, char);
	typedef int(__thiscall* DeviceGetRenderStateType)(BYTE*, DWORD, DWORD*);
	typedef int(__thiscall* DeviceQueueRenderStateType)(BYTE*, DWORD, DWORD);
	typedef int(__thiscall* DeviceQueueTextureStageStateType)(BYTE*, DWORD, DWORD, DWORD);
	typedef void(__thiscall* CockpitDrawMeshesType)(BYTE*, int);
	typedef BYTE* (__thiscall* GetObjectShaderType)(BYTE*, int);

	// Function Pointers
	InitCarSteeringWheelsType InitCarSteeringWheelsFunc = (InitCarSteeringWheelsType)InitCarSteeringWheels;
	RenderCarSteeringWheelsType RenderCarSteeringWheelsFunc = (RenderCarSteeringWheelsType)RenderCarSteeringWheels;
	DeviceFlushStateType DeviceFlushStateFunc = (DeviceFlushStateType)DeviceFlushState;
	CockpitLoadMeshType CockpitLoadMeshFunc = (CockpitLoadMeshType)CockpitLoadMesh;
	CockpitUpdateType CockpitUpdateFunc = (CockpitUpdateType)CockpitUpdate;
	CockpitDestructorType CockpitDestructorFunc = (CockpitDestructorType)CockpitDestructor;
	LcdDrawType LcdDrawFunc = (LcdDrawType)LcdDraw;
	LcdUpdateType LcdUpdateFunc = (LcdUpdateType)LcdUpdate;
	DrawTextWType DrawTextWFunc = (DrawTextWType)LanguageDrawTextW;
	FlushAllTextBatchesType FlushAllTextBatchesFunc = (FlushAllTextBatchesType)LanguageFlushAllTextBatches;
	StringConstructType StringConstructFunc = (StringConstructType)StringConstruct;
	StringDestructType StringDestructFunc = (StringDestructType)StringDestruct;
	PosObjectLoadType PosObjectLoadFunc = (PosObjectLoadType)PosObjectLoad;
	SetFontColourType SetFontColourFunc = (SetFontColourType)SetFontColour;
	SetFontScaleType SetFontScaleFunc = (SetFontScaleType)SetFontScale;
	FontCreateType FontCreateFunc = (FontCreateType)FontCreate;
	FontBitmapConstructType FontBitmapConstructFunc = (FontBitmapConstructType)FontBitmapConstruct;
	GetTextureIndexType GetTextureIndexFunc = (GetTextureIndexType)GetTextureIndex;
	BackupTextureBasePathType BackupTextureBasePathFunc = (BackupTextureBasePathType)BackupTextureBasePath;
	SetTextureBasePathType SetTextureBasePathFunc = (SetTextureBasePathType)SetTextureBasePath;
	RestoreTextureBasePathType RestoreTextureBasePathFunc = (RestoreTextureBasePathType)RestoreTextureBasePath;
	AllocateMeshType AllocateMeshFunc = (AllocateMeshType)AllocateMesh;
	RemoveMeshType RemoveMeshFunc = (RemoveMeshType)RemoveMesh;
	LoadGP4MeshFileType LoadGP4MeshFileFunc = (LoadGP4MeshFileType)LoadGP4MeshFile;
	PrepareMeshType PrepareMeshFunc = (PrepareMeshType)PrepareMesh;
	GetObjectIndexByNameType GetObjectIndexByNameFunc = (GetObjectIndexByNameType)GetObjectIndexByName;
	SetObjectVisibleType SetObjectVisibleFunc = (SetObjectVisibleType)SetObjectVisible;
	ApplyShaderToObjectType ApplyShaderToObjectFunc = (ApplyShaderToObjectType)ApplyShaderToObject;
	GetShaderType GetShaderFunc = (GetShaderType)GetShader;
	AssetFileExistsType AssetFileExistsFunc = (AssetFileExistsType)AssetFileExists;
	MeshSetTransformType MeshSetTransformFunc = (MeshSetTransformType)MeshSetTransform;
	MeshUpdateTransformsType MeshUpdateTransformsFunc = (MeshUpdateTransformsType)MeshUpdateTransforms;
	CockpitSetMeshTransformsType CockpitSetMeshTransformsFunc = (CockpitSetMeshTransformsType)CockpitSetMeshTransforms;
	DeviceGetRenderStateType DeviceGetRenderStateFunc = (DeviceGetRenderStateType)DeviceGetRenderState;
	DeviceQueueRenderStateType DeviceQueueRenderStateFunc = (DeviceQueueRenderStateType)DeviceQueueRenderState;
	DeviceQueueTextureStageStateType DeviceQueueTextureStageStateFunc = (DeviceQueueTextureStageStateType)DeviceQueueTextureStageState;
	CockpitDrawMeshesType CockpitDrawMeshesFunc = (CockpitDrawMeshesType)CockpitDrawMeshes;
	GetObjectShaderType GetObjectShaderFunc = (GetObjectShaderType)GetObjectShader;

	// Structure offsets
	const DWORD CAR_DRIVER_INDEX = 0x1c;
	const DWORD CAR_TEAM_INDEX = 0x20;
	const DWORD CAR_TEAM_CAR = 0x24;			// 0 or 1, first or second car of the team
	const DWORD CAR_WHEEL_TEXTURE = 0xd0;		// int, the car's track shadow texture (lightMapCh3Texture), also used to pass the per-car flat wheel texture
	const DWORD CAR_MATRIX = 0x334;
	const DWORD CAR_WHEEL_VISIBLE = 0x814;		// byte, external steering wheel drawn when non-zero
	const DWORD CAR_STEERING_ANGLE = 0x4a28;
	const DWORD CAR_REV_LIGHTS = 0x4a2c;		// byte, 1 + number of rev lights lit

	const DWORD DYNAMIC_DATA_SIZE = 0x41c;
	const DWORD DYNAMIC_GEAR = 0x72;			// signed byte, -1 = reverse, 0 = neutral
	const DWORD DYNAMIC_ID = 0x7c;				// byte, car index + 1 in the low 6 bits
	const DWORD DYNAMIC_SPLIT_TIMES = 0x20;		// dword ms each: split 1, split 2, lap
	const DWORD DYNAMIC_LAST_SPLIT = 0x74;		// byte, index into DYNAMIC_SPLIT_TIMES of the last timing line crossed
	const DWORD DYNAMIC_LED_FLAGS = 0x82;		// LCD message queue bits (UpdateCarLcdMessageQueue)
	const DWORD DYNAMIC_RACE_FLAGS = 0x83;
	const DWORD DYNAMIC_PIT_FLAGS = 0x8d;
	const DWORD DYNAMIC_FLAGS_122 = 0x122;
	const DWORD DYNAMIC_FUEL_LAPS = 0x60;		// word, laps of fuel in 1/64 laps
	const DWORD DYNAMIC_CURRENT_LAP = 0x70;		// byte
	const DWORD DYNAMIC_STATE = 0x7a;			// byte, STATE_NOT_ACTIVE
	const DWORD DYNAMIC_DAMAGE = 0x80;			// word, one bit per warning light
	const DWORD DYNAMIC_LCD_FLAGS_8B = 0x8b;
	const DWORD DYNAMIC_SPEED = 0x98;			// signed dword
	const DWORD DYNAMIC_LAP_START = 0xc0;		// dword, race clock at the start of the lap, LAP_NOT_STARTED when none
	const DWORD DYNAMIC_PIT_LIGHT_FLAGS = 0xfe;
	const DWORD DYNAMIC_MENU_FUEL_LAPS = 0x224;	// word, shown instead of DYNAMIC_FUEL_LAPS with LCD_FLAGS_8B_MENU_FUEL
	const DWORD DYNAMIC_ENGINE_TEMPERATURE = 0x244;	// dword, degrees in the high word
	const DWORD DYNAMIC_RACE_POSITION = 0x415;	// byte, (position - 1) * 2
	const BYTE STATE_NOT_ACTIVE = 0x80;
	const BYTE LCD_FLAGS_8B_MENU_FUEL = 0x10;
	const BYTE PIT_LIGHT = 0x04;
	const BYTE SESSION_RACE = 0x80;
	const DWORD SPEED_FACTOR_MPH = 0x2ba;
	const DWORD SPEED_FACTOR_KMH = 0x464;
	const DWORD MAX_ENGINE_TEMPERATURE = 150;
	const DWORD MAX_FUEL_LAPS = 99;
	const DWORD LAP_NOT_STARTED = 0xc0000000;
	const DWORD MAX_SPLIT_TIME = 600000;		// ms, "------" from 10 minutes
	const int MAX_LAP_CLOCK = 598999;			// ms, the running clock stops at 9:58: LcdWriteCurrentLapTime only writes below 9:59
	const BYTE NUM_SPLIT_TIMES = 3;
	const BYTE LED_FLAGS_TIME = 0x08;			// lap or split time message pending or on screen: the time is held
	const BYTE LED_FLAGS_WARNING = 0x20;		// warning message (the CarLedsFlags bitfield names are off from bit 2 on)
	const BYTE RACE_FLAGS_YELLOW = 0x10;
	const BYTE PIT_FLAGS_FAILURE = 0x10;
	const BYTE FLAGS_122_BLUE = 0x02;
	const DWORD FLAG_FLASH_PERIOD = 0x7d;		// game clock ticks

	const DWORD LOD_NUM_ENTRIES = 0x3c48;
	const DWORD LOD_ENTRIES = 0x3c4c;
	const DWORD LOD_ENTRY_SIZE = 0x78;
	const DWORD LOD_ENTRY_CAR = 0x00;
	const DWORD LOD_ENTRY_DISTANCE = 0x04;
	const DWORD LOD_ENTRY_VISIBLE = 0x74;

	// Flat external wheel indices per car: 7 quads of 6 indices, wheel front, back, rev lights, gloves, arms
	const int WHEEL_BLOCK_INDICES = 42;
	const int WHEEL_ONLY_INDICES = 18;			// wheel front, back and rev lights, the gloves and arms follow
	const int WHEEL_BLOCK_VERTICES = 28;
	const int WHEEL_VERTEX_FLOATS = 6;			// x, y, z, colour, u, v
	const int LEFT_GLOVE_VERTICES[] = { 12, 13, 14, 15, 20, 21 };	// glove quad, then the wrist end of the arm
	const int RIGHT_GLOVE_VERTICES[] = { 16, 17, 18, 19, 24, 25 };

	const int TWEAKER_STEER_POS_DRIVERS = 22;	// Tweaker caps the driver index (low 6 bits) at 21
	const int TWEAKER_CPT_POS_DRIVERS = 22;		// CptSteerPos and CptDashPos: Tweaker uses entry 0 for a driver index past them
	const float GP4_COCKPIT_MESH_OFFSETS[6] = { -0.006f, 0.05f, -0.005f, -0.006f, 0.03f, -0.45f };	// SetMeshTransforms' dash, wheel

	const DWORD DEVICE_MANAGER = 0x04;
	const DWORD DEVICE_D3D_DEVICE = 0x08;
	const DWORD DEVICE_WORLD_MATRIX = 0x2018;
	const DWORD DEVICE_CURRENT_SHADER = 0x24a0;
	const DWORD DEVICE_INVERSE_VIEW = 0x2420;
	const DWORD DEVICE_STAGE0_TEXTURE = 0x1f7c;
	const DWORD DEVICE_STAGE1_TEXTURE = 0x1f80;
	const DWORD DEVICE_STAGE0_DIRTY = 0x1f9c;
	const DWORD DEVICE_STAGE1_DIRTY = 0x1f9d;
	const DWORD DEVICE_TEXTURES_DIRTY = 0x1fa4;

	const DWORD MANAGER_NUM_TEXTURES = 0x08;
	const DWORD MANAGER_TEXTURE_RESIZE = 0x18;
	const DWORD MANAGER_TEXTURES = 0x24;
	const DWORD MANAGER_MESHES = 0x2c;
	const DWORD MANAGER_NUM_MIPMAPS = 0x8ec;
	const DWORD TEXTURE_SIZE = 0x4c;
	const DWORD TEXTURE_D3D_TEXTURE = 0x38;

	const DWORD COCKPIT_DEVICE = 0x4c;
	const DWORD COCKPIT_CAMERA_MODE = 0x54;		// DrawMeshes only draws when 0
	const DWORD COCKPIT_MESH_SELECTORS = 0x98;
	const DWORD COCKPIT_OBJECT_INDICES = 0x530;
	const DWORD COCKPIT_DASH_MESH = 0xd88;
	const DWORD COCKPIT_WHEEL_MESH = 0xd8c;
	const DWORD LCD_MESH = 0x00;				// CGP4LCD mesh_0x0, the "LCD" object of this mesh places the text
	const BYTE CAMERA_COCKPIT = 0;
	const DWORD CAR_DATA_RACE_FLAGS = 0x083;	// CarDynamicData flagsRaceFlags_0x083, bit 5 makes UpdateDashData reset the dash
	const BYTE RACE_FLAG_DASH_RESET = 0x20;
	const DWORD LCD_TEXT_ZBIAS = 2;				// 0..16, the depth-tested text stays in front of the LCD object it lies on
	const float LCD_TEXT_SURFACE_OFFSET = 0.001f;	// world units towards the driver, against flickering on the surface
	const float LCD_TEXT_MAX_DEPTH = 0.1f;			// world units: a guessed surface (main object, whole mesh) further from the origin plane of the mesh is a wrong reading, not used
	const DWORD MESH_FILE_NAME = 0xa0;			// CGP4Mesh fileName_0xa0, char[128]
	const DWORD LCD_LANGUAGE = 0x08;			// CGP4LCD LanguageData*
	const DWORD LCD_GROUPS = 0x19c;				// CGP4LCD GP4ScreenObjectManager*[40]
	const int LCD_NUM_GROUPS = 40;
	const DWORD GROUP_OBJECTS = 0x0c;			// GP4ScreenObjectManager GP4ScreenObject*[20]
	const DWORD GROUP_COUNT = 0x5c;
	const int GROUP_MAX_OBJECTS = 20;
	const DWORD OBJECT_POS_X = 0xb8;			// GP4ScreenObject posX_0xb8 / posY_0xbc, from the .pos file
	const DWORD OBJECT_POS_Y = 0xbc;
	const DWORD LANGUAGE_SELECTED = 0x10;		// LanguageData selectedLanguage_0x10
	const DWORD LANGUAGE_NAMES = 0x24;			// LanguageData basic_string[6]
	const DWORD LANGUAGE_FONTS_FOLDER = 0x14;	// LanguageData basic_string fontsFolder_0x14, "fonts"
	const int NUM_LANGUAGES = 6;
	const DWORD STRING_SIZE = 0x10;				// MSVC6 std::basic_string
	const DWORD STRING_PTR = 0x04;
	const DWORD COCKPIT_WORLD_MATRIX = 0xcbc;
	const DWORD COCKPIT_ROTATION_MATRIX = 0xcfc;

	// Cockpit object slots shown when nothing is lit: steering_wheel, LED01_off to LED05_off, Warning_off,
	// and the Water_T_on, Fuel_F_on and Lap_L_on labels that CGP4Cockpit::ResetDisplayLabels turns on for good.
	// The other *_off objects (aids, rev lights, flags, pit, opposition spread) are never shown by the cockpit
	const int COCKPIT_STATIC_OBJECTS[] = { 0x000, 0x107, 0x109, 0x10b, 0x10d, 0x10f, 0x113, 0x001, 0x05c, 0x08f };

	// Per-car displays, slots as CGP4Cockpit::UpdateDisplayObjects and its setters use them. Digit n of a
	// display is its _0 slot + n
	const int COCKPIT_WATER_A_1 = 0x03;
	const int COCKPIT_WATER_B_0 = 0x04;
	const int COCKPIT_WATER_C_0 = 0x0e;
	const int COCKPIT_FUEL_POINT = 0x5e;
	const int COCKPIT_FUEL_F_MINUS = 0x5f;
	const int COCKPIT_FUEL_A_0 = 0x60;
	const int COCKPIT_FUEL_A_MINUS = 0x6a;
	const int COCKPIT_FUEL_B_0 = 0x6b;
	const int COCKPIT_FUEL_B_MINUS = 0x75;
	const int COCKPIT_FUEL_C_0 = 0x76;
	const int COCKPIT_FUEL_C_MINUS = 0x80;
	const int COCKPIT_POSITION_P = 0x81;
	const int COCKPIT_POSITION_A_0 = 0x82;		// 0 to 2 only
	const int COCKPIT_POSITION_B_0 = 0x85;
	const int COCKPIT_LAP_A_0 = 0x92;
	const int COCKPIT_LAP_B_0 = 0x9c;
	const int COCKPIT_SPEED_A_0 = 0xe2;			// 0 to 3 only
	const int COCKPIT_SPEED_B_0 = 0xe6;
	const int COCKPIT_SPEED_C_0 = 0xf0;
	const int COCKPIT_DRIVER_STATUS_OFF = 0x110;
	const int COCKPIT_DRIVER_STATUS_RED = 0x111;
	const int COCKPIT_PIT_1 = 0x121;			// own pit light
	const int COCKPIT_PIT_2 = 0x122;			// team-mate's pit light, in a race
	const int COCKPIT_LAP_TIME_COLON = 0x18;
	const int COCKPIT_LAP_TIME_POINT = 0x19;
	const int COCKPIT_LAP_TIME_A_0 = 0x1a;		// A to F: _0 to _9 then _minus, 11 slots each
	const int COCKPIT_LAP_TIME_DIGIT_SLOTS = 11;
	const int COCKPIT_LAP_TIME_MINUS = 10;		// slot of _minus within a digit
	const int NUM_LAP_TIME_DIGITS = 6;			// M:SS.mmm

	// Warning light of each DYNAMIC_DAMAGE bit, as CGP4Cockpit::SetWarningLights, -1 = none
	const int COCKPIT_WARNINGS[16] = { 0x11b, 0x11a, 0x115, 0x114, 0x116, 0x117, 0x11f, 0x11e, -1, -1, -1, -1, -1, -1, 0x11d, 0x11c };

	// Slots driven per car, by display, first and last
	struct DisplayGroup
	{
		const char* name;
		int first;
		int last;
	};

	const DisplayGroup COCKPIT_DISPLAY_GROUPS[] = {
		{ "water", 0x003, 0x017 },
		{ "lap time", 0x018, 0x05b },
		{ "fuel", 0x05e, 0x080 },
		{ "position", 0x081, 0x08e },
		{ "lap", 0x092, 0x0a5 },
		{ "speed", 0x0e2, 0x0f9 },
		{ "driver status", 0x110, 0x111 },
		{ "warning", 0x114, 0x11f },
		{ "pit", 0x121, 0x122 },
	};

	// Cockpit object slots of the rev lights: REVn_on at REV1_ON + 2 * (n - 1)
	const int NUM_REV_LIGHTS = 5;
	const int COCKPIT_LEFT_REV1_ON = 0xb9;
	const int COCKPIT_RIGHT_REV1_ON = 0xc3;

	// Flag lights: flagn_on at FLAG1_ON + 2 * (n - 1)
	const int NUM_FLAG_LIGHTS = 3;
	const int COCKPIT_LEFT_FLAG1_ON = 0xcd;
	const int COCKPIT_RIGHT_FLAG1_ON = 0xd3;

	// Gear_R, Gear_N, Gear_1 to Gear_7
	const int NUM_GEARS = 9;
	const int COCKPIT_GEAR_R = 0xd9;

	// LEDs: LEDn_on at LED01_ON + 2 * (n - 1), its LEDn_off right after
	const int NUM_LEDS = 5;
	const int COCKPIT_LED01_ON = 0x106;

	// opposition_spread_1 to _3
	const int NUM_OPPOSITION_SPREADS = 3;
	const int COCKPIT_OPPOSITION_SPREAD_1 = 0xfb;

	const BYTE COCKPIT_LIGHT_MAP_SHADER = 0x13;
	const BYTE ADVANCED_CAR_SHADER = 0x12;
	const DWORD SHADER_LIGHT_MAP = 0x60;
	const DWORD MESH_DRAW = 0x10;				// CGP4Mesh vtable offset

	const DWORD MESH_NUM_OBJECTS = 0x1b0;
	const DWORD MESH_OBJECTS = 0x1b4;
	const DWORD MESH_PREPARED = 0x1f8;
	const DWORD MESH_PARENT_OBJECT = 0x1fc;
	const DWORD MESH_OBJECT_SIZE = 0x34;
	const DWORD MESH_OBJECT_DATA = 0x08;
	const DWORD MESH_OBJECT_INDEX = 0x0c;
	const DWORD OBJECT_DATA_STATES = 0x00;		// object data arrObjectState_0x0, CGP4MeshObjectState[]
	const DWORD OBJECT_STATE_SIZE = 0x14;
	const DWORD OBJECT_STATE_DRAWN = 0x08;
	const DWORD OBJECT_DATA_FLAGS = 0x00;
	const DWORD OBJECT_DATA_BOUNDS = 0x04;		// CGP4MeshObjectData arrBounds_0x4, OBJECT_BOUNDS_SIZE per object
	const DWORD OBJECT_DATA_TRANSFORMS = 0x08;
	const DWORD OBJECT_DATA_INFO = 0x18;		// CGP4MeshObjectData arrObjectInfo_0x18, OBJECT_INFO_SIZE per object
	const DWORD OBJECT_BOUNDS_SIZE = 0x3c;
	const DWORD OBJECT_BOUNDS_RADIUS = 0x04;	// bounding sphere radius, object space
	const DWORD OBJECT_BOUNDS_MIN = 0x14;		// bounding box, object space
	const DWORD OBJECT_BOUNDS_MAX = 0x20;
	const DWORD OBJECT_INFO_SIZE = 0x88;
	const DWORD OBJECT_INFO_MATRIX = 0x40;		// tMatrix_0x40, the object's transform from the mesh file, object to mesh space
	const DWORD OBJECT_FLAGS_SIZE = 0x14;
	const DWORD OBJECT_TRANSFORM_SIZE = 0x94;
	const DWORD OBJECT_TRANSFORM_MATRIX = 0x4c;
	const DWORD OBJECT_TRANSFORM_PARENT = 0x8c;
	const DWORD MAX_MESH_OBJECTS = 0x10000;

	// Cockpit object mapping: which mesh (0 = dash, 1 = wheel) and which object index
	struct CockpitMapping
	{
		int selectors[NUM_COCKPIT_OBJECTS];
		int indices[NUM_COCKPIT_OBJECTS];
	};

	// One cockpit steering wheel or dash file, shared by every car whose asset name resolves to it
	struct CockpitMesh
	{
		bool loaded = false;	// false when the file was not found or failed to load
		BYTE* mesh = nullptr;
		DWORD meshIndex = -1;
		string fileName = "";
	};

	// Position of one LCD text or value object, read from a steering wheel's own .pos file
	struct LcdPosition
	{
		float x;
		float y;
		bool set;			// false: GP4's position is kept
	};

	// One LCD positions file, shared by every car whose file name resolves to it
	struct LcdLayoutFile
	{
		string fileName;
		vector<LcdPosition> positions;	// empty: not found, or nothing moved
	};

	// Dash and steering wheel combination used by at least one car, with the object mappings into both
	struct CockpitSet
	{
		int dash;		// index into cockpitDashMeshes, or VANILLA
		int wheel;		// index into cockpitWheelMeshes, or VANILLA
		CockpitMapping mapping;
	};

	// Team and car of a car slot
	struct CarSlot
	{
		int team;
		int car;		// 0 or 1
	};

	// Objects of a cockpit steering wheel or dash mesh shown on the external wheels, -1 when the mesh does not have them. For a dash,
	// only its own: the car's wheel replaces the dash's object of any name it also has, as in the cockpit (buildMapping)
	struct ExternalMeshObjects
	{
		vector<int> slots = {};					// every cockpit slot object of its own, what the dash hides before showing its statics
		vector<int> litSlots = {};				// its own slot objects GP4 draws without the track shadow (g_cockpitObjectIsLit)
		vector<int> statics = {};
		vector<int> litStatics = {};				// the static objects GP4 lights up (the labels), drawn without the track shadow
		vector<int> advancedStatics = {};			// the unlit static objects using the advanced car shader
		vector<int> lcds = {};						// LCD, LCD[0], LCD[1]...: lit as in the cockpit, drawn without the track shadow
		int revOn[2][NUM_REV_LIGHTS] = {};		// left, right
		int flagOn[2][NUM_FLAG_LIGHTS] = {};		// left, right
		int gears[NUM_GEARS] = {};
		int ledOn[NUM_LEDS] = {};					// LED01 to LED05
		int ledOff[NUM_LEDS] = {};					// also in statics, the lit LED's one is hidden
		int oppositionSpreads[NUM_OPPOSITION_SPREADS] = {};
		vector<pair<int, int>> displays = {};		// cockpit slot and mesh object of each per-car display object found
	};

	// External wheels storage variables
	bool externalPatched = false;
	vector<int> carTextureIndex;
	bool insideWheelRender = false;
	bool firstDrawLogged = false;
	vector<bool> promotionLogged;
	vector<BYTE*> changedCars;
	vector<int> oldTextures;

	// 3D external wheels storage variables
	vector<BYTE*> meshCars;				// cars drawn with the cockpit mesh, flat wheel hidden for the original call
	vector<BYTE> oldWheelVisible;
	int numFrameMeshCars = 0;			// meshCars entries of the current external draw
	int frameSkipCar = -1;				// car not drawn by the current external draw, -1 = none
	bool glovesPatched = false;			// GP4 keeps drawing the gloves and arms of the 3D wheel cars
	int numWheelBlocks = 0;				// cars that fit in the flat wheel buffers, read from GP4's code by readWheelBlockCount()
	DWORD wheelIndexBlockOffset = 0;	// bytes from the start of the index buffer to the last car's indices
	WORD* wheelIndexBuffer = NULL;		// locked index buffer of the current external draw
	vector<int> hiddenWheelBlocks;		// blocks of the 3D wheel cars in the current external draw
	bool wheelBlocksLogged = false;

	struct CarPosition
	{
		bool set;
		float x, y, z;
	};

	vector<CarPosition> glovesOffsets;		// per car, GlovesPosition from externalCockpitIni
	int numGlovesCars = 0;
	vector<CarPosition> dashPositions;		// per car, DashPosition from externalCockpitIni: absolute, on the cockpit's base (GP4's dash offset, GP4 Tweaker's CptDashPos)
	int numDashPositionCars = 0;
	float* wheelVertices = NULL;			// locked vertex buffer of the current external draw
	DWORD wheelVertexBlockOffset = 0;		// bytes from the start of the vertex buffer to the last car's vertices
	vector<pair<int, int>> glovesWheelBlocks;	// block and car index of the cars whose gloves move in the current external draw
	vector<int> frameWheelCars;				// cars of the current flat external draw, in GP4's order
	bool frameWheelCarsMatched = false;		// false when GP4's order could not be followed
	vector<int> lightMapWheelCars;			// those in the light map group, in GP4's draw order
	vector<int> carShadowTexture;			// per car, its track shadow texture before the flat wheel texture replaced it
	int lightMapDrawIndex = 0;				// light map group draws flushed so far in the current flat external draw
	bool lightMapOrderLogged = false;
	bool wheelLightMapPatched = false;
	bool shadowMultiplyPass = false;		// the steering wheel shader's draw multiplies the frame by its light map
	bool wheelShaderFlushPatched = false;
	bool cockpitShadowPatched = false;
	BYTE* drawMeshesCockpit = NULL;		// CGP4Cockpit::DrawMeshes running, for its first pass
	int drawMeshesLightMap = -1;
	bool externalLightMapPass = false;		// unlit objects of a 3D external wheel: the light map projected in car space
	D3DMATRIX externalLightMapMatrix = {};
	float (*tweakerSteerPos)[3] = NULL;	// set on the first draw when Tweaker's SteerPos is enabled, Tweaker loads after ApplyPatches
	bool tweakerSteerPosChecked = false;
	float (*tweakerCptDashPos)[3] = NULL;	// set on the first dash draw when Tweaker's CptDashPos is enabled, Tweaker loads after ApplyPatches
	float (*tweakerCptSteerPos)[3] = NULL;	// the same for its CptSteerPos
	bool tweakerCptPosChecked = false;
	map<pair<BYTE*, BYTE*>, ExternalMeshObjects> externalMeshObjects;	// per cockpit mesh and, for a dash, the car's wheel mesh
	vector<BYTE*> drawnMeshes;			// meshes whose objects were changed by the current external draw
	int numDynamicData = 0;				// read from GP4's code by readDynamicDataCount(), 0 = no gears and flags
	vector<BYTE*> carDynamicData;		// car physics data per car index, NULL when not found
	bool firstMeshDrawLogged = false;

	// Cockpit wheels and dashes storage variables
	bool cockpitPatched = false;
	BYTE* cockpitObject = NULL;
	BYTE* vanillaDashMesh = NULL;
	BYTE* vanillaWheelMesh = NULL;
	vector<LcdLayoutFile> lcdLayoutFiles;
	vector<int> carLcdLayout;			// index into lcdLayoutFiles per car, or VANILLA for GP4's positions
	bool lcdLayoutsLoaded = false;		// LCD positions resolved for this session
	CockpitMapping vanillaMapping;
	vector<CockpitMesh> cockpitDashMeshes;
	vector<CockpitMesh> cockpitWheelMeshes;
	vector<CockpitSet> cockpitSets;
	vector<int> carCockpitSet;			// index into cockpitSets per car, or VANILLA
	int selectedSet = VANILLA;
	vector<bool> selectionLogged;

	template <typename T>
	T& field(BYTE* base, DWORD offset)
	{
		return *reinterpret_cast<T*>(base + offset);
	}

	BYTE* carAt(int carIndex)
	{
		return MemUtils::addressToValue<BYTE*>(arrCars + carIndex * sizeof(DWORD));
	}

	string teamName(int team)
	{
		return string(MemUtils::addressToPtr<char>(arrTeamNames + team * 0x20));
	}

	CarSlot carSlot(int carIndex)
	{
		// Same assignment as D3D_LoadCars
		int slot = carIndex;

		if (MemUtils::addressToValue<BYTE>(quickLapsMode) != 0)
		{
			slot = (carIndex & 1) + MemUtils::addressToValue<BYTE>(quickLapsCarTeams + carIndex) * 2;
		}

		CarSlot carSlot = { slot / 2, slot & 1 };

		return carSlot;
	}

	bool validTeam(const CarSlot& slot)
	{
		return slot.team >= 0 && slot.team < numTeams;
	}

	string carName(int carIndex)
	{
		CarSlot slot = carSlot(carIndex);

		if (!validTeam(slot))
		{
			return "car index " + to_string(carIndex + 1);
		}

		return teamName(slot.team) + " car " + to_string(slot.car + 1);
	}

	string carFileName(const string& pattern, int carIndex)
	{
		CarSlot slot = carSlot(carIndex);

		map<string, string> variables;
		variables["teamname"] = teamName(slot.team);
		variables["team"] = to_string(slot.team + 1);
		variables["car"] = to_string(slot.car + 1);
		variables["driverindex"] = to_string(carIndex + 1);

		return replaceVariables(pattern, variables);
	}

	bool assetFileExists(const string& fileName)
	{
		char fileNameBuffer[MAX_PATH];

		strcpy_s(fileNameBuffer, fileName.c_str());

		// GP4 returns 0 when the asset is found, both in cars.wad and on disk
		return AssetFileExistsFunc(fileNameBuffer, 0) == 0;
	}

	string carsFolderPath(const string& fileName)
	{
		return string(MemUtils::addressToPtr<char>(carsFolder)) + fileName;
	}

	string texFileName(string fileName)
	{
		// Same rule as GP4's texture loader (GetTextureIndex): everything from the last '.'
		// is replaced by .tex, or .tex is appended when there is no '.'
		size_t extensionPos = fileName.rfind('.');

		if (extensionPos != string::npos)
		{
			fileName.erase(extensionPos);
		}

		return fileName + ".tex";
	}

	bool checkCallBytes(DWORD callAddress, const BYTE expected[5], const string& name)
	{
		if (memcmp(MemUtils::addressToPtr<BYTE>(callAddress), expected, 5) == 0)
		{
			return true;
		}

		OutputGP4PPDebugString("Steering Wheels: unexpected bytes at " + MemUtils::dwordToString(callAddress) + " (" + name + "), patch not applied");

		return false;
	}

	bool readCarCounts()
	{
		BYTE* compare = MemUtils::addressToPtr<BYTE>(carLoopCompare);

		if (memcmp(compare, carLoopCompareBytes, sizeof(carLoopCompareBytes)) != 0)
		{
			OutputGP4PPDebugString("Steering Wheels: unexpected bytes at " + MemUtils::dwordToString(carLoopCompare) + " (D3D_LoadCars car loop), patch not applied");
			return false;
		}

		// The operand is a sign-extended byte
		int count = static_cast<signed char>(compare[sizeof(carLoopCompareBytes)]);

		if (count <= 0 || count % 2 != 0)
		{
			OutputGP4PPDebugString("Steering Wheels: unexpected car count " + to_string(count) + ", patch not applied");
			return false;
		}

		numCars = count;
		numTeams = numCars / 2;

		carTextureIndex.assign(numCars, -1);
		carShadowTexture.assign(numCars, -1);
		promotionLogged.assign(numCars, false);
		changedCars.resize(numCars);
		oldTextures.resize(numCars);
		meshCars.resize(numCars);
		oldWheelVisible.resize(numCars);
		carCockpitSet.assign(numCars, VANILLA);
		selectionLogged.assign(numCars, false);

		OutputGP4PPDebugString("Steering Wheels: " + to_string(numCars) + " cars, " + to_string(numTeams) + " teams");

		return true;
	}

	bool readDynamicDataCount()
	{
		BYTE* clamp = MemUtils::addressToPtr<BYTE>(dynamicDataClamp);

		if (memcmp(clamp, dynamicDataClampBytes, sizeof(dynamicDataClampBytes)) != 0)
		{
			OutputGP4PPDebugString("Steering Wheels: unexpected bytes at " + MemUtils::dwordToString(dynamicDataClamp) + " (GetCarDynamicData), no gears and flags on the 3D external steering wheels");
			return false;
		}

		// The operand is a sign-extended byte, the index of the last entry
		int count = static_cast<signed char>(clamp[sizeof(dynamicDataClampBytes)]) + 1;

		if (count < numCars)
		{
			OutputGP4PPDebugString("Steering Wheels: " + to_string(count) + " car physics data entries for " + to_string(numCars) + " cars, no gears and flags on the 3D external steering wheels");
			return false;
		}

		numDynamicData = count;
		carDynamicData.assign(numCars, NULL);

		OutputGP4PPDebugString("Steering Wheels: " + to_string(numDynamicData) + " car physics data entries");

		return true;
	}

	bool readWheelBlockCount()
	{
		BYTE* add = MemUtils::addressToPtr<BYTE>(wheelIndexBlockAdd);

		if (memcmp(add, wheelIndexBlockAddBytes, sizeof(wheelIndexBlockAddBytes)) != 0
			|| memcmp(MemUtils::addressToPtr<BYTE>(wheelVertexUnlock), wheelVertexUnlockBytes, sizeof(wheelVertexUnlockBytes)) != 0)
		{
			OutputGP4PPDebugString("Steering Wheels: unexpected bytes in DrawCarSteeringWheels, no gloves and arms on the 3D external steering wheels");
			return false;
		}

		// The operand is the byte offset of the last car's indices, the cars without a light map fill from the start
		DWORD offset = *reinterpret_cast<DWORD*>(add + sizeof(wheelIndexBlockAddBytes));
		DWORD blockSize = WHEEL_BLOCK_INDICES * sizeof(WORD);

		if (offset == 0 || offset % blockSize != 0 || offset / blockSize + 1 < (DWORD)numCars)
		{
			OutputGP4PPDebugString("Steering Wheels: unexpected index buffer size " + MemUtils::dwordToString(offset) + " in DrawCarSteeringWheels, no gloves and arms on the 3D external steering wheels");
			return false;
		}

		// The vertices of the last car, same block as its indices
		BYTE* vertexAdd = MemUtils::addressToPtr<BYTE>(wheelVertexBlockAdd);
		DWORD vertexOffset = *reinterpret_cast<DWORD*>(vertexAdd + sizeof(wheelVertexBlockAddBytes));
		DWORD vertexBlockSize = WHEEL_BLOCK_VERTICES * WHEEL_VERTEX_FLOATS * sizeof(float);

		if (memcmp(vertexAdd, wheelVertexBlockAddBytes, sizeof(wheelVertexBlockAddBytes)) != 0 || vertexOffset != (offset / blockSize) * vertexBlockSize)
		{
			OutputGP4PPDebugString("Steering Wheels: unexpected vertex buffer size " + MemUtils::dwordToString(vertexOffset) + " in DrawCarSteeringWheels, no gloves and arms on the 3D external steering wheels");
			return false;
		}

		wheelIndexBlockOffset = offset;
		wheelVertexBlockOffset = vertexOffset;
		numWheelBlocks = offset / blockSize + 1;
		hiddenWheelBlocks.resize(numWheelBlocks);
		glovesWheelBlocks.resize(numWheelBlocks);

		OutputGP4PPDebugString("Steering Wheels: " + to_string(numWheelBlocks) + " cars in the external wheel buffers");

		return true;
	}

	//
	// External steering wheels
	//

	DWORD textureD3DPointer(BYTE* manager, int textureIndex)
	{
		if (manager == NULL || textureIndex < 0 || (DWORD)textureIndex >= field<DWORD>(manager, MANAGER_NUM_TEXTURES))
		{
			return 0;
		}

		BYTE* textures = field<BYTE*>(manager, MANAGER_TEXTURES);

		if (textures == NULL)
		{
			return 0;
		}

		return field<DWORD>(textures, textureIndex * TEXTURE_SIZE + TEXTURE_D3D_TEXTURE);
	}

	void checkCarSlot(int carIndex, const CarSlot& slot)
	{
		// The cars exist by now: confirm they match the calculated team and car
		BYTE* car = carAt(carIndex);

		if (car == NULL)
		{
			return;
		}

		int carTeam = field<int>(car, CAR_TEAM_INDEX);
		int carInTeam = field<int>(car, CAR_TEAM_CAR);

		if (carTeam != slot.team || carInTeam != slot.car)
		{
			OutputGP4PPDebugString("Steering Wheels: car index " + to_string(carIndex + 1) + " calculated as team " + to_string(slot.team + 1) + " car " + to_string(slot.car + 1) + ", but GP4 has team " + to_string(carTeam + 1) + " car " + to_string(carInTeam + 1));
		}
	}

	void loadExternalTextures(BYTE* device)
	{
		carTextureIndex.assign(numCars, -1);
		promotionLogged.assign(numCars, false);

		firstDrawLogged = false;

		// GP4 gave up on the external steering wheels, nothing to draw
		if (device == NULL || MemUtils::addressToValue<DWORD>(stWheelVertexBuffer) == 0)
		{
			OutputGP4PPDebugString("Steering Wheels: external steering wheels not initialised by GP4, keeping default");
			return;
		}

		BYTE* manager = field<BYTE*>(device, DEVICE_MANAGER);

		if (manager == NULL)
		{
			return;
		}

		int defaultTextureIndex = MemUtils::addressToValue<int>(stWheelTextureIndex);

		// Same texture manager settings InitCarSteeringWheels uses for stwheel.tga
		DWORD textureResize = field<DWORD>(manager, MANAGER_TEXTURE_RESIZE);
		field<DWORD>(manager, MANAGER_TEXTURE_RESIZE) = 0;

		BackupTextureBasePathFunc(manager);
		SetTextureBasePathFunc(manager, MemUtils::addressToPtr<char>(stWheelTextureBasePath));

		for (int carIndex = 0; carIndex < numCars; carIndex++)
		{
			CarSlot slot = carSlot(carIndex);

			if (!validTeam(slot))
			{
				OutputGP4PPDebugString("Steering Wheels: car index " + to_string(carIndex + 1) + " has no valid team, using default external texture");
				continue;
			}

			checkCarSlot(carIndex, slot);

			string fileName = carFileName(externalSettings.fileName, carIndex);
			string assetName = carsFolderPath(texFileName(fileName));

			if (!assetFileExists(assetName))
			{
				OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " external texture not found, using default [" + assetName + "]");
				continue;
			}

			// GP4 loads each texture once, so cars using the same file get the same index
			int textureIndex = GetTextureIndexFunc(manager, fileName.c_str(), 2, 0x7fffffff, 0x7fffffff, 0, 0, 0);

			// GetTextureIndex reserves a slot even when loading fails, so check the actual D3D texture
			if (textureIndex < 0 || textureIndex == defaultTextureIndex || textureD3DPointer(manager, textureIndex) == 0)
			{
				OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " external texture failed to load, using default [" + assetName + "]");
				continue;
			}

			carTextureIndex[carIndex] = textureIndex;

			OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " external texture loaded at index " + to_string(textureIndex) + " [" + assetName + "]");
		}

		RestoreTextureBasePathFunc(manager);

		field<DWORD>(manager, MANAGER_TEXTURE_RESIZE) = textureResize;
	}

	void __cdecl initCarSteeringWheelsFunc(BYTE* device)
	{
		// original function call
		InitCarSteeringWheelsFunc(device);

		if (externalSettings.enabled)
		{
			loadExternalTextures(device);
		}
	}

	int drawCockpitMeshWheels(BYTE* device, int skipCar);
	void drawFlatWheelLcd(BYTE* device, int skipCar);
	BYTE* externalWheelMesh(BYTE* cockpit, int carIndex);
	BYTE* externalDashMesh(BYTE* cockpit, int carIndex);
	void updateCarDynamicData();

	bool isFrameMeshCar(BYTE* car)
	{
		for (int i = 0; i < numFrameMeshCars; i++)
		{
			if (meshCars[i] == car)
			{
				return true;
			}
		}

		return false;
	}

	float externalWheelAngle(BYTE* car);

	void moveGloves(float* vertices, BYTE* car, const CarPosition& offset)
	{
		// GP4's glove transform without its translation: turned with the wheel, then with the car
		D3DMATRIX rotation = matrixMultiply(matrixRotationZ(externalWheelAngle(car)), field<D3DMATRIX>(car, CAR_MATRIX));
		float left[3], right[3];

		// The left glove is the right one mirrored in the wheel's X
		matrixTransformVector(rotation, -offset.x, offset.y, offset.z, left);
		matrixTransformVector(rotation, offset.x, offset.y, offset.z, right);

		for (int i = 0; i < _countof(LEFT_GLOVE_VERTICES); i++)
		{
			for (int j = 0; j < 3; j++)
			{
				vertices[LEFT_GLOVE_VERTICES[i] * WHEEL_VERTEX_FLOATS + j] += left[j];
				vertices[RIGHT_GLOVE_VERTICES[i] * WHEEL_VERTEX_FLOATS + j] += right[j];
			}
		}
	}

	// DrawCarSteeringWheels' car selection, in its order: false when GP4's order can't be followed
	bool flatWheelCars(int skipCar, vector<int>& cars)
	{
		BYTE* lodManager = MemUtils::addressToValue<BYTE*>(lodManagerPointer);

		cars.clear();

		if (lodManager == NULL)
		{
			return false;
		}

		float maxDistance = MemUtils::addressToValue<float>(stWheelMaxDistance);
		DWORD numEntries = field<DWORD>(lodManager, LOD_NUM_ENTRIES);
		BYTE* entry = lodManager + LOD_ENTRIES;

		for (DWORD entryIndex = 0; entryIndex < numEntries; entryIndex++, entry += LOD_ENTRY_SIZE)
		{
			int carIndex = field<int>(entry, LOD_ENTRY_CAR);

			if (skipCar != -1 && carIndex == skipCar)
			{
				continue;
			}

			if (field<BYTE>(entry, LOD_ENTRY_VISIBLE) == 0 || !(field<float>(entry, LOD_ENTRY_DISTANCE) < maxDistance))
			{
				continue;
			}

			BYTE* car = (carIndex >= 0 && carIndex < numCars) ? carAt(carIndex) : NULL;

			if (car == NULL)
			{
				// GP4 does not check the car index, so the buffer order can't be followed
				return false;
			}

			if (field<BYTE>(car, CAR_WHEEL_VISIBLE) != 0)
			{
				cars.push_back(carIndex);
			}
		}

		return true;
	}

	void __cdecl updateWheelBlocks()
	{
		bool hide = wheelIndexBuffer != NULL && numFrameMeshCars > 0;
		bool gloves = wheelVertices != NULL && numGlovesCars > 0;

		if (!(hide || gloves))
		{
			return;
		}

		// Same car selection and buffer order as DrawCarSteeringWheels: no light map from the start, light map from the end
		int numFront = 0;
		int numBack = 0;
		int numHidden = 0;
		int numGloves = 0;
		bool matched = frameWheelCarsMatched;

		for (int carIndex : frameWheelCars)
		{
			BYTE* car = carAt(carIndex);

			if (numFront + numBack >= numWheelBlocks)
			{
				matched = false;
				break;
			}

			int block = (field<int>(car, CAR_WHEEL_TEXTURE) == -1) ? numFront++ : numWheelBlocks - 1 - numBack++;

			if (hide && isFrameMeshCar(car))
			{
				hiddenWheelBlocks[numHidden++] = block;
			}

			if (gloves && glovesOffsets[carIndex].set)
			{
				glovesWheelBlocks[numGloves++] = make_pair(block, carIndex);
			}
		}

		// Only touch the buffer when every car GP4 wrote was accounted for
		if (!matched || numFront + numBack != MemUtils::addressToValue<int>(stWheelCarsDrawn))
		{
			if (!wheelBlocksLogged)
			{
				wheelBlocksLogged = true;

				OutputGP4PPDebugString("Steering Wheels: external wheel buffer order not matched, flat wheel kept on the 3D wheel cars and gloves not moved");
			}

			return;
		}

		// Collapse the wheel front, back and rev lights to a point, the gloves and arms stay
		for (int i = 0; i < numHidden; i++)
		{
			WORD* indices = wheelIndexBuffer + hiddenWheelBlocks[i] * WHEEL_BLOCK_INDICES;
			WORD first = indices[0];

			for (int j = 1; j < WHEEL_ONLY_INDICES; j++)
			{
				indices[j] = first;
			}
		}

		// Gloves and wrists by each car's offset, the shoulders stay
		for (int i = 0; i < numGloves; i++)
		{
			float* vertices = wheelVertices + glovesWheelBlocks[i].first * WHEEL_BLOCK_VERTICES * WHEEL_VERTEX_FLOATS;

			moveGloves(vertices, carAt(glovesWheelBlocks[i].second), glovesOffsets[glovesWheelBlocks[i].second]);
		}
	}

	__declspec(naked) void wheelIndexBlockAddFunc()
	{
		//EAX - locked vertex buffer + offset of the last car's vertices, ECX - locked index buffer
		__asm mov wheelIndexBuffer, ECX

		__asm push EAX
		__asm sub EAX, wheelVertexBlockOffset
		__asm mov wheelVertices, EAX
		__asm pop EAX

		__asm add ECX, wheelIndexBlockOffset //original instruction, offset read from it

		__asm jmp wheelIndexBlockAddJumpBack //jump back into regular flow
	}

	__declspec(naked) void wheelVertexUnlockFunc()
	{
		//ESI - vertex buffer, the index buffer is still locked
		__asm pushad
		__asm pushfd

		updateWheelBlocks();

		__asm popfd
		__asm popad

		//original instructions
		__asm mov EAX, dword ptr[ESI]
		__asm push ESI
		__asm call dword ptr[EAX + 0x30]

		__asm jmp wheelVertexUnlockJumpBack //jump back into regular flow
	}

	void __cdecl renderCarSteeringWheelsFunc(BYTE* device, DWORD param)
	{
		// Draw the 3D wheels first, the flat wheel of those cars is hidden for the original call (only the wheel with the gloves patch)
		int numMeshCars = useCockpitMesh ? drawCockpitMeshWheels(device, (int)param) : 0;

		// With the gloves patch the original call draws those cars too, then only their wheel gets collapsed
		numFrameMeshCars = numMeshCars;
		frameSkipCar = (int)param;
		wheelIndexBuffer = NULL;
		wheelVertices = NULL;

		int numChanged = 0;

		// Temporarily give the cars with their own wheel a separate draw with their texture
		for (int carIndex = 0; carIndex < numCars; carIndex++)
		{
			BYTE* car = carAt(carIndex);

			if (car == NULL || carTextureIndex[carIndex] < 0)
			{
				continue;
			}

			changedCars[numChanged] = car;
			oldTextures[numChanged] = field<int>(car, CAR_WHEEL_TEXTURE);
			numChanged++;

			// The field is the car's track shadow, put back on its draw by individualWheelFlushFunc
			carShadowTexture[carIndex] = field<int>(car, CAR_WHEEL_TEXTURE);
			field<int>(car, CAR_WHEEL_TEXTURE) = carTextureIndex[carIndex];
		}

		// GP4's order, with the cars' light map choice as the original call sees it
		frameWheelCarsMatched = flatWheelCars((int)param, frameWheelCars);
		lightMapWheelCars.clear();

		for (int carIndex : frameWheelCars)
		{
			if (field<int>(carAt(carIndex), CAR_WHEEL_TEXTURE) != -1)
			{
				lightMapWheelCars.push_back(carIndex);
			}
		}

		lightMapDrawIndex = 0;

		if (!firstDrawLogged)
		{
			firstDrawLogged = true;

			OutputGP4PPDebugString("Steering Wheels: first external draw with " + to_string(numChanged) + " car(s) using their own steering wheel");
		}

		insideWheelRender = true;

		// original function call
		RenderCarSteeringWheelsFunc(device, param);

		insideWheelRender = false;

		// Restore every car field that was changed
		for (int i = numChanged - 1; i >= 0; i--)
		{
			field<int>(changedCars[i], CAR_WHEEL_TEXTURE) = oldTextures[i];
		}

		for (int i = 0; i < numMeshCars; i++)
		{
			field<BYTE>(meshCars[i], CAR_WHEEL_VISIBLE) = oldWheelVisible[i];
		}

		// After the flat pass, so the text is drawn over the viewed car's flat wheel
		if (externalLcd && !useCockpitMesh)
		{
			drawFlatWheelLcd(device, (int)param);
		}
	}

	void __fastcall individualWheelFlushFunc(BYTE* device, void* /*edx*/)
	{
		if (insideWheelRender && device != NULL)
		{
			DWORD stageOneTexture = field<DWORD>(device, DEVICE_STAGE1_TEXTURE);
			BYTE* manager = field<BYTE*>(device, DEVICE_MANAGER);

			// One flush per light map group car, in the order GP4 filled them
			int drawIndex = lightMapDrawIndex++;
			bool ordered = frameWheelCarsMatched && (int)frameWheelCars.size() == MemUtils::addressToValue<int>(stWheelCarsDrawn) && drawIndex < (int)lightMapWheelCars.size();
			int carIndex = -1;

			if (ordered)
			{
				int orderedCar = lightMapWheelCars[drawIndex];

				// A car with its own track shadow and no texture of ours keeps GP4's draw as it is
				if (carTextureIndex[orderedCar] >= 0)
				{
					if (textureD3DPointer(manager, carTextureIndex[orderedCar]) == stageOneTexture)
					{
						carIndex = orderedCar;
					}
					else
					{
						ordered = false;
					}
				}
			}

			if (!ordered)
			{
				if (!lightMapOrderLogged)
				{
					lightMapOrderLogged = true;

					OutputGP4PPDebugString("Steering Wheels: external wheel light map order not matched, no track shadows on the per-car flat external steering wheels");
				}

				// Without the order, the first car using the texture: only promote textures that are ours, leave any other GP4 overlay untouched
				for (int i = 0; stageOneTexture != 0 && i < numCars; i++)
				{
					if (carTextureIndex[i] >= 0 && textureD3DPointer(manager, carTextureIndex[i]) == stageOneTexture)
					{
						carIndex = i;
						break;
					}
				}
			}

			if (carIndex != -1)
			{
				// Our texture as the wheel texture, the car's own track shadow back on stage 1, where GP4 set its projection
				field<DWORD>(device, DEVICE_STAGE0_TEXTURE) = stageOneTexture;
				field<DWORD>(device, DEVICE_STAGE1_TEXTURE) = ordered ? textureD3DPointer(manager, carShadowTexture[carIndex]) : 0;
				field<BYTE>(device, DEVICE_STAGE0_DIRTY) = 1;
				field<BYTE>(device, DEVICE_STAGE1_DIRTY) = 1;
				field<BYTE>(device, DEVICE_TEXTURES_DIRTY) = 1;

				// Logged once per car
				if (!promotionLogged[carIndex])
				{
					promotionLogged[carIndex] = true;

					OutputGP4PPDebugString("Steering Wheels: external texture at index " + to_string(carTextureIndex[carIndex]) + " bound to stage 0");
				}
			}
		}

		// original function call
		DeviceFlushStateFunc(device);
	}

	//
	// Cockpit steering wheel and dash
	//

	BYTE cockpitShader(DWORD shaderPushAddress, const string& name)
	{
		// Follow whatever shader GP4 uses for the vanilla mesh (0x13, or 0x12 for the wheel with AdvancedCarShader)
		BYTE* shaderPush = MemUtils::addressToPtr<BYTE>(shaderPushAddress);

		if (shaderPush[0] == 0x6a)
		{
			return shaderPush[1];
		}

		OutputGP4PPDebugString("Steering Wheels: unexpected " + name + " shader code, using default shader 0x13");

		return 0x13;
	}

	void hideAllObjects(BYTE* mesh)
	{
		if (mesh == NULL)
		{
			return;
		}

		DWORD numObjects = field<DWORD>(mesh, MESH_NUM_OBJECTS);

		if (numObjects > MAX_MESH_OBJECTS)
		{
			return;
		}

		for (int objectIndex = (int)numObjects - 1; objectIndex >= 0; objectIndex--)
		{
			SetObjectVisibleFunc(mesh, 0, objectIndex);
		}
	}

	// Name of a mesh object as stored in its file, NULL when the object has no info
	const char* meshObjectName(BYTE* mesh, int objectIndex)
	{
		BYTE* record = field<BYTE*>(mesh, MESH_OBJECTS) + objectIndex * MESH_OBJECT_SIZE;
		BYTE* data = field<BYTE*>(record, MESH_OBJECT_DATA);

		if (data == NULL || field<BYTE*>(data, OBJECT_DATA_INFO) == NULL)
		{
			return NULL;
		}

		return reinterpret_cast<const char*>(field<BYTE*>(data, OBJECT_DATA_INFO) + field<int>(record, MESH_OBJECT_INDEX) * OBJECT_INFO_SIZE);
	}

	// LCD, LCD[0], LCD[1]...: without case, as GetObjectIndexByName compares
	bool isLcdObjectName(const char* name)
	{
		return name != NULL && _strnicmp(name, "LCD", 3) == 0 && (name[3] == '\0' || name[3] == '[');
	}

	// GP4's list of the cockpit objects drawn without the track shadow: all but steering_wheel and the *_off objects
	bool cockpitSlotLit(int slot)
	{
		return MemUtils::addressToPtr<BYTE>(cockpitObjectIsLit)[slot] != 0;
	}

	// Advanced car shader on the unlit objects only: every object GP4 lights up (g_cockpitObjectIsLit, LCD included) and the
	// parts of a split LCD (LCD[n]) get the cockpit shader back; steering_wheel, the *_off objects and the objects GP4 does not
	// know keep the advanced car shader. Names compare without case, and every object with a matching name is changed, not
	// only the first one GetObjectIndexByName finds
	void applyUnlitObjectShader(BYTE* mesh, BYTE shader, const string& name)
	{
		if (!advancedCarShader || mesh == NULL)
		{
			return;
		}

		if (shader == COCKPIT_LIGHT_MAP_SHADER)
		{
			OutputGP4PPDebugString("Steering Wheels: " + name + " uses the cockpit shader, AdvancedCarShader has no effect");
			return;
		}

		BYTE* cockpitShaderObject = GetShaderFunc(COCKPIT_LIGHT_MAP_SHADER);
		DWORD numObjects = field<DWORD>(mesh, MESH_NUM_OBJECTS);

		if (cockpitShaderObject == NULL || field<BYTE*>(mesh, MESH_OBJECTS) == NULL || numObjects > MAX_MESH_OBJECTS)
		{
			return;
		}

		const char** objectNames = MemUtils::addressToPtr<const char*>(cockpitObjectNames);
		int numKept = 0;

		for (DWORD objectIndex = 0; objectIndex < numObjects; objectIndex++)
		{
			const char* objectName = meshObjectName(mesh, (int)objectIndex);

			if (objectName == NULL)
			{
				continue;
			}

			// The LCD split into LCD[0], LCD[1]... is lit as LCD is
			bool keep = isLcdObjectName(objectName);

			// The objects GP4 lights up keep its cockpit shader, as they are drawn without the track shadow
			for (int slot = 0; !keep && slot < NUM_COCKPIT_OBJECTS; slot++)
			{
				keep = cockpitSlotLit(slot) && objectNames[slot] != NULL && _stricmp(objectName, objectNames[slot]) == 0;
			}

			if (keep)
			{
				ApplyShaderToObjectFunc(mesh, cockpitShaderObject, (int)objectIndex, 1);
				numKept++;
			}
		}

		OutputGP4PPDebugString("Steering Wheels: " + name + " advanced car shader on " + to_string(numObjects - numKept) + " unlit object(s), " + to_string(numKept) + " lit and LCD object(s) on the cockpit shader");
	}

	bool initParentLinks(BYTE* mesh)
	{
		// Same parent matrix fix-up CGP4Cockpit::LoadMesh applies, with every pointer checked first
		DWORD numObjects = field<DWORD>(mesh, MESH_NUM_OBJECTS);
		BYTE* objects = field<BYTE*>(mesh, MESH_OBJECTS);
		int parent = field<int>(mesh, MESH_PARENT_OBJECT);

		if (numObjects == 0 || numObjects > MAX_MESH_OBJECTS || objects == NULL || parent < 0 || (DWORD)parent >= numObjects)
		{
			return false;
		}

		BYTE* parentRecord = objects + parent * MESH_OBJECT_SIZE;
		BYTE* parentData = field<BYTE*>(parentRecord, MESH_OBJECT_DATA);
		int parentObject = field<int>(parentRecord, MESH_OBJECT_INDEX);

		if (parentData == NULL || parentObject < 0 || (DWORD)parentObject > MAX_MESH_OBJECTS)
		{
			return false;
		}

		BYTE* parentTransforms = field<BYTE*>(parentData, OBJECT_DATA_TRANSFORMS);
		BYTE* parentFlags = field<BYTE*>(parentData, OBJECT_DATA_FLAGS);

		if (parentTransforms == NULL || parentFlags == NULL)
		{
			return false;
		}

		BYTE* rootMatrix = parentTransforms + parentObject * OBJECT_TRANSFORM_SIZE + OBJECT_TRANSFORM_MATRIX;

		for (DWORD objectIndex = 0; objectIndex < numObjects; objectIndex++)
		{
			BYTE* record = objects + objectIndex * MESH_OBJECT_SIZE;
			BYTE* data = field<BYTE*>(record, MESH_OBJECT_DATA);
			int object = field<int>(record, MESH_OBJECT_INDEX);

			if (data == NULL || object < 0 || (DWORD)object > MAX_MESH_OBJECTS || field<BYTE*>(data, OBJECT_DATA_TRANSFORMS) == NULL)
			{
				return false;
			}
		}

		for (DWORD objectIndex = 0; objectIndex < numObjects; objectIndex++)
		{
			BYTE* record = objects + objectIndex * MESH_OBJECT_SIZE;
			BYTE* data = field<BYTE*>(record, MESH_OBJECT_DATA);
			int object = field<int>(record, MESH_OBJECT_INDEX);

			field<BYTE*>(field<BYTE*>(data, OBJECT_DATA_TRANSFORMS), object * OBJECT_TRANSFORM_SIZE + OBJECT_TRANSFORM_PARENT) = rootMatrix;
		}

		field<DWORD>(parentFlags, parentObject * OBJECT_FLAGS_SIZE) |= 1;

		return true;
	}

	void readMapping(BYTE* cockpit, CockpitMapping& mapping)
	{
		memcpy(mapping.selectors, cockpit + COCKPIT_MESH_SELECTORS, sizeof(mapping.selectors));
		memcpy(mapping.indices, cockpit + COCKPIT_OBJECT_INDICES, sizeof(mapping.indices));
	}

	void writeMapping(BYTE* cockpit, const CockpitMapping& mapping)
	{
		memcpy(cockpit + COCKPIT_MESH_SELECTORS, mapping.selectors, sizeof(mapping.selectors));
		memcpy(cockpit + COCKPIT_OBJECT_INDICES, mapping.indices, sizeof(mapping.indices));
	}

	void buildMapping(BYTE* dashMesh, BYTE* wheelMesh, CockpitMapping& mapping)
	{
		// Same lookup as CGP4Cockpit::LoadMesh: dash first, the wheel mesh overrides objects with the same name
		const char** objectNames = MemUtils::addressToPtr<const char*>(cockpitObjectNames);

		for (int i = 0; i < NUM_COCKPIT_OBJECTS; i++)
		{
			mapping.selectors[i] = 0;
			mapping.indices[i] = -1;

			if (objectNames[i] == NULL)
			{
				continue;
			}

			DWORD dashIndex = GetObjectIndexByNameFunc(dashMesh, objectNames[i]);

			if (dashIndex != 0xffffffff)
			{
				mapping.selectors[i] = 0;
				mapping.indices[i] = (int)dashIndex;
			}

			DWORD wheelIndex = GetObjectIndexByNameFunc(wheelMesh, objectNames[i]);

			if (wheelIndex != 0xffffffff)
			{
				mapping.selectors[i] = 1;
				mapping.indices[i] = (int)wheelIndex;
			}
		}
	}

	bool loadCockpitMesh(BYTE* manager, BYTE shader, CockpitMesh& entry)
	{
		// Same mesh settings CGP4Cockpit::LoadMesh uses for cockpit_dash.gp4 and cockpit_wheel.gp4
		BYTE numMipMaps = field<BYTE>(manager, MANAGER_NUM_MIPMAPS);
		field<BYTE>(manager, MANAGER_NUM_MIPMAPS) = 1;

		DWORD meshIndex = AllocateMeshFunc(manager, 0, 0);
		DWORD* meshes = field<DWORD*>(manager, MANAGER_MESHES);
		BYTE* mesh = (meshIndex == 0xffffffff || meshes == NULL) ? NULL : (BYTE*)meshes[meshIndex];

		bool fileLoaded = false;

		if (mesh != NULL)
		{
			field<DWORD>(mesh, 0x22c) = 1;
			field<DWORD>(mesh, 0x230) = 1;
			field<DWORD>(mesh, 0x234) = 1;
			field<DWORD>(mesh, 0x238) = 0;
			field<DWORD>(mesh, 0x224) = 0x40800000;
			field<DWORD>(mesh, 0x220) = 0;
			field<DWORD>(mesh, 0x228) = 0;

			// Textures referenced by the mesh are resolved relative to the mesh's own folder
			fileLoaded = LoadGP4MeshFileFunc(mesh, entry.fileName.c_str(), 0);
		}

		field<BYTE>(manager, MANAGER_NUM_MIPMAPS) = numMipMaps;

		bool prepared = false;

		if (fileLoaded)
		{
			PrepareMeshFunc(mesh, 0, -1);
			field<BYTE>(mesh, MESH_PREPARED) = 1;

			prepared = initParentLinks(mesh);
		}

		BYTE* shaderObject = prepared ? GetShaderFunc(shader) : NULL;

		if (shaderObject == NULL)
		{
			if (fileLoaded)
			{
				hideAllObjects(mesh);
			}

			if (meshIndex != 0xffffffff)
			{
				RemoveMeshFunc(manager, meshIndex);
			}

			return false;
		}

		ApplyShaderToObjectFunc(mesh, shaderObject, -1, 1);

		applyUnlitObjectShader(mesh, shader, "cockpit steering wheel [" + entry.fileName + "]");

		hideAllObjects(mesh);

		entry.loaded = true;
		entry.mesh = mesh;
		entry.meshIndex = meshIndex;

		return true;
	}

	void resetCockpitState()
	{
		cockpitObject = NULL;
		vanillaDashMesh = NULL;
		vanillaWheelMesh = NULL;
		lcdLayoutFiles.clear();
		carLcdLayout.clear();
		lcdLayoutsLoaded = false;
		selectedSet = VANILLA;

		cockpitDashMeshes.clear();
		cockpitWheelMeshes.clear();
		cockpitSets.clear();
		carCockpitSet.assign(numCars, VANILLA);
		selectionLogged.assign(numCars, false);
		externalMeshObjects.clear();
	}

	int findCockpitMesh(const vector<CockpitMesh>& meshes, const string& fileName)
	{
		for (size_t index = 0; index < meshes.size(); index++)
		{
			if (_stricmp(meshes[index].fileName.c_str(), fileName.c_str()) == 0)
			{
				return (int)index;
			}
		}

		return VANILLA;
	}

	BYTE* dashMeshOf(int dash)
	{
		return dash == VANILLA ? vanillaDashMesh : cockpitDashMeshes[dash].mesh;
	}

	BYTE* wheelMeshOf(int wheel)
	{
		return wheel == VANILLA ? vanillaWheelMesh : cockpitWheelMeshes[wheel].mesh;
	}

	string meshFileOf(const vector<CockpitMesh>& meshes, int index)
	{
		return index == VANILLA ? "default" : meshes[index].fileName;
	}

	int loadCarCockpitMesh(BYTE* manager, BYTE shader, vector<CockpitMesh>& meshes, const string& pattern, int carIndex, const string& name)
	{
		// Each file is tried once, every car resolving to the same file shares the result
		string assetName = carsFolderPath(carFileName(pattern, carIndex));
		int index = findCockpitMesh(meshes, assetName);

		if (index != VANILLA)
		{
			if (meshes[index].loaded)
			{
				OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " " + name + " shared [" + assetName + "]");

				return index;
			}

			OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " " + name + " not available, using default [" + assetName + "]");

			return VANILLA;
		}

		CockpitMesh entry;
		entry.loaded = false;
		entry.mesh = NULL;
		entry.meshIndex = 0xffffffff;
		entry.fileName = assetName;

		if (!assetFileExists(assetName))
		{
			OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " " + name + " not found, using default [" + assetName + "]");
		}
		else if (loadCockpitMesh(manager, shader, entry))
		{
			OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " " + name + " loaded [" + assetName + "]");
		}
		else
		{
			OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " " + name + " failed to load, using default [" + assetName + "]");
		}

		meshes.push_back(entry);

		return entry.loaded ? (int)meshes.size() - 1 : VANILLA;
	}

	int findOrAddCockpitSet(int dash, int wheel)
	{
		for (size_t set = 0; set < cockpitSets.size(); set++)
		{
			if (cockpitSets[set].dash == dash && cockpitSets[set].wheel == wheel)
			{
				return (int)set;
			}
		}

		CockpitSet set = {};
		set.dash = dash;
		set.wheel = wheel;

		buildMapping(dashMeshOf(dash), wheelMeshOf(wheel), set.mapping);

		cockpitSets.push_back(set);

		return (int)cockpitSets.size() - 1;
	}

	void loadCockpitMeshes(BYTE* cockpit)
	{
		// A cockpit that was never destroyed through the hooked call cannot be cleaned up anymore, just forget it
		resetCockpitState();

		BYTE* device = field<BYTE*>(cockpit, COCKPIT_DEVICE);
		BYTE* manager = device != NULL ? field<BYTE*>(device, DEVICE_MANAGER) : NULL;
		BYTE* dashMesh = field<BYTE*>(cockpit, COCKPIT_DASH_MESH);
		BYTE* wheelMesh = field<BYTE*>(cockpit, COCKPIT_WHEEL_MESH);

		if (manager == NULL || dashMesh == NULL || wheelMesh == NULL)
		{
			OutputGP4PPDebugString("Steering Wheels: cockpit meshes not loaded by GP4, keeping default cockpit dash and steering wheel");
			return;
		}

		cockpitObject = cockpit;
		vanillaDashMesh = dashMesh;
		vanillaWheelMesh = wheelMesh;
		readMapping(cockpit, vanillaMapping);

		BYTE dashShader = cockpitShader(cockpitDashShaderPush, "cockpit dash");
		BYTE wheelShader = cockpitShader(cockpitWheelShaderPush, "cockpit wheel");

		// GP4's CGP4Cockpit::LoadMesh has already applied its shader to the default wheel
		applyUnlitObjectShader(wheelMesh, wheelShader, "default cockpit steering wheel");

		cockpitDashMeshes.reserve(numCars);
		cockpitWheelMeshes.reserve(numCars);

		for (int carIndex = 0; carIndex < numCars; carIndex++)
		{
			if (!validTeam(carSlot(carIndex)))
			{
				OutputGP4PPDebugString("Steering Wheels: car index " + to_string(carIndex + 1) + " has no valid team, using default cockpit dash and steering wheel");
				continue;
			}

			int dash = dashSettings.enabled ? loadCarCockpitMesh(manager, dashShader, cockpitDashMeshes, dashSettings.fileName, carIndex, "cockpit dash") : VANILLA;
			int wheel = cockpitSettings.enabled ? loadCarCockpitMesh(manager, wheelShader, cockpitWheelMeshes, cockpitSettings.fileName, carIndex, "cockpit steering wheel") : VANILLA;

			if (dash != VANILLA || wheel != VANILLA)
			{
				carCockpitSet[carIndex] = findOrAddCockpitSet(dash, wheel);
			}
		}
	}

	void __fastcall cockpitLoadMeshFunc(BYTE* cockpit, void* /*edx*/, BYTE* device)
	{
		// original function call
		CockpitLoadMeshFunc(cockpit, device);

		if (cockpit != NULL)
		{
			loadCockpitMeshes(cockpit);
		}
	}

	int viewedCar()
	{
		// Same lookup UpdateCockpitView makes right before the hooked call
		int view = MemUtils::addressToValue<int>(currentView);

		if (view < 1)
		{
			return VANILLA;
		}

		return MemUtils::addressToValue<int>(viewCameraCar + (view - 1) * sizeof(DWORD));
	}

	void selectCockpitSet(BYTE* cockpit, int carIndex)
	{
		bool validCar = carIndex >= 0 && carIndex < numCars;
		int wantedSet = validCar ? carCockpitSet[carIndex] : VANILLA;

		// Cars sharing a dash and steering wheel do not need a switch
		if (wantedSet == selectedSet)
		{
			return;
		}

		// Hide everything of the previous meshes; the cockpit update shows the objects of the new mapping again
		if (selectedSet == VANILLA)
		{
			hideAllObjects(vanillaDashMesh);
			hideAllObjects(vanillaWheelMesh);
		}
		else
		{
			hideAllObjects(dashMeshOf(cockpitSets[selectedSet].dash));
			hideAllObjects(wheelMeshOf(cockpitSets[selectedSet].wheel));
		}

		if (wantedSet == VANILLA)
		{
			field<BYTE*>(cockpit, COCKPIT_DASH_MESH) = vanillaDashMesh;
			field<BYTE*>(cockpit, COCKPIT_WHEEL_MESH) = vanillaWheelMesh;
			writeMapping(cockpit, vanillaMapping);
		}
		else
		{
			const CockpitSet& set = cockpitSets[wantedSet];

			field<BYTE*>(cockpit, COCKPIT_DASH_MESH) = dashMeshOf(set.dash);
			field<BYTE*>(cockpit, COCKPIT_WHEEL_MESH) = wheelMeshOf(set.wheel);
			writeMapping(cockpit, set.mapping);

			if (!selectionLogged[carIndex])
			{
				selectionLogged[carIndex] = true;

				OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " cockpit selected, dash [" + meshFileOf(cockpitDashMeshes, set.dash) + "], steering wheel [" + meshFileOf(cockpitWheelMeshes, set.wheel) + "]");
			}
		}

		selectedSet = wantedSet;
	}

	void __fastcall cockpitUpdateFunc(BYTE* cockpit, void* /*edx*/, DWORD steeringAngle, int team)
	{
		// Select the meshes of the viewed car before GP4 updates the cockpit objects; they stay selected for the draw
		if (cockpit != NULL && cockpit == cockpitObject)
		{
			selectCockpitSet(cockpit, viewedCar());
		}

		// original function call
		CockpitUpdateFunc(cockpit, steeringAngle, team);
	}

	void __fastcall cockpitDestructorFunc(BYTE* cockpit, void* /*edx*/)
	{
		if (cockpit != NULL && cockpit == cockpitObject)
		{
			// Hand the vanilla meshes and mappings back to GP4 before it cleans up
			field<BYTE*>(cockpit, COCKPIT_DASH_MESH) = vanillaDashMesh;
			field<BYTE*>(cockpit, COCKPIT_WHEEL_MESH) = vanillaWheelMesh;
			writeMapping(cockpit, vanillaMapping);

			BYTE* device = field<BYTE*>(cockpit, COCKPIT_DEVICE);
			BYTE* manager = device != NULL ? field<BYTE*>(device, DEVICE_MANAGER) : NULL;

			if (manager != NULL)
			{
				// Free our meshes, highest index first
				vector<DWORD> meshIndices;

				for (const vector<CockpitMesh>* meshes : { &cockpitDashMeshes, &cockpitWheelMeshes })
				{
					for (const CockpitMesh& entry : *meshes)
					{
						if (entry.loaded)
						{
							meshIndices.push_back(entry.meshIndex);
						}
					}
				}

				sort(meshIndices.begin(), meshIndices.end(), greater<DWORD>());

				for (DWORD meshIndex : meshIndices)
				{
					RemoveMeshFunc(manager, meshIndex);
				}

				OutputGP4PPDebugString("Steering Wheels: " + to_string(meshIndices.size()) + " cockpit dash and steering wheel mesh(es) freed");
			}

			resetCockpitState();
		}

		// original function call
		CockpitDestructorFunc(cockpit);
	}

	// Every LCD text and value object, in the order GP4 draws them
	vector<BYTE*> lcdObjects(BYTE* lcd)
	{
		vector<BYTE*> objects;

		for (int group = 0; group < LCD_NUM_GROUPS; group++)
		{
			BYTE* manager = field<BYTE*>(lcd, LCD_GROUPS + group * 4);

			if (manager == NULL)
			{
				continue;
			}

			int count = min(field<int>(manager, GROUP_COUNT), GROUP_MAX_OBJECTS);

			for (int i = 0; i < count; i++)
			{
				BYTE* object = field<BYTE*>(manager, GROUP_OBJECTS + i * 4);

				if (object != NULL)
				{
					objects.push_back(object);
				}
			}
		}

		return objects;
	}

	string lcdLanguageName(BYTE* lcd)
	{
		BYTE* language = field<BYTE*>(lcd, LCD_LANGUAGE);

		if (language == NULL)
		{
			return "";
		}

		int selected = field<int>(language, LANGUAGE_SELECTED);

		if (selected < 0 || selected >= NUM_LANGUAGES)
		{
			return "";
		}

		const char* name = field<const char*>(language, LANGUAGE_NAMES + selected * STRING_SIZE + STRING_PTR);

		return name != NULL ? name : "";
	}

	string lcdFontsFolder(BYTE* lcd)
	{
		BYTE* language = field<BYTE*>(lcd, LCD_LANGUAGE);
		const char* folder = language != NULL ? field<const char*>(language, LANGUAGE_FONTS_FOLDER + STRING_PTR) : NULL;

		return folder != NULL ? folder : "";
	}

	// Reads an LCD positions file with GP4's loader, keeping GP4's positions in the LCD objects
	vector<LcdPosition> loadLcdLayout(BYTE* lcd, const string& posFile)
	{
		vector<LcdPosition> positions;

		// GP4's loader opens the file with fopen: only files on disk, never in cars.wad
		if (GetFileAttributesA(posFile.c_str()) == INVALID_FILE_ATTRIBUTES)
		{
			return positions;
		}

		BYTE path[STRING_SIZE];
		BYTE allocator = 0;
		int moved = 0;

		StringConstructFunc(path, posFile.c_str(), &allocator);

		for (BYTE* object : lcdObjects(lcd))
		{
			float x = field<float>(object, OBJECT_POS_X);
			float y = field<float>(object, OBJECT_POS_Y);
			LcdPosition position = { x, y, false };

			if (PosObjectLoadFunc(object, path))
			{
				position.x = field<float>(object, OBJECT_POS_X);
				position.y = field<float>(object, OBJECT_POS_Y);

				// GP4 gives 0, 0 for a key that is not in the file
				position.set = position.x != 0.0f || position.y != 0.0f;
				moved += position.set ? 1 : 0;
			}

			field<float>(object, OBJECT_POS_X) = x;
			field<float>(object, OBJECT_POS_Y) = y;

			positions.push_back(position);
		}

		StringDestructFunc(path);

		OutputGP4PPDebugString("Steering Wheels: LCD positions " + posFile + ": " + to_string(moved) + " of " + to_string(positions.size()) + " moved");

		if (moved == 0)
		{
			positions.clear();
		}

		return positions;
	}

	// Resolves every car's LCD positions file on the first LCD draw of the session, when the LCD objects exist
	void loadLcdLayouts(BYTE* lcd)
	{
		lcdLayoutsLoaded = true;
		carLcdLayout.assign(numCars, VANILLA);

		// Where each cockpit wheel and dash pair shows the LCD text, as the cockpit does: the wheel's LCD object, the dash's when the
		// wheel has none
		for (const CockpitSet& set : cockpitSets)
		{
			BYTE* wheelMesh = wheelMeshOf(set.wheel);
			BYTE* dashMesh = dashMeshOf(set.dash);

			if (wheelMesh == NULL)
			{
				continue;
			}

			string where;

			if (GetObjectIndexByNameFunc(wheelMesh, "LCD") != 0xffffffff)
			{
				where = "LCD on the wheel's LCD object";
			}
			else if (dashMesh != NULL && GetObjectIndexByNameFunc(dashMesh, "LCD") != 0xffffffff)
			{
				where = "LCD on the dash's LCD object";
			}
			else
			{
				where = alwaysShowLcd ? "no LCD object in the wheel or dash, LCD forced (AlwaysShow)" : "no LCD object in the wheel or dash, LCD not shown";
			}

			OutputGP4PPDebugString("Steering Wheels: " + meshFileOf(cockpitWheelMeshes, set.wheel) + " with " + meshFileOf(cockpitDashMeshes, set.dash) + ": " + where);
		}

		if (!lcdSettings.enabled)
		{
			return;
		}

		string language = lcdLanguageName(lcd);
		string fontsFolder = lcdFontsFolder(lcd);

		if (language.empty() || fontsFolder.empty())
		{
			OutputGP4PPDebugString("Steering Wheels: GP4 language or fonts folder not readable, using default LCD positions");

			return;
		}

		map<string, string> variables;
		variables["language"] = language;

		for (int carIndex = 0; carIndex < numCars; carIndex++)
		{
			if (!validTeam(carSlot(carIndex)))
			{
				continue;
			}

			// Positions made for a custom steering wheel are only used by the cars that have it
			if (lcdPerWheel && lcdSettings.autoName)
			{
				int set = carIndex < (int)carCockpitSet.size() ? carCockpitSet[carIndex] : VANILLA;

				if (set == VANILLA || cockpitSets[set].wheel == VANILLA)
				{
					OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " has the default steering wheel, using default LCD positions");

					continue;
				}
			}

			string fileName = fontsFolder + "\\" + replaceVariables(carFileName(lcdSettings.fileName, carIndex), variables);
			int index = VANILLA;

			for (size_t i = 0; i < lcdLayoutFiles.size(); i++)
			{
				if (_stricmp(lcdLayoutFiles[i].fileName.c_str(), fileName.c_str()) == 0)
				{
					index = (int)i;
				}
			}

			bool shared = index != VANILLA;

			if (!shared)
			{
				lcdLayoutFiles.push_back({ fileName, loadLcdLayout(lcd, fileName) });
				index = (int)lcdLayoutFiles.size() - 1;
			}

			bool found = !lcdLayoutFiles[index].positions.empty();

			OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " LCD positions "
				+ (found ? (shared ? "shared" : "loaded") : "not found, using default") + " [" + fileName + "]");

			carLcdLayout[carIndex] = found ? index : VANILLA;
		}
	}

	// Swaps the wheel's positions with the ones in the LCD objects: called once before and once after the draw
	void swapLcdLayout(BYTE* lcd, vector<LcdPosition>& positions)
	{
		vector<BYTE*> objects = lcdObjects(lcd);

		if (objects.size() != positions.size())
		{
			return;
		}

		for (size_t i = 0; i < objects.size(); i++)
		{
			if (positions[i].set)
			{
				swap(field<float>(objects[i], OBJECT_POS_X), positions[i].x);
				swap(field<float>(objects[i], OBJECT_POS_Y), positions[i].y);
			}
		}
	}

	// LCD colours are BGR: GP4's font ignores alpha, so a fourth value is dropped
	BGRA lcdColourFromIni(const vector<short>& values)
	{
		BGRA colour = values;

		return BGRA(colour.getB(), colour.getG(), colour.getR(), 0);
	}

	// Replaces CGP4LCD::Draw's SetFontColour?(font, 0) call: thiscall with 2 stack arguments, matched by __fastcall
	void __fastcall lcdSetFontColourFunc(BYTE* language, void* /*edx*/, int font, DWORD /*colour*/)
	{
		int car = viewedCar();
		DWORD colour = (car >= 0 && car < (int)lcdCarColours.size()) ? lcdCarColours[car] : lcdColour.getColour();

		SetFontColourFunc(language, font, colour);
	}

	// Replaces CGP4LCD::Draw's SetFontScale?(font, 4.8f, 0) call: thiscall with 3 stack arguments, matched by __fastcall
	void __fastcall lcdSetFontScaleFunc(BYTE* language, void* /*edx*/, int font, float scaleY, float scaleX)
	{
		int car = viewedCar();
		float scale = (car >= 0 && car < (int)lcdCarScales.size()) ? lcdCarScales[car] : lcdScale;

		// GP4's scale divides the text size: a larger Scale is a smaller value. scaleX 0 (same as scaleY) stays 0
		SetFontScaleFunc(language, font, scaleY / scale, scaleX / scale);
	}

	// A 5-byte call at callAddress whose target is function
	bool checkCallTarget(DWORD callAddress, DWORD function, const string& name)
	{
		BYTE* call = MemUtils::addressToPtr<BYTE>(callAddress);

		if (call[0] == 0xe8 && callAddress + 5 + *(DWORD*)(call + 1) == function)
		{
			return true;
		}

		OutputGP4PPDebugString("Steering Wheels: unexpected bytes at " + name + ", not patched");

		return false;
	}

	// Registers FontFile for GP4 only, and checks Windows finds FontFace in it
	bool registerLcdFont()
	{
		// GP4's fonts folder, next to GP4.exe: GP4PP.dll and its ini can live elsewhere
		char exePath[MAX_PATH] = "";

		GetModuleFileNameA(NULL, exePath, MAX_PATH);

		string gp4Folder = exePath;
		gp4Folder = gp4Folder.substr(0, gp4Folder.find_last_of("\\/") + 1);

		string path = gp4Folder + "fonts\\" + lcdFontFile;

		if (AddFontResourceExA(path.c_str(), FR_PRIVATE, 0) == 0)
		{
			OutputGP4PPDebugString("Steering Wheels: LCD font not loaded [" + path + "]");

			return false;
		}

		// Windows silently substitutes another font for an unknown face: compare the face it picks
		HDC dc = CreateCompatibleDC(NULL);
		HFONT font = CreateFontA(-16, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, DEFAULT_QUALITY, DEFAULT_PITCH, lcdFontFace.c_str());
		HGDIOBJ old = SelectObject(dc, font);
		char face[LF_FACESIZE] = "";

		GetTextFaceA(dc, LF_FACESIZE, face);
		SelectObject(dc, old);
		DeleteObject(font);
		DeleteDC(dc);

		bool found = _stricmp(face, lcdFontFace.c_str()) == 0;

		OutputGP4PPDebugString("Steering Wheels: LCD font " + (found ? string("loaded") : "face not found, Windows uses " + string(face)) + " [" + path + ", " + lcdFontFace + "]");

		if (!found)
		{
			RemoveFontResourceExA(path.c_str(), FR_PRIVATE, 0);
		}

		return found;
	}

	BYTE* createLcdTrueTypeFont(BYTE* font, BYTE* device, BYTE* folder, BYTE* fileName, BYTE* faceName, int unusedLetter, int maxChars, DWORD colour)
	{
		BYTE allocator = 0;
		BYTE customFace[STRING_SIZE];

		if (lcdCustomFont)
		{
			StringConstructFunc(customFace, lcdFontFace.c_str(), &allocator);
		}

		BYTE* result = FontCreateFunc(font, device, lcdFontSize, folder, fileName, lcdCustomFont ? customFace : faceName, unusedLetter, maxChars, lcdFontWeight, colour);

		if (lcdCustomFont)
		{
			StringDestructFunc(customFace);
		}

		return result;
	}

	// Replaces the 6 TrueType LCD font calls: thiscall with 9 stack arguments, matched by __fastcall
	BYTE* __fastcall lcdTrueTypeFontFunc(BYTE* font, void* /*edx*/, BYTE* device, int /*fontSize*/, BYTE* folder, BYTE* fileName, BYTE* faceName, int unusedLetter, int maxChars, int /*weight*/, DWORD colour)
	{
		return createLcdTrueTypeFont(font, device, folder, fileName, faceName, unusedLetter, maxChars, colour);
	}

	// Replaces the bitmap LCD font call (GP4's TrueType fonts off): thiscall with 4 stack arguments, matched by __fastcall.
	// Both fonts are built in the same HeapAlloc(0xb30) block, so the custom TrueType font takes the bitmap one's place
	BYTE* __fastcall lcdBitmapFontFunc(BYTE* font, void* /*edx*/, BYTE* device, const char* textureName, int maxChars, DWORD colour)
	{
		if (!lcdCustomFont)
		{
			return FontBitmapConstructFunc(font, device, textureName, maxChars, colour);
		}

		// Same folder and file name GP4's TrueType branch passes: there is no fonts\dummy.ttf, so Create registers nothing itself
		BYTE allocator = 0;
		BYTE folder[STRING_SIZE];
		BYTE fileName[STRING_SIZE];

		StringConstructFunc(folder, "fonts", &allocator);
		StringConstructFunc(fileName, "dummy", &allocator);

		BYTE* result = createLcdTrueTypeFont(font, device, folder, fileName, NULL, 'C', maxChars, colour);

		StringDestructFunc(fileName);
		StringDestructFunc(folder);

		return result;
	}

	void __fastcall lcdDrawFunc(BYTE* lcd, void* /*edx*/)
	{
		BYTE* cockpit = MemUtils::addressToValue<BYTE*>(cockpitPointer);
		BYTE* lcdMesh = lcd != NULL ? field<BYTE*>(lcd, LCD_MESH) : NULL;
		BYTE* wheelMesh = (cockpit != NULL && cockpit == cockpitObject) ? field<BYTE*>(cockpit, COCKPIT_WHEEL_MESH) : NULL;
		BYTE* dashMesh = (cockpit != NULL && cockpit == cockpitObject) ? field<BYTE*>(cockpit, COCKPIT_DASH_MESH) : NULL;
		bool custom = wheelMesh != NULL && lcdMesh != NULL && wheelMesh != lcdMesh;
		bool hasLcd = custom && GetObjectIndexByNameFunc(wheelMesh, "LCD") != 0xffffffff;
		bool dashLcd = custom && !hasLcd && dashMesh != NULL && GetObjectIndexByNameFunc(dashMesh, "LCD") != 0xffffffff;

		vector<LcdPosition>* layout = NULL;

		if (!lcdLayoutsLoaded && cockpit != NULL && cockpit == cockpitObject)
		{
			loadLcdLayouts(lcd);
		}

		int car = viewedCar();

		if (car >= 0 && car < (int)carLcdLayout.size() && carLcdLayout[car] != VANILLA)
		{
			layout = &lcdLayoutFiles[carLcdLayout[car]].positions;
		}

		if (hasLcd)
		{
			// GP4 places the text with the LCD object of the wheel it was built with: use the drawn wheel's own
			field<BYTE*>(lcd, LCD_MESH) = wheelMesh;
		}
		else if (dashLcd)
		{
			// The wheel has none: the dash's own LCD, which the cockpit maps the LCD slot to then
			field<BYTE*>(lcd, LCD_MESH) = dashMesh;
		}
		else if (custom && alwaysShowLcd)
		{
			// The default wheel is not placed while another wheel is drawn: put it where the drawn wheel is
			field<BYTE*>(cockpit, COCKPIT_WHEEL_MESH) = lcdMesh;
			CockpitSetMeshTransformsFunc(cockpit, cockpit + COCKPIT_ROTATION_MATRIX, cockpit + COCKPIT_WORLD_MATRIX);
			field<BYTE*>(cockpit, COCKPIT_WHEEL_MESH) = wheelMesh;
		}
		else if (custom)
		{
			// No LCD object and no AlwaysShow: GP4 still draws the text on the default wheel, whose matrix the external pass may have left
			// in front of the camera. A zero matrix collapses the text to a point
			D3DMATRIX hidden = {};

			MeshSetTransformFunc(lcdMesh, &hidden, -1);
		}

		if (layout != NULL)
		{
			swapLcdLayout(lcd, *layout);
		}

		// original function call
		LcdDrawFunc(lcd);

		if (layout != NULL)
		{
			swapLcdLayout(lcd, *layout);
		}

		// The LCD keeps the mesh it was built with, ours are freed with the cockpit
		if (hasLcd || dashLcd)
		{
			field<BYTE*>(lcd, LCD_MESH) = lcdMesh;
		}
	}

	// UpdateDashData keeps the car in ESI and runs its writers inside PUSHAD ... POPAD
	void updateDashData()
	{
		__asm pushad
		__asm call dword ptr[UpdateDashData]
		__asm popad
	}

	// Replaces GP4ScreenTextObject::Draw's DrawTextW?(x, y, 0.01, ...) calls: thiscall with 7 stack arguments, matched by __fastcall.
	// GP4 draws the labels at depth 0.01 and the values at 0, on the screen. The depth test is off for the text, so from any point
	// other than the cockpit eye the labels drift over the screen as the 3D external wheel turns: there they are drawn at 0 too
	void __fastcall lcdTextDrawFunc(BYTE* language, void* /*edx*/, float x, float y, float z, int font, WORD* text, int unused, char linearFilter)
	{
		DrawTextWFunc(language, x, y, externalLcdPass ? 0.0f : z, font, text, unused, linearFilter);
	}

	// Replaces CGP4Font::EndScene's QueueRenderState(D3DRS_ZENABLE, 0): GP4 draws the LCD text without the depth test, fine in the cockpit,
	// but the car and driver in front of the external wheel must hide it. The text still does not write depth
	int __fastcall lcdTextZEnableFunc(BYTE* device, void* /*edx*/, DWORD state, DWORD value)
	{
		// Only when the text is moved onto the surface: on the origin plane of the mesh, the mesh itself could hide all of it
		return DeviceQueueRenderStateFunc(device, state, externalLcdPass && lcdTextDepthTest ? D3DZB_TRUE : value);
	}

	// GP4 keeps the pit menu inputs only for the cockpit car: also for the viewed car whose LCD is on its 3D external wheel
	bool pitMenuInputsOnExternalLcd(BYTE* car)
	{
		return car != NULL && car == externalLcdCar && car == MemUtils::addressToValue<BYTE*>(viewedCarData)
			&& MemUtils::addressToValue<DWORD>(vduLiveViewActive) == 0;
	}

	__declspec(naked) void pitMenuInputsFunc()
	{
		//ESI - car
		__asm pushad
		__asm push ESI
		__asm call pitMenuInputsOnExternalLcd
		__asm add ESP, 4
		__asm mov pitMenuKeepInputs, AL
		__asm popad

		__asm cmp pitMenuKeepInputs, 0
		__asm jne keepInputs
		__asm jmp ClearInputsInPitMenu //original function, returns to GP4

	keepInputs:
		__asm ret
	}

	const ExternalMeshObjects& findExternalMeshObjects(BYTE* mesh, BYTE* wheelMesh = NULL);

	const float MAX_OBJECT_BOUNDS = 1.0e6f;		// past this a corner is GP4's initial box of an object without faces
	const DWORD OBJECT_BOUNDS_CENTRE = 0x08;	// centre_0x8, in the frame the object is drawn in (GetWorldBoundingSphere? transforms it by that matrix alone)
	const float BOX_FRAME_TOLERANCE = 0.0005f;	// mesh units, or 5% of the radius: the box centre matching GP4's centre in the object's frame

	// Which frame the corners of an object's box are in: with useParentMatrix, the object's own (default wheel) or already the mesh's,
	// possibly mirrored (some custom wheels); without it, the object's own world matrix as before
	enum BoxFrame { BOX_OWN_MATRIX, BOX_OBJECT_FRAME, BOX_MESH_FRAME };

	// What objectFacePoint needs besides the box: the matrix the object is drawn with, its transform from the mesh file and GP4's centre
	struct ObjectFrame
	{
		bool parentMatrix;
		D3DMATRIX drawMatrix;
		D3DMATRIX fileMatrix;
		float centre[3];
	};

	// Object-to-world matrix, object-space bounding box and radius of a mesh object, as CGP4MeshObject::ExtendBounds? reaches them.
	// The corners are sorted per axis: a mirrored object can have them swapped in the file
	bool objectBounds(BYTE* mesh, int objectIndex, D3DMATRIX& world, float minCorner[3], float maxCorner[3], float& radius, ObjectFrame* frame = NULL)
	{
		BYTE* objects = field<BYTE*>(mesh, MESH_OBJECTS);

		if (objects == NULL || objectIndex < 0 || (DWORD)objectIndex >= field<DWORD>(mesh, MESH_NUM_OBJECTS))
		{
			return false;
		}

		// With useParentMatrix every object is drawn with the parent's matrix, the only one UpdateMatrices? keeps up to date,
		// after its own transform from the mesh file. Otherwise with its own world matrix
		bool parentMatrix = field<BYTE>(mesh, MESH_PREPARED) != 0;
		int matrixObject = parentMatrix ? field<int>(mesh, MESH_PARENT_OBJECT) : objectIndex;

		if (matrixObject < 0 || (DWORD)matrixObject >= field<DWORD>(mesh, MESH_NUM_OBJECTS))
		{
			return false;
		}

		BYTE* record = objects + objectIndex * MESH_OBJECT_SIZE;
		BYTE* matrixRecord = objects + matrixObject * MESH_OBJECT_SIZE;
		BYTE* data = field<BYTE*>(record, MESH_OBJECT_DATA);
		BYTE* matrixData = field<BYTE*>(matrixRecord, MESH_OBJECT_DATA);
		int index = field<int>(record, MESH_OBJECT_INDEX);
		int matrixIndex = field<int>(matrixRecord, MESH_OBJECT_INDEX);

		if (data == NULL || matrixData == NULL || field<BYTE*>(data, OBJECT_DATA_BOUNDS) == NULL || field<BYTE*>(data, OBJECT_DATA_INFO) == NULL
			|| field<BYTE*>(matrixData, OBJECT_DATA_TRANSFORMS) == NULL)
		{
			return false;
		}

		BYTE* bounds = field<BYTE*>(data, OBJECT_DATA_BOUNDS) + index * OBJECT_BOUNDS_SIZE;
		const D3DMATRIX& drawMatrix = field<D3DMATRIX>(field<BYTE*>(matrixData, OBJECT_DATA_TRANSFORMS), matrixIndex * OBJECT_TRANSFORM_SIZE + OBJECT_TRANSFORM_MATRIX);
		const D3DMATRIX& fileMatrix = field<D3DMATRIX>(field<BYTE*>(data, OBJECT_DATA_INFO), index * OBJECT_INFO_SIZE + OBJECT_INFO_MATRIX);

		const float* first = reinterpret_cast<const float*>(bounds + OBJECT_BOUNDS_MIN);
		const float* second = reinterpret_cast<const float*>(bounds + OBJECT_BOUNDS_MAX);

		world = parentMatrix ? matrixMultiply(fileMatrix, drawMatrix) : drawMatrix;
		radius = field<float>(bounds, OBJECT_BOUNDS_RADIUS);

		if (frame != NULL)
		{
			frame->parentMatrix = parentMatrix;
			frame->drawMatrix = drawMatrix;
			frame->fileMatrix = fileMatrix;
			memcpy(frame->centre, bounds + OBJECT_BOUNDS_CENTRE, sizeof(frame->centre));
		}

		for (int i = 0; i < 3; i++)
		{
			// An object without faces keeps its initial box, out of range or not a number
			if (!(fabsf(first[i]) < MAX_OBJECT_BOUNDS) || !(fabsf(second[i]) < MAX_OBJECT_BOUNDS))
			{
				return false;
			}

			minCorner[i] = min(first[i], second[i]);
			maxCorner[i] = max(first[i], second[i]);
		}

		return radius > 0.0f;
	}

	// World point at the centre of the object's bounding box face towards the driver (back, in world space)
	bool objectFacePoint(BYTE* mesh, int objectIndex, const float back[3], float point[3], BoxFrame* boxFrame = NULL)
	{
		D3DMATRIX world;
		float minCorner[3];
		float maxCorner[3];
		float radius;
		ObjectFrame frame;

		if (!objectBounds(mesh, objectIndex, world, minCorner, maxCorner, radius, &frame))
		{
			return false;
		}

		float boxCentre[3];

		for (int i = 0; i < 3; i++)
		{
			boxCentre[i] = (minCorner[i] + maxCorner[i]) * 0.5f;
		}

		if (!frame.parentMatrix)
		{
			float z = world._31 * back[0] + world._32 * back[1] + world._33 * back[2] > 0.0f ? maxCorner[2] : minCorner[2];

			matrixTransformPoint(world, boxCentre[0], boxCentre[1], z, point);

			if (boxFrame != NULL)
			{
				*boxFrame = BOX_OWN_MATRIX;
			}

			return true;
		}

		// With the parent's matrix GP4's centre is in the mesh's frame. The corners are in the object's frame when their centre is GP4's
		// centre taken back into it, else already in the mesh's, where some wheels have them mirrored: only their extent is used then
		float localCentre[3];

		matrixTransformPoint(matrixInverseAffine(frame.fileMatrix), frame.centre[0], frame.centre[1], frame.centre[2], localCentre);

		float dx = boxCentre[0] - localCentre[0];
		float dy = boxCentre[1] - localCentre[1];
		float dz = boxCentre[2] - localCentre[2];
		bool objectFrame = sqrtf(dx * dx + dy * dy + dz * dz) < max(BOX_FRAME_TOLERANCE, radius * 0.05f);

		float hx = (maxCorner[0] - minCorner[0]) * 0.5f;
		float hy = (maxCorner[1] - minCorner[1]) * 0.5f;
		float hz = (maxCorner[2] - minCorner[2]) * 0.5f;

		// Half the depth of the box along the mesh's z: rotated by the file transform when the corners are in the object's frame
		float depth = objectFrame ? fabsf(frame.fileMatrix._13) * hx + fabsf(frame.fileMatrix._23) * hy + fabsf(frame.fileMatrix._33) * hz : hz;
		bool zTowardsDriver = frame.drawMatrix._31 * back[0] + frame.drawMatrix._32 * back[1] + frame.drawMatrix._33 * back[2] > 0.0f;

		matrixTransformPoint(frame.drawMatrix, frame.centre[0], frame.centre[1], frame.centre[2] + (zTowardsDriver ? depth : -depth), point);

		if (boxFrame != NULL)
		{
			*boxFrame = objectFrame ? BOX_OBJECT_FRAME : BOX_MESH_FRAME;
		}

		return true;
	}

	// The face towards the driver of the frontmost object of the mesh: only its LCD objects (LCD, LCD[0], LCD[1]..., names compared
	// without case, as GetObjectIndexByName does) or all of them
	bool frontFacePoint(BYTE* mesh, const float back[3], bool lcdOnly, float point[3], BoxFrame* boxFrame = NULL)
	{
		BYTE* objects = field<BYTE*>(mesh, MESH_OBJECTS);
		DWORD numObjects = field<DWORD>(mesh, MESH_NUM_OBJECTS);
		bool found = false;
		float closest = 0.0f;

		for (DWORD objectIndex = 0; objects != NULL && numObjects <= MAX_MESH_OBJECTS && objectIndex < numObjects; objectIndex++)
		{
			if (lcdOnly && !isLcdObjectName(meshObjectName(mesh, (int)objectIndex)))
			{
				continue;
			}

			float face[3];
			BoxFrame faceFrame;

			if (objectFacePoint(mesh, (int)objectIndex, back, face, &faceFrame))
			{
				float towardsDriver = face[0] * back[0] + face[1] * back[1] + face[2] * back[2];

				if (!found || towardsDriver > closest)
				{
					memcpy(point, face, sizeof(face));
					closest = towardsDriver;
					found = true;

					if (boxFrame != NULL)
					{
						*boxFrame = faceFrame;
					}
				}
			}
		}

		return found;
	}

	int largestObject(BYTE* mesh, const vector<int>& objectIndices)
	{
		int largest = -1;
		float largestRadius = 0.0f;

		for (int objectIndex : objectIndices)
		{
			D3DMATRIX world;
			float minCorner[3];
			float maxCorner[3];
			float radius;

			if (objectBounds(mesh, objectIndex, world, minCorner, maxCorner, radius) && radius > largestRadius)
			{
				largest = objectIndex;
				largestRadius = radius;
			}
		}

		return largest;
	}

	// The steering wheel body of a mesh without an LCD object: its static object with the largest bounding sphere, or its largest
	// object when none of them has a name of GP4's cockpit objects
	int mainWheelObject(BYTE* mesh)
	{
		int mainObject = largestObject(mesh, findExternalMeshObjects(mesh).statics);

		if (mainObject == -1)
		{
			DWORD numObjects = field<DWORD>(mesh, MESH_NUM_OBJECTS);
			vector<int> allObjects;

			for (DWORD objectIndex = 0; numObjects <= MAX_MESH_OBJECTS && objectIndex < numObjects; objectIndex++)
			{
				allObjects.push_back((int)objectIndex);
			}

			mainObject = largestObject(mesh, allObjects);
		}

		return mainObject;
	}

	enum LcdTextSurface { LCD_SURFACE_NONE, LCD_SURFACE_LCD, LCD_SURFACE_MAIN, LCD_SURFACE_MESH };

	// Where the text of a 3D wheel lies: its LCD object, else (or with AlwaysShow) the wheel body, else the frontmost object of the mesh,
	// so the text is depth-tested whenever the mesh has one usable object
	LcdTextSurface lcdSurfacePoint(BYTE* mesh, bool hasLcd, const float back[3], float point[3], BoxFrame& boxFrame)
	{
		if (hasLcd && frontFacePoint(mesh, back, true, point, &boxFrame))
		{
			return LCD_SURFACE_LCD;
		}

		if (objectFacePoint(mesh, mainWheelObject(mesh), back, point, &boxFrame))
		{
			return LCD_SURFACE_MAIN;
		}

		return frontFacePoint(mesh, back, false, point, &boxFrame) ? LCD_SURFACE_MESH : LCD_SURFACE_NONE;
	}

	// Replaces CGP4LCD::Draw's FlushAllTextBatches?: GP4 draws the text on the origin plane of the mesh, which can be behind the screen.
	// During our pass every label and value is moved together onto the LCD surface, so they keep their places on it
	void __fastcall lcdTextFlushFunc(BYTE* language, void* /*edx*/, const D3DMATRIX* world)
	{
		if (!externalLcdPass || !lcdTextSurfaceSet || world == NULL)
		{
			FlushAllTextBatchesFunc(language, world);
			return;
		}

		float z = matrixLocalZ(*world, lcdTextSurface);
		float distance = fabsf(z) * sqrtf(world->_31 * world->_31 + world->_32 * world->_32 + world->_33 * world->_33);
		// A dash LCD can sit well off the dash's origin plane; the limit only guards the guessed surfaces (main object, whole mesh)
		bool usable = lcdTextSurfaceIsLcd || distance < LCD_TEXT_MAX_DEPTH;

		if (find(lcdTextDepthLogged.begin(), lcdTextDepthLogged.end(), lcdTextSurfaceMesh) == lcdTextDepthLogged.end())
		{
			lcdTextDepthLogged.push_back(lcdTextSurfaceMesh);

			string meshName = lcdTextSurfaceMesh != NULL ? string(reinterpret_cast<char*>(lcdTextSurfaceMesh + MESH_FILE_NAME)) : "flat steering wheel";

			OutputGP4PPDebugString("Steering Wheels: external LCD text depth " + to_string(z) + ", " + to_string(distance) + " world units" + (usable ? "" : ", too far, ignored") + " [" + meshName + "]");
		}

		if (!usable)
		{
			// Left where GP4 puts it, so drawn without the depth test as in the cockpit
			lcdTextDepthTest = false;

			FlushAllTextBatchesFunc(language, world);
			return;
		}

		D3DMATRIX shifted = matrixMultiply(matrixTranslation(0.0f, 0.0f, z), *world);

		FlushAllTextBatchesFunc(language, &shifted);
	}

	// GP4 only fills and draws the LCD in the cockpit view: do both for the viewed car's 3D external wheel, as if it were the cockpit car
	void drawExternalLcd(BYTE* device, BYTE* mesh, BYTE* dashMesh, const D3DMATRIX& world, int carIndex)
	{
		BYTE* lcd = MemUtils::addressToValue<BYTE*>(lcdPointer);
		BYTE* data = carDynamicData.empty() ? NULL : carDynamicData[carIndex];
		BYTE* cockpit = MemUtils::addressToValue<BYTE*>(cockpitPointer);
		BYTE* lcdMesh = lcd != NULL ? field<BYTE*>(lcd, LCD_MESH) : NULL;

		if (data == NULL || lcdMesh == NULL || MemUtils::addressToValue<DWORD>(vduLiveViewActive) != 0)
		{
			return;
		}

		BYTE* textMesh = mesh;
		BYTE* surfaceMesh = mesh;	// where the text surface is looked for: the 3D wheel, or the dash with the LCD

		if (mesh == NULL || GetObjectIndexByNameFunc(mesh, "LCD") == 0xffffffff)
		{
			if (mesh != NULL && dashMesh != NULL && GetObjectIndexByNameFunc(dashMesh, "LCD") != 0xffffffff)
			{
				// The car's dash has the LCD, as the cockpit uses then: it was just placed on the car by drawExternalDash
				textMesh = dashMesh;
				surfaceMesh = dashMesh;
			}
			else
			{
				// Flat wheels follow the car's cockpit wheel or dash, 3D wheels without an LCD object show it only with AlwaysShow
				BYTE* cockpitWheel = mesh == NULL ? externalWheelMesh(cockpit, carIndex) : mesh;
				BYTE* cockpitDash = mesh == NULL ? externalDashMesh(cockpit, carIndex) : NULL;
				bool wheelHasLcd = cockpitWheel == NULL || GetObjectIndexByNameFunc(cockpitWheel, "LCD") != 0xffffffff
					|| (cockpitDash != NULL && GetObjectIndexByNameFunc(cockpitDash, "LCD") != 0xffffffff);

				if ((!wheelHasLcd && !alwaysShowLcd) || lcdMesh == mesh || GetObjectIndexByNameFunc(lcdMesh, "LCD") == 0xffffffff)
				{
					return;
				}

				// Same as AlwaysShow in the cockpit: the default wheel, placed where this car's wheel is, places the text
				textMesh = lcdMesh;

				MeshSetTransformFunc(textMesh, &world, -1);
				MeshUpdateTransformsFunc(textMesh, -1, 0);
			}
		}

		// Where the text goes: the face of the LCD object towards the driver, of the wheel body with AlwaysShow, or the flat wheel itself
		BYTE* car = carAt(carIndex);

		lcdTextSurfaceSet = false;
		lcdTextSurfaceIsLcd = false;
		lcdTextSurfaceMesh = surfaceMesh;

		if (car != NULL)
		{
			const D3DMATRIX& carMatrix = field<D3DMATRIX>(car, CAR_MATRIX);
			float back[3] = { -carMatrix._31, -carMatrix._32, -carMatrix._33 };
			float length = sqrtf(back[0] * back[0] + back[1] * back[1] + back[2] * back[2]);

			if (mesh == NULL)
			{
				// The mesh origin is the centre of the flat quad
				lcdTextSurface[0] = world._41;
				lcdTextSurface[1] = world._42;
				lcdTextSurface[2] = world._43;
				lcdTextSurfaceSet = true;
			}
			else
			{
				BoxFrame boxFrame = BOX_OWN_MATRIX;
				LcdTextSurface surface = lcdSurfacePoint(surfaceMesh, textMesh == surfaceMesh, back, lcdTextSurface, boxFrame);

				lcdTextSurfaceSet = surface != LCD_SURFACE_NONE;
				lcdTextSurfaceIsLcd = surface == LCD_SURFACE_LCD;

				if (lcdTextSurfaceSet && find(lcdTextSurfaceLogged.begin(), lcdTextSurfaceLogged.end(), surfaceMesh) == lcdTextSurfaceLogged.end())
				{
					lcdTextSurfaceLogged.push_back(surfaceMesh);

					const char* surfaceNames[] = { "", "the LCD object", "the main object", "the whole mesh" };
					const char* frameNames[] = { "object matrix", "box in object frame", "box in mesh frame" };

					OutputGP4PPDebugString("Steering Wheels: external LCD text on " + string(surfaceNames[surface]) + " (" + frameNames[boxFrame] + ") [" + string(reinterpret_cast<char*>(surfaceMesh + MESH_FILE_NAME)) + "]");
				}
			}

			for (int i = 0; lcdTextSurfaceSet && length > 0.0f && i < 3; i++)
			{
				lcdTextSurface[i] += back[i] / length * LCD_TEXT_SURFACE_OFFSET;
			}
		}

		if (!lcdTextSurfaceSet && find(lcdTextDepthLogged.begin(), lcdTextDepthLogged.end(), surfaceMesh) == lcdTextDepthLogged.end())
		{
			lcdTextDepthLogged.push_back(surfaceMesh);

			string meshName = surfaceMesh != NULL ? string(reinterpret_cast<char*>(surfaceMesh + MESH_FILE_NAME)) : "flat steering wheel";

			OutputGP4PPDebugString("Steering Wheels: external LCD surface not found, text drawn without the depth test [" + meshName + "]");
		}

		if (!lcdLayoutsLoaded && cockpit != NULL && cockpit == cockpitObject)
		{
			loadLcdLayouts(lcd);
		}

		BYTE* camera = MemUtils::addressToPtr<BYTE>(currentCamera);
		BYTE** cockpitCar = MemUtils::addressToPtr<BYTE*>(cockpitCarData);
		BYTE oldCamera = *camera;
		BYTE* oldCockpitCar = *cockpitCar;
		BYTE oldRaceFlags = field<BYTE>(data, CAR_DATA_RACE_FLAGS);

		*camera = CAMERA_COCKPIT;
		*cockpitCar = data;
		*MemUtils::addressToPtr<BYTE>(lcdForceRefresh) = 1;	// what RenderGameFrame does every cockpit frame

		updateDashData();
		LcdUpdateFunc(lcd);

		vector<LcdPosition>* layout = NULL;

		if (carIndex < (int)carLcdLayout.size() && carLcdLayout[carIndex] != VANILLA)
		{
			layout = &lcdLayoutFiles[carLcdLayout[carIndex]].positions;
		}

		// The text is placed with the LCD object of the external mesh, which was just placed on the car
		field<BYTE*>(lcd, LCD_MESH) = textMesh;

		if (layout != NULL)
		{
			swapLcdLayout(lcd, *layout);
		}

		// EndScene turns the depth test off and leaves it off: what is drawn after this, the other cars' wheels included, needs it back
		DWORD zEnable = D3DZB_TRUE;
		DWORD zBias = 0;

		DeviceGetRenderStateFunc(device, D3DRS_ZENABLE, &zEnable);
		DeviceGetRenderStateFunc(device, D3DRS_ZBIAS, &zBias);

		lcdTextDepthTest = lcdTextZEnablePatched && lcdTextFlushPatched && lcdTextSurfaceSet;

		if (lcdTextDepthTest)
		{
			DeviceQueueRenderStateFunc(device, D3DRS_ZBIAS, LCD_TEXT_ZBIAS);
		}

		// The original Draw, the colour, scale and font hooks pick this car through viewedCar()
		externalLcdPass = true;
		LcdDrawFunc(lcd);
		externalLcdPass = false;
		externalLcdCar = data;

		DeviceQueueRenderStateFunc(device, D3DRS_ZENABLE, zEnable);
		DeviceQueueRenderStateFunc(device, D3DRS_ZBIAS, zBias);

		if (layout != NULL)
		{
			swapLcdLayout(lcd, *layout);
		}

		field<BYTE*>(lcd, LCD_MESH) = lcdMesh;

		*camera = oldCamera;
		*cockpitCar = oldCockpitCar;
		field<BYTE>(data, CAR_DATA_RACE_FLAGS) = (field<BYTE>(data, CAR_DATA_RACE_FLAGS) & ~RACE_FLAG_DASH_RESET) | (oldRaceFlags & RACE_FLAG_DASH_RESET);

		// The font changes the device state: the next mesh sets its shader again
		field<BYTE*>(device, DEVICE_CURRENT_SHADER) = NULL;
	}

	//
	// 3D external steering wheels
	//

	float externalWheelAngle(BYTE* car)
	{
		// Same wrap and clamp the flat external wheel uses
		const float pi = 3.1415927f;
		float angle = field<float>(car, CAR_STEERING_ANGLE);

		if (angle < 0.0f)
		{
			angle += 2.0f * pi;
		}

		if (angle > pi)
		{
			angle -= 2.0f * pi;
		}

		return max(-pi / 2.0f, min(pi / 2.0f, angle));
	}

	bool tweakerSteerPosition(BYTE* car, float& x, float& y, float& z)
	{
		if (!tweakerSteerPosChecked)
		{
			tweakerSteerPosChecked = true;

			Tweaker* tweaker = Tweaker::getInstance();

			if (tweaker != NULL && tweaker->isEnabled() && tweaker->getTweakState("SteerPos"))
			{
				tweakerSteerPos = MemUtils::addressToPtr<float[3]>(tweakerSteerPosTable);
			}

			OutputGP4PPDebugString("Steering Wheels: GP4 Tweaker SteerPos " + string(tweakerSteerPos != NULL ? "enabled, used for the 3D external steering wheels" : "not enabled"));
		}

		if (tweakerSteerPos == NULL)
		{
			return false;
		}

		// Same driver lookup as Tweaker
		int driver = min((int)(field<DWORD>(car, CAR_DRIVER_INDEX) & 0x3f), TWEAKER_STEER_POS_DRIVERS - 1);

		x = tweakerSteerPos[driver][0];
		y = tweakerSteerPos[driver][1];
		z = tweakerSteerPos[driver][2];

		return true;
	}

	// Same offsets the flat wheel gets: GP4 Tweaker's per-car SteerPos when enabled, GP4's team offsets otherwise
	void externalWheelOffsets(BYTE* car, int team, float& offsetX, float& offsetY, float& offsetZ)
	{
		offsetX = 0.0f;

		if (!tweakerSteerPosition(car, offsetX, offsetY, offsetZ))
		{
			offsetY = MemUtils::addressToValue<float>(stWheelTeamOffsets + team * 8);
			offsetZ = MemUtils::addressToValue<float>(stWheelTeamOffsets + team * 8 + 4);
		}
	}

	D3DMATRIX externalWheelMatrix(BYTE* car, int team, bool flat = false)
	{
		// The mesh origin is the rotation point: placed at the centre of the flat wheel, turned and tilted like in the cockpit
		float offsetX, offsetY, offsetZ;

		externalWheelOffsets(car, team, offsetX, offsetY, offsetZ);

		float wheelY = MemUtils::addressToValue<float>(stWheelY);
		float wheelZ = MemUtils::addressToValue<float>(stWheelZ);
		float tilt = MemUtils::addressToValue<float>(cockpitWheelTilt);

		if (flat)
		{
			// As the flat wheel: turned around its own origin, g_stWheelY below the centre of its front quad, and not tilted
			D3DMATRIX world = matrixMultiply(matrixScaling(cockpitMeshScale), matrixTranslation(0.0f, wheelY, wheelZ));
			world = matrixMultiply(world, matrixRotationZ(externalWheelAngle(car)));
			world = matrixMultiply(world, matrixTranslation(offsetX, offsetY, offsetZ));

			return matrixMultiply(world, field<D3DMATRIX>(car, CAR_MATRIX));
		}

		D3DMATRIX world = matrixMultiply(matrixScaling(cockpitMeshScale), matrixRotationZ(externalWheelAngle(car)));
		world = matrixMultiply(world, matrixRotationX(tilt));
		world = matrixMultiply(world, matrixTranslation(offsetX, offsetY + wheelY, offsetZ + wheelZ));

		return matrixMultiply(world, field<D3DMATRIX>(car, CAR_MATRIX));
	}

	// Dash and wheel offsets of CGP4Cockpit::SetMeshTransforms for a car, what it would get in the cockpit: GP4 Tweaker's absolute
	// CptDashPos / CptSteerPos per driver when enabled, as g_cockpitMeshOffsets only holds the viewed car's then; GP4's otherwise
	void cockpitMeshOffsetsFor(BYTE* car, float offsets[6])
	{
		if (!tweakerCptPosChecked)
		{
			tweakerCptPosChecked = true;

			Tweaker* tweaker = Tweaker::getInstance();

			if (tweaker != NULL && tweaker->isEnabled())
			{
				if (tweaker->getTweakState("CptDashPos"))
				{
					tweakerCptDashPos = MemUtils::addressToPtr<float[3]>(tweakerCptDashPosTable);
				}

				if (tweaker->getTweakState("CptSteerPos"))
				{
					tweakerCptSteerPos = MemUtils::addressToPtr<float[3]>(tweakerCptSteerPosTable);
				}
			}

			OutputGP4PPDebugString("Steering Wheels: GP4 Tweaker CptDashPos " + string(tweakerCptDashPos != NULL ? "enabled" : "not enabled")
				+ ", CptSteerPos " + string(tweakerCptSteerPos != NULL ? "enabled" : "not enabled") + ", used for the external cockpit dashes");
		}

		bool tweakerCptPos = tweakerCptDashPos != NULL || tweakerCptSteerPos != NULL;
		const float* gp4Offsets = (MemUtils::addressToValue<BYTE>(cockpitMeshOffsetsGuard) & 1) != 0 && !tweakerCptPos
			? MemUtils::addressToPtr<float>(cockpitMeshOffsets) : GP4_COCKPIT_MESH_OFFSETS;

		memcpy(offsets, gp4Offsets, 6 * sizeof(float));

		// Same driver lookup as Tweaker: entry 0 past the table
		DWORD driver = field<DWORD>(car, CAR_DRIVER_INDEX) & 0x3f;

		if (driver >= TWEAKER_CPT_POS_DRIVERS)
		{
			driver = 0;
		}

		if (tweakerCptDashPos != NULL)
		{
			memcpy(offsets, tweakerCptDashPos[driver], 3 * sizeof(float));
		}

		if (tweakerCptSteerPos != NULL)
		{
			memcpy(offsets + 3, tweakerCptSteerPos[driver], 3 * sizeof(float));
		}
	}

	// The dash from the 3D external wheel, as the cockpit places the two meshes in the same frame: the wheel origin where SteerPos
	// (or GP4's team offsets) puts it, plus the cockpit's dash offset from the wheel (CptDashPos - CptSteerPos with GP4 Tweaker,
	// GP4's otherwise), both at the wheel's scale. The wheel's turn and tilt are around its own origin, so they don't move the dash.
	// With DashPosition the dash offset is the car's ExternalCockpits.ini position, or GP4's default one, instead of CptDashPos.
	// The dash mesh itself is scaled by DashScale, around its own origin, which doesn't move it
	D3DMATRIX externalDashMatrix(BYTE* car, int team, int carIndex)
	{
		float offsets[6];
		float wheelX, wheelY, wheelZ;

		cockpitMeshOffsetsFor(car, offsets);
		externalWheelOffsets(car, team, wheelX, wheelY, wheelZ);

		if (cockpitDashPosition)
		{
			bool set = carIndex >= 0 && carIndex < (int)dashPositions.size() && dashPositions[carIndex].set;

			offsets[0] = set ? dashPositions[carIndex].x : GP4_COCKPIT_MESH_OFFSETS[0];
			offsets[1] = set ? dashPositions[carIndex].y : GP4_COCKPIT_MESH_OFFSETS[1];
			offsets[2] = set ? dashPositions[carIndex].z : GP4_COCKPIT_MESH_OFFSETS[2];
		}

		float x = wheelX + cockpitMeshScale * (offsets[0] - offsets[3]);
		float y = wheelY + MemUtils::addressToValue<float>(stWheelY) + cockpitMeshScale * (offsets[1] - offsets[4]);
		float z = wheelZ + MemUtils::addressToValue<float>(stWheelZ) + cockpitMeshScale * (offsets[2] - offsets[5]);

		D3DMATRIX world = matrixMultiply(matrixScaling(cockpitDashScale), matrixTranslation(x, y, z));

		return matrixMultiply(world, field<D3DMATRIX>(car, CAR_MATRIX));
	}

	// LCD on the viewed car's flat external wheel: the default cockpit wheel, placed where the flat wheel is, places the text
	void drawFlatWheelLcd(BYTE* device, int skipCar)
	{
		BYTE* lodManager = MemUtils::addressToValue<BYTE*>(lodManagerPointer);
		int carIndex = viewedCar();

		if (device == NULL || lodManager == NULL || carIndex < 0 || carIndex >= numCars || carIndex == skipCar
			|| MemUtils::addressToValue<BYTE>(currentCamera) == CAMERA_COCKPIT)
		{
			return;
		}

		BYTE* car = carAt(carIndex);
		int team = car != NULL ? field<int>(car, CAR_TEAM_INDEX) : -1;

		if (car == NULL || team < 0 || team >= numTeams || field<BYTE>(car, CAR_WHEEL_VISIBLE) == 0)
		{
			return;
		}

		float maxDistance = MemUtils::addressToValue<float>(stWheelMaxDistance);
		DWORD numEntries = field<DWORD>(lodManager, LOD_NUM_ENTRIES);
		BYTE* entry = lodManager + LOD_ENTRIES;

		// Same checks GP4 makes before drawing the car's flat wheel
		for (DWORD entryIndex = 0; entryIndex < numEntries; entryIndex++, entry += LOD_ENTRY_SIZE)
		{
			if (field<int>(entry, LOD_ENTRY_CAR) != carIndex)
			{
				continue;
			}

			if (field<BYTE>(entry, LOD_ENTRY_VISIBLE) != 0 && field<float>(entry, LOD_ENTRY_DISTANCE) < maxDistance)
			{
				if (numDynamicData > 0)
				{
					updateCarDynamicData();
				}

				drawExternalLcd(device, NULL, NULL, externalWheelMatrix(car, team, true), carIndex);
			}

			return;
		}
	}

	BYTE* externalWheelMesh(BYTE* cockpit, int carIndex)
	{
		// The car's own cockpit wheel, whichever one the cockpit has selected for the viewed car
		if (cockpit == NULL)
		{
			return NULL;
		}

		if (cockpit == cockpitObject && vanillaWheelMesh != NULL)
		{
			int set = carCockpitSet[carIndex];

			return set == VANILLA ? vanillaWheelMesh : wheelMeshOf(cockpitSets[set].wheel);
		}

		// Cockpit patch not active, only the default wheel
		return field<BYTE*>(cockpit, COCKPIT_WHEEL_MESH);
	}

	BYTE* externalDashMesh(BYTE* cockpit, int carIndex)
	{
		// The car's own cockpit dash, as externalWheelMesh picks the wheel
		if (cockpit == NULL)
		{
			return NULL;
		}

		if (cockpit == cockpitObject && vanillaDashMesh != NULL)
		{
			int set = carCockpitSet[carIndex];

			return set == VANILLA ? vanillaDashMesh : dashMeshOf(cockpitSets[set].dash);
		}

		return field<BYTE*>(cockpit, COCKPIT_DASH_MESH);
	}

	int findObject(BYTE* mesh, int cockpitObject)
	{
		const char* name = MemUtils::addressToPtr<const char*>(cockpitObjectNames)[cockpitObject];

		if (name == NULL)
		{
			return -1;
		}

		DWORD objectIndex = GetObjectIndexByNameFunc(mesh, name);

		return objectIndex == 0xffffffff ? -1 : (int)objectIndex;
	}

	// A dash's object only counts when the car's wheel doesn't have the same name, as the wheel's replaces it in the cockpit
	int findOwnObject(BYTE* mesh, BYTE* wheelMesh, int cockpitObject)
	{
		int objectIndex = findObject(mesh, cockpitObject);

		return objectIndex != -1 && wheelMesh != NULL && findObject(wheelMesh, cockpitObject) != -1 ? -1 : objectIndex;
	}

	const ExternalMeshObjects& findExternalMeshObjects(BYTE* mesh, BYTE* wheelMesh)
	{
		pair<BYTE*, BYTE*> key = make_pair(mesh, wheelMesh);
		auto found = externalMeshObjects.find(key);

		if (found != externalMeshObjects.end())
		{
			return found->second;
		}

		ExternalMeshObjects& meshObjects = externalMeshObjects[key];
		vector<int>& objects = meshObjects.statics;
		string meshType = wheelMesh == NULL ? "steering wheel" : "dash";

		// Every slot object of its own: a dash hides these at rest, its body keeps the drawn flag it was loaded with
		for (int slot = 0; slot < NUM_COCKPIT_OBJECTS; slot++)
		{
			int objectIndex = findOwnObject(mesh, wheelMesh, slot);

			if (objectIndex != -1)
			{
				meshObjects.slots.push_back(objectIndex);

				if (cockpitSlotLit(slot))
				{
					meshObjects.litSlots.push_back(objectIndex);
				}
			}
		}

		// Rev lights, same objects CGP4Cockpit::SetRevLights uses
		int numRevLights = 0;

		for (int light = 0; light < NUM_REV_LIGHTS; light++)
		{
			for (int side = 0; side < 2; side++)
			{
				int revOn = (side == 0 ? COCKPIT_LEFT_REV1_ON : COCKPIT_RIGHT_REV1_ON) + light * 2;

				meshObjects.revOn[side][light] = findOwnObject(mesh, wheelMesh, revOn);

				if (meshObjects.revOn[side][light] != -1)
				{
					numRevLights++;
				}
			}
		}

		// Flag lights and gears, same objects CGP4Cockpit::SetFlagLights and UpdateDisplayObjects use
		int numFlagLights = 0;
		int numGears = 0;

		for (int light = 0; light < NUM_FLAG_LIGHTS; light++)
		{
			for (int side = 0; side < 2; side++)
			{
				int flagOn = (side == 0 ? COCKPIT_LEFT_FLAG1_ON : COCKPIT_RIGHT_FLAG1_ON) + light * 2;

				meshObjects.flagOn[side][light] = findOwnObject(mesh, wheelMesh, flagOn);

				if (meshObjects.flagOn[side][light] != -1)
				{
					numFlagLights++;
				}
			}
		}

		for (int gear = 0; gear < NUM_GEARS; gear++)
		{
			meshObjects.gears[gear] = findOwnObject(mesh, wheelMesh, COCKPIT_GEAR_R + gear);

			if (meshObjects.gears[gear] != -1)
			{
				numGears++;
			}
		}

		// LEDs and opposition spread, same objects CGP4Cockpit::SetLedIndex and UpdateDisplayObjects use
		for (int led = 0; led < NUM_LEDS; led++)
		{
			meshObjects.ledOn[led] = findOwnObject(mesh, wheelMesh, COCKPIT_LED01_ON + led * 2);
			meshObjects.ledOff[led] = findOwnObject(mesh, wheelMesh, COCKPIT_LED01_ON + led * 2 + 1);
		}

		for (int spread = 0; spread < NUM_OPPOSITION_SPREADS; spread++)
		{
			meshObjects.oppositionSpreads[spread] = findOwnObject(mesh, wheelMesh, COCKPIT_OPPOSITION_SPREAD_1 + spread);
		}

		// What the cockpit shows when nothing is lit: the steering wheel itself, Warning_off and the LEDs in their off state
		for (int cockpitObject : COCKPIT_STATIC_OBJECTS)
		{
			int objectIndex = findOwnObject(mesh, wheelMesh, cockpitObject);

			if (objectIndex != -1)
			{
				objects.push_back(objectIndex);

				if (cockpitSlotLit(cockpitObject))
				{
					meshObjects.litStatics.push_back(objectIndex);
				}
			}
		}

		// The unlit ones the advanced car shader draws get the track shadow from a pass of their own
		BYTE* advancedShader = GetShaderFunc(ADVANCED_CAR_SHADER);

		for (int objectIndex : objects)
		{
			if (advancedShader != NULL && GetObjectShaderFunc(mesh, objectIndex) == advancedShader
				&& find(meshObjects.litStatics.begin(), meshObjects.litStatics.end(), objectIndex) == meshObjects.litStatics.end())
			{
				meshObjects.advancedStatics.push_back(objectIndex);
			}
		}

		// The LCD, which the cockpit draws over the steering wheel in its lit pass: names compare without case. A dash's only when
		// the car's wheel has none, as the wheel's LCD replaces it in the cockpit (the split LCD[n] parts follow the same rule)
		bool lcdOwned = wheelMesh == NULL || findExternalMeshObjects(wheelMesh).lcds.empty();
		DWORD numMeshObjects = field<DWORD>(mesh, MESH_NUM_OBJECTS);

		for (DWORD objectIndex = 0; lcdOwned && field<BYTE*>(mesh, MESH_OBJECTS) != NULL && numMeshObjects <= MAX_MESH_OBJECTS && objectIndex < numMeshObjects; objectIndex++)
		{
			if (isLcdObjectName(meshObjectName(mesh, (int)objectIndex)))
			{
				meshObjects.lcds.push_back((int)objectIndex);
			}
		}

		OutputGP4PPDebugString("Steering Wheels: 3D external steering wheel uses " + to_string(objects.size()) + " static object(s) (" + to_string(meshObjects.advancedStatics.size()) + " with the advanced car shader), " + to_string(numRevLights) + " rev light(s), " + to_string(numFlagLights) + " flag light(s) and " + to_string(numGears) + " gear(s) of the cockpit " + meshType + " mesh at " + MemUtils::dwordToString(PtrToUlong(mesh)));

		// Other displays, counted per display as their objects are often part of the dash mesh instead
		string displayCounts;

		for (const DisplayGroup& group : COCKPIT_DISPLAY_GROUPS)
		{
			int numObjects = 0;

			for (int slot = group.first; slot <= group.last; slot++)
			{
				int objectIndex = findOwnObject(mesh, wheelMesh, slot);

				if (objectIndex != -1)
				{
					meshObjects.displays.push_back(make_pair(slot, objectIndex));
					numObjects++;
				}
			}

			displayCounts += (displayCounts.empty() ? "" : ", ") + string(group.name) + " " + to_string(numObjects);
		}

		OutputGP4PPDebugString("Steering Wheels: display objects of the cockpit " + meshType + " mesh at " + MemUtils::dwordToString(PtrToUlong(mesh)) + ": " + displayCounts);

		return meshObjects;
	}

	void showStaticObjects(BYTE* mesh, const ExternalMeshObjects& meshObjects)
	{
		// Once per mesh and draw: only the static objects
		if (find(drawnMeshes.begin(), drawnMeshes.end(), mesh) != drawnMeshes.end())
		{
			return;
		}

		hideAllObjects(mesh);

		for (int objectIndex : meshObjects.statics)
		{
			SetObjectVisibleFunc(mesh, 1, objectIndex);
		}

		drawnMeshes.push_back(mesh);
	}

	void setStaticObjects(BYTE* mesh, const ExternalMeshObjects& meshObjects, bool visible)
	{
		for (int objectIndex : meshObjects.statics)
		{
			SetObjectVisibleFunc(mesh, visible ? 1 : 0, objectIndex);
		}
	}

	void showObject(BYTE* mesh, int objectIndex, bool visible)
	{
		if (objectIndex != -1)
		{
			SetObjectVisibleFunc(mesh, visible ? 1 : 0, objectIndex);
		}
	}

	// The LCD objects, only in the draw without the track shadow, as the cockpit draws them in its lit pass
	void showLcdObjects(BYTE* mesh, const ExternalMeshObjects& meshObjects, bool visible)
	{
		for (int objectIndex : meshObjects.lcds)
		{
			showObject(mesh, objectIndex, visible);
		}
	}

	// The LED GP4 lights for the difficulty (DashWriteLedIndex, SetLedIndex): Rookie LED05 ... Ace LED01, -1 for none
	int litLed()
	{
		int difficulty = MemUtils::addressToValue<WORD>(difficultyLevel);

		return difficulty >= 0 && difficulty < NUM_LEDS ? NUM_LEDS - 1 - difficulty : -1;
	}

	// The lit LED's off object, in every draw of the car: the cockpit swaps it for the on one
	void hideLitLedOff(BYTE* mesh, const ExternalMeshObjects& meshObjects)
	{
		int led = litLed();

		if (led != -1)
		{
			showObject(mesh, meshObjects.ledOff[led], false);
		}
	}

	// Rev and flag lights, gears, displays, LEDs and opposition spread: what GP4 draws without the light map in the cockpit
	void hideLitObjects(BYTE* mesh, const ExternalMeshObjects& meshObjects)
	{
		for (int side = 0; side < 2; side++)
		{
			for (int light = 0; light < NUM_REV_LIGHTS; light++)
			{
				showObject(mesh, meshObjects.revOn[side][light], false);
			}

			for (int light = 0; light < NUM_FLAG_LIGHTS; light++)
			{
				showObject(mesh, meshObjects.flagOn[side][light], false);
			}
		}

		for (int gear = 0; gear < NUM_GEARS; gear++)
		{
			showObject(mesh, meshObjects.gears[gear], false);
		}

		for (const pair<int, int>& display : meshObjects.displays)
		{
			showObject(mesh, display.second, false);
		}

		for (int led = 0; led < NUM_LEDS; led++)
		{
			showObject(mesh, meshObjects.ledOn[led], false);
		}

		for (int spread = 0; spread < NUM_OPPOSITION_SPREADS; spread++)
		{
			showObject(mesh, meshObjects.oppositionSpreads[spread], false);
		}

		hideLitLedOff(mesh, meshObjects);
	}

	void drawWheelMesh(BYTE* device, BYTE* mesh)
	{
		// The steering wheel shader sets its light map states on a shader change only
		field<BYTE*>(device, DEVICE_CURRENT_SHADER) = NULL;

		MeshDrawType draw = *reinterpret_cast<MeshDrawType*>(field<BYTE*>(mesh, 0) + MESH_DRAW);
		draw(mesh, -1, NULL, 0);
	}

	long __stdcall wheelLightMapTransformFunc(BYTE* d3dDevice, DWORD state, const D3DMATRIX* matrix)
	{
		// Projected in the car's space, as the flat external wheel does, instead of the cockpit camera's
		if (externalLightMapPass)
		{
			matrix = &externalLightMapMatrix;
		}

		D3DSetTransformType setTransform = *reinterpret_cast<D3DSetTransformType*>(field<BYTE*>(d3dDevice, 0) + D3DDEVICE8_SET_TRANSFORM);

		return setTransform(d3dDevice, state, matrix);
	}

	void __fastcall wheelShaderFlushFunc(BYTE* device, void* /*edx*/)
	{
		if (shadowMultiplyPass)
		{
			// The frame times the track shadow: stage 0 white, stage 1 the light map GP4 set up, no depth written
			DeviceQueueRenderStateFunc(device, D3DRS_ALPHABLENDENABLE, 1);
			DeviceQueueRenderStateFunc(device, D3DRS_SRCBLEND, D3DBLEND_ZERO);
			DeviceQueueRenderStateFunc(device, D3DRS_DESTBLEND, D3DBLEND_SRCCOLOR);
			DeviceQueueRenderStateFunc(device, D3DRS_ALPHATESTENABLE, 0);
			DeviceQueueRenderStateFunc(device, D3DRS_ZWRITEENABLE, 0);
			DeviceQueueRenderStateFunc(device, D3DRS_ZFUNC, D3DCMP_LESSEQUAL);
			DeviceQueueRenderStateFunc(device, D3DRS_FOGENABLE, 0);
			DeviceQueueRenderStateFunc(device, D3DRS_TEXTUREFACTOR, 0xffffffff);
			DeviceQueueTextureStageStateFunc(device, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1);
			DeviceQueueTextureStageStateFunc(device, 0, D3DTSS_COLORARG1, D3DTA_TFACTOR);
			DeviceQueueTextureStageStateFunc(device, 0, D3DTSS_ALPHAOP, D3DTOP_SELECTARG1);
			DeviceQueueTextureStageStateFunc(device, 0, D3DTSS_ALPHAARG1, D3DTA_TFACTOR);
		}

		// original function call
		DeviceFlushStateFunc(device);
	}

	// The advanced car shader objects again, through the steering wheel shader and multiplied by the car's track shadow.
	// Only the objects to darken are drawn when called
	void drawShadowPass(BYTE* device, BYTE* mesh, const vector<int>& objects, int lightMapTexture, bool carSpace)
	{
		BYTE* wheelShader = GetShaderFunc(COCKPIT_LIGHT_MAP_SHADER);
		BYTE* advancedShader = GetShaderFunc(ADVANCED_CAR_SHADER);

		if (wheelShader == NULL || advancedShader == NULL)
		{
			return;
		}

		DWORD zWrite = 0, zFunc = 0, fog = 0, textureFactor = 0;

		DeviceGetRenderStateFunc(device, D3DRS_ZWRITEENABLE, &zWrite);
		DeviceGetRenderStateFunc(device, D3DRS_ZFUNC, &zFunc);
		DeviceGetRenderStateFunc(device, D3DRS_FOGENABLE, &fog);
		DeviceGetRenderStateFunc(device, D3DRS_TEXTUREFACTOR, &textureFactor);

		// The object flags stay as they are, the shader only changes for this draw
		for (int objectIndex : objects)
		{
			ApplyShaderToObjectFunc(mesh, wheelShader, objectIndex, 0);
		}

		DWORD lightMap = field<DWORD>(wheelShader, SHADER_LIGHT_MAP);

		field<int>(wheelShader, SHADER_LIGHT_MAP) = lightMapTexture;
		externalLightMapPass = carSpace;
		shadowMultiplyPass = true;

		drawWheelMesh(device, mesh);

		shadowMultiplyPass = false;
		externalLightMapPass = false;
		field<DWORD>(wheelShader, SHADER_LIGHT_MAP) = lightMap;

		for (int objectIndex : objects)
		{
			ApplyShaderToObjectFunc(mesh, advancedShader, objectIndex, 0);
		}

		// The next shader sets its own states again
		field<BYTE*>(device, DEVICE_CURRENT_SHADER) = NULL;

		DeviceQueueRenderStateFunc(device, D3DRS_ZWRITEENABLE, zWrite);
		DeviceQueueRenderStateFunc(device, D3DRS_ZFUNC, zFunc);
		DeviceQueueRenderStateFunc(device, D3DRS_FOGENABLE, fog);
		DeviceQueueRenderStateFunc(device, D3DRS_TEXTUREFACTOR, textureFactor);
	}

	bool objectDrawn(BYTE* mesh, int objectIndex)
	{
		BYTE* record = field<BYTE*>(mesh, MESH_OBJECTS) + objectIndex * MESH_OBJECT_SIZE;
		BYTE* data = field<BYTE*>(record, MESH_OBJECT_DATA);

		return data != NULL && (field<DWORD>(field<BYTE*>(data, OBJECT_DATA_STATES), field<int>(record, MESH_OBJECT_INDEX) * OBJECT_STATE_SIZE) & OBJECT_STATE_DRAWN) != 0;
	}

	void __fastcall cockpitFirstPassDrawFunc(BYTE* mesh, void* /*edx*/, int objectIndex, void* matrix, char flag)
	{
		// original call
		MeshDrawType draw = *reinterpret_cast<MeshDrawType*>(field<BYTE*>(mesh, 0) + MESH_DRAW);
		draw(mesh, objectIndex, matrix, flag);

		BYTE* cockpit = drawMeshesCockpit;
		BYTE* advancedShader = GetShaderFunc(ADVANCED_CAR_SHADER);

		// Right after the unlit objects of the wheel, before GP4 draws the lit ones over them
		if (cockpit == NULL || drawMeshesLightMap == -1 || mesh != field<BYTE*>(cockpit, COCKPIT_WHEEL_MESH) || advancedShader == NULL
			|| field<BYTE*>(cockpit, COCKPIT_DEVICE) == NULL || field<BYTE*>(mesh, MESH_OBJECTS) == NULL)
		{
			return;
		}

		DWORD numObjects = field<DWORD>(mesh, MESH_NUM_OBJECTS);

		if (numObjects > MAX_MESH_OBJECTS)
		{
			return;
		}

		// The first pass' objects: DRAWN as GP4 set them for it. Those not mapped are drawn again by the second pass, without the shadow
		vector<int> objects;
		vector<bool> drawn(numObjects);

		for (DWORD i = 0; i < numObjects; i++)
		{
			drawn[i] = objectDrawn(mesh, (int)i);

			if (drawn[i] && GetObjectShaderFunc(mesh, (int)i) == advancedShader)
			{
				objects.push_back((int)i);
			}
		}

		if (objects.empty())
		{
			return;
		}

		hideAllObjects(mesh);

		for (int i : objects)
		{
			SetObjectVisibleFunc(mesh, 1, i);
		}

		drawShadowPass(field<BYTE*>(cockpit, COCKPIT_DEVICE), mesh, objects, drawMeshesLightMap, false);

		// Back as the first pass had them, DrawMeshes sets the second pass' next
		for (DWORD i = 0; i < numObjects; i++)
		{
			SetObjectVisibleFunc(mesh, drawn[i] ? 1 : 0, (int)i);
		}
	}

	void __fastcall cockpitDrawMeshesFunc(BYTE* cockpit, void* /*edx*/, int lightMapTexture)
	{
		DWORD lightMapPass = MemUtils::addressToValue<DWORD>(advCarShaderLightMapPass);

		// The advanced car shader's own light map pass needs what steering wheel meshes don't have
		*MemUtils::addressToPtr<DWORD>(advCarShaderLightMapPass) = 0;
		drawMeshesCockpit = cockpit;
		drawMeshesLightMap = lightMapTexture;

		// original function call
		CockpitDrawMeshesFunc(cockpit, lightMapTexture);

		drawMeshesCockpit = NULL;
		*MemUtils::addressToPtr<DWORD>(advCarShaderLightMapPass) = lightMapPass;
	}

	void showRevLights(BYTE* mesh, const ExternalMeshObjects& meshObjects, BYTE* car)
	{
		// Per car, as cars sharing a mesh have their own revs
		int numLit = (int)field<BYTE>(car, CAR_REV_LIGHTS) - 1;

		for (int light = 0; light < NUM_REV_LIGHTS; light++)
		{
			for (int side = 0; side < 2; side++)
			{
				showObject(mesh, meshObjects.revOn[side][light], light < numLit);
			}
		}
	}

	void updateCarDynamicData()
	{
		// The physics data is not in car order: match it to the cars through its id, as GP4's renderer does.
		// Stale entries can repeat an id further down the array, so the first match wins, as in GP4's lookup at 0x00408359
		carDynamicData.assign(numCars, NULL);

		for (int entryIndex = 0; entryIndex < numDynamicData; entryIndex++)
		{
			BYTE* data = MemUtils::addressToPtr<BYTE>(carDynamicDataArray + entryIndex * DYNAMIC_DATA_SIZE);
			int carIndex = (field<BYTE>(data, DYNAMIC_ID) & 0x3f) - 1;

			if (carIndex >= 0 && carIndex < numCars && carDynamicData[carIndex] == NULL)
			{
				carDynamicData[carIndex] = data;
			}
		}
	}

	int flagLights(BYTE* data)
	{
		// Same lights DashWriteFlagLights computes for the viewed car: 1 / 4 / 0x10 left flag 1 / 2 / 3, 2 / 8 / 0x20 right
		int lights = 0;
		int flashing = 0;

		if ((field<BYTE>(data, DYNAMIC_RACE_FLAGS) & RACE_FLAGS_YELLOW) != 0)
		{
			lights = 0x08;
			flashing = 0x0c;
		}

		if ((field<BYTE>(data, DYNAMIC_FLAGS_122) & FLAGS_122_BLUE) != 0)
		{
			lights |= 0x10;
			flashing |= 0x30;
		}

		if (lights == 0)
		{
			if ((field<BYTE>(data, DYNAMIC_PIT_FLAGS) & PIT_FLAGS_FAILURE) == 0 && (field<BYTE>(data, DYNAMIC_LED_FLAGS) & LED_FLAGS_WARNING) == 0)
			{
				return 0;
			}

			flashing = 0x3f;
		}

		// GP4 keeps its flash timer for the viewed car only, all external wheels flash together from the game clock
		bool flash = ((MemUtils::addressToValue<DWORD>(raceClock) / FLAG_FLASH_PERIOD) & 1) != 0;

		return flash ? lights ^ flashing : lights;
	}

	void showDashObjects(BYTE* mesh, const ExternalMeshObjects& meshObjects, int carIndex)
	{
		BYTE* data = carDynamicData.empty() ? NULL : carDynamicData[carIndex];
		int lights = data != NULL ? flagLights(data) : 0;
		int gear = data != NULL ? (int)static_cast<signed char>(field<BYTE>(data, DYNAMIC_GEAR)) + 1 : -1;

		for (int light = 0; light < NUM_FLAG_LIGHTS; light++)
		{
			for (int side = 0; side < 2; side++)
			{
				int bit = 1 << (light * 2 + side);

				showObject(mesh, meshObjects.flagOn[side][light], (lights & bit) != 0);
			}
		}

		// Only the current gear, as in UpdateDisplayObjects
		for (int gearIndex = 0; gearIndex < NUM_GEARS; gearIndex++)
		{
			showObject(mesh, meshObjects.gears[gearIndex], gearIndex == gear);
		}
	}

	// Race settings the cockpit shows on every car: the difficulty LED and the opposition spread (DashWriteOppositionSpread, capped at 2)
	void showRaceSettings(BYTE* mesh, const ExternalMeshObjects& meshObjects)
	{
		int led = litLed();
		int spread = min(MemUtils::addressToValue<WORD>(oppositionSpread) & 0xf, NUM_OPPOSITION_SPREADS - 1);

		for (int index = 0; index < NUM_LEDS; index++)
		{
			showObject(mesh, meshObjects.ledOn[index], index == led);
		}

		for (int index = 0; index < NUM_OPPOSITION_SPREADS; index++)
		{
			showObject(mesh, meshObjects.oppositionSpreads[index], index == spread);
		}

		hideLitLedOff(mesh, meshObjects);
	}

	int bestLapPosition(BYTE* data)
	{
		// As GetCarBestLapRank and LcdWritePosition: place of the car id in the best lap order, P1 when the car is not in it
		BYTE id = field<BYTE>(data, DYNAMIC_ID);
		BYTE* order = MemUtils::addressToPtr<BYTE>(bestLapOrder);
		int count = MemUtils::addressToValue<int>(numBestLapOrder);

		for (int index = 0; index < count && index < numDynamicData; index++)
		{
			if (order[index] == id)
			{
				return index + 1;
			}
		}

		return 1;
	}

	void lapTimeDigits(BYTE* data, int* digits)
	{
		// M:SS.mmm, -1 = "-". While the car's lap or split time message is pending or on screen the time is held, as
		// UpdateDashData does: LcdWriteSplitTime's time to the millisecond. Otherwise LcdWriteCurrentLapTime's running clock,
		// in whole seconds. "------" with no lap started or a time of 10 minutes or more
		for (int digit = 0; digit < NUM_LAP_TIME_DIGITS; digit++)
		{
			digits[digit] = -1;
		}

		int time;

		if ((field<BYTE>(data, DYNAMIC_LED_FLAGS) & LED_FLAGS_TIME) != 0)
		{
			BYTE split = field<BYTE>(data, DYNAMIC_LAST_SPLIT);

			if (split >= NUM_SPLIT_TIMES)
			{
				return;
			}

			time = field<int>(data, DYNAMIC_SPLIT_TIMES + split * sizeof(DWORD));

			if (time >= (int)MAX_SPLIT_TIME)
			{
				return;
			}
		}
		else
		{
			DWORD lapStart = field<DWORD>(data, DYNAMIC_LAP_START);

			if (lapStart == LAP_NOT_STARTED)
			{
				return;
			}

			time = (int)(MemUtils::addressToValue<DWORD>(raceClock) - lapStart);

			if (time > MAX_LAP_CLOCK)
			{
				time = MAX_LAP_CLOCK;
			}
		}

		// GP4's conversions count nothing for negative times
		if (time < 0)
		{
			time = 0;
		}

		digits[0] = time / 60000;
		digits[1] = time / 10000 % 6;
		digits[2] = time / 1000 % 10;

		if ((field<BYTE>(data, DYNAMIC_LED_FLAGS) & LED_FLAGS_TIME) != 0)
		{
			digits[3] = time / 100 % 10;
			digits[4] = time / 10 % 10;
			digits[5] = time % 10;
		}
	}

	void litDisplays(BYTE* data, int carIndex, bool* lit)
	{
		// Same values the Lcd and Dash writers compute for the viewed car, from this car's physics data
		bool race = MemUtils::addressToValue<BYTE>(sessionType) == SESSION_RACE;

		// Water temperature (LcdWriteEngineTemp, SetWaterDigits): the hundreds digit only exists as Water_A_1
		DWORD temperature = field<DWORD>(data, DYNAMIC_ENGINE_TEMPERATURE) >> 16;

		if (temperature > MAX_ENGINE_TEMPERATURE)
		{
			temperature = MAX_ENGINE_TEMPERATURE;
		}

		lit[COCKPIT_WATER_A_1] = temperature >= 100;
		lit[COCKPIT_WATER_B_0 + temperature / 10 % 10] = true;
		lit[COCKPIT_WATER_C_0 + temperature % 10] = true;

		// Fuel laps (LcdWriteFuel, SetFuelDigits): in a race GP4 only shows the player's, the others get "--.-",
		// unless General's Show Opponents Fuel Laps patch is applied
		BYTE* player = MemUtils::addressToValue<BYTE*>(playerDynamicData);

		lit[COCKPIT_FUEL_POINT] = true;

		if (!General::IsOpponentsFuelLapsPatched() && race && player != NULL && data != player && (field<BYTE>(player, DYNAMIC_STATE) & STATE_NOT_ACTIVE) == 0)
		{
			lit[COCKPIT_FUEL_F_MINUS] = true;
			lit[COCKPIT_FUEL_A_MINUS] = true;
			lit[COCKPIT_FUEL_B_MINUS] = true;
			lit[COCKPIT_FUEL_C_MINUS] = true;
		}
		else
		{
			DWORD fuel = (field<BYTE>(data, DYNAMIC_LCD_FLAGS_8B) & LCD_FLAGS_8B_MENU_FUEL) != 0 ? field<WORD>(data, DYNAMIC_MENU_FUEL_LAPS) : field<WORD>(data, DYNAMIC_FUEL_LAPS);
			DWORD laps = fuel >> 6;

			if (laps > MAX_FUEL_LAPS)
			{
				laps = MAX_FUEL_LAPS;
			}

			if (laps >= 10)
			{
				lit[COCKPIT_FUEL_A_0 + laps / 10] = true;
			}

			lit[COCKPIT_FUEL_B_0 + laps % 10] = true;
			lit[COCKPIT_FUEL_C_0 + ((fuel & 0x3f) * 5 >> 5)] = true;
		}

		// Position (LcdWritePosition, UpdateDisplayObjects): race position, otherwise best lap order
		int position = race ? (field<BYTE>(data, DYNAMIC_RACE_POSITION) >> 1) + 1 : bestLapPosition(data);

		lit[COCKPIT_POSITION_P] = true;

		if (position / 10 <= 2)
		{
			lit[COCKPIT_POSITION_A_0 + position / 10] = true;
			lit[COCKPIT_POSITION_B_0 + position % 10] = true;
		}

		// Lap (LcdWriteLapsDone, SetLapDigits): no leading zero
		int lap = field<BYTE>(data, DYNAMIC_CURRENT_LAP) % 100;

		if (lap >= 10)
		{
			lit[COCKPIT_LAP_A_0 + lap / 10] = true;
		}

		lit[COCKPIT_LAP_B_0 + lap % 10] = true;

		// Lap time (SetLapTimeDigits): colon and point always on, "-" as the _minus object of the digit
		int digits[NUM_LAP_TIME_DIGITS];

		lapTimeDigits(data, digits);

		lit[COCKPIT_LAP_TIME_COLON] = true;
		lit[COCKPIT_LAP_TIME_POINT] = true;

		for (int digit = 0; digit < NUM_LAP_TIME_DIGITS; digit++)
		{
			lit[COCKPIT_LAP_TIME_A_0 + digit * COCKPIT_LAP_TIME_DIGIT_SLOTS + (digits[digit] == -1 ? COCKPIT_LAP_TIME_MINUS : digits[digit])] = true;
		}

		// Speed (CalcDashSpeedDigits, UpdateDisplayObjects): three digits, leading zeros shown
		DWORD speed = field<DWORD>(data, DYNAMIC_SPEED);

		if ((int)speed < 0)
		{
			speed = 0 - speed;
		}

		speed = ((speed >> 16) * (MemUtils::addressToValue<short>(metricUnits) < 0 ? SPEED_FACTOR_KMH : SPEED_FACTOR_MPH)) >> 16;

		if (speed / 100 <= 3)
		{
			lit[COCKPIT_SPEED_A_0 + speed / 100] = true;
			lit[COCKPIT_SPEED_B_0 + speed / 10 % 10] = true;
			lit[COCKPIT_SPEED_C_0 + speed % 10] = true;
		}

		// Driver status (DashWriteDriverStatus): red for the cars GP4 marks as driven
		bool driven = data == MemUtils::addressToValue<BYTE*>(playerDynamicData) || (MemUtils::addressToValue<BYTE>(driverStatusEnabled) != 0 && data == MemUtils::addressToValue<BYTE*>(driverStatusData));

		lit[driven ? COCKPIT_DRIVER_STATUS_RED : COCKPIT_DRIVER_STATUS_OFF] = true;

		// Warning lights (SetWarningLights)
		WORD damage = field<WORD>(data, DYNAMIC_DAMAGE);

		for (int bit = 0; bit < 16; bit++)
		{
			if ((damage & (1 << bit)) != 0 && COCKPIT_WARNINGS[bit] != -1)
			{
				lit[COCKPIT_WARNINGS[bit]] = true;
			}
		}

		// Pit light (GetPitLightState): own, otherwise in a race the active team-mate's (car ids pair up 1 / 2, 3 / 4, ...)
		if ((field<BYTE>(data, DYNAMIC_PIT_LIGHT_FLAGS) & PIT_LIGHT) != 0)
		{
			lit[COCKPIT_PIT_1] = true;
		}
		else if (race)
		{
			int mateIndex = carIndex ^ 1;
			BYTE* mate = mateIndex < numCars ? carDynamicData[mateIndex] : NULL;

			if (mate != NULL && (field<BYTE>(mate, DYNAMIC_STATE) & STATE_NOT_ACTIVE) == 0 && (field<BYTE>(mate, DYNAMIC_PIT_LIGHT_FLAGS) & PIT_LIGHT) != 0)
			{
				lit[COCKPIT_PIT_2] = true;
			}
		}
	}

	void showDisplays(BYTE* mesh, const ExternalMeshObjects& meshObjects, int carIndex)
	{
		if (meshObjects.displays.empty())
		{
			return;
		}

		// Every display object is set for each car, as cars sharing a mesh show their own values
		BYTE* data = carDynamicData.empty() ? NULL : carDynamicData[carIndex];
		bool lit[NUM_COCKPIT_OBJECTS] = {};

		if (data != NULL)
		{
			litDisplays(data, carIndex, lit);
		}

		for (const pair<int, int>& display : meshObjects.displays)
		{
			showObject(mesh, display.second, lit[display.first]);
		}
	}

	// UseCockpitDash: the dash at rest, no track shadow, the cockpit's object states left as they were
	void drawExternalDash(BYTE* device, BYTE* shader, BYTE* mesh, BYTE* wheelMesh, BYTE* car, int carIndex, int lightMapTexture, const D3DMATRIX& world)
	{
		DWORD numObjects = mesh != NULL ? field<DWORD>(mesh, MESH_NUM_OBJECTS) : 0;

		if (mesh == NULL || field<BYTE*>(mesh, MESH_OBJECTS) == NULL || numObjects == 0 || numObjects > MAX_MESH_OBJECTS)
		{
			return;
		}

		const ExternalMeshObjects& dashObjects = findExternalMeshObjects(mesh, wheelMesh);
		vector<bool> drawn(numObjects);

		for (DWORD objectIndex = 0; objectIndex < numObjects; objectIndex++)
		{
			drawn[objectIndex] = objectDrawn(mesh, (int)objectIndex);
		}

		// At rest, as the cockpit with nothing lit: its own slot objects hidden but the statics
		for (int objectIndex : dashObjects.slots)
		{
			SetObjectVisibleFunc(mesh, 0, objectIndex);
		}

		for (int objectIndex : dashObjects.statics)
		{
			SetObjectVisibleFunc(mesh, 1, objectIndex);
		}

		// An LCD of its own, always on in the cockpit (ResetDisplayObjects)
		for (int objectIndex : dashObjects.lcds)
		{
			SetObjectVisibleFunc(mesh, 1, objectIndex);
		}

		// Its own lights, gear and displays for this car, as on the wheel
		showRevLights(mesh, dashObjects, car);
		showDashObjects(mesh, dashObjects, carIndex);
		showDisplays(mesh, dashObjects, carIndex);
		showRaceSettings(mesh, dashObjects);

		MeshSetTransformFunc(mesh, &world, -1);
		MeshUpdateTransformsFunc(mesh, -1, 0);

		if (wheelLightMapPatched && lightMapTexture != -1)
		{
			// As the 3D wheel: the lit objects (its own lit slot objects and its LCD) drawn on their own without the track shadow, all
			// others with it. Unlike GP4's cockpit, whose second pass also draws the objects without a slot again, unshadowed
			vector<bool> visible(numObjects);
			vector<int> litObjects;
			vector<int> advancedObjects;
			BYTE* advancedShader = GetShaderFunc(ADVANCED_CAR_SHADER);

			for (DWORD objectIndex = 0; objectIndex < numObjects; objectIndex++)
			{
				visible[objectIndex] = objectDrawn(mesh, (int)objectIndex);
			}

			// The LCD slot is in both lists: taken once
			for (const vector<int>* list : { &dashObjects.litSlots, &dashObjects.lcds })
			{
				for (int objectIndex : *list)
				{
					if (visible[objectIndex])
					{
						litObjects.push_back(objectIndex);
						visible[objectIndex] = false;
					}
				}
			}

			for (DWORD objectIndex = 0; objectIndex < numObjects; objectIndex++)
			{
				if (visible[objectIndex] && advancedShader != NULL && GetObjectShaderFunc(mesh, (int)objectIndex) == advancedShader)
				{
					advancedObjects.push_back((int)objectIndex);
				}
			}

			// The unlit ones with the car's track shadow, projected in car space as on the wheel (externalLightMapMatrix, set for this car)
			for (int objectIndex : litObjects)
			{
				SetObjectVisibleFunc(mesh, 0, objectIndex);
			}

			field<int>(shader, SHADER_LIGHT_MAP) = lightMapTexture;
			externalLightMapPass = true;

			drawWheelMesh(device, mesh);

			externalLightMapPass = false;
			field<DWORD>(shader, SHADER_LIGHT_MAP) = 0xffffffff;

			// The advanced car shader objects darkened by it too
			if (wheelShaderFlushPatched && !advancedObjects.empty())
			{
				hideAllObjects(mesh);

				for (int objectIndex : advancedObjects)
				{
					SetObjectVisibleFunc(mesh, 1, objectIndex);
				}

				drawShadowPass(device, mesh, advancedObjects, lightMapTexture, true);
			}

			// Then the lit ones on their own, without it
			if (!litObjects.empty())
			{
				hideAllObjects(mesh);

				for (int objectIndex : litObjects)
				{
					SetObjectVisibleFunc(mesh, 1, objectIndex);
				}

				drawWheelMesh(device, mesh);
			}
		}
		else
		{
			field<DWORD>(shader, SHADER_LIGHT_MAP) = 0xffffffff;
			drawWheelMesh(device, mesh);
		}

		for (DWORD objectIndex = 0; objectIndex < numObjects; objectIndex++)
		{
			SetObjectVisibleFunc(mesh, drawn[objectIndex] ? 1 : 0, (int)objectIndex);
		}
	}

	int drawCockpitMeshWheels(BYTE* device, int skipCar)
	{
		BYTE* cockpit = MemUtils::addressToValue<BYTE*>(cockpitPointer);
		BYTE* lodManager = MemUtils::addressToValue<BYTE*>(lodManagerPointer);

		if (device == NULL || cockpit == NULL || lodManager == NULL)
		{
			return 0;
		}

		BYTE* shader = GetShaderFunc(COCKPIT_LIGHT_MAP_SHADER);

		if (shader == NULL)
		{
			return 0;
		}

		if (numDynamicData > 0)
		{
			updateCarDynamicData();
		}

		int numMeshCars = 0;
		DWORD lightMap = field<DWORD>(shader, SHADER_LIGHT_MAP);
		DWORD normalizeNormals = 0;
		DWORD advCarLightMapPass = 0;
		D3DMATRIX worldMatrix = field<D3DMATRIX>(device, DEVICE_WORLD_MATRIX);
		float maxDistance = MemUtils::addressToValue<float>(stWheelMaxDistance);
		DWORD numEntries = field<DWORD>(lodManager, LOD_NUM_ENTRIES);
		BYTE* entry = lodManager + LOD_ENTRIES;

		// Same car selection as the flat external wheels
		for (DWORD entryIndex = 0; entryIndex < numEntries; entryIndex++, entry += LOD_ENTRY_SIZE)
		{
			int carIndex = field<int>(entry, LOD_ENTRY_CAR);

			if ((skipCar != -1 && carIndex == skipCar) || carIndex < 0 || carIndex >= numCars)
			{
				continue;
			}

			BYTE* car = carAt(carIndex);

			if (car == NULL || field<BYTE>(entry, LOD_ENTRY_VISIBLE) == 0 || !(field<float>(entry, LOD_ENTRY_DISTANCE) < maxDistance) || field<BYTE>(car, CAR_WHEEL_VISIBLE) == 0)
			{
				continue;
			}

			int team = field<int>(car, CAR_TEAM_INDEX);

			BYTE* mesh = externalWheelMesh(cockpit, carIndex);

			if (team < 0 || team >= numTeams || mesh == NULL)
			{
				continue;
			}

			if (numMeshCars == 0)
			{
				// No light map unless the car is in a track shadow, and normals kept unit length on the scaled mesh
				field<DWORD>(shader, SHADER_LIGHT_MAP) = 0xffffffff;
				field<BYTE*>(device, DEVICE_CURRENT_SHADER) = NULL;

				DeviceGetRenderStateFunc(device, D3DRS_NORMALIZENORMALS, &normalizeNormals);
				DeviceQueueRenderStateFunc(device, D3DRS_NORMALIZENORMALS, 1);

				// Left from the last car part drawn: the advanced car shader's own light map pass needs what steering wheel meshes don't have
				advCarLightMapPass = MemUtils::addressToValue<DWORD>(advCarShaderLightMapPass);
				*MemUtils::addressToPtr<DWORD>(advCarShaderLightMapPass) = 0;
			}

			const ExternalMeshObjects& wheelObjects = findExternalMeshObjects(mesh);
			int lightMapTexture = field<int>(car, CAR_WHEEL_TEXTURE);	// the car's track shadow, not yet replaced by the flat wheel textures

			showStaticObjects(mesh, wheelObjects);

			D3DMATRIX world = externalWheelMatrix(car, team);

			MeshSetTransformFunc(mesh, &world, -1);
			MeshUpdateTransformsFunc(mesh, -1, 0);

			if (wheelLightMapPatched && lightMapTexture != -1)
			{
				// As the cockpit: the unlit objects with the car's track shadow, projected in car space as on the flat wheel
				D3DMATRIX projection = matrixIdentity();
				projection._11 = 0.25f;
				projection._22 = -0.25f;
				projection._32 = -0.1f;
				projection._41 = 0.5f;
				projection._42 = 0.35f;

				externalLightMapMatrix = matrixMultiply(matrixMultiply(field<D3DMATRIX>(device, DEVICE_INVERSE_VIEW), matrixInverseAffine(field<D3DMATRIX>(car, CAR_MATRIX))), projection);

				hideLitObjects(mesh, wheelObjects);

				// The labels are lit for GP4 too
				for (int objectIndex : wheelObjects.litStatics)
				{
					showObject(mesh, objectIndex, false);
				}

				field<int>(shader, SHADER_LIGHT_MAP) = lightMapTexture;
				externalLightMapPass = true;

				drawWheelMesh(device, mesh);

				externalLightMapPass = false;
				field<DWORD>(shader, SHADER_LIGHT_MAP) = 0xffffffff;

				// The advanced car shader objects darkened by the track shadow too, before the lit ones are drawn over them
				if (wheelShaderFlushPatched && !wheelObjects.advancedStatics.empty())
				{
					for (int objectIndex : wheelObjects.statics)
					{
						showObject(mesh, objectIndex, find(wheelObjects.advancedStatics.begin(), wheelObjects.advancedStatics.end(), objectIndex) != wheelObjects.advancedStatics.end());
					}

					hideLitLedOff(mesh, wheelObjects);

					drawShadowPass(device, mesh, wheelObjects.advancedStatics, lightMapTexture, true);
				}

				// Then the lit ones on their own, without it
				setStaticObjects(mesh, wheelObjects, false);

				for (int objectIndex : wheelObjects.litStatics)
				{
					showObject(mesh, objectIndex, true);
				}

				showRevLights(mesh, wheelObjects, car);
				showDashObjects(mesh, wheelObjects, carIndex);
				showDisplays(mesh, wheelObjects, carIndex);
				showRaceSettings(mesh, wheelObjects);
				showLcdObjects(mesh, wheelObjects, true);

				drawWheelMesh(device, mesh);

				// The next car sharing the mesh starts from its static objects again
				showLcdObjects(mesh, wheelObjects, false);
				setStaticObjects(mesh, wheelObjects, true);
			}
			else
			{
				showRevLights(mesh, wheelObjects, car);
				showDashObjects(mesh, wheelObjects, carIndex);
				showDisplays(mesh, wheelObjects, carIndex);
				showRaceSettings(mesh, wheelObjects);
				showLcdObjects(mesh, wheelObjects, true);

				drawWheelMesh(device, mesh);

				showLcdObjects(mesh, wheelObjects, false);
			}

			if (useCockpitDash)
			{
				drawExternalDash(device, shader, externalDashMesh(cockpit, carIndex), mesh, car, carIndex, lightMapTexture, externalDashMatrix(car, team, carIndex));
			}

			// Only the viewed car's wheel, and not in the cockpit, where GP4 draws the LCD itself
			if (externalLcd && carIndex == viewedCar() && MemUtils::addressToValue<BYTE>(currentCamera) != CAMERA_COCKPIT)
			{
				drawExternalLcd(device, mesh, useCockpitDash ? externalDashMesh(cockpit, carIndex) : NULL, world, carIndex);
			}

			meshCars[numMeshCars] = car;
			oldWheelVisible[numMeshCars] = field<BYTE>(car, CAR_WHEEL_VISIBLE);
			numMeshCars++;

			// Without the gloves patch GP4 skips the car, gloves and arms included
			if (!glovesPatched)
			{
				field<BYTE>(car, CAR_WHEEL_VISIBLE) = 0;
			}
		}

		if (numMeshCars > 0)
		{
			// The cockpit shows its own objects again when it draws
			for (BYTE* mesh : drawnMeshes)
			{
				hideAllObjects(mesh);
			}

			drawnMeshes.clear();

			field<DWORD>(shader, SHADER_LIGHT_MAP) = lightMap;
			field<BYTE*>(device, DEVICE_CURRENT_SHADER) = NULL;

			DeviceQueueRenderStateFunc(device, D3DRS_NORMALIZENORMALS, normalizeNormals);

			*MemUtils::addressToPtr<DWORD>(advCarShaderLightMapPass) = advCarLightMapPass;

			// Put the selected mesh back where the cockpit placed it this frame, the others are placed before each draw
			CockpitSetMeshTransformsFunc(cockpit, cockpit + COCKPIT_ROTATION_MATRIX, cockpit + COCKPIT_WORLD_MATRIX);

			// Same world transform restore the flat external wheels do
			BYTE* d3dDevice = field<BYTE*>(device, DEVICE_D3D_DEVICE);

			field<D3DMATRIX>(device, DEVICE_WORLD_MATRIX) = worldMatrix;

			if (d3dDevice != NULL)
			{
				D3DSetTransformType setTransform = *reinterpret_cast<D3DSetTransformType*>(field<BYTE*>(d3dDevice, 0) + D3DDEVICE8_SET_TRANSFORM);
				setTransform(d3dDevice, D3DTS_WORLD, &worldMatrix);
			}
		}

		if (!firstMeshDrawLogged && numMeshCars > 0)
		{
			firstMeshDrawLogged = true;

			OutputGP4PPDebugString("Steering Wheels: first 3D external draw with " + to_string(numMeshCars) + " car(s)");
		}

		return numMeshCars;
	}

	void loadAssetSettings(IniFile& iniSettings, AssetSettings& settings)
	{
		try
		{
			settings.perTeam = iniSettings[settings.section]["PerTeam"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Per Team " + settings.name + ": " + (settings.perTeam ? "Enabled" : "Disabled"));

		try
		{
			settings.perDriver = iniSettings[settings.section]["PerDriver"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Per Driver " + settings.name + ": " + (settings.perDriver ? "Enabled" : "Disabled"));

		try
		{
			settings.autoName = iniSettings[settings.section]["AutoName"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("AutoName " + settings.name + ": " + (settings.autoName ? "Enabled" : "Disabled"));

		if (settings.autoName)
		{
			// PerDriver supersedes PerTeam; with neither, GP4's own asset is used
			if (settings.perDriver)
			{
				settings.fileName = settings.perDriverFileName;
			}
			else if (settings.perTeam)
			{
				settings.fileName = settings.perTeamFileName;
			}

			settings.enabled = settings.perTeam || settings.perDriver;

			if (settings.enabled)
			{
				OutputGP4PPDebugString("File name computed for " + settings.name + ": " + settings.fileName);
			}
		}
		else
		{
			try
			{
				settings.fileName = iniSettings[settings.section]["FileName"].getAs<string>();
			}
			catch (exception ex) {}

			// An empty file name means GP4's own asset
			settings.enabled = !settings.fileName.empty();

			if (settings.enabled)
			{
				OutputGP4PPDebugString("File name loaded for " + settings.name + ": " + settings.fileName);
			}
		}

		OutputGP4PPDebugString(settings.name + ": " + (settings.enabled ? "Enabled" : "Disabled, using default"));
	}

	// [CockpitLCD] PerWheel: the folder of the cockpit steering wheel file name, mirrored in the fonts folder
	string perWheelLcdPattern()
	{
		if (!cockpitSettings.enabled)
		{
			return "";
		}

		const string cockpitsFolder = "cockpits\\";
		string pattern = cockpitSettings.fileName;
		size_t folderEnd = pattern.find_last_of('\\');
		string folder = folderEnd != string::npos ? pattern.substr(0, folderEnd) : "";

		// AutoName steering wheels all live in cars\cockpits\, which the LCD folders leave out
		if (cockpitSettings.autoName && _strnicmp(folder.c_str(), cockpitsFolder.c_str(), cockpitsFolder.size()) == 0)
		{
			folder = folder.substr(cockpitsFolder.size());
		}

		// No folder to mirror: the file name without its extension, so the file never ends up next to GP4's own
		if (folder.empty())
		{
			string name = folderEnd != string::npos ? pattern.substr(folderEnd + 1) : pattern;

			folder = name.substr(0, name.find_last_of('.'));
		}

		return folder + "\\{language}.pos";
	}

	// A setting of [ExternalCockpits], or its GP4++ 2.3 name in [ExternalSteeringWheels] (UseCockpitMesh, CockpitMeshScale) when only that is set
	IniValue& externalCockpitSetting(IniFile& iniSettings, const string& key, const string& oldKey = "")
	{
		if (!oldKey.empty() && !iniSettings.hasKey(EXTERNAL_COCKPIT_SECTION, key) && iniSettings.hasKey(externalSettings.section, oldKey))
		{
			OutputGP4PPDebugString("[" + externalSettings.section + "] " + oldKey + " has moved to [" + EXTERNAL_COCKPIT_SECTION + "] " + key + ", still read from its old place");

			return iniSettings[externalSettings.section][oldKey];
		}

		return iniSettings[EXTERNAL_COCKPIT_SECTION][key];
	}

	void LoadSettings(IniFile iniSettings, string basePath)
	{
		loadAssetSettings(iniSettings, externalSettings);

		try
		{
			useCockpitMesh = externalCockpitSetting(iniSettings, "UseCockpitWheel", "UseCockpitMesh").getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("UseCockpitWheel " + EXTERNAL_COCKPIT_NAME + ": " + (useCockpitMesh ? "Enabled" : "Disabled"));

		try
		{
			cockpitMeshScale = externalCockpitSetting(iniSettings, "WheelScale", "CockpitMeshScale").getAs<float>();
		}
		catch (exception ex) {}

		if (!(cockpitMeshScale > 0.0f))
		{
			OutputGP4PPDebugString("Invalid WheelScale " + to_string(cockpitMeshScale) + ", using default");

			cockpitMeshScale = DEFAULT_COCKPIT_MESH_SCALE;
		}

		OutputGP4PPDebugString("WheelScale " + EXTERNAL_COCKPIT_NAME + ": " + to_string(cockpitMeshScale));

		try
		{
			externalLcd = externalCockpitSetting(iniSettings, "ShowLCD").getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("ShowLCD " + EXTERNAL_COCKPIT_NAME + ": " + (externalLcd ? "Enabled" : "Disabled"));

		// Drawn with the 3D external wheels only
		try
		{
			useCockpitDash = useCockpitMesh && externalCockpitSetting(iniSettings, "UseCockpitDash").getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("UseCockpitDash " + EXTERNAL_COCKPIT_NAME + ": " + (useCockpitDash ? "Enabled" : "Disabled"));

		// The dash's own scale, around its origin; the dash's offset from the wheel stays at the wheel's scale
		cockpitDashScale = cockpitMeshScale;

		try
		{
			float dashScale = externalCockpitSetting(iniSettings, "DashScale").getAs<float>();

			if (dashScale > 0.0f)
			{
				cockpitDashScale = dashScale;
			}
			else
			{
				OutputGP4PPDebugString("Invalid DashScale " + to_string(dashScale) + ", using WheelScale");
			}
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("DashScale " + EXTERNAL_COCKPIT_NAME + ": " + to_string(cockpitDashScale));

		if (useCockpitDash)
		{
			try
			{
				cockpitDashPosition = externalCockpitSetting(iniSettings, "DashPosition").getAs<bool>();
			}
			catch (exception ex) {}
		}

		OutputGP4PPDebugString("DashPosition " + EXTERNAL_COCKPIT_NAME + ": " + (cockpitDashPosition ? "Enabled" : "Disabled"));

		try
		{
			glovesPosition = externalCockpitSetting(iniSettings, "GlovesPosition").getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("GlovesPosition " + EXTERNAL_COCKPIT_NAME + ": " + (glovesPosition ? "Enabled" : "Disabled"));

		// One per-car file for both positions
		if (glovesPosition || cockpitDashPosition)
		{
			string iniFileName = "ExternalCockpits.ini";

			try
			{
				iniFileName = externalCockpitSetting(iniSettings, "Ini").getString();
			}
			catch (exception ex) {}

			bool loaded = externalCockpitIni.load(basePath + iniFileName);

			// Without the file neither has positions: the gloves stay where GP4 puts them, the dashes keep CptDashPos or GP4's offset
			glovesPosition = glovesPosition && loaded;
			cockpitDashPosition = cockpitDashPosition && loaded;

			OutputGP4PPDebugString((loaded ? "Loaded " : "Failed to open ") + EXTERNAL_COCKPIT_NAME + " INI: " + iniFileName);
		}

		try
		{
			advancedCarShader = iniSettings[cockpitSettings.section]["AdvancedCarShader"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString(cockpitSettings.name + " Advanced Car Shader : " + string(advancedCarShader ? "Enabled" : "Disabled"));

		loadAssetSettings(iniSettings, cockpitSettings);
		loadAssetSettings(iniSettings, dashSettings);
		loadAssetSettings(iniSettings, lcdSettings);

		try
		{
			lcdPerWheel = iniSettings[lcdSettings.section]["PerWheel"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Per Wheel " + lcdSettings.name + ": " + (lcdPerWheel ? "Enabled" : "Disabled"));

		// PerWheel supersedes PerDriver and PerTeam, mirroring [CockpitSteeringWheels]
		if (lcdSettings.autoName && lcdPerWheel)
		{
			lcdSettings.fileName = perWheelLcdPattern();
			lcdSettings.enabled = !lcdSettings.fileName.empty();

			OutputGP4PPDebugString(lcdSettings.name + ": " + (lcdSettings.enabled ? "PerWheel file name " + lcdSettings.fileName : "PerWheel needs Cockpit Steering Wheels, using default"));
		}

		try
		{
			alwaysShowLcd = iniSettings[lcdSettings.section]["AlwaysShow"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("AlwaysShow " + lcdSettings.name + ": " + (alwaysShowLcd ? "Enabled" : "Disabled"));

		try
		{
			lcdFontSize = iniSettings[lcdSettings.section]["FontSize"].getAs<int>();
		}
		catch (exception ex) {}

		// 24-32 need the glyph page fix, applied in ApplyPatches
		if (lcdFontSize < 1 || lcdFontSize > MAX_LCD_FONT_SIZE)
		{
			OutputGP4PPDebugString("Invalid " + lcdSettings.name + " FontSize " + to_string(lcdFontSize) + ", using GP4's");

			lcdFontSize = GP4_LCD_FONT_SIZE;
		}

		OutputGP4PPDebugString(lcdSettings.name + " FontSize: " + to_string(lcdFontSize));

		try
		{
			lcdFontWeight = iniSettings[lcdSettings.section]["FontWeight"].getAs<int>();
		}
		catch (exception ex) {}

		if (lcdFontWeight < 1 || lcdFontWeight > 1000)
		{
			OutputGP4PPDebugString("Invalid " + lcdSettings.name + " FontWeight " + to_string(lcdFontWeight) + ", using GP4's");

			lcdFontWeight = GP4_LCD_FONT_WEIGHT;
		}

		OutputGP4PPDebugString(lcdSettings.name + " FontWeight: " + to_string(lcdFontWeight));

		try
		{
			lcdFontFile = iniSettings[lcdSettings.section]["FontFile"].getString();
		}
		catch (exception ex) {}

		try
		{
			lcdFontFace = iniSettings[lcdSettings.section]["FontFace"].getString();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString(lcdSettings.name + " Font: " + (lcdFontFile.empty() || lcdFontFace.empty() ? string("GP4's") : lcdFontFile + ", " + lcdFontFace));

		lcdCustomFont = !lcdFontFile.empty() && !lcdFontFace.empty() && registerLcdFont();

		try
		{
			lcdScale = iniSettings[lcdSettings.section]["Scale"].getAs<float>();
		}
		catch (exception ex) {}

		if (!(lcdScale > 0.0f))
		{
			OutputGP4PPDebugString("Invalid " + lcdSettings.name + " Scale " + to_string(lcdScale) + ", using default");

			lcdScale = 1.0f;
		}

		OutputGP4PPDebugString(lcdSettings.name + " Scale: " + to_string(lcdScale));

		try
		{
			lcdColour =lcdColourFromIni(iniSettings[lcdSettings.section]["Colour"].getVectorAs<short>());
		}
		catch (exception ex) {}

		OutputGP4PPDebugString(lcdSettings.name + " Colour: B: " + to_string(lcdColour.getB()) + " G: " + to_string(lcdColour.getG()) + " R: " + to_string(lcdColour.getR()));

		try
		{
			lcdIndividual = iniSettings[lcdSettings.section]["Individual"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Individual " + lcdSettings.name + ": " + (lcdIndividual ? "Enabled" : "Disabled"));

		if (lcdIndividual)
		{
			string iniFileName = "LCD.ini";

			try
			{
				iniFileName = iniSettings[lcdSettings.section]["Ini"].getString();
			}
			catch (exception ex) {}

			lcdIndividual = lcdIni.load(basePath + iniFileName);

			OutputGP4PPDebugString((lcdIndividual ? "Loaded " : "Failed to open ") + lcdSettings.name + " INI: " + iniFileName);
		}
	}

	// [ExternalCockpits<n>] <key> = x, y, z per car, read once the car count is known; returns how many cars have one.
	// GlovesPosition: offset from GP4's glove position. DashPosition: the dash on the cockpit's base (GP4's dash offset or
	// GP4 Tweaker's CptDashPos); cars without one get GP4's default dash offset
	int loadCarPositions(const string& key, const string& label, vector<CarPosition>& positions)
	{
		int numSet = 0;

		positions.assign(numCars, CarPosition{ false, 0.0f, 0.0f, 0.0f });

		for (int carIndex = 0; carIndex < numCars; carIndex++)
		{
			vector<float> position;

			try
			{
				position = externalCockpitIni[EXTERNAL_COCKPIT_SECTION + to_string(carIndex + 1)][key].getVectorAs<float>();
			}
			catch (exception ex) {}

			if (position.empty())
			{
				continue;
			}

			if (position.size() != 3)
			{
				OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " invalid " + label + ", needs x, y, z");
				continue;
			}

			positions[carIndex] = { true, position[0], position[1], position[2] };
			numSet++;

			OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " " + label + " " + to_string(position[0]) + ", " + to_string(position[1]) + ", " + to_string(position[2]));
		}

		return numSet;
	}

	void ApplyPatches()
	{
		bool lcdColourEnabled = lcdIndividual || lcdColour.getColour() != 0;
		bool lcdScaleEnabled = lcdIndividual || lcdScale != 1.0f;
		bool cockpitEnabled = cockpitSettings.enabled || dashSettings.enabled || lcdSettings.enabled || lcdColourEnabled || lcdScaleEnabled || advancedCarShader;
		bool externalEnabled = externalSettings.enabled || useCockpitMesh || externalLcd || glovesPosition;
		bool countsRead = (externalEnabled || cockpitEnabled) && readCarCounts();

		// LCD font: GP4 creates it after this, in D3D_Init and on every language change
		if (lcdCustomFont || lcdFontSize != GP4_LCD_FONT_SIZE || lcdFontWeight != GP4_LCD_FONT_WEIGHT)
		{
			// Sizes GP4 cannot build without overflowing its glyph texture
			if (lcdFontSize > GP4_MAX_LCD_FONT_SIZE)
			{
				if (memcmp(MemUtils::addressToPtr<BYTE>(glyphPageCharCountPush), glyphPageCharCountBytes, sizeof(glyphPageCharCountBytes)) == 0)
				{
					MemUtils::patchAddress((LPVOID)glyphPageCharCountPush, glyphPageCharCountPatch, sizeof(glyphPageCharCountPatch));

					glyphPagePatched = true;
				}
				else
				{
					OutputGP4PPDebugString("Steering Wheels: unexpected bytes in CGP4Font::Create, LCD FontSize " + to_string(lcdFontSize) + " limited to " + to_string(GP4_MAX_LCD_FONT_SIZE));

					lcdFontSize = GP4_MAX_LCD_FONT_SIZE;
				}
			}

			bool callsFound = !lcdCustomFont || checkCallTarget(lcdBitmapFontCall, FontBitmapConstruct, "CGP4Font::CGP4Font call");

			for (int i = 0; callsFound && i < 6; i++)
			{
				callsFound = checkCallTarget(lcdTrueTypeFontCalls[i], FontCreate, "CGP4Font::Create call");
			}

			if (callsFound)
			{
				if (lcdCustomFont)
				{
					MemUtils::injectFunctionCall(lcdBitmapFontCall, PtrToUlong(lcdBitmapFontFunc), VAR_NAME(lcdBitmapFontFunc));
				}

				for (int i = 0; i < 6; i++)
				{
					MemUtils::injectFunctionCall(lcdTrueTypeFontCalls[i], PtrToUlong(lcdTrueTypeFontFunc), VAR_NAME(lcdTrueTypeFontFunc));
				}

				lcdFontPatched = true;
			}
		}

		// External steering wheels: texture loading, render and stage flush calls
		if (externalEnabled && countsRead)
		{
			if (checkCallBytes(initCarSteeringWheelsCall, initCarSteeringWheelsBytes, "InitCarSteeringWheels")
				&& checkCallBytes(renderCarSteeringWheelsCall, renderCarSteeringWheelsBytes, "RenderCarSteeringWheels")
				&& checkCallBytes(individualWheelFlushCall, individualWheelFlushBytes, "DeviceFlushState"))
			{
				MemUtils::injectFunctionCall(initCarSteeringWheelsCall, PtrToUlong(initCarSteeringWheelsFunc), VAR_NAME(initCarSteeringWheelsFunc));

				MemUtils::injectFunctionCall(individualWheelFlushCall, PtrToUlong(individualWheelFlushFunc), VAR_NAME(individualWheelFlushFunc));

				MemUtils::injectFunctionCall(renderCarSteeringWheelsCall, PtrToUlong(renderCarSteeringWheelsFunc), VAR_NAME(renderCarSteeringWheelsFunc));

				// Gears and flags of the 3D wheels and the external LCD only, the rest of the patch does not need the car physics data
				if (useCockpitMesh || externalLcd)
				{
					readDynamicDataCount();
				}

				bool glovesOffsetsLoaded = glovesPosition && (numGlovesCars = loadCarPositions("GlovesPosition", "gloves offset", glovesOffsets)) > 0;

				// GP4's gloves and arms on the 3D wheels, without it those cars skip the flat renderer, and the glove positions of every car
				if (useCockpitMesh || glovesOffsetsLoaded)
				{
					if (readWheelBlockCount())
					{
						BYTE indexBlockAddPatch[] = { 0xe9, 0x00, 0x00, 0x00, 0x00, 0x90 };
						BYTE vertexUnlockPatch[] = { 0xe9, 0x00, 0x00, 0x00, 0x00, 0x90 };
						DWORD indexBlockAddOffset = PtrToUlong(wheelIndexBlockAddFunc) - wheelIndexBlockAdd - 5;
						DWORD vertexUnlockOffset = PtrToUlong(wheelVertexUnlockFunc) - wheelVertexUnlock - 5;

						memcpy(&indexBlockAddPatch[1], &indexBlockAddOffset, sizeof(DWORD));
						memcpy(&vertexUnlockPatch[1], &vertexUnlockOffset, sizeof(DWORD));

						MemUtils::patchAddress((LPVOID)wheelIndexBlockAdd, indexBlockAddPatch, sizeof(indexBlockAddPatch));
						MemUtils::patchAddress((LPVOID)wheelVertexUnlock, vertexUnlockPatch, sizeof(vertexUnlockPatch));

						glovesPatched = true;
					}
				}

				if (useCockpitMesh)
				{
					OutputGP4PPDebugString("Steering Wheels: gloves and arms on the 3D external steering wheels : " + string(glovesPatched ? "Applied" : "Not applied"));

					// Track shadows on the 3D wheels: the light map of the steering wheel shader projected in car space
					BYTE* lightMapCall = MemUtils::addressToPtr<BYTE>(wheelLightMapTransformCall);

					if (memcmp(lightMapCall, wheelLightMapTransformBytes, sizeof(wheelLightMapTransformBytes)) == 0
						&& memcmp(lightMapCall - 5, wheelLightMapTransformArgs, sizeof(wheelLightMapTransformArgs)) == 0)
					{
						BYTE lightMapPatch[] = { 0xe8, 0x00, 0x00, 0x00, 0x00, 0x90 };
						DWORD lightMapOffset = PtrToUlong(wheelLightMapTransformFunc) - wheelLightMapTransformCall - 5;

						memcpy(&lightMapPatch[1], &lightMapOffset, sizeof(DWORD));
						MemUtils::patchAddress((LPVOID)wheelLightMapTransformCall, lightMapPatch, sizeof(lightMapPatch));

						wheelLightMapPatched = true;
					}

					OutputGP4PPDebugString("Steering Wheels: track shadows on the 3D external steering wheels : " + string(wheelLightMapPatched ? "Applied" : "Not applied"));
				}

				if (glovesPosition)
				{
					OutputGP4PPDebugString("Steering Wheels: gloves position for " + to_string(numGlovesCars) + " car(s) : " + string(glovesOffsetsLoaded && glovesPatched ? "Applied" : "Not applied"));
				}

				if (cockpitDashPosition)
				{
					numDashPositionCars = loadCarPositions("DashPosition", "cockpit dash position", dashPositions);

					OutputGP4PPDebugString("Steering Wheels: cockpit dash position for " + to_string(numDashPositionCars) + " car(s), GP4's default for the others");
				}

				externalPatched = true;
			}
		}

		// Track shadows on the advanced car shader objects of the steering wheels: the steering wheel shader's flush, and the cockpit draw
		if (countsRead && (useCockpitMesh || advancedCarShader))
		{
			if (checkCallTarget(wheelShaderFlushCall, DeviceFlushState, "CGP4SteeringWheelShader::Render FlushQueuedStates"))
			{
				MemUtils::injectFunctionCall(wheelShaderFlushCall, PtrToUlong(wheelShaderFlushFunc), VAR_NAME(wheelShaderFlushFunc));

				wheelShaderFlushPatched = true;
			}

			BYTE* firstPassDraw = MemUtils::addressToPtr<BYTE>(cockpitFirstPassDraw);

			if (wheelShaderFlushPatched && advancedCarShader && checkCallTarget(cockpitDrawMeshesCall, CockpitDrawMeshes, "CGP4Cockpit::DrawMeshes")
				&& memcmp(firstPassDraw, cockpitFirstPassDrawBytes, sizeof(cockpitFirstPassDrawBytes)) == 0)
			{
				MemUtils::injectFunctionCall(cockpitDrawMeshesCall, PtrToUlong(cockpitDrawMeshesFunc), VAR_NAME(cockpitDrawMeshesFunc));

				// The shadow pass between DrawMeshes' unlit and lit draws
				BYTE firstPassPatch[] = { 0xe8, 0x00, 0x00, 0x00, 0x00 };
				DWORD firstPassOffset = PtrToUlong(cockpitFirstPassDrawFunc) - cockpitFirstPassDraw - 5;

				memcpy(&firstPassPatch[1], &firstPassOffset, sizeof(DWORD));
				MemUtils::patchAddress((LPVOID)cockpitFirstPassDraw, firstPassPatch, sizeof(firstPassPatch));

				cockpitShadowPatched = true;
			}

			OutputGP4PPDebugString("Steering Wheels: track shadows on the advanced car shader steering wheel objects : external " + string(wheelShaderFlushPatched && wheelLightMapPatched ? "Applied" : "Not applied") + ", cockpit " + string(cockpitShadowPatched ? "Applied" : "Not applied"));
		}

		// LCD on the external wheel: its labels are drawn on the screen during our pass only
		if (externalLcd && externalPatched)
		{
			bool textCalls = true;

			for (DWORD call : lcdTextDrawCalls)
			{
				textCalls = checkCallTarget(call, LanguageDrawTextW, "GP4ScreenTextObject::Draw DrawTextW") && textCalls;
			}

			for (DWORD call : lcdTextDrawCalls)
			{
				if (textCalls)
				{
					MemUtils::injectFunctionCall(call, PtrToUlong(lcdTextDrawFunc), VAR_NAME(lcdTextDrawFunc));
				}
			}

			lcdTextDepthPatched = textCalls;

			OutputGP4PPDebugString("Steering Wheels: external LCD labels on the screen : " + string(lcdTextDepthPatched ? "Applied" : "Not applied"));

			bool zEnableCall = memcmp(MemUtils::addressToPtr<BYTE>(lcdTextZEnableCall - sizeof(lcdTextZEnableArgs)), lcdTextZEnableArgs, sizeof(lcdTextZEnableArgs)) == 0
				&& checkCallTarget(lcdTextZEnableCall, DeviceQueueRenderState, "CGP4Font::EndScene ZENABLE");

			if (zEnableCall)
			{
				MemUtils::injectFunctionCall(lcdTextZEnableCall, PtrToUlong(lcdTextZEnableFunc), VAR_NAME(lcdTextZEnableFunc));
			}

			lcdTextZEnablePatched = zEnableCall;

			OutputGP4PPDebugString("Steering Wheels: external LCD text depth test : " + string(lcdTextZEnablePatched ? "Applied" : "Not applied"));

			bool flushCall = checkCallTarget(lcdTextFlushCall, LanguageFlushAllTextBatches, "CGP4LCD::Draw FlushAllTextBatches");

			if (flushCall)
			{
				MemUtils::injectFunctionCall(lcdTextFlushCall, PtrToUlong(lcdTextFlushFunc), VAR_NAME(lcdTextFlushFunc));
			}

			lcdTextFlushPatched = flushCall;

			OutputGP4PPDebugString("Steering Wheels: external LCD text on the LCD surface : " + string(flushCall ? "Applied" : "Not applied"));

			bool inputsCall = checkCallTarget(pitMenuInputsCall, ClearInputsInPitMenu, "ClearInputsInPitMenu call");

			if (inputsCall)
			{
				MemUtils::injectFunctionCall(pitMenuInputsCall, PtrToUlong(pitMenuInputsFunc), VAR_NAME(pitMenuInputsFunc));
			}

			OutputGP4PPDebugString("Steering Wheels: external LCD pit menu inputs : " + string(inputsCall ? "Applied" : "Not applied"));
		}

		// Cockpit steering wheel and dash: mesh loading, per-frame selection and clean-up calls
		if (cockpitEnabled && countsRead)
		{
			if (checkCallBytes(cockpitLoadMeshCall, cockpitLoadMeshBytes, "CGP4Cockpit::LoadMesh")
				&& checkCallBytes(cockpitUpdateCall, cockpitUpdateBytes, "CGP4Cockpit update")
				&& checkCallBytes(cockpitDestructorCall, cockpitDestructorBytes, "CGP4Cockpit destructor")
				&& checkCallBytes(lcdDrawCall, lcdDrawBytes, "CGP4LCD::Draw"))
			{
				resetCockpitState();

				// Destructor first, so that a cockpit with our meshes can never be destroyed without clean-up
				MemUtils::injectFunctionCall(cockpitDestructorCall, PtrToUlong(cockpitDestructorFunc), VAR_NAME(cockpitDestructorFunc));

				MemUtils::injectFunctionCall(cockpitUpdateCall, PtrToUlong(cockpitUpdateFunc), VAR_NAME(cockpitUpdateFunc));

				MemUtils::injectFunctionCall(cockpitLoadMeshCall, PtrToUlong(cockpitLoadMeshFunc), VAR_NAME(cockpitLoadMeshFunc));

				MemUtils::injectFunctionCall(lcdDrawCall, PtrToUlong(lcdDrawFunc), VAR_NAME(lcdDrawFunc));

				// Advanced car shader: GP4 applies it to the whole wheel, the mesh loading puts the lit objects back on the cockpit shader
				if (advancedCarShader)
				{
					if (memcmp(MemUtils::addressToPtr<BYTE>(cockpitWheelShaderPush), cockpitWheelShaderPushBytes, sizeof(cockpitWheelShaderPushBytes)) == 0)
					{
						BYTE advancedShader = ADVANCED_CAR_SHADER;

						MemUtils::patchAddress((LPVOID)(cockpitWheelShaderPush + 1), &advancedShader, sizeof(BYTE));

						advancedCarShaderPatched = true;
					}

					OutputGP4PPDebugString("Steering Wheels: advanced car shader on the unlit cockpit steering wheel objects : " + string(advancedCarShaderPatched ? "Applied" : "Not applied"));
				}

				bool colourHook = lcdColourEnabled && checkCallBytes(lcdColourCall, lcdColourBytes, "CGP4LCD::Draw SetFontColour");
				bool scaleHook = lcdScaleEnabled && checkCallBytes(lcdScaleCall, lcdScaleBytes, "CGP4LCD::Draw SetFontScale");

				// Every car starts from the defaults, the individual entries override them
				for (int carIndex = 0; lcdIndividual && (colourHook || scaleHook) && carIndex < numCars; carIndex++)
				{
					string section = lcdSettings.section + to_string(carIndex + 1);
					BGRA colour = lcdColour;
					float scale = lcdScale;

					try
					{
						colour = lcdColourFromIni(lcdIni[section]["Colour"].getVectorAs<short>());
					}
					catch (exception ex) {}

					try
					{
						scale = lcdIni[section]["Scale"].getAs<float>();
					}
					catch (exception ex) {}

					if (!(scale > 0.0f))
					{
						scale = lcdScale;
					}

					lcdCarColours.push_back(colour.getColour());
					lcdCarScales.push_back(scale);

					OutputGP4PPDebugString("Steering Wheels: " + carName(carIndex) + " LCD colour " + to_string(colour.getB()) + ", " + to_string(colour.getG()) + ", " + to_string(colour.getR()) + ", scale " + to_string(scale));
				}

				if (colourHook)
				{
					MemUtils::injectFunctionCall(lcdColourCall, PtrToUlong(lcdSetFontColourFunc), VAR_NAME(lcdSetFontColourFunc));

					lcdColourPatched = true;
				}

				if (scaleHook)
				{
					MemUtils::injectFunctionCall(lcdScaleCall, PtrToUlong(lcdSetFontScaleFunc), VAR_NAME(lcdSetFontScaleFunc));

					lcdScalePatched = true;
				}

				cockpitPatched = true;
			}
		}

		OutputGP4PPDebugString("External Steering Wheels patch : " + string(externalPatched ? "Applied" : "Not applied"));
		OutputGP4PPDebugString("Cockpit Steering Wheels and Dashes patch : " + string(cockpitPatched ? "Applied" : "Not applied"));
		OutputGP4PPDebugString("Cockpit LCD colour patch : " + string(lcdColourPatched ? "Applied" : "Not applied"));
		OutputGP4PPDebugString("Cockpit LCD scale patch : " + string(lcdScalePatched ? "Applied" : "Not applied"));
		OutputGP4PPDebugString("Cockpit LCD font patch : " + string(lcdFontPatched ? "Applied" : "Not applied"));
		OutputGP4PPDebugString("Font glyph page fix : " + string(glyphPagePatched ? "Applied" : "Not applied"));
	}
};
