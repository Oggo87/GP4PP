# Rear Light Settings

This section contains settings to control the behaviour of the rear light(s). All options can be combined as desired, and the rear light will transition seamlessly between the different states and the regular "off" state. These states are:

* [Wet Weather](#Wet-Weather)
* [Brake](#Brake)
* [Pit Limiter](#Pit-Limiter)
* [Charge ERS](#Charge-ERS)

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

These settings allow to control the behaviour of the rear light when braking. When enabled alongside GP4 Tweaker's Rear Light Brake tweak, the two will work in conjunction. It is recommended to disable Rear Light Brake in GP4 Tweaker when using this feature.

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

## Intensity

### WetWeatherIntensity, BrakeIntensity, PitLimiterIntensity, ChargeERSIntensity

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

## Glare

These settings control the glare, the glow GP4 draws around the rear light while it is on. GP4 makes the glare larger and stronger in fog and fades it with distance; these settings scale GP4's own values. The defaults are GP4's own glare.

### GlareColour

This setting controls the colour of the glare, in `0-255 BGR` format, like the visor and LCD colours. When it is empty (default), the glare has the colour of GP4's `brakeglow.tex` texture. When a colour is set, the texture only gives the glare its shape, so any colour can be used. GP4's own red is `0, 57, 255`.

### GlareSize

This setting multiplies the size of the glare: `1.0` (default) is GP4's own size, `0.5` is half as large, `2.0` is twice as large. Values of 0 or less are ignored and `1.0` is used instead.

The glare's intensity for each state is set by the [Intensity](#Intensity) settings.

Example - White glare, twice as large

```ini
[RearLight]
GlareColour = 255, 255, 255
GlareSize = 2.0
```
