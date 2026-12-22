# Rattle campaign planner

The Windows game can delegate key placement for multi-storey campaigns to a [Rattle](https://github.com/anthropics/rattle) process in WSL 2. The default game, older layouts and the macOS build keep the native planner. The Windows executable needs no extra files unless you pass `--rattle`.

## Build and run

Build the [Windows game](../README.md#building-and-running) in Release x64. These commands assume WSL 2 with Ubuntu-24.04, Python 3 and a bootstrapped Rattle checkout with Bazel in the WSL path. The tested checkout was `3237c1496bb7` at `~/rattle/rattle`. Set `RATTLE_ROOT` inside WSL to use another checkout.

Run from the repository root in PowerShell.

```powershell
wsl.exe -d Ubuntu-24.04 --exec bash rattle/build.sh
wsl.exe -d Ubuntu-24.04 --exec python3 rattle/test_planner.py
.\bin\Release\Stahlhoelle.exe --rattle
```

The build exposes this directory to Bazel through its package path, checks the executable against the compiler verdict and installs `stahl_plan` next to the game in `bin/Release`. For another output directory, copy that file beside `Stahlhoelle.exe`. The worker runs once per game session and exchanges one request and reply per generated level. A missing worker, a rejected graph or a response timeout stops generation with an error.

## Compare with native placement

```powershell
.\bin\Release\Stahlhoelle.exe --check-campaign --rattle | Out-Host
if ($LASTEXITCODE -ne 0) { throw "Campaign comparison failed" }
```

The comparison uses the game's own campaign suite, including 16 seeds, all four difficulties and nine stages. Both planners see the same candidate order. A mismatch reports the level and both room IDs. The standalone Python test also exercises invalid graphs, equal scores, stairs and capacity limits. It uses Floyd–Warshall as an independent reference for small graphs.

## Rules and proof coverage

C++ generates the geometry, doors and guard position. [The planner](stahl/src/main.rt) searches the door graph twice. From the start, it skips locked doors. From the guard hall, it can use every door. It requires the exit to have a single door to the guard hall. Only the guard hall and exit may be unreachable before the key. Stairs count towards distance and cannot hold the key.

[The verified rules](stahl/rules/src/lib.rt) use 255 for an unreachable room. Their contracts establish the following properties for the supplied distances.

- `valid_room` accepts a room exactly when it is reachable with all doors open and its accessibility before the key agrees with its sealed status.
- `score` accepts exactly the pairs of distances from 1 through 254. Its result is between 1 and 25,654 and equals `100 * min(start, guard) + start`.

The planner keeps the first highest-scoring candidate. The tests cover the graph searches, candidate selection, packet handling and agreement with C++. The formal contracts cover the two functions above. They assume the caller supplied the correct distances and room roles.

## Wire format

Each request is 512 bytes. The first three bytes give the room, candidate and door counts. Each door uses three bytes for its endpoints and lock flag (0 or 1). The rest is padding. A request can describe up to 128 rooms and 169 doors.

Local IDs 0, 1 and 2 designate the start, guard hall and exit. Candidates begin at 3 in the game's shuffled order, followed by stairs. The worker replies with one byte, either a candidate ID or zero for rejection. The [Windows adapter](../src/platform/windows/RattlePlanner.cpp) maps the reply back to a game sector and rejects out-of-range IDs.
