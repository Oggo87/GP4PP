#include "CarModel.h"
#include "../Utils/Helpers.h"
#include "../Utils/GP4Cars.h"
#include "../Utils/GP4Mesh.h"
#include "../Utils/CarDraw.h"
#include "../GP4MemLib/GP4MemLib.h"
#include <string>
#include <vector>

using namespace GP4MemLib;
using namespace GP4PP;
using namespace std;

// GP4++ car model features: objects of the car models that GP4++ shows or hides
namespace CarModel
{
	// CGP4Car collisionPartsArray_0x164[2].drawPart?_0x170, byte: RenderGameFrame clears it every frame from flags_0x07A.stopCar
	// (retired), and GP4 then draws neither the helmet nor the external steering wheel with its gloves and arms
	const DWORD CAR_HELMET_DRAWN = 0x164 + 2 * 0x2a0 + 0x170;
	const int BODY_PART = 0;

	// Settings variables
	vector<string> retiredHiddenObjects;	// RetiredHiddenObjects: hidden with the helmet

	// A car's retired-hidden objects (and their parts) in each body LOD, found again when the car object or the mesh changes
	// (cars are rebuilt each session)
	struct CarObjects
	{
		const BYTE* carObject = nullptr;
		const BYTE* mesh[MESH_CONTAINER_NUM_LODS] = {};
		vector<int> indices[MESH_CONTAINER_NUM_LODS];
	};

	vector<CarObjects> cars;

	// The objects in this LOD's mesh; the cars whose LOD 0 lacks one are noted once per session
	const vector<int>& findObjects(int car, BYTE* carObject, BYTE* mesh, int lod)
	{
		CarObjects& objects = cars[car];

		if (objects.carObject != carObject)
		{
			objects = CarObjects();
			objects.carObject = carObject;
		}

		if (objects.mesh[lod] != mesh)
		{
			objects.mesh[lod] = mesh;
			objects.indices[lod].clear();

			for (const string& name : retiredHiddenObjects)
			{
				vector<int> found = findObjectAndParts(mesh, name);

				objects.indices[lod].insert(objects.indices[lod].end(), found.begin(), found.end());

				if (found.empty() && lod == 0)
				{
					OutputGP4PPDebugString("Car Model: car " + to_string(car) + " has no " + name + " object");
				}
			}
		}

		return objects.indices[lod];
	}

	// Retired cars' objects, hidden as the body is drawn: whenever GP4 hides the helmet
	void __cdecl hideRetiredObjects(BYTE* carObject, BYTE* mesh, int lod, int part)
	{
		if (part != BODY_PART || MemUtils::field<BYTE>(carObject, CAR_HELMET_DRAWN) != 0)
		{
			return;
		}

		int car = carIndex(carObject, static_cast<int>(cars.size()));

		if (car < 0)
		{
			return;
		}

		for (int objectIndex : findObjects(car, carObject, mesh, lod))
		{
			SetObjectVisibleFunc(mesh, FALSE, objectIndex);
		}
	}

	// Car LOD Object Order Fix, always on. GP4 finds the body's objects by name in LOD 0 only and uses those indices for every LOD,
	// with object 0 as the chassis. Stock cars' LODs list their objects in LOD 0's order; models whose LODs don't (such as
	// multi-scene models) got parts duplicated or missing in crashes, and the body drawn twice in the debris (live checked).
	// Each LOD-0 index is translated by name into the LOD drawn, objects the LOD lacks are skipped, and the chassis is the LOD's
	// cockpit object
	const char* CHASSIS_OBJECT = "cockpit";
	const int OBJECT_ABSENT = -2;		// a translated index: the LOD has no such object, GP4's call is skipped

	// CGP4Car rearLightObjectIndex_0x49a8 and the 4 brake glows after it: LOD 0's indices, which SetupPartForDraw? reads for
	// every LOD between the LOD check below and the part setup end (CarDraw), and the constructor only otherwise
	const DWORD CAR_LIGHT_OBJECTS = 0x49a8;
	const int NUM_LIGHT_OBJECTS = 5;

