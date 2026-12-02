# Verhängnis

Verhängnis is a first-person shooter in C++ and Vulkan with hardware ray tracing. The base has twelve sectors that you can walk, jump and climb through. Doors open by themselves when the player or an enemy chasing him comes up to them.

The game starts with a menu: **New game**, **Load game**, **About**, **Quit**. The arrow keys choose a row and Enter confirms; Esc during play returns to the menu, where **Resume** appears.

The game has six levels. On the base you have to find the key card on the command dais and reach the portal in the Gateway sector. Without the card both hangar doors and the Gateway door are locked; their lamps are red. When the player enters the portal the picture fades and LEVEL COMPLETE appears with the score and the time; Enter carries you to the second level with the same equipment. The second level is an old foundry: the silver key lies in the mine behind the depot, and it opens the stables, through which the way leads to the portal in the crypt, and the short way from the mine to the boiler house. The third is a temple: the gold key lies in the tomb behind the treasury and opens the fire pit; from there the way leads through the catacombs and the library to the portal in the sanctum. The main door of the sanctum in the Hall of Pillars is walled up. Then come the glacier, the orbital station and the inferno; each level has its own key, without which the way to the portal is closed.

After the last portal a final screen appears with the time, enemies killed, items found, shots fired, damage taken and the health left over for the whole game. Enter returns to the menu.

A killed enemy (except the dog) leaves a backpack with ammunition. If there is no ammunition left for any weapon, one shotgun shell appears every 2.5 seconds.

The base holds 32 enemies of eight kinds. While the player has not been noticed they stand still or walk a route. Once they notice him they follow him by the shortest way through the sectors and doors. They cannot climb the stairs to the mezzanine or the tower, and they do not go down into the moat.

| Enemy | Health | Attack |
| --- | --- | --- |
| Enforcer | 80 | A burst of two laser bolts of 12 each (19 m/s, you can dodge behind cover) |
| Soldier | 30 | A shot for 7, the bolt flies at 34 m/s |
| Dog | 25 | A bite for 8 at point-blank range |
| Knight | 75 | A sword blow for 14 at point-blank range |
| Ogre | 200 | A grenade in an arc: an explosion for 35 within 3 m |
| Fiend | 180 | Fast, a blow for 22 at point-blank range |
| Hell knight | 160 | Two bolts of 10 each (16 m/s) |
| Shambler | 450 | Two lightning discharges of 18 each (60 m/s). Guards the portal |

The player has 100 health and a shotgun; the other weapons have to be found. Armour takes 60 % of the damage.

| Key | Weapon | Where it lies | Notes |
| --- | --- | --- | --- |
| 1 | Shotgun | From the start | 28 damage |
| 2 | Double-barrelled shotgun | Loading Bay mezzanine | Two shots of 30, two shells |
| 3 | Nailgun | Armory cage | 9 damage, 10 shots per second |
| 4 | Super nailgun | Laboratory | 18 damage, two nails per shot |
| 5 | Grenade launcher | Hangar | The grenade bounces off walls and explodes after 2.5 s or on hitting an enemy |
| 6 | Rocket launcher | Generator Hall | Explosion of 110 within 4.5 m, the shooter takes half |
| 7 | Thunderbolt | Pump Station | An arc of 22 m, 30 damage ten times per second, uses up batteries |

All the weapons found are shown along the top of the screen: the key, an icon and the number of charges. The weapon in hand is outlined in gold; a weapon without charges is grey and cannot be selected. When the charges in hand run out, the player automatically takes the nearest weaker weapon with charges, or, if there is none, a stronger one.

When the player is killed the picture fades to red, YOU ARE DEAD appears, and Enter returns to the menu.

The player has a body (`player.mdl` from LibreQuake): the camera does not see it, but mirrors and polished floors reflect it, and it stands or runs along with the player. There are mirrors in the barracks, the laboratory and the temple antechamber. The weapon in hand, on the contrary, is seen only by the camera.

## The foundry

Ten sectors of brick, wood and rusty iron around a cobbled yard under an evening sky; 44 enemies, a shambler at the portal.

