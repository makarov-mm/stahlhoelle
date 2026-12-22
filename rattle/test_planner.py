"""Compare the Rattle planner with an independent all-pairs shortest-path model."""
import itertools
from pathlib import Path
import subprocess

BINARY = Path(__file__).resolve().parents[1] / "bin/Release/stahl_plan"


def oracle(n, candidates, edges):
    exits = [a + b - 2 for a, b, _ in edges if 2 in (a, b)]
    if exits != [1]:
        return 0

    def distances(source, locked):
        d = [[0 if i == j else 999 for j in range(n)] for i in range(n)]
        for a, b, lock in edges:
            if not (locked and lock):
                d[a][b] = d[b][a] = 1
        for k in range(n):
            for i in range(n):
                for j in range(n):
                    d[i][j] = min(d[i][j], d[i][k] + d[k][j])
        return d[source]

    start = distances(0, True)
    guard = distances(1, False)
    if max(guard) == 999 or [i for i in range(n) if start[i] == 999] != [1, 2]:
        return 0
    return max(range(3, 3 + candidates), key=lambda i: min(start[i], guard[i]) * 100 + start[i])


def cases():
    # Exhaust every absent / unlocked / locked edge on four rooms.
    # With five rooms, fix the portal door and enumerate the other six edges.
    for n in (4, 5):
        nodes = [0, 1, 3, 4] if n == 5 else range(n)
        pairs = list(itertools.combinations(nodes, 2))
        for states in itertools.product(range(3), repeat=len(pairs)):
            edges = [(a, b, s - 1) for (a, b), s in zip(pairs, states) if s]
            if n == 5:
                edges.append((2, 1, 0))
            for candidates in range(1, n - 2):
                packet = bytes([n, candidates, len(edges)]) + bytes(itertools.chain(*edges))
                yield packet, oracle(n, candidates, edges)

    # Truncated node space, invalid endpoint, self-loop, bad flag, oversized frame.
    for header in ([3, 1, 0], [4, 1, 1, 0, 4, 0], [4, 1, 1, 0, 0, 0],
                   [4, 1, 1, 0, 3, 2], [4, 1, 170], [129, 1, 0], [4, 0, 0]):
        yield bytes(header), 0

    # Fill the entire BFS queue. The only candidate is followed by 124 stairs.
    path = [0, *range(3, 128), 1, 2]
    edges = [(a, b, int(b == 1)) for a, b in zip(path, path[1:])]
    yield bytes([128, 1, len(edges)]) + bytes(itertools.chain(*edges)), 3


if __name__ == "__main__":
    tests = list(cases())
    data = b"".join(packet.ljust(512, b"\0") for packet, _ in tests)
    answers = subprocess.run([BINARY], input=data, stdout=subprocess.PIPE, check=True, timeout=30).stdout
    if len(answers) != len(tests):
        raise SystemExit(f"Expected {len(tests)} replies, received {len(answers)}")
    for (packet, expected), actual in zip(tests, answers):
        if actual != expected:
            raise SystemExit(f"{packet.hex()}: expected {expected}, received {actual}")
    print(f"Passed {len(tests)} planner cases, including {sum(bool(v) for v in answers)} accepted graphs")