	DWORD setObjectDrawnFunction = 0x00457660;			// CGP4Mesh::SetObjectDrawn?(drawn, objectIndex), thiscall, RET 8
	DWORD reflectedDrawMeshFunction = 0x004b13b0;		// CGP4ReflectedScene::DrawMesh?(mesh, , , object, , , ), thiscall, RET 0x1c

	// Draw? (EBP = the car throughout): SetObjectDrawn?(the part's LOD mesh, drawn, LOD 0's index) for the parts' objects
	DWORD partObjectDrawnAddress = 0x0048927e;
	// Draw?: SetObjectDrawn?(the body LOD mesh, drawn, 0), the chassis hidden for the debris and shown again
	DWORD chassisDrawnAddress = 0x004892ba;
	// Draw?: the part's LOD mesh Draw(object, world, normalize), the part's object or -1 (the whole mesh)
	DWORD partDrawAddress = 0x00489526;
	const BYTE partDrawBytes[] = { 0x8b, 0x11, 0xff, 0x52, 0x10 };	// mov edx, [ecx]; call [edx+0x10]
	DWORD partDrawJumpBack = 0x0048952b;
	// Draw?: CGP4ReflectedScene::DrawMesh?(the part's LOD mesh, ..., the part's object, ...), its reflection
	DWORD partReflectionAddress = 0x00489422;
	// SetupPartForDraw?: the LOD check before the body's lights (EBP = the car, EDI = the part's mesh container, EBX = the LOD)
	DWORD lightsCheckAddress = 0x00487a73;
	const BYTE lightsCheckBytes[] = { 0x80, 0xbc, 0x1f, 0xbc, 0x00, 0x00, 0x00, 0x04 };	// cmp byte [edi+ebx+0xbc], 4
	DWORD lightsCheckJumpBack = 0x00487a7b;

	DWORD setObjectMaterialSlotFunction = 0x00459600;	// CGP4Mesh::meth_0x459600(objectIndex, slot), thiscall, RET 8

	// CGP4Car::CGP4Car, per body LOD: SetObjectMaterialSlot(the LOD mesh, LOD 0's index, the LOD's lamp material slot) for the
	// rear light and the 4 brake glows (EBP = the car, ECX = the LOD mesh)
	const DWORD lightMaterialAddresses[] = { 0x00486898, 0x004868ac, 0x004868c0, 0x004868d4, 0x004868e8 };

	// A body LOD's index for each of LOD 0's objects, rebuilt when either mesh changes
	struct LodOrder
	{
		BYTE* lod0Mesh = nullptr;
		BYTE* mesh = nullptr;
		DWORD lod0NumObjects = 0;
		DWORD numObjects = 0;
		vector<int> fromLod0;
		int chassis = 0;
	};

	struct CarOrder
	{
		const BYTE* carObject = nullptr;
		LodOrder lods[MESH_CONTAINER_NUM_LODS];
		DWORD lod0Lights[NUM_LIGHT_OBJECTS] = {};
		bool lightsTranslated = false;	// the car's light indices hold this LOD's until the part setup end
	};

	vector<CarOrder> carOrders;

