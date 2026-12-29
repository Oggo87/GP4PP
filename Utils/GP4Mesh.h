#pragma once

#include <windows.h>
#include <string.h>
#include <string>
#include <vector>
#include "D3DTypes.h"
#include "GP4Device.h"
#include "../GP4MemLib/GP4MemLib.h"

// CGP4Mesh layout, functions and object helpers, shared by the patches (names as in Ghidra)

namespace GP4PP
{
	// CGP4Mesh
	const DWORD MESH_DRAW = 0x10;					// vtable offset of Draw
	const DWORD MESH_VERSION = 0x14;				// MVersion_0x14, the mesh file's version
	const DWORD MESH_FILE_NAME = 0xa0;				// fileName_0xa0, char[128]
	const DWORD MESH_DEVICE = 0x1ac;				// cgp4Device_0x1ac
	const DWORD MESH_NUM_OBJECTS = 0x1b0;			// numObjects_0x1b0
	const DWORD MESH_OBJECTS = 0x1b4;				// arrMeshObjects_0x1b4, MESH_OBJECT_SIZE per object
	const DWORD MESH_USE_PARENT_MATRIX = 0x1f8;		// useParentMatrix?_0x1f8, byte: every object uses the parent object's matrix (SetMatrix?, UpdateMatrices?, GetWorldBoundingSphere?)
	const DWORD MESH_PARENT_OBJECT = 0x1fc;			// parentObjectIndex_0x1fc
	const DWORD MESH_NUM_FVF_BLOCKS = 0x1ec;		// numMeshFVFBlocks_0x1ec
	const DWORD MESH_FVF_BLOCKS = 0x1f0;			// arrFVFBlocks_0x1f0, FVF_BLOCK_SIZE per block
	const DWORD MESH_NUM_TEXTURES = 0x208;			// numTextures_0x208, entries of MESH_TEXTURE_INDICES
	const DWORD MESH_TEXTURE_INDICES = 0x20c;		// arrTextureIndices_0x20c, int*: the texture index of each mesh texture slot (SetTextureSlot?)
	const DWORD MESH_MATRICES_DIRTY = 0x294;		// matricesDirty_0x294, byte: set by SetMatrix?, UpdateMatrices? rebuilds the object matrices and clears it
	const DWORD MAX_MESH_OBJECTS = 0x10000;			// sanity limit before walking a mesh's objects

	// CGP4CarRelatedMeshContainer: a car mesh with its LODs
	const DWORD MESH_CONTAINER_LODS = 0x4;			// cgp4meshLodsArray_0x4, CGP4Mesh*[5]
	const int MESH_CONTAINER_NUM_LODS = 5;

	// CGP4MeshFVFBlock: the mesh's render blocks, each with attribute blocks drawing one object with up to 8 texture slots
	const DWORD FVF_BLOCK_SIZE = 0x1cc;
	const DWORD FVF_NUM_ATTRIBUTE_BLOCKS = 0x170;	// numAttributeBlocks_0x170
	const DWORD FVF_ATTRIBUTE_BLOCKS = 0x174;		// attributeBlocksArray_0x174, ATTRIBUTE_BLOCK_SIZE per block

	// CGP4MeshAttributeBlock
	const DWORD ATTRIBUTE_BLOCK_SIZE = 0x40;
	const DWORD ATTRIBUTE_TEXTURE_SLOTS = 0x00;		// textureIndexArray_0x0, int[8]: a mesh texture slot per stage, -1 when none
	const DWORD ATTRIBUTE_NUM_TEXTURE_SLOTS = 8;
	const DWORD ATTRIBUTE_OBJECT = 0x24;			// objectIndex_0x24

	// CGP4MeshObject
	const DWORD MESH_OBJECT_SIZE = 0x34;
	const DWORD MESH_OBJECT_DATA = 0x08;			// CGP4MeshObjectData*, shared by the mesh's objects
	const DWORD MESH_OBJECT_INDEX = 0x0c;			// the object's index in the object data arrays