| Sector | What is inside |
| --- | --- |
| Cellar | A brick cellar with barrels; the portal brings you out here |
| Warehouse | Plank floor, wooden posts, stacks of crates |
| Courtyard | A yard with a well, a cart and lanterns, open sky |
| Foundry | Two furnaces, a trough of molten metal, a ladle on a crane |
| Workshop | Workbenches, machine tools, plastered walls |
| Boiler House | Two boilers, copper pipes, coal |
| Rail Yard | Two tracks, wagons, a water tower, coal |
| Coal Mine | A low working face with props and pillars of rock; the silver key is in the far corner |
| Stables | Stalls, carts, a drinking trough; opens with the key, the way into the crypt starts here |
| Crypt | The portal on a dais. The end of the level |

The materials of the level are procedural, with no texture files (`shaders/surfaces.glsl`): brick, planks, riveted rusty sheet, cobbles and plaster are computed from world coordinates as height and colour. The height tilts the normal (bump mapping; the step grows with distance so that far walls do not shimmer), darkens the seams and sets the gloss: each material has its own highlight width, the worn tops of the cobbles and the varnish on the planks shine, rust and brick do not. The lighting is the same traced shadows and reflected light as on the base; the light comes from lanterns, the fire of the furnaces and the molten metal.

## The temple

Nine sectors of sandstone and marble; 38 enemies, shamblers in the tomb and in the sanctum.

| Sector | What is inside |
| --- | --- |
| Antechamber | Stone guardians with golden heads; the portal brings you out here |
| Hall of Pillars | Two rows of marble columns, a red carpet, braziers |
| Atrium | Open sky, mossy walls, a glowing pool |
| Fire Pit | A pit of lava and a stone bridge to the altar with an idol. Lava takes 12 health every 0.3 s |
| Treasury | Heaps of gold, chests, vases; the door to the tomb |
| Tomb of Kings | Sarcophagi in two rows, the gold key on the dais by the far wall |
| Catacombs | A low crypt, two walls divide it into a passage with three turns |
| Library | Six bookcases, tables, a golden globe; the door to the sanctum |
| Sanctum | The portal on a dais. The end of the level |

The materials are procedural too: sandstone is dressed blocks with layers and a carved band in every fifth course, marble is polished slabs with veins (laid chequerwise on the floor, reflecting the hall), mossy masonry, lava with a drifting crust. The light comes from the braziers, the lava and the pool.

## The glacier

Seven sectors of a polar station under the northern lights; 29 enemies. Snow and ice are new procedural materials: snow with blue shadows in the hollows and sparkles on the crust, cracked ice that reflects the hall.

| Sector | What is inside |
| --- | --- |
| Landing | An ice grotto; the portal brings you out here |
| Ice Field | Open sky, ice blocks, a snow vehicle, an antenna mast |
| Radio Hut | Equipment racks, a stove, bunks |
| Ice Cave | Columns and icicles, a glowing frozen lake |
| Crevasse | A crevasse with icy water (it burns like lava), a plank bridge; the key card is beyond it |
| Drill Hall | A drilling rig, cores on racks, a generator; opens with the card |
| Ice Vault | The portal on a dais. The end of the level |

## The orbital station

Seven sectors of white panels with strips of blue light and windows onto the planet and the stars; 29 enemies.

| Sector | What is inside |
| --- | --- |
| Airlock | Cabinets of spacesuits, a window; the portal brings you out here |
| Concourse | Columns with light strips, two windows onto the planet, an information desk |
| Hydroponics | Beds under violet lamps, tanks of nutrient solution |
| Cryo Bay | Capsules along three walls, some of them dark |
| Observatory | A telescope on a dais in front of a wall-sized window; the key card is here |
| Engine Room | Two engines with glowing rings; opens with the card |
| Jump Gate | The portal on a dais. The end of the level |

## The inferno

Seven sectors of basalt with fire smouldering in its seams, under a sky of smoke; 41 enemies, two shamblers in the throne room. Basalt and flesh are procedural materials too.

