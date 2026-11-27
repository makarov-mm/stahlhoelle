// Walk the four side rooms through each of the two physical side doors of a junction.
auto branchTour = [&](int hub) {
    int g = branchIndex(hub);
    float x = gates[hub - 1].x + 2.14f;
    auto openBranch = [&](int r) { require(game.gateOpen(edgeFor(r)), "entry interlock stayed red"); };
    static constexpr std::string_view scripts[]{"00001",   "12",        "0001002", "012",    "00112",
                                                "01",      "01",        "011102",  "12",     "0002",
                                                "0012",    "001112",    "0111",    "00012",  "0011",
                                                "0012",    "02",        "0101",    "201",    "02221",
                                                "0101012", "00011112",  "01000",   "0012",   "00000000000000002",
                                                "0110",    "001",       "02",      "000111", "000112",
                                                "000112",  "0112012012"};
    auto solve = [&](int r) {
        auto d = deckRoom(r);
        int i = r - 18;
        float s = float(d.side);
        auto c = d.center;
        std::printf("DECK %d %.*s\n", r, int(instrument(r).name.size()), instrument(r).name.data());
        std::fflush(stdout);
        auto go = [&](float dx, float dz) { moveTo(c.x + dx, c.z + dz); };
        bool up = false;
        auto elevator = [&]() {
            go(3, .52f);
            go(3, -.08f);
            require(nearbyTerminal(player.position()) == 24 + i * 4 + 3, "lift call");
            game.use(24 + i * 4 + 3);
            idle(320);
            up = true;
            require(player.position().y > d.base + 3, "lift did not carry player");
            if (r == 21)
                resumeGame();
        };
        float lineZ = d.slot == 0 ? -5.46f * s : d.slot == 1 ? 2.45f * s : -2.9f * s;
        if (d.slot == 0)
            go(1.09f, lineZ);
        else
            go(0, 0);
        for (char ch : scripts[i]) {
            int k = ch - '0';
            if (up && k != 2) {
                go(3, -.05f);
                game.use(24 + i * 4 + 3);
                idle(330);
                up = false;
                go(3, .52f);
                go(0, 0);
            }
            if (hasElevator(r) && k == 2 && !up) {
                go(0, 0);
                elevator();
            }
            auto p = devicePosition(r, k);
            if (floorInput(r, k)) {
                go(p.x - c.x, lineZ);
                if (i == 5)
                    while (std::fmod(game.decks.clock * 1.5f, 4.f) > .10f)
                        idle(1);
                moveTo(p.x, p.z);
                idle(2);
                go(p.x - c.x, lineZ);
                idle(2);
            } else {
                if (up) {
                    go(3, -1.91f);
                } else {
                    go(p.x - c.x, lineZ);
                }
                if (i == 5 || i == 9 || i == 27 || i == 3) {
                    int phase = i == 27 ? (k == 0 ? 1 : 3) : i == 3 ? (k == 0 ? 0 : 2) : 0;
                    while (pulsePhase(game.decks.clock) != phase)
                        idle(1);
                }
                int actual = nearbyTerminal(player.position());
                if (actual != 24 + i * 4 + k)
                    throw std::runtime_error(std::format("device {}:{} found {} at {} {} {}", r, k, actual,
                                                         player.position().x, player.position().y,
                                                         player.position().z));
                game.use(actual);
                idle(1);
            }
        }
        if (!game.decks.complete(r)) {
            auto v = game.decks.meters[i];
            throw std::runtime_error(std::format("unsolved deck {} reads {} {} {}", r, v.a, v.b, v.c));
        }
        const auto camera = d.slot == 0
                                ? viewAt(c + Vec3{3.8f, 2.25f, -6.1f * s}, c + Vec3{-4.1f, s * 4.f + 2.0f, 5.3f * s})
                                : viewAt(c + Vec3{4.8f, 2.3f, 6.54f}, c + Vec3{-3.8f, 1.76f, -4.6f});
        shot(std::format("deck-{:02}", r).c_str(), camera, 2);
        if (r == 19)
            shot("spectral-gallery", viewAt(c + Vec3{-5.25f, 2.55f, -3.65f}, c + Vec3{.65f, 2.52f, 7.65f}), 32);
        if (r == 47)
            shot("capillary-gallery", viewAt(c + Vec3{-5.26f, 2.59f, .75f}, c + Vec3{1.15f, 1.61f, 6.62f}), 32);
        if (r == 25 || r == 29)
            shot(r == 25 ? "hud-lower" : "hud-upper", camera, 2);
        if (up) {
            go(3, -.05f);
            game.use(24 + i * 4 + 3);
            idle(330);
            require(player.position().y < d.base + .3f, "lift did not return");
        }
        if (hasElevator(r)) {
            go(3, .72f);
            go(5.1f, .72f);
            go(5.1f, -1.01f);
            for (int j = 0; j < 180 && player.position().y < d.base + 3.14f; j++)
                tick({0, 1, false, false});
            require(player.position().y >= d.base + 3.14f, "ladder ascent");
            idle(6);
            bool facingOutward = r % 8 == 1;
            if (facingOutward)
                player.look(3.14159265f / .00205f, 0);
            for (int j = 0; j < 245 && player.position().y > d.base + .03f; j++)
                tick({0, facingOutward ? 1.f : -1.f, false, false});
            if (facingOutward)
                player.look(-3.14159265f / .00205f, 0);
            require(player.position().y <= d.base + .03f, "ladder descent");
            go(5.1f, .72f);
        }
        if (d.slot == 0)
            go(1.09f, lineZ);
        else {
            go(player.position().x - c.x, 0);
            go(0, 0);
        }
    };
    require(game.localDone(hub) && !game.gateOpen(hub), "hub should wait for both wings");
    for (int sideIndex = 0; sideIndex < 2; sideIndex++) {
        int foyer = 18 + g * 8 + 4 * sideIndex;
        auto d = deckRoom(foyer);
        float z = d.entrance.z, s = float(d.side);
        auto hall = deckRoom(foyer + 1);
        // Stay inside the service aisle while passing the old machines.
        moveTo(x - 1.05f, player.position().z);
        moveTo(x - 1.05f, z - s * 1.35f);
        moveTo(x + 1.09f, z - s * 1.35f);
        openBranch(foyer);
        moveTo(x + 1.09f, z + s * 2.8f);
        solve(foyer);
        moveTo(x + 1.09f, z + s * 15.99f);
        idle(20);
        require(std::abs(player.position().y - (floorY + s * 5.4f)) < .05f, "stairs failed");
        openBranch(foyer + 1);
        moveTo(x + 1.09f, hall.center.z);
        solve(foyer + 1);
        for (int t : {2, 3}) {
            int child = foyer + t;
            auto c = deckRoom(child).center;
            openBranch(child);
            moveTo(c.x, c.z);
            solve(child);
            moveTo(x, hall.center.z);
        }
        moveTo(x + 1.09f, hall.center.z);
        moveTo(x + 1.09f, z + s * 1.3f);
        moveTo(x + 1.09f, z - s * 1.3f);
        moveTo(x - 1.05f, z - s * 1.3f);
        moveTo(x - 1.05f, -5.f);
        if (sideIndex == 0)
            require(!game.gateOpen(hub), "one branch incorrectly opened forward gate");
    }
    require(game.gateOpen(hub), "junction exit locked");
};
