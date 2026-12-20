/*
 * This header is derived from original work by René 'SDI' Smit - https://www.sdidit.nl/
 *
 * Contributions by Paulo 'Prblanco' Blanco - https://f1virtual.blogspot.com/
 *
 * Modifications have been made by Diego 'Öggo' Noriega.
 */

#pragma once
#include <cstdint>

namespace GP4PP
{

#pragma pack(push,1)

    // offset 0x040 - CarDynamicData::missingParts
    struct CarPartsFlags {
        uint32_t unused : 1;             // bit 0 (1) - unused
        uint32_t nose : 1;               // bit 1 (2) - nose
        uint32_t rightFrontWing : 1;     // bit 2 (4) - right front wing
        uint32_t rightFrontFin : 1;      // bit 3 (8) - right front fin
        uint32_t leftFrontWing : 1;      // bit 4 (0x10) - left front wing
        uint32_t leftFrontFin : 1;       // bit 5 (0x20) - left front fin
        uint32_t frontRightSuspension : 1; // bit 6 (0x40) - front-right suspension
        uint32_t frontRightWheel : 1;    // bit 7 (0x80) - front-right wheel
        uint32_t frontLeftSuspension : 1; // bit 8 (0x100) - front-left suspension
        uint32_t frontLeftWheel : 1;     // bit 9 (0x200) - front-left wheel
        uint32_t rightSidepod : 1;       // bit 10 (0x400) - right sidepod
        uint32_t leftSidepod : 1;        // bit 11 (0x800) - left sidepod
        uint32_t engine : 1;             // bit 12 (0x1000) - engine
        uint32_t rearRightSuspension : 1; // bit 13 (0x2000) - rear-right suspension
        uint32_t rearRightWheel : 1;     // bit 14 (0x4000) - rear-right wheel
        uint32_t rearLeftSuspension : 1; // bit 15 (0x8000) - rear-left suspension
        uint32_t rearLeftWheel : 1;      // bit 16 (0x10000) - rear-left wheel
        uint32_t lowerRearWing : 1;      // bit 17 (0x20000) - lower rear wing
        uint32_t rightRearFin : 1;       // bit 18 (0x40000) - right rear fin
        uint32_t leftRearFin : 1;        // bit 19 (0x80000) - left rear fin
        uint32_t upperRearWing : 1;      // bit 20 (0x100000) - upper rear wing
        uint32_t rightBargeBoard : 1;    // bit 21 (0x200000) - right barge board
        uint32_t leftBargeBoard : 1;     // bit 22 (0x400000) - left barge board
        uint32_t reserved23 : 9;         // bits 23-31
    };

    // offset 0x06F - CarDynamicData::digitalControl
    struct CarDigitalControlFlags {
        uint8_t throttle : 1;                    // bit 0 (0x1)
        uint8_t brake : 1;                       // bit 1 (0x2)
        uint8_t steerLeft : 1;                   // bit 2 (0x4)
        uint8_t steerRight : 1;                  // bit 3 (0x8)
        uint8_t gearChange : 1;                  // bit 4 (0x10)
        uint8_t reserved5 : 2;                   // bit 5 (0x60)
        uint8_t downshift : 1;                   // bit 7 (0x80)
    };

    // offset 0x071 - CarDynamicData::flags_0x071
    struct CarFlags71 {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_0041464c; clear LeaveCarPhysicsMode?, FUN_00413fb0, FUN_00438548; test FUN_004136b1, FUN_0041464c
        uint8_t lapLineCounted : 1;              // bit 1 (0x2) - Lap line counted this lap; cleared on the endOfLap-only re-arm sector
        uint8_t movingBackwards : 1;             // bit 2 (0x4) - H: car moving backwards: FUN_004168fd sets it when g_carVelForward < 0; FUN_00426b30 negates the speed and FUN_00412d5d the heading with it
        uint8_t racingLineLeft : 1;              // bit 3 (0x8) - Side of the racing-line blend lookAheadBlend / +0x1a0 (GetCarRacingLineLateral)
        uint8_t pushBackwards : 1;               // bit 4 (0x10) - M: marshal push direction: SetMarshalPushDirection? sets / clears it (with core record +0x18 pushBackwards?) ...
        uint8_t reserved5 : 1;                   // bit 5 (0x20)
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set FUN_004136b1; clear LeaveCarPhysicsMode?, FUN_004136b1; test IsCarInPitLane?, FUN_004136b1, FUN_00435b61
        uint8_t pitLight : 1;                    // bit 7 (0x80)
    };

    // offset 0x078 - CarDynamicData::drivingAids
    struct CarDrivingAidsFlags {
        uint8_t autoBrakes : 1;                  // bit 0 (0x1)
        uint8_t autoGears : 1;                   // bit 1 (0x2)
        uint8_t autoRightCar : 1;                // bit 2 (0x4)
        uint8_t indestructible : 1;              // bit 3 (0x8)
        uint8_t tractionControl : 1;             // bit 4 (0x10)
        uint8_t steeringHelp : 1;                // bit 5 (0x20)
        uint8_t launchControl : 1;               // bit 6 (0x40)
        uint8_t setupRequested : 1;              // bit 7 (0x80) - Car setup requested (link): toggled by LcdSelectCarSetup, cleared by RequestLeavePits / ClearPlayerCarInputs? / ClearSetupRequests? ...
    };

    // offset 0x07A - CarDynamicData::flags_0x07A
    struct CarFlags7A {
        uint8_t recoveryStep0 : 1;               // bit 0 (0x1) - H: marshal recovery step 0 (UpdateMarshalRecovery? steps bits 0..3 with stateUntilMs_0x0F0); cleared by FUN_00436e51
        uint8_t recoveryStep1 : 1;               // bit 1 (0x2) - H: marshal recovery step 1 (UpdateMarshalRecovery?); tested by FUN_00438548 / FUN_004442c6 / FUN_004442ef
        uint8_t recoveryStep2 : 1;               // bit 2 (0x4) - H: marshal recovery step 2 (UpdateMarshalRecovery?)
        uint8_t recoveryStep3 : 1;               // bit 3 (0x8) - H: marshal recovery step 3 (UpdateMarshalRecovery?); tested by SetPlayerCarSoundFlags?, FUN_00437a74, FUN_004442ef
        uint8_t noDriver : 1;                    // bit 4 (0x10)
        uint8_t stopCar : 1;                     // bit 5 (0x20)
        uint8_t removedFromSession : 1;          // bit 6 (0x40) - H: car taken out of the session after the marshals lifted it: only RemoveRecoveredCar? sets it (0x60 with stopCar) ...
        uint8_t parkedInGarage : 1;              // bit 7 (0x80) - M: only OR writer ParkCarInGarage? (0xa0 with stopCar), FindParkedCar? looks for it ...
    };

    // offset 0x07B - CarDynamicData::flags_0x07B
    struct CarEngineFlags {
        uint8_t reserved0 : 1;                   // bit 0 (0x1)
        uint8_t engineRunning : 1;               // bit 1 (0x2)
        uint8_t reserved2 : 1;                   // bit 2 (0x4)
        uint8_t onPitStop : 1;                   // bit 3 (0x8)
        uint8_t onPitOptionsScreen : 1;          // bit 4 (0x10)
        uint8_t inQualifyingGarage : 1;          // bit 5 (0x20) - Set by FUN_0043283f at pit arrival only in qualifying, cleared by FUN_00432feb when the car leaves (live checked)
        uint8_t onPits : 1;                      // bit 6 (0x40)
        uint8_t beingRecovered : 1;              // bit 7 (0x80) - M: set by UpdateMarshalRecovery?, tested by DriveMarshalPush? / FUN_0041e192 / FUN_0042ecbf, cleared by RemoveRecoveredCar? / FUN_00436e51
    };