	// CGP4MeshObjectData: one array per object property
	const DWORD OBJECT_DATA_STATES = 0x00;			// arrObjectState_0x0, OBJECT_STATE_SIZE per object
	const DWORD OBJECT_DATA_BOUNDS = 0x04;			// arrBounds_0x4, OBJECT_BOUNDS_SIZE per object
	const DWORD OBJECT_DATA_TRANSFORMS = 0x08;		// arrTransform_0x8, OBJECT_TRANSFORM_SIZE per object
	const DWORD OBJECT_DATA_SHADER_DATA = 0x14;		// arrShaderData_0x14, CGP4MeshShaderData per object
	const DWORD OBJECT_DATA_INFO = 0x18;			// arrObjectInfo_0x18, OBJECT_INFO_SIZE per object

	// CGP4MeshObjectState, starting with its CGP4MeshObjectFlag bits
	const DWORD OBJECT_STATE_SIZE = 0x14;
	const DWORD OBJECT_FLAG_SHARED_PARENT_MATRIX = 0x01;	// set on the parent object once every object points at its matrix
	const DWORD OBJECT_FLAG_DRAWN = 0x08;

	// CGP4MeshObjectBounds
	const DWORD OBJECT_BOUNDS_SIZE = 0x3c;
	const DWORD OBJECT_BOUNDS_RADIUS = 0x04;		// bounding sphere radius, object space
	const DWORD OBJECT_BOUNDS_CENTRE = 0x08;		// centre_0x8, in the frame the object is drawn in (GetWorldBoundingSphere? transforms it by that matrix alone)
	const DWORD OBJECT_BOUNDS_MIN = 0x14;			// bounding box, object space
	const DWORD OBJECT_BOUNDS_MAX = 0x20;

	// CGP4MeshObjectTransform
	const DWORD OBJECT_TRANSFORM_SIZE = 0x94;
	const DWORD OBJECT_TRANSFORM_MATRIX = 0x4c;
	const DWORD OBJECT_TRANSFORM_PARENT = 0x8c;		// matrixPtr_0x8c, the matrix the object is drawn with

	// CGP4MeshObjectInfo, starting with the object name
	const DWORD OBJECT_INFO_SIZE = 0x88;
	const DWORD OBJECT_INFO_MATRIX = 0x40;			// tMatrix_0x40, the object's transform from the mesh file, object to mesh space

	// Per-object shader slot: the shader and its parameters
	struct CGP4MeshShaderData {
		DWORD* shader;
		DWORD params[8];
	};

	// CGP4CarShader / CGP4AdvancedCarShader's view of CGP4MeshShaderData params, on emissive objects:
	// TEXTUREFACTOR grey = (1 - value) * 255. GP4 writes them for the brake glows only
	const int CAR_PARAM_ADVANCED_INV_GLOW = 3;	// advancedInvGlow_0xc, read by CGP4AdvancedCarShader
	const int CAR_PARAM_INV_GLOW = 4;			// invGlow_0x10, read by CGP4CarShader

	// CGP4VisorShader's view of CGP4MeshShaderData params: a tint pass, then an overlay pass
	struct VisorShaderParams {
		DWORD tintColour;
		float tintAlpha;
		DWORD overlayColour;
		float overlayAlpha;
		DWORD overlayTexture;	// texture index as a float, copied as bits: 0xffffffff (NaN) = none
		float overlayUShift;
		float unused[2];
	};

	// Function Pointer Types
	typedef DWORD(__thiscall* AllocateMeshType)(BYTE*, int, int);
	typedef void(__thiscall* RemoveMeshType)(BYTE*, DWORD);
	typedef bool(__thiscall* LoadGP4MeshFileType)(BYTE*, const char*, int);
	typedef void(__thiscall* PrepareMeshType)(BYTE*, int, int);
	typedef DWORD(__thiscall* GetObjectIndexByNameType)(BYTE*, const char*);
	typedef void(__thiscall* SetObjectVisibleType)(BYTE*, int, int);
	typedef void(__thiscall* SetObjectMaterialSlotType)(BYTE*, int, int);
	typedef void(__thiscall* ApplyShaderToObjectType)(BYTE*, BYTE*, int, int);
	typedef BYTE* (__cdecl* GetShaderType)(int);
	typedef void(__thiscall* MeshSetTransformType)(BYTE*, const D3DMATRIX*, int);
	typedef void(__thiscall* MeshUpdateTransformsType)(BYTE*, int, char);
	typedef void(__thiscall* MeshDrawType)(BYTE*, int, void*, char);
	typedef BYTE* (__thiscall* GetObjectShaderType)(BYTE*, int);
	typedef void(__thiscall* SetTextureSlotType)(BYTE*, int, int, bool);

