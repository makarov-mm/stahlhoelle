// Entry point: the game loop, the command line and the capture mode used for screenshots.
#include "Checkpoint.h"
#include "Player.h"
#include "Renderer.h"
#include "Sound.h"
#include "VulkanContext.h"
#include "Window.h"

#include <shellapi.h> // needs <windows.h>, which Window.h provides
#include <algorithm>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <exception>
#include <format>
#include <memory>
#include <numbers>
#include <optional>
#include <print>
#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>

namespace {
    constexpr float tau = 2 * std::numbers::pi_v<float>;
    constexpr float kPhysicsStep = 1.f / 120; // seconds
    constexpr char kUsage[] = "Use --capture FILE.bmp [--pt] [--frames N] [--clean]";

    struct Options {
        std::filesystem::path capture; // render `frames` frames, save the last one here and quit
        int frames = 48;
        bool pt = false, clean = false; // start path traced; hide the HUD
    };

    Options options() {
        int count = 0;
        using ArgumentList = std::unique_ptr<LPWSTR[], decltype([](LPWSTR *list) { LocalFree(list); })>;
        const ArgumentList owner{CommandLineToArgvW(GetCommandLineW(), &count)};
        if (!owner)
            throw std::runtime_error("Could not read the command line");
        const std::span args{owner.get(), static_cast<std::size_t>(count)};
        Options opts;
        for (std::size_t i = 1; i < args.size(); i++) {
            const std::wstring_view arg = args[i];
            const bool hasValue = i + 1 < args.size();
            if (arg == L"--capture" && hasValue) {
                opts.capture = args[++i];
                if (opts.capture.empty())
                    throw std::runtime_error(kUsage);
            } else if (arg == L"--frames" && hasValue) {
                const wchar_t *text = args[++i];
                wchar_t *end = nullptr;
                errno = 0;
                const long frames = std::wcstol(text, &end, 10);
                if (end == text || *end != L'\0' || errno == ERANGE)
                    throw std::runtime_error(kUsage);
                opts.frames = static_cast<int>(std::clamp(frames, 1L, 8192L));
            } else if (arg == L"--pt")
                opts.pt = true;
            else if (arg == L"--clean")
                opts.clean = true;
            else
                throw std::runtime_error(kUsage);
        }
        return opts;
    }

    // True if the ray from `eye` along `dir` enters the box before travelling `limit`.
    bool hitBefore(Vec3 eye, Vec3 dir, const Box &b, float limit) {
        float lo = 0, hi = limit;
        const auto slab = [&](float x, float d, float a, float z) {
            if (std::abs(d) < .00001f)
                return x >= a && x <= z;
            const float t1 = (a - x) / d, t2 = (z - x) / d;
            lo = std::max(lo, std::min(t1, t2));
            hi = std::min(hi, std::max(t1, t2));
            return lo < hi;
        };
        return slab(eye.x, dir.x, b.lo.x, b.hi.x) && slab(eye.y, dir.y, b.lo.y, b.hi.y) &&
               slab(eye.z, dir.z, b.lo.z, b.hi.z);
    }

    // Point of the intake pool that the camera looks at, unless something stands in the way.
    std::optional<Vec3> aimAtPool(const Scene &scene, const CameraView &v) {
        if (v.forward.y >= -.015f)
            return {};
        const float t = (gpu::kWaterY - v.eye.y) / v.forward.y;
        const Vec3 p = v.eye + v.forward * t;
        if (t <= 0 || std::abs(p.x) >= gpu::kPoolHalfX || std::abs(p.z) >= gpu::kPoolHalfZ)
            return {};
        for (const Box &box : scene.collision)
            if (hitBefore(v.eye, v.forward, box, t))
                return {};
        return p;
    }