    // offset 0x080 - CarDynamicData::flagsDamage1
    struct CarDamageFlags1 {
        uint8_t plankRear : 1;                   // bit 0 (0x1)
        uint8_t plankFront : 1;                  // bit 1 (0x2)
        uint8_t wheelFrontRight : 1;             // bit 2 (0x4)
        uint8_t wheelFrontLeft : 1;              // bit 3 (0x8)
        uint8_t wheelRearRight : 1;              // bit 4 (0x10)
        uint8_t wheelRearLeft : 1;               // bit 5 (0x20)
        uint8_t wingRear : 1;                    // bit 6 (0x40)
        uint8_t wingFront : 1;                   // bit 7 (0x80)
    };

    // offset 0x081 - CarDynamicData::flagsDamage2
    struct CarDamageFlags2 {
        uint8_t reserved : 4;                    // bit 0 (0xF)
        uint8_t blackFlag : 1;                   // bit 4 (0x10)
        uint8_t wingDamage : 1;                  // bit 5 (0x20)
        uint8_t plankRearRed : 1;                // bit 6 (0x40)
        uint8_t plankFrontRed : 1;               // bit 7 (0x80)
    };

    // offset 0x082 - CarDynamicData::flagsLEDs
    struct CarLedsFlags {
        uint8_t displayNow : 1;                  // bit 0 (0x1) - Show request
        uint8_t messageActive : 1;               // bit 1 (0x2) - A message is active
        uint8_t gapMessage : 1;                  // bit 2 (0x4) - Gap message
        uint8_t timeMessage : 1;                 // bit 3 (0x8) - Lap / split time screen (QueueLapTimeLcdMessage alone = lap)
        uint8_t isSplitTime : 1;                 // bit 4 (0x10) - Time is a split, set with timeMessage by QueueSplitTimeLcdMessage (RefreshLcdScreen -> ShowLcdSplitTimeScreen)
        uint8_t warningMessage : 1;              // bit 5 (0x20) - Warning message, code in warning_0x085 (QueueLcdWarningLapLimit / TimesDeleted / LowFuel; LCD slot 0x18 LcdWriteWarning)
        uint8_t failureMessage : 1;              // bit 6 (0x40) - Failure message (FUN_00440e25; LCD slot 0x17 LcdWriteFailure)
        uint8_t logging : 1;                     // bit 7 (0x80) - uncertain - Set with displayNow by FUN_00520505 for the player car (LCD screen 0x1000 = slot 0x16 stub)
    };

    // offset 0x083 - CarDynamicData::flagsRaceFlags
    struct CarRaceFlagsFlags {
        uint8_t reserved0 : 2;                   // bit 0 (0x3)
        uint8_t blackFlag : 1;                   // bit 2 (0x4)
        uint8_t pitLaneLineCross : 1;            // bit 3 (0x8) - Set when a race car crosses the lap line in the pit lane
        uint8_t yellowFlag : 1;                  // bit 4 (0x10)
        uint8_t dashResetPending : 1;            // bit 5 (0x20) - Dash reset pending: set by FUN_00432933 / FUN_00442e1f / FUN_00510eda / 0x444cd7, tested by UpdateDashData, cleared by ResetDashState ...
        uint8_t reserved6 : 2;                   // bit 6 (0xC0)
    };

    // offset 0x084 - CarDynamicData::failureType
    // Car failure index picked by PickCarFailure? (8 FailureRates weights give 0..7, then 5 -> 8 / 6 -> 9 at 50%); only used when flags_0x161.willGetFailure is set (no 'none' value). Names from Prblanco
    enum CarFailureType : uint8_t {
        FAILURE_SUSPENSION = 0,
        FAILURE_LOOSE_WHEEL = 1,
        FAILURE_PUNCTURE = 2,
        FAILURE_ENGINE = 3,
        FAILURE_TRANSMISSION = 4,
        FAILURE_OIL_LEAK = 5,
        FAILURE_THROTTLE = 6,
        FAILURE_ELECTRICS = 7,
        FAILURE_WATER_LEAK = 8,
        FAILURE_BRAKES = 9,
    };

    // offset 0x086 - CarDynamicData::particleFlags
    struct CarFlags86 {
        uint8_t emitTemplate9 : 1;               // bit 0 (0x1) - Particle template 9 (SpawnCarFlag86Particles? 0x55379f; was relatedRearWingDamage)
        uint8_t emitTemplate8 : 1;               // bit 1 (0x2) - Particle template 8
        uint8_t emit553065 : 1;                  // bit 2 (0x4) - Emitter FUN_00553065
        uint8_t emit552e4f : 1;                  // bit 3 (0x8) - Emitter FUN_00552e4f (set by FUN_004190d7)
        uint8_t sparks : 1;                      // bit 4 (0x10) - Template 2 sparks (distance gate)
        uint8_t emit552f7f : 1;                  // bit 5 (0x20) - Emitter FUN_00552f7f
        uint8_t emit552d1e : 1;                  // bit 6 (0x40) - Emitter FUN_00552d1e
        uint8_t downshiftFx : 1;                 // bit 7 (0x80) - Random 50% mark on a downshift (FUN_0041ae14 / CC code); its emitter FUN_00553783 is an empty RET
    };

    // offset 0x087 - CarDynamicData::flags_0x087
    struct CarFlags87 {
        uint8_t reserved0 : 1;                   // bit 0 (0x1)
        uint8_t failDelay8 : 1;                  // bit 1 (0x2) - M: failure type 8 waits a second delay (5000 + RNG12 * 128) in UpdateCarFailure?
        uint8_t failDelay5 : 1;                  // bit 2 (0x4) - M: failure type 5 waits a second delay in UpdateCarFailure?; set by FUN_00440d69, tested by SetFailureTimer?, cleared by FUN_00432933
        uint8_t failArm08 : 1;                   // bit 3 (0x8) - M: set only by FUN_00440d16 (failure setter); tested by FUN_00417c6c; cleared by the pit reset FUN_00432933
        uint8_t failArm10 : 1;                   // bit 4 (0x10) - M: set only by FUN_00440ce9 (failure setter); tested by FUN_00417c6c / FUN_00432933 (-> FUN_00410894), cleared by FUN_00432933
        uint8_t emit553784 : 1;                  // bit 5 (0x20) - Emitter FUN_00553784 (SpawnCarFlag87Particles? 0x553854)
        uint8_t onFire : 1;                      // bit 6 (0x40) - Car on fire: legacy FUN_00510bb2 -> CGP4Car::UpdateFireState?; particle template 5 (0xb instead of 1)
        uint8_t failArm80 : 1;                   // bit 7 (0x80) - M: set only by FUN_00440cc8 (failure setter); cleared by FUN_00432933
    };

    // offset 0x088 - CarDynamicData::lcdRenderFlags_0x088
    // LCD render selection flags (main info line)
    struct CarLCDRenderFlags88 {
        uint8_t showSpeed : 1;                   // bit 0 (0x1)
        uint8_t showPosition : 1;                // bit 1 (0x2)
        uint8_t showNumRunners : 1;              // bit 2 (0x4)
        uint8_t showRaceLaps : 1;                // bit 3 (0x8)
        uint8_t showSplit : 1;                   // bit 4 (0x10)
        uint8_t showPrevBestTime : 1;            // bit 5 (0x20)
        uint8_t showLapsDone : 1;                // bit 6 (0x40)
        uint8_t refreshRequest : 1;              // bit 7 (0x80) - LCD refresh request: set by the message queue tail, cleared by RefreshLcdScreen
    };

