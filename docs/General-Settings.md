# General Settings

This section contains eight entries:

* [Disable CD Check](#Disable-CD-Check)
* [Fix 3D Wheels](#Fix-3D-Wheels)
* [Fix Projected Shadows](#Fix-Projected-Shadows)
* [Track Folders](#Track-Folders)
* [Cockpit Visor](#Cockpit-Visor)
* [Fix Visor Shader](#Fix-Visor-Shader)
* [Show Opponents Fuel Laps](#Show-Opponents-Fuel-Laps)
* [Track Animations](#Track-Animations)

```ini
[Settings]
DisableCDCheck = false
Fix3DWheels = false
Fix3DWheelsCockpitView = false
FixProjectedShadows = false
TrackFolders = false
CockpitVisor = false
FixVisorShader = false
ShowOpponentsFuelLaps = false
TrackAnimations = false
```

## Disable CD Check

This utility setting disables the built-in check for an optical drive in GP4, allowing the game to run without requiring a CD/DVD drive or a mounted image.

## Fix 3D Wheels

These two utility settings fix the reversed tyre tread bug that occurs when using 3D rims in GP4. `Fix3DWheels` affects the external view, while `Fix3DWheelsCockpitView` affects the cockpit view. They can be enabled independently, allowing for different behaviour in the two views if desired.

> **Note:** These settings only take effect when `Rotate wheels via textures v2` is disabled in `f1graphics.cfg`.

Example - Fix 3D Wheels enabled for external view only

```ini
[Settings]
Fix3DWheels = true
Fix3DWheelsCockpitView = false
```

## Fix Projected Shadows

With projected shadows, GP4 draws each car's shadow into a shadow map that only covers 3.45 units around the car's origin. The shadow of a car that is significantly longer or larger than the original ones goes past the edge of the map and is cut off or looks stretched, especially at the tail and when the sun is low, as the shadow gets longer.

When this setting is enabled, the shadow map covers twice the area, 6.9 units around the car, and the shadow drawn on the track is twice as large to match, so the whole shadow of a long car fits. As the shadow map keeps its size in texels, the projected shadows are also somewhat softer.

Only the projected shadows change. The static shadows, also used by projected shadows for cars far away from the camera, keep their original size.

## Track Folders

This utility setting, in combination with `AutoName` found in each individual asset section (see [Assets Settings](Assets-Settings.md)), tells `GP4PP.dll` to look into track subfolders for those assets that are have `PerTrack` set to `true`.

Tracks are indexed 1 through 17.

Example - Per-Track Cars with Track Folders enabled

```ini
[Settings]
TrackFolders = true

[Cars]
AutoName = true
PerTrack = true
```

Ferrari's first car (LOD 0) at Monza will be loaded as follows

```
cars\track15\car_ferrari_car1_lod_0.gp4
```

## Cockpit Visor

This setting allows to enable using GP4's built-in visor shader in the cockpit mesh. In combination with the entries in the ```CockpitVisor``` section, it's possible to specify the ```ObjectName``` to apply the visor shader to, the ```Colour```,  and ```Transparency```. See [Visor Settings](Visor-Settings.md) for more details.

Example - Cockpit Visor enabled, using object named `Visor`, with a grey colour and 50% transparency, for all cars

```ini
[Settings]
CockpitVisor = true

[CockpitVisor]
ObjectName = Visor
Individual = false
Colour = 128, 128, 128, 0
Transparency = 0.5
```

## Fix Visor Shader

This setting fixes visors disappearing at some track positions: the in-car windshield (`z_cockpit_visor`), the helmet visors and the cockpit visor enabled with [Cockpit Visor](#Cockpit-Visor). GP4's visor shader never sets the alpha test, so it can inherit one left on by the objects drawn before it, which then rejects the whole visor. When enabled, the alpha test is switched off for the visor's base pass.

Example - Fix Visor Shader enabled

```ini
[Settings]
FixVisorShader = true
```

## Steering Wheel Advanced Car Shader

> **Note:** The `StWheelAdvancedCarShader` setting was superseded in 2.3.2 by [AdvancedCarShader](Steering-Wheels-Settings.md#AdvancedCarShader) in `[CockpitSteeringWheels]`, which keeps the lit objects on GP4's cockpit shader and lets track shadows darken the steering wheel. The old setting is ignored.

## Show Opponents Fuel Laps

In a race, GP4 only shows the fuel laps of the player's car: when viewing another car's cockpit, its fuel laps are shown as `--.-`. When this setting is enabled, every car shows its own fuel laps, on the dash and steering wheel digits as well as on the LCD. Outside a race GP4 already shows every car's fuel laps, so nothing changes there.

It also applies to the 3D external steering wheels (see [UseCockpitWheel](Steering-Wheels-Settings.md#UseCockpitWheel)), which otherwise show `--.-` for every car but the player's, as GP4's own dash does.

## Track Animations

GP4 animates the track flags from a fixed list of 58 texture names (`atx_flag_chqb_1.tex` to `atx_flag_yel_6.tex` and `atx_san_agipflag001.tex` to `atx_san_agipflag010.tex`), on objects named `flag` only, with up to 10 animations of 15 frames each. When this setting is enabled, GP4++ replaces GP4's flag animations: any number of animations, with any number of frames, on any track object.

Example - Track Animations enabled

```ini
[Settings]
TrackAnimations = true
```

### Animation textures

An animation is a set of `.tex` files in the track's WAD (`<track>.wad`, where GP4's own flags are) or in the track folder (`maps\<track>\`), named `atx_<name><number>.tex`. As for any track file, GP4 uses the WAD's file when both have it. All the files with the same name before the number are the frames of one animation, played in number order and looped, so the last frame must lead back to the first. The numbers don't need to be consecutive, and `_10` comes after `_9`. A frame that fails to load is skipped, as if it were missing, and reported in the log.

```
atx_banner_sponsor_1.tex
atx_banner_sponsor_2.tex
...
atx_banner_sponsor_12.tex
```

To animate an object, use any frame of the animation as its texture in the track. Every object using one of the frames is animated, starting from that frame, so objects using different frames of the same animation don't move in step. Only the animations used by the track are loaded. GP4's own flag textures follow the same naming, so tracks made for GP4 keep working.

The crowd is left to GP4: `atx_d_<number>.tex` and `atx_w_<number>.tex` are GP4's dry and wet crowd textures, which GP4 shows as still textures, one per crowd slot, and are never animated. The textures of objects named `CROWD...` are not animated either, whatever their name.

Without GP4++, or with this setting disabled, GP4 only animates its own 58 names, with their first 6 frames (10 for `atx_san_agipflag`), and every other animated object shows the frame it uses as a still texture.

As in GP4, objects with `flag` in their name are hidden in unlimited practice and free practice 1 and 2, except `big_agip`.

### Frame rates

By default each animated object runs at 7 or 8 frames per second, as in GP4. The frame rates can be set per track in an optional `TrackAnimations.ini` file in the track's WAD or folder (the WAD's copy is used when both have it), with one section per animation, named as the files without the number and `.tex`. `Fps` is a frame rate, from 1 to 60, or a range: each object then gets its own frame rate in that range, so a row of flags doesn't move in sync. `[Default]` applies to the animations without their own section.

Example - `maps\<track>\TrackAnimations.ini`

```ini
[Default]
Fps = 7-8

[atx_flag_red]
Fps = 12

[atx_san_agipflag]
Fps = 6-10

[atx_banner_sponsor]
Fps = 5
```

Unlike GP4, frame rates don't slow down when the game's frame rate is low.

The log reports where `TrackAnimations.ini` was read from and the frame rate of each animation the track uses, with invalid values reported and replaced by the default.