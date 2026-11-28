void addBenchBeam(Builder &b, int room) {
    // Reuse the original beam and impact meshes so both benches share scattering and refraction materials.
    const std::size_t previous = b.scene.instances.size();
    for (std::size_t i = 0; i < previous; ++i) {
        Instance v = b.scene.instances[i];
        if (v.firstRoom != rooms::optics || (v.motion != Motion::Beam && v.motion != Motion::Impact))
            continue;
        v.firstRoom = v.lastRoom = room;
        if (room == mirrorPool::room && v.motion == Motion::Beam && v.motionIndex >= 2)
            continue;
        b.scene.instances.push_back(v);
    }
}

// Both galleries and the open throat use the tracer's coordinate frame.
void buildLightWell(Builder &b) {
    using namespace lightWell;
    const Vec3 c = deck_room(room).center;
    auto box = [&](Finish f, Vec3 at, Vec3 size, bool solid = false) { b.box(f, c + at, size, solid); };
    auto pipe = [&](Finish f, Vec3 a, Vec3 z, float radius) { b.tube(f, c + a, c + z, radius, 20); };
    const float width = east - west, mid = (east + west) * .5f, height = ceiling - lower;
    box(Tile, {mid, lower - .12f, 0}, {width, .24f, endZ * 2}, true);
    box(Gunmetal, {mid, ceiling + .1f, 0}, {width, .2f, endZ * 2}, true);
    box(Enamel, {east + .09f, lower + height * .5f, 0}, {.18f, height, endZ * 2}, true);
    for (float sign : {-1.f, 1.f}) {
        box(Gunmetal, {mid, lower + height * .5f, sign * (endZ + .085f)}, {width, height, .17f}, true);
        box(Violet, {east - .05f, lower + 2.5f, sign * 4.45f}, {.05f, .07f, 7.25f});
    }
    const float x0 = mirrorB.x - holeX, x1 = mirrorB.x + holeX, z0 = mirrorB.z - holeZ, z1 = mirrorB.z + holeZ;
    auto floor = [&](float a, float bX, float lo, float hi) {
        box(Walkway, {(a + bX) * .5f, -slab * .5f, (lo + hi) * .5f}, {bX - a, slab, hi - lo}, true);
    };
    floor(west, x0, -endZ, endZ);
    floor(x1, east, -endZ, endZ);
    floor(x0, x1, -endZ, z0);
    floor(x0, x1, z1, endZ);
    for (float x : {x0, x1}) {
        box(Amber, {x, .022f, mirrorB.z}, {.06f, .044f, 2 * holeZ + .10f});
        box(Iron, {x, .83f, mirrorB.z}, {.07f, .08f, 2 * holeZ}, true);
        for (float z : {z0, z1}) {
            pipe(Copper, {x, lower, z}, {x, .89f, z}, .048f);
            box(Iron, {x, .41f, z}, {.075f, .82f, .075f}, true);
        }
    }
    for (float z : {z0, z1})
        box(Iron, {mirrorB.x, .83f, z}, {2 * holeX, .08f, .07f}, true);
    for (int j = 0; j < 10; ++j)
        box(j % 2 ? Pearl : Violet, {x1, -.5f * j - .30f, mirrorB.z + holeZ}, {.14f, .045f, .14f});
    for (float heightMark : {-1.4f, -2.8f}) {
        for (float x : {x0, x1})
            pipe(Iron, {x, heightMark, z0}, {x, heightMark, z1}, .024f);
        for (float z : {z0, z1})
            pipe(Iron, {x0, heightMark, z}, {x1, heightMark, z}, .024f);
    }
    // The drop mirror hangs from a side trunnion so its exit pupil is clear underneath.
    pipe(Iron, mirrorB + Vec3{0, 0, .78f}, {mirrorB.x, mirrorB.y, z1 + .53f}, .10f);
    box(Iron, {mirrorB.x, .77f, z1 + .50f}, {.21f, 1.54f, .24f}, true);
    box(Black, {mirrorA.x, .69f, mirrorA.z}, {.30f, 1.38f, .33f}, true);
    box(Gunmetal, source + Vec3{0, 0, .44f}, {.68f, .54f, .75f}, true);
    box(Iron, source + Vec3{0, -.85f, .48f}, {.28f, 1.32f, .30f}, true);
    for (int rib = 0; rib < 4; ++rib)
        pipe(rib == 0 ? Pearl : Copper, source + Vec3{0, 0, .23f + rib * .14f}, source + Vec3{0, 0, .27f + rib * .14f},
             .37f);
    b.sign(Mark, "TX", c + source + Vec3{-.15f, .10f, .823f}, .026f);
    pipe(Copper, source, source + Vec3{0, 0, .22f}, .28f);
    b.group(room, Motion::ShaftSignal);
    pipe(Beam, source - Vec3{0, 0, .01f}, source + Vec3{0, 0, .01f}, .18f);
    b.group(room);
    for (int i = 0; i < 2; ++i) {
        b.group(room, Motion::ShaftMirror, -1, i, c + (i ? mirrorB : mirrorA));
        // Local +X is the front normal, +Z spans the polished face.
        b.quad(Silver, {0, -mirrorHeight, -mirrorWidth}, {0, mirrorHeight, -mirrorWidth},
               {0, mirrorHeight, mirrorWidth}, {0, -mirrorHeight, mirrorWidth});
        for (float sign : {-1.f, 1.f}) {
            b.box(Pearl, {0, sign * (mirrorHeight + .04f), 0}, {.09f, .08f, 2 * mirrorWidth + .16f});
            b.box(Copper, {0, 0, sign * (mirrorWidth + .04f)}, {.09f, 2 * mirrorHeight, .08f});
        }
        b.group(room);
    }
    pipe(Iron, {prism.x, lower, prism.z}, prism - Vec3{0, .68f, 0}, .48f);
    pipe(Copper, prism - Vec3{0, .7f, 0}, prism - Vec3{0, .60f, 0}, .65f);
    b.group(room, Motion::ShaftPrism, -1, 0, c + prism);
    for (const auto &f : facets())
        b.triangle(GlassA, f.a, f.b, f.c);
    b.group(room);
    box(Black, detector - Vec3{0, 0, .17f}, {1.6f, 1.58f, .32f}, true);
    box(Iron, {detector.x, lower + .47f, detector.z - .17f}, {.30f, .94f, .29f}, true);
    pipe(Copper, detector - Vec3{0, 0, .04f}, detector, rxRadius + .055f);
    pipe(Black, detector, detector + Vec3{0, 0, .009f}, rxRadius);
    b.sign(Mark, "RX", c + detector + Vec3{-.22f, .66f, .02f}, .030f);
    b.group(room, Motion::ShaftSignal, -1, 1);
    pipe(Jade, detector + Vec3{0, 0, .012f}, detector + Vec3{0, 0, .024f}, rxRadius);
    b.group(room);
    constexpr std::string_view controls[]{"AZIMUTH", "TILT", "PRISM"};
    for (int i = 0; i < 3; ++i) {
        Vec3 foot = lightWell::consoles[i];
        box(Gunmetal, foot + Vec3{0, .49f, 0}, {1.05f, .98f, .62f}, true);
        box(i == 2 ? Violet : Amber, foot + Vec3{0, 1.02f, 0}, {.35f, .10f, .29f});
        for (float sign : {-1.f, 1.f})
            b.sign(Mark, controls[i], c + foot + Vec3{-sign * controls[i].size() * .061f, .79f, sign * .32f}, .020f,
                   {sign, 0, 0});
    }
    for (float y : {.0f, lower}) {
        const float z = y == 0 ? 6.7f : -6.8f;
        b.sign(Mark, y == 0 ? "MIRROR GALLERY" : "PRISM GALLERY", c + Vec3{13.92f, y + 2.68f, z - 1.23f}, .037f,
               {0, 0, 1});
        box(Black, {14.f, y + 2.54f, z}, {.10f, .48f, 3.15f});
        box(y == 0 ? Ivory : Violet, {mid, y + 3.50f, z}, {3.1f, .07f, .16f});
        b.light(c + Vec3{mid, y + 3.38f, z}, y == 0 ? Vec3{9, 8, 7} : Vec3{6, 4, 10}, .32f);
    }
    b.light(c + Vec3{10.85f, lower + 2.8f, 2.55f}, {2, 6, 7}, .25f);
    b.light(c + source, {1.4f, 7.3f, 3.3f}, .11f);
    b.scene.lamps.back().energy.w = gpu::kShaftSpot;
    for (int landing = 0; landing < 2; ++landing) {
        const float y = landing ? lower : 0.f, z = landing ? -7.00f : 6.72f;
        box(Black, {west - .12f, y + 3.64f, z}, {.09f, .48f, 2.97f});
        b.sign(Mark, landing ? "B1 PRISM" : "00 MIRRORS", c + Vec3{west - .18f, y + 3.78f, z - 1.13f}, .034f,
               {0, 0, 1});
        box(landing ? Violet : Amber, {west - .14f, y + 2.82f, z - 1.47f}, {.08f, .52f, .055f});
    }
    addBenchBeam(b, room);
}

