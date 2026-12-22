"""Check the Rattle worker without the game.

request.bin holds the game's authored tables, as sent by RattleCampaign.cpp for seed 0.
DIGEST covers the replies for SEEDS, which were compared bit by bit with the C++ generator.
ROOMS_DIGEST covers the furniture of the first of them, from a build that was compared with C++.
"""
import hashlib
import heapq
import math
import random
from pathlib import Path
import struct
import subprocess
import sys

HERE = Path(__file__).resolve().parent
BINARY = Path(sys.argv[1]) if len(sys.argv) > 1 else HERE.parent / "bin/Release/stahl_plan"
REQUEST = (HERE / "request.bin").read_bytes()
SEEDS = range(200)
DIGEST = "2dd26f5d28071edafe11bd775fb21f09f1e6ac2ac8902905f88ac1503405d28d"
ROOMS_DIGEST = "71052f22ba888e07ce9fc6fca95a0e4c425482fcca372ad9c8f4f7f4376a747f"
LEVELS, AUTHORED, KEYCARD, STAIRWELL = 9, 118, 14, 200
ENTRANCES = 6 + 6 * AUTHORED  # the word where the table of entrances starts

# The number of words of each kind of part, and the kinds that can only be seen.
PARTS = (4, 1, 8, 8, 7, 10, 14, 11, 14, 9, 10, 10, 8, 6, 4, 7, 8, 4, 5, 5, 8, 5, 10, 4, 4)
VISIBLE = {0, 1, 2, 5, 6, 7, 8}
PALETTES = struct.pack("<4I3f", 3, 24, 1, 8, 17, 18, 19) * LEVELS


def request(seed, rolls=()):
    header = struct.pack(f"<5I{len(rolls)}I", *struct.unpack_from("<2I", REQUEST), seed, 22, len(rolls), *rolls)
    return header + REQUEST[20:]


def ask(requests):
    data = b"".join(struct.pack("<I", len(r)) + r for r in requests)
    output = subprocess.run([BINARY], input=data, stdout=subprocess.PIPE, check=True, timeout=120).stdout
    replies = []
    while output:
        size, = struct.unpack_from("<I", output)
        replies.append(output[4:4 + size])
        output = output[4 + size:]
    assert len(replies) == len(requests), f"{len(replies)} replies to {len(requests)} requests"
    return replies


class Reply:
    def __init__(self, data):
        self.words = struct.unpack(f"<{len(data) // 4}I", data)
        self.at = 0
        assert self.take(1) == (0,), data[4:].decode(errors="replace")
        self.rooms = self.table(40)
        self.doors = self.table(6)
        self.levels = [self.take(4) for _ in range(LEVELS)]
        self.spawns = self.table(9)
        self.pickups = self.table(4)
        self.rolls = self.take(self.take(1)[0])
        assert self.at == len(self.words)

    def take(self, count):
        self.at += count
        return self.words[self.at - count:self.at]

    def table(self, width):
        return [self.take(width) for _ in range(self.take(1)[0])]


def check_key(reply, level):
    """Find the key's room again, with Floyd-Warshall in place of the generator's searches."""
    start, guard, exit_ = struct.unpack_from("<3I", REQUEST, 4 * (ENTRANCES + 6 * level))
    rooms = [i for i, room in enumerate(reply.rooms) if room[7] == level]
    lock = reply.levels[level][0]

    def distances(source, locked):
        far = 999
        d = {a: {b: 0 if a == b else far for b in rooms} for a in rooms}
        for i, (a, b, *_) in enumerate(reply.doors):
            if a in d and not (locked and i == lock):
                d[a][b] = d[b][a] = 1
        for k in rooms:
            for i in rooms:
                through = d[i][k]
                if through < far:
                    for j in rooms:
                        d[i][j] = min(d[i][j], through + d[k][j])
        return d[source]

    before, after = distances(start, True), distances(guard, False)
    assert max(after.values()) < 999, "unreachable room"
    assert {i for i in rooms if before[i] == 999} == {guard, exit_}, "wrong rooms behind the lock"
    score = {i: min(before[i], after[i]) * 100 + before[i]
             for i in rooms if i not in (start, guard, exit_) and reply.rooms[i][0] != STAIRWELL}
    best = {i for i in score if score[i] == max(score.values())}

    # The key lies in its room's main hall, 3 m east and 4 m south of the middle.
    x, _, z = struct.unpack("<3f", struct.pack("<3I", *key_of(reply, level)[1:]))
    floats = {i: struct.unpack("<4f", struct.pack("<4I", *reply.rooms[i][2:6])) for i in best}
    assert any(x0 <= x <= x1 and z0 <= z <= z1 for x0, x1, z0, z1 in floats.values()), "misplaced key"


def key_of(reply, level):
    return [p for p in reply.pickups if p[0] == KEYCARD][level]


def check_routes():
    """Compare the lengths of ways across random grids with Dijkstra's algorithm."""
    rng = random.Random(1)
    size, cell = 24, 0.4
    protocol, = struct.unpack_from("<I", REQUEST)
    found = 0
    for grid in range(1, 41):
        # Some cells are blocked, and some have a second floor above steps of up to half a metre.
        floors = [[] if rng.random() < .15 else
                  [rng.choice((0, .3, .6))] + ([3.0] if rng.random() < .3 else []) for _ in range(size * size)]
        spaces = [[rng.choice((30, 100, 100, 100, 100)) for _ in f] for f in floors]
        heights, clearances = sum(floors, []), sum(spaces, [])
        table = struct.pack("<3I2f2If", protocol, 2, grid, 0, 0, size, size, math.hypot(cell, cell))
        table += struct.pack("<I", len(heights)) + bytes(map(len, floors))
        table += struct.pack(f"<{len(heights)}f", *heights) + bytes(clearances)

        def step(node, dx, dz, space):
            at, layer = node
            x, z = at % size + dx, at // size + dz
            if not (0 <= x < size and 0 <= z < size):
                return None
            to = z * size + x
            near = [(abs(h - floors[at][layer]), (to, i)) for i, h in enumerate(floors[to])
                    if spaces[to][i] >= space and abs(h - floors[at][layer]) <= .45]
            return min(near)[1] if near else None

        def shortest(start, goal, space):
            queue, done = [(0, start)], set()
            while queue:
                cost, node = heapq.heappop(queue)
                if node == goal:
                    return cost
                if node in done:
                    continue
                done.add(node)
                for dx, dz in ((x, z) for x in (-1, 0, 1) for z in (-1, 0, 1) if x or z):
                    if dx and dz and not (step(node, dx, 0, space) and step(node, 0, dz, space)):
                        continue
                    if following := step(node, dx, dz, space):
                        heapq.heappush(queue, (cost + cell * (1.41421 if dx and dz else 1), following))
            return None

        nodes = [(at, i) for at, f in enumerate(floors) for i in range(len(f))]
        place = lambda n: ((n[0] % size + .5) * cell, floors[n[0]][n[1]], (n[0] // size + .5) * cell)
        queries, expected = [table], []
        for _ in range(20):
            space = rng.choice((0, 50))
            start, goal = rng.sample([n for n in nodes if spaces[n[0]][n[1]] >= space], 2)
            queries.append(struct.pack("<3I7f", protocol, 3, grid, *place(start), *place(goal), space / 100))
            expected.append((start, goal, shortest(start, goal, space)))
        wrong_grid = struct.pack("<3I7f", protocol, 3, grid + 1, *[0] * 7)
        replies = ask([queries[1], *queries, wrong_grid])
        assert replies[0][:4] == replies[-1][:4] == b"\1\0\0\0", "found a way without its grid"
        for (start, goal, length), reply in zip(expected, replies[2:-1]):
            count, = struct.unpack_from("<I", reply, 4)
            points = list(struct.iter_unpack("<3f", reply[8:]))
            assert reply[:4] == bytes(4) and len(points) == count
            if length is None:
                assert not points, "found a way where there is none"
                continue
            assert math.dist(points[-1], place(goal)) < .001, "the way ends elsewhere"
            walk = [place(start), *points]
            walked = sum(math.hypot(a[0] - b[0], a[2] - b[2]) for a, b in zip(walk, walk[1:]))
            assert abs(walked - length) < .02, f"way of {walked} m instead of {length} m"
            found += 1
    assert found > 200
    return found


def check_survey():
    """Survey a hall of 8 by 8 m with a wall across it, a gap, a step, a table and a shelf."""
    protocol, = struct.unpack_from("<I", REQUEST)
    base, roof = 1.2, 8.0
    boxes = [
        (0, base - .5, 0, 8, base, 8),
        (0, base, 3.6, 6, base + 3, 4.4),        # the wall, with a gap to the east
        (0, base, 0, 1.6, base + .4, 1.6),       # the step, which can be climbed
        (4, base, 0, 5.6, base + 1, 1.6),        # the table, too high to climb
        (0, base + 1, 6.4, 1.6, base + 1.2, 8),  # the shelf, too low to walk under
        (0, roof, 0, 8, roof + .5, 8),           # the ceiling, whose top is outside
    ]
    sector = struct.pack("<I14f", 0, 0, 8, 0, 8, roof, base, *[0] * 8)
    site = struct.pack("<3If3I", protocol, 4, 7, math.hypot(.4, .4), 1, 1, 1) + sector
    site += struct.pack("<I", len(boxes)) + b"".join(struct.pack("<6f", *box) for box in boxes)
    route = struct.pack("<3I7f", protocol, 3, 7, 1, base, 2.6, 1, base, 5.4, .3)
    grid, way = ask([site, route])

    status, number, _, _, columns, rows, _, count = struct.unpack_from("<2I2f2IfI", grid)
    assert (status, number, columns, rows) == (0, 7, 20, 20), "wrong grid"
    layers = grid[32:32 + columns * rows]
    heights = iter(struct.unpack_from(f"<{count}f", grid, 32 + columns * rows))
    floors = [[next(heights) for _ in range(n)] for n in layers]
    spaces = grid[32 + columns * rows + 4 * count:]
    assert len(spaces) == count == sum(layers)

    def at(x, z):
        return [round(h - base, 2) for h in floors[int(z / .4) * columns + int(x / .4)]]

    assert at(7, 2) == [0] and at(1, 1) == [.4] and at(4.8, .8) == [1], "wrong floors"
    assert at(1, 7) == [1.2] and at(3, 4) == [3], "found a floor below an obstacle"
    points = list(struct.iter_unpack("<3f", way[8:]))
    assert points and max(x for x, _, _ in points) > 6.2, "walked through the wall"
    assert all(abs(y - base) < .01 for _, y, _ in points)


def ask_rooms(request, count):
    """The parts of each room, as tuples of words."""
    reply, = ask([request])
    words = struct.unpack(f"<{len(reply) // 4}I", reply)
    assert words[:2] == (0, count), "wrong number of rooms"
    at, rooms = 2, []
    for _ in range(count):
        end, room = at + 1 + words[at], []
        at += 1
        while at < end:
            room.append(words[at:at + PARTS[words[at]]])
            at += PARTS[words[at]]
        assert at == end, "parts of the wrong length"
        rooms.append(room)
    assert at == len(words)
    return rooms


def furnish(plans, seed, jobs):
    """A request for the furniture of rooms, each given by its words from the room's number on."""
    head = struct.pack("<2I", *struct.unpack_from("<I", REQUEST), 6) + plans
    return head + struct.pack(f"<3I{3 * LEVELS}fI", seed, 22, 0, *[0] * 3 * LEVELS, len(jobs)) + b"".join(jobs)


def check_rooms():
    """Furnish a hall and a stairwell with a door between them, and decorate the hall."""
    protocol, = struct.unpack_from("<I", REQUEST)
    base, width, depth = 1.2, 28, 24

    def room(x, stairwell):
        rect = x, x + width, 0, depth
        return struct.pack("<I14f2I20f", 0, *rect, 19, base, *[0] * 8, stairwell, 1, *[0] * 20)

    plans = struct.pack("<I", 2) + room(0, 0) + room(width, 1)
    plans += struct.pack("<I2I2fIf", 1, 0, 1, width, 12, 0, base) + PALETTES
    patrol = (6, base, 1.5), (9, base, 1.5)
    stacks = 6
    jobs = [struct.pack("<6I6f", 0, stacks, 0, loaded, 0, 1, *patrol[0], *patrol[1]) for loaded in (1, 0)]
    jobs.append(struct.pack("<6I", 1, 0, 0, 1, 0, 0))
    request = furnish(plans, 1, jobs)
    for refusal in ask([request[:-4], request + bytes(4)]):
        assert refusal[:4] == b"\1\0\0\0", "accepted a malformed request"
    hall, distant, stairs = ask_rooms(request, 3)
    assert distant == [part for part in hall if part[0] not in VISIBLE], "a room has other obstacles until it's loaded"
    assert ask_rooms(furnish(plans, 2, jobs), 3)[0] != hall, "the seed doesn't matter"

    # Three walls, and four pieces around the door.
    count = lambda parts, kind: sum(part[0] == kind for part in parts)
    assert count(hall, 12) == 7, "wrong walls"
    # The steps of both flights, the slabs around the opening and the half landing.
    assert count(stairs, 3) >= 52 + 4 + 1 and count(stairs, 11) == 3, "incomplete stairs"

    furniture = []
    for part in hall:
        if part[0] in (3, 4):
            numbers = struct.unpack("<6f", struct.pack("<6I", *part[-6:]))
            a, b = numbers[:3], numbers[3:]
            if part[0] == 3:
                a, b = [p - s / 2 for p, s in zip(a, b)], [p + s / 2 for p, s in zip(a, b)]
            if base < (a[1] + b[1]) / 2 < 19:
                furniture.append([sorted(pair) for pair in zip(a, b)])
    assert len(furniture) >= 8, "an empty hall"
    for (x0, x1), _, (z0, z1) in furniture:
        assert 0 < x0 and x1 < width and 0 < z0 and z1 < depth, "furniture outside the hall"
        assert not (x1 > width - 2 and z0 < 14 and z1 > 10), "furniture in front of the door"
        assert not any(x0 < x < x1 and z0 < z < z1 for x, _, z in patrol), "furniture in the way of a patrol"

    decorated = struct.pack("<2I", protocol, 5) + plans + struct.pack("<9I", 2, 0, 0, 1, 1, 0, 0, 0, 1)
    near, far = ask_rooms(decorated, 2)
    assert {part[0] for part in near} <= VISIBLE | {9} and count(near, 9) == 2, "a relief with obstacles or no lamps"
    assert [part[0] for part in far] == [9, 9], "geometry in a room that isn't loaded"


def check_furniture(campaigns):
    """Furnish all rooms of some campaigns. No level is loaded, since sines in the geometry may round differently."""
    starts = [struct.unpack_from("<I", REQUEST, 4 * (ENTRANCES + 6 * level))[0] for level in range(LEVELS)]
    digest = hashlib.sha256()
    for seed, campaign in enumerate(campaigns):
        reply = Reply(campaign)
        plans = struct.pack("<I", len(reply.rooms))
        for room in reply.rooms:
            # The level, the outline, the roof, the floor, the bay, the main hall, whether it's a stairwell, the plots.
            words = room[7], *room[2:7], room[37], *room[8:12], *room[13:17], room[39], room[12], *room[17:37]
            plans += struct.pack("<37I", *words)
        plans += struct.pack("<I", len(reply.doors)) + b"".join(struct.pack("<6I", *door) for door in reply.doors)
        jobs = [struct.pack("<6I", i, room[1], i in starts, 0, 0, 0) for i, room in enumerate(reply.rooms)]
        digest.update(ask([furnish(plans + PALETTES, seed, jobs)])[0])
    digest = digest.hexdigest()
    assert digest == ROOMS_DIGEST, f"furniture differs from the build that was compared with C++: {digest}"


def main():
    malformed = [b"", REQUEST[:-4], REQUEST + bytes(4), struct.pack("<I", 1) + REQUEST[4:],
                 REQUEST[:4] + struct.pack("<I", 9) + REQUEST[8:],
                 REQUEST[:12] + struct.pack("<I", 20) + REQUEST[16:],
                 REQUEST[:16] + struct.pack("<I", 0xFFFFFFFF) + REQUEST[20:]]
    replies = ask([request(seed) for seed in SEEDS] + malformed)
    for reply in replies[len(SEEDS):]:
        assert reply[:4] == b"\1\0\0\0", "accepted a malformed request"

    campaigns = replies[:len(SEEDS)]
    for reply in campaigns[:10]:
        for level in range(LEVELS):
            check_key(Reply(reply), level)

    # The draws of a finished campaign have to reproduce its layout under any seed.
    first = Reply(campaigns[0])
    replayed = Reply(ask([request(12345, first.rolls)])[0])
    assert (replayed.rooms, replayed.doors, replayed.pickups) == (first.rooms, first.doors, first.pickups)

    digest = hashlib.sha256(b"".join(campaigns)).hexdigest()
    assert digest == DIGEST, f"campaigns differ from the C++ generator's: {digest}"
    routes = check_routes()
    check_survey()
    check_rooms()
    check_furniture(campaigns[:20])
    print(f"Passed: {len(SEEDS)} campaigns equal the C++ generator's, {routes} routes are the shortest, "
          f"{len(malformed)} bad requests refused")


if __name__ == "__main__":
    main()