    // offset 0x089 - CarDynamicData::lcdRenderFlags_0x089
    // LCD render selection flags (timing / gap info)
    struct CarLCDRenderFlags89 {
        uint8_t showCarNumber : 1;               // bit 0 (0x1)
        uint8_t showLapTimeCurrent : 1;          // bit 1 (0x2)
        uint8_t showLapTimeInverse : 1;          // bit 2 (0x4)
        uint8_t showGap : 1;                     // bit 3 (0x8)
        uint8_t showLapTime : 1;                 // bit 4 (0x10)
        uint8_t showFuelLapsPitMenu : 1;         // bit 5 (0x20)
        uint8_t showTyreSetLapsDone : 1;         // bit 6 (0x40)
        uint8_t showFuelOrEngTemp : 1;           // bit 7 (0x80)
    };

    // offset 0x08A - CarDynamicData::lcdRenderFlags_0x08A
    // LCD render selection flags (warnings / menus)
    struct CarLCDRenderFlags8A {
        uint8_t showWarning : 1;                 // bit 0 (0x1)
        uint8_t showFailure : 1;                 // bit 1 (0x2)
        uint8_t dataLoggerMsg : 1;               // bit 2 (0x4) - M: cleared only by UnusedLcdWriteDataLoggerMessage (dead LCD data-logger message)
        uint8_t showRacePitMenu : 1;             // bit 3 (0x8)
        uint8_t showBestLapTime : 1;             // bit 4 (0x10)
        uint8_t showSplitDiff : 1;               // bit 5 (0x20)
        uint8_t reserved6 : 1;                   // bit 6 (0x40)
        uint8_t showTyreSelMenu : 1;             // bit 7 (0x80)
    };

    // offset 0x08B - CarDynamicData::lcdRenderFlags_0x08B
    // LCD render selection flags (race progress info)
    struct CarLCDRenderFlags8B {
        uint8_t reserved0 : 4;                   // bit 0 (0xF)
        uint8_t showFuelLapsMenu : 1;            // bit 4 (0x10)
        uint8_t showTimeRemaining : 1;           // bit 5 (0x20)
        uint8_t lcdMenuChanged : 1;              // bit 6 (0x40) - M: set by every LCD menu cursor / select handler (MoveLcdMenuCursor, HandleLcdTyreMenu, HandleLcdRacePitMenu)
        uint8_t showLapsToGo : 1;                // bit 7 (0x80)
    };

    // offset 0x08D - CarDynamicData::pitFlags
    struct CarPitFlags {
        uint8_t specialCar : 1;                  // bit 0 (0x1) - uncertain - Behaviour H, unused feature (H): set by InitCarDynamicData only for g_selectedCarEntered? slot value 2 (static, all 1 ...
        uint8_t inPitLane : 1;                   // bit 1 (0x2)
        uint8_t sessionOver : 1;                 // bit 2 (0x4)
        uint8_t aiParked : 1;                    // bit 3 (0x8) - M: set by ParkAllAICars? (players-only sessions) next to ParkCarInGarage?
        uint8_t hadFailure : 1;                  // bit 4 (0x10)
        uint8_t movedInMenu : 1;                 // bit 5 (0x20)
        uint8_t parkPending : 1;                 // bit 6 (0x40) - M: set by FUN_0043260e; FUN_0043247d gives the car 10 s (flags_0x0FF.parkTimerSet?), then CountCarsOnTrack? parks it ...
        uint8_t notInPitBox : 1;                 // bit 7 (0x80)
    };

    struct SpeedStruct {
        uint16_t field_0x0;
        uint16_t shortVal;
    };

    // offset 0x098 - CarDynamicData::speed
    union SpeedUnion {
        uint32_t speedInt;
        SpeedStruct speedShort;
    };

    // offset 0x09C - CarDynamicData::flags_0x09C
    union CarFlags9C {
        uint16_t raw;
        struct {
            uint16_t bit0 : 1;                       // bit 0 (0x1) - L: set FUN_004266dc; test FUN_004155c7, FUN_00415fe2, FUN_004160f2, FUN_00426b30
            uint16_t bit1 : 1;                       // bit 1 (0x2) - L: set FUN_00412a3d, FUN_00435b61; clear FUN_00412a3d, FUN_00435b61; test FUN_0040312c, FUN_0040dc8a, FUN_00412938, FUN_00412a3d ...
            uint16_t reverseSelected : 1;            // bit 2 (0x4) - M: set by FUN_004161fb / FUN_00415ef6 on gear changes towards reverse; SetCarSoundState? sends it as mask 0x20
            uint16_t reserved3 : 1;                  // bit 3 (0x8)
            uint16_t pitLaneLateral : 1;             // bit 4 (0x10) - Use +0x186 instead of segPosX_0x090 in the pit lane
            uint16_t rearmSector : 1;                // bit 5 (0x20) - Set on the re-arm sector
            uint16_t bit6 : 1;                       // bit 6 (0x40) - L: set FUN_00426b30
            uint16_t reserved7 : 1;                  // bit 7 (0x80)
            uint16_t bit8 : 1;                       // bit 8 (0x100) - L: set FUN_0043462a
            uint16_t bit9 : 1;                       // bit 9 (0x200) - L: set FUN_0043462a
            uint16_t reserved10 : 1;                 // bit 10 (0x400)
            uint16_t reserved11 : 1;                 // bit 11 (0x800)
            uint16_t offsetLine : 1;                 // bit 12 (0x1000) - Offset line followed (byte +0x9d bit 0x10)
            uint16_t pitLimiter : 1;                 // bit 13 (0x2000) - Pit limiter active this tick (FUN_004266dc 0x426801; the word is cleared each tick by FUN_00435b61 / FUN_0043e26c)
            uint16_t racingLine : 1;                 // bit 14 (0x4000) - Racing line followed (byte +0x9d bit 0x40)
            uint16_t reserved15 : 1;                 // bit 15 (0x8000)
        };
    };