| Sector | What is inside |
| --- | --- |
| Threshold | The portal brings you out here |
| Burning Plain | A river of lava from wall to wall, two stone slabs across it, cages on chains |
| Flesh Pits | Walls and floor of flesh, veins up to the ceiling, wells |
| Forge of Souls | A crucible of lava, an anvil on a bridge, furnaces; the gold key is here |
| Cathedral | Two rows of columns, benches, an altar, burning windows; opens with the key |
| Ossuary | Shelves of skulls; a stock of ammunition and armour |
| Throne | A throne of bone behind the last portal. The end of the game |

## Physics

Barrels and loose crates are rigid bodies: the player and the enemies push them as they walk, a shot moves and turns them, an explosion scatters them, and walls and other objects stop them. Movement across the floor is computed by the `ContactWorld` contact solver from the previous game (circles and rotated rectangles, impulses with friction, resting bodies falling asleep); a fall from the edge of a platform is computed separately. Grenades, debris and sparks fly on ballistic paths and bounce off the level.

Red fuel barrels explode after two hits from the shotgun (50 damage): up to 90 damage to everything within 4 m, the player and the neighbouring barrels included, which detonate in a chain. Olive barrels are empty.

An explosion is a core and six puffs of fire that spread out, rise and darken to smoke, plus sparks, debris, a flash of light, a scorch mark on the floor and a jolt of the camera. A puff is a sphere with a noise material: the shader computes the glow and the transparency by stage (from white heat to thin smoke), and the ray carries on through it. A rocket trails smoke.

## Plan of the base

![Plan of the twelve sectors: doors are marked in orange, north is up](docs/base-plan.png)

| No. | Sector | Size, m | What is inside |
| --- | --- | --- | --- |
| 01 | Intake | 22 × 37 | A flooded channel between two galleries and a turbine. The start |
| 02 | Loading Bay | 32 × 34 | Stacks of crates, a loading dock with steps, a mezzanine with a staircase, a gantry crane |
| 03 | Reactor Core | 36 × 36 | A reactor on an island in the middle of a water moat, four bridges, a gallery with two flights of stairs |
| 04 | Command Deck | 32 × 26 | The command dais, operator consoles, armoured glass, a window onto the planet |
| 05 | Armory | 36 × 28 | Weapon racks, a cage, a storage platform, a three-lane shooting range |
| 06 | Hangar | 34 × 30 | A landing ship on a pad, fuel tanks, containers, a control tower |
| 07 | Barracks | 28 × 26 | A dormitory with bunk beds and tables behind two partitions, a guardroom by the door |
| 08 | Generator Hall | 34 × 31 | Two turbogenerators with a passage between them, transformers, switchboards |
| 09 | Cargo Depot | 34 × 28 | Rows of containers, shelving, an overhead crane |
| 10 | Laboratory | 36 × 26 | Tanks of specimens, a glass cell, laboratory tables |
| 11 | Pump Station | 34 × 28 | Two pumps, tanks, a cooling main under the ceiling |
| 12 | Gateway | 24 × 24 | The portal on a dais, columns. The end of the level |

Sectors 02–05 form a ring. The barracks adjoin the command dais, the generator hall adjoins the armory, and the pump station adjoins the generator hall. The laboratory links the reactor with the depot, so the depot can be reached without the card; the hangar and the Gateway are opened only by the card. The map at the bottom left is three-dimensional, in isometric view: the sectors are shown as blocks, the gold one is the current sector, the green ones have been passed, and the rest show only an outline; the doors are posts (orange closed, green open, red locked), and the white marker is the player.

## System requirements

| | |
| --- | --- |
| Operating system | Windows 10 or 11, 64-bit |
| Graphics card | Hardware ray tracing: NVIDIA GeForce RTX 20 series or newer, AMD Radeon RX 6000 series or newer, or Intel Arc. Older cards and most integrated graphics are not supported |
| Driver | A current graphics driver with Vulkan 1.3 and the extensions `VK_KHR_ray_tracing_pipeline`, `VK_KHR_acceleration_structure` and `VK_KHR_deferred_host_operations` |
| Runtime | Nothing to install: the C++ runtime is linked into the executable, and the Vulkan loader comes with the graphics driver |

The game does not run without ray tracing: on an unsupported computer it shows an error message and exits. On a laptop with two graphics chips make sure it runs on the dedicated GPU.

## Building and running