	DWORD numMeshObjects(BYTE* mesh)
	{
		DWORD numObjects = MemUtils::field<DWORD>(mesh, MESH_NUM_OBJECTS);

		return MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) != NULL && numObjects <= MAX_MESH_OBJECTS ? numObjects : 0;
	}

	// Without case, as GetObjectIndexByName compares; -1 when none
	int findObjectByName(BYTE* mesh, const char* name)
	{
		DWORD numObjects = numMeshObjects(mesh);

		for (DWORD objectIndex = 0; objectIndex < numObjects; objectIndex++)
		{
			const char* objectName = meshObjectName(mesh, (int)objectIndex);

			if (objectName != NULL && _stricmp(objectName, name) == 0)
			{
				return (int)objectIndex;
			}
		}

		return -1;
	}

	// LOD 0's object objectIndex in mesh: the same index when the object there has the same name, else found by name,
	// OBJECT_ABSENT when mesh has no such object; unchanged when LOD 0's object has no name
	int lodObjectIndex(BYTE* lod0Mesh, BYTE* mesh, int objectIndex, DWORD numObjects)
	{
		const char* name = meshObjectName(lod0Mesh, objectIndex);

		if (name == NULL)
		{
			return objectIndex;
		}

		const char* lodName = (DWORD)objectIndex < numObjects ? meshObjectName(mesh, objectIndex) : NULL;

		if (lodName != NULL && _stricmp(lodName, name) == 0)
		{
			return objectIndex;
		}

		int lodIndex = findObjectByName(mesh, name);

		return lodIndex != -1 ? lodIndex : OBJECT_ABSENT;
	}

	void buildLodOrder(int car, int lod, LodOrder& order, BYTE* lod0Mesh, BYTE* mesh)
	{
		order.lod0Mesh = lod0Mesh;
		order.mesh = mesh;
		order.lod0NumObjects = numMeshObjects(lod0Mesh);
		order.numObjects = numMeshObjects(mesh);
		order.fromLod0.clear();

		int moved = 0;
		int absent = 0;

		for (DWORD objectIndex = 0; lod > 0 && objectIndex < order.lod0NumObjects; objectIndex++)
		{
			int lodIndex = lodObjectIndex(lod0Mesh, mesh, (int)objectIndex, order.numObjects);

			if (lodIndex != (int)objectIndex)
			{
				(lodIndex != OBJECT_ABSENT ? moved : absent)++;
			}

			order.fromLod0.push_back(lodIndex);
		}

		int chassis = findObjectByName(mesh, CHASSIS_OBJECT);

		order.chassis = chassis != -1 ? chassis : 0;

		if (moved > 0 || order.chassis != 0)
		{
			OutputGP4PPDebugString("Car LOD Object Order Fix : car " + to_string(car) + " LOD " + to_string(lod) + ", " + to_string(moved) +
				" objects in another order, " + to_string(absent) + " absent, chassis " + to_string(order.chassis));
		}
	}

	// The car's order for the mesh drawn, NULL when it isn't one of the car's body LODs; lod = its LOD
	LodOrder* findLodOrder(BYTE* carObject, BYTE* mesh, int& lod)
	{
		int car = carIndex(carObject, static_cast<int>(carOrders.size()));
		BYTE* meshes = car >= 0 && mesh != NULL ? MemUtils::field<BYTE*>(carObject, CAR_BODY_MESHES) : NULL;
		BYTE* lod0Mesh = meshes != NULL ? MemUtils::field<BYTE*>(meshes, MESH_CONTAINER_LODS) : NULL;

		if (lod0Mesh == NULL)
		{
			return NULL;
		}

		for (lod = 0; lod < MESH_CONTAINER_NUM_LODS && MemUtils::field<BYTE*>(meshes, MESH_CONTAINER_LODS + lod * sizeof(DWORD)) != mesh; lod++) {}

		if (lod == MESH_CONTAINER_NUM_LODS)
		{
			return NULL;
		}

		CarOrder& carOrder = carOrders[car];

		if (carOrder.carObject != carObject)
		{
			carOrder = CarOrder();
			carOrder.carObject = carObject;
		}

		LodOrder& order = carOrder.lods[lod];

		if (order.mesh != mesh || order.lod0Mesh != lod0Mesh || order.numObjects != numMeshObjects(mesh) || order.lod0NumObjects != numMeshObjects(lod0Mesh))
		{
			buildLodOrder(car, lod, order, lod0Mesh, mesh);
		}

		return &order;
	}

	int translatedIndex(const LodOrder& order, int lod, int objectIndex)
	{
		return lod > 0 && objectIndex >= 0 && objectIndex < (int)order.fromLod0.size() ? order.fromLod0[objectIndex] : objectIndex;
	}

	// LOD 0's index as the mesh's, OBJECT_ABSENT when the mesh lacks the object; unchanged on LOD 0 and other meshes, and for -1
	int __cdecl translateObject(BYTE* carObject, BYTE* mesh, int objectIndex)
	{
		int lod = 0;
		LodOrder* order = objectIndex >= 0 ? findLodOrder(carObject, mesh, lod) : NULL;

		return order != NULL ? translatedIndex(*order, lod, objectIndex) : objectIndex;
	}

	// GP4's chassis, object 0, as the body LOD's cockpit object
	int __cdecl translateChassis(BYTE* carObject, BYTE* mesh, int objectIndex)
	{
		int lod = 0;
		LodOrder* order = objectIndex == 0 ? findLodOrder(carObject, mesh, lod) : NULL;

		return order != NULL ? order->chassis : objectIndex;
	}

	// CGP4Car::CGP4Car: LOD 0's light index as the LOD mesh's, for its lamp material. Looked up directly, as the car isn't in
	// arr_Cars yet
	int __cdecl translateLightMaterialObject(BYTE* carObject, BYTE* mesh, int objectIndex)
	{
		BYTE* meshes = MemUtils::field<BYTE*>(carObject, CAR_BODY_MESHES);
		BYTE* lod0Mesh = meshes != NULL ? MemUtils::field<BYTE*>(meshes, MESH_CONTAINER_LODS) : NULL;

		if (lod0Mesh == NULL || mesh == NULL || mesh == lod0Mesh || objectIndex < 0 || (DWORD)objectIndex >= numMeshObjects(lod0Mesh))
		{
			return objectIndex;
		}

		return lodObjectIndex(lod0Mesh, mesh, objectIndex, numMeshObjects(mesh));
	}

	void restoreLights(BYTE* carObject, CarOrder& carOrder)
	{
		if (carOrder.lightsTranslated && carOrder.carObject == carObject)
		{
			memcpy(carObject + CAR_LIGHT_OBJECTS, carOrder.lod0Lights, sizeof(carOrder.lod0Lights));
		}

		carOrder.lightsTranslated = false;
	}

	// Before SetupPartForDraw? sets the body's lights: their indices as this LOD's (-1 when it lacks the object), until the part
	// setup end (restoreLightsAtDraw)
	void __cdecl translateLights(BYTE* carObject, BYTE* meshContainer, int lod)
	{
		int car = carIndex(carObject, static_cast<int>(carOrders.size()));

		if (car < 0)
		{
			return;
		}

		restoreLights(carObject, carOrders[car]);

		if (lod <= 0 || lod >= MESH_CONTAINER_NUM_LODS || meshContainer == NULL || meshContainer != MemUtils::field<BYTE*>(carObject, CAR_BODY_MESHES))
		{
			return;
		}

		int meshLod = 0;
		LodOrder* order = findLodOrder(carObject, MemUtils::field<BYTE*>(meshContainer, MESH_CONTAINER_LODS + lod * sizeof(DWORD)), meshLod);

		if (order == NULL || meshLod != lod)
		{
			return;
		}

		CarOrder& carOrder = carOrders[car];
		int* lights = reinterpret_cast<int*>(carObject + CAR_LIGHT_OBJECTS);

		memcpy(carOrder.lod0Lights, lights, sizeof(carOrder.lod0Lights));

		for (int light = 0; light < NUM_LIGHT_OBJECTS; light++)
		{
			int objectIndex = translatedIndex(*order, lod, lights[light]);

			lights[light] = objectIndex != OBJECT_ABSENT ? objectIndex : -1;
		}

		carOrder.lightsTranslated = true;
	}

	void __cdecl restoreLightsAtDraw(BYTE* carObject, BYTE* mesh, int lod, int part)
	{
		int car = carIndex(carObject, static_cast<int>(carOrders.size()));

		if (car >= 0)
		{
			restoreLights(carObject, carOrders[car]);
		}
	}

	// Replaces call SetObjectDrawn?: [esp + 4] = drawn, [esp + 8] = the object, ECX = the mesh
	__declspec(naked) void partObjectDrawnFunction()
	{
		__asm pushad
		__asm push dword ptr [esp + 0x20 + 8]
		__asm push ecx
		__asm push ebp
		__asm call translateObject
		__asm add esp, 12
		__asm cmp eax, OBJECT_ABSENT
		__asm je skipPartObject
		__asm mov [esp + 0x20 + 8], eax
		__asm popad
		__asm jmp setObjectDrawnFunction

	skipPartObject:
		__asm popad
		__asm ret 8
	}

	// Replaces call SetObjectDrawn?: [esp + 4] = drawn, [esp + 8] = 0, ECX = the mesh
	__declspec(naked) void chassisDrawnFunction()
	{
		__asm pushad
		__asm push dword ptr [esp + 0x20 + 8]
		__asm push ecx
		__asm push ebp
		__asm call translateChassis
		__asm add esp, 12
		__asm mov [esp + 0x20 + 8], eax
		__asm popad
		__asm jmp setObjectDrawnFunction
	}

	// Replaces mov edx, [ecx]; call [edx+0x10]: [esp] = the object, [esp + 4] = world, [esp + 8] = normalize, ECX = the mesh
	__declspec(naked) void partDrawFunction()
	{
		__asm pushad
		__asm push dword ptr [esp + 0x20]
		__asm push ecx
		__asm push ebp
		__asm call translateObject
		__asm add esp, 12
		__asm cmp eax, OBJECT_ABSENT
		__asm je skipPartDraw
		__asm mov [esp + 0x20], eax
		__asm popad
		__asm mov edx, [ecx]
		__asm call dword ptr [edx + 0x10]
		__asm jmp partDrawJumpBack

	skipPartDraw:
		__asm popad
		__asm add esp, 12
		__asm jmp partDrawJumpBack
	}

	// Replaces call CGP4ReflectedScene::DrawMesh?: [esp + 4] = the mesh, [esp + 0x10] = the object, 7 arguments
	__declspec(naked) void partReflectionFunction()
	{
		__asm pushad
		__asm push dword ptr [esp + 0x20 + 0x10]
		__asm push dword ptr [esp + 0x24 + 4]
		__asm push ebp
		__asm call translateObject
		__asm add esp, 12
		__asm cmp eax, OBJECT_ABSENT
		__asm je skipPartReflection
		__asm mov [esp + 0x20 + 0x10], eax
		__asm popad
		__asm jmp reflectedDrawMeshFunction

	skipPartReflection:
		__asm popad
		__asm ret 0x1c
	}

	// Replaces call SetObjectMaterialSlot: [esp + 4] = LOD 0's object, [esp + 8] = the slot, ECX = the LOD mesh
	__declspec(naked) void lightMaterialFunction()
	{
		__asm pushad
		__asm push dword ptr [esp + 0x20 + 4]
		__asm push ecx
		__asm push ebp
		__asm call translateLightMaterialObject
		__asm add esp, 12
		__asm cmp eax, OBJECT_ABSENT
		__asm je skipLightMaterial
		__asm mov [esp + 0x20 + 4], eax
		__asm popad
		__asm jmp setObjectMaterialSlotFunction

	skipLightMaterial:
		__asm popad
		__asm ret 8
	}

	// Replaces cmp byte [edi+ebx+0xbc], 4, which the jnc after it reads
	__declspec(naked) void lightsCheckFunction()
	{
		__asm pushad
		__asm push ebx
		__asm push edi
		__asm push ebp
		__asm call translateLights
		__asm add esp, 12
		__asm popad
		__asm cmp byte ptr [edi + ebx + 0xbc], 4
		__asm jmp lightsCheckJumpBack
	}

	void applyLodObjectOrderFix(int numCars)
	{
		bool partObjectDrawnCode = MemUtils::isCallTo(partObjectDrawnAddress, setObjectDrawnFunction);
		bool chassisDrawnCode = MemUtils::isCallTo(chassisDrawnAddress, setObjectDrawnFunction);
		bool partDrawCode = MemUtils::bytesMatch(partDrawAddress, partDrawBytes);
		bool partReflectionCode = MemUtils::isCallTo(partReflectionAddress, reflectedDrawMeshFunction);
		bool lightsCheckCode = MemUtils::bytesMatch(lightsCheckAddress, lightsCheckBytes);
		bool carDrawCode = CarDraw::available();
		bool lightMaterialCode = true;

		for (DWORD address : lightMaterialAddresses)
		{
			lightMaterialCode = lightMaterialCode && MemUtils::isCallTo(address, setObjectMaterialSlotFunction);
		}

		bool applied = partObjectDrawnCode && chassisDrawnCode && partDrawCode && partReflectionCode && lightsCheckCode && carDrawCode &&
			lightMaterialCode;

		if (applied)
		{
			carOrders.resize(numCars);
			MemUtils::injectFunctionCall(partObjectDrawnAddress, PtrToUlong(partObjectDrawnFunction), VAR_NAME(partObjectDrawnFunction));
			MemUtils::injectFunctionCall(chassisDrawnAddress, PtrToUlong(chassisDrawnFunction), VAR_NAME(chassisDrawnFunction));
			MemUtils::rerouteFunction(partDrawAddress, PtrToUlong(partDrawFunction), sizeof(partDrawBytes), VAR_NAME(partDrawFunction));
			MemUtils::injectFunctionCall(partReflectionAddress, PtrToUlong(partReflectionFunction), VAR_NAME(partReflectionFunction));
			MemUtils::rerouteFunction(lightsCheckAddress, PtrToUlong(lightsCheckFunction), sizeof(lightsCheckBytes), VAR_NAME(lightsCheckFunction));
			CarDraw::addPartCallback(restoreLightsAtDraw);

			for (DWORD address : lightMaterialAddresses)
			{
				MemUtils::injectFunctionCall(address, PtrToUlong(lightMaterialFunction), VAR_NAME(lightMaterialFunction));
			}
		}
		else
		{
			const pair<bool, string> sites[] = {
				{ partObjectDrawnCode, MemUtils::dwordToString(partObjectDrawnAddress) + " (Draw? part objects)" },
				{ chassisDrawnCode, MemUtils::dwordToString(chassisDrawnAddress) + " (Draw? chassis)" },
				{ partDrawCode, MemUtils::dwordToString(partDrawAddress) + " (Draw? part draw)" },
				{ partReflectionCode, MemUtils::dwordToString(partReflectionAddress) + " (Draw? part reflection)" },
				{ lightsCheckCode, MemUtils::dwordToString(lightsCheckAddress) + " (SetupPartForDraw? lights)" },
				{ carDrawCode, "the Car Draw hook" },
				{ lightMaterialCode, MemUtils::dwordToString(lightMaterialAddresses[0]) + " (CGP4Car light materials)" }
			};

			for (const pair<bool, string>& site : sites)
			{
				if (!site.first)
				{
					OutputGP4PPDebugString("Car LOD Object Order Fix: unexpected bytes at " + site.second);
				}
			}
		}

		OutputGP4PPDebugString("Car LOD Object Order Fix : " + string(applied ? "Applied" : "Not applied"));
	}

	void LoadSettings(IniFile iniSettings)
	{
		try
		{
			for (const string& name : iniSettings["CarModel"]["RetiredHiddenObjects"].getVector())
			{
				if (!name.empty())
				{
					retiredHiddenObjects.push_back(name);
				}
			}
		}
		catch (exception ex) {}

		string names;

		for (const string& name : retiredHiddenObjects)
		{
			names += (names.empty() ? "" : ", ") + name;
		}

		OutputGP4PPDebugString("Retired Hidden Objects : " + (names.empty() ? string("None") : names));
	}

	void ApplyPatches()
	{
		int numCars = readNumCars();

		if (numCars == 0)
		{
			OutputGP4PPDebugString("Car Model: number of cars not found in GP4's code, Car LOD Object Order Fix and Retired Hidden Objects not applied");
			return;
		}

		applyLodObjectOrderFix(numCars);

		if (retiredHiddenObjects.empty())
		{
			return;
		}

		cars.resize(numCars);
		CarDraw::addPartCallback(hideRetiredObjects);

		OutputGP4PPDebugString("Retired Hidden Objects : Applied");
	}
}
