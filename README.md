# Verhängnis

Verhängnis is a first-person shooter for Windows, written in C++ with Vulkan hardware ray tracing. The campaign has nine levels, 308 rooms and 510 enemies. Find the level key, defeat the marked portal guard detail and step into the active rift. Equipment carries over to the next level. New Game offers Easy, Normal, Hard and Hell. New Game generates the floor plan of every level. Familiar entrances lead into a new network of rooms, branches and shortcuts. L-shaped halls, T-shaped galleries and rooms with side alcoves share an open floor across their sections. Each has one room ID and one outline on the map. The generator places the key on the accessible side of the guard hall and moves the portal with its chamber. The portal remains sealed if a guard follows you out of its room.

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

The axe uses no ammunition. Weapon caches offer missed guns. As soon as you acquire one, its other pickups disappear. Check high galleries for armour and a 30-second invulnerability ward. Freight lifts stop at both landings for three seconds. Transfer docks have a ladder to the boarding deck, a horizontal platform and a ward on the opposite deck. Ice formations and mineral relics shatter under fire. Rotfish patrol the intake and the new treatment pools. The translucent isometric map shows visited sectors, the player's heading and door status. The portal approach shows the number of surviving guards. See the [campaign guide](docs/guide.md) for keys and weapon introductions.

## Checkpoints

The game saves on sector changes, at 15-second intervals and on normal exit. The version 11 slot records the generator version, seed, generation decisions and difficulty, actor positions and AI, projectiles, inventory, partial ammo boxes, doors, platforms, loose and broken props, particle effects and the player. Loading reconstructs the saved layout before applying the snapshot. Saves and their previous backup live in `%LOCALAPPDATA%\Verhaengnis`. Set `VERHAENGNIS_SAVE_DIR` to use a separate profile. Version 10 saves retain their rectangular rooms. Version 9 saves resume on their original wing layouts, including after saving again. Versions 7 and 8 migrate onto the wing campaign at Normal difficulty.

## Checking a build

```powershell
.\bin\Release\Verhaengnis.exe --check-campaign --seed 173
.\bin\Release\Verhaengnis.exe --capture archive.bmp --level 8 --frames 8
.\bin\Release\Verhaengnis.exe --capture citadel.bmp --level 9 --pt --clean --frames 32
```

The campaign check uses the built level geometry and navigation grid. It checks access to the key before doors unlock, the route to each exit, the last guard, weapon availability, save recovery, lift travel, blood transfer and blast scale. Live play advances combat in both rendering modes. A path-traced capture holds the scene still after the first frame to accumulate light samples. The capture mode takes a level number from 1 to 9, renders a BMP and leaves the save slot alone.

## Code and assets

- `src/WholeCampaign.cpp` builds the floor plans, door graphs, key routes and encounters for new games. `src/CampaignRooms.cpp` builds the room interiors. The level files supply themed scenery, enemy rosters and equipment. `src/Level.h` and `src/Expedition.cpp` retain the original sectors and wing generator for existing checkpoints.
- `src/Station.cpp`, `Garrison.cpp` and `Player.cpp` handle combat, AI and movement. Simulation runs at 120 Hz. Crates and barrels use the C++ contact solver from Promzona. Lifts move the visible platform and its collider together.
- `src/Effects.cpp` and `Blood.cpp` handle explosions, droplets, stains and footprints. A single fixed pool holds the last 64 stains and footprints. Marks attached to props follow their motion.
- `src/Renderer.cpp` and `shaders/` implement Live RT and accumulating Path Trace. Animation frames share meshes across actors. The renderer selects the current picture of visible actors. MDL skins are enlarged with Scale2x and shaded with normal relief. See `src/Model.cpp` and `src/Skin.cpp`.
- Models, recorded sounds, all ten music tracks and selected wall textures come from LibreQuake. The imported panels retain the original PNG files. The sources include all fifteen base-game enemy models, including Rotfish in the intake channel and the two large guardians in the Archive and Citadel. The game also includes all eight standard player weapons. See [asset credits](assets/LibreQuake-CREDITS.txt) and [licence](assets/LibreQuake-COPYING.txt).
