# Rattle worker

The game leaves part of its work to `stahl_plan`, a [Rattle](https://github.com/anthropics/rattle) process in WSL 2:

- **Campaigns**: rooms, merged halls, doors, locks, keys, enemies and supplies.
- **Navigation grids**, which tell where somebody can stand. The worker builds a level's grid from its rooms and obstacles when the level loads, and the game gets a copy.
- **Routes** of enemies and deathmatch bots across that grid. The shorter checks, `walkable` and `ground`, are C++, since one tick makes many of them.
- **Rooms**: shells with doorways, decks, furniture, stairs, wall reliefs, ceiling beams and floor insets. The worker plans the parts, and the game's `Builder` makes meshes and obstacles of them.

Some rooms and parts of rooms are C++:

- **Set pieces** that move, make sounds or have a text. The worker only says where they go. These are portals, incubators, lifts, desks, wall fans, spiked machines, and the entrances of the last three levels with their exhibits.
- **The other six entrances, the foundry's casting floor and the reservoir's pump halls.** The worker still plans their reliefs, except in the first entrance.

Combat, enemy behaviour, physics, rendering and sound are C++ too. Rattle targets only x86-64 Linux, so the Windows game itself can't be ported.

The game starts the worker once per session. A missing worker, a refused request or a timeout ends the game with an error, also during play.

## Build

These commands assume WSL 2 with Ubuntu-24.04, Python 3 and a bootstrapped Rattle checkout with Bazel in the WSL path. The tested checkout was `3237c1496bb7` at `~/rattle/rattle`. Set `RATTLE_ROOT` inside WSL to use another checkout.

Run from the repository root in PowerShell.

```powershell
wsl.exe -d Ubuntu-24.04 --exec bash rattle/build.sh
wsl.exe -d Ubuntu-24.04 --exec python3 rattle/test_campaign.py
```

The build exposes this directory to Bazel through its package path, checks the executable against the compiler verdict and installs `stahl_plan` next to the game in `bin/Release`, with Rattle's licence and notices. For a game in another directory, name it: `bash rattle/build.sh bin/Debug`.

## Check

`test_campaign.py` runs without the game. It compares 200 campaigns and the furniture of 20 of them with digests, recomputes the key's room with Floyd–Warshall, compares routes on random grids with Dijkstra's algorithm, surveys a small hall, furnishes two rooms and sends malformed requests. The [game's checks](../README.md#checking-a-build) play through the campaign and a deathmatch with the worker.

The digests come from builds that gave the same results as the C++ code that the worker has replaced. That code is in the history up to commit `3c55f28`.

After a change to the campaigns or rooms, replace the digests and raise `kVersion` in [Checkpoint.cpp](../src/storage/Checkpoint.cpp). A saved game stores only the seed, so it would load into other rooms.

## Code

| File in `stahl/src` | Contents |
|---|---|
| `main.rs`, `wire.rs`, `model.rs` | The worker, its messages and the data |
| `level.rs`, `levels.rs`, `storeys.rs`, `cells.rs`, `halls.rs` | The floor plan, and what stays the same in every campaign |
| `graph.rs` | Connections, locks and the key |
| `populate.rs`, `supplies.rs`, `reinforce.rs` | Enemies and pickups |
| `random.rs` | The random draws |
| `survey.rs`, `navigation.rs` | Navigation grids and routes |
| `dress.rs`, `canvas.rs` | The lists of rooms, and the parts of a room |
| `kit.rs`, `chamber.rs`, `stairwell.rs` | Shells, common equipment, and what a room's use calls for |
| `interior.rs`, `furniture.rs`, `authored.rs` | Free places for furniture, and the pieces |
| `architecture.rs`, `facade.rs` | Vaults, sloping walls and cornices, then reliefs, beams and insets |
| `geometry.rs` | Vectors, rooms and walls |

These files use Rattle's Rust dialect, so rustc also accepts them once the contracts are stripped from `rules/src/lib.rt`.

## What is proved

The verdict covers memory safety of the whole worker. A bad index or an integer overflow ends the process, and the game then reports an error.

[The verified rules](stahl/rules/src/lib.rt) have functional contracts. They use 255 for an unreachable room.

- `valid_room` accepts a room exactly when it is reachable with all doors open and its accessibility before the key agrees with its sealed status.
- `score` accepts exactly the pairs of distances from 1 through 254. Its result is between 1 and 25,654 and equals `100 * min(start, guard) + start`.

The contracts assume that the caller supplied the correct distances and room roles. Everything else rests on the checks above.

## Wire format

A message is a 32-bit length in bytes and that many bytes. Numbers are little-endian 32-bit words, with floats as their IEEE 754 bits. Only a grid also has lists of single bytes. A request starts with the protocol version and its kind:

| Kind | Contents | Reply |
|---|---|---|
| 1 | The seed | The campaign |
| 2 | A navigation grid and its number. It replaces the last one. The game sends it only to return to an earlier grid. | Nothing |
| 3 | The grid's number, both ends of a route and the walker's radius | The points of the route, or none |
| 4 | A number for a new grid, the loaded level, the rooms and the obstacles | The grid, in the form of kind 2 |
| 5 | The rooms, the doors and a list of rooms | The reliefs, beams and insets of each listed room, as parts |
| 6 | The rooms, the doors, the seed, the number of incubators, the arrivals and a list of rooms with their supplies and patrols | The shell and the furniture of each listed room, as parts |

A reply starts with 0, or with 1 and an error text. [Campaign.cpp](../src/levels/Campaign.cpp), [Navigation.cpp](../src/game/ai/Navigation.cpp), [RoomPlans.cpp](../src/levels/rooms/RoomPlans.cpp) and [wire.rs](stahl/src/wire.rs) define the fields. When the fields or the replies change, raise the protocol version in [RattleLink.h](../src/platform/RattleLink.h), `wire.rs` and `test_campaign.py`. The game then refuses an outdated worker. [RattleWorker.cpp](../src/platform/windows/RattleWorker.cpp) starts the process and moves the bytes.