    // offset 0x0CA - CarDynamicData::flags_0x0CA
    struct CarFlagsCA {
        uint16_t bit0 : 1;                       // bit 0 (0x1) - L: set FUN_0042aa47; clear FUN_0042aa47, FUN_00431702; test FUN_004136b1, FUN_00428fd3
        uint16_t bit1 : 1;                       // bit 1 (0x2) - L: set FUN_0041e500, FUN_0042bb41, FUN_00431702, FUN_00432f18, FUN_00432feb; test FUN_00414f29, FUN_004257c9
        uint16_t bit2 : 1;                       // bit 2 (0x4) - L: set FUN_00428fd3, FUN_0042aa47, FUN_00435b61; test FUN_004136b1, FUN_0041a1a0, FUN_0042882e, FUN_00435b61
        uint16_t bit3 : 1;                       // bit 3 (0x8) - L: set FUN_0042f16d; test FUN_00426b30
        uint16_t bit4 : 1;                       // bit 4 (0x10) - L: set FUN_0042c1f4, FUN_0042faa9
        uint16_t bit5 : 1;                       // bit 5 (0x20) - L: set FUN_0042ecbf; test FUN_00426b30
        uint16_t bit6 : 1;                       // bit 6 (0x40) - L: set FUN_0042e06a, FUN_0042e191; test FUN_00430ddd
        uint16_t bit7 : 1;                       // bit 7 (0x80) - L: set FUN_0042bdec; test FUN_004257c9
        uint16_t bit8 : 1;                       // bit 8 (0x100) - L: set FUN_0042ff39; test FUN_004257c9
        uint16_t bit9 : 1;                       // bit 9 (0x200) - L: set FUN_0042bb41, FUN_00430339, FUN_00430449, FUN_00430ddd, FUN_00432e0e +1 more; test FUN_00414f29, FUN_004257c9
        uint16_t bit10 : 1;                      // bit 10 (0x400) - L: test FUN_0042ff39, FUN_0043052f, FUN_004307a9
        uint16_t bit11 : 1;                      // bit 11 (0x800) - L: set FUN_0042f05a; test FUN_004257c9, UpdateStrandedCar?, FUN_00435a4e
        uint16_t bit12 : 1;                      // bit 12 (0x1000) - L: set FUN_00412a3d, FUN_0042aa47; clear FUN_00412a3d; test FUN_00412a3d, FUN_00412af5, FUN_004136b1, FUN_00428fd3
        uint16_t reserved13 : 1;                 // bit 13 (0x2000)
        uint16_t bit14 : 1;                      // bit 14 (0x4000) - L: set FUN_0042c1f4, FUN_0042faa9
        uint16_t bit15 : 1;                      // bit 15 (0x8000) - L: set FUN_0042aa47, FUN_0042c1f4, FUN_0042d41d, FUN_0042faa9, FUN_00431702 +1 more; test FUN_00428fd3, FUN_0042aa47
    };

    // offset 0x0CC - CarDynamicData::flags_0x0CC
    struct CarFlagsCC {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_00431702; clear FUN_00431702; test FUN_00431702
        uint8_t bit1 : 1;                        // bit 1 (0x2) - L: set FUN_00431881; clear FUN_00431702; test FUN_00430ddd
        uint8_t tippedOver : 1;                  // bit 2 (0x4) - H: car tipped over: FUN_0041d645 sets it (with flags_0x0CD.tippedOverEvent?) when |g_carPitch| >= [0x608068] or |g_carRoll| >= [0x60806c] ...
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_0042ecbf; clear FUN_0042ecbf; test FUN_00426b30, FUN_0042a533, FUN_0042a792, FUN_0042ecbf
        uint8_t outOfRace : 1;                   // bit 4 (0x10) - M: car out of the running race: set at the chequered flag (CheckCarFinishedRace, FUN_0040e949 / FUN_0040e97d), by ParkCarInGarage? ...
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: clear FUN_00430ddd
        uint8_t stranded : 1;                    // bit 6 (0x40) - Stranded car: FUN_004349dc 0x434bf0 after 20 s stopped on track (10 s undrivable; 5 / 2 s quick laps), marshals via FUN_00441af6 ...
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_00438548; clear LeaveCarPhysicsMode?, FUN_00436e51, FUN_00438548; test FUN_00414146, UpdateMarshalRecovery?
    };

    // offset 0x0CD - CarDynamicData::flags_0x0CD
    struct CarFlagsCD {
        uint8_t waitingTeamMateStop : 1;         // bit 0 (0x1) - Waiting for the team-mate pit stop (code 9 sent by HandlePlayerPitRequestKey; cleared with code 10 by CheckTeamMatePitWaitOver)
        uint8_t troubleMsgSent : 1;              // bit 1 (0x2) - Trouble message sent (UpdateCarTroubleMessages codes 2 / 0x12)
        uint8_t forceFailure : 1;                // bit 2 (0x4) - M: set by FUN_00440df7; UpdateCarFailure? starts the failure when it is set; cleared by FUN_00432933
        uint8_t tippedOverEvent : 1;             // bit 3 (0x8) - M: set by FUN_0041d645 together with flags_0x0CC.tippedOver
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set FUN_00434930; clear FUN_00434930; test FUN_00421ca5
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: set FUN_00434930; clear FUN_0042283b, FUN_00434930; test FUN_00434930
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set FUN_00434930; clear FUN_0042283b; test FUN_00421ca5, FUN_00434930
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_0041b0ed; clear FUN_0041b0ed; test FUN_0041b0ed, FUN_0041b3d9
    };

    // offset 0x0CE - CarDynamicData::flags_0x0CE
    // Engine / pit-related trouble flags
    struct CarFlagsCE {
        uint8_t outOfFuel : 1;                   // bit 0 (0x1)
        uint8_t suspensionTransm : 1;            // bit 1 (0x2)
        uint8_t bit2 : 1;                        // bit 2 (0x4) - L: set FUN_00405f77, FUN_00429dca, MarkCarBrokenDown?, FUN_00434e1e; clear FUN_00429dca, FUN_0043464e; test FUN_004155c7, FUN_004266dc ...
        uint8_t waterOilEngine : 1;              // bit 3 (0x8)
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set RemoveRecoveredCar?, ParkCarInGarage?, EnterCarPhysicsMode?, SetPlayerCarHumanControl?, SetSecondPlayerCarHumanControl? +2 more ...
        uint8_t pitCrewReady : 1;                // bit 5 (0x20)
        uint8_t wallCollision : 1;               // bit 6 (0x40)
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set LoadCarDynamicDataArray; clear FUN_00435b61; test FUN_004257c9, FUN_0042a9cf, FUN_0042c1f4, FUN_0042e97e, FUN_0042eee3 +4 more
    };

    // offset 0x0CF - CarDynamicData::ctrlFlags
    struct CarCtrlFlags {
        uint8_t reserved0 : 1;                   // bit 0 (0x1)
        uint8_t reserved1 : 1;                   // bit 1 (0x2)
        uint8_t ffOption1 : 1;                   // bit 2 (0x4) - M: force-feedback option, ffFlags bit 1 (ApplyControlSettingsToCar?); tested by FUN_00410cef
        uint8_t forceFeedback : 1;               // bit 3 (0x8)
        uint8_t advancedSetup : 1;               // bit 4 (0x10)
        uint8_t separateShift : 1;               // bit 5 (0x20)
        uint8_t sevenGears : 1;                  // bit 6 (0x40)
        uint8_t reserved7 : 1;                   // bit 7 (0x80)
    };

    // offset 0x0E4 - CarDynamicData::pitSeq
    // Pit stop state machine
    enum CarPitSequence : uint8_t {
        PITSEQ_ON_TRACK = 0,
        PITSEQ_CROSSED_PIT_SF = 1,
        PITSEQ_ON_JACKS = 2,
        PITSEQ_PIT_MENU = 3,
        PITSEQ_WANT_LEAVE_PIT = 4,
        PITSEQ_OFF_JACKS = 5,
        PITSEQ_JACKS_AWAY = 6,
        PITSEQ_LOLLIPOP_AWAY = 7,
        PITSEQ_DRIVING_TO_EXIT = 8,
    };

