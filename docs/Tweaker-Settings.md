# Tweaker Settings

This section contains entries that affect GP4 Tweaker's behaviour and features. Currently, there is only one entry for overriding the brake light behaviour.

```ini
[Tweaker]
OverrideBrakeLight = false
```

## Override Brake Light

When using GP4 Tweaker, in order for the `RearAmbientLight` tweak to work, the `RearLightBrake` tweak also needs to be enabled. Whether a bug of GP4 Tweaker or an intended behaviour at the time, there are situations, like in current F1 cars, where multiple ambient lights might be desired without necessarily having them all behave like brake lights as well.

`OverrideBrakeLight` allows to decouple the brake light behaviour from the rear ambient light, when set to `true`/`1`, by restorting the original GP4 behaviour of the rear ambient light.

This is a legacy setting. When GP4++ controls the rear light (any [Rear Light Settings](Rear-Light-Settings.md) differ from the defaults), GP4 Tweaker's rear light tweaks are overridden automatically, see [GP4 Tweaker](Rear-Light-Settings.md#GP4-Tweaker). `OverrideBrakeLight` only matters with the default rear light settings, to get GP4's own rear light glare back while GP4 Tweaker's tweaks are enabled.
