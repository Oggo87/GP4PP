# Steering Wheels Settings

These sections contain entries to give each team, or each car, its own steering wheel and cockpit dash. GP4 normally uses a single steering wheel for everyone: one texture (`stwheel.tex`) for the external steering wheels of all cars, and one mesh (`cockpit_wheel.gp4`) for the steering wheel seen from the cockpit view. Likewise, a single mesh (`cockpit_dash.gp4`) is used for the dash of every car.

* [ExternalSteeringWheels](#ExternalSteeringWheels)
* [ExternalCockpits](#ExternalCockpits)
* [CockpitSteeringWheels](#CockpitSteeringWheels)
* [CockpitDashes](#CockpitDashes)
* [CockpitLCD](#CockpitLCD)
* [Cockpit Objects](#Cockpit-Objects)
* [PerTeam and PerDriver](#PerTeam-and-PerDriver)
* [AutoName](#AutoName)
* [FileName](#FileName)

```ini
[ExternalSteeringWheels]
PerTeam = false
PerDriver = false
AutoName = true
FileName = 

[ExternalCockpits]
ShowLCD = false
UseCockpitWheel = false
WheelScale = 0.7
UseCockpitDash = false
DashScale = 0.7
DashPosition = false
GlovesPosition = false
Ini = ExternalCockpits.ini

[CockpitSteeringWheels]
PerTeam = false
PerDriver = false
AutoName = true
FileName = 
AdvancedCarShader = false

[CockpitDashes]
PerTeam = false
PerDriver = false
AutoName = true
FileName = 

[CockpitLCD]
PerTeam = false
PerDriver = false
PerWheel = false
AutoName = true
FileName = 
AlwaysShow = false
FontFile = 
FontFace = 
FontSize = 16
FontWeight = 700
Scale = 1.0
Individual = false
Colour = 0, 0, 0
Ini = LCD.ini
```

All sections work the same way and are independent of each other, except [ExternalCockpits](#ExternalCockpits), which has no files of its own and only shows the cockpit meshes in the external views. All are disabled by default, and GP4's own steering wheels and dash are used.

A section is enabled when:

* `AutoName` is enabled and `PerTeam` or `PerDriver` (or `PerWheel` for [CockpitLCD](#CockpitLCD)) is enabled, or
* `AutoName` is disabled and `FileName` is not empty

Every car is handled individually: the file name decides whether two cars share a steering wheel or dash. Every car that has its own file gets its own steering wheel or dash, while cars without one keep the default GP4 one. All files are checked the same way GP4 checks its own assets, so they can be placed in `cars.wad` or, when GP4 does not use the WAD, in the `cars` folder. The only exception are the LCD position files of [CockpitLCD](#CockpitLCD), which are always read from GP4's `fonts` folder on disk.

## ExternalSteeringWheels

Per-team or per-car textures for the external steering wheels, i.e. the steering wheels seen on the cars from any external camera, TV camera or replay.

The textures are loaded together with GP4's own `stwheel.tex`, from the same `cars` folder. Only the texture changes: all cars share GP4's external steering wheel geometry. While [UseCockpitWheel](#UseCockpitWheel) is enabled, the textures are only used for GP4's gloves and arms.

## ExternalCockpits

Options for the cockpit seen from any external camera, TV camera or replay: the cockpit steering wheel and dash meshes drawn on the cars, the LCD text, and the per-car positions of the gloves and dashes.

Up to GP4++ 2.3.1, `UseCockpitWheel` and `WheelScale` were `UseCockpitMesh` and `CockpitMeshScale` in [ExternalSteeringWheels](#ExternalSteeringWheels). The old names are still read from there when `[ExternalCockpits]` does not set the new ones, and the log notes they have moved.

### ShowLCD

When enabled, the LCD text is also shown on the external steering wheel of the car being viewed, from any external camera, TV camera or replay. It shows what the car's LCD would show in the cockpit view. Only the viewed car's steering wheel shows it. The [CockpitLCD](#CockpitLCD) settings apply: positions, font, colour and scale, per car included. While the player's car is in the pits and its LCD is shown this way, the pit menu can be navigated from that camera with the same controls as in the cockpit view.

With `UseCockpitWheel` enabled, the text is shown on the 3D steering wheel when its mesh has an `LCD` object or when [AlwaysShow](#AlwaysShow) is enabled. On the flat steering wheels, the text is placed with the `LCD` object of the default `cockpit_wheel.gp4`, scaled by [WheelScale](#WheelScale); per-team or per-car `.pos` files can line it up with the screen on custom steering wheel textures. The text is shown on a flat steering wheel when the car's cockpit steering wheel has an `LCD` object, or when [AlwaysShow](#AlwaysShow) is enabled.

### UseCockpitWheel

When enabled, the external steering wheels are drawn in 3D with the cockpit steering wheel mesh, instead of GP4's flat textured steering wheel. Only the objects the cockpit view shows when nothing is lit are always shown: `steering_wheel`, `Warning_off`, `LED01_off` to `LED05_off` and the `Water_T_on`, `Fuel_F_on` and `Lap_L_on` labels, together with each car's own:

* rev lights (`Left_REV1_on` to `Left_REV5_on` and `Right_REV1_on` to `Right_REV5_on`)
* flag lights (`Left_flag1_on` to `Left_flag3_on` and `Right_flag1_on` to `Right_flag3_on`), for yellow and blue flags, failures and warnings
* gear (`Gear_R`, `Gear_N`, `Gear_1` to `Gear_7`)
* water temperature (`Water_A_1`, `Water_B_0` to `Water_B_9`, `Water_C_0` to `Water_C_9`)
* fuel laps (`Fuel_remaining_point_on`, `Fuel_A_*`, `Fuel_B_*`, `Fuel_C_*`). As on GP4's own dash, in a race only the player's car shows its fuel; every other car shows `--.-` (`Fuel_F_minus`, `Fuel_A_minus`, `Fuel_B_minus`, `Fuel_C_minus`), unless [Show Opponents Fuel Laps](General-Settings.md#Show-Opponents-Fuel-Laps) is enabled
* position (`Position_P_on`, `Position_A_*`, `Position_B_*`): race position, or best lap order in the other sessions
* lap (`Lap_A_*`, `Lap_B_*`)
* lap time (`lap_time_colon_on`, `lap_time_point_on`, `Lap_Time_A_*` to `Lap_Time_F_*`): the running lap time in whole seconds, then for about 6 seconds after crossing a timing line the lap time, or outside a race the split time, to the millisecond. As on GP4's own dash, the time is held longer while a warning or failure message is shown on the car's LCD, and is `-:--.---` until the car starts a lap
* speed (`Speed_A_0` to `Speed_A_3`, `Speed_B_*`, `Speed_C_*`), in the units chosen in GP4
* driver status (`Driver_Status_off`, `Driver_Status_red` on the player's car)
* warning lights (`Warning_left_front_tyre_1` and the other tyre, wing and plank warnings)
* pit lights (`Pit_1` for the car's own pit light, `Pit_2` for its team-mate's in a race)
* difficulty LED (`LED01_on` to `LED05_on`): the LED of the difficulty level GP4 runs at, the same for every car, with its `LEDxx_off` object hidden
* opposition spread (`opposition_spread_1` to `opposition_spread_3`), the same for every car

These work the same way they do in the cockpit view. As in the cockpit view, the off state objects of the aids, rev lights, flags, pit and opposition spread displays are never shown. Only objects that are part of the steering wheel mesh are shown, unless [UseCockpitDash](#UseCockpitDash) is enabled, which shows the dash's own objects too. The log lists how many objects of each display a steering wheel mesh has. Other displays (suggested gear, aids) and mirrors are not shown. The `LCD` object is shown, as in the cockpit view, and its text only when [ShowLCD](#ShowLCD) is enabled.

GP4's own flat gloves and arms are still drawn on the 3D external steering wheels, in the same place and with the same team arm colours as on the flat steering wheel; only the flat steering wheel and its rev lights are left out.

Track shadows, such as those of trees and bridges, darken the 3D external steering wheels the same way they darken the cockpit steering wheel: lit objects (rev and flag lights, gear and other displays, including the display labels, and the `LCD` object, which the 3D external steering wheels show as the cockpit does) are not darkened. Objects drawn with the advanced car shader (see [AdvancedCarShader](#AdvancedCarShader)) are darkened as well, in the cockpit view and on the external steering wheels.

When GP4 Tweaker's `SteerPos` tweak is enabled, the 3D external steering wheels use the per-car position set in GP4 Tweaker, the same as the flat steering wheels.

When `UseCockpitWheel` is enabled, every [CockpitSteeringWheels](#CockpitSteeringWheels) setting applies to both the cockpit and the external steering wheels: each car's external steering wheel is the same mesh it has in the cockpit view, per team or per car when enabled (`PerTeam`, `PerDriver`, `AutoName`, `FileName`), the default `cockpit_wheel.gp4` otherwise. `PerTeam`, `PerDriver`, `AutoName` and `FileName` of [ExternalSteeringWheels](#ExternalSteeringWheels) only choose the flat external steering wheel textures; while `UseCockpitWheel` is enabled all cars use the 3D steering wheel, so those textures are only used for the gloves and arms.

### WheelScale

Scale of the 3D external steering wheels, applied to the whole mesh around its rotation point. The cockpit steering wheel mesh is larger than GP4's flat steering wheel, and `0.7` matches it closely. Values of 0 or less are ignored and `0.7` is used instead. Used when `UseCockpitWheel` is enabled, and for the LCD text on the flat external steering wheels when [ShowLCD](#ShowLCD) is enabled.

### UseCockpitDash

When enabled together with [UseCockpitWheel](#UseCockpitWheel), each car's cockpit dash is drawn on the car as well, with its 3D external steering wheel: the same mesh the car has in the cockpit view, per team or per car with [CockpitDashes](#CockpitDashes), the default `cockpit_dash.gp4` otherwise. It is ignored when `UseCockpitWheel` is disabled.

The dash is placed from the steering wheel, the same way the cockpit view places the two meshes: at the 3D external steering wheel's position (GP4 Tweaker's `SteerPos` when enabled), plus the offset between the dash and the steering wheel in the cockpit view, scaled by [WheelScale](#WheelScale). That offset is GP4's own, or the difference between GP4 Tweaker's `CptDashPos` and `CptSteerPos` when those tweaks are enabled, for each car. The steering wheel turning and tilting does not move the dash. [DashPosition](#DashPosition) can set the dash position of each car instead.

The dash shows what the cockpit view shows when nothing is lit, together with the car's own displays and lights, the same ones listed for [UseCockpitWheel](#UseCockpitWheel): rev and flag lights, gear, water temperature, fuel laps, position, lap, lap time, speed, driver status, warning and pit lights, the difficulty LED and the opposition spread. The objects of the dash that GP4 does not know by name (see [Cockpit Objects](#Cockpit-Objects)), such as its body and panels, are always shown, as in the cockpit view. A dash object with the same name as one on the car's steering wheel is not used as a display, as in the cockpit view, where the steering wheel's one is used instead. The log lists, for every dash, how many objects of each display it has.

When the car's steering wheel has no `LCD` object and the dash has one, the dash's `LCD` object is shown, as in the cockpit view, and with [ShowLCD](#ShowLCD) the LCD text is drawn on it. The log lists, for every steering wheel and dash pair, which of the two the LCD is on.

Track shadows darken the dash the same way they darken the 3D external steering wheels: the lit objects are not darkened (see [Cockpit Objects](#Cockpit-Objects)). Unlike the cockpit view, where GP4 draws the objects it does not know by name a second time without the track shadow, the external dash darkens them as well.

The dash always uses GP4's own cockpit dash shader: [AdvancedCarShader](#AdvancedCarShader) only applies to the steering wheel.

### DashScale

Scale of the external dashes, applied to the whole mesh around its origin. When not set, or set to 0 or less, [WheelScale](#WheelScale) is used. It only resizes the dash: where the dash is placed does not change with it.

### DashPosition

When `DashPosition` is enabled, each car can set where its external dash is, with the `DashPosition` entry of its section in the [Ini](#Ini) file:

```ini
[ExternalCockpits1]
DashPosition = -0.006, 0.05, -0.005
```

`DashPosition` is the position of the dash in the cockpit view, in the same coordinates as GP4 Tweaker's `CptDashPos`; it replaces `CptDashPos` for the external dashes only, and the cockpit view does not change. Cars without an entry get GP4's own dash position, `-0.006, 0.05, -0.005`, which is also what every car has in the default file. The dash is then placed from the steering wheel as described in [UseCockpitDash](#UseCockpitDash), with GP4 Tweaker's `CptSteerPos` (or GP4's own steering wheel position) for the steering wheel. [DashScale](#DashScale) does not change the position. Used when [UseCockpitDash](#UseCockpitDash) is enabled.

### GlovesPosition

When `GlovesPosition` is enabled, each car can move GP4's gloves on its external steering wheel, flat or 3D, to match its own steering wheel. The front ends of the arms (the wrists) move with the gloves, while the shoulders stay where they are. The positions are read from the `GlovesPosition` entry of each car's section in the [Ini](#Ini) file:

```ini
[ExternalCockpits1]
GlovesPosition = 0.0, 0.0, 0.0
```

`GlovesPosition` is an offset in metres from GP4's own glove position, given for the right glove; the left glove gets the same offset mirrored: a positive `x` moves the gloves apart, a positive `y` moves them up and a positive `z` moves them forward, away from the driver. The offset turns with the steering wheel. Cars without an entry keep GP4's glove position.

### Ini

The INI file with the per-car positions of [GlovesPosition](#GlovesPosition) and [DashPosition](#DashPosition) (default `ExternalCockpits.ini`), located in the same folder as the main `GP4PP.ini` file. It is only read when `GlovesPosition` or `DashPosition` is enabled. It contains one section per car, named sequentially `ExternalCockpits1` to `ExternalCockpits22` (as `{driverindex}`). A car can leave out any entry, and then keeps its default. When the file cannot be opened, no car gets a position from it.

## CockpitSteeringWheels

Per-team or per-car steering wheel meshes in the cockpit view.

Each mesh is a full replacement for `cars\cockpits\cockpit_wheel.gp4`, so it can have its own shape, objects and textures. The mesh of the car being viewed is selected automatically, including when switching between cars. Displays, lights and buttons keep working for every object the mesh contains, using the same object names as the default mesh. Objects that are missing from a mesh are simply not shown.

The LCD text is drawn on the mesh's own `LCD` object, with the same layout and size it has on the default steering wheel, so it follows wherever the `LCD` object is placed in the mesh. The object name is not case sensitive (`LCD`, `lcd`). The log lists, for each steering wheel mesh, whether it has an `LCD` object. Steering wheels without an `LCD` object only show the LCD when [`AlwaysShow`](#AlwaysShow) is enabled, and the text positions can be changed per team, car or steering wheel with [CockpitLCD](#CockpitLCD).

The meshes are loaded together with the default cockpit meshes, once per file, and are released when returning to the menu.

The meshes use the same shader as the default cockpit steering wheel, so they follow the [AdvancedCarShader](#AdvancedCarShader) setting.

### AdvancedCarShader

When enabled, the unlit objects of the cockpit steering wheel use GP4's built-in advanced car shader (the same one used for cars and helmets), improving their appearance with better reflections and lighting effects. The unlit objects are `steering_wheel`, the objects in their off state (`*_off`) and every object GP4 does not know by name, such as grips, paddles, buttons and trim. The objects GP4 lights up (rev and flag lights, LEDs, gears, display digits and labels, aids, warning and pit lights, mirrors) and the `LCD` (or `LCD[0]`, `LCD[1]`...) objects, which GP4 lights up too, keep GP4's own cockpit shader. Object names are compared without case.

Track shadows, such as those of trees and bridges, darken the unlit objects drawn with the advanced car shader, while the lit objects are not darkened, as in GP4.

It applies to the default steering wheel as well as to the per-team and per-car ones, in the cockpit view and on the 3D external steering wheels (see [UseCockpitWheel](#UseCockpitWheel)). It does not need `PerTeam`, `PerDriver` or `FileName` to be set.

The advanced car shader does not support alpha-blending, so if the steering wheel mesh uses any alpha-blending textures on its unlit objects (for example, for cutouts or holes in the mesh), those parts appear fully opaque when this setting is enabled. It is intended to be used with full 3D steering wheel meshes that do not rely on alpha-blending. See [Transparency](#Transparency).

This setting supersedes `StWheelAdvancedCarShader` and `StWheelAdvancedCarShaderMainOnly` in `[Settings]`, which applied the advanced car shader to the whole steering wheel and are now ignored.

## CockpitDashes

Per-team or per-car dash meshes in the cockpit view.

Each mesh is a full replacement for `cars\cockpits\cockpit_dash.gp4`, and works the same way as the cockpit steering wheel meshes: it is selected automatically for the car being viewed, it is loaded once per file and released when returning to the menu, and it uses the same shader as the default cockpit dash.

Dashes and cockpit steering wheels are independent of each other, and can be per team or per car separately. Displays, lights and buttons keep working for every object the dash and steering wheel of the viewed car contain, using the same object names as the default meshes.

## CockpitLCD

Per-team, per-car or per-steering wheel positions of the LCD texts on the cockpit steering wheel. GP4 reads the position of every LCD text from `fonts\<language>.pos`, where `<language>` is the language GP4 runs in (`English`, `French`, `German`, `Spanish`, `Portuguese` or `Italian`). This section gives each team, car or steering wheel its own copy of that file. The LCD texts themselves and their size are always GP4's.

The files are placed in GP4's `fonts` folder, in a subfolder per team, car or steering wheel, with the same name and format as GP4's own file. They have to be on disk: like GP4's own `.pos` files, they are never read from `cars.wad`. The easiest way to make one is to copy GP4's own file and change the positions: only the entries that are in the file are moved, any entry left out keeps GP4's position.

| Setting | File |
|---|---|
| `PerTeam` | `fonts\{teamname}\{language}.pos` |
| `PerDriver` | `fonts\{teamname}_car{car}\{language}.pos` |
| `PerWheel` | `fonts\` followed by the folder of the [CockpitSteeringWheels](#CockpitSteeringWheels) file name |

`PerWheel` gives the LCD positions the same names the cockpit steering wheels use, so every steering wheel can have its own positions, shared by all the cars that use it. It supersedes `PerTeam` and `PerDriver`, and needs [CockpitSteeringWheels](#CockpitSteeringWheels) to be enabled. The folder of the steering wheel file name is used, without the `cockpits\` part when the steering wheels use `AutoName`, and without the extension when the steering wheel file name has no folder. Only cars whose own steering wheel was loaded use these positions; cars that ended up with the default steering wheel keep GP4's.

| [CockpitSteeringWheels](#CockpitSteeringWheels) | LCD positions with `PerWheel` |
|---|---|
| `AutoName`, `PerTeam` | `fonts\{teamname}\{language}.pos` |
| `AutoName`, `PerDriver` | `fonts\{teamname}_car{car}\{language}.pos` |
| `FileName = stwheels\\{teamname}_{car}\\cockpit_wheel.gp4` | `fonts\stwheels\{teamname}_{car}\{language}.pos` |

With `AutoName` disabled, `FileName` is relative to the `fonts` folder, and can use the `{language}` variable as well as the other [variables](#FileName). A file name without `{language}` is used for every language.

Example - Ferrari's LCD positions with `PerTeam` enabled, in English and Italian

```
fonts\ferrari\English.pos
fonts\ferrari\Italian.pos
```

The files are read once per session, the first time the LCD is drawn. The log lists, for every car, the file that was loaded or not found, and for every file how many positions it moved.

### AlwaysShow

When enabled, the LCD is also shown on steering wheels that have no `LCD` object, in the same place as on the default steering wheel: in the cockpit, on the 3D external steering wheels, and on the flat external steering wheels of cars whose cockpit steering wheel has none. When disabled (default), the LCD is only shown on steering wheels that have an `LCD` object.

### FontFile, FontFace, FontSize and FontWeight

The font of the LCD text, for all cars. By default, GP4 draws the LCD text with its own bitmap font, `digital.tga`, or with Arial when GP4's TrueType fonts option is enabled.

`FontFile` and `FontFace` set a custom TrueType font for the LCD text. `FontFile` is the name of the `.ttf` file, placed in GP4's `fonts` folder on disk (never in a WAD), and `FontFace` is the name of the font inside the file, as shown at the top of the Windows font viewer when the file is opened (not the file name). When both are set, the LCD text always uses this font, whether GP4's TrueType fonts option is enabled or not. The font is only made available to GP4, it is not installed in Windows. GP4's other texts keep their own fonts. If the file cannot be loaded, or Windows does not find `FontFace` in it, GP4's own font is used and the log says why.

`FontSize` and `FontWeight` are the size and weight of the TrueType LCD font: the custom one, or Arial when GP4's TrueType fonts option is enabled. They have no effect on `digital.tga`. `FontSize` is the size of the font, from 1 to 32 (GP4's default is 16). GP4 cannot build TrueType fonts larger than 23 without crashing: sizes from 24 to 32 also apply a fix to GP4's font builder, which then works for all of GP4's TrueType fonts. A font with very wide characters may still need a smaller size; `FontWeight` is its thickness, from 1 to 1000 (400 is normal, 700 is bold, GP4's default). Values outside these ranges are ignored and GP4's are used instead. GP4's defaults leave GP4's code untouched. To change the size of the text on the steering wheel, with any font, use [`Scale`](#Colour-Scale-Individual-and-Ini).

GP4 only draws the characters 0 to 255 of a font (the Western European ones). The LCD text positions were made for GP4's own font, so a custom font may need its own [positions](#CockpitLCD).

Example - A custom LCD font, slightly thinner than GP4's

```ini
[CockpitLCD]
FontFile = MyLcdFont.ttf
FontFace = My LCD Font
FontSize = 16
FontWeight = 400
```

### Colour, Scale, Individual and Ini

The colour and size of the LCD text work like the [visor colours](Visor-Settings.md), and do not need any of the settings above to be enabled. `Colour` is the LCD text colour, in `0-255 BGR` format, for all cars (unlike the visors, there is no alpha: GP4 draws the LCD text opaque). The default, `0, 0, 0`, is GP4's own black. `Scale` multiplies the size of the LCD text, for all cars: `1.0` (default) is GP4's own size, `0.8` is 20% smaller, `2.0` is twice as large. Values of 0 or less are ignored and `1.0` is used instead. The defaults leave GP4's code untouched.

When `Individual` is enabled, each car can have its own colour and scale, in the INI file named by `Ini` (default `LCD.ini`), located in the same folder as the main `GP4PP.ini` file. It contains one section per car, named sequentially `CockpitLCD1` to `CockpitLCD22` (as `{driverindex}`), each with its own `Colour` and `Scale` entries. Cars without an entry use `Colour` and `Scale` from the `CockpitLCD` section. The colour and scale are the ones of the car whose cockpit is viewed.

Example - Yellow, 20% smaller LCD text for the first Ferrari, GP4's own for all the other cars

```ini
[CockpitLCD]
Individual = true
Colour = 0, 0, 0
Scale = 1.0
Ini = LCD.ini
```

```ini
[CockpitLCD1]
Colour = 15, 236, 250
Scale = 0.8
```

## Textures used by a cockpit mesh

GP4 looks for the textures used by a `.gp4` mesh in the folder of the mesh itself, and loads each texture only once per full path. Two meshes in the same folder that use a texture with the same name therefore share that texture, and a mesh placed next to the default `cockpit_wheel.gp4` would show the default steering wheel textures wherever the names match.

For this reason, the default naming puts each mesh in its own subfolder, together with its textures. Meshes can then use the same texture names as the default mesh, and as each other, without conflicts.

Cockpit dashes use the same subfolders by default, so a team's or car's cockpit dash and steering wheel are kept together, and share any texture with the same name.

## Cockpit Objects

How GP4 uses the objects of the cockpit steering wheel and dash meshes, in the cockpit view and with [ExternalCockpits](#ExternalCockpits).

### Slots

GP4 knows 294 cockpit object names: the steering wheel itself (`steering_wheel`), every light, display digit and label, the aids, the mirrors and the `LCD`. Each name is a slot that GP4 turns on and off as the car runs. The first object with that name is used, with names compared without case; when the steering wheel and the dash both have an object with the same name, the steering wheel's is used. Objects GP4 does not know by name (grips, buttons, paddles, the dash body...), and the other objects with an already used name, are never turned on or off: they keep the visibility they have in the mesh file.

### Lit and unlit objects

GP4 lights up most slots: rev and flag lights, LEDs, gears, display digits and labels, aids, warning and pit lights, mirrors and the `LCD`. The parts of a split LCD (`LCD[0]`, `LCD[1]`...) are lit as well. Lit objects are never darkened by track shadows. The unlit objects are `steering_wheel`, the objects in their off state (`*_off`) and every object GP4 does not know by name; track shadows darken them.

### Transparency

How a texture's alpha channel is used depends on the shader of the object:

| Shader | Objects | Alpha |
|---|---|---|
| GP4's cockpit shader | every dash object; the lit steering wheel objects; every steering wheel object without [AdvancedCarShader](#AdvancedCarShader) | No alpha: opaque. On/off alpha: cut out where the alpha is below 50%. Gradual alpha: blended with what is behind |
| Advanced car shader | the unlit steering wheel objects with [AdvancedCarShader](#AdvancedCarShader) | Always opaque. The alpha sets how strongly the car reflection shows on the object instead |

The same rules apply in the cockpit view and with [ExternalCockpits](#ExternalCockpits).

## PerTeam and PerDriver

These settings only have an effect on the file names when [`AutoName`](#AutoName) is enabled.

* `PerTeam` gives each team its own steering wheel or dash, shared by both of its cars.
* `PerDriver` gives each car its own steering wheel or dash. As for the other assets, `PerDriver` supersedes `PerTeam`.

## AutoName

When enabled, the file names below are used, depending on `PerTeam` and `PerDriver`. When disabled, the name in `FileName` is used.

| Asset | `PerTeam` | `PerDriver` |
|---|---|---|
| External steering wheel texture | `stwheel_{teamname}.tga` | `stwheel_{teamname}_car{car}.tga` |
| Cockpit steering wheel mesh | `cockpits\{teamname}\cockpit_wheel.gp4` | `cockpits\{teamname}_car{car}\cockpit_wheel.gp4` |
| Cockpit dash mesh | `cockpits\{teamname}\cockpit_dash.gp4` | `cockpits\{teamname}_car{car}\cockpit_dash.gp4` |
| Cockpit LCD positions | `fonts\{teamname}\{language}.pos` | `fonts\{teamname}_car{car}\{language}.pos` |

Example - Ferrari's steering wheels and dash with `PerTeam` enabled in all sections

```
cars\stwheel_ferrari.tex
cars\cockpits\ferrari\cockpit_wheel.gp4
cars\cockpits\ferrari\cockpit_dash.gp4
cars\cockpits\ferrari\<textures used by the meshes>.tex
```

Example - Ferrari's steering wheels and dashes with `PerDriver` enabled in all sections

```
cars\stwheel_ferrari_car1.tex
cars\stwheel_ferrari_car2.tex
cars\cockpits\ferrari_car1\cockpit_wheel.gp4
cars\cockpits\ferrari_car1\cockpit_dash.gp4
cars\cockpits\ferrari_car1\<textures used by the meshes>.tex
cars\cockpits\ferrari_car2\cockpit_wheel.gp4
cars\cockpits\ferrari_car2\cockpit_dash.gp4
cars\cockpits\ferrari_car2\<textures used by the meshes>.tex
```

## FileName

Used when [`AutoName`](#AutoName) is disabled, this setting allows to specify a custom file name pattern, relative to the `cars` folder. When left empty, GP4's own steering wheel or dash is used. For the texture, GP4 always loads a `.tex` file: any extension (`.tga`, `.tex`) is replaced by `.tex`, and `.tex` is added when there is none. Mesh names have to include `.gp4`.

4 `{variables}` are available to use in the file names, enclosed in curly brackets:

* `{teamname}` - the team name, as used for the car meshes
* `{team}` - the team index, indexed 1 through 11
* `{car}` - indexed 1 and 2 for first and second car of the team
* `{driverindex}` - the car index, indexed 1 through 22

[CockpitLCD](#CockpitLCD) file names, relative to the `fonts` folder instead, can also use `{language}`, the language GP4 runs in (`English`, `French`, `German`, `Spanish`, `Portuguese` or `Italian`).

Whether a steering wheel or dash is per team or per car only depends on the variables used: a name with `{car}` or `{driverindex}` gives each car its own file, a name with only `{teamname}` or `{team}` is shared by both cars of a team.

`{driver}` (the driver number) is not available: the cockpit steering wheels and dashes are loaded before GP4 creates the cars, when the driver numbers are not known yet.

Subfolders can be included as part of the file name. Please note that the directory separator character has to be escaped and written as `\\`.

Example - Per-car steering wheels in a `stwheels` folder, one subfolder per car

```ini
[ExternalSteeringWheels]
AutoName = false
FileName = stwheels\\{teamname}_{car}\\stwheel.tga

[CockpitSteeringWheels]
AutoName = false
FileName = stwheels\\{teamname}_{car}\\cockpit_wheel.gp4
```

Ferrari's steering wheels will be loaded as follows

```
cars\stwheels\ferrari_1\stwheel.tex
cars\stwheels\ferrari_1\cockpit_wheel.gp4
cars\stwheels\ferrari_2\stwheel.tex
cars\stwheels\ferrari_2\cockpit_wheel.gp4
```

It is recommended to check the GPxPatch debug log for the file names being loaded: every car is listed with the file that was loaded, or with the file that was not found.

## Credits

Concept and reverse engineering from the ZaZ GP4 Tools proof of concept (Ronald Plukker).
