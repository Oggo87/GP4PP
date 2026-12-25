#pragma once
#include "Helpers.h"
#include "../IniLib/IniLib.h"
#include "../GP4MemLib/GP4MemLib.h"
#include <windows.h>
#include <algorithm>
#include <iterator>

namespace GP4PP
{
    void LoadTweakerHook();

    class Tweaker
    {
    public:
        // Friend function to allow hook access
        friend void LoadTweakerHook();

        // Accessor - does NOT allocate
        static Tweaker* getInstance()
        {
            return tweakerInstance;
        }

        // Hook responsible for instancing + injection logic
        static void Hook(IniLib::IniFile iniSettings)
        {
            if (tweakerInstance)
                return;

            GP4MemLib::MemUtils::rerouteFunction(HookAddress, PtrToUlong(LoadTweakerHook), VAR_NAME(LoadTweakerHook));

            tweakerInstance = new Tweaker();

			// Load Override Brake Light Tweak setting
            try
            {
                tweakerInstance->overrideBrakeLightTweak = iniSettings["Tweaker"]["OverrideBrakeLight"].getAs<bool>();
            }
            catch (exception ex) {}

            OutputGP4PPDebugString("Override Brake Light Tweak: " + string(tweakerInstance->overrideBrakeLightTweak ? "Enabled" : "Disabled"));
        }

        // enabled property (default: false)
        bool isEnabled() const
        {
            return enabled;
        }

        // Get the state of a specific tweak from the INI file
        bool getTweakState(const std::string& key) const
        {
            try
            {
                return tweakerIni["SYSTEM_TWEAKS_ENABLE"][key].getAs<bool>();
            }
            catch (...)
            {
                return false;
            }
        }

        // GP4 Tweaker patches GP4's code with calls to its dispatcher: true if one is within [address, address + size)
        static bool isPatchedAt(DWORD address, SIZE_T size)
        {
            const BYTE* site = reinterpret_cast<const BYTE*>(address);
            return std::search(site, site + size, std::begin(DispatcherCall), std::end(DispatcherCall)) != site + size;
        }

        // [Tweaker] OverrideBrakeLight (legacy)
        bool overridesBrakeLight() const
        {
            return overrideBrakeLightTweak;
        }

    private:
        Tweaker()
            : enabled(false), tweakerIni()
        {
        }

        void initEnabled()
        {
            HMODULE dllTweakHandle = GetModuleHandleA("GP4Tweak.dll");
            enabled = (dllTweakHandle != NULL);

            OutputGP4PPDebugString("GP4 Tweaker: " + string(enabled ? "Detected" : "Not Detected"));
            if (enabled)
            {
                char currentPath[MAX_PATH];
                GetModuleFileNameA(dllTweakHandle, currentPath, MAX_PATH);
                size_t pos = string(currentPath).find_last_of("\\/");
                string basePath = string(currentPath).substr(0, pos) + "\\";
                string iniFilePath = basePath + "gp4tweak.ini";

                if (tweakerIni.load(iniFilePath))
                {
                    OutputGP4PPDebugString("GP4 Tweaker INI file loaded from: " + iniFilePath);
                }
            }
        }

        // Disable destructor
        ~Tweaker() = default;

        // Disable copy constructor and assignment operator
        Tweaker(const Tweaker&) = delete;
        Tweaker& operator=(const Tweaker&) = delete;

        // Member variables
        bool enabled = false;
		bool overrideBrakeLightTweak = false;
        IniLib::IniFile tweakerIni;

        // Static instance pointer
        static Tweaker* tweakerInstance;

        static constexpr BYTE DispatcherCall[] = { 0xff, 0x15, 0x98, 0x97, 0x82, 0x00 };	// call [0x00829798]

        // Addresses
        static const DWORD LoadTweakerFunc = 0x005372DE;
        static const DWORD HookAddress = 0x0054BB57;
        static const DWORD JumpBackAddress = 0x0054BB5C;
    };
}
