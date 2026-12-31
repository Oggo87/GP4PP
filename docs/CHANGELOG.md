# Version History

* 2.3.2
    * Added support for per-team, per-car and per-steering wheel LCD text positions on the cockpit steering wheel, from `.pos` files in GP4's `fonts` folder, global or per-car LCD text colours and sizes, custom LCD fonts with their size and weight, and an option to always show the LCD on steering wheels without an `LCD` object. The LCD is now drawn on each steering wheel's own `LCD` object, or on the dash's when the steering wheel has none, instead of where it is on the default steering wheel. See [Steering Wheels Settings](Steering-Wheels-Settings.md#CockpitLCD) for more details
    * Added option to draw each car's cockpit dash on the car, with its 3D external steering wheel, placed from the steering wheel as in the cockpit view, with its own scale, per-car positions and its own displays and lights. See [Steering Wheels Settings](Steering-Wheels-Settings.md#UseCockpitDash) for more details
    * Added option to show the LCD text on the viewed car's external steering wheel or dash, flat or 3D, with the pit menu usable from that camera. See [Steering Wheels Settings](Steering-Wheels-Settings.md#ShowLCD) for more details
    * Added per-car positions for the gloves and wrists on the external steering wheels, flat or 3D. See [Steering Wheels Settings](Steering-Wheels-Settings.md#GlovesPosition) for more details
    * The 3D external steering wheels now show the difficulty LED and the opposition spread
    * Moved `UseCockpitMesh` and `CockpitMeshScale` from `[ExternalSteeringWheels]` to the new `[ExternalCockpits]` section, as `UseCockpitWheel` and `WheelScale`. The old names are still read when the new ones are not set. See [Steering Wheels Settings](Steering-Wheels-Settings.md#ExternalCockpits) for more details
    * Replaced `StWheelAdvancedCarShader` in `[Settings]` with `AdvancedCarShader` in `[CockpitSteeringWheels]`: the advanced car shader is now applied to the unlit objects of the steering wheel only, keeping lights, displays and the LCD on GP4's cockpit shader. The old setting is ignored. See [Steering Wheels Settings](Steering-Wheels-Settings.md#AdvancedCarShader) for more details
    * Added option to fix visors (cockpit windshield, helmet visors, cockpit visor) disappearing at some track positions. See [General Settings](General-Settings.md#Fix-Visor-Shader) for more details
    * Fixed crashes with `IndividualTextures` or `IndividualMeshes` when the anim set files have fewer entries than expected: GP4's own textures and meshes are now used instead. Pitcrew buffer sizes below GP4's default are raised to it, and high-resolution pitcrews use the whole custom buffer. See [Pitcrew Settings](Pitcrew-Settings.md) for more details
    * Added options to draw every pitcrew in high resolution and fully animated, to light pitcrews following the weather, and to load the pit props textures with mipmaps. See [Pitcrew Settings](Pitcrew-Settings.md#All-Crews) for more details
    * Fixed crashes when the vertex buffer of the pitcrews or of the marshal flags cannot be locked, for example after switching away from GP4
    * Added option to animate any number of track textures, with any number of frames, on any track object, from `atx_<name><number>.tex` files in the track folder, with optional per-animation frame rates in the track's `TrackAnimations.ini`. See [General Settings](General-Settings.md#Track-Animations) for more details
    * Fixed files read from the end of a WAD resuming one byte early after reading other files from the WAD, for example a pitcrew anim set file added or changed by a WAD tool failing to load and crashing the game
    * Fixed track shadows (trees, bridges) not darkening the 3D external steering wheels, the per-team and per-car flat external steering wheels, and the steering wheel objects drawn with the advanced car shader, in the cockpit and on the 3D external steering wheels
    * Fixed cockpit dash elements (digits, bars, lights) flickering and losing their lighting when `AdvancedCarShader` is enabled
    * Fixed the rear light staying on for the rest of the session once a car's wheels had been wet: it now turns off again once the track under the car dries, and each car follows its own wheels instead of also lighting its teammate's light
    * Added option to use another object of the car model as the rear light. See [Rear Light Settings](Rear-Light-Settings.md#LampObject) for more details
    * Added light sets: up to 4 more lights per car, each in its own `[RearLight.<Name>]` section with its own states, lamp object and glares. See [Rear Light Settings](Rear-Light-Settings.md#Light-Sets) for more details
    * Added option to draw the rear light glare at full strength from every direction, instead of only from behind and fading as the car turns side-on. See [Rear Light Settings](Rear-Light-Settings.md#GlareFade) for more details
    * Added rear light states for slow cars on track and cars in neutral on the grid before the start, for example for mirror warning lights in a light set. See [Rear Light Settings](Rear-Light-Settings.md#Slow) for more details
    * Added option to hide objects of the car model, such as the driver's body, when the car retires, together with the helmet and arms. See [Car Model Settings](Car-Model-Settings.md#RetiredHiddenObjects) for more details
    * Fixed car parts duplicated or missing in crashes, the car body drawn twice in the debris, the rear light and brake glows not glowing at a distance (and other parts glowing instead), and crashes when such cars are drawn at a distance, for car models whose levels of detail list their objects in different orders, such as multi-scene models
    * Fixed cars without a `rear_light_on` object losing their whole body whenever their rear light is off (and showing it only while it is on): only the rear light object is now shown or hidden
    * Fixed the rear light glare being drawn with or without fog depending on what was drawn before it, so spray greyed distant glares on some frames and not others: it is now always drawn without fog, in wet track reflections too
    * Added options to set the rear light glare colour and size, and the intensity of the rear light and its glare for each rear light state. See [Rear Light Settings](Rear-Light-Settings.md#Intensity) for more details
    * Added options to place the rear light glare on the car's rear light, or to draw several glares per car at set positions, each with its own size if wanted, for all cars or for each car. See [Rear Light Settings](Rear-Light-Settings.md#Glare-Positions) for more details
    * Improved the ERS charging simulation of the rear light: it now also covers partial throttle, slowing down and the end of long straights, and is smoothed so it shows as steady periods instead of single-frame flickers. See [Rear Light Settings](Rear-Light-Settings.md#Charge-ERS) for more details
    * Added option for a rear running light, always on at a lower intensity and raised by the other rear light states, with blinking states alternating between their own intensity and the running light's instead of turning off. See [Rear Light Settings](Rear-Light-Settings.md#Running-Light) for more details
    * The rear light settings now take over GP4's rear light entirely as soon as any setting differs from the defaults, which describe GP4's own rear light. `PitLimiter` now follows GP4's pit lane speed limiter for every car, and is enabled by default, blinking with a 67ms period as in GP4. See [Rear Light Settings](Rear-Light-Settings.md#Pit-Limiter) for more details
    * GP4 Tweaker's `RearLightBrake` and `AmbientPos` tweaks are now overridden where GP4++ controls the rear light and its glare, instead of silently replacing GP4++'s glare settings. `OverrideBrakeLight` is now a legacy setting, only needed with the default rear light settings. See [Rear Light Settings](Rear-Light-Settings.md#GP4-Tweaker) for more details


* 2.3.1
    * Added GP4 Tweaker compatibility for the 3D external steering wheels: when GP4 Tweaker's `SteerPos` tweak is enabled, they use its per-car steering wheel positions. See [Steering Wheels Settings](Steering-Wheels-Settings.md#UseCockpitWheel) for more details

* 2.3
    * Added option to fix the projected shadows of cars significantly longer or larger than the original ones, which were cut off at the edge of the shadow map. See [General Settings](General-Settings.md#Fix-Projected-Shadows) for more details
    * Added support for per-team and per-car steering wheels, both the external steering wheel texture and the in-cockpit steering wheel mesh, as well as cockpit dashes. See [Steering Wheels Settings](Steering-Wheels-Settings.md) for more details. Concept and initial reverse engineering from the ZaZ GP4 Tools proof of concept by [Ronald 'ZaZ' Plukker](https://github.com/RonaldZaZ)
    * Added option to draw the external steering wheels in 3D, using each car's cockpit steering wheel mesh. See [Steering Wheels Settings](Steering-Wheels-Settings.md#UseCockpitWheel) for more details. GP4's gloves and arms are kept on the 3D external steering wheels
    * Added option to show the fuel laps of every car in a race, in the cockpit and on the 3D external steering wheels. See [General Settings](General-Settings.md#Show-Opponents-Fuel-Laps) for more details

* 2.2.2
    * Added support for forcing the z-buffer format used by D3D directly from within GP4

* 2.2.1
    * Added support for overriding brake light behaviour from GP4 Tweaker. See [Tweaker Settings](Tweaker-Settings.md) for more details.
    * Decoupled the reveresed tread mapping fix between external and cockpit views. Credits to [node91](https://github.com/node91)

* 2.2
    * Added Rear Light Settings to control rear light behaviour in wet weather, when braking, when pit limiter is active and when charging ERS
    * Added back-end support for reading car's dynamic data in real time. Credits to [René 'SDI' Smit](https://github.com/sdidit) and [Paulo 'Prblanco' Blanco](https://github.com/Prblanco) for their extensive work
    * Added back-end support for reading GP4 Tweaker's status and its tweaks

* 2.1
    * Added support for per-driver pitcrew textures ***for engineers only***
    * Added settings for external cockpit and helmet visor colours and transparency
    * Added settings for individual colour and transparency per car for cockpit and helmet visors
    * Some bug fixes and improvements

* 2.0
    * First release as GP4++
    * Major refactor of the codebase
    * Merged HiResPitcrew.dll functionality into GP4PP.dll
    * Added support for per-team pitcrew meshes
    * Added patch to disable built-in CD check
    * Added patch to enable advanced car shader for in-cockpit steering wheel mesh (superseded in 2.3.2)

* 1.4
    * Added fix for reversed tyre tread bug when using 3D rims

* 1.3
    * Enable using GP4 Visor Shader for cockpit mesh

* 1.2
    * Added collision mesh assets

* 1.1
    * Fall-back track slots

* 1.0
    * First Release

* 0.1
    * Pre-Release
