void walkthrough(const Options& opt,Window& window,Scene& scene,Renderer& renderer) {
    Player player; Station game; FrameState state{};
    auto require=[](bool ok,const char* what){if(!ok)throw std::runtime_error(what);};
    // Exhaust the finite puzzle graphs, including mistakes, and propagate reachability back from every solution.
    for(int room=0;room<annexCount;++room){
        if(room==sideRoom::trackScale)continue; // Actual loads are exercised with transported bodies below.
        std::vector<Reading> readings(1);std::vector<std::vector<int>> next;std::vector<char> canFinish;
        for(size_t j=0;j<readings.size();++j){next.emplace_back();canFinish.push_back(false);
            require(readings.size()<4096,"unbounded puzzle");
            for(int beat=0;beat<4;++beat)for(int k=0;k<3;++k){Reading v=readings[j];
                if(operate(room,v,k,beat)==DeviceResult::solved){canFinish[j]=true;continue;}
                auto it=std::ranges::find(readings,v);auto index=int(it-readings.begin());if(it==readings.end())readings.push_back(v);
                next[j].push_back(index);
            }
        }
        for(bool changed=true;changed;){changed=false;for(size_t i=0;i<next.size();++i){
            if(!canFinish[i]&&std::ranges::any_of(next[i],[&](int k){return canFinish[k]!=0;})){canFinish[i]=true;changed=true;}
        }}
        if(std::ranges::find(canFinish,0)!=canFinish.end())throw std::runtime_error(std::format("dead-end in {}",instrument(mainRooms+room).name));
    }
    for(unsigned a=0;a<3;++a)for(unsigned b=0;b<3;++b)for(unsigned k=0;k<8;++k){
        lightWell::Optics shaft;
        shaft.stops={a,b,k};
        for(int i=0;i<3;++i) shaft.pose[i]=shaft.target(i);
        const auto ray=lightWell::trace(shaft.pose);
        require(ray.count>0 && ray.count<maxBeamSegments && ray.impactNormal!=Vec3{},"unterminated interdeck ray");
        for(int i=1;i<ray.count;++i)require(length(ray.segments[i-1].b-ray.segments[i].a)<.0001f,"broken shaft ray");
        require(ray.received==(a==1 && b==2 && k==2),"ambiguous interdeck solution");
    }
    std::puts("All 72 shaft alignments traced; one receiver hit");
    std::puts("31 discrete puzzle graphs recover from every reachable error without reset");
    const auto testDir=opt.capture.parent_path()/std::format("checkpoint-{}-{}",GetCurrentProcessId(),GetTickCount64());
    Checkpoint checkpoint(testDir);require(checkpoint.writable(),"test save slot unavailable");
    auto resumeGame=[&](bool end=false){
        const Vec3 feet=player.position(),aim=player.view(1).forward;const auto meters=game.decks.meters;const auto visits=game.decks.visited;
        const auto cleared=game.wing.cleared;const int held=game.wing.held;auto savedPose=game.wing.poses;
        require(checkpoint.save(player,game,scene,end),"save failed");
        Player loaded;Station restored;bool visitedEnd=!end;
        require(checkpoint.load(loaded,restored,scene,visitedEnd)==Checkpoint::Resume::loaded,"resume failed");
        require(visitedEnd == end && length(loaded.position() - feet) < .0001f &&
                    length(loaded.view(1).forward - aim) < .0001f && restored.decks.meters == meters &&
                    restored.decks.visited == visits && restored.floatCircuit == game.floatCircuit &&
                    restored.shaft.stops == game.shaft.stops && restored.shaft.pose == game.shaft.pose &&
                    restored.shaft.powered == game.shaft.powered && restored.wing.pumpOnline == game.wing.pumpOnline &&
                    restored.wing.dockFill == game.wing.dockFill &&
                    restored.wing.pontoonRise == game.wing.pontoonRise &&
                    restored.wing.calibrated == game.wing.calibrated && restored.wing.held == held &&
                    restored.wing.cleared == cleared && restored.state == game.state,
                "lost game state");
        for(size_t i=0;i<savedPose.size();++i)require(length(savedPose[i].p-restored.wing.poses[i].p)<.0001f,"lost actor pose");
        player=loaded;game=std::move(restored);
    };
    {Checkpoint second(testDir);require(!second.writable(),"concurrent writers shared save slot");}
    VkExtent2D size{window.width(),window.height()}; unsigned frameNumber=0;
    auto viewAt=[&](Vec3 eye,Vec3 focus){
        Vec3 forward=normalize(focus-eye),right=normalize(cross(forward,{0,1,0}));
        return CameraView{eye,forward,right*(.665f*size.width/size.height),cross(right,forward)*.665f};
    };
    char shotPrefix[64]{};
    require(GetEnvironmentVariableA("VERHAENGNIS_QA_SHOT_PREFIX", shotPrefix, sizeof(shotPrefix)) < sizeof(shotPrefix),
            "capture prefix too long");
    auto shot = [&](const char *tag, CameraView camera, int ticks = 5, bool pt = false, bool splash = false) {
        if (GetEnvironmentVariableW(L"VERHAENGNIS_QA_FAST", nullptr, 0) || !std::string_view(tag).starts_with(shotPrefix))
            return;
        state.flags=(pt?1u:0u)|(std::string_view(tag).starts_with("hud-")?0u:4u);
        state.actorRoomRevision=scene.actorRoomRevision;
        state.geometryRevision=scene.geometryRevision;
        state.room = roomAt(camera.eye);
        state.stations = game.state;
        state.lift = game.lift;
        state.pose = game.pose;
        state.beam = game.beam;
        state.phase = game.phase;
        state.stars = game.stars;
        state.exhibitTime = 4.1f;
        state.workshopHud=game.wing.cleared<<3;
        state.physicsRevision = game.wing.revision;
        state.nearby = 0;
        state.errorTime = 0;
        renderer.resetAccumulation();
        using BenchClock=std::chrono::steady_clock;
        auto begin=BenchClock::now();
        for(int i=0;i<ticks;i++){
            if(i==8)
                begin = BenchClock::now();
            state.waveSteps=!pt&&state.room<2?1:0;
            state.time+=state.waveSteps/60.f;
            state.rotorAngle += state.waveSteps * .014f;
            state.splash=splash && i==2?gpu::vec4{-1.7f,5.2f,.13f,0}:gpu::vec4{};
            require(renderer.render(camera,size,state),"present failure");
            ++frameNumber;
        }
        if(ticks>=16)
            std::printf("%s steady submission interval: %.2f ms/frame over %d frames\n", tag,
                        std::chrono::duration<double, std::milli>(BenchClock::now() - begin).count() / (ticks - 8),
                        ticks - 8);
        renderer.captureBmp(opt.capture.parent_path()/(std::string(tag)+".bmp"));
        unsigned active=0,lights=0;
        for(const auto& e:scene.instances) {
            if(e.motion==Motion::Actor)
                active += graphDistance(scene.actorPoses[e.motionIndex].room, state.room) <= 1;
            else
                active += graphDistance(e.firstRoom, state.room) <= 1 || graphDistance(e.lastRoom, state.room) <= 1;
        }
        for(int i=0;i<roomCount;i++)
            if (graphDistance(i, state.room) <= 1)
                lights += scene.lightCounts[i];
        std::printf("%s -> room %d, %u/%zu instances, %u/%zu lamps\n",tag,state.room,active,scene.instances.size(),lights,scene.lamps.size());
    };
    for(auto pool:scene.pools){
        Vec3 top=pool.center+Vec3{pool.w*.61f,1.5f,pool.d*.42f};
        top.y=scene.surfaceY(pool)+1.5f;
        if (pool.floatBasin)
            top.x = mirrorPool::world({mirrorPool::x0 + .65f, 0, 0}).x; // clear water beside the raft and steps
        if(pool.room==transferPump::dockRoom)top.x=transferPump::floatBase().x+1.33f;
        require(disturbFromView(scene,pool,{top,{0,-1,0},{},{}}),"decorative pool did not react to click");
        if(!pool.tidal && pool.room!=transferPump::dockRoom)require(!disturbFromView(scene,pool,{{pool.center.x,top.y,pool.center.z},{0,-1,0},{},{}}),"click passed through bridge");
    }
    scene.ripples={};scene.rippleHead=0;
    std::printf("Water input verified for %zu pools\n",scene.pools.size());
    if(GetEnvironmentVariableW(L"VERHAENGNIS_QA_AUDIO",nullptr,0)){
        Sound sound(true);sound.play(Cue::Switch);sound.play(Cue::Splash);
        for(int j=0;j<80&&sound.blocksPlayed.load()<8;j++)Sleep(20);
        require(sound.blocksPlayed.load()>=8,"audio output did not accept stereo samples");std::puts("Stereo audio device accepted ambient and effects");
    }
    Vec3 aim{0,0,-1};float maxTickRise=0;bool measure=false;
    auto tick=[&](Movement m){
        float before=player.view(1).eye.y;
        game.advanceOptics(1.f/120);
        game.stepPlayer(scene,player,m,1.f/120,aim);
        if(measure)maxTickRise=std::max(maxTickRise,std::abs(player.view(1).eye.y-before));
    };
    auto idle=[&](int n){while(n-->0)tick({});};
    auto moveTo=[&](float x,float z,bool must=true) {
        for(int i=0;i<(must?1800:190);i++){
            Vec3 p=player.position(),d{x-p.x,0,z-p.z};
            if(length(d)<.055f) return true;
            auto v=player.view(1);
            auto side=normalize(v.right),fwd=normalize(Vec3{v.forward.x,0,v.forward.z});
            tick({dot(d,side),dot(d,fwd),false,false});
        }
        if(must){auto p=player.position();for(unsigned j=0;j<scene.collision.size();j++){auto b=scene.collision[j];if(b.lo.x<p.x+1.5f && b.hi.x>p.x-1.5f && b.lo.z<p.z+1.3f && b.hi.z>p.z-1.3f && b.hi.y>p.y+.03 && b.lo.y<p.y+1.55f)std::printf("near box %u left %.3f..%.3f z %.3f..%.3f actorStart %zu\\n",j,b.lo.x,b.hi.x,b.lo.z,b.hi.z,scene.firstActorBox);}throw std::runtime_error(std::format("Blocked to {},{} at {},{},{}",x,z,p.x,p.y,p.z));}
        return false;
    };
    auto use=[&](int id){int actual=nearbyTerminal(player.position()); if(actual!=id)throw std::runtime_error(std::format("expected terminal {} got {}",id,actual));game.use(actual);};
#include "DeckRoute.inl"
    moveTo(-7.4f,12.4f);moveTo(-7.4f,4.6f);use(0);require(game.errorTime>0 && !(game.state&7u),"wrong order");
    moveTo(-7.4f,-4);moveTo(7.15f,-4);moveTo(7.15f,-8.18f);moveTo(10,-8.18f);moveTo(10,-7);
    require(!moveTo(12.3f,-7,false) && roomAt(player.position().x)==0 && game.lift[0]==0,"locked door bypass");
    moveTo(10,-8.18f);moveTo(7.25f,-8.18f);moveTo(7.25f,-13.8f);use(1);
    moveTo(7.1f,-4);moveTo(-7.4f,-4);moveTo(-7.4f,4.6f);use(0);
    moveTo(-7.4f,-4);moveTo(7.1f,-4);moveTo(7.1f,-6.6f);use(2);require(game.state&4u,"pump not active");
    shot("unlock",viewAt({7.5f,2.85f,-4.8f},{11.15f,3.15f,-7.1f}));
    moveTo(7.1f,-4);moveTo(0,-4);moveTo(0,1);idle(120);require(player.wading(),"no water contact");
    moveTo(3.85f,6);measure=true;moveTo(3.85f,12.8f);idle(100);measure=false;
    require(player.position().y>1.19f && maxTickRise<.10f,"step discontinuity");
    measure=true;moveTo(3.85f,6);idle(100);measure=false;
    require(player.wading() && maxTickRise<.10f,"descending stair discontinuity");
    moveTo(3.85f,12.8f);idle(100);
    std::printf("Stairs peak camera displacement %.5f m / physics step\n",maxTickRise);
    shot("waves",viewAt({-3.5f,2.76f,11.8f},{-.25f,.26f,4.3f}),78,false,true);
    moveTo(7.1f,12.8f);moveTo(7.1f,-8.15f);moveTo(10,-8.15f);moveTo(11.15f,-7);idle(110);
    require(game.lift[0]>3.7f,"door closed on player");
    moveTo(13.f,-7);moveTo(14.8f,-8.95f);use(3);use(3);
    moveTo(16.65f,-8.85f);moveTo(16.65f,1.3f);moveTo(14.8f,1.3f);use(4);idle(140);moveTo(16.65f,1.3f);moveTo(16.65f,-6.8f);
    require((game.state&(1u<<7)) && game.lift[0]==0,"pressure or reclosure");
    shot("pressure",viewAt({16.9f,2.8f,-5.9f},{13.f,3,-11.2f}));
    moveTo(16.4f,-7);moveTo(20.2f,-7);moveTo(23.f,-7);use(5);require(game.pose==homePose,"mirror teleported");idle(12);require(game.pose[0]>homePose[0] && game.pose[0]<eighthTurn,"mid mirror");idle(30);
    require(game.beam.count==3 && !game.beam.received,"partial beam");
    moveTo(23.4f,-9.98f);moveTo(27.3f,-9.98f);use(6);idle(40);
    require(!(game.state&gates[2].unlock) && !game.beam.received,"mirrors must not bypass crystal");
    int solutions=0;
    for(unsigned detent=0;detent<8;++detent)for(unsigned mirrors=0;mirrors<4;++mirrors) {
        const auto& path=traceBench({(mirrors&1)?eighthTurn:-eighthTurn,(mirrors&2)?eighthTurn:-eighthTurn,detent*eighthTurn});
        require(path.count>0 && path.count<maxBeamSegments && length(path.impactNormal)>.99f,"unterminated path");
        int inside=0;
        for(int j=0;j<path.count;++j) {
            auto leg=path.segments[j];
            require(length(leg.a-leg.b)>.001f,"degenerate segment");
            if(j)require(length(leg.a-path.segments[j-1].b)<.0001f,"discontinuous optical path");
            if(leg.inGlass)++inside;
        }
        if(mirrors==3u) {
            require(inside>0,"beam missing prism");
            auto end=path.segments[path.count-1].b;
            std::printf("Detent %u: %d inside legs, impact %.2f %.2f %.2f, received %d\n",detent,inside,end.x,end.y,end.z,path.received);
            if(detent==1)require(inside>=2,"internal reflection missing");
        }
        if(path.received) {
            ++solutions;
            require(mirrors==3u && detent==2u && inside>0,"invalid solution");
            require(length(path.segments[path.count-1].b-receiver)<receiverRadius*.5f,"off-centre solution");
        }
    }
    require(solutions==1,"expected exactly one optical solution");
    moveTo(27.65f,-8.35f);moveTo(29.65f,-8.35f);
    const auto bench=viewAt({27.75f,2.74f,-8.12f},{30.85f,3.39f,-11.81f});
    const auto close=viewAt({27.9f,3.41f,-8.25f},{30.05f,3.32f,-12.22f});
    shot("detent0",bench,16);use(crystalControl);
    for(int j=0;j<13;++j){idle(3);shot((std::string("sweep")+std::to_string(j)).c_str(),bench,2);}

    require(!(game.state&gates[2].unlock),"wrong detent opened door");
    shot("detent1",bench,16);


    use(crystalControl);idle(15);require(!(game.state&gates[2].unlock),"unsettled unlock");idle(28);
    require(game.beam.received && (game.state&gates[2].unlock) && (game.state&gpu::kReceiverLit),"RX failed");
    shot("optics",bench,18);
    shot("crystal",close,24);
    shot("crystal-pt",close,72,true);
    shot("side",viewAt({30.8f,3.07f,-7.1f},{29.4f,3.16f,-12.15f}),18);
    shot("lab",viewAt({23.5f,3.05f,-5.8f},{29.6f,3.14f,-11.72f}),18);
    use(crystalControl);idle(42);
    require(!game.beam.received && (game.state&gates[2].unlock) && !(game.state&gpu::kReceiverLit),"latched door vs live RX");
    for(int i=0;i<7;++i){use(crystalControl);idle(42);}
    require(game.beam.received,"detent wrap");
    moveTo(31.f,-8.35f);
    moveTo(32.f,-2.7f);moveTo(35.8f,.4f);moveTo(38,.4f);moveTo(39.8f,-7.2f);
    use(7);require(coilLights(game.state)==1,"left bus");moveTo(48.6f,-7.2f);use(9);
    require(coilLights(game.state)==7 && (game.state&(1u<<14)),"grid");
    shot("gallery",viewAt({39.3f,3.0f,.5f},{44.85f,3.09f,7.36f}),12);
    shot("hud-junction",viewAt({38.5f,3.0f,-2.6f},{44.6f,3.75f,-12.1f}));
    shot("grid",viewAt({38.5f,3.0f,-2.6f},{44.6f,3.75f,-12.1f}));
    branchTour(3);moveTo(51,-5.f);
    moveTo(51,-7.2f);moveTo(51,-11.6f);moveTo(55,-11.6f);moveTo(56,-6.5f);
    moveTo(59.1f,-5.8f);use(10);moveTo(63,-5.8f);use(11);require(game.errorTime>0,"mismatch");
    moveTo(59.1f,-5.8f);use(10);moveTo(63,-5.8f);use(11);require(game.state&(1u<<17),"final uplink");
    shot("bridge",viewAt({56.8f,3.1f,-3.4f},{61.4f,4.4f,-15.3f}));
    require(!game.finished(),"old ending fired");
    moveTo(65,-5);moveTo(66,.4f);moveTo(71,.4f);moveTo(72.8f,-5.75f);
    use(13);moveTo(77.2f,-5.75f);use(14);use(14);require(game.errorTime>0,"no full tank feedback");
    moveTo(81.6f,-5.75f);use(15);moveTo(77.2f,-5.75f);use(14);
    moveTo(72.8f,-5.75f);use(13);
    shot("cryo",viewAt({76.65f,3.1f,-3.55f},{77.12f,3.45f,-12.2f}),20);
    moveTo(77.2f,-5.75f);use(14);require((game.state&gates[5].unlock) && ((game.state>>22)&7)==4,"cryo handoff");
    moveTo(83.6f,-5.75f);moveTo(83.6f,-10);moveTo(88,-10);moveTo(88,-6);moveTo(94,-5.75f);
    while(game.phase<.55f)idle(1);use(16);require(game.errorTime>0 && !(game.state&gates[6].unlock),"phase miss");
    for(unsigned j=0;j<3;j++){
        int wait=0;while(std::abs(game.phase-.25f)>.025f && ++wait<420)idle(1);
        if(j==1)shot("phase",viewAt({89.1f,3.35f,-3.2f},{94.7f,4.57f,-12.7f}),20);
        use(16);require(((game.state>>28)&3)==j+1,"latch");
    }
    branchTour(6);moveTo(99.f,-5.f);
    moveTo(99.f,-5.75f);moveTo(100.5f,.4f);moveTo(104.6f,.4f);
    shot("dock",viewAt({104.5f,3.23f,.8f},{111.f,3.4f,-10.8f}),20);
    moveTo(110.65f,.4f);moveTo(110.65f,-3);idle(2);
    require(game.stars==0 && game.errorTime>0 && !game.finished(),"wrong tile");
    for(int i:starRoute){auto t=starPlate(i);moveTo(t.x,t.z);idle(4);}
    require(!game.finished() && game.stars==5 && game.gateOpen(7),"dock did not open workshop");
    moveTo(115.9f,-9.5f);moveTo(115.9f,1);moveTo(122.7f,1);
    auto actor=[&](Role role,int j=0){for(unsigned i=0;i<actorSpecs().size();++i)if(actorSpecs()[i].role==role && actorSpecs()[i].room==roomAt(player.position().x)&&j--==0)return int(i);throw std::runtime_error("missing actor");};
    auto take=[&](int id){auto eye=player.view(1).eye;aim=normalize(game.wing.poses[id].p-eye);require(game.wing.pointed(roomAt(eye.x),eye,aim)==id,"pickup ray");for(size_t j=0;j<scene.firstActorBox;++j)require(!hitBefore(eye,aim,scene.collision[j],length(game.wing.poses[id].p-eye)-actorSpecs()[id].half.x),"pickup occluded");game.wing.grab(id);};
    for(int r=8;r<18;r++){
        const float x=cellX(r);auto go=[&](float dx,float z){return moveTo(x+dx,z);};
        auto cam=[&](const char* label,Vec3 eye,Vec3 focus){eye.x+=x;focus.x+=x;shot(label,viewAt(eye,focus),18);};
        auto dump=[&](){for(unsigned i=0;i<actorSpecs().size();++i)if(actorSpecs()[i].room==r){auto p=game.wing.poses[i].p;std::printf("  %d (%.2f %.2f %.2f)\n",int(actorSpecs()[i].role),p.x-x,p.y,p.z);}};
        std::printf("ENTER %d\n",r);std::fflush(stdout);require(roomAt(player.position().x)==r,"entry");require(!game.finished(),"premature ending");
        if(r<17)require(!game.gateOpen(r),"exit already open");
        go(-9.65f,2.7f);aim={0,0,-1};
        if(r==8){
            game.wing.resetCell(scene,r);require(!game.wing.cleared && game.gateOpen(7),"room reset broke entry");
            go(-7.3f,-6);go(3.45f,-6);idle(170);require(!game.gateOpen(8),"one crate bypass");go(-7.3f,-6);go(-7.3f,-1.6f);go(3.45f,-1.6f);idle(170);
            cam("freight",{-5.5f,3.35f,-.15f},{3.6f,2.5f,-7.8f});
        }else if(r==9){
            go(-6,1.6f);use(17);idle(4);use(17);idle(100);require(!game.gateOpen(r),"empty silo bypass");use(17);idle(142);cam("silo",{4.85f,4.86f,-1.45f},{-3.24f,3.97f,-8.25f});idle(1400);require(!game.gateOpen(r),"open outlet bypass");use(17);idle(200);
        }else if(r==10){
            go(-7,-3.85f);take(actor(Role::Toss));aim={0,.48f,-.8773f};idle(100);
            go(-6,0);go(3,-.50f);go(3,-7.09f);idle(150);resumeGame();game.wing.release({0,-1,0},true);idle(120);
            cam("arc",{-4.6f,3.1f,-2.2f},{3,3.15f,-9});
        }else if(r==11){
            go(-5,1.6f);use(18);idle(90);go(3,1.6f);use(19);idle(1300);
            cam("wind",{4.85f,3.6f,-1.15f},{-4.95f,3.07f,-7.95f});
        }else if(r==12){
            go(-7,-5.7f);take(actor(Role::Weight));aim={0,.36f,-.933f};idle(100);
            go(-6,-2.3f);go(1.13f,-2.3f);go(1.13f,-5.65f);idle(100);game.wing.release(aim,false);idle(150);
            go(1.13f,-3.1f);go(4.7f,-3.1f);take(actor(Role::Weight,1));aim={0,.36f,-.933f};idle(130);
            go(3.05f,-3.5f);go(3.05f,-5.65f);idle(150);game.wing.release(aim,false);idle(250);
            cam("balance",{-5.3f,3.35f,-1.7f},{2.05f,2.53f,-8.32f});
        }else if(r==13){
            go(-5,1.6f);use(20);idle(1060);use(20);idle(420);require(!game.gateOpen(r),"flood overshoot bypass");use(20);idle(54);use(20);idle(440);cam("tide",{-4.65f,5.62f,-.91f},{2.26f,3.56f,-8.05f});shot("tide-pt",viewAt({x-4.65f,5.62f,-.91f},{x+2.26f,3.56f,-8.05f}),68,true);
        }else if(r==14){
            go(-5,1.6f);use(21);idle(285);require(!game.gateOpen(r),"one kick bypass");auto bi=actor(Role::Bob);int remaining=840;while(game.wing.poses[bi].p.x>=x-.60f && --remaining>0)idle(1);while(game.wing.poses[bi].p.x<x-.20f && --remaining>0)idle(1);use(21);idle(90);cam("bell",{-4.9f,3.70f,-1.73f},{1.7f,3.91f,-8.85f});idle(650);
        }else if(r==15){
            go(-6.2f,-7);
            auto jump=[&](float dx,float z){
                for(int j=0;j<105;j++){auto delta=Vec3{x+dx,0,z}-player.position();delta.y=0;auto f=player.view(1);
                    if(length(delta)<.08f)tick({0,0,false,j==0});else tick({dot(delta,normalize(f.right)),dot(delta,normalize(Vec3{f.forward.x,0,f.forward.z})),true,j==0});}
                idle(30);};
            jump(-3.7f,-7);jump(-.05f,-8.05f);jump(3.6f,-7);cam("springs",{-5.6f,3.65f,-1.67f},{1.63f,2.55f,-8.03f});
        }else if(r==16){
            go(-8.3f,-8);take(actor(Role::Striker));aim=normalize(Vec3{1,-.47f,0});idle(140);go(-5.25f,-8);idle(120);
            game.wing.release(normalize(Vec3{1,-.09f,0}),true);idle(710);
            cam("impact",{-6.f,3.03f,-3.55f},{2.7f,2.05f,-8.5f});
        }else{
            go(-5,1.6f);use(22);idle(360);go(3,1.6f);use(23);idle(380);
            cam("polar",{-3.7f,3.35f,-.9f},{1.45f,4.65f,-10.3f});idle(400);go(-5,1.6f);use(22);idle(400);require(!game.finished(),"one core bypass");go(3,1.6f);use(23);go(7,1.6f);use(192);idle(550);go(-5,1.6f);use(22);idle(360);go(3,1.6f);use(23);idle(700);go(-5,1.6f);use(22);idle(400);
        }
        if(!(game.wing.cleared&(1u<<(r-8)))){dump();throw std::runtime_error(std::format("unsolved room {} score {} switches {} feet {},{},{}",r,game.wing.score[r-8],game.wing.switches[r-8],player.position().x-x,player.position().y,player.position().z));}
        if(r==11||r==15){if(r==15){go(6,-7);go(6,2.7f);}else go(3,2.7f);branchTour(r);go(-9.65f,2.7f);}
        if(r<17){if(r==8)go(2.9f,-3);if(r==15)go(6,2.7f);if(r==16){go(-8.9f,-8);go(-8.9f,2.7f);}go((r==8||r==10||r==12||r==15)?(player.position().x-x):9.6f,2.7f);go(9.65f,2.7f);go(9.65f,gates[r].z);moveTo(gates[r].x+2.35f,gates[r].z);}
    }
    require(game.wing.cleared==1023 && game.finished() && scene.solved==((1ull<<totalRooms)-1) && scene.visited==scene.solved,"final completion or visits missing");
    resumeGame(true);
    auto cine=departureView(player.view(float(size.width)/size.height),4.6f,float(size.width)/size.height);
    shot("departure",cine,24,true);state.flags=8;state.errorTime=4.6f;renderer.render(cine,size,state);renderer.captureBmp(opt.capture.parent_path()/"ending.bmp");
    game.wing.resetCell(scene,17);require(game.finished(),"local reset erased progression");
    moveTo(cellX(17)-9.65f,2.7f);moveTo(cellX(17)-9.65f,-10);moveTo(gates[16].x-5.7f,-10);
    idle(150);require(roomAt(player.position().x)==16 && game.finished() && game.lift[16]==0,"return after departure");
    game.reset(scene);require(!game.finished() && !game.wing.cleared && !game.stars && game.lift.back()==0,"restart");
    {std::ofstream damaged(testDir/L"station.sav",std::ios::binary|std::ios::trunc);damaged<<"incomplete";}
    bool restoredEnd=false;require(checkpoint.load(player,game,scene,restoredEnd)==Checkpoint::Resume::backup,"backup not restored");
    std::puts("Checkpoint resumed on a lift, while carrying, after the ending and from a damaged primary");
    std::printf("PASS 50 rooms, 49 gates, ten mechanical cells, three cargo puzzles, interdeck pump, optical shaft and "
                "floating mirror, reset and final. %u frames.\n",
                frameNumber);
}