// A flooded optical bench in the space between two landings of the press gallery.
void buildMirrorPool(Builder &b) {
    using namespace mirrorPool;
    const Vec3 c = deck_room(room).center;
    auto box = [&](Finish f, Vec3 at, Vec3 size, bool solid = false) { b.box(f, c + at, size, solid); };
    auto tube = [&](Finish f, Vec3 a, Vec3 z, float r) { b.tube(f, c + a, c + z, r, 24); };
    constexpr float end = 8.88f, roof = 4.15f, mid = (west + east) * .5f, w = east - west;
    box(BasinTile, {mid, lower - .13f, 0}, {w, .26f, 2 * end}, true);
    box(Gunmetal, {mid, roof + .12f, 0}, {w, .24f, 2 * end}, true);
    box(Enamel, {east + .09f, (lower + roof) * .5f, 0}, {.18f, roof - lower, 2 * end}, true);
    for (float z : {-end, end})
        box(Gunmetal, {mid, (lower + roof) * .5f, z}, {w, roof - lower, .16f}, true);
    auto deck = [&](float a, float h, float z, float k) {
        box(Walkway, {(a + h) * .5f, -.12f, (z + k) * .5f}, {h - a, .24f, k - z}, true);
    };
    deck(west, x0, -end, end);
    deck(x1, east, -end, end);
    deck(x0, x1, -end, z0);
    deck(x0, x1, z1, end);
    for (float x : {x0, x1}) {
        box(Copper, {x, .03f, (z0 + z1) * .5f}, {.12f, .06f, z1 - z0});
        // A low glazed sill leaves the view from the hold valve unobstructed.
        box(GlassA, {x, .28f, (z0 + z1) * .5f}, {.075f, .56f, z1 - z0}, true);
        for (float z : {z0, z1})
            tube(Iron, {x, lower, z}, {x, .70f, z}, .075f);
    }
    for (float z : {z0, z1}) {
        box(Black, {(x0 + x1) * .5f, .75f, z}, {x1 - x0, .07f, .08f}, true);
        box(Amber, {(x0 + x1) * .5f, .015f, z}, {x1 - x0, .045f, .09f});
    }
    const float waterDepth = waterBase + maxLevel - lower + .12f;
    for (float x : {x0, x1})
        box(GlassA, {x, lower + waterDepth * .5f, (z0 + z1) * .5f}, {.09f, waterDepth, z1 - z0}, true);
    for (float z : {z0, z1})
        box(GlassA, {(x0 + x1) * .5f, lower + waterDepth * .5f, z}, {x1 - x0, waterDepth, .09f}, true);
    // Basin steps meet the lower service walkway through a short stair over the rim.
    for (int i = 0; i < 18; ++i) {
        float h = (i + 1) * waterDepth / 18.f;
        box(Iron, {x1 - .62f, lower + h * .5f, z0 + .35f + i * .39f}, {1.02f, h, .4f}, true);
        box(Walkway, {x1 + .56f, lower + h * .5f, z0 + .35f + i * .39f}, {1.0f, h, .4f}, true);
    }
    box(Stripe, {x1, lower + waterDepth + .04f, z0 + 6.98f}, {2.14f, .08f, .88f}, true);
    b.scene.pools.push_back(
        {room, world({(x0 + x1) * .5f, waterBase, (z0 + z1) * .5f}), (x1 - x0) * .5f, (z1 - z0) * .5f, false, true});
    b.group(room, Motion::MirrorWater);
    b.quad(Water, world({x0, waterBase, z0}), world({x0, waterBase, z1}), world({x1, waterBase, z1}),
           world({x1, waterBase, z0}));
    b.group(room, Motion::MirrorFloat);
    const Vec3 base{mirror.x, floatTop, mirror.z};
    b.scene.mirrorFloatBox = b.scene.collision.size();
    box(Stripe, base - Vec3{0, .125f, 0}, {2.39f, .25f, 2.38f}, true);
    for (float side : {-1.f, 1.f}) {
        tube(Copper, base + Vec3{side * .98f, -.20f, -1.12f}, base + Vec3{side * .98f, -.20f, 1.12f}, .21f);
        tube(Iron, base + Vec3{side * .84f, 0, 0}, mirror + Vec3{side * .84f, 0, 0}, .048f);
    }
    const Vec3 dx{.81f, 0, 0}, slope{0, .73f * normal.y, -.73f * normal.z};
    b.quad(Silver, world(mirror - dx - slope), world(mirror + dx - slope), world(mirror + dx + slope),
           world(mirror - dx + slope));
    for (float sign : {-1.f, 1.f}) {
        tube(Pearl, mirror + dx * sign - slope, mirror + dx * sign + slope, .034f);
        tube(Copper, mirror + slope * sign - dx, mirror + slope * sign + dx, .038f);
    }
    b.scene.mirrorFaceBox = b.scene.collision.size();
    b.scene.collision.push_back({world(mirror - Vec3{.84f, .52f, .52f}), world(mirror + Vec3{.84f, .52f, .52f})});
    b.group(room);
    tube(Gunmetal, source, source + Vec3{0, .76f, 0}, .35f);
    tube(Copper, source, source + Vec3{0, .14f, 0}, .40f);
    box(Black, mirrorPool::receiver + Vec3{0, 0, .095f}, {1.96f, 4.88f, .19f}, true);
    for (int j = -5; j <= 5; ++j)
        box(j ? Pearl : Amber, mirrorPool::receiver + Vec3{.79f, j * .40f, -.025f}, {j ? .20f : .36f, .035f, .04f});
    tube(Copper, mirrorPool::receiver + Vec3{0, 0, .018f}, mirrorPool::receiver - Vec3{0, 0, .012f}, radius + .07f);
    tube(Black, mirrorPool::receiver - Vec3{0, 0, .013f}, mirrorPool::receiver - Vec3{0, 0, .024f}, radius);
    b.sign(Mark, "RX", world(mirrorPool::receiver + Vec3{.21f, .71f, -.022f}), .025f, {-1, 0, 0});
    b.group(room, Motion::PoolSignal);
    tube(Beam, source, source - Vec3{0, .023f, 0}, .20f);
    b.group(room, Motion::PoolSignal, -1, 1);
    tube(Jade, mirrorPool::receiver - Vec3{0, 0, .025f}, mirrorPool::receiver - Vec3{0, 0, .035f}, radius);
    b.group(room);
    box(Gunmetal, pump + Vec3{0, .55f, 0}, {1.18f, 1.10f, .72f}, true);
    box(Jade, pump + Vec3{0, 1.14f, 0}, {.35f, .09f, .34f});
    b.sign(Mark, "PUMP", world(pump + Vec3{-.32f, .92f, .369f}), .023f);
    const Vec3 outlet{x0 + .6f, waterBase + maxLevel + .24f, z0 + .4f};
    tube(Copper, pump + Vec3{.46f, .61f, 0}, {outlet.x, lower + .61f, pump.z}, .17f);
    tube(Copper, {outlet.x, lower + .61f, pump.z}, {outlet.x, outlet.y + .33f, pump.z}, .17f);
    tube(Copper, {outlet.x, outlet.y + .33f, pump.z}, outlet + Vec3{0, .33f, 0}, .17f);
    tube(Iron, outlet + Vec3{0, .33f, 0}, outlet, .20f);
    b.group(room, Motion::ReturnJet, -1, 0, world(outlet));
    b.tube(GlassB, {0, -1, 0}, {0, 0, 0}, .10f, 12);
    b.group(room);
    box(Black, valve + Vec3{0, .40f, 0}, {.46f, .80f, .45f}, true);
    box(Amber, valve + Vec3{0, .84f, 0}, {.37f, .08f, .33f});
    b.sign(Mark, "HOLD", world(valve + Vec3{.19f, .69f, -.235f}), .014f, {-1, 0, 0});
    for (int i = 0; i < 2; ++i) {
        const float y = i ? lower : 0, z = i ? -7.1f : 6.7f;
        box(Black, {west - .11f, y + 3.58f, z}, {.12f, .47f, 2.92f});
        b.sign(Mark, i ? "B1 PUMP" : "00 SIGHT", world({west - .18f, y + 3.75f, z - .78f}), .03f, {0, 0, 1});
        box(i ? Jade : Amber, {mid, y + 3.72f, z}, {3.16f, .09f, .14f});
        b.light(world({mid, y + 3.55f, z}), i ? Vec3{4, 14, 11} : Vec3{14, 9, 4}, .35f);
    }
    for (float z : {-2.5f, 3.35f}) {
        box(Jade, {east - .14f, -2.48f, z}, {.07f, .07f, 3.02f});
        b.light(world({east - .42f, -2.12f, z}), {3, 8, 12}, .24f);
    }
    b.light(world(mirrorPool::receiver), {3, 13, 9}, .17f);
    b.scene.lamps.back().energy.w = gpu::kShaftSpot;
    addBenchBeam(b, room);
}

