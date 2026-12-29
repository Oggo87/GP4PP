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
		if (retiredHiddenObjects.empty())
		{
			return;
		}

		int numCars = readNumCars();

		if (numCars == 0)
		{
			OutputGP4PPDebugString("Car Model: number of cars not found in GP4's code, Retired Hidden Objects not applied");
			return;
		}

		cars.resize(numCars);
		CarDraw::addPartCallback(hideRetiredObjects);

		OutputGP4PPDebugString("Retired Hidden Objects : Applied");
	}
}
