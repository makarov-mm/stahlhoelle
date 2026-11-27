// Walk the four side rooms through each of the two physical side doors of a junction.
auto branchTour = [&](int hub) {
    int g = branchIndex(hub);
    float x = gates[hub - 1].x + 2.14f;
    auto openBranch = [&](int r) { require(game.gateOpen(edgeFor(r)), "entry interlock stayed red"); };
    static constexpr std::string_view scripts[]{"00001",   "12",        "0001002", "012",    "00112",
                                                "01",      "01",        "011102",  "12",     "0002",
                                                "0012",    "001112",    "0111",    "00012",  "2",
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
        if (r == mirrorPool::room) {
            const int hatch = edgeFor(r + 1);
            require(game.floatCircuit.primed && !game.floatCircuit.started && !game.gateOpen(hatch),
                    "press skipped floating mirror");
            go(1.09f, -7.50f);
            go(8.30f, -7.50f);
            require(player.position().y < c.y - 5.32f, "pump reached from wrong deck");
            use(mirrorPool::startPump);
            idle(90);
            require(scene.poolBeam.count == 2 && game.floatCircuit.level > game.floatCircuit.rise &&
                        game.floatCircuit.rise > 0,
                    "float did not follow rising water");
            resumeGame();
            shot("mirror-pool-lower", viewAt(c + Vec3{8.34f, -3.72f, -5.25f}, c + Vec3{11.8f, -3.1f, .58f}), 24);
            go(1.09f, -7.50f);
            go(1.09f, 7.54f);
            go(8.36f, 7.54f);
            go(8.36f, 2.64f);
            require(player.position().y > c.y - .06f && nearbyTerminal(player.position()) == mirrorPool::holdValve,
                    "valve unreachable upstairs");
            // Let the float pass through the beam, overflow and come back. A passing hit must not latch.
            bool lit = false;
            for (int k = 0; k < 4800 && !(game.floatCircuit.draining && game.floatCircuit.level < 1.f); ++k) {
                lit |= scene.poolBeam.received;
                idle(1);
            }
            require(lit && game.floatCircuit.draining && !game.gateOpen(hatch),
                    "moving float opened gate or missed receiver");
            use(mirrorPool::holdValve);
            idle(200);
            const float low = game.floatCircuit.level;
            require(game.floatCircuit.held && !scene.poolBeam.received && !game.gateOpen(hatch),
                    "wrong height opened hatch");
            resumeGame();
            idle(50);
            require(low == game.floatCircuit.level, "closed valve leaked");
            use(mirrorPool::holdValve);
            for (int k = 0; k < 3600 && (game.floatCircuit.draining ||
                                         game.floatCircuit.level < mirrorPool::receiver.y - mirrorPool::mirror.y);
                 ++k)
                idle(1);
            use(mirrorPool::holdValve);
            idle(360);
            const auto &ray = scene.poolBeam;
            require(ray.count == 2 && ray.received && game.gateOpen(hatch) &&
                        scene.extraLift[sideRoom::carrierWave] > 3.8f,
                    "aligned float failed to lift carrier wave gate");
            const Vec3 eye = player.view(1).eye;
            for (Vec3 target : {ray.segments[0].b, ray.segments[1].b}) {
                for (auto box : scene.solids[r]) {
                    if (box == scene.mirrorFaceBox)
                        continue;
                    require(!hitBefore(eye, normalize(target - eye), scene.collision[box], length(target - eye) - .10f),
                            "upper valve cannot see reflected ray");
                }
            }
            shot("mirror-pool-upper", viewAt(eye, (ray.segments[0].b + ray.segments[1].b) * .5f), 28);
            shot("mirror-pool-upper-pt", viewAt(eye, (ray.segments[0].b + ray.segments[1].b) * .5f), 48, true);
            resumeGame();
            const auto basin = std::ranges::find(scene.pools, true, &PoolSurface::floatBasin);
            require(basin != scene.pools.end() &&
                        std::abs(scene.surfaceY(*basin) -
                                 mirrorPool::world({0, mirrorPool::waterBase + game.floatCircuit.level, 0}).y) < .001f,
                    "water interaction plane did not rise");
            const Vec3 overWater{mirrorPool::world({mirrorPool::x0 + .65f, 0, 0}).x, scene.surfaceY(*basin) + 1.2f,
                                 basin->center.z};
            require(disturbFromView(scene, *basin, {overWater, {0, -1, 0}, {}, {}}), "raised water did not ripple");
            use(mirrorPool::holdValve);
            idle(320);
            require(!scene.poolBeam.received && game.gateOpen(hatch), "releasing the valve re-locked the route");
            use(mirrorPool::holdValve);
            idle(200);
            go(8.36f, 7.54f);
            go(1.09f, 7.54f);
            go(1.09f, lineZ);
        }
        if(r==lightWell::room) {
            const int hatch=edgeFor(r+1);
            require(game.shaft.powered && !game.gateOpen(hatch) && scene.shaftBeam.count>0,"air shutter bypassed optical lock");
            go(1.09f,7.58f);go(8.03f,7.58f);go(8.03f,5.08f);
            use(lightWell::firstConsole);idle(6);
            require(game.shaft.pose[0]>lightWell::home[0] && game.shaft.pose[0]<game.shaft.target(0),"azimuth snapped");
            resumeGame();idle(100);
            go(7.68f,5.08f);go(7.68f,-.96f);go(9.99f,-.96f);
            use(lightWell::firstConsole+1);idle(100);
            require(!scene.shaftBeam.received && !game.gateOpen(hatch),"wrong tilt released gate");
            use(lightWell::firstConsole+1);idle(100);
            bool crosses=false,glass=false;
            for(int k=0;k<scene.shaftBeam.count;++k){
                const auto leg=scene.shaftBeam.segments[k];
                crosses |= leg.a.y>c.y+1 && leg.b.y<c.y-2 && std::abs(leg.a.x-leg.b.x)<.02f;
                glass |= leg.inGlass;
            }
            require(crosses && glass && !scene.shaftBeam.received && !game.gateOpen(hatch),"shaft did not feed lower crystal");
            const auto upper=viewAt(c+Vec3{8.25f,1.67f,-2.65f},c+Vec3{11.f,1.01f,2.45f});
            shot("shaft-upper",upper,16);
            go(13.58f,-.96f);go(13.58f,2.20f);
            const Vec3 eye=player.view(1).eye, belowGlass=lightWell::world(lightWell::prism);
            const Vec3 look=normalize(belowGlass-eye);
            for(auto box:scene.solids[r])
                require(!hitBefore(eye,look,scene.collision[box],length(belowGlass-eye)-.59f),"obstructed sightline down optical shaft");
            shot("shaft-down",viewAt(eye,belowGlass),12);
            go(13.58f,-.96f);
            go(7.68f,-.96f);go(7.68f,7.58f);go(1.09f,7.58f);
            go(1.09f,-7.25f);go(8.15f,-7.25f);go(8.15f,1.0f);go(9.24f,1.0f);
            require(player.position().y<c.y-5.3f && roomAt(player.position())==r,"lower prism deck unreachable");
            use(lightWell::firstConsole+2);idle(100);
            require(!game.gateOpen(hatch),"off-axis crystal released gate");
            use(lightWell::firstConsole+2);idle(9);
            require(!game.gateOpen(hatch) && !game.shaft.settled(),"moving crystal unlocked early");
            resumeGame();idle(220);
            require(scene.shaftBeam.received && game.gateOpen(hatch) && scene.extraLift[sideRoom::siphon]>3.8f,
                    "receiver failed to raise the remote siphon hatch");
            const auto below=viewAt(c+Vec3{7.73f,-3.43f,5.65f},c+Vec3{12.03f,-2.95f,.35f});
            shot("shaft-lower",below,16);shot("shaft-lower-pt",below,56,true);
            use(lightWell::firstConsole+2);idle(160);
            require(!scene.shaftBeam.received && game.gateOpen(hatch),"moving the prism re-locked the route");
            resumeGame();
            go(8.15f,1.0f);go(8.15f,-7.25f);go(1.09f,-7.25f);go(1.09f,lineZ);
        }
        if (r == transferPump::dockRoom) {
            require(!game.decks.complete(r) && game.decks.meters[i] == Reading{1,0,1}, "relays skipped the bypass");
            go(0,0); go(6.42f,0); go(6.42f,-2.25f); go(.1f,-2.25f);
            require(player.position().y > d.base + 2.7f, "did not board the dock pier");
            go(0,-5.9f);
            require(std::abs(player.position().y-scene.collision[scene.pontoonBox].hi.y)<.05f, "not supported by floating pontoon");
            shot("flood-return",viewAt(c+Vec3{3.7f,4.45f,-.42f},c+Vec3{-.20f,2.58f,-7.04f}),12);
            go(0,-11.77f);
            require(roomAt(player.position())==r && nearbyTerminal(player.position())==bypassConsole,"return passage unreachable");
            use(bypassConsole);
            resumeGame();
            go(0,-2.25f); go(6.42f,-2.25f); go(6.42f,0); go(0,0);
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
        auto fetch = [&](Role role) {
            auto it = std::ranges::find(actorSpecs(), role, &ActorSpec::role);
            int id = int(it - actorSpecs().begin());
            Vec3 pos = game.wing.poses.at(id).p;
            moveTo(pos.x, hall.center.z);
            moveTo(pos.x, pos.z - 1.38f);
            auto eye = player.view(1).eye;
            require(game.wing.pointed(foyer + 1, eye, normalize(pos-eye)) == id, "cannot reach delivery item");
            game.wing.grab(id);
            aim = {0,0,1};
            idle(112);
            return id;
        };
        if (foyer == mainRooms + sideRoom::dynamoBrake) {
            const int id = fetch(Role::Filter);
            moveTo(player.position().x, hall.center.z);
            aim = {1,0,0};
            moveTo(hall.center.x + 5.65f, hall.center.z);
            idle(140);
            require(game.wing.poses[id].room == foyer + 1 && game.wing.held == id, "filter passed a closed door");
            game.wing.resetCell(scene, foyer + 1);
            require(game.wing.held < 0, "local reset did not recall cargo");
            aim = {0,0,-1};
            moveTo(hall.center.x, hall.center.z);
        }
        solve(foyer + 1);
        if (foyer == transferPump::liftRoom) {
            const Vec3 dock=deckRoom(transferPump::dockRoom).center;
            const Vec3 lift=elevatorPosition(foyer);
            auto socket=transferPump::socket();
            moveTo(dock.x,dock.z);
            require(!game.wing.pumpOnline && scene.dockFill==0 && scene.shutterRise==0, "return dock already flooded");
            game.use(bypassConsole);
            require(!game.decks.complete(transferPump::dockRoom),"dry bypass accepted");
            shot("dry-return",viewAt(dock+Vec3{3.7f,4.45f,-.42f},dock+Vec3{-.20f,2.58f,-7.04f}),8);
            moveTo(dock.x+6.42f,dock.z);
            moveTo(dock.x+6.42f,dock.z-2.25f);
            moveTo(dock.x,dock.z-2.25f);
            require(!moveTo(dock.x,dock.z-11.77f,false) && player.position().z>dock.z-8.9f,"entered dry return passage");
            moveTo(dock.x,dock.z-8.47f);
            moveTo(dock.x-2.31f,dock.z-8.47f);
            moveTo(dock.x-2.31f,dock.z-2.75f);
            require(player.position().y>dock.y+2.7f,"dry dock escape stairs failed");
            moveTo(dock.x,dock.z-2.25f);moveTo(dock.x+6.42f,dock.z-2.25f);
            moveTo(dock.x+6.42f,dock.z);moveTo(x,hall.center.z);
            int id=fetch(Role::Impeller);
            moveTo(player.position().x,hall.center.z);
            moveTo(x,hall.center.z);
            aim={0,0,1};
            moveTo(x,lift.z);
            aim={1,0,0};
            moveTo(lift.x-1.02f,lift.z);
            idle(140);
            game.wing.release(aim,false); idle(150);
            auto floor=lift.y;
            require(std::abs(game.wing.poses[id].p.y-actorSpecs()[id].half.y-floor-.10f)<.05f,"cargo missed lift");
            moveTo(lift.x-2.14f,lift.z);
            use(freightLowerCall);
            moveTo(lift.x-1.02f,lift.z);
            use(deckDevice(foyer,liftKey)); idle(215);
            require(player.position().y>floor+2.5f && std::abs(game.wing.poses[id].p.y-player.position().y-.36f)<.07f,"freight lift left cargo or rider behind");
            resumeGame(); idle(300);
            require(player.position().y>floor+5.4f,"lift did not reach deck 00");
            moveTo(lift.x-.95f,socket.z-1.0f);
            use(pumpSocketConsole);
            require(!game.wing.pumpOnline && game.errorTime>0,"empty socket started pump");
            moveTo(lift.x+.76f,lift.z+1.86f);
            use(freightUpperCall);
            moveTo(lift.x-1.02f,lift.z+1.65f);
            moveTo(lift.x-1.02f,lift.z);
            Vec3 pick=normalize(game.wing.poses[id].p-player.view(1).eye);
            require(game.wing.pointed(foyer,player.view(1).eye,pick)==id,"cannot reclaim impeller upstairs");
            aim={0,0,1}; game.wing.grab(id); idle(95);
            moveTo(lift.x,lift.z); moveTo(socket.x,socket.z-1.0f);
            use(pumpSocketConsole); idle(60);
            require(game.wing.held<0 && game.wing.pumpOnline && scene.dockFill>.19f && scene.dockFill<.4f,"pump installation did not start remote fill");
            resumeGame();
            shot("transfer-pump",viewAt(socket+Vec3{-2.05f,1.12f,-3.05f},socket),10);
            moveTo(lift.x,lift.z); use(deckDevice(foyer,liftKey)); idle(590);
            require(player.position().y<floor+.2f && scene.shutterRise>3.2f && scene.pontoonRise>2.44f,"remote dock did not fill during descent");
            moveTo(x,lift.z); moveTo(x,hall.center.z);
            game.wing.resetCell(scene,hall.id);
            require(game.wing.poses[id].p==socket && game.wing.pumpOnline,"room reset removed installed impeller");
            aim={0,0,-1};
        }
        if (foyer == mainRooms + sideRoom::dynamoBrake) {
            const int id = fetch(Role::Filter);
            moveTo(player.position().x, hall.center.z);
            moveTo(x+1.09f, hall.center.z);
            aim = {0,0,-s};
            moveTo(x+1.09f,z-s*2.6f);
            idle(65);
            require(game.wing.held == id && game.wing.poses[id].room == hub, "cargo lost on descent to main deck");
            aim = {0,0,s};
            moveTo(x+1.09f,hall.center.z);
            idle(65);
            require(game.wing.held == id && game.wing.poses[id].room == hall.id, "cargo lost on ascent to side deck");
            aim = {1,0,0};
            moveTo(x+4.6f,hall.center.z);
            idle(140);
            require(game.wing.poses[id].room == hall.id, "filter already across before throw");
            game.wing.release(aim,true);
            idle(85);
            require(roomAt(player.position()) == hall.id && game.wing.poses[id].room == foyer+3,
                    "thrown cargo stopped simulating across open hatch");
            game.wing.resetCell(scene,hall.id);
            require(game.wing.poses[id].room == hall.id, "source reset did not recall exported cargo");
            aim = {0,0,-1};
        }
        for (int t : {2, 3}) {
            int child = foyer + t;
            auto c = deckRoom(child).center;
            openBranch(child);
            auto deliver = [&](Role role, Vec3 target) {
                const int id = fetch(role);
                moveTo(player.position().x, hall.center.z);
                aim = {t == 2 ? -1.f : 1.f,0,0};
                moveTo(c.x,c.z);
                idle(75);
                require(game.wing.held == id && game.wing.poses[id].room == child, "cargo lost at open door");
                const auto collider = scene.firstActorBox + id;
                require(std::ranges::contains(scene.solids[child], collider) &&
                        !std::ranges::contains(scene.solids[hall.id], collider), "wrong cargo collision room");
                if (role == Role::Filter) {
                    aim = {-1,0,0};
                    moveTo(hall.center.x, hall.center.z);
                    idle(60);
                    require(game.wing.poses[id].room == hall.id && game.wing.held == id, "return crossing lost cargo");
                    resumeGame();
                    aim = {1,0,0};
                    moveTo(c.x,c.z);
                }
                moveTo(target.x, c.z);
                moveTo(target.x, target.z - 2.05f);
                aim = role == Role::Sample ? normalize(Vec3{0,.36f,1}) : Vec3{0,0,1};
                idle(180);
                if (role == Role::Filter) {
                    require(game.wing.calibrated & (1u << sideRoom::zenithReader), "filter scan failed");
                    // Leave the filter beside the scanner so the operator can walk the centre aisle.
                    moveTo(c.x - 4.6f, c.z + .6f);
                }
                if (role == Role::Sample) {
                    require(!(game.wing.calibrated & (1u << sideRoom::gasChromatograph)), "held sample counted");
                    auto sample = game.wing.poses[id].p;
                    if (length(Vec3{sample.x-target.x,0,sample.z-target.z}) > .66f || sample.y < target.y+.25f)
                        throw std::runtime_error(std::format("sample outside inlet: offset {:.2f} {:.2f} {:.2f}",sample.x-target.x,sample.y-target.y,sample.z-target.z));
                    game.wing.release(aim,false);
                } else
                    game.wing.release(aim,false);
                idle(180);
                require(game.wing.poses[id].room == child, "dropped cargo lost");
                aim = {0,0,-1};
                moveTo(player.position().x,c.z);
                moveTo(c.x,c.z);
            };
            if (child == mainRooms + sideRoom::zenithReader || child == mainRooms + sideRoom::gasChromatograph) {
                game.use(firstDeckDevice + (child-mainRooms)*devicesPerRoom);
                require(game.errorTime > 0, "instrument accepted input without its sample");
                deliver(child == mainRooms + sideRoom::zenithReader ? Role::Filter : Role::Sample, cargoReceiver(child));
                require(game.wing.calibrated & (1u << (child-mainRooms)), "physical calibration missing");
                resumeGame();
                auto focus = cargoReceiver(child);
                shot(child == mainRooms+sideRoom::zenithReader ? "filter-scanner" : "sample-inlet",
                     viewAt(focus + Vec3{2.5f,1.05f,-3.2f},focus),4);
            } else if (child == mainRooms + sideRoom::trackScale) {
                deliver(Role::HeavyStandard, devicePosition(child,0));
                require(game.wing.scaleLoad == std::array{4,0}, "single standard misread");
                game.use(firstDeckDevice + sideRoom::trackScale*devicesPerRoom+2);
                require(game.errorTime > 0 && !game.decks.complete(child), "scale certified a missing weight");
                moveTo(x,hall.center.z);
                deliver(Role::LightStandard, devicePosition(child,1));
                require(game.wing.scaleLoad == std::array{4,2}, "two-pan mass reading incorrect");
                resumeGame();
            } else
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
