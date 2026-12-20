/*
 * This header is derived from original work by René 'SDI' Smit - https://www.sdidit.nl/
 * 
 * Contributions by Paulo 'Prblanco' Blanco - https://f1virtual.blogspot.com/
 * 
 * Modifications have been made by Diego 'Öggo' Noriega.
 */

#pragma once
#include "CarDynamicDataFlags.h"
#include <cstdint>

namespace GP4PP
{

#pragma pack(push,1)

     struct CarDynamicData
     {
         /* 0x000 */ int32_t                  posX;
         /* 0x004 */ int32_t                  posY;
         /* 0x008 */ int32_t                  posZ;
         /* 0x00C */ int32_t                  angleZ;
         /* 0x010 */ int32_t                  angleX;
         /* 0x014 */ int32_t                  angleY;
         /* 0x018 */ uint16_t                 speedAngleZ;
         /* 0x01A */ uint8_t                  field_0x01A;
         /* 0x01B */ uint8_t                  field_0x01B;
         /* 0x01C */ struct TrackSector*      pSeg_0x01C;
         /* 0x020 */ uint32_t                 timeLastSplit1;
         /* 0x024 */ uint32_t                 timeLastSplit2;
         /* 0x028 */ uint32_t                 timeLast;
         /* 0x02C */ uint32_t                 timeBestSplit1;
         /* 0x030 */ uint32_t                 timeBestSplit2;
         /* 0x034 */ uint32_t                 timeBest;
         /* 0x038 */ uint32_t                 timePrevBest;
         /* 0x03C */ int32_t                  steer;
         /* 0x040 */ CarPartsFlags            missingParts;                     // Missing-parts mask: bit set = part gone, low 23 bits used (UpdateBodyRecordFromCar? stores ~bits & 0x7fffff as parts present ...
         /* 0x044 */ uint32_t                 prevMissingParts;                 // Previous missingParts_0x040; FUN_00438bd5 rebuilds the body only when they differ
         /* 0x048 */ uint32_t                 field_0x048;
         /* 0x04C */ uint32_t                 timerLeds;
         /* 0x050 */ uint32_t                 timer_0x050;
         /* 0x054 */ uint32_t                 timerBlackFlag;
         /* 0x058 */ uint16_t                 comOffsetX;                       // Centre-of-mass offset X (from [0x60135c] in FUN_004094e3; << 5 in FUN_0041d22c / FUN_00424fab; UpdateChaseCamera? aims at it)
         /* 0x05A */ uint16_t                 comOffsetZ;                       // Centre-of-mass offset Z (from [0x601360]; see comOffsetX_0x058)
         /* 0x05C */ uint16_t                 comOffsetY;                       // Centre-of-mass offset Y (from [0x601364]; see comOffsetX_0x058)
         /* 0x05E */ uint16_t                 forceFeedback;
         /* 0x060 */ uint16_t                 fuelLaps_0x060;
         /* 0x062 */ uint16_t                 engineRPM;
         /* 0x064 */ uint16_t                 pitStopMask;                      // Pit stop work mask: FUN_004326ca (race only) sets bits 2 / 0x10 / 0x20 from random checks (FUN_0043269a) ...
         /* 0x066 */ uint16_t                 segNrDist;
         /* 0x068 */ uint16_t                 segNr;
         /* 0x06A */ uint16_t                 steerRaw;
         /* 0x06C */ uint8_t                  brakeRaw;
         /* 0x06D */ uint8_t                  clutchRaw;
         /* 0x06E */ uint8_t                  throttleRaw;
         /* 0x06F */ CarDigitalControlFlags   digitalControl;
         /* 0x070 */ uint8_t                  currentLap;
         /* 0x071 */ CarFlags71               flags_0x071;
         /* 0x072 */ uint8_t                  currentGear;
         /* 0x073 */ uint8_t                  teamIndex_0x073;
         /* 0x074 */ uint8_t                  split;
         /* 0x075 */ uint8_t                  failureWheel;
         /* 0x076 */ uint8_t                  wheelEmitBits;                    // H: per-wheel particle emitter bits: 0x80..0x10 templates 3 / 10, 0x8..0x1 template 6 (SpawnWheelParticles3? / 6? / 10?)
         /* 0x077 */ uint8_t                  field_0x077;
         /* 0x078 */ CarDrivingAidsFlags      drivingAids;
         /* 0x079 */ uint8_t                  field_0x079;
         /* 0x07A */ CarFlags7A               flags_0x07A;
         /* 0x07B */ CarEngineFlags           flags_0x07B;
         /* 0x07C */ uint8_t                  id;
         /* 0x07D */ uint8_t                  trackOrderIndex;
         /* 0x07E */ uint8_t                  field_0x07E;                      // L: pit byte 0..4, set by FUN_004320f2 by session type in the pit lane (0 outside); indexes the table at 0x62a970 (FUN_00431ffb) ...
         /* 0x07F */ uint8_t                  tyreCompoundIndex;
         /* 0x080 */ CarDamageFlags1          flagsDamage1;
         /* 0x081 */ CarDamageFlags2          flagsDamage2;
         /* 0x082 */ CarLedsFlags             flagsLEDs;
         /* 0x083 */ CarRaceFlagsFlags        flagsRaceFlags;
         /* 0x084 */ CarFailureType           failureType;                      // Failure index (CarFailureType) picked by PickCarFailure? at car init; only used when flags_0x161.willGetFailure is set (no none value) ...
         /* 0x085 */ uint8_t                  warning;
         /* 0x086 */ CarFlags86               particleFlags;                    // Per-bit particle emitter requests (SpawnCarFlag86Particles? 0x55379f; was flags_0x086, not wing damage)
         /* 0x087 */ CarFlags87               flags_0x087;
         /* 0x088 */ CarLCDRenderFlags88      lcdRenderFlags_0x088;
         /* 0x089 */ CarLCDRenderFlags89      lcdRenderFlags_0x089;
         /* 0x08A */ CarLCDRenderFlags8A      lcdRenderFlags_0x08A;
         /* 0x08B */ CarLCDRenderFlags8B      lcdRenderFlags_0x08B;
         /* 0x08C */ uint8_t                  field_0x08C;
         /* 0x08D */ CarPitFlags              pitFlags;
         /* 0x08E */ uint8_t                  field_0x08E;
         /* 0x08F */ uint8_t                  wheelSlipEmit;                    // H: per-wheel enable bits 8 / 4 / 2 / 1 of SpawnWheelSlipParticles? (template 12)
         /* 0x090 */ uint16_t                 segPosX;
         /* 0x092 */ uint16_t                 segPosY;
         /* 0x094 */ uint16_t                 field_0x094;                      // L: lateral line base for FUN_004037a9 / FUN_00403938; UpdateCarDryLine dries only within 0x200 of it - racing-line lateral?
         /* 0x096 */ uint16_t                 segDist_0x096;
         /* 0x098 */ SpeedUnion               speed;                            // 0x400000 = 1ft/s
         /* 0x09C */ CarFlags9C               flags_0x09C;
         /* 0x09E */ uint8_t                  failureLapNr;
         /* 0x09F */ uint8_t                  failureSeg;
         /* 0x0A0 */ uint16_t                 gearEngaged;                      // Engine power fraction during a gear shift: 0x4000 = 100%, 0 during the cut, (dt - timer) * 0x4000 / dt in the frame it ends (FUN_0041ae6c ...
         /* 0x0A2 */ uint16_t                 gripFactor;                       // M: total-grip multiplier (FUN_00404f99); = FUN_0044182d result, min [0x602fb0] (UpdateRoundRobinCar?). Meaning of FUN_0044182d open
         /* 0x0A4 */ int32_t                  speedX;
         /* 0x0A8 */ int32_t                  speedY;
         /* 0x0AC */ int32_t                  negYawRate;                       // M: = [0x63803c] (minus the yaw rate; FUN_0041d43f family); cleared by EnterCarPhysicsMode?. One writer seen
         /* 0x0B0 */ uint16_t                 sideLimit;                        // M: lateral limit on the car side (laneLimitLeft / Right, = widthLeft_0x060 / widthRight_0x062 - 0x100) ...
         /* 0x0B2 */ uint16_t                 weight;
         /* 0x0B4 */ uint16_t                 steerAfterSH;
         /* 0x0B6 */ uint16_t                 field_0x0B6;                      // L: short counter, += delta, clamped [0x6223f4] .. 0x7fff (FUN_0042a0cf)
         /* 0x0B8 */ uint16_t                 downforceLow;                     // M: low word of totalDownforce_0x164 (CalcDragAndDownforce); load term with [0x60312c] in FUN_00404f99
         /* 0x0BA */ uint16_t                 sprayAmount;                      // H: spray this car throws up, 0..0x4000 (CalcCarSprayAmount? from wheelWater_0x240, set in FUN_00435b61; read by UpdateSprayFromCarsAhead?)
         /* 0x0BC */ int32_t                  cornerSpeedSqDiff;                // M: return of FUN_00425cb3: (speed - max) * (speed + max) / 2 (AX / DX halves); FUN_004265a9 takes a Newton square root of it ...
         /* 0x0C0 */ uint32_t                 timeAbsLast;
         /* 0x0C4 */ uint16_t                 dragCoefStep;                     // Drag coefficient Cd in per-step units (dt-scaled); slipstreamDrag_0x0E0 slipstream reduction is subtracted from it (FUN_00426a66)
         /* 0x0C6 */ uint16_t                 field_0x0C6;                      // L: byte compared for the other car in FUN_0042dfd2
         /* 0x0C8 */ uint16_t                 field_0x0C8;                      // L: result of FUN_0042a6dc against another car (speed / gap term, FUN_0042ff39); used by FUN_0042ecbf when [0x604156] / [0x604157] are set
         /* 0x0CA */ CarFlagsCA               flags_0x0CA;                      // L: AI flag word, bits 0x80 / 0x100 / 0x200 / 0x400 / 0x800; byte +0xcb also accessed alone
         /* 0x0CC */ CarFlagsCC               flags_0x0CC;
         /* 0x0CD */ CarFlagsCD               flags_0x0CD;
         /* 0x0CE */ CarFlagsCE               flags_0x0CE;
         /* 0x0CF */ CarCtrlFlags             ctrlFlags;
         /* 0x0D0 */ uint32_t                 speedSquared;                     // H: speedInt_0x098 squared >> 32, set every frame by FUN_00435b61; FUN_0042a6dc uses the difference between two cars
         /* 0x0D4 */ uint16_t                 field_0x0D4;                      // L: short set by FUN_0042e97e (from FUN_0042a792) and FUN_0042f05a (scaled >> 14); compared with [0x6039a4]; FUN_004257c9 skips at 0x4000 ...
         /* 0x0D6 */ uint16_t                 massRatio;                        // H: reference mass [0x60138c] << 14 / weight_0x0B2, clamped 0x2000 .. 0x7000 (CalcFuelWeight ...
         /* 0x0D8 */ uint16_t                 ccSpeed;
         /* 0x0DA */ int16_t                  speedDelta;                       // M: (new - old speedInt_0x098) >> 16 after the drive-force step. One writer
         /* 0x0DC */ uint16_t                 targetLateral;                    // M: AI lateral target
         /* 0x0DE */ uint16_t                 stepDistance;                     // H: distance moved this step = speedInt * g_physicsDt >> 32 (FUN_00435b61); FUN_00427140 / FUN_00427396 adjust it at sector changes ...
         /* 0x0E0 */ int16_t                  slipstreamDrag;                   // H: slipstream drag reduction (short, dt-scaled): set by FUN_0042ac43 / FUN_004314be from the gap to the car ahead ...
         /* 0x0E2 */ uint16_t                 numFeetIntoLap;
         /* 0x0E4 */ CarPitSequence           pitSeq;
         /* 0x0E5 */ CarFlagsE5               flags_0x0E5;
         /* 0x0E6 */ CarAnalogControlFlags    analogControl;
         /* 0x0E7 */ CarFlagsE7               flags_0x0E7;
         /* 0x0E8 */ uint16_t                 field_0x0E8;                      // L: accumulator cleared / summed in FUN_004136b1 only
         /* 0x0EA */ uint16_t                 aiLaneState;                      // M: AI lane / state: 0 racing line, +-8 / +-0x10 overtaking lanes, 0x18 / 0x20 pit-lane states, 0x28 parked (dispatcher FUN_00430c8e ...
         /* 0x0EC */ uint16_t                 prevHeading;                      // H: previous heading: FUN_00435b61 saves the high word of angleZ_0x00C each frame; FUN_00434e7d takes the difference
         /* 0x0EE */ uint16_t                 throttle;
         /* 0x0F0 */ uint32_t                 stateUntilMs;                     // State deadline, race clock + n: pit sequence (GetPitSeqTimeLeft?, FUN_00432feb), LaunchCarFromGarage?, UpdateMarshalRecovery? ...
         /* 0x0F4 */ uint16_t                 field_0x0F4;                      // L: 2.14 factor (reset to 0x4000) written and used as a multiplier in FUN_004136b1 only
         /* 0x0F6 */ uint16_t                 powerMultiplier;
         /* 0x0F8 */ uint32_t                 drivenDistInSegs;
         /* 0x0FC */ uint8_t                  field_0x0FC;
         /* 0x0FD */ uint8_t                  teamIndex_0x0FD;
         /* 0x0FE */ CarFlagsFE               flags_0x0FE;
         /* 0x0FF */ CarFlagsFF               flags_0x0FF;
         /* 0x100 */ uint16_t                 cornerSpeed;                      // H: speed for the current corner entry (CcSpeedEntry_ARRAY_006269b8[cornerIndex_0x234], CC cars randomised by RandomiseCCTargetSpeed?) ...
         /* 0x102 */ uint16_t                 field_0x102;                      // L: result of FUN_0042a533 against another car (FUN_0042ff39); compared with [0x6039a2] (FUN_004257c9, FUN_0042ff39, FUN_0042ecbf)
         /* 0x104 */ uint32_t                 setupDiff;
         /* 0x108 */ uint16_t                 ccPaceBase;                       // M: FUN_0043d194: table 0x6223ca - grip term ([0x6223f8]) + LoadedMagicData +0x54; RandomiseCCTargetSpeed? uses ccPaceFactor?_0x1AC - it ...
         /* 0x10A */ uint16_t                 field_0x10A;                      // L: short scale (0x4000 - ...)
         /* 0x10C */ uint16_t                 prevFlags9C;                      // H: copy of flags_0x09C taken by FUN_00435b61 before it clears the flags
         /* 0x10E */ uint16_t                 grip;
         /* 0x110 */ struct CarDynamicData*   pCar_0x110;                       // CarDynamicData * (other car); CarPointersToOffsets / CarOffsetsToPointers convert it (-/+ 0x66feec when non-zero)
         /* 0x114 */ struct CarDynamicData*   pCar_0x114;                       // CarDynamicData * (other car); CarPointersToOffsets / CarOffsetsToPointers convert it (-/+ 0x66feec when non-zero)
         /* 0x118 */ struct CarDynamicData*   pCar_0x118;                       // CarDynamicData * (other car); CarPointersToOffsets / CarOffsetsToPointers convert it (-/+ 0x66feec when non-zero)
         /* 0x11C */ uint16_t                 laneLimitLeft;                    // M: widthLeft_0x060 - 0x100 of the sector (pit-lane / placement code). One writer seen
         /* 0x11E */ uint16_t                 laneLimitRight;                   // M: widthRight_0x062 - 0x100 of the sector. One writer seen
         /* 0x120 */ uint8_t                  field_0x120;
         /* 0x121 */ uint8_t                  gear;
         /* 0x122 */ CarFlags122              flags_0x122;
         /* 0x123 */ uint8_t                  flags_0x123;
         /* 0x124 */ struct CarDynamicData*   pCar_0x124;                       // CarDynamicData * (other car); CarPointersToOffsets / CarOffsetsToPointers convert it (-/+ 0x66feec when non-zero)
         /* 0x128 */ struct CarDynamicData*   pCar_0x128;                       // CarDynamicData * (other car); CarPointersToOffsets / CarOffsetsToPointers convert it (-/+ 0x66feec when non-zero)
         /* 0x12C */ struct CarDynamicData*   pCar_0x12C;                       // CarDynamicData * (other car); CarPointersToOffsets / CarOffsetsToPointers convert it (-/+ 0x66feec when non-zero)
         /* 0x130 */ struct CarDynamicData*   pCar_0x130;                       // CarDynamicData * (other car); CarPointersToOffsets / CarOffsetsToPointers convert it (-/+ 0x66feec when non-zero)
         /* 0x134 */ CarFlags134              flags_0x134;
         /* 0x135 */ CarFlags135              flags_0x135;
         /* 0x136 */ uint8_t                  numPitstopsDone;
         /* 0x137 */ CarFlags137              flags_0x137;
         /* 0x138 */ uint16_t                 neighbourGap12C;                  // M: |lateral gap| to pCar_0x12C (UpdateCarNeighbours? 0x431018). Which side is not proven
         /* 0x13A */ uint16_t                 neighbourGap130;                  // M: |lateral gap| to pCar_0x130 (UpdateCarNeighbours?). Which side is not proven
         /* 0x13C */ int16_t                  ccSpeedBoost;                     // AI (CC) only: random target-speed boost, new - old speed, from RandomiseCCTargetSpeed? ...
         /* 0x13E */ uint16_t                 field_0x13E;                      // L: zeroed on a new corner (FUN_004266dc), written by FUN_004094e3 / FUN_00429dca
         /* 0x140 */ uint16_t                 sideCurvatureBlend;               // M: FUN_00425cb3 lerps the corner curvature from the left / right curvature towards itself by it (flags_0x135 bit 5 ...
         /* 0x142 */ uint16_t                 lineHeading;                      // M: heading of the blended racing line at the car (FUN_00427760, FUN_0042783c via FUN_004275d1); readers take angleZ - it
         /* 0x144 */ uint16_t                 cornerMaxSpeed;                   // H: CcSpeedEntry maxSpeed_0x2 of the current corner (FUN_00425cb3)
         /* 0x146 */ uint16_t                 field_0x146;                      // L: per-frame step along the track, min 0x10 (FUN_00409244 / FUN_00409349 / FUN_00427140 / FUN_004094e3); FUN_00429c7f steps sectors by it ...
         /* 0x148 */ uint32_t                 field_0x148;                      // L: alternative track position, sector word + distance word at +0x14a (FUN_0040db6c); FUN_0040dc8a reads it (original-code bug noted there)
         /* 0x14C */ uint32_t                 field_0x14C;                      // L: second alternative track position, sector word + distance word at +0x14e (FUN_0040db6c, FUN_0040dc8a)
         /* 0x150 */ int32_t                  speedZ;                           // H: vertical speed: (speedX_0x0A4, speedZ_0x150, speedY_0x0A8) rotated as one vector (FUN_0041d43f / FUN_0041d492)
         /* 0x154 */ int32_t                  angVel1;                          // M: angular velocity component 1, absolute frame. Axis mapping not proven
         /* 0x158 */ int32_t                  angVel2;                          // M: angular velocity component 2, absolute frame; -angVel2 also stored in negYawRate_0x0AC. Axis mapping not proven
         /* 0x15C */ int32_t                  angVel3;                          // M: angular velocity component 3, absolute frame. Axis mapping not proven
         /* 0x160 */ uint8_t                  requestedCompound;                // Compound to fit at the pit stop (FitNextTyreSet when compoundChangePending; FitTyreSetForCompound)
         /* 0x161 */ CarFlags161              flags_0x161;
         /* 0x162 */ CarFlags162              flags_0x162;
         /* 0x163 */ CarFlags163              flags_0x163;
         /* 0x164 */ uint32_t                 totalDownforce;                   // Total downforce: CalcAxleDownforce rear = total * (0x4000 - frontDownforceShare_0x16A), front = total * share ...
         /* 0x168 */ uint16_t                 partsMass;                        // H: mass of the body parts still present after part loss (g_bodyPartsMass from FUN_00444517, set by UpdateBodyRecordFromCar?); 0 = intact ...
         /* 0x16A */ uint16_t                 frontDownforceShare;              // Front share of totalDownforce_0x164, 0x4000 = 1.0 (CalcAxleDownforce sets it from [0x6258e4]; ApplyWingDamageToDownforce? scales it)
         /* 0x16C */ uint32_t                 dragCoef;                         // H: drag coefficient Cd = GetCarDrag * OldDownforceCoefficient >> 14 (CalcDragAndDownforce); dragCoefStep_0x0C4 is derived from it
         /* 0x170 */ uint16_t                 field_0x170;                      // L: angle compared with speedAngleZ_0x018 (FUN_00428fd3)
         /* 0x172 */ uint8_t                  differential;
         /* 0x173 */ uint8_t                  ffScaling;
         /* 0x174 */ uint16_t                 field_0x174;                      // L: short line-change rate (floors 8 / 0x40 / 0x60; also feeds FUN_004293e4)
         /* 0x176 */ uint16_t                 field_0x176;                      // L: * 0x1000 subtracted from the drag term [0x603804] (FUN_00426b30)
         /* 0x178 */ uint8_t                  steerHelp;
         /* 0x179 */ CarFlags179              flags_0x179;
         /* 0x17A */ uint8_t                  steerLSZ;
         /* 0x17B */ uint8_t                  throttleLSZ;
         /* 0x17C */ uint32_t                 time;
         /* 0x180 */ uint16_t                 steerApplied;                     // M: steering used this frame: steer_0x03C >> 16 (FUN_00418138, player) or steerAfterSH_0x0B4 (FUN_00428fd3, AI) ...
         /* 0x182 */ uint8_t                  field_0x182;                      // L: short written by FUN_0043d194, read as bytes +0x182 / +0x183 by FUN_00434e7d
         /* 0x183 */ uint8_t                  field_0x183;                      // L: high byte of the +0x182 short (FUN_00434e7d)
         /* 0x184 */ uint16_t                 lineHeadingRate;                  // M: change of lineHeading?_0x142 in one step (FUN_00427760); FUN_00427a53 << 6 ...
         /* 0x186 */ uint16_t                 pitLaneLatPos;                    // M: lateral position used instead of segPosX_0x090 in the pit lane (pitFlags_0x08D.inPitLane / flags_0x09C.pitLaneLateral)
         /* 0x188 */ WheelsD                  tyreWear;                         // Per-wheel tyre wear (StoreTyreSetWear / LoadTyreSetWear)
         /* 0x198 */ uint8_t                  numScheduledPitstops;
         /* 0x199 */ uint8_t                  scheduledPitStops[3];             // Planned pit stop laps, indexed by the pit stop number (numPitstopsDone_0x136; FUN_004088c2, GetPitStopLap?, UpdateCarPitRequest ...
         /* 0x19C */ uint32_t                 fuel;
         /* 0x1A0 */ uint32_t                 racingLineBlend;                  // H: racing-line blend 0..0x4000, edge -> line (InverseLerpFromEdge 0x403ab9; GetCarRacingLineLateral); kind racingLineKind_0x294 ...
         /* 0x1A4 */ uint32_t                 followedLineBlend;                // H: followed-line blend 0..0x4000; kind followedLineKind_0x272, side flags_0x0FE.followedLineLeft
         /* 0x1A8 */ uint8_t                  contactWheelBump[4];              // M: per-wheel bump from car-to-car contact (FUN_004372ca from the contact part masks, via FUN_004373fe / FUN_00436f5f) ...
         /* 0x1AC */ uint16_t                 ccPaceFactor;                     // M: FUN_0043d194: 0x4000 + grip term ([0x6223fc]) + power term (powerMultiplier_0x0F6, [0x6223bc]); FUN_0042595c adds it to its result ...
         /* 0x1AE */ uint16_t                 shiftTimeLeft;                    // Gear-shift power-cut time left, 65536 = 1 s: set from the physics UpshiftPenalty ([0x602fbc] player / [0x602fc0] CC) on a gear change ...
         /* 0x1B0 */ uint8_t                  field_0x1B0;
         /* 0x1B1 */ uint8_t                  field_0x1B1;
         /* 0x1B2 */ uint8_t                  field_0x1B2;
         /* 0x1B3 */ uint8_t                  field_0x1B3;
         /* 0x1B4 */ uint16_t                 field_0x1B4;                      // L: countdown from 0xa00 by g_physicsDt >> 8, sets flags_0x231 bits 0x10 / 0x08 (FUN_0043190d, at rpm >= 2000)
         /* 0x1B6 */ uint16_t                 frontWeightFraction;              // H: smoothed front weight fraction, 2.14, clamped [0x6030e0] .. [0x6030e4] (FUN_0041325b)
         /* 0x1B8 */ struct TrackSector*      pSeg_0x1B8;
         /* 0x1BC */ uint16_t                 carOS;
         /* 0x1BE */ uint16_t                 groundOffset;                     // M: (g_refGroundHeight - posZ_0x008) >> 6. One writer
         /* 0x1C0 */ int16_t                  trackSlope;                       // M: track slope under the car (PlayerAngles[1] high word, FUN_0041cde4); FUN_00418138 also adds suspension terms, so approximate
         /* 0x1C2 */ int16_t                  trackBank;                        // M: track bank under the car (PlayerAngles[2] high word, FUN_0041cde4); suspension terms added too, so approximate
         /* 0x1C4 */ uint8_t                  contactBumpFrames;                // M: frames left of contactWheelBump?_0x1A8: FUN_004372ca sets 0x20, FUN_00420d3f / FUN_00420c87 decrement, at 0 the bumps are cleared
         /* 0x1C5 */ uint8_t                  field_0x1C5;                      // L: cleared by FUN_00430ddd only
         /* 0x1C6 */ uint8_t                  gearRatios[7];
         /* 0x1CD */ uint8_t                  numGears;
         /* 0x1CE */ CarFlags1CE              flags_0x1CE;                      // L: look-ahead flags: 0x80 side of lookAheadBlend_0x290, 0x40 snap to the followed line, 0x20 restart from (racing + followed) / 2 ...
         /* 0x1CF */ uint8_t                  lookAheadLineKind;                // H: look-ahead line kind 0..7 (blend lookAheadBlend_0x290, side +0x1ce bit 0x80)
         /* 0x1D0 */ uint8_t                  maxLock;
         /* 0x1D1 */ uint8_t                  steerRWS;
         /* 0x1D2 */ uint8_t                  brakeLSZ;
         /* 0x1D3 */ uint8_t                  clutchLSZ;
         /* 0x1D4 */ uint32_t                 duelUntilMs;                      // AI duel / side-by-side deadline in g_raceClockMs (FUN_0042e6a5 clock + 0.8..2.8 s, IsCarDuelling?, cleared by FUN_0042f6ee; live checked)
         /* 0x1D8 */ uint32_t                 timerPitSeq3;
         /* 0x1DC */ uint32_t                 timerPitSeq2;
         /* 0x1E0 */ uint16_t                 pitFuelLaps;                      // M: fuelLaps_0x060 saved at the pit stop (FUN_004327cd); FUN_00431bf7 recomputes fuelLaps_0x060 from it (FUN_00431be8)
         /* 0x1E2 */ uint16_t                 brakeBias;
         /* 0x1E4 */ uint32_t                 timerFailure;
         /* 0x1E8 */ uint32_t                 timer_0x1E8;
         /* 0x1EC */ uint32_t                 timer_0x1EC;
         /* 0x1F0 */ uint32_t                 timer_0x1F0;
         /* 0x1F4 */ uint8_t                  field_0x1F4;                      // L: byte set from the CC factor pick (iVar >> 8) in FUN_0042595c
         /* 0x1F5 */ uint8_t                  flags_0x1F5;
         /* 0x1F6 */ uint8_t                  field_0x1F6;                      // L: counter set to 5 (FUN_00413f28), decremented in FUN_00418138 while flags_0x203 mask 0x02; FUN_00413fb0 / FUN_004142bb / FUN_0041464c
         /* 0x1F7 */ uint8_t                  flags_0x1F7;
         /* 0x1F8 */ uint8_t                  field_0x1F8;                      // L: zeroed by FUN_00428fd3 only
         /* 0x1F9 */ uint8_t                  field_0x1F9;                      // L: zeroed by FUN_00428fd3 only
         /* 0x1FA */ uint8_t                  field_0x1FA;                      // L: zeroed by FUN_00428fd3 only
         /* 0x1FB */ uint8_t                  field_0x1FB;                      // L: zeroed by FUN_00428fd3 only
         /* 0x1FC */ uint32_t                 timer_0x1FC;
         /* 0x200 */ uint8_t                  field_0x200;                      // L: zeroed when the car tips over (flags_0x0CC |= 4, flags_0x0CD |= 8)
         /* 0x201 */ uint8_t                  index;
         /* 0x202 */ uint8_t                  carID;
         /* 0x203 */ CarFlags203              flags_0x203;
         /* 0x204 */ uint16_t                 inertia1;                         // Moment of inertia I1 (<< 8 in the Euler rigid-body equations, omega [0x602fcc]; FUN_004023e8 / FUN_004024b5)
         /* 0x206 */ uint16_t                 inertia2;                         // Moment of inertia I2 (omega [0x602fd0])
         /* 0x208 */ uint16_t                 inertia3;                         // Moment of inertia I3 (omega [0x602fd4])
         /* 0x20A */ int16_t                  clutchSlipRpm;                    // H: clutch slip rpm: FUN_00417774 sets g_clutchSlipRpm = it << 8, FUN_0041782a writes it back
         /* 0x20C */ uint8_t                  networkOwner;                     // H: network owner player of the car, 0xff = none (MarkNetworkCars, g_racingNetworkPlayerMask)
         /* 0x20D */ uint8_t                  networkSlot;                      // H: race network slot of the car (FUN_00445a0a; slot 0 = the master)
         /* 0x20E */ uint8_t                  field_0x20E;                      // L: byte cleared and tested in FUN_004136b1 only
         /* 0x20F */ uint8_t                  field_0x20F;                      // L: byte cleared in FUN_004136b1, scales a term by 0x4000 - it * 0x80 there
         /* 0x210 */ WheelsB                  wheelsB_0x210;
         /* 0x214 */ WheelsB                  wheelsB_0x214;
         /* 0x218 */ WheelsB                  wheelsB_0x218;
         /* 0x21C */ CarFlags21C              flags_0x21C;
         /* 0x21E */ uint16_t                 field_0x21E;                      // L: follow-limit value stored by FUN_00425473 / FUN_004255d4, 0 in FUN_004257c9
         /* 0x220 */ uint32_t                 timer_0x220;
         /* 0x224 */ uint16_t                 fuelLaps_0x224;
         /* 0x226 */ uint8_t                  tyreSetSelLapsDone;
         /* 0x227 */ uint8_t                  rearWing;
         /* 0x228 */ uint32_t                 field_0x228;                      // L: saved to / restored from UnkStruct0x60_ARRAY_006020b0[car +0x202] +0x28 (FUN_00417774 / FUN_0041782a, engine model)
         /* 0x22C */ uint32_t                 field_0x22C;                      // L: saved to / restored from UnkStruct0x60_ARRAY_006020b0[car +0x202] +0x58 (FUN_00417774 / FUN_0041782a, engine model)
         /* 0x230 */ CarFlags230              flags_0x230;
         /* 0x231 */ CarFlags231              flags_0x231;
         /* 0x232 */ CarFlags232              flags_0x232;                      // L: flag byte: bit 1 set by SetCarDriver? (FUN_004133e8 tests it), bits 4 / 8 stepped by FUN_004143b9 ...
         /* 0x233 */ uint8_t                  field_0x233;                      // L: byte set by FUN_0043c4d9 (max 0xff), subtracted from the FUN_0043c4c1 result in FUN_0043c54b
         /* 0x234 */ uint8_t                  cornerIndex;                      // H: index into CcSpeedEntry_ARRAY_006269b8 (0x10-byte entries) of the corner ahead ...
         /* 0x235 */ uint8_t                  counter;
         /* 0x236 */ uint8_t                  field_0x236;                      // L: snapshot of g_rngState[1], taken every frame by FUN_00435b61
         /* 0x237 */ uint8_t                  starterState;                     // H: starter state: 0 off, 1 start, 2 cranking, 3 caught (EngineAudio?::Update? via AudioCarRecord? starter_0x88?)
         /* 0x238 */ uint16_t                 field_0x238;                      // L: throttle scale (2.14) applied when flags_0x203 mask 0x80 (FUN_00426b30)
         /* 0x23A */ uint16_t                 field_0x23A;                      // L: read by FUN_00413606 only
         /* 0x23C */ uint16_t                 field_0x23C;                      // L: zeroed by EnterCarPhysicsMode? only
         /* 0x23E */ uint16_t                 carAheadOfs;                      // M: offset into arr_CarDynamicData of the car ahead (car-ahead chain). Few uses checked
         /* 0x240 */ uint32_t                 wheelWater;                       // 4 per-wheel water bytes, wheel 0 = low byte (FUN_0041f1c1 / FUN_0041f02b from the sector record g_sectorWeatherRecords?) ...
         /* 0x244 */ uint32_t                 engineTemperature;
         /* 0x248 */ int16_t                  steerOffset;                      // Steer offset (short): written as AX by FUN_00428bea / FUN_0042f3c7, read with MOVSX; flags_0x0FF bit 0x02 = negative
         /* 0x24A */ uint16_t                 brake;
         /* 0x24C */ uint16_t                 accelStepLimit;                   // M: [0x602d78] * g_physicsDt >> 13 / weight_0x0B2, min 0x10 (FUN_00405489) ...
         /* 0x24E */ uint16_t                 brakeStepLimit;                   // M: ([0x602d74] + [0x602d78]) * g_physicsDt >> 13 / weight_0x0B2, min 0x10 (FUN_00405489) ...
         /* 0x250 */ uint32_t                 timer_0x250;
         /* 0x254 */ uint32_t                 wallScrapeSoundTimer;             // Wall-scrape sound timer, g_raceClockMs + 350 (SetCarSoundWallHit?), tested by UpdateCarSoundWallTimers?
         /* 0x258 */ uint32_t                 timedStepTime;                    // Next timed-step time of the dead UpdateCarTimedSteps? / StepCarTimedSoundEvent? chain (state +0x25c, step +0x25d)
         /* 0x25C */ uint8_t                  timedStepState;                   // H: state 0..3 of the dead timed-step chain (UpdateCarTimedSteps? / StepCarTimedSoundEvent?; with timedStepTime_0x258)
         /* 0x25D */ uint8_t                  timedStep;                        // H: step 0..3, 0xff = first call (StepCarTimedSoundEvent?)
         /* 0x25E */ uint8_t                  bodyRecordIndex;                  // H: index of the car legacy body record 0x63bd7c (0x78 bytes each), 0xff = none (FUN_00425027, ApplyCarPartLossDamage?)
         /* 0x25F */ CarFlags25F              flags_0x25F;                      // L: flag byte, mixed uses: bit 0x02 alternative target mode, 0x20 cleared before the race pit-stop sequence event ...
         /* 0x260 */ uint32_t                 timer_0x260;
         /* 0x264 */ uint16_t                 revsRel;
         /* 0x266 */ uint8_t                  diffAcc;                          // Acceleration differential, two nibbles 0..10 (default 0x55, max 0xAA): low = torque, high = speed difference (Prblanco ...
         /* 0x267 */ uint8_t                  diffDec;                          // Deceleration differential, two nibbles 0..10 (default 0x55, max 0xAA): low = torque ...
         /* 0x268 */ uint8_t                  field_0x268;
         /* 0x269 */ uint8_t                  field_0x269;
         /* 0x26A */ uint8_t                  frontWing;
         /* 0x26B */ CarFlags26B              flags_0x26B;                      // L: flag byte, mixed uses: 0x80 look-ahead follows directly / pit stop time valid, 0x08 marshal winch flag
         /* 0x26C */ uint32_t                 carSoundFlags;                    // H: copy of the car CarSoundFlags?, sent to link peers
         /* 0x270 */ uint16_t                 spinPowerFactor;                  // M: copy of spinPowerFactor 0..0x4000 (FUN_00418138)
         /* 0x272 */ uint8_t                  followedLineKind;                 // H: followed line kind 0..7, copied from racingLineKind_0x294 or offsetLineKind_0x295
         /* 0x273 */ CarFlags273              flags_0x273;                      // L: AI flag byte: 0x01 (FUN_0042fe2f), 0x02 (FUN_00417066), 0x10 (FUN_0042d41d), 0x40 / 0x80 (FUN_0042c1f4; FUN_0042fb30, FUN_00428fd3)
         /* 0x274 */ uint32_t                 timer_0x274;
         /* 0x278 */ uint16_t                 frontJackHeight;                  // H: front jack height, stepped towards frontJackTarget_0x27A by frontJackRate_0x27C (FUN_00432c4d); ResetCarJackHeights? ...
         /* 0x27A */ uint16_t                 frontJackTarget;                  // H: front jack target height (FUN_00432cc2 scene event 1, ResetCarJackHeights?, UpdateMarshalRecovery? 0xe00)
         /* 0x27C */ uint16_t                 frontJackRate;                    // H: front jack rate per step (FUN_00432cc2; 0 in ResetCarJackHeights?)
         /* 0x27E */ uint16_t                 rearJackHeight;                   // H: rear jack height, stepped towards rearJackTarget_0x280 by rearJackRate_0x282 (FUN_00432c4d) ...
         /* 0x280 */ uint16_t                 rearJackTarget;                   // H: rear jack target height (FUN_00432cc2 scene event 2, ResetCarJackHeights?, UpdateMarshalRecovery? 0xe00)
         /* 0x282 */ uint16_t                 rearJackRate;                     // H: rear jack rate per step (FUN_00432cc2; 0 in ResetCarJackHeights?)
         /* 0x284 */ uint32_t                 field_0x284;                      // L: force term, compared with |force| << 18 / [0x603854]
         /* 0x288 */ uint32_t                 field_0x288;                      // L: force term, * [0x603854] >> 18; cleared by EnterCarPhysicsMode?
         /* 0x28C */ uint32_t                 headingRate;                      // M: heading rate of the simplified (non full-physics) mode: Enter / LeaveCarPhysicsMode? step the heading by it * g_physicsDt
         /* 0x290 */ uint32_t                 lookAheadBlend;                   // Look-ahead line blend 0..0x4000 (edge -> line; UpdateCarLookAheadLine, FUN_004298e4, GetCarLookAheadLineLateral); kind +0x1cf ...
         /* 0x294 */ uint8_t                  racingLineKind;                   // H: racing line kind 0..7 (FUN_00403938)
         /* 0x295 */ uint8_t                  offsetLineKind;                   // H: offset line kind 0..7 (FUN_00403a1e, FUN_00428bea)
         /* 0x296 */ int16_t                  lookAheadLatSpeed;                // Look-ahead line lateral speed (short; UpdateCarLookAheadLine)
         /* 0x298 */ uint8_t                  field_0x298;
         /* 0x299 */ uint8_t                  field_0x299;
         /* 0x29A */ uint8_t                  field_0x29A;
         /* 0x29B */ uint8_t                  field_0x29B;
         /* 0x29C */ uint32_t                 aiWaitUntilMs;                    // AI deadline in g_raceClockMs: FUN_0042fb30 sets g_raceClockMs + [0x603c88]; FUN_0042a9cf waits while it is non-zero and not yet reached
         /* 0x2A0 */ uint32_t                 timer_0x2A0;
         /* 0x2A4 */ uint8_t                  brakeTemp[4];                     // H: per-wheel brake temperature 0..255 (FUN_004350f1): heat = brake_0x24A (max 0x3800) * speed * bias ...
         /* 0x2A8 */ int32_t                  smoothedSpeedDelta;               // M: lerp towards speedDelta_0x0DA (FUN_00435a4e); FUN_00418756 divides it by g_physicsDt for the viewed car acceleration [0x623ea8]
         /* 0x2AC */ uint32_t                 arTimer[3];
         /* 0x2B8 */ uint8_t                  msgCodes[3];                      // M: queued message code + 1, 0 = free slot, due times in arTimer_0x2AC (QueueCarMessage) ...
         /* 0x2BB */ uint8_t                  field_0x2BB;                      // L: zeroed by EnterCarPhysicsMode? only
         /* 0x2BC */ WheelsD                  smoothedTyreLoad;                 // Per-wheel smoothed / clamped tyre loads (int[4], wheel order 0/1 rear, 2/3 front): FUN_0041062a / FUN_00419666 / FUN_004131ed write ...
         /* 0x2CC */ WheelsD                  wddSprings;
         /* 0x2DC */ WheelsD                  wddRideHeight;
         /* 0x2EC */ WheelsD                  tyreLoad;
         /* 0x2FC */ WheelsD                  actualRideHeight;
         /* 0x30C */ WheelsD                  field_0x30C;                      // L: per wheel; FUN_00420ed6 builds TyreData +0x108 / +0x10c from it and recomputes it from TyreData +0xf4; zeroed by FUN_0041073d
         /* 0x31C */ WheelsD                  tyreDeflection;                   // M: per-wheel load << 10 / [0x601d9c + 4i], subtracted in the ride-height sum (FUN_0041073d)
         /* 0x32C */ WheelsD                  suspensionTravel;
         /* 0x33C */ WheelsD                  field_0x33C;                      // L: per-wheel height term in the ride-height sum (FUN_0041073d)
         /* 0x34C */ WheelsD                  field_0x34C;                      // L: per-wheel; all |x| <= [0x602084] 10922 gates the 0x638d1c sound-off flag (FUN_00413d01); element 0 zeroed only
         /* 0x35C */ WheelsD                  adPackers;
         /* 0x36C */ WheelsD                  wheelLongForce;                   // M: per-wheel longitudinal force (FUN_0040f629 from speedDelta_0x0DA + drag [0x6037fc], * [0x601eb4] * speed): rear 0 / 1 get all of it ...
         /* 0x37C */ WheelsD                  field_0x37C;                      // L: per-wheel height term in the ride-height sum (FUN_0041073d)
         /* 0x38C */ WheelsD                  field_0x38C;                      // L: per wheel; subtracted in actualRideHeight_0x2FC (FUN_0041f1de); added to field_0x37C in FUN_0041d0e8 / FUN_004200a7 / FUN_0042045e
         /* 0x39C */ WheelsD                  wddWheelSpeed;
         /* 0x3AC */ WheelsD                  wddSlowRebound;
         /* 0x3BC */ WheelsD                  wddFastRebound;
         /* 0x3CC */ WheelsD                  wddSlowBump;
         /* 0x3DC */ WheelsD                  wddFastBump;
         /* 0x3EC */ WheelsD                  wddSlowRebound2;
         /* 0x3FC */ WheelsD                  wddSlowBump2;
         /* 0x40C */ uint32_t                 antiRollbarRear;
         /* 0x410 */ uint32_t                 antiRollbarFront;
         /* 0x414 */ CarFlags414              flags_0x414;
         /* 0x415 */ uint8_t                  racePos;
         /* 0x416 */ uint16_t                 segDist_0x416;
         /* 0x418 */ int16_t                  steerInput;                       // H: steering input (short); GetCarSteeringWheelAngle scales it into the cockpit wheel angle
         /* 0x41A */ uint8_t                  controlMethodType;
         /* 0x41B */ uint8_t                  field_0x41B;                      // L: lerp between [0x602b44] and [0x602b48] set with the CC factor pick (FUN_0042595c); compared with [0x602b48] in FUN_0043552d

     };