To build it, install Visual Studio 2026 with the C++ desktop development workload, the v145 toolset and the Windows SDK. The Vulkan SDK installer sets the `VULKAN_SDK` variable, from which the project finds the headers, the libraries and the shader compiler.

Open `Verhaengnis.slnx`, choose **Release | x64** and press **F5**. In the Developer PowerShell for Visual Studio you can build and run from the root of the repository.

```powershell
msbuild .\Verhaengnis.slnx /m /p:Configuration=Release /p:Platform=x64
.\bin\Release\Verhaengnis.exe
```

The build compiles six shaders to SPIR-V and checks them with `spirv-val`. To move the game to another computer copy the whole `bin\Release` folder. The game opens full screen without a frame; F11 or Alt+Enter switches it to a window with a **1920 × 1080** output area and back.

Running with `--capture FILE.bmp [--pt] [--frames N] [--clean]` renders the given number of frames from the start, saves the last one and exits. The game save is neither read nor written in this mode.

## Saving

A save is loaded from the menu with **Load game**; **New game** starts the level again. The game remembers the position of the player (but not the health, equipment and state of the enemies) when he moves to another sector, every 15 seconds and on a normal exit. The main file `base.sav` and the previous copy are kept in `%LOCALAPPDATA%\Verhaengnis`. For a separate profile set the folder with the variable `VERHAENGNIS_SAVE_DIR`. If after a rebuild of the level the saved point turns out to be inside a wall or a crate, the game starts from the beginning.

## Controls

| Keys | Action |
| --- | --- |
| Click on the window, mouse | Capture the mouse and look around |
| WASD, Shift, Space | Walk, run, jump |
| W / S on a ladder | Go up to the bottom rung, or step from the platform towards the ladder. Keep moving to climb up or down |
| Left button | Fire; the nailguns and the thunderbolt fire while the button is held. A shot at water makes a wave |
| 1–7 | Weapon, see the table above |
| M | Turn the music and the sound effects on or off |
| F2 | Switch between Live RT and Path Trace |
| F1, F3 | Show the controls, hide or restore the interface |
| F4 | Show or hide the frame rate (top right, next to the mode) |
| F11, Alt+Enter | Full screen or window |
| R | Start again after confirmation |
| Esc | Release the mouse and open the menu |
| Arrows, Enter | Choose and confirm in the menu |

## Graphics

In **Live RT** the rays compute shadows, reflections on wet metal and refraction in glass and water. In **Path Trace** light is also bounced off matt surfaces. If you hold the camera still, the image accumulates samples. The rendering covers the current sector and the sectors behind its open doors.

The water in the intake channel reacts to footsteps and clicks. All the geometry is procedural: the level is assembled at start-up from boxes, pipes and lettering.

## Performance

Only the sector the player stands in and the neighbouring sectors whose door is not closed go into the acceleration structure each frame; the lamps of the neighbours also count only while the door is open. A frame costs as many rays as it contains: per pixel that is a primary ray, shadow rays and, on glossy floors, a reflection with its own shadows. The soft edge of a shadow (5–9 rays) in Live RT is computed only for the strongest lamp at the point; the others cast a hard shadow with a single ray, and a lamp weaker than one twentieth of the strongest casts no shadow at all.

## Sound

The effects are recordings from LibreQuake (`assets/sounds`, 82 WAV files, the same BSD licence): weapons, explosions, ricochets, doors, locks and keys, items, the teleport, the menu, the player's voice, and a set of voices of its own for each of the eight kinds of enemy. The music is seven LibreQuake tracks in Ogg Vorbis (`assets/music`): one for the menu and one for each level, each looping. The decoder is `third_party/stb_vorbis.c` (public domain). Footsteps and splashes are synthesised on the fly; if a recording is missing a simple tone sounds in its place, and without the music synthesised chords play. Shots, explosions, the cries of enemies and doors are heard from where they happen: the panning depends on the direction of view, the volume falls with distance (by half at 10 m), a wall muffles the sound five times, a closed door into the next sector two and a half times, an open one by a third. Nothing is heard from another level. Your own shots, footsteps and pickups sound in the centre.

## Models

