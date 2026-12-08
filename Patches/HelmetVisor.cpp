#include "HelmetVisor.h"
#include "../Utils/Helpers.h"
#include "../Utils/CGP4Glass.h"
#include "../IniLib/IniLib.h"
#include "../GP4MemLib/GP4MemLib.h"

using namespace std;
using namespace GP4MemLib;
using namespace IniLib;
using namespace GP4PP;

namespace HelmetVisor
{
	//Vars and Data Addresses
	DWORD helmetColoursBaseAddress = 0x00644030;	// VisorColours, VisorColour[22]: tint colour and transparency per car slot (team * 2 + driver)
	const int NUM_VISOR_COLOURS = 22;				// the table's size, fixed in GP4.exe's data (not the car count)
	const DWORD VISOR_COLOUR_SIZE = 0x8;

	// CGP4Car::InitCarRenderState?, the table's only reader: fld [eax + 0x644034] - mov esi, [eax + 0x644030]
	DWORD visorColoursRead = 0x00486e80;
	BYTE visorColoursReadBytes[] = { 0xd9, 0x80, 0x34, 0x40, 0x64, 0x00, 0x8b, 0xb0, 0x30, 0x40, 0x64, 0x00 };

	//Storage variables
	bool individualHelmetVisorColours = true;
	std::vector<CGP4Glass> helmetVisorGlassData;

	void LoadSettings(IniFile iniSettings, std::string basePath)
	{
		CGP4Glass defaultGlass, glass;
		string iniFileName = "VisorColours.ini";
		IniFile iniVisorSettings;

		defaultGlass.colour = { 0, 0, 0, 0 };
		defaultGlass.transparencyMultiplier = 0.5;

		try
		{
			individualHelmetVisorColours = iniSettings["HelmetVisor"]["Individual"].getAs<bool>();
		}
		catch (exception ex) {}

		OutputGP4PPDebugString("Individual Helmet Visor Colours: " + string(individualHelmetVisorColours ? "Enabled" : "Disabled"));

		defaultGlass.LoadGlassSettings(iniSettings, "Helmet Visor", "HelmetVisor");

		if (individualHelmetVisorColours)
		{
			try
			{
				iniFileName = iniSettings["HelmetVisor"]["Ini"].getString();
			}
			catch (exception ex) {}

			if (iniVisorSettings.load(basePath + iniFileName))
			{
				OutputGP4PPDebugString("Loaded Helmet Visor INI: " + iniFileName);
			}
			else
			{
				individualHelmetVisorColours = false;

				OutputGP4PPDebugString("Failed to open Helmet Visor INI: " + iniFileName);
			}
		}

		for (int i = 1; i <= NUM_VISOR_COLOURS; i++)
		{
			glass = defaultGlass;

			if (individualHelmetVisorColours)
			{

				glass.LoadGlassSettings(iniVisorSettings, "Helmet Visor " + to_string(i), "HelmetVisor" + to_string(i));
			}

			helmetVisorGlassData.push_back(glass);
		}
	}

	void ApplyPatches()
	{
		// Nothing loaded without GP4PP.ini: GP4's own VisorColours stay
		if (helmetVisorGlassData.size() < NUM_VISOR_COLOURS)
		{
			OutputGP4PPDebugString("Helmet Visor patch : Not applied (no settings), GP4's own visor colours");
			return;
		}

		// Only while GP4 reads the table from there: a tool that moves or resizes it changes this code
		if (!MemUtils::bytesMatch(visorColoursRead, visorColoursReadBytes))
		{
			OutputGP4PPDebugString("Helmet Visor: unexpected bytes at " + MemUtils::dwordToString(visorColoursRead) + " (InitCarRenderState? VisorColours read), patch not applied");
			return;
		}

		for (int i = 0; i < NUM_VISOR_COLOURS; i++)
		{
			//Patch Helmet Visor Colour and Transparency
			MemUtils::patchValue(helmetColoursBaseAddress + i * VISOR_COLOUR_SIZE, (DWORD)helmetVisorGlassData[i].colour);
			MemUtils::patchValue(helmetColoursBaseAddress + 0x4 + i * VISOR_COLOUR_SIZE, helmetVisorGlassData[i].transparencyMultiplier);
		}

		OutputGP4PPDebugString("Helmet Visor patch : Applied");
	}
}