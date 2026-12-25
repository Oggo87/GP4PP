#include "Tweaker.h"
#include "../Patches/RearLight.h"

namespace GP4PP
{
    // Static member initialization
    Tweaker* Tweaker::tweakerInstance = nullptr;

    __declspec (naked) void LoadTweakerHook()
    {
        // Call the Hook method of Tweaker
        __asm call Tweaker::LoadTweakerFunc;

        // Update the enabled state
        Tweaker::getInstance()->initEnabled();

		// GP4++'s rear light (or OverrideBrakeLight) over GP4 Tweaker's rear light tweaks
		RearLight::TweakerOverride();

        // Jump back to original code flow
        __asm jmp Tweaker::JumpBackAddress
    }
}