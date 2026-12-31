# Pitcrew Settings

This section contains entries to enable high resolution pitcrew meshes and per-team pitcrew meshes, and to improve how pitcrews and their props are drawn.

```ini
[Pitcrews]
HiResMeshes = false
IndividualTextures = false
IndividualMeshes = false
CustomD3DBufferSize = 0x400000
AllCrews = false
SceneAmbient = false
PropTextureMipmaps = false
```
## Hi-Resolution Meshes

This setting allows to enable loading high resolution pitcrew meshes, overcoming the original GP4 limitation of 400 vertices per pitcrew mesh. The entry can be set to `true` / `false` or `1` / `0`.

## Individual Textures

This setting allows to enable per-driver textures (***for engineers only***).  The entry can be set to `true` / `false` or `1` / `0`.

> **Note:** When enabled, the `animsetup.set` and `animsetupmonaco.set` files located in the `qualifying` folder of `anim.wad` need to be modified to include 23 entries for the textures, one per driver, instead of the original one per team, plus the Marshall texture. If the file has fewer entries, GP4's per-team textures are used.

The entries follow GP4's pitcrew slots: one per car (22) in the `qualifying` folder, one per team (11) in the `race` folder, independently of the number of cars.

Example - Original vs Modified `animsetup.set` and `animsetupmonaco.set` for the `qualifying` folder

<table>
<tr>
<th>Original</th>
<th>Modified</th>
</tr>
<tr>
<td>

```
12
skins\engin_ferrari.tga
skins\engin_mclaren.tga
skins\engin_williams.tga
skins\engin_benetton.tga
skins\engin_bar.tga
skins\engin_jordan.tga
skins\engin_arrows.tga
skins\engin_sauber.tga
skins\engin_jaguar.tga
skins\engin_minardi.tga
skins\engin_prost.tga
skins\Marshall.tga
```
</td>
<td>

```
23
skins\engin_ferrari_1.tga
skins\engin_ferrari_2.tga
skins\engin_mclaren_1.tga
skins\engin_mclaren_2.tga
skins\engin_williams_1.tga
skins\engin_williams_2.tga
skins\engin_benetton_1.tga
skins\engin_benetton_2.tga
skins\engin_bar_1.tga
skins\engin_bar_2.tga
skins\engin_jordan_1.tga
skins\engin_jordan_2.tga
skins\engin_arrows_1.tga
skins\engin_arrows_2.tga
skins\engin_sauber_1.tga
skins\engin_sauber_2.tga
skins\engin_jaguar_1.tga
skins\engin_jaguar_2.tga
skins\engin_minardi_1.tga
skins\engin_minardi_2.tga
skins\engin_prost_1.tga
skins\engin_prost_2.tga
skins\Marshall.tga
```
</td>
</tr>
</table>

## Individual Meshes

This setting allow to enable loading per-team pitcrew meshes. The entry can be set to `true` / `false` or `1` / `0`.

> **Note:** When enabled, all `animsetup.set` and `animsetupmonaco.set` files, located in both the `qualifying` and `race` folders of `anim.wad`, need to be modified to include 12 entries for the meshes, one per team, instead of the original single entry for all teams, plus the Marshall mesh. If the files have fewer entries, GP4's own meshes are used for the teams and the Marshall that are missing.

The entries follow GP4's pitcrew slots: one per car (22) in the `qualifying` folder, one per team (11) in the `race` folder, independently of the number of cars.

Example - Original vs Modified `animsetup.set` and `animsetupmonaco.set` for the `qualifying` folder

<table>
<tr>
<th>Original</th>
<th>Modified</th>
</tr>
<tr>
<td>

```
2
Engineer.mdb
Marshall.mdb
2
EngineerLo.mdb
MarshallLo.mdb
```
</td>
<td>

```
12
Engineer_Ferrari.mdb
Engineer_Mclaren.mdb
Engineer_Williams.mdb
Engineer_Benetton.mdb
Engineer_Bar.mdb
Engineer_Jordan.mdb
Engineer_Arrows.mdb
Engineer_Sauber.mdb
Engineer_Jaguar.mdb
Engineer_Minardi.mdb
Engineer_Prost.mdb
Marshall.mdb
12
Engineer_FerrariLo.mdb
Engineer_MclarenLo.mdb
Engineer_WilliamsLo.mdb
Engineer_BenettonLo.mdb
Engineer_BarLo.mdb
Engineer_JordanLo.mdb
Engineer_ArrowsLo.mdb
Engineer_SauberLo.mdb
Engineer_JaguarLo.mdb
Engineer_MinardiLo.mdb
Engineer_ProstLo.mdb
MarshallLo.mdb
```
</td>
</tr>
</table>

## Custom D3D Buffer Size

This setting allows to specify a custom size (in either decimal or hexadecimal format) for the Direct3D buffer used to load pitcrew meshes. By default, GP4 uses a 0x4000 (16384 bytes) buffer, which works fine for the original low-poly pitcrew meshes, but not enough for high resolution pitcrew meshes. Some instability issues may arise if the buffer size is too large, hence the default setting in `GP4PP.ini` is set to 0x400000 (4 megabytes), which should be enough for most high resolution pitcrew meshes. Values below GP4's default of 0x4000 are raised to 0x4000. If `HiResMeshes` is set to `false`, this setting is ignored and GP4's default buffer size is used.

## All Crews

This setting allows to draw every pitcrew in the main view, all of them in high resolution and fully animated. At its highest detail setting, GP4 draws at most 11 pitcrews, only 3 of them in high resolution and 5 fully animated, so outside the race, where there is one pitcrew per car, half of the garages are empty. GP4's draw and high resolution distances for the selected detail level still apply, so far away pitcrews keep the low resolution meshes. Mirrors and video walls keep GP4's limits. As pitcrews are animated by the CPU, drawing all of them takes more CPU time. The entry can be set to `true` / `false` or `1` / `0`.

## Scene Ambient

This setting allows the pitcrews to follow the weather. GP4 lights them with a fixed ambient light, so they look as bright under heavy clouds or rain as in full sun. When enabled, their ambient light follows the scene's, as for the cars and the props: in full sun they look as in GP4, and they get darker with clouds, fog and rain. The entry can be set to `true` / `false` or `1` / `0`.

## Prop Texture Mipmaps

This setting allows to load the pit props textures (tyres, jacks, refuelling rig, lollipop, the marshal flags) with mipmaps, as GP4 does with all other textures, so they no longer shimmer in the distance. The entry can be set to `true` / `false` or `1` / `0`.