// Freight shaft, pump landing and the flooded return through the relay gallery.
void buildPumpBay(Builder &b, int r) {
    using namespace transferPump;
    const Vec3 c = deck_room(r).center;
    if (r == store_room) {
        b.box(Black, c + Vec3{3.f, .86f, 2.68f}, {1.87f, .46f, .10f});
        b.box(Iron, c + Vec3{3.f, .36f, 2.71f}, {.14f, .72f, .14f});
        b.sign(Mark, "PUMP SPARES", c + Vec3{3.79f, 1.035f, 2.62f}, .023f, {-1, 0, 0});
        return;
    }
    if (r == lift_room) {
        const Vec3 p = elevator_position(r);
        for (float x : {-1.44f, 1.44f}) {
            b.box(Iron, p + Vec3{x, 3.22f, -1.18f}, {.15f, 6.44f, .17f}, true);
            b.box(Amber, p + Vec3{x, 2.76f, -1.07f}, {.055f, 5.39f, .035f});
        }
        for (Vec3 panel : {p + Vec3{-1.81f, 0, -.98f}, p + Vec3{1.30f, travel, 2.08f}}) {
            b.box(Black, panel + Vec3{0, .61f, 0}, {.36f, 1.22f, .23f}, true);
            b.box(Amber, panel + Vec3{0, 1.25f, 0}, {.25f, .08f, .23f});
        }
        b.group(r, Motion::Platform, -1, r - mainRooms);
        b.scene.elevators[r - mainRooms] = b.scene.collision.size();
        b.box(Stripe, p + Vec3{0, .015f, 0}, {3.0f, .17f, 2.54f}, true);
        for (float x : {-1.43f, 1.43f})
            b.box(Jade, p + Vec3{x, .11f, 0}, {.055f, .03f, 2.35f});
        b.group(r);
        b.box(Walkway, c + Vec3{3.55f, -.15f, -4.38f}, {3.02f, .30f, 3.80f}, true);
        const Vec3 socket = transferPump::socket();
        b.box(Gunmetal, socket - Vec3{0, .69f, 0}, {1.48f, .96f, .98f}, true);
        b.tube(Copper, socket - Vec3{0, .26f, 0}, socket - Vec3{0, .14f, 0}, .54f, 28);
        b.tube(Black, socket - Vec3{0, .14f, 0}, socket - Vec3{0, .10f, 0}, .41f, 28);
        b.sign(Mark, "IMPELLER", socket + Vec3{.50f, -.43f, -.505f}, .024f, {-1, 0, 0});
        b.tube(Copper, socket + Vec3{.52f, -.54f, 0}, socket + Vec3{2.35f, -.54f, 0}, .20f);
        b.tube(Copper, socket + Vec3{2.35f, -.54f, 0}, socket + Vec3{2.35f, -4.8f, 0}, .20f);
        b.sign(Mark, "00 TRANSFER PUMP", c + Vec3{2.0f, 2.05f, -2.58f}, .032f, {-1, 0, 0});
        b.box(Black, c + Vec3{.7f, 1.88f, -2.53f}, {3.28f, .55f, .07f});
        const Vec3 gauge = socket + Vec3{.88f, -.49f, .04f};
        b.box(Black, gauge + Vec3{0, 1.28f, .08f}, {.32f, 2.79f, .11f});
        for (int n = 0; n <= 8; ++n)
            b.box(Pearl, gauge + Vec3{.13f, .04f + head * n / 8.f, 0}, {.12f, .027f, .08f});
        b.group(r, Motion::ReturnLevel);
        b.box(Jade, gauge + Vec3{-.038f, .04f, -.03f}, {.22f, .069f, .10f});
        b.group(r);
        b.light(socket + Vec3{-.72f, 1.65f, -.36f}, {14, 7, 2.6f}, .28f);
        return;
    }
    if (r != dock_room)
        return;
    const Vec3 raft = floatBase();
    const auto at = [&](float x, float y, float z) { return c + Vec3{x, y, z}; };
    b.scene.pools.push_back({r, at(-.78f, .15f, -5.97f), 2.27f, 2.72f});
    b.group(r, Motion::ReturnLevel);
    b.quad(Water, at(-3.05f, .15f, -8.69f), at(-3.05f, .15f, -3.25f), at(1.49f, .15f, -3.25f), at(1.49f, .15f, -8.69f));
    b.group(r);
    const Vec3 outlet = spout();
    b.tube(Copper, outlet + Vec3{-1.85f, .32f, 0}, outlet + Vec3{0, .32f, 0}, .12f);
    b.tube(Iron, outlet, outlet + Vec3{0, .36f, 0}, .14f);
    b.group(r, Motion::ReturnJet, -1, 0, outlet);
    b.tube(GlassB, {0, -1, 0}, {0, 0, 0}, .079f, 12);
    b.group(r);
    for (float x : {-3.11f, 1.55f}) {
        b.box(GlassA, at(x, 1.34f, -5.97f), {.12f, 2.68f, 5.54f}, true);
        b.box(Copper, at(x, 2.69f, -5.97f), {.16f, .075f, 5.54f});
        for (float z : {-3.55f, -8.37f})
            b.tube(Iron, at(x, 0, z), at(x, 3.3f, z), .078f);
    }
    b.box(BasinTile, at(-.78f, .048f, -5.97f), {4.64f, .09f, 5.56f}, true);
    b.box(Iron, at(-.78f, 1.32f, -3.26f), {4.74f, 2.64f, .13f}, true);
    // Maintenance steps on the tank wall let a player who drops into the dry dock climb back out.
    for (int j = 0; j < 14; ++j) {
        float top = std::max(.10f, transferPump::sill * float(j) / 13.f);
        b.box(Iron, at(-2.31f, top * .5f, -8.48f + j * .39f), {1.06f, top, .40f}, true);
    }
    b.box(Walkway, at(-1.81f, sill - .12f, -2.385f), {1.80f, .24f, 1.65f}, true);
    for (int j = 0; j < 14; ++j) {
        const float top = .20f * (j + 1);
        b.box(Walkway, at(6.12f - j * .39f, top * .5f, -2.26f), {.40f, top, 1.65f}, true);
    }
    b.box(Walkway, at(-.03f, sill - .12f, -2.56f), {1.76f, .24f, 1.93f}, true);
    b.group(r, Motion::Pontoon);
    b.scene.pontoonBox = b.scene.collision.size();
    b.box(Walkway, raft - Vec3{0, .12f, 0}, {2.10f, .24f, 4.90f}, true);
    for (float x : {-.93f, .93f}) {
        b.box(Amber, raft + Vec3{x, .012f, 0}, {.09f, .024f, 4.76f});
        b.tube(Copper, raft + Vec3{x, -.18f, -2.32f}, raft + Vec3{x, -.18f, 2.32f}, .17f);
    }
    b.group(r);
    b.group(r, Motion::ServiceShutter);
    b.scene.shutterBox = b.scene.collision.size();
    b.box(Gunmetal, at(0, sill + 1.625f, -8.91f), {2.80f, 3.25f, .19f}, true);
    b.box(Stripe, at(0, sill + .30f, -8.79f), {2.72f, .19f, .05f});
    b.group(r);
    b.box(Walkway, at(0, sill - .16f, -11.30f), {3.66f, .32f, 5.94f}, true);
    b.box(Gunmetal, at(0, sill + 3.2f, -11.70f), {3.66f, .23f, 5.60f}, true);
    for (float x : {-1.75f, 1.75f}) {
        b.box(Enamel, at(x, sill + 1.55f, -11.66f), {.16f, 3.12f, 5.65f}, true);
        b.box(Jade, at(x * .94f, sill + 2.61f, -11.7f), {.08f, .10f, 5.2f});
    }
    b.box(Iron, at(0, sill + 1.5f, -14.37f), {3.62f, 3.10f, .20f}, true);
    const Vec3 handle = bypass();
    b.box(Black, handle + Vec3{0, .61f, -.59f}, {1.35f, 1.22f, .63f}, true);
    b.box(Amber, handle + Vec3{0, 1.30f, -.54f}, {.42f, .16f, .24f});
    b.sign(Mark, "BYPASS", handle + Vec3{-.36f, 1.03f, -.26f}, .021f);
    b.light(at(0, sill + 2.74f, -12.65f), {3, 12, 9}, .32f);
    b.box(Black, at(3.12f, sill + 2.32f, -8.755f), {2.62f, .41f, .065f});
    b.sign(Mark, "FLOOD RETURN", at(1.94f, sill + 2.45f, -8.71f), .032f);
}

