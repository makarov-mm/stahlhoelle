# Verhängnis

Verhängnis is a first-person shooter for Windows, written in C++ with Vulkan hardware ray tracing. The campaign has nine levels, 118 sectors and 383 enemies. Find the level key, defeat the marked portal guard detail and step into the active rift. Equipment carries over to the next level. The portal remains sealed if a guard follows you out of its room.

## Building and running

Install Visual Studio 2026 with Desktop development with C++, the v145 toolset and the Windows SDK. Install the Vulkan SDK and set `VULKAN_SDK` to its root. The project selects the latest C++ language mode supported by the installed compiler.

Open `Verhaengnis.slnx` and select **Release | x64**, or use Developer PowerShell:

```powershell
msbuild .\Verhaengnis.slnx /m /p:Configuration=Release /p:Platform=x64
.\bin\Release\Verhaengnis.exe
```

The build compiles and validates six SPIR-V shaders and copies the assets. To distribute the game, copy the complete Release folder including its asset licences. Running the game requires Windows x64, a Vulkan 1.3 driver and a GPU supporting hardware ray tracing.

## Playing

| Control | Action |
| --- | --- |
| WASD, Shift, Space | Move, run, jump |
| W/S facing a ladder | Climb or descend |
| Mouse, left button | Aim and attack |
| 1–8 | Axe, shotgun, double shotgun, nailgun, super nailgun, grenade launcher, rocket launcher, thunderbolt |
| E near a terminal | Switch between status and diagnostics |
| F1, F2, F3, F4 | Controls, Live RT / Path Trace, HUD, frame rate |
| M, F11 or Alt+Enter | Mute, toggle full screen |
| Esc, arrows, Enter | Menu, select, confirm |
| R | Restart after confirmation |

The axe uses no ammunition. Weapon caches offer previously introduced guns again. Check high galleries for armour and a 30-second invulnerability ward. Ladders and freight lifts give access to upper platforms. The translucent isometric map shows visited sectors, the player's heading and door status. The portal approach shows the number of surviving guards. See the [campaign guide](docs/guide.md) for keys and weapon introductions.

## Checkpoints

The game saves on sector changes, at 15-second intervals and on normal exit. The slot includes position, movement, keys, doors, equipment, pickups, defeated enemies, elapsed time and remaining protection. Surviving enemies resume at their posts. Loose bodies and short-lived visual effects reset on loading. Saves and the previous backup are in `%LOCALAPPDATA%\Verhaengnis`. Set `VERHAENGNIS_SAVE_DIR` to use a separate profile. The loader also accepts version 7 checkpoints.

## Checking a build

```powershell
.\bin\Release\Verhaengnis.exe --check-campaign
.\bin\Release\Verhaengnis.exe --capture archive.bmp --level 8 --frames 8
.\bin\Release\Verhaengnis.exe --capture citadel.bmp --level 9 --pt --clean --frames 32
```

The campaign check uses the built level geometry and navigation grid. It checks access to the key before doors unlock, the route to each exit, the last guard, weapon availability, save recovery, lift travel, blood transfer and blast scale. Live play advances combat in both rendering modes. A path-traced capture holds the scene still after the first frame to accumulate light samples. The capture mode takes a level number from 1 to 9, renders a BMP and leaves the save slot alone.

## Code and assets

- `src/Level.h` defines sector bounds and the door graph. `src/levels/` contains per-level populations, supplies and the new architecture. `src/CampaignRooms.cpp` builds the shared room pieces. The original six regions keep their hand-built scenery in their existing source files.
- `src/Station.cpp`, `Garrison.cpp` and `Player.cpp` handle combat, AI and movement. Simulation runs at 120 Hz. Crates and barrels use the C++ contact solver from Promzona. Lifts move the visible platform and its collider together.
- `src/Effects.cpp` and `Blood.cpp` handle explosions, droplets, stains and footprints. A single fixed pool holds the last 64 stains and footprints. Marks attached to props follow their motion.
- `src/Renderer.cpp` and `shaders/` implement Live RT and accumulating Path Trace. Animation frames share meshes across actors. The renderer selects the current picture of visible actors. MDL skins are enlarged with Scale2x and shaded with normal relief. See `src/Model.cpp` and `src/Skin.cpp`.
- Models, recorded sounds, all ten music tracks and selected wall textures come from LibreQuake. The imported panels retain the original PNG files. The sources include all fifteen base-game enemy models, including Rotfish in the intake channel and the two large guardians in the Archive and Citadel. The game also includes all eight standard player weapons. See [asset credits](assets/LibreQuake-CREDITS.txt) and [licence](assets/LibreQuake-COPYING.txt).