    // offset 0x0E5 - CarDynamicData::flags_0x0E5
    // Steering / CC / trouble indicators
    struct CarFlagsE5 {
        uint8_t fullPhysics : 1;                 // bit 0 (0x1) - Full-physics driving: always set on the player car; AI cars get it at contact / spin (FUN_0040f6d0), lose it in FUN_0040f794 ...
        uint8_t shiftDone : 1;                   // bit 1 (0x2) - H: gear shift done: set by FUN_004161fb after writing currentGear_0x072, FUN_0041aea9 / FUN_0041ac8b wait for it, FUN_00416487 clears it
        uint8_t CC : 1;                          // bit 2 (0x4)
        uint8_t reserved3 : 1;                   // bit 3 (0x8)
        uint8_t trouble10 : 1;                   // bit 4 (0x10) - uncertain - Byte bit 0x10, meaning open (FUN_004155c7 / FUN_004161fb)
        uint8_t frontSliding : 1;                // bit 5 (0x20) - Front tyres sliding (FUN_004171b6 / FUN_004171f9 from TyreData +0x2e bit 0x80)
        uint8_t rearSliding : 1;                 // bit 6 (0x40) - Rear tyres sliding
        uint8_t anySliding : 1;                  // bit 7 (0x80) - Any tyre sliding (auto gearbox FUN_0041aea9, traction control throttle ramp FUN_00415f79)
    };

    // offset 0x0E6 - CarDynamicData::analogControl
    // Analog input modes and device availability
    struct CarAnalogControlFlags {
        uint8_t clutchMode : 1;                  // bit 0 (0x1)
        uint8_t brakeMode : 1;                   // bit 1 (0x2)
        uint8_t accelMode : 1;                   // bit 2 (0x4)
        uint8_t steerMode : 1;                   // bit 3 (0x8)
        uint8_t clutchDevice : 1;                // bit 4 (0x10)
        uint8_t brakeDevice : 1;                 // bit 5 (0x20)
        uint8_t throttleDevice : 1;              // bit 6 (0x40)
        uint8_t steerDevice : 1;                 // bit 7 (0x80)
    };

    // offset 0x0E7 - CarDynamicData::flags_0x0E7
    struct CarFlagsE7 {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_00438548; clear LeaveCarPhysicsMode?, FUN_00436e51, FUN_00438548; test FUN_0041464c
        uint8_t strandedTimerOn : 1;             // bit 1 (0x2) - H: UpdateStrandedCar? stranded timer running (flags_0x0CC.stranded when it passes)
        uint8_t bit2 : 1;                        // bit 2 (0x4) - L: set FUN_00438548; clear FUN_00438548; test FUN_00413fb0
        uint8_t reserved3 : 1;                   // bit 3 (0x8)
        uint8_t reserved4 : 1;                   // bit 4 (0x10)
        uint8_t reserved5 : 1;                   // bit 5 (0x20)
        uint8_t reserved6 : 1;                   // bit 6 (0x40)
        uint8_t reserved7 : 1;                   // bit 7 (0x80)
    };

    // offset 0x0FE - CarDynamicData::flags_0x0FE
    struct CarFlagsFE {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_00434700; clear FUN_00434700; test FUN_00434700
        uint8_t reserved1 : 1;                   // bit 1 (0x2)
        uint8_t pitLight : 1;                    // bit 2 (0x4)
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_0042784b, FUN_0042785a, FUN_00431702; clear FUN_00428fd3; test FUN_00428fd3, FUN_00435b61
        uint8_t lineKind3 : 1;                   // bit 4 (0x10) - Picks line kind 3 (GetCarLineKind)
        uint8_t engineOn : 1;                    // bit 5 (0x20) - M: cleared by InitCarDynamicData / LaunchCarFromGarage? / StopCarEngine?, set at placement (PlaceCarBeforeLine?, InitOtherSessionPlayers? ...
        uint8_t lineKind2 : 1;                   // bit 6 (0x40) - Picks line kind 2 (GetCarLineKind)
        uint8_t followedLineLeft : 1;            // bit 7 (0x80) - Side of the followed-line blend +0x1a4 (left)
    };

    // offset 0x0FF - CarDynamicData::flags_0x0FF
    struct CarFlagsFF {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_004168fd; clear FUN_0043283f; test FUN_004168fd, UpdateStrandedCar?
        uint8_t steerOffsetNeg : 1;              // bit 1 (0x2) - M: sign of steerOffset_0x248 (FUN_00428bea); FUN_00428efb copies it to flags_0x0FE bit 0x80; cleared by FUN_0043d194
        uint8_t bit2 : 1;                        // bit 2 (0x4) - L: set FUN_004161fb; clear FUN_004161fb, FUN_00416487; test FUN_0041b950
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_004142bb; clear LeaveCarPhysicsMode?, FUN_00414146; test FUN_004136b1, FUN_0041464c, FUN_004147d6, FUN_004168fd
        uint8_t slipstreaming : 1;               // bit 4 (0x10) - M: set / cleared by FUN_004314be (slipstream to the car ahead, slipstreamDrag_0x0E0); tested by FUN_004136b1
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: set FUN_00429dca; clear FUN_00405f77, FUN_00429dca, FUN_0043464e, MarkCarBrokenDown?, FUN_00434e1e; test FUN_00429dca
        uint8_t parkTimerSet : 1;                // bit 6 (0x40) - M: set by FUN_0043247d with the 10 s deadline for a parkPending? car; CountCarsOnTrack? parks the car when it has passed
        uint8_t reserved7 : 1;                   // bit 7 (0x80)
    };

    // offset 0x122 - CarDynamicData::flags_0x122
    struct CarFlags122 {
        uint8_t reserved0 : 1;                   // bit 0 (0x1)
        uint8_t blueFlag : 1;                    // bit 1 (0x2)
        uint8_t blueStage04 : 1;                 // bit 2 (0x4) - Blue-flag stage bit 0x04
        uint8_t blueStage08 : 1;                 // bit 3 (0x8) - Blue-flag stage bit 0x08
        uint8_t blueStage10 : 1;                 // bit 4 (0x10) - Blue-flag stage bit 0x10
        uint8_t blueStage20 : 1;                 // bit 5 (0x20) - Blue-flag stage bit 0x20
        uint8_t reserved6 : 1;                   // bit 6 (0x40)
        uint8_t lineKindPick : 1;                // bit 7 (0x80) - Picks a line kind 4..7 (GetCarLineKind)
    };

    // offset 0x134 - CarDynamicData::flags_0x134
    struct CarFlags134 {
        uint8_t reserved0 : 1;                   // bit 0 (0x1)
        uint8_t reserved1 : 1;                   // bit 1 (0x2)
        uint8_t reserved2 : 1;                   // bit 2 (0x4)
        uint8_t reserved3 : 1;                   // bit 3 (0x8)
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set FUN_00436eee; clear FUN_0042fb30; test FUN_0042fb30, FUN_00436eee
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: set FUN_00436eee; clear UpdateCarPairs?
        uint8_t neighbour130Set : 1;             // bit 6 (0x40) - H: pCar_0x130 / neighbourGap130_0x13A entry valid (UpdateCarNeighbours?), cleared by UpdateCarPairs?
        uint8_t neighbour12CSet : 1;             // bit 7 (0x80) - H: pCar_0x12C / neighbourGap12C_0x138 entry valid (UpdateCarNeighbours?), cleared by UpdateCarPairs?
    };

