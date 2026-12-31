# Rear Light Settings

This section contains settings to control the behaviour of the rear light(s). All options can be combined as desired, and the rear light will transition seamlessly between the different states and the regular "off" state. These states are:

* [Wet Weather](#Wet-Weather)
* [Brake](#Brake)
* [Pit Limiter](#Pit-Limiter)
* [Charge ERS](#Charge-ERS)
* [Slow](#Slow)
* [Grid Neutral](#Grid-Neutral)

When more than one state is on, the light follows the first of them in this order: Slow, Grid Neutral, Brake, Pit Limiter, Charge ERS, Wet Weather.

The [Running Light](#Running-Light) keeps the rear light on at a lower intensity when none of these states is on. The [Intensity](#Intensity) settings control how bright the rear light and its glare are for each state, and the [Glare](#Glare) settings control the glow drawn around the rear light while it is on.

The default settings describe GP4's own rear light: on while the car's wheels are wet, and blinking in the pit lane while the pit lane speed limiter is on. With the default settings GP4's own rear light is used. As soon as any setting differs from the defaults, GP4++ controls the rear light entirely, following these settings only.

The blinking period is the time between the light turning on and turning off, so a period of 250ms gives 2 blinks per second (2Hz).

## Running Light

These settings add a running light: a rear light that is always on at a lower intensity, which the states above raise to their own intensity. Like a real running light, it usually doubles as the brake light.

The running light never blinks: while it is enabled, a blinking state alternates between its own [intensity](#Intensity) and the running light's, instead of between on and off.

### RunningLight

This setting enables the running light. The entry can be set to `true` / `false` or `1` / `0`. Default is `false`, as GP4 has no running light.

### RunningLightIntensity

This setting controls the intensity of the rear light and its glare while only the running light is on, as the other [intensities](#Intensity) do. Default is `0.3`. Values of 0 or less are ignored and `0.3` is used instead.

Example - Running light at 30% of GP4's intensity, doubling as the brake light at full intensity

```ini
[RearLight]
RunningLight = true
RunningLightIntensity = 0.3
Brake = true
BrakeIntensity = 1.0
```

## Wet Weather

These settings allow to control the behaviour of the rear light in case of wet weather.

### WetWeather

This setting enables the rear light to be turned on or off in case of wet track. The entry can be set to `true` / `false` or `1` / `0`.

The light turns on once the track under the car is wet enough, and off again once it dries. In GP4 the light stayed on for the rest of the session, even after the track had dried: GP4++ always fixes this, whatever the settings. Drying is slow, so the light can stay on for several minutes after the rain stops.

### WetWetherBlinking

This setting enables blinking of the rear light in case of wet weather. The entry can be set to `true` / `false` or `1` / `0`.

### WetWeatherPeriod

This setting controls the blinking period of the rear light in case of wet weather. The entry is specified in milliseconds.

Example - Rear light on in case of wet weather, blinking, with a period of 250ms (2Hz)

```ini
[RearLight]
WetWeather = true
WetWeatherBlinking = true
WetWeatherPeriod = 250
```

## Brake

These settings allow to control the behaviour of the rear light when braking. GP4 Tweaker's `RearLightBrake` tweak is overridden whenever GP4++ controls the rear light, see [GP4 Tweaker](#GP4-Tweaker).

### Brake

This setting enables the rear light to be turned on or off while braking. The entry can be set to `true` / `false` or `1` / `0`.

### BrakeThreshold

This setting controls the braking threshold (in percentage of maximum braking force) above which the rear light will turn on. The entry is specified as an integer value between 0 and 100.

Example - Rear light on when braking above 5% of maximum braking force

```ini
[RearLight]
Brake = true
BrakeThreshold = 5
```

## Pit Limiter

These settings allow to control the behaviour of the rear light when the pit lane speed limiter is active, for every car in the pit lane (parked cars excluded). When enabled alongside GP4 Tweaker's Pit Limiter tweak, GP4++ will detect the pit limiter status set by GP4 Tweaker for the player's car.

### PitLimiter

This setting enables the rear light to be turned on or off when the pit limiter is active. The entry can be set to `true` / `false` or `1` / `0`. Default is `true`, as in GP4.

### PitLimiterBlinking

This setting enables blinking of the rear light when the pit limiter is active. The entry can be set to `true` / `false` or `1` / `0`. Default is `true`, as in GP4.

### PitLimiterPeriod

This setting controls the blinking period of the rear light when the pit limiter is active. The entry is specified in milliseconds. Default is `67`, matching GP4's own blinking (4 frames on, 4 frames off at 60 fps, about 7.5Hz).

Example - Rear light on when pit limiter is active, blinking, with a period of 500ms (1Hz)

```ini
[RearLight]
PitLimiter = true
PitLimiterBlinking = true
PitLimiterPeriod = 500
```

## Charge ERS

These settings allow to control the behaviour of the rear light while simulating the charging of the ERS battery. ERS charging systems are very complex, so a simple simulation is used here, based on how GP4 drives the car: above 80 km/h, the car is charging while braking, below 75% throttle, slowing down, or flat out in top gear at the end of a long straight, once its speed stops rising. The light comes on once the car has been charging for a moment and stays on briefly after it stops, so it shows as steady periods into and through corners and at the end of long straights, roughly a third of a lap, rather than as short flickers.

### ChargeERS

This setting enables the rear light to be turned on or off while simulating the charging of the ERS battery. The entry can be set to `true` / `false` or `1` / `0`.

### ChargeERSBlinking

This setting enables blinking of the rear light while simulating the charging of the ERS battery. The entry can be set to `true` / `false` or `1` / `0`.

### ChargeERSPeriod

This setting controls the blinking period of the rear light while simulating the charging of the ERS battery. The entry is specified in milliseconds.

Example - Rear light on while simulating ERS charging, blinking, with a period of 500ms (1Hz)

```ini
[RearLight]
ChargeERS = true
ChargeERSBlinking = true
ChargeERSPeriod = 500
```

## Slow

These settings control the rear light while the car is slow on track: below `SlowSpeed`, forwards or in reverse, for example after a spin or stopped on the track. Cars in the pit lane or in the qualifying garage are not slow, nor are cars at the start of a race, from the start sound until 1.5 seconds after the lights go out.

### Slow

This setting enables the rear light to be turned on or off while the car is slow. The entry can be set to `true` / `false` or `1` / `0`. Default is `false`.

### SlowSpeed

This setting is the speed below which the car is slow, in km/h. Default is `20`. Values of 0 or less are ignored and `20` is used instead.

### SlowBlinking

This setting enables blinking of the rear light while the car is slow. The entry can be set to `true` / `false` or `1` / `0`. Default is `true`.

### SlowPeriod

This setting controls the blinking period of the rear light while the car is slow. The entry is specified in milliseconds. Default is `250`.

## Grid Neutral

These settings control the rear light while the car is in neutral on the grid at the start of a race, as the warning lights introduced in 2026: from the moment the car's engine starts (GP4 starts each car's engine at its own time after the start sound) until it engages first gear. GP4 keeps the AI cars in gear all along, so for them it is simulated: they engage first gear as the first red light comes on. Human cars engage it when their drivers do, at the latest when the lights go out. Cars starting from the pit lane don't show it.

### GridNeutral

This setting enables the rear light to be turned on or off while the car is in neutral on the grid. The entry can be set to `true` / `false` or `1` / `0`. Default is `false`.

### GridNeutralBlinking

This setting enables blinking of the rear light while the car is in neutral on the grid. The entry can be set to `true` / `false` or `1` / `0`. Default is `true`.

### GridNeutralPeriod

This setting controls the blinking period of the rear light while the car is in neutral on the grid. The entry is specified in milliseconds. Default is `250`.

Example - Rear light blinking while slow on track or in neutral on the grid

```ini
[RearLight]
Slow = true
SlowSpeed = 30
GridNeutral = true
```

## Intensity

### WetWeatherIntensity, BrakeIntensity, PitLimiterIntensity, ChargeERSIntensity, SlowIntensity, GridNeutralIntensity

These settings control the intensity of the rear light while it is on for each state, both of the light itself and of its [glare](#Glare): `1.0` (default) is GP4's own intensity, `0.5` is half as strong, `2.0` is twice as strong. Values of 0 or less are ignored and `1.0` is used instead.

The light itself cannot be brighter than in GP4, so values above `1.0` only make the glare stronger (up to fully opaque), while the light stays at GP4's full brightness. Values below `1.0` dim both.

Example - Half as strong in the wet, and a stronger glare when braking

```ini
[RearLight]
WetWeather = true
Brake = true
WetWeatherIntensity = 0.5
BrakeIntensity = 2.0
```

## Lamp Object

### LampObject

This setting is the name of the object of the car model that is lit as the rear light. When it is empty or `rear_light_on` (default), GP4's own `rear_light_on` object is used. With any other name, that object is shown, hidden, dimmed and damaged as GP4 does with `rear_light_on`, and stays bright at night; `rear_light_on` is then hidden, so models that have it don't show it always lit. The name is not case-sensitive.

A car whose model doesn't have the object has no lit rear light, only its glare, and this is noted in the GP4++ log for each such car. [GlareAutoPosition](#GlareAutoPosition) places the glare on the object, so for those cars it falls back to the glare positions.

> **Note:** GP4 draws a lit lamp only where its textures' alpha is at least 128 (half opaque): parts of the object whose texture has a lower alpha disappear while the lamp is lit, and only the rest of the object lights. This also applies to GP4's own `rear_light_on`. To light the whole object, give its textures an alpha of at least 128 wherever the lamp should show.

Example - The car models' `tail_lamp` object as the rear light

```ini
[RearLight]
LampObject = tail_lamp
```

## Light Sets

Besides the rear light, up to 4 more lights can be added to every car, each in its own `[RearLight.<Name>]` section, with `<Name>` any name that says what the light is for, for example `[RearLight.Mirror]`. Each set lights its own object of the car models, see [LampObject](#LampObject), following its own states.

A set takes the same settings as `[RearLight]`, with these differences:

* Every state is off unless enabled in the set's section, including `WetWeather` and `PitLimiter`, so a set does only what its section says
* `LampObject` has no default: when it is missing or empty, the set has no lamp
* `Ini` has no default: when it is missing or empty, the set has no per-car settings file
* A set has glares only where [GlareAutoPosition](#GlareAutoPosition) or [GlarePosition1 .. GlarePosition32](#GlarePosition1--GlarePosition32) place them, for all cars or in its per-car file: there is no glare at GP4's own point, so a set without them has no glare. With `GlareAutoPosition`, the glare is placed on the set's own lamp

Set names are not case-sensitive (`[RearLight.Mirror]` and `[RearLight.mirror]` are the same set) and are shown in lowercase in the GP4++ log. Sets are handled in alphabetical order; sections without a name (`[RearLight.]`) and sets after the 4th are ignored, and noted in the GP4++ log.

A set's lamp is shown with the body of the car and stays bright at night, like the rear light, but it isn't hidden when the rear of the car is damaged. The car's parts can be used as lamps too (for example `upper_rear_wing`): such a lamp goes with its part when the part is lost. Cars whose model doesn't have the set's object are noted in the GP4++ log. Objects that GP4 lights itself can't be used for sets: the rear light's own object (see [LampObject](#LampObject)), the `*_brakeglow` objects and the `z_cockpit_*` objects. They are ignored and noted in the GP4++ log.

Any set makes GP4++ control the rear light, even when the `[RearLight]` settings are the defaults.

Each set's glares have their own colour, size and intensities. Like GP4's own glare, they show only when the car is seen from behind unless [GlareFade](#GlareFade) is `false` for the set, and not once the rear of the car is damaged.

Example - A light on each wing mirror, on while braking, blinking in the wet and as a warning while slow on track or in neutral on the grid, with an amber glare on each

```ini
[RearLight.Mirror]
LampObject = mirror_light
Brake = true
Slow = true
GridNeutral = true
WetWeather = true
WetWeatherBlinking = true
WetWeatherPeriod = 125
GlareColour = 0, 160, 255
GlareSize = 0.5
GlareFade = false
GlarePosition1 = 0.4, 0.3, -0.6
GlarePosition2 = -0.4, 0.3, -0.6
```

## Glare

These settings control the glare, the glow GP4 draws around the rear light while it is on. GP4 makes the glare larger and stronger in fog and fades it with distance; these settings scale GP4's own values. The defaults are GP4's own glare.

### GlareColour

This setting controls the colour of the glare, in `0-255 BGR` format, like the visor and LCD colours. When it is empty (default), the glare has the colour of GP4's `brakeglow.tex` texture. When a colour is set, the texture only gives the glare its shape, so any colour can be used. GP4's own red is `0, 57, 255`.

### GlareSize

This setting multiplies the size of every glare: `1.0` (default) is GP4's own size, `0.5` is half as large, `2.0` is twice as large. Values of 0 or less are ignored and `1.0` is used instead. It can be overridden for each car and each glare, see [Glare Positions](#Glare-Positions).

### GlareFade

GP4 draws the glare only when the car is seen from behind, at full strength straight from behind and fading as the car turns side-on. When this setting is `true` (default), the glare fades as in GP4. When it is `false`, the glare is drawn at full strength from every direction, for lights that face sideways or forwards; parts of the car in front of the glare still hide it. The fade with distance stays.

The glare's intensity for each state is set by the [Intensity](#Intensity) settings.

Example - White glare, twice as large

```ini
[RearLight]
GlareColour = 255, 255, 255
GlareSize = 2.0
```

## Glare Positions

GP4 draws one glare per car, at a fixed point: in the middle of the car, 0.1 m below the car's origin and 2.27 m behind it. These settings place the glare on the rear light itself, or draw several glares per car, for cars whose `rear_light_on` object has more than one light. All the glares of a car share its colour, intensity and blinking; each glare can have its own size.

Positions can be set for all cars in the `[RearLight]` section, and for each car in the file set by `Ini` (`RearLights.ini` by default), in sections `[RearLight1]` to `[RearLight22]`, numbered in GP4's car order. Each car section takes its own `GlareSize`, and the same `GlareAutoPosition`, `GlarePosition1`, `GlarePosition2`... and `GlareSize1`, `GlareSize2`... settings.

For each car, the first of these that is set is used:

1. The car's `GlareAutoPosition = true`
2. The car's own `GlarePosition` entries
3. `GlareAutoPosition = true` in `[RearLight]`, unless the car sets `GlareAutoPosition = false`
4. The `GlarePosition` entries in `[RearLight]`
5. GP4's own glare

If an automatic position cannot be used, because the car has no `rear_light_on` object, the next setting in the list is used.

### GlareSize (per car)

In a car's section, `GlareSize` sets the size of that car's glares, instead of the one in `[RearLight]`: the automatic glare, GP4's own glare, and the positions without their own size.

### GlareAutoPosition

When `true`, one glare is drawn on the centre of the car's `rear_light_on` object. `false` (default) leaves the glare where the other settings put it.

### GlarePosition1 .. GlarePosition32

Each entry adds a glare at `x, y, z`, in metres, in the car's own space: x across the car, y up, z forward (negative values are behind the car's origin). GP4's own glare is at `0, -0.1, -2.27`. Up to 32 entries per car. The list ends at the first missing or empty number, so later entries are ignored, and an entry that isn't 3 numbers is skipped. Both are noted in the GP4++ log.

### GlareSize1 .. GlareSize32

Each entry sets the size of the glare at the `GlarePosition` with the same number, as a multiplier of GP4's size like [GlareSize](#GlareSize). The positions set how many glares there are: a size without its position is ignored. A glare without its own size uses the car's `GlareSize`, else the one in `[RearLight]`.

A size belongs to the positions in its own section: a car using the positions in `[RearLight]` uses the sizes there too.

For each glare, the first of these that is set is used:

1. The `GlareSize` with the glare's number, in the section its position comes from
2. The car's `GlareSize`
3. `GlareSize` in `[RearLight]`
4. GP4's own size

Values of 0 or less, or that aren't numbers, are noted in the GP4++ log and the next one in the list is used.

### Ini

This setting is the name of the file with the per-car settings, in the GP4++ folder.

Example - Two glares for every car, the right one larger; for car 3, smaller glares; for car 5, one glare on the rear light, twice as large

```ini
[RearLight]
GlarePosition1 = -0.25, 0.3, -2.1
GlarePosition2 = 0.25, 0.3, -2.1
GlareSize2 = 1.5
Ini = RearLights.ini
```

```ini
; RearLights.ini
[RearLight3]
GlareSize = 0.7

[RearLight5]
GlareSize = 2.0
GlareAutoPosition = true
```

Car 3 has both glares at `0.7`, except the right one, which keeps its own `1.5`.

## GP4 Tweaker

GP4 Tweaker's rear light tweaks change the same parts of GP4 as these settings, so GP4++ overrides them where it controls the rear light, and logs it:

* When GP4++ controls the rear light (any setting differs from the defaults), GP4 Tweaker's braking light (`RearLightBrake`, and the braking part of `AmbientPos`) is removed, from the rear light and from its glare. The rear light and its glare follow the [Brake](#Brake) settings instead.
* When any [Glare](#Glare), [Glare Positions](#Glare-Positions) or [Intensity](#Intensity) setting is used, GP4 Tweaker's ambient lights (`AmbientPos`: positions, number of lights, transparency and size from its `rearlight.ini`) are removed. [Glare Positions](#Glare-Positions) set the glares instead, the [Intensity](#Intensity) settings their transparency.

> **Note:** With the default settings, GP4 Tweaker's rear light tweaks work as they do without GP4++. [OverrideBrakeLight](Tweaker-Settings.md#Override-Brake-Light) is only needed in that case.
