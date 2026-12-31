#pragma once

#include <windows.h>

// GP4++'s hook as GP4 sets up each car part for drawing, shared by the patches: GP4 has set the part's objects for this frame
// (for the body: its rear light, brake glows, z_cockpit_insert, visor and mirrors), and nothing shows them again before the draw

namespace CarDraw
{
	// carObject = the CGP4Car, mesh = the part's LOD mesh, lod = its LOD, part = the collision part (0 = the body)
	typedef void(__cdecl* PartCallback)(BYTE* carObject, BYTE* mesh, int lod, int part);

	// From the patches' ApplyPatches
	void addPartCallback(PartCallback callback);

	// Whether GP4's code at the hook is as expected, for patches that rely on their callback running
	bool available();

	// After every patch's ApplyPatches: hooks GP4 only when a callback was added
	void ApplyPatches();
}