    // offset 0x135 - CarDynamicData::flags_0x135
    struct CarFlags135 {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_0043569a; clear FUN_00429fcd; test FUN_00429fcd
        uint8_t bit1 : 1;                        // bit 1 (0x2) - L: set FUN_0042c1f4; clear FUN_00430ddd; test FUN_004266dc, FUN_0042c1f4
        uint8_t bit2 : 1;                        // bit 2 (0x4) - L: set FUN_00429dca, FUN_0042ba87, FUN_0042bae4, FUN_0042c1f4, FUN_0042f9f8 +1 more; clear FUN_00429dca; test FUN_00429dca
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_00429dca, FUN_0042c1f4; clear FUN_0043052f, FUN_004307a9, FUN_00430ddd; test FUN_00429dca
        uint8_t sideLeft : 1;                    // bit 4 (0x10) - M: curvature side for FUN_00425cb3 (left curvature when set, else right); set / cleared by FUN_00429dca / FUN_0042c1f4
        uint8_t sideBlend : 1;                   // bit 5 (0x20) - M: FUN_00425cb3 lerps the corner curvature by sideCurvatureBlend?_0x140 when set; FUN_00429dca / FUN_0042c1f4
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set FUN_0042f9f8, FUN_004307a9; clear FUN_00429dca, FUN_0042f6ee; test FUN_00429dca, FUN_0042eee3
        uint8_t reserved7 : 1;                   // bit 7 (0x80)
    };

    // offset 0x137 - CarDynamicData::flags_0x137
    struct CarFlags137 {
        uint8_t reserved0 : 1;                   // bit 0 (0x1)
        uint8_t reserved1 : 1;                   // bit 1 (0x2)
        uint8_t reserved2 : 1;                   // bit 2 (0x4)
        uint8_t reserved3 : 1;                   // bit 3 (0x8)
        uint8_t reserved4 : 1;                   // bit 4 (0x10)
        uint8_t reserved5 : 1;                   // bit 5 (0x20)
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set FUN_0042c1f4; test FUN_0042c1f4, FUN_0042e97e
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_0042c1f4
    };

    // offset 0x161 - CarDynamicData::flags_0x161
    struct CarFlags161 {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: test FUN_004155c7
        uint8_t brokenDown : 1;                  // bit 1 (0x2) - Broken down: MarkCarBrokenDown? 0x434d11 / ClearCarBrokenDown? 0x434d4c / IsCarBrokenDown? 0x408134
        uint8_t willGetFailure : 1;              // bit 2 (0x4)
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_0042f47f; clear FUN_0042f47f; test FUN_00428bea, FUN_0042f47f
        uint8_t split2Checked : 1;               // bit 4 (0x10)
        uint8_t split1Checked : 1;               // bit 5 (0x20)
        uint8_t outOfFuel : 1;                   // bit 6 (0x40)
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_0042f47f; clear FUN_0042f47f, FUN_00430aef; test FUN_00428bea, FUN_0042e6a5, FUN_0042f47f
    };

    // offset 0x162 - CarDynamicData::flags_0x162
    struct CarFlags162 {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set InitCarDynamicData, FUN_0041e500, FUN_004327cd; clear FUN_0041e500, FUN_00432a8b, FUN_00443565, FUN_004435a5, FUN_00443648 ...
        uint8_t physicsEntered : 1;              // bit 1 (0x2) - M: set by EnterCarPhysicsMode?, cleared the next step by FUN_00418138; FUN_0041e192 / FUN_0042283b
        uint8_t reserved2 : 1;                   // bit 2 (0x4)
        uint8_t pitLookAhead : 1;                // bit 3 (0x8) - Pit look-ahead (FUN_00412d5d, with pitFlags_0x08D.inPitLane)
        uint8_t timesDq : 1;                     // bit 4 (0x10)
        uint8_t sessionLapsDone : 1;             // bit 5 (0x20) - Session laps done (CheckCarSessionLapLimit)
        uint8_t onOutLap : 1;                    // bit 6 (0x40) - On the out lap: set by FUN_004097fd / FUN_004098fd, cleared by FUN_0040eb6b / CheckCarSessionLapLimit, tested by IsCarOnOutLap
        uint8_t brokenDown162 : 1;               // bit 7 (0x80) - H: broken-down mark set by MarkCarBrokenDown?, cleared by ClearCarBrokenDown? (with flags_0x161.brokenDown); tested by FUN_00426b30
    };

    // offset 0x163 - CarDynamicData::flags_0x163
    struct CarFlags163 {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_00426b30; clear FUN_00426b30; test FUN_00428bea
        uint8_t bit1 : 1;                        // bit 1 (0x2) - L: set FUN_00428bea; clear FUN_00428bea; test FUN_00428a53
        uint8_t reserved2 : 1;                   // bit 2 (0x4)
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_00414886, FUN_00434d6b; clear FUN_00414886; test FUN_004136b1, FUN_00434d6b
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set FUN_00438548; clear MarkCarBrokenDown?; test FUN_00414886
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: set FUN_00434d98, FUN_00434e1e; clear FUN_00434d98, FUN_00434e1e; test GetCarLineKind, FUN_00425bed
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set FUN_00412a3d, FUN_00434d98, FUN_00434e1e; clear FUN_00412a3d, FUN_00412d5d, FUN_00434d98; test GetCarLineKind, FUN_00412a3d ...
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_00412a3d, MarkCarBrokenDown?, FUN_00434e1e; clear FUN_00412a3d, ClearCarBrokenDown?, FUN_00434d98; test GetCarLineKind ...
    };

    // offset 0x179 - CarDynamicData::flags_0x179
    struct CarFlags179 {
        uint8_t ccPacePicked : 1;                // bit 0 (0x1) - M: CC pace factor already picked (FUN_0042595c); cleared on a miss and by FUN_00413dd5 / FUN_0043552d
        uint8_t launchActive : 1;                // bit 1 (0x2) - H: launch control active (FUN_0041be61, with [0x62fb4a] = 0xff)
        uint8_t bit2 : 1;                        // bit 2 (0x4) - L: set FUN_0042c1f4; clear FUN_00430ddd; test FUN_00425cb3, FUN_004266dc, FUN_0042c1f4
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_004289d0; clear FUN_004289d0
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set FUN_0043569a; clear FUN_0043569a; test FUN_00428a53, FUN_0043552d
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: set FUN_0043569a; clear FUN_0043569a
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set FUN_0043569a; clear FUN_0043569a; test GetCarLineKind, FUN_00429dca, FUN_0042f8bf, FUN_00434d98, FUN_0043569a
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_004289d0; clear FUN_004289d0; test FUN_004289d0, FUN_0042c1f4, FUN_0042cd1e, FUN_0042d7de, FUN_0042da35 +3 more
    };

    // offset 0x1CE - CarDynamicData::flags_0x1CE
    struct CarFlags1CE {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_00435b61, FUN_0043624f; clear FUN_00435b61, FUN_0043624f; test IsCarInPitLane?, FUN_004133e8, CheckBlackFlag?, FUN_0041804b ...
        uint8_t bit1 : 1;                        // bit 1 (0x2) - L: set UpdateMarshalRecovery?; test UpdateMarshalRecovery?, FUN_00438548
        uint8_t bit2 : 1;                        // bit 2 (0x4) - L: set FUN_00432feb; clear FUN_004320f2, FUN_00432feb; test FUN_004320f2
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_0041b950; clear FUN_0041b950; test FUN_0041b950
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set FUN_00435b61; test FUN_0042a9cf, FUN_00435b61
        uint8_t restartMidLine : 1;              // bit 5 (0x20) - M: restart the look-ahead from (racing + followed) / 2 (FUN_004136b1 / FUN_00428fd3 set; UpdateCarLookAheadLine)
        uint8_t snapToFollowed : 1;              // bit 6 (0x40) - M: snap the look-ahead to the followed line (FUN_004094e3, FUN_00431702 set; UpdateCarLookAheadLine)
        uint8_t lookAheadLeft : 1;               // bit 7 (0x80) - M: side of lookAheadBlend_0x290 (UpdateCarLookAheadLine, GetCarLookAheadLineLateral)
    };

