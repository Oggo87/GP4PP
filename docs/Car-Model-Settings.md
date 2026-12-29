# Car Model Settings

The `[CarModel]` section contains settings for the objects of the car models.

* [Retired Hidden Objects](#Retired-Hidden-Objects)

## Retired Hidden Objects

### RetiredHiddenObjects

This setting is a comma-separated list of names of objects of the car model that are hidden when the car retires, together with the helmet, the steering wheel, the gloves and the arms, which GP4 hides itself. Objects split in parts (`<name>[0]`, `<name>[1]`, ...) are hidden with all their parts. The names are not case-sensitive. Default is empty: no object is hidden, as in GP4.

The objects are hidden on every level of detail of the car model that has them. Cars whose model doesn't have one of the objects are noted in the GP4++ log.

Example - The driver's body, in its own object of the car models, hidden when the car retires

```ini
[CarModel]
RetiredHiddenObjects = z_driver
```

Example - Two objects hidden when the car retires

```ini
[CarModel]
RetiredHiddenObjects = z_cockpit_insert, z_seatbelts
```