    // Starts a ripple where the camera looks at a decorative pool; false if it looks elsewhere.
    bool disturbFromView(Scene &scene, const PoolSurface &pool, const CameraView &view) {
        if (view.forward.y >= -.015f)
            return false;
        const float y = scene.surfaceY(pool);
        const float t = (y - view.eye.y) / view.forward.y;
        const Vec3 hit = view.eye + view.forward * t;
        if (t <= 0 || std::abs(hit.x - pool.center.x) >= pool.w || std::abs(hit.z - pool.center.z) >= pool.d)
            return false;
        for (const std::size_t n : scene.solids[pool.room])
            if (hitBefore(view.eye, view.forward, scene.collision[n], t - .015f))
                return false;
        scene.disturb(hit, .38f);
        return true;
    }

    // Camera of the ending: eases from where the player stood to a fixed view of the departure window.
    CameraView departureView(const CameraView &from, float seconds, float aspect) {
        float t = std::clamp(seconds / 4.2f, 0.f, 1.f);
        t = t * t * (3 - 2 * t);
        const Vec3 eye = from.eye + (Vec3{cellX(rooms::polar_crane), 4.6f, -10.8f} - from.eye) * t;
        float yaw = std::atan2(from.forward.x, -from.forward.z);
        yaw += std::remainder(-yaw, tau) * t; // turn to yaw 0 the short way round
        const float pitch = std::lerp(std::asin(std::clamp(from.forward.y, -1.f, 1.f)), .15f, t);
        const Vec3 f{std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
        const Vec3 r = normalize(cross(f, {0, 1, 0}));
        return {eye, f, r * (aspect * k_tan_half_fov), cross(r, f) * k_tan_half_fov};
    }

    #ifdef UNDERTOW_WALKTHROUGH
    #include "../tests/Walkthrough.inl"
    #endif

    void run(const Options &opt) {
        using Clock = std::chrono::steady_clock;
        const bool capture = !opt.capture.empty();
        Window window{L"Undertow | Intake 07", 1920, 1080, capture};
        VulkanContext context{window.instance(), window.handle()};
        Scene scene = buildPumpingStation();
        Renderer render{context, scene, executableDirectory() / "shaders"};
    #ifdef UNDERTOW_WALKTHROUGH
        if (capture) {
            walkthrough(opt, window, scene, render);
            return;
        }
    #endif
        Sound sound(!capture);
        float pace = 0, impactCooldown = 0;
        std::array<int, portalCount> doorDirection{};
        Player player;
        Station station;
        Vec3 lastEye{};
        FrameState state{};
        state.flags = (opt.pt ? kPathTraced : 0u) | (opt.clean ? kHudHidden : 0u);
        auto last = Clock::now(), report = last;
        unsigned count = 0, displayFrames = 0;
        float stepClock = 0, waveClock = 0, stepSplash = 0;
        bool jumping = false, ending = false, endingSeen = false;
        CameraView departureStart{};
        float endTime = 0, exhibitClock = 0;
        gpu::vec4 pendingSplash{};

        // ---- Save slot ---------------------------------------------------------------------
        // Capture runs neither load nor save. The game saves on entering a room, on every solved
        // puzzle, every 15 seconds and on exit.
        std::optional<Checkpoint> checkpoint;
        bool saveWarning = false; // a failed write is reported once, not every 15 seconds
        if (!capture) {
            checkpoint.emplace(Checkpoint::user_directory());
            auto resumed = checkpoint->load(player, station, scene, endingSeen);
            const wchar_t *notice = nullptr;
            if (resumed == Checkpoint::Resume::damaged)
                notice = L"The save and its backup could not be read. Press R and confirm to start a new save.";
            else if (!checkpoint->writable())
                notice = L"This session cannot update the save slot. Check whether another copy of Undertow is running or "
                         L"the save folder is read-only.";
            else if (resumed == Checkpoint::Resume::backup)
                notice = L"Undertow restored the previous autosave.";
            if (notice)
                MessageBoxW(window.handle(), notice, L"Undertow / save", MB_OK | MB_ICONINFORMATION);
        }
        auto saveGame = [&]() {
            if (!checkpoint || !checkpoint->writable())
                return;
            if (checkpoint->save(player, station, scene, endingSeen && !ending)) {
                saveWarning = false;
                return;
            }
            if (!saveWarning)
                MessageBoxW(window.handle(),
                            L"Could not write the game save. Check available disk space and folder access.",
                            L"Undertow / save", MB_OK | MB_ICONWARNING);
            saveWarning = true;
        };
        int savedRoom = room_at(player.position());
        std::uint64_t savedSolves = scene.solved;
        auto nextSave = Clock::now() + std::chrono::seconds(15);
        while (window.processMessages()) {
            const auto now = Clock::now();
            const float dt = capture ? 1.f / 60 : std::clamp(std::chrono::duration<float>(now - last).count(), 0.f, .10f);
            last = now;
            const VkExtent2D size{window.width(), window.height()};
            if (!capture && (!size.width || !size.height || IsIconic(window.handle()))) {
                window.waitForMessages();
                last = Clock::now();
                continue;
            }
            const float aspect = float(size.width) / float(std::max(1u, size.height));

            // ---- Input ---------------------------------------------------------------
            Input input = window.takeInput();
            if (input.audio)
                sound.toggle();
            if (input.path) {
                state.flags ^= kPathTraced;
                render.resetAccumulation();
            }
            scene.freezeFx = (state.flags & kPathTraced) != 0;
            if (input.help) {
                state.flags ^= kHelpShown;
                state.flags &= ~kHudHidden;
            }
            if (input.hud)
                state.flags ^= kHudHidden;
            if (input.reset && !capture && window.confirmRestart()) {
                ending = endingSeen = false;
                endTime = 0;
                exhibitClock = 0;
                player = Player{};
                station.reset(scene);
                checkpoint->confirmNewGame();
                saveGame();
                pendingSplash = {};
                waveClock = stepClock = stepSplash = pace = 0;
                doorDirection.fill(0);
                jumping = false;
                render.resetAccumulation();
            }
            if (!ending)
                player.look(input.dx, input.dy);
            const bool focused = !capture && GetForegroundWindow() == window.handle();
            const auto held = [&](int key) { return focused && (GetAsyncKeyState(key) & 0x8000) != 0; };
            Movement move{float(held('D')) - float(held('A')), float(held('W')) - float(held('S')), held(VK_SHIFT), false};
            if (ending)
                move = {};
            jumping |= input.jump && !ending;

            // ---- Simulation at a fixed step ------------------------------------------
            const Vec3 old = player.position();
            const bool previouslyWet = player.wading();
            const int startRoom = room_at(old);
            if (input.localReset && !ending) {
                // Backspace puts the current room back; what has been unlocked stays unlocked.
                if (startRoom >= mainRooms) {
                    if ((startRoom != lightWell::room && startRoom != mirrorPool::room) ||
                        !station.decks.complete(startRoom)) {
                        station.decks.meters[startRoom - mainRooms] = {};
                    }
                    if (startRoom == lightWell::room) {
                        station.shaft = {};
                        station.shaft.powered = station.decks.complete(startRoom);
                    }
                    if (startRoom == mirrorPool::room) {
                        station.floatCircuit = {};
                        station.floatCircuit.primed = station.decks.complete(startRoom);
                    }
                    station.decks.ascending[startRoom - mainRooms] = false;
                }
                station.wing.resetCell(scene, startRoom);
            }
            // Remembered for the sound cues below.
            const int beforePlate = station.decks.plate, previousBeat = pulsePhase(station.decks.clock);
            const unsigned beforeImpacts = scene.impactSerial, beforeRipples = scene.rippleHead;
            const auto beforeDoors = station.decks.doors;
            const auto beforeLifts = station.lift;
            const auto beforeSolved = scene.solved;
            const bool pumpWasOnline = station.wing.pumpOnline;
            const auto beforeCalibration = station.wing.calibrated;
            const float startLift = has_lift(startRoom) ? station.decks.drive[startRoom - mainRooms] : 0;
            const Vec3 aim = player.view(1).forward;
            for (stepClock += dt; stepClock >= kPhysicsStep; stepClock -= kPhysicsStep) {
                move.jump = std::exchange(jumping, false);
                station.step_player(scene, player, move, kPhysicsStep, aim);
            }
            const Vec3 p = player.position();
            const float moved = length(p - old);
            // The camera is blended between the last two physics steps.
            CameraView v = player.view(aspect, stepClock / kPhysicsStep);

            // ---- Consoles and carried objects ----------------------------------------
            const int nearby = nearbyTerminal(p, v.forward);
            int object = station.wing.pointed(room_at(p), v.eye, v.forward);
            if (object >= 0) {
                // Nothing can be picked up through a wall.
                const float reach = length(station.wing.poses[object].p - v.eye) - actorSpecs()[object].half.x;
                const auto walls = std::span{scene.collision}.first(scene.firstActorBox);
                if (std::ranges::any_of(walls, [&](const Box &box) { return hitBefore(v.eye, v.forward, box, reach); }))
                    object = -1;
            }
            if (!ending && input.grab) {
                if (station.wing.held >= 0)
                    station.wing.release(v.forward, false);
                else
                    station.wing.grab(object);
            }
            if (!ending && input.ripple && station.wing.held >= 0) {
                sound.play(Cue::Throw);
                station.wing.release(v.forward, true);
                input.ripple = false; // the click threw the object; it does not also stir the water
            }

            // ---- Ending --------------------------------------------------------------
            if (station.finished() && !std::exchange(endingSeen, true)) {
                departureStart = v;
                ending = true;
                endTime = 0;
            }
            if (ending) {
                endTime += dt;
                if (input.interact && endTime >= 3.f)
                    ending = false;
                else
                    v = departureView(departureStart, endTime, aspect);
            } else if (input.interact && nearby >= 0) {
                station.use(nearby);
                sound.play(station.errorTime > 0 ? Cue::Reject : Cue::Switch);
            }

            station.advance_optics(dt);
            if (ending)
                state.flags |= kEnding;
            else
                state.flags &= ~kEnding;

            // ---- Frame state ---------------------------------------------------------
            // Anything that changes the picture restarts the path tracer's accumulation.
            const int room = room_at(v.eye);
            if (length(v.eye - lastEye) > .000001f || input.dx != 0 || input.dy != 0 || state.stations != station.state ||
                state.lift != station.lift || room != state.room || state.pose != station.pose ||
                state.geometryRevision != scene.geometryRevision || state.physicsRevision != station.wing.revision ||
                state.stars != station.stars || (room == rooms::resonance && state.phase != station.phase) || ending)
                render.resetAccumulation();
            // The lamps of the lens memory pulse with the station clock.
            if ((state.flags & kPathTraced) &&
                std::ranges::any_of(std::array<int, 5>{sideRoom::lensMemory, sideRoom::zenithReader, sideRoom::echoVault,
                                                       sideRoom::clockEscapement, sideRoom::beaconLens},
                                    [&](int i) { return graphDistance(room, mainRooms + i) <= 1; }) &&
                pulsePhase(station.decks.clock) != previousBeat)
                render.resetAccumulation();
            lastEye = v.eye;
            state.room = room;
            state.geometryRevision = scene.geometryRevision;
            state.lift = station.lift;
            state.stations = station.state;
            state.pose = station.pose;
            state.beam = station.beam;
            state.phase = station.phase;
            state.stars = station.stars;
            state.actorRoomRevision = scene.actorRoomRevision;
            state.physicsRevision = station.wing.revision;
            const int cell = std::clamp(room - wingFirst, 0, wingRooms - 1);
            state.workshopHud = (station.wing.cleared << 3) | (station.wing.score[cell] << 13) |
                                ((station.wing.switches[cell] & 3u) << 18) | ((station.wing.switches[cell] & 4u) << 20) |
                                (unsigned(station.wing.held >= 0) << 20) | (unsigned(object >= 0) << 21);
            const bool pathTraced = (state.flags & kPathTraced) != 0;
            if (room >= rooms::pressure_trim && (!pathTraced || ending))
                exhibitClock = std::fmod(exhibitClock + dt, 7200.f);
            state.exhibitTime = exhibitClock;
            state.nearby = unsigned(nearby + 1);
            state.errorTime = ending ? endTime : station.errorTime;

            // ---- Water of the intake hall ---------------------------------------------
            // The wave simulation runs at 60 Hz and stands still while a path-traced image converges.
            state.waveSteps = 0;
            if (!pathTraced && state.room <= rooms::pressure_trim) {
                stepSplash = std::max(0.f, stepSplash - dt);
                if (player.wading() && (!previouslyWet || (moved > .0001f && stepSplash == 0))) {
                    pendingSplash = {p.x, p.z, previouslyWet ? .061f : .12f, 0};
                    stepSplash = .31f;
                }
                if (input.ripple)
                    if (const auto target = aimAtPool(scene, v))
                        pendingSplash = {target->x, target->z, .13f, 0};
                waveClock += dt;
                state.waveSteps = std::min(6u, static_cast<unsigned>(waveClock * 60.f));
                waveClock -= float(state.waveSteps) / 60.f;
                state.time += float(state.waveSteps) / 60.f;
                const bool pumping = station.gateOpen(rooms::intake);
                state.rotorAngle =
                    std::fmod(state.rotorAngle + (pumping ? 2.25f : .085f) * float(state.waveSteps) / 60.f, tau);
            }
            // ---- Sound --------------------------------------------------------------------
            sound.ambience(room);
            const int beat = pulsePhase(station.decks.clock);
            if (rhythmic(room) && !ending && beat != previousBeat)
                sound.play(beat == 0 ? Cue::Downbeat : Cue::Beat);
            impactCooldown -= dt;
            if (scene.impactSerial != beforeImpacts && impactCooldown <= 0) {
                sound.play(Cue::Impact);
                impactCooldown = .10f;
            }
            if (scene.rippleHead != beforeRipples) {
                const auto &wave = scene.ripples[(scene.rippleHead - 1) % scene.ripples.size()];
                sound.play(wave.w < .20f ? Cue::Trickle : Cue::Splash);
            }
            if (station.decks.plate != beforePlate && station.decks.plate >= 0)
                sound.play(station.errorTime > 0 ? Cue::Reject : Cue::Switch);
            if (beforeSolved != scene.solved || beforeCalibration != station.wing.calibrated ||
                pumpWasOnline != station.wing.pumpOnline)
                sound.play(Cue::Chime);
            if (input.jump)
                sound.play(Cue::Step);
            pace += std::hypot(p.x - old.x, p.z - old.z);
            const bool footstep = pace > .95f; // one step per 0.95 m walked
            if (footstep) {
                pace = 0;
                sound.play(Cue::Step);
            }
            if (pendingSplash.z > 0 && state.waveSteps)
                sound.play(Cue::Splash);
            // A moving lift hums three times per metre of travel.
            if (has_lift(room)) {
                const float height = station.decks.drive[room - mainRooms];
                if (std::abs(startLift - height) > .0001f && int(height * 3) != int(startLift * 3))
                    sound.play(Cue::Lift);
            }
            // A door sounds when it starts to move or reverses.
            constexpr int mainGates = int(gates.size());
            for (int i = 0; i < portalCount; i++) {
                const float delta = i < mainGates ? station.lift[i] - beforeLifts[i]
                                                  : station.decks.doors[i - mainGates] - beforeDoors[i - mainGates];
                const int direction = (delta > 0) - (delta < 0);
                if (direction && direction != doorDirection[i])
                    sound.play(Cue::Gate);
                doorDirection[i] = direction;
            }
            for (const PoolSurface &water : scene.pools) {
                if (water.room != room)
                    continue;
                const float y = scene.surfaceY(water);
                const auto inside = [&](Vec3 q) {
                    return std::abs(q.x - water.center.x) < water.w && std::abs(q.z - water.center.z) < water.d;
                };
                if (footstep && inside(p) && p.y < y + .06f) {
                    scene.disturb(p, .24f);
                    sound.play(Cue::Splash);
                }
                if (input.ripple && disturbFromView(scene, water, v)) {
                    sound.play(Cue::Splash);
                    render.resetAccumulation();
                }
            }
            state.splash = pendingSplash;

            // ---- Render ----------------------------------------------------------------
            if (render.render(v, size, state)) {
                if (state.waveSteps)
                    pendingSplash = {};
                ++displayFrames;
                ++count;
                if (capture && count == static_cast<unsigned>(opt.frames)) {
                    render.captureBmp(opt.capture);
                    std::println("{} | {} x {} | {} frames | {}", context.deviceName(), size.width, size.height, count,
                                 pathTraced ? "path tracing" : "ray tracing");
                    return;
                }
            }
            const int occupied = room_at(player.position());
            if (checkpoint && (now >= nextSave || occupied != savedRoom || scene.solved != savedSolves ||
                               beforeCalibration != station.wing.calibrated || pumpWasOnline != station.wing.pumpOnline)) {
                saveGame();
                savedRoom = occupied;
                savedSolves = scene.solved;
                nextSave = now + std::chrono::seconds(15);
            }
            if (!capture && now - report > std::chrono::milliseconds(600)) {
                const float elapsed = std::chrono::duration<float>(now - report).count();
                const std::wstring mode = pathTraced ? std::format(L"PT / {} spp", render.samplesPerPixel()) : L"Live RT";
                window.setTitle(std::format(L"Undertow  |  {}  |  {:.0f} FPS  |  {}", mode, displayFrames / elapsed,
                                            widen(context.deviceName())));
                displayFrames = 0;
                report = now;
            }
        }
        saveGame();
    }

    // A GUI process starts without usable standard streams. Send them to the console of the parent
    // process if there is one, keep redirections to files or pipes, and discard the output otherwise.
    void connectStandardStreams() {
        const bool console = AttachConsole(ATTACH_PARENT_PROCESS) != FALSE;
        for (const auto &[id, stream] : {std::pair{STD_OUTPUT_HANDLE, stdout}, std::pair{STD_ERROR_HANDLE, stderr}}) {
            const HANDLE handle = GetStdHandle(id);
            const bool valid = handle && handle != INVALID_HANDLE_VALUE && GetFileType(handle) != FILE_TYPE_UNKNOWN;
            FILE *reopened = nullptr;
            if (!valid)
                freopen_s(&reopened, console ? "CONOUT$" : "NUL", "w", stream);
            else if (GetFileType(handle) == FILE_TYPE_CHAR && console)
                freopen_s(&reopened, "CONOUT$", "w", stream);
        }
    }

}

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    connectStandardStreams();

    // Capture runs are scripted: report errors to the caller instead of waiting at a message box.
    const bool scripted = std::wstring_view{GetCommandLineW()}.contains(L"--capture");

    try {
        run(options());
    } catch (const std::exception &e) {
        if (scripted) {
            OutputDebugStringA(e.what());
            std::println(stderr, "{}", e.what());
        } else {
            MessageBoxW(nullptr, widen(e.what()).c_str(), L"Undertow", MB_OK | MB_ICONERROR);
        }

        return 1;
    }

    return 0;
}