    // offset 0x203 - CarDynamicData::flags_0x203
    struct CarFlags203 {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_00431456; clear FUN_00431456; test FUN_004266dc, FUN_0042a354, FUN_0042da35, FUN_0042e06a, FUN_0042ecbf +4 more
        uint8_t bit1 : 1;                        // bit 1 (0x2) - L: set FUN_00413f28, FUN_00413fb0, FUN_004142bb, FUN_0041464c; clear EnterCarPhysicsMode?, LeaveCarPhysicsMode?, FUN_00413f28 ...
        uint8_t bit2 : 1;                        // bit 2 (0x4) - L: clear FUN_00413d01; test FUN_004378fc, FUN_00438bc1
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_0042a354; clear FUN_0042f6ee, FUN_00430339; test FUN_0042a354, FUN_0042b8bb, FUN_00430339
        uint8_t relToDamage : 1;                 // bit 4 (0x10)
        uint8_t ccPaceFlag : 1;                  // bit 5 (0x20) - M: set with the CC pace factor pick (FUN_0042595c); FUN_004160f2 skips FUN_00415fe2 for CC cars when it and flags_0x179 bit 0x02 are set ...
        uint8_t physicsEntered2 : 1;             // bit 6 (0x40) - M: set by EnterCarPhysicsMode? / FUN_0042283b, cleared by FUN_00418138 / FUN_004198c7
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_0044351d; clear FUN_00426b30; test FUN_00426b30, FUN_00444284
    };

    // offset 0x21C - CarDynamicData::flags_0x21C
    struct CarFlags21C {
        uint16_t bit0 : 1;                       // bit 0 (0x1) - L: set FUN_0042f450; clear FUN_0042f450; test FUN_0042f450
        uint16_t bit1 : 1;                       // bit 1 (0x2) - L: clear FUN_004435a5, FUN_00443648; test FUN_0041b600
        uint16_t bit2 : 1;                       // bit 2 (0x4) - L: set FUN_00443648; clear FUN_00443742; test FUN_00443742
        uint16_t bit3 : 1;                       // bit 3 (0x8) - L: set FUN_0041e500; clear FUN_0041e500
        uint16_t bit4 : 1;                       // bit 4 (0x10) - L: set QueueDebrisWarnings?; clear QueueDebrisWarnings?; test QueueDebrisWarnings?
        uint16_t bit5 : 1;                       // bit 5 (0x20) - L: set FUN_0041e49e; clear FUN_0041e500; test FUN_0041b600, FUN_0041b950, FUN_0041e500, FUN_00443565, FUN_004435a5 +1 more
        uint16_t bit6 : 1;                       // bit 6 (0x40) - L: set FUN_00420bf9; clear FUN_00435b61; test FUN_00435b61
        uint16_t bit7 : 1;                       // bit 7 (0x80) - L: set FUN_004198c7, FUN_00435b61; clear FUN_00435b61; test FUN_00420a21
        uint16_t reserved8 : 1;                  // bit 8 (0x100)
        uint16_t reserved9 : 1;                  // bit 9 (0x200)
        uint16_t altPosValid : 1;                // bit 10 (0x400) - M: alternative track position (field_0x148 / field_0x14C) valid: set / cleared by FUN_00409467, FUN_004094e3, FUN_00435b61 ...
        uint16_t bit11 : 1;                      // bit 11 (0x800) - L: set FUN_0042c1f4, FUN_0042cd1e; clear FUN_0042a354; test FUN_0042e5bf
        uint16_t bit12 : 1;                      // bit 12 (0x1000) - L: set FUN_0042c1f4, FUN_0042cd1e; clear FUN_0042c1f4, FUN_0042cd1e; test FUN_0042e5bf
        uint16_t bit13 : 1;                      // bit 13 (0x2000) - L: set FUN_0042283b; clear FUN_0041f489; test FUN_0041f489
        uint16_t wrongWayLap : 1;                // bit 14 (0x4000) - Crossed the lap line the wrong way (IsCarGoingForward CF clear); UpdateCarTimingLines ignores all timing lines while set
        uint16_t neutralToReverse : 1;           // bit 15 (0x8000) - Allows neutral -> reverse for the player (FUN_004161fb)
    };

    // offset 0x230 - CarDynamicData::flags_0x230
    struct CarFlags230 {
        uint8_t rainLightOn : 1;                 // bit 0 (0x1) - uncertain - Rain light: set by UpdateCarRainLight? (car and teammate) when the car +0x240 low byte >= 0x30; never cleared ...
        uint8_t bit1 : 1;                        // bit 1 (0x2) - L: set FUN_004142bb, FUN_0041464c; clear FUN_004142bb; test FUN_004142bb
        uint8_t compoundChangePending : 1;       // bit 2 (0x4) - Compound change pending: set by CheckCarCompoundChangeStop (leaves it until the stop) and FUN_0043c4f3 (in the pit box) ...
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_0042fd08; clear FUN_0042fd08; test FUN_004160f2, FUN_00426b30, FUN_0042fd08
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set FUN_00431702, FUN_00431881; clear FUN_00431702; test FUN_00413666, FUN_0042785a, FUN_00428fd3, FUN_00435b61
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: clear FUN_00427a53, FUN_00427b5e
        uint8_t ccPaceBoost : 1;                 // bit 6 (0x40) - M: may be set with the CC pace factor pick (FUN_0042595c); cleared there on a miss and by FUN_00413dd5 ...
        uint8_t pitStopServed : 1;               // bit 7 (0x80) - H-: pit stop served for the current request. Set only by FUN_00432feb at PITSEQ_ON_JACKS -> PITSEQ_PIT_MENU ...
    };

    // offset 0x231 - CarDynamicData::flags_0x231
    struct CarFlags231 {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_00417df0; clear CheckBlackFlag?; test CheckBlackFlag?
        uint8_t bit1 : 1;                        // bit 1 (0x2) - L: set FUN_00415d1c; clear FUN_00415d1c; test FUN_00415d1c
        uint8_t compoundChanged : 1;             // bit 2 (0x4) - Set by FitNextTyreSet after a compound change
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_0043190d; clear FUN_0043190d; test FUN_0043190d, UpdateStrandedCar?
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set FUN_0043190d; clear FUN_0043190d; test FUN_0043190d
        uint8_t pitLightOff : 1;                 // bit 5 (0x20)
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set FUN_0042ecbf; clear FUN_0042ecbf, FUN_0042f121; test FUN_00413ea0, FUN_0042ecbf, FUN_0042f121, FUN_0043488b, UpdateStrandedCar?
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_0042f121; clear FUN_0042ecbf, FUN_0042f121; test FUN_0042ecbf
    };

    // offset 0x232 - CarDynamicData::flags_0x232
    struct CarFlags232 {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set SetCarDriver?, FUN_00434667; clear FUN_00434667; test FUN_004133e8, FUN_00433709, FUN_00434667, IsCarDoneForSessionEnd?
        uint8_t bit1 : 1;                        // bit 1 (0x2) - L: set FUN_0041e500, FUN_00432e0e, FUN_00432f18, FUN_00432feb; clear FUN_0041e49e, FUN_00435b61; test FUN_00414f29
        uint8_t bit2 : 1;                        // bit 2 (0x4) - L: set FUN_004143b9; clear FUN_004143b9; test FUN_004143b9
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_0041464c; clear FUN_004143b9; test FUN_004143b9
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set FUN_00415d1c; clear FUN_00415b00; test FUN_00415b00
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: set FUN_00415d1c; clear FUN_00415b00; test FUN_00415b00
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set FUN_00415d1c; clear FUN_00415cac; test FUN_00415bde
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_00415d1c; test FUN_00415d1c
    };