	// Function Pointers. Draw is called through the mesh's vtable, see drawMeshObject
	const AllocateMeshType AllocateMeshFunc = (AllocateMeshType)0x00450cb0;
	const RemoveMeshType RemoveMeshFunc = (RemoveMeshType)0x00450e90;
	const LoadGP4MeshFileType LoadGP4MeshFileFunc = (LoadGP4MeshFileType)0x004569d0;
	const PrepareMeshType PrepareMeshFunc = (PrepareMeshType)0x00457810;
	const GetObjectIndexByNameType GetObjectIndexByNameFunc = (GetObjectIndexByNameType)0x00457200;
	const SetObjectVisibleType SetObjectVisibleFunc = (SetObjectVisibleType)0x00457660;
	// CGP4Mesh::meth_0x459600(objectIndex, slot): the material slot of every draw group of the object, in every FVF block
	const SetObjectMaterialSlotType SetObjectMaterialSlotFunc = (SetObjectMaterialSlotType)0x00459600;
	const ApplyShaderToObjectType ApplyShaderToObjectFunc = (ApplyShaderToObjectType)0x00457260;
	const GetShaderType GetShaderFunc = (GetShaderType)0x0045ee70;
	const MeshSetTransformType MeshSetTransformFunc = (MeshSetTransformType)0x004578c0;
	const MeshUpdateTransformsType MeshUpdateTransformsFunc = (MeshUpdateTransformsType)0x00457e70;
	const GetObjectShaderType GetObjectShaderFunc = (GetObjectShaderType)0x00457510;
	const SetTextureSlotType SetTextureSlotFunc = (SetTextureSlotType)0x00459290;	// CGP4Mesh::SetTextureSlot?(slot, textureIndex, releaseOld)

	// Calls the mesh's own Draw, through its vtable
	inline void drawMeshObject(BYTE* mesh, int objectIndex, void* matrix, char flag)
	{
		MeshDrawType draw = *reinterpret_cast<MeshDrawType*>(GP4MemLib::MemUtils::field<BYTE*>(mesh, 0) + MESH_DRAW);
		draw(mesh, objectIndex, matrix, flag);
	}

	// The texture manager (CGP4Manager) of a mesh's device, NULL when there is none
	inline BYTE* meshTextureManager(BYTE* mesh)
	{
		BYTE* device = mesh != NULL ? GP4MemLib::MemUtils::field<BYTE*>(mesh, MESH_DEVICE) : NULL;

		return device != NULL ? GP4MemLib::MemUtils::field<BYTE*>(device, DEVICE_MANAGER) : NULL;
	}

	// Mesh texture slots (any stage) drawn by the objects marked in objects, one bool per slot
	inline std::vector<bool> textureSlotsOfObjects(BYTE* mesh, const std::vector<bool>& objects)
	{
		int numSlots = GP4MemLib::MemUtils::field<int>(mesh, MESH_NUM_TEXTURES);
		std::vector<bool> slots(numSlots > 0 ? numSlots : 0, false);
		DWORD numBlocks = GP4MemLib::MemUtils::field<DWORD>(mesh, MESH_NUM_FVF_BLOCKS);
		BYTE* blocks = GP4MemLib::MemUtils::field<BYTE*>(mesh, MESH_FVF_BLOCKS);

		for (DWORD blockIndex = 0; blocks != NULL && blockIndex < numBlocks; blockIndex++)
		{
			BYTE* block = blocks + blockIndex * FVF_BLOCK_SIZE;
			DWORD numAttributes = GP4MemLib::MemUtils::field<DWORD>(block, FVF_NUM_ATTRIBUTE_BLOCKS);
			BYTE* attributes = GP4MemLib::MemUtils::field<BYTE*>(block, FVF_ATTRIBUTE_BLOCKS);

			for (DWORD attributeIndex = 0; attributes != NULL && attributeIndex < numAttributes; attributeIndex++)
			{
				BYTE* attribute = attributes + attributeIndex * ATTRIBUTE_BLOCK_SIZE;
				int objectIndex = GP4MemLib::MemUtils::field<int>(attribute, ATTRIBUTE_OBJECT);

				if (objectIndex < 0 || (size_t)objectIndex >= objects.size() || !objects[objectIndex])
				{
					continue;
				}

				for (DWORD stage = 0; stage < ATTRIBUTE_NUM_TEXTURE_SLOTS; stage++)
				{
					int slot = GP4MemLib::MemUtils::field<int>(attribute, ATTRIBUTE_TEXTURE_SLOTS + stage * sizeof(int));

					if (slot >= 0 && (size_t)slot < slots.size())
					{
						slots[slot] = true;
					}
				}
			}
		}

		return slots;
	}

