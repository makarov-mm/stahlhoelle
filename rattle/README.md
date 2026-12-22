# Rattle worker

With `--rattle`, the Windows game leaves part of its work to a [Rattle](https://github.com/anthropics/rattle) process in WSL 2:

- **Campaigns**: rooms, merged halls, doors, locks, keys, enemies and supplies. Layouts before version 21 keep the C++ generator.
- **Navigation grids**, which tell where somebody can stand. The worker builds a level's grid from its rooms and obstacles when the level loads, and the game gets a copy.
- **Routes** of enemies and deathmatch bots across that grid. The shorter checks, `walkable` and `ground`, stay in C++, since one tick makes many of them.
- **Rooms**: shells with doorways, decks, furniture, stairs, wall reliefs, ceiling beams and floor insets. The worker plans the parts, and the game's `Builder` makes meshes and obstacles of them.

Some rooms and parts of rooms stay in C++:

- **Set pieces** that move, make sounds or have a text. The worker only says where they go. These are portals, incubators, lifts, desks, wall fans, spiked machines, and the entrances of the last three levels with their exhibits.
- **The other six entrances, the foundry's casting floor and the reservoir's pump halls.** The worker still plans their reliefs, except in the first entrance.
- **Shells and furniture before layout version 21**, for old saves.

Everything else, including combat, enemy behaviour, physics, rendering and sound, is C++. So are the default game and the macOS build. The Windows executable needs no extra files unless you pass `--rattle`.

## Status

| Part | Built and proved with Rattle | Compared with C++ in the game |
|---|---|---|
| Campaigns | Yes | Yes, bit by bit |
| Navigation grids | Yes | Yes, bit by bit |
| Routes | Yes | Yes, bit by bit |
| Rooms | Not yet | Not yet, only in a rustc build on Linux |

[What is proved](#what-is-proved) is mostly memory safety. Rattle targets only x86-64 Linux, which is why the worker is a separate process in WSL and the game itself can't be ported as a whole.

## Build and run

Build the [Windows game](../README.md#building-and-running) in Release x64. These commands assume WSL 2 with Ubuntu-24.04, Python 3 and a bootstrapped Rattle checkout with Bazel in the WSL path. The tested checkout was `3237c1496bb7` at `~/rattle/rattle`. Set `RATTLE_ROOT` inside WSL to use another checkout.

Run from the repository root in PowerShell.

```powershell
wsl.exe -d Ubuntu-24.04 --exec bash rattle/build.sh
wsl.exe -d Ubuntu-24.04 --exec python3 rattle/test_campaign.py
.\bin\Release\Stahlhoelle.exe --rattle
```

The build exposes this directory to Bazel through its package path, checks the executable against the compiler verdict and installs `stahl_plan` next to the game in `bin/Release`. For another output directory, copy that file beside `Stahlhoelle.exe`. The worker runs once per game session. A missing worker, a refused request or a timeout ends the game with an error, also during play.

## Compare with C++

```powershell
.\bin\Release\Stahlhoelle.exe --check-campaign --rattle | Out-Host
if ($LASTEXITCODE -ne 0) { throw "Campaign comparison failed" }
.\bin\Release\Stahlhoelle.exe --check-deathmatch --rattle --level 7 --seed 47 | Out-Host
if ($LASTEXITCODE -ne 0) { throw "Deathmatch comparison failed" }
```

In both checks, C++ computes everything as well, and both results have to agree exactly. For campaigns this matters because a saved game stores only the seed and the random draws. The one exception is what can only be seen in a room, which may differ by 1 mm, since the two libraries round sines differently. A mismatch names the seed and the table entry, the level of the grid, the room or the ends of the route.

`test_campaign.py` runs without the game. It compares 200 campaigns with a digest of the C++ generator's results, recomputes the key's room with Floyd–Warshall, replays a campaign from its draws, compares routes on random grids with Dijkstra's algorithm, surveys a small hall, furnishes two rooms, compares the furniture of 20 campaigns with another digest, and sends malformed requests. Its `request.bin` holds the authored tables. After changing those tables, the C++ generator or the furniture, update the Rattle code. Save a new request for seed 0 if the tables have changed, and replace the digests once `--check-campaign --rattle` passes.

## Code

| File in `stahl/src` | Contents | C++ counterpart |
|---|---|---|
| `main.rs`, `wire.rs`, `model.rs` | The worker, its messages and the data | `RattleCampaign.cpp` |
| `survey.rs`, `navigation.rs` | Navigation grids and routes | `Navigation.cpp`, `RattleNavigation.cpp` |
| `canvas.rs`, `dress.rs` | The parts of a room and the lists of rooms | `RattleRooms.cpp` |
| `kit.rs`, `chamber.rs`, `stairwell.rs` | Shells, common equipment, and what a room's use calls for | `Kit.cpp`, `CampaignRooms.cpp`, `Storeys.cpp` |
| `interior.rs`, `furniture.rs`, `authored.rs` | Free places for furniture, and the pieces | `RoomInteriors.cpp`, `src/levels/authored` |
| `architecture.rs`, `facade.rs` | Vaults, sloping walls and cornices, then reliefs, beams and insets | `RoomArchitecture.cpp`, `RoomFacades.cpp` |
| `random.rs` | Mersenne Twister and replayed draws | `CampaignPlan.h` |
| `geometry.rs` | Rooms, walls and doors | `Level.h`, `Level.cpp` |
| `level.rs`, `storeys.rs`, `cells.rs`, `halls.rs` | The floor plan | `WholeCampaign.cpp`, `BranchedCampaign.cpp` |
| `graph.rs` | Connections, locks and the key | `BranchedCampaign.cpp` |
| `populate.rs`, `supplies.rs`, `reinforce.rs` | Enemies and pickups | `WholeCampaign.cpp`, `BranchedCampaign.cpp` |

These files use Rattle's Rust dialect, so rustc also accepts them once the contracts are stripped from `rules/src/lib.rt`.

## What is proved

The verdict covers memory safety of the whole worker. A bad index or an integer overflow ends the process, and the game then reports an error.

[The verified rules](stahl/rules/src/lib.rt) have functional contracts. They use 255 for an unreachable room.

- `valid_room` accepts a room exactly when it is reachable with all doors open and its accessibility before the key agrees with its sealed status.
- `score` accepts exactly the pairs of distances from 1 through 254. Its result is between 1 and 25,654 and equals `100 * min(start, guard) + start`.

The contracts assume that the caller supplied the correct distances and room roles. Everything else rests on the comparison with C++.

## Wire format

A message is a 32-bit length in bytes and that many bytes. Numbers are little-endian 32-bit words, with floats as their IEEE 754 bits. Only a grid also has lists of single bytes. A request starts with the protocol version and its kind:

| Kind | Contents | Reply |
|---|---|---|
| 1 | The seed, the layout version, the saved draws and the authored tables | The campaign |
| 2 | A navigation grid and its number. It replaces the last one. The game sends it only to return to an earlier grid. | Nothing |
| 3 | The grid's number, both ends of a route and the walker's radius | The points of the route, or none |
| 4 | A number for a new grid, the loaded level, the rooms and the obstacles | The grid, in the form of kind 2 |
| 5 | The rooms, the doors, the palettes and a list of rooms | The reliefs, beams and insets of each listed room, as parts |
| 6 | The same tables, the seed, the layout version, the number of incubators, the arrivals and a list of rooms with their supplies and patrols | The shell and the furniture of each listed room, as parts |

A reply starts with 0, or with 1 and an error text. [RattleCampaign.cpp](../src/levels/generation/RattleCampaign.cpp), [RattleNavigation.cpp](../src/game/ai/RattleNavigation.cpp), [RattleRooms.cpp](../src/levels/rooms/RattleRooms.cpp) and [wire.rs](stahl/src/wire.rs) define the fields. Raise the protocol version in [RattleLink.h](../src/platform/RattleLink.h) and `wire.rs` when they change. [RattleWorker.cpp](../src/platform/windows/RattleWorker.cpp) starts the process and moves the bytes.