    // offset 0x25F - CarDynamicData::flags_0x25F
    struct CarFlags25F {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_00432feb; clear FUN_004320f2, FUN_00432feb; test FUN_004320f2, FUN_00432feb, UpdateStrandedCar?, FUN_00436f5f ...
        uint8_t bit1 : 1;                        // bit 1 (0x2) - L: set FUN_00432feb; clear FUN_004320f2, FUN_00432feb; test FUN_004136b1, FUN_00413dd5, FUN_004149f4, FUN_00419eeb, FUN_00425eca +6 more
        uint8_t bit2 : 1;                        // bit 2 (0x4) - L: set BuildLegacyPitMasks?; clear BuildLegacyPitMasks?, ApplyCarPartLossDamage?; test BuildLegacyPitMasks?
        uint8_t jackingDown : 1;                 // bit 3 (0x8) - M: set by MarkJackingDownCars?; IsCarInPitMenu needs it clear; cleared by FUN_00432feb
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set SetCarDriver?; clear FUN_00432feb; test FUN_00432feb
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: set FUN_00432feb; clear PostPitArrival?, FUN_00432feb; test FUN_00432feb
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set FUN_00418138; clear RemoveRecoveredCar?, FUN_00436e51; test FUN_00418138, FUN_0043783c
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_00418138; clear RemoveRecoveredCar?, FUN_00418138, UpdateStrandedCar?, FUN_00436e51; test FUN_00413dd5, FUN_00418138 ...
    };

    // offset 0x26B - CarDynamicData::flags_0x26B
    struct CarFlags26B {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_00432feb; clear FUN_004320f2; test FUN_004320f2, FUN_00432feb
        uint8_t bit1 : 1;                        // bit 1 (0x2) - L: set FUN_00432feb; clear FUN_004320f2, FUN_00432feb; test FUN_00419333, FUN_00432feb, FUN_00433709
        uint8_t bit2 : 1;                        // bit 2 (0x4) - L: set FUN_0043227e; clear FUN_00435b61; test FUN_004298e4
        uint8_t marshalWinch : 1;                // bit 3 (0x8) - M: marshal winch flag (UpdateMarshalRecovery? SetCoreCarRecordByte? +0x19); set by SetCarDriver? ...
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set FUN_004320f2; clear FUN_004320f2; test FUN_0043227e
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: set FUN_004320f2; clear FUN_004320f2; test FUN_0043227e
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set FUN_004320f2; clear FUN_004320f2
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_004320f2; clear FUN_004320f2; test GetCarPitStopTime, FUN_00415fe2, FUN_00419333, FUN_00426261, FUN_004266dc +11 more
    };

    // offset 0x273 - CarDynamicData::flags_0x273
    struct CarFlags273 {
        uint8_t bit0 : 1;                        // bit 0 (0x1) - L: set FUN_0042fe2f; test BuildLegacyPitMasks?
        uint8_t bit1 : 1;                        // bit 1 (0x2) - L: set FUN_0041e49e; test FUN_00414f29, FUN_00417066
        uint8_t bit2 : 1;                        // bit 2 (0x4) - L: set FUN_0042aa47
        uint8_t bit3 : 1;                        // bit 3 (0x8) - L: set FUN_0042aa47
        uint8_t bit4 : 1;                        // bit 4 (0x10) - L: set FUN_0042d41d
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: set FUN_0042aa47
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set FUN_0042c1f4, FUN_0042faa9; test FUN_0042fb30
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set FUN_0042aa47, FUN_0042c1f4, FUN_0042d41d, FUN_0042faa9; test FUN_00428fd3
    };

    // offset 0x414 - CarDynamicData::flags_0x414
    struct CarFlags414 {
        uint8_t reserved0 : 1;                   // bit 0 (0x1)
        uint8_t reserved1 : 1;                   // bit 1 (0x2)
        uint8_t reserved2 : 1;                   // bit 2 (0x4)
        uint8_t reserved3 : 1;                   // bit 3 (0x8)
        uint8_t reserved4 : 1;                   // bit 4 (0x10)
        uint8_t bit5 : 1;                        // bit 5 (0x20) - L: set MarkNetworkCars; clear MarkNetworkCars, HandLeftPlayerCarToAI?
        uint8_t bit6 : 1;                        // bit 6 (0x40) - L: set MarkNetworkCars; clear MarkNetworkCars, HandLeftPlayerCarToAI?; test RunRaceTick?
        uint8_t bit7 : 1;                        // bit 7 (0x80) - L: set MarkNetworkCars; clear MarkNetworkCars, HandLeftPlayerCarToAI?; test RunRaceTick?
    };

    typedef uint32_t WheelsD[4];  // 16 bytes
    typedef uint8_t  WheelsB[4];  // 4 bytes

    // offset 0x12 - TrackSector::flags_0x012
    struct SegFlags12 {
        uint8_t endOfLap : 1; // bit 0 (1) - end of lap
        uint8_t waveFinishFlag : 1; // bit 1 (2) - wave finish flag
        uint8_t reserved5 : 6;
    };

    // offset 0x48 - TrackSector::pitFlags
    struct SegPitFlags {
        uint32_t pitEntry : 1; // bit 0 (1) - pit entry
        uint32_t pitExit : 1; // bit 1 (2) - pit exit
        uint32_t kerbTypeSel : 1; // bit 2 (4) - kerb type selection
        uint32_t reserved3 : 1;
        uint32_t bridgedRightFence : 1; // bit 4 (0x10) - bridged right fence (off at start and end of pitlane)
        uint32_t bridgedLeftFence : 1; // bit 5 (0x20) - bridged left fence (off at start and end of pitlane)
        uint32_t reserved6 : 2;
        uint32_t correctRightYellowPitLine : 1; // bit 8 (0x100) - correct right yellow pit line
        uint32_t correctLeftYellowPitLine : 1; // bit 9 (0x200) - correct left yellow pit line
        uint32_t reserved : 22;
    };

    //00000051 flags_51        db ? ; 2 = black flag area right 4 = left

    // offset 0x51 - TrackSector::flags_0x051
    struct SegFlags51 {
        uint8_t reserved0 : 1;
        uint8_t blackFlagAreaRight : 1; // bit 1 (2) - black flag area right
        uint8_t blackFlagAreaLeft : 1; // bit 2 (4) - black flag area left
        uint8_t reserved2 : 5;
    };

    // offset 0x64 - TrackSector::flagsSplit
    struct SegFlagsSplit {
        uint8_t split1 : 1; // bit 0 (1) - split 1
        uint8_t split2 : 1; // bit 1 (2) - split 2
        uint8_t reserved2 : 1;
        uint8_t reserved3 : 1;
        uint8_t setByTCd2 : 1; // bit 4 (0x10) - set by TC0xd2
        uint8_t setByTCdc : 1; // bit 5 (0x20) - set by TC0xdc
        uint8_t setByTCdd : 1; // bit 6 (0x40) - set by TC0xdd
        uint8_t setByTrackTable : 1; // bit 7 (0x80) - set by track table
    };

    // offset 0x70 - TrackSector::flags_0x070
    struct SegFlags70 {
        uint8_t reserved0 : 1;
        uint8_t designateDryArea : 1; // bit 1 (2) - designate dry area
        uint8_t reserved2 : 6;
    };

#pragma pack(pop)
}