	inline void hideAllObjects(BYTE* mesh)
	{
		if (mesh == NULL)
		{
			return;
		}

		DWORD numObjects = GP4MemLib::MemUtils::field<DWORD>(mesh, MESH_NUM_OBJECTS);

		if (numObjects > MAX_MESH_OBJECTS)
		{
			return;
		}

		for (int objectIndex = (int)numObjects - 1; objectIndex >= 0; objectIndex--)
		{
			SetObjectVisibleFunc(mesh, 0, objectIndex);
		}
	}

	inline void showObject(BYTE* mesh, int objectIndex, bool visible)
	{
		if (objectIndex != -1)
		{
			SetObjectVisibleFunc(mesh, visible ? 1 : 0, objectIndex);
		}
	}

	// Name of a mesh object as stored in its file, NULL when the object has no info
	inline const char* meshObjectName(BYTE* mesh, int objectIndex)
	{
		BYTE* record = GP4MemLib::MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) + objectIndex * MESH_OBJECT_SIZE;
		BYTE* data = GP4MemLib::MemUtils::field<BYTE*>(record, MESH_OBJECT_DATA);

		if (data == NULL || GP4MemLib::MemUtils::field<BYTE*>(data, OBJECT_DATA_INFO) == NULL)
		{
			return NULL;
		}

		return reinterpret_cast<const char*>(GP4MemLib::MemUtils::field<BYTE*>(data, OBJECT_DATA_INFO) + GP4MemLib::MemUtils::field<int>(record, MESH_OBJECT_INDEX) * OBJECT_INFO_SIZE);
	}

	inline bool objectDrawn(BYTE* mesh, int objectIndex)
	{
		BYTE* record = GP4MemLib::MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) + objectIndex * MESH_OBJECT_SIZE;
		BYTE* data = GP4MemLib::MemUtils::field<BYTE*>(record, MESH_OBJECT_DATA);

		return data != NULL && (GP4MemLib::MemUtils::field<DWORD>(GP4MemLib::MemUtils::field<BYTE*>(data, OBJECT_DATA_STATES), GP4MemLib::MemUtils::field<int>(record, MESH_OBJECT_INDEX) * OBJECT_STATE_SIZE) & OBJECT_FLAG_DRAWN) != 0;
	}

	// baseName itself or one of its parts, baseName[0], baseName[1]...: without case, as GetObjectIndexByName compares
	inline bool isObjectOrPart(const char* name, const std::string& baseName)
	{
		size_t length = baseName.size();

		return name != NULL && _strnicmp(name, baseName.c_str(), length) == 0 && (name[length] == '\0' || name[length] == '[');
	}

	// Every object named baseName or one of its parts, in mesh order
	inline std::vector<int> findObjectAndParts(BYTE* mesh, const std::string& baseName)
	{
		std::vector<int> objectIndices;
		DWORD numObjects = GP4MemLib::MemUtils::field<DWORD>(mesh, MESH_NUM_OBJECTS);

		for (DWORD objectIndex = 0; GP4MemLib::MemUtils::field<BYTE*>(mesh, MESH_OBJECTS) != NULL && numObjects <= MAX_MESH_OBJECTS && objectIndex < numObjects; objectIndex++)
		{
			if (isObjectOrPart(meshObjectName(mesh, (int)objectIndex), baseName))
			{
				objectIndices.push_back((int)objectIndex);
			}
		}

		return objectIndices;
	}
}