// One room of a side circuit: shell, stairs or floor, consoles, lift, the instrument on show and its door.
void buildDeck(Builder &b, int r) {
    using namespace sideRoom;
    const auto d = deck_room(r);
    const int i = r - mainRooms;
    const auto c = d.center;
    const int side = d.side;
    const float low = d.slot == 0 ? std::min(floorY, floorY + side * 5.4f) : d.base;
    const float high = (d.slot == 0 ? std::max(floorY, floorY + side * 5.4f) : d.base) + 7.1f;
    constexpr int finishesByRoom[]{3, 0, 1, 1, 2, 2, 3, 2, 0, 3, 0, 1, 2, 2, 3, 2,
                                   1, 3, 1, 0, 2, 3, 1, 3, 1, 3, 0, 1, 2, 0, 3, 0};
    int style = finishesByRoom[i];
    Finish wall = style == 0 ? Plaster : style == 1 ? Enamel : style == 2 ? Limestone : Gunmetal;
    Finish trim = style == 0 ? Jade : style == 1 ? Violet : style == 2 ? Amber : Ivory;
    auto W = [&](float x, float y, float z) { return c + Vec3{x, y, z}; };
    b.group(r);
    auto wallPanel = [&](bool nx, int sign, bool opening, float bottom) {
        float length = nx ? 18.f : 14.f, limit = length * .5f;
        auto piece = [&](float a, float z, float y0, float y1) {
            if (y1 - y0 < .02f)
                return;
            Vec3 p{c.x, (y0 + y1) * .5f, c.z};
            if (nx) {
                p.x += sign * 6.90f;
                p.z += (a + z) * .5f;
            } else {
                p.z += sign * 8.90f;
                p.x += (a + z) * .5f;
            }
            b.box(wall, p, nx ? Vec3{.20f, y1 - y0, z - a} : Vec3{z - a, y1 - y0, .20f}, true);
        };
        if (nx && sign == 1 && (r == lightWell::room || r == mirrorPool::room)) {
            // Two landings onto the same light well, one at each end of the existing staircase.
            piece(-limit, -8.50f, low - .4f, high);
            piece(-8.50f, -5.55f, low + 3.3f, high);
            piece(-5.55f, 5.20f, low - .4f, high);
            piece(5.20f, 8.25f, low - .4f, d.base);
            piece(5.20f, 8.25f, d.base + 3.3f, high);
            piece(8.25f, limit, low - .4f, high);
            return;
        }
        if (!opening) {
            piece(-limit, limit, low - .4f, high);
            return;
        }
        piece(-limit, -1.42f, low - .4f, high);
        piece(1.42f, limit, low - .4f, high);
        piece(-1.42f, 1.42f, low - .4f, bottom);
        piece(-1.42f, 1.42f, bottom + 3.8f, high);
    };
    for (int s : {-1, 1}) {
        wallPanel(true, s, d.slot == 1 || (d.slot == 2 && s == 1) || (d.slot == 3 && s == -1), d.base);
        wallPanel(false, s, d.slot == 0 || (d.slot == 1 && s == -side) || (r == transferPump::dock_room && s == -1),
                  r == transferPump::dock_room && s == -1 ? d.base + transferPump::sill
                  : d.slot == 0 && s == side             ? floorY + side * 5.4f
                                                         : d.base);
    }
    b.box(Gunmetal, {c.x, high + .14f, c.z}, {14, .28f, 18}, true);
    if (d.slot == 0) {
        auto step = [&](float a, float end, float y) {
            float z = d.entrance.z + side * (a + end) * .5f;
            b.box(style == 2 ? Limestone : Walkway, {c.x, y - .21f, z}, {13.75f, .42f, end - a + .008f}, true);
        };
        step(0, 4.5f, floorY);
        for (int j = 0; j < 27; j++) {
            float a = 4.5f + j * .4f, y = floorY + side * (j + 1) * .2f;
            step(a, a + .4f, y);
            b.box(j % 5 == 0 ? trim : Mark, {c.x, y + .009f, d.entrance.z + side * (a + .12f)}, {2.1f, .015f, .044f});
        }
        step(15.3f, 18, floorY + side * 5.4f);
        for (float x : {-5.9f, 5.9f})
            b.tube(Copper, {c.x + x, floorY + 1.0f, d.entrance.z + side * 4.5f},
                   {c.x + x, floorY + 1.0f + side * 5.4f, d.entrance.z + side * 15.3f}, .075f);
    } else
        b.box(style == 2 ? Limestone : Tile, W(0, -.22f, 0), {14, .44f, 18}, true);
    buildPumpBay(b, r);
    if (r == lightWell::room)
        buildLightWell(b);
    if (r == mirrorPool::room)
        buildMirrorPool(b);
    for (float x : {-5.8f, 5.8f}) {
        b.box(Black, {c.x + x, high - .18f, c.z}, {.52f, .32f, 15.8f});
        b.box(style == 2 ? Filament : trim, {c.x + x, high - .36f, c.z}, {.20f, .05f, 14.9f});
        b.light({c.x + x, high - .68f, c.z},
                style == 0   ? Vec3{14, 16, 18}
                : style == 1 ? Vec3{8, 11, 20}
                : style == 2 ? Vec3{17, 8, 3}
                             : Vec3{7, 16, 14},
                .28f);
        if (style == 2)
            b.scene.lamps.back().energy.w = 1.f + float(i);
    }
    for (float z : {-6.f, -1.9f, 2.2f, 6.35f}) {
        // Prefabricated ribs leave the centre aisle and all hatch openings clear.
        if (style == 0) {
            b.box(Pearl, {c.x, high - .20f, c.z + z}, {13.3f, .26f, .12f});
            for (float sign : {-1.f, 1.f})
                b.box(Black, {c.x + sign * 4.65f, high - .19f, c.z + z + .37f}, {1.72f, .27f, .54f});
        } else if (style == 2) {
            for (float sign : {-1.f, 1.f}) {
                b.tube(Iron, {c.x + sign * 6.53f, high - 2.5f, c.z + z}, {c.x + sign * 4.55f, high - .30f, c.z + z},
                       .14f, 8);
            }
            b.box(Copper, {c.x, high - .32f, c.z + z}, {9.4f, .14f, .15f});
        } else if (style == 1) {
            b.box(Silver, {c.x, high - .1f, c.z + z}, {11.3f, .08f, 2.14f});
            b.box(Violet, {c.x, high - .20f, c.z + z + 1.16f}, {7.90f, .09f, .051f});
        } else {
            for (float sign : {-1.f, 1.f})
                b.tube(Copper, {c.x + sign * 3.2f, high - .64f, c.z + z - 1.7f},
                       {c.x + sign * 3.2f, high - .64f, c.z + z + 1.69f}, .17f);
        }
    }
    // Rooms that look at the sky have a viewport.
    if (d.slot != 0 &&
        (i == zenithReader || i == lensTower || i == aerialMast || i == beaconLens || i == flightRecorder)) {
        auto port = W(-1.1f, 3.62f, -8.67f);
        b.box(Iron, port, {8.4f, 4.2f, .20f});
        b.box(Viewport, port + Vec3{0, 0, .12f}, {7.94f, 3.74f, .04f});
        for (float x : {-2.05f, 2.05f})
            b.box(Pearl, port + Vec3{x, 0, .187f}, {.15f, 3.87f, .11f});
    }
    if (rhythmic(r)) {
        for (int key = 0; key < 3; ++key) {
            Vec3 p = device_position(r, key);
            float y = floorInput(r, key) ? .27f : 1.55f;
            b.box(Black, p + Vec3{0, y, 0}, {1.28f, .15f, .32f});
            for (int beat = 0; beat < 4; ++beat) {
                b.group(r, Motion::Fixed, -1, beat);
                b.box(BeatLamp, p + Vec3{(beat - 1.5f) * .31f, y + .055f, 0}, {.20f, .14f, .34f});
            }
            b.group(r);
        }
    }
    if (i == zenithReader) {
        const Vec3 scan = cargoReceiver(r);
        for (int sign : {-1, 1}) {
            const Vec3 head = scan + Vec3{sign * .96f, 0, 0};
            b.box(Iron, head - Vec3{0, .76f, 0}, {.19f, 1.52f, .32f}, true);
            b.box(CargoLamp, head + Vec3{0, .20f, 0}, {.15f, .06f, .21f});
            b.box(Silver, head, {.34f, .35f, .38f});
            b.box(Jade, head - Vec3{sign * .18f, 0, 0}, {.035f, .19f, .23f});
        }
        b.tube(Jade, scan - Vec3{.8f, 0, 0}, scan + Vec3{.8f, 0, 0}, .018f, 8);
        b.light(scan + Vec3{0, .24f, 0}, {1.3f, 6, 5}, .18f);
    }
    if (i == gasChromatograph) {
        const Vec3 inlet = cargoReceiver(r);
        // Four lips leave the centre open for the descending sample.
        for (int sign : {-1, 1}) {
            b.box(Amber, inlet + Vec3{sign * .94f, 0, 0}, {.16f, .12f, 2.04f}, true);
            b.box(Copper, inlet + Vec3{0, 0, sign * .94f}, {1.72f, .12f, .16f}, true);
            b.box(Iron, inlet + Vec3{sign * .94f, -.67f, .94f}, {.13f, 1.34f, .13f}, true);
        }
        b.box(Gunmetal, inlet - Vec3{0, 1.27f, 0}, {2.04f, .14f, 2.04f}, true);
        b.group(r, Motion::Fixed, -1, 1);
        b.box(CargoLamp, inlet + Vec3{0, -.12f, .94f}, {1.5f, .09f, .14f});
        b.group(r);
        b.light(inlet - Vec3{0, .32f, 0}, {8, 3, 1}, .16f);
    }
    float labelWidth = instrument(r).name.size() * .51f;
    b.box(Black, {c.x + 6.787f, high - 1.24f, c.z - 6.65f + labelWidth * .5f}, {.022f, .82f, labelWidth + .24f});
    b.sign(Mark, instrument(r).name, {c.x + 6.767f, high - .95f, c.z - 6.65f}, .085f, {0, 0, 1});
    for (int k = 0; k < 3; k++) {
        auto p = device_position(r, k);
        auto label = instrument(r).labels[k];
        if (floorInput(r, k)) {
            b.box(Stripe, p + Vec3{0, .045f, 0}, {1.58f, .09f, 1.58f}, i == trackScale);
            b.group(r, Motion::Fixed, -1, i == trackScale ? 2 + k : i * 4 + k);
            b.box(i == trackScale ? CargoLamp : DeckPlate, p + Vec3{0, .105f, 0}, {1.22f, .03f, 1.20f});
            b.group(r);
            float width = float(label.size()) * .15f;
            b.box(Black, p + Vec3{0, .25f, .69f}, {width + .12f, .35f, .06f});
            b.sign(Mark, label, p + Vec3{-width * .5f, .34f, .732f}, .025f);
        } else {
            b.box(Black, p + Vec3{0, .61f, 0}, {1.45f, 1.22f, .68f}, true);
            b.box(Pearl, p + Vec3{0, 1.28f, 0}, {1.52f, .17f, .79f});
            b.box(k == 0 ? Jade : k == 1 ? Amber : Violet, p + Vec3{0, 1.39f, 0}, {.35f, .09f, .36f});
        }
        if (i == lensMemory) {
            b.group(r, Motion::Fixed, -1, k);
            b.tube(PulseLamp, p + Vec3{0, 1.49f, 0}, p + Vec3{0, 2.18f, 0}, .18f);
            b.group(r);
        }
        if (!floorInput(r, k))
            for (int f : {-1, 1})
                b.sign(Mark, label, p + Vec3{-f * float(label.size()) * .075f, .98f, f * .352f}, .025f,
                       {float(f), 0, 0});
    }
    // A passenger lift and an independent ladder serve the instrument balcony.
    if (has_elevator(r)) {
        Vec3 p = elevator_position(r);
        b.box(Walkway, W(3, 3.f, -4.85f), {5.2f, .30f, 5.12f}, true);
        for (float dx : {1.55f, 4.45f})
            b.tube(Iron, W(dx, 0, -2.3f), W(dx, 4.85f, -2.3f), .09f);
        Vec3 foot = W(5.1f, 0, -1.81f);
        b.scene.ladderFeet.push_back(foot);
        for (float dx : {-.40f, .40f})
            b.tube(Copper, foot + Vec3{dx, 0, -.33f}, foot + Vec3{dx, 4.0f, -.33f}, .061f);
        for (int j = 0; j <= 11; j++)
            b.tube(Pearl, foot + Vec3{-.40f, .20f + j * .29f, -.32f}, foot + Vec3{.40f, .20f + j * .29f, -.32f}, .045f);
        b.group(r, Motion::Platform, -1, i);
        b.scene.elevators[i] = b.scene.collision.size();
        b.box(Stripe, p + Vec3{0, .015f, 0}, {2.7f, .17f, 2.65f}, true);
        b.group(r);
    }
    // Each instrument has a full-size physical display facing the aisle.
    // Units occupy a service bay offset from all door planes, including the split-level foyer.
    Vec3 rack{c.x - 5.65f, d.slot == 0 ? floorY + side * 5.4f : d.base, c.z + (d.slot == 0 ? side * 7.45f : -5.85f)};
    b.box(Gunmetal, rack + Vec3{0, .20f, 0}, {1.72f, .40f, 3.04f}, true);
    constexpr int families[]{0, 1, 0, 2, 3, 4, 5, 4, 5, 0, 3, 1, 4, 3, 6, 7,
                             1, 0, 5, 4, 6, 4, 5, 2, 2, 6, 3, 1, 7, 3, 6, 5};
    for (int k = 0; k < 3; k++) {
        Vec3 a = rack + Vec3{0, 1.45f + .10f * k, float(k - 1) * .86f};
        switch (families[i]) {
        case 0: // Bearing housings, toothed wheels and crank pins
            b.tube(Iron, a - Vec3{.55f, 0, 0}, a + Vec3{.39f, 0, 0}, .68f, 16);
            break;
        case 1: // Floating lenses with a silver back and a polished glass face
            b.tube(Silver, a - Vec3{.30f, 0, 0}, a, .69f, 32);
            b.tube(k % 2 ? GlassA : GlassB, a, a + Vec3{.31f, 0, 0}, .59f, 32);
            break;
        case 2: // Ephemeris rings, with three satellites on angled arms
            for (int j = 0; j < 24; j++) {
                auto orbit = [&](int n) {
                    float t = tau * n / 24;
                    return a + Vec3{.18f * std::sin(t), .61f * std::sin(t), .61f * std::cos(t)};
                };
                b.tube(Copper, orbit(j), orbit(j + 1), .032f, 6);
            }
            break;
        case 3: // Graduated sample columns
            b.tube(k % 2 ? GlassA : GlassB, a - Vec3{0, .96f, 0}, a + Vec3{0, 1.35f + .2f * k, 0}, .31f, 16);
            for (int j = 0; j < 5; j++)
                b.tube(Pearl, a + Vec3{0, j * .35f - .75f, 0}, a + Vec3{0, j * .35f - .72f, 0}, .33f, 12);
            break;
        case 4: // Tuned pipes with stepped lengths and bolted valve flanges
            b.tube(Copper, a - Vec3{0, 1.02f, 0}, a + Vec3{0, 1.05f + k * .51f, 0}, .24f, 12);
            b.tube(Iron, a, a + Vec3{.50f, 0, 0}, .38f, 12);
            break;
        case 5: // Relay modules with individually wired sockets
            b.box(Black, a, {.82f, 1.7f, .71f});
            for (int j = 0; j < 4; j++)
                b.tube(j % 2 ? Copper : Pearl, a + Vec3{-.27f, .78f, .08f * j}, a + Vec3{-.72f, 1.48f, .08f * j}, .025f,
                       6);
            break;
        case 6: // Sliding weights on guide rails
            b.box(Pearl, a - Vec3{0, .36f, 0}, {1.04f, 1.17f, .68f});
            b.tube(Copper, a - Vec3{0, 1.04f, 0}, a + Vec3{0, 1.52f, 0}, .089f);
            break;
        case 7: // A tension frame with taut warp threads / glowing kiln elements
            b.box(Iron, a + Vec3{0, 1.12f, 0}, {.6f, .15f, .88f});
            for (int j = 0; j < 6; j++)
                b.tube(i == loomTension ? Linen : Amber, a + Vec3{0, -.92f, .12f * j - .3f},
                       a + Vec3{0, 1.1f, .12f * j - .3f}, .028f, 6);
            break;
        }
        auto pivot = a + Vec3{.61f, 0, 0};
        b.group(r, Motion::InstrumentDial, -1, k, pivot);
        b.tube(Pearl, {-.12f, 0, 0}, {.09f, 0, 0}, .10f);
        b.tube(k == 0 ? Jade : k == 1 ? Amber : Violet, {.11f, 0, 0}, {.11f, .51f, 0}, .046f, 8);
        b.tube(Mark, {.11f, .49f, 0}, {.19f, .49f, 0}, .077f, 8);
        b.group(r);
    }
    if (i == spectralMixer) {
        Vec3 lens = W(0, 3.1f, 8.58f);
        b.box(Iron, lens, {6.8f, 3.86f, .24f});
        for (float dx : {-2.1f, 0.f, 2.1f}) {
            auto a = lens + Vec3{dx, 0, -.22f};
            b.tube(Spectrum, a, a + Vec3{0, 0, .06f}, .88f, 32);
            verticalRing(b, Copper, a - Vec3{0, 0, .04f}, 1.02f, .10f);
        }
        b.light(lens + Vec3{0, 0, -1.28f}, {14, 14, 14}, .43f);
        b.scene.lamps.back().energy.w = -1;
    }
    if (i == orrery) {
        Vec3 origin = rack + Vec3{1.5f, 2.65f, 0};
        b.box(Black, origin + Vec3{0, 0, .10f}, {4.45f, 4.45f, .16f});
        for (int k = 0; k < 2; k++) {
            float radius = k ? 1.80f : 1.17f;
            verticalRing(b, k ? Copper : Pearl, origin, radius, .042f);
            b.group(r, Motion::Orbit, -1, k, origin - Vec3{0, 0, .21f});
            b.tube(k ? Violet : Jade, {0, radius, 0}, {0, radius, .17f}, k ? .18f : .14f, 16);
            b.group(r);
        }
        b.tube(Amber, origin - Vec3{0, 0, .35f}, origin, .28f, 24);
    }
    if (i == siphon || i == capillaryRack) {
        for (int k = 0; k < 3; k++) {
            Vec3 a = W(-2.3f + 1.65f * k, .45f, 7.f);
            b.tube(Black, a - Vec3{0, .38f, 0}, a, .55f);
            b.tube(GlassA, a, a + Vec3{0, 2.6f, 0}, .40f, 16);
            b.group(r, Motion::MeterColumn, -1, k, a);
            b.tube(Jade, {0, 0, 0}, {0, 1, 0}, .32f, 16);
            b.group(r);
        }
    }
    if (d.slot != 0 && (i == siphon || i == gasChromatograph || i == capillaryRack)) {
        basin(b, c.x + 3.9f, c.z + 6.4f, 1.92f, 1.12f, d.base + .61f);
    }
    // Place exhibits in the wall bays, keeping all entrances and the stair centre clear.
    if (d.slot != 0) {
        auto p = W(-3.7f, 0, 5.6f);
        if (i % 8 == 1 || i % 8 == 3) {
            for (int j = 0; j < 3; j++)
                b.box(Silver, p + Vec3{j * 1.35f, 2.65f, 0}, {1.16f, 3.65f, .12f});
        } else if (i % 8 == 2 || i % 8 == 6) {
            for (int j = 0; j < 6; j++) {
                Vec3 a = p + Vec3{j * .48f, 1.1f + j * .30f, 0};
                b.tube(j % 2 ? Copper : Pearl, a, p + Vec3{j * .48f, 5.85f, 0}, .14f);
            }
        } else {
            for (int j = 0; j < 3; j++) {
                Vec3 a = p + Vec3{j * 1.45f, 0, 0};
                b.tube(Iron, a, a + Vec3{0, .48f, 0}, .65f);
                b.tube(j % 2 ? GlassB : GlassA, a + Vec3{0, .49f, 0}, a + Vec3{0, 2.5f + j * .48f, 0}, .54f, 6 + j);
            }
        }
        b.light(p + Vec3{1.3f, 2.8f, -1.5f}, style == 2 ? Vec3{2, 5, 4} : Vec3{8, 5, 11}, .22f);
    }
    if (i == saltSeparator || i == lensMemory || i == loomTension) {
        Vec3 pin = {c.x - 6.28f, high - 1.2f, c.z + 4.8f};
        b.tube(Iron, pin, pin + Vec3{3.4f, 0, 0}, .066f);
        b.group(r, Motion::Cloth, -1, 0, pin);
        b.triangle(Linen, {0, 0, 0}, {1, 0, 0}, {0, 1, 0});
        b.flush();
        Instance tile = b.scene.instances.back();
        for (int n = 1; n < 30; n++) {
            tile.motionIndex = n;
            b.scene.instances.push_back(tile);
        }
        b.group(r);
    }
    if (i % 3 == 1) {
        Vec3 source = {c.x - 5.9f, low + .35f, c.z + 5.6f};
        b.group(r, Motion::Mote, -1, 0, source);
        b.box(style == 2 ? Pearl : Jade, {0, 0, 0}, {.033f, .056f, .033f});
        b.flush();
        Instance mote = b.scene.instances.back();
        for (int j = 1; j < 20; j++) {
            mote.motionIndex = j;
            b.scene.instances.push_back(mote);
        }
        b.group(r);
    }
    // The door is shared by its two graph endpoints.
    Vec3 p = d.entrance;
    bool across = d.slot >= 2;
    Vec3 width = across ? Vec3{0, 0, 1} : Vec3{1, 0, 0};
    b.group(d.parent, Motion::Fixed, r);
    for (float sign : {-1.f, 1.f})
        b.box(Copper, p + width * (sign * 1.47f) + Vec3{0, 1.92f, 0},
              across ? Vec3{.53f, 3.84f, .12f} : Vec3{.12f, 3.84f, .53f});
    Vec3 normal = across ? Vec3{1, 0, 0} : Vec3{0, 0, 1};
    std::string_view plaque = d.slot == 0 ? (side > 0 ? "UPPER CIRCUIT" : "LOWER CIRCUIT") : instrument(r).name;
    for (float f : {-1.f, 1.f}) {
        Vec3 a = p + normal * (.44f * f) + Vec3{0, 4.16f, 0};
        Vec3 right = across ? width * (-f) : width * f;
        float size = .034f, w = float(plaque.size()) * size * 6.f;
        b.box(Black, a, across ? Vec3{.09f, .54f, w + .26f} : Vec3{w + .26f, .54f, .09f});
        b.sign(Mark, plaque, a + normal * (.051f * f) - right * (w * .5f) + Vec3{0, .12f, 0}, size, right);
    }
    b.group(d.parent, Motion::BranchDoor, r, i);
    b.scene.extraDoors[i] = b.scene.collision.size();
    b.box(Enamel, p + Vec3{0, 1.90f, 0}, across ? Vec3{.29f, 3.8f, 2.84f} : Vec3{2.84f, 3.8f, .29f}, true);
    b.box(Stripe, p + Vec3{0, .55f, 0}, across ? Vec3{.32f, .17f, 2.68f} : Vec3{2.68f, .17f, .32f});
    b.group(d.parent, Motion::Fixed, r, 17 + i);
    b.box(Interlock, p + width * 1.57f + Vec3{0, 2.70f, 0}, across ? Vec3{.58f, .69f, .19f} : Vec3{.19f, .69f, .58f});
    b.group(r);
}