The models come from the [LibreQuake](https://github.com/lavenderdotpet/LibreQuake) project: the enemies (`enforcer.mdl`, `soldier.mdl`, `dog.mdl`, `knight.mdl`, `ogre.mdl`, `fiend.mdl`, `hellknight.mdl`, `shambler.mdl`; the last three are `demon.mdl`, `hknight.mdl` and `shambler.mdl` in the original), the weapons in hand (`shotgun.mdl`, `supershotgun.mdl`, `nailgun.mdl`, `supernailgun.mdl`, `grenadelauncher.mdl`, `rocketlauncher.mdl`, `thunderbolt.mdl`; `v_shot`, `v_shot2`, `v_nail`, `v_nail2`, `v_rock`, `v_rock2`, `v_light` in the original), the weapons on the floor (`g_*.mdl`), armour, the rocket, the grenade, the backpack (`backpack.mdl`) and the keys (`m_s_key.mdl`, `m_g_key.mdl`). The format is Quake MDL with vertex animation. Quake models are animated at 10 keyframes per second; on loading, two in-between frames are built between each pair of neighbouring frames, so the animation runs at 30 frames per second. Each frame gets its own acceleration structure, and only the current one goes into the scene. The normals are smoothed on loading: by position in space and not by file vertex (in MDL a vertex is split at every seam of the unwrap), with a crease threshold of 70° so that blades and barrels keep their edges. Light and shadow on a model are computed from a point lifted from the flat triangle towards the rounded surface that the normals describe, so the edge of a shadow does not follow the polygons. The outline of a model glows slightly in its own colour (`kRimGlow`), so that a dark figure does not merge with a dark wall. The medikits, the ammunition boxes and the key card are built procedurally.

The skin is improved on loading (`src/Skin.cpp`): the palette indices are enlarged four times with the Scale2x algorithm, which keeps the sharp outlines of pixel art without stair-steps; the result is slightly blurred, a fine grain is added on top, and a height map is made from the brightness. The last 32 colours of the Quake palette are marked as glowing. The shader reads the skin with bilinear filtering and uses it for lighting: the normal is tilted by the height map (the relief of seams, rivets and folds), light paint shines more than dark, and glowing texels emit light themselves (the lights on armour, the eyes). The vertex normals are recomputed from the geometry every frame instead of being taken from the Quake table.

The `assets` folder is copied next to the executable during the build. The LibreQuake assets are distributed under the BSD licence: its text and the list of authors are in `assets/LibreQuake-COPYING.txt` and `assets/LibreQuake-CREDITS.txt` and must stay next to the models.

## Source files

| File | Purpose |
| --- | --- |
| `src/Level.h` | The tables of sectors and doors. A new sector starts here |
| `src/Builder.h`, `Builder.cpp` | Building the geometry by kind of finish |
| `src/Kit.cpp` | Shared parts: walls with openings, doors, crates, barrels, stairs, platforms, lamps |
| `src/Intake.cpp`, `Sectors.cpp`, `Annexes.cpp`, `Outskirts.cpp` | The furnishing of the sectors of the base |
| `src/Foundry.cpp`, `Temple.cpp`, `Glacier.cpp`, `Orbital.cpp`, `Inferno.cpp` | Levels two to six |
| `src/Station.cpp` | Doors, items, the player's weapons, rockets and grenades, the objective |
| `src/Props.cpp`, `ContactWorld.cpp` | The physics of barrels and crates: bodies, contacts, pushes, detonation |
| `src/Effects.cpp` | Fire, smoke, sparks and debris of an explosion |
| `src/Skin.cpp` | Improving the skins of the models on loading |
| `src/Hud.cpp`, `shaders/hud.glsl`, `shaders/typeface.h` | The interface: menu, typeface, map, status bar |
| `src/Items.h` | The table of items, the weapon parameters |
| `src/Navigation.cpp` | The walkability grid and path finding for the enemies |
| `src/Model.cpp` | The Quake MDL loader |
| `src/Garrison.h`, `Garrison.cpp` | Placement and breeds of the enemies, animation clips, behaviour, combat |
| `src/Player.cpp` | Walking, jumping, ladders, collisions |
| `src/Renderer.cpp`, `shaders/` | Ray tracing, materials, the interface |