     static_assert(sizeof(CarDynamicData) == 0x41C, "CarDynamicData struct size mismatch");

     struct TrackSector
     {
         /* 0x000 */ uint16_t angleZ;
         /* 0x002 */ uint16_t angleXChase;
         /* 0x004 */ uint16_t posX;
         /* 0x006 */ uint16_t posZ;
         /* 0x008 */ uint16_t posY;
         /* 0x00A */ uint16_t angleA;
         /* 0x00C */ uint16_t rightSideX;
         /* 0x00E */ uint16_t rightSideY;
         /* 0x010 */ uint8_t  flags_0x010;
         /* 0x011 */ uint8_t  extraSideX;
         /* 0x012 */ SegFlags12  flags_0x012;
         /* 0x013 */ uint8_t  extraSideY;
         /* 0x014 */ uint16_t angleZChangeMulHalfPI;
         /* 0x016 */ uint16_t ccLine;
         /* 0x018 */ uint16_t ccLineRAngle;
         /* 0x01A */ uint16_t nr;
         /* 0x01C */ uint8_t  ccLineDraw_0x1C;
         /* 0x01D */ uint8_t  ccLineDraw;
         /* 0x01E */ uint16_t objectID;
         /* 0x020 */ uint8_t  field_0x020;
         /* 0x021 */ uint8_t  finePosXY;
         /* 0x022 */ uint8_t  field_0x022;
         /* 0x023 */ uint8_t  field_0x023;
         /* 0x024 */ uint8_t  flags_0x024;
         /* 0x025 */ uint8_t  field_0x025;
         /* 0x026 */ uint16_t angleY;
         /* 0x028 */ uint8_t  field_0x028;
         /* 0x029 */ uint8_t  field_0x029;
         /* 0x02A */ uint8_t  field_0x02A;
         /* 0x02B */ uint8_t  swivelArmIndex;
         /* 0x02C */ uint32_t flagsTexture;
         /* 0x030 */ uint32_t flags30;
         /* 0x034 */ uint32_t flags34;
         /* 0x038 */ uint32_t flags38;
         /* 0x03C */ uint32_t flags3C;
         /* 0x040 */ uint32_t flags40;
         /* 0x044 */ uint32_t pSegPitlane;
         /* 0x048 */ SegPitFlags pitFlags;
         /* 0x04C */ uint16_t leftSideX;
         /* 0x04E */ uint16_t leftSideY;
         /* 0x050 */ uint8_t  field_0x050;
         /* 0x051 */ SegFlags51  flags_0x051;
         /* 0x052 */ uint16_t field_0x052;
         /* 0x054 */ uint16_t field_0x054;
         /* 0x056 */ uint16_t texture56;
         /* 0x058 */ uint8_t  field_0x058;
         /* 0x059 */ uint8_t  field_0x059;
         /* 0x05A */ uint8_t  field_0x05A;
         /* 0x05B */ uint8_t  field_0x05B;
         /* 0x05C */ uint8_t  field_0x05C;
         /* 0x05D */ uint8_t  field_0x05D;
         /* 0x05E */ uint8_t  field_0x05E;
         /* 0x05F */ uint8_t  field_0x05F;
         /* 0x060 */ uint16_t widthLeft;
         /* 0x062 */ uint16_t widthRight;
         /* 0x064 */ SegFlagsSplit  flagsSplit;
         /* 0x065 */ uint8_t  bumpiness;
         /* 0x066 */ uint8_t  field_0x066;
         /* 0x067 */ uint8_t  field_0x067;
         /* 0x068 */ uint8_t  speedLimitBlackFlagLeft;
         /* 0x069 */ uint8_t  speedLimitBlackFlagRight;
         /* 0x06A */ uint8_t  field_0x06A;
         /* 0x06B */ uint8_t  field_0x06B;
         /* 0x06C */ uint16_t angle_0x06C;
         /* 0x06E */ uint16_t angle_0x06E;
         /* 0x070 */ SegFlags70  flags_0x070;
         /* 0x071 */ uint8_t  cclineSegCounter;
         /* 0x072 */ uint8_t  field_0x072;
         /* 0x073 */ uint8_t  field_0x073;
         /* 0x074 */ uint16_t field_0x074;
         /* 0x076 */ uint16_t field_0x076;
         /* 0x078 */ uint16_t sceneryStabilizingFlags;
         /* 0x07A */ uint16_t tyreMarkIndex;
         /* 0x07C */ uint8_t  pitSegIndexStart;
         /* 0x07D */ uint8_t  pitSegIndexEnd;
         /* 0x07E */ uint16_t field_0x07E;
         /* 0x080 */ uint16_t field_0x080;
         /* 0x082 */ uint8_t  field_0x082;
         /* 0x083 */ uint8_t  field_0x083;
         /* 0x084 */ uint8_t  field_0x084;
         /* 0x085 */ uint8_t  field_0x085;
         /* 0x086 */ uint8_t  field_0x086;
         /* 0x087 */ uint8_t  field_0x087;
         /* 0x088 */ uint16_t field_0x088;
         /* 0x08A */ uint16_t field_0x08A;
         /* 0x08C */ uint8_t  field_0x08C;
         /* 0x08D */ uint8_t  field_0x08D;
         /* 0x08E */ uint16_t field_0x08E;
         /* 0x090 */ uint16_t shadowLength;
         /* 0x092 */ uint8_t  pitlaneJoinFlags;
         /* 0x093 */ uint8_t  field_0x093;
         /* 0x094 */ uint16_t field_0x094;
         /* 0x096 */ uint16_t field_0x096;
         /* 0x098 */ uint16_t field_0x098;
         /* 0x09A */ uint16_t field_0x09A;
         /* 0x09C */ uint16_t field_0x09C;
         /* 0x09E */ uint8_t  field_0x09E;
         /* 0x09F */ uint8_t  flags_0x09F;
         /* 0x0A0 */ uint32_t field_0x0A0;
         /* 0x0A4 */ uint16_t field_0x0A4;
         /* 0x0A6 */ uint16_t field_0x0A6;
         /* 0x0A8 */ uint8_t  flags_0xA8;
         /* 0x0A9 */ uint8_t  field_0x0A9;
         /* 0x0AA */ uint8_t  kerbProfileLeft;
         /* 0x0AB */ uint8_t  kerbProfileRight;
         /* 0x0AC */ uint32_t shadowRel_0xAC;
         /* 0x0B0 */ uint16_t field_0x0B0;
         /* 0x0B2 */ uint16_t field_0x0B2;
         /* 0x0B4 */ uint8_t  field_0x0B4;
         /* 0x0B5 */ uint8_t  field_0x0B5;
         /* 0x0B6 */ uint8_t  field_0x0B6;
         /* 0x0B7 */ uint8_t  field_0x0B7;
         /* 0x0B8 */ uint16_t field_0x0B8;
         /* 0x0BA */ uint16_t field_0x0BA;
         /* 0x0BC */ uint16_t field_0x0BC;
         /* 0x0BE */ uint16_t field_0x0BE;
         /* 0x0C0 */ uint16_t field_0x0C0;
         /* 0x0C2 */ uint16_t field_0x0C2;
         /* 0x0C4 */ uint16_t field_0x0C4;
         /* 0x0C6 */ uint16_t field_0x0C6;
         /* 0x0C8 */ uint16_t field_0x0C8;
         /* 0x0CA */ uint16_t field_0x0CA;
         /* 0x0CC */ uint16_t angleDelta;
         /* 0x0CE */ uint16_t field_0x0CE;
         /* 0x0D0 */ uint8_t  field_0x0D0;
         /* 0x0D1 */ uint8_t  field_0x0D1;
         /* 0x0D2 */ uint16_t field_0x0D2;
         /* 0x0D4 */ uint16_t field_0x0D4;
         /* 0x0D6 */ uint16_t field_0x0D6;
         /* 0x0D8 */ uint16_t field_0x0D8;
         /* 0x0DA */ uint16_t field_0x0DA;
         /* 0x0DC */ uint16_t field_0x0DC;
         /* 0x0DE */ uint16_t field_0x0DE;
         /* 0x0E0 */ uint8_t  field_0x0E0;
         /* 0x0E1 */ uint8_t  field_0x0E1;
         /* 0x0E2 */ uint16_t field_0x0E2;
         /* 0x0E4 */ uint32_t absoluteAngleZ; // absolute angle, high precision angleZ
         /* 0x0E8 */ uint32_t absoluteAngleX; // absolute angle, high precision angleX
         /* 0x0EC */ uint32_t absoluteAngleA; // absolute angle, high precision angleA
         /* 0x0F0 */ uint32_t absolutePosX;
         /* 0x0F4 */ uint32_t absolutePosZ;
         /* 0x0F8 */ uint32_t absolutePosY;
         /* 0x0FC */ uint16_t field_0x0FC;
         /* 0x0FE */ uint16_t field_0x0FE;
         /* 0x100 */ uint32_t field_0x100;
         /* 0x104 */ uint32_t field_0x104;
         /* 0x108 */ uint16_t field_0x108;
         /* 0x10A */ uint16_t field_0x10A;
         /* 0x10C */ uint32_t field_0x10C;
         /* 0x110 */ uint32_t field_0x110;
         /* 0x114 */ uint16_t field_0x114;
         /* 0x116 */ uint16_t field_0x116;
         /* 0x118 */ uint32_t field_0x118;
         /* 0x11C */ uint32_t field_0x11C;
         /* 0x120 */ uint32_t field_0x120;
         /* 0x124 */ uint32_t field_0x124;
         /* 0x128 */ uint16_t field_0x128;
         /* 0x12A */ uint16_t field_0x12A;
         /* 0x12C */ uint16_t field_0x12C;
         /* 0x12E */ uint16_t field_0x12E;
         /* 0x130 */ uint16_t field_0x130;
         /* 0x132 */ uint16_t field_0x132;
         /* 0x134 */ uint8_t  field_0x134;
         /* 0x135 */ uint8_t  field_0x135;
         /* 0x136 */ uint8_t  leftVergeUnk1;
         /* 0x137 */ uint8_t  rightVergeUnk1;
         /* 0x138 */ uint16_t field_0x138;
         /* 0x13A */ uint8_t  field_0x13A;
         /* 0x13B */ uint8_t  field_0x13B;
         /* 0x13C */ uint8_t  field_0x13C;
         /* 0x13D */ uint8_t  field_0x13D;
         /* 0x13E */ uint16_t field_0x13E;
         /* 0x140 */ uint8_t  field_0x140;
         /* 0x141 */ uint8_t  field_0x141;
         /* 0x142 */ uint8_t  field_0x142;
         /* 0x143 */ uint8_t  field_0x143;
         /* 0x144 */ uint16_t leftVergeWidth;
         /* 0x146 */ uint16_t leftVergeExternalHeight;
         /* 0x148 */ uint16_t leftVergeUnk2;
         /* 0x14A */ uint16_t rightVergeWidth;
         /* 0x14C */ uint16_t rightVergeExternalHeight;
         /* 0x14E */ uint16_t rightVergeUnk2;
         /* 0x150 */ uint32_t field_0x150;
         /* 0x154 */ uint8_t  field_0x154;
         /* 0x155 */ uint8_t  field_0x155;
         /* 0x156 */ uint8_t  field_0x156;
         /* 0x157 */ uint8_t  field_0x157;
         /* 0x158 */ uint8_t  field_0x158;
         /* 0x159 */ uint8_t  field_0x159;
         /* 0x15A */ uint8_t  field_0x15A;
         /* 0x15B */ uint8_t  field_0x15B;
         /* 0x15C */ uint8_t  field_0x15C;
         /* 0x15D */ uint8_t  field_0x15D;
         /* 0x15E */ uint8_t  field_0x15E;
         /* 0x15F */ uint8_t  field_0x15F;

     };

     static_assert(sizeof(TrackSector) == 0x160, "TrackSector struct size mismatch");

#pragma pack(pop)

}
