// Entry point: the game loop, the command line and the capture mode used for screenshots.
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

// Camera of the ending: eases from where the player stood to a fixed view of the departure window.
bool disturbFromView(Scene &scene, const PoolSurface &pool, const CameraView &view) {
    if (view.forward.y >= -.015f)
        return false;
    float y = pool.tidal ? scene.floodLevel : pool.center.y;
    float t = (y - view.eye.y) / view.forward.y;
    Vec3 hit = view.eye + view.forward * t;
    if (t <= 0 || std::abs(hit.x - pool.center.x) >= pool.w || std::abs(hit.z - pool.center.z) >= pool.d)
        return false;
    for (size_t n : scene.solids[pool.room])
        if (hitBefore(view.eye, view.forward, scene.collision[n], t - .015f))
            return false;
    scene.disturb(hit, .38f);
    return true;
}

CameraView departureView(const CameraView &from, float seconds, float aspect) {
    float t = std::clamp(seconds / 4.2f, 0.f, 1.f);
    t = t * t * (3 - 2 * t);
    const Vec3 eye = from.eye + (Vec3{cellX(rooms::polarCrane), 4.6f, -10.8f} - from.eye) * t;
    float yaw = std::atan2(from.forward.x, -from.forward.z);
    yaw += std::remainder(-yaw, tau) * t; // turn to yaw 0 the short way round
    const float pitch = std::lerp(std::asin(std::clamp(from.forward.y, -1.f, 1.f)), .15f, t);
    const Vec3 f{std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    const Vec3 r = normalize(cross(f, {0, 1, 0}));
    return {eye, f, r * (aspect * kTanHalfFov), cross(r, f) * kTanHalfFov};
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
        if (input.reset) {
            ending = endingSeen = false;
            endTime = 0;
            exhibitClock = 0;
            player = Player{};
            station.reset(scene);
            pendingSplash = {};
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
        if (const int room = roomAt(old); input.localReset && room >= wingFirst && room < mainRooms && !ending)
            station.wing.resetCell(scene, room);
        if (input.localReset && roomAt(old) >= 18) {
            int i = roomAt(old) - 18;
            station.decks.meters[i] = {};
            station.decks.ascending[i] = false;
        }
        const int beforePlate = station.decks.plate, previousBeat = pulsePhase(station.decks.clock);
        const unsigned beforeImpacts = scene.impactSerial, beforeRipples = scene.rippleHead;
        const auto beforeDoors = station.decks.doors;
        const auto beforeLifts = station.lift;
        const auto beforeSolved = scene.solved;
        float startLift = hasElevator(roomAt(old)) ? station.decks.drive[roomAt(old) - 18] : 0;
        const Vec3 aim = player.view(1).forward;
        for (stepClock += dt; stepClock >= kPhysicsStep; stepClock -= kPhysicsStep) {
            move.jump = std::exchange(jumping, false);
            station.stepPlayer(scene, player, move, kPhysicsStep, aim);
        }
        const Vec3 p = player.position();
        const float moved = length(p - old);
        // The camera is blended between the last two physics steps.
        CameraView v = player.view(aspect, stepClock / kPhysicsStep);

        // ---- Consoles and carried objects ----------------------------------------
        const int nearby = nearbyTerminal(p, v.forward);
        int object = station.wing.pointed(roomAt(p), v.eye, v.forward);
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

        station.advanceOptics(dt);
        if (ending)
            state.flags |= kEnding;
        else
            state.flags &= ~kEnding;

        // ---- Frame state ---------------------------------------------------------
        // Anything that changes the picture restarts the path tracer's accumulation.
        const int room = roomAt(v.eye);
        if (length(v.eye - lastEye) > .000001f || input.dx != 0 || input.dy != 0 || state.stations != station.state ||
            state.lift != station.lift || room != state.room || state.pose != station.pose ||
            state.geometryRevision != scene.geometryRevision || state.physicsRevision != station.wing.revision ||
            state.stars != station.stars || (room == rooms::resonance && state.phase != station.phase) || ending)
            render.resetAccumulation();
        if ((state.flags & kPathTraced) && graphDistance(room, 36) <= 1 &&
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
        state.physicsRevision = station.wing.revision;
        const int cell = std::clamp(room - wingFirst, 0, wingRooms - 1);
        state.workshopHud = (station.wing.cleared << 3) | (station.wing.score[cell] << 13) |
                            ((station.wing.switches[cell] & 3u) << 18) | ((station.wing.switches[cell] & 4u) << 20) |
                            (unsigned(station.wing.held >= 0) << 20) | (unsigned(object >= 0) << 21);
        const bool pathTraced = (state.flags & kPathTraced) != 0;
        if (room >= rooms::pressureTrim && (!pathTraced || ending))
            exhibitClock = std::fmod(exhibitClock + dt, 7200.f);
        state.exhibitTime = exhibitClock;
        state.nearby = unsigned(nearby + 1);
        state.errorTime = ending ? endTime : station.errorTime;

        // ---- Water of the intake hall ---------------------------------------------
        // The wave simulation runs at 60 Hz and stands still while a path-traced image converges.
        state.waveSteps = 0;
        if (!pathTraced && state.room <= rooms::pressureTrim) {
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
        sound.ambience(room);
        impactCooldown -= dt;
        if (scene.impactSerial != beforeImpacts && impactCooldown <= 0) {
            sound.play(Cue::Impact);
            impactCooldown = .10f;
        }
        if (scene.rippleHead != beforeRipples)
            sound.play(Cue::Splash);
        if (station.decks.plate != beforePlate && station.decks.plate >= 0)
            sound.play(Cue::Switch);
        if (beforeSolved != scene.solved)
            sound.play(Cue::Chime);
        if (input.jump)
            sound.play(Cue::Step);
        pace += std::hypot(p.x - old.x, p.z - old.z);
        bool footstep = pace > .95f;
        if (footstep) {
            pace = 0;
            sound.play(Cue::Step);
        }
        if (pendingSplash.z > 0 && state.waveSteps)
            sound.play(Cue::Splash);
        if (hasElevator(room) && std::abs(startLift - station.decks.drive[room - 18]) > .0001f &&
            int(station.decks.drive[room - 18] * 3) != int(startLift * 3))
            sound.play(Cue::Lift);
        for (int i = 0; i < portalCount; i++) {
            float delta = i < 17 ? station.lift[i] - beforeLifts[i] : station.decks.doors[i - 17] - beforeDoors[i - 17];
            int direction = (delta > 0) - (delta < 0);
            if (direction && direction != doorDirection[i])
                sound.play(Cue::Gate);
            doorDirection[i] = direction;
        }
        for (auto &water : scene.pools) {
            if (water.room != room)
                continue;
            float y = water.tidal ? scene.floodLevel : water.center.y;
            auto inside = [&](Vec3 q) {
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
        if (!capture && now - report > std::chrono::milliseconds(600)) {
            const float elapsed = std::chrono::duration<float>(now - report).count();
            const std::wstring mode = pathTraced ? std::format(L"PT / {} spp", render.samplesPerPixel()) : L"Live RT";
            window.setTitle(std::format(L"Undertow  |  {}  |  {:.0f} FPS  |  {}", mode, displayFrames / elapsed,
                                        widen(context.deviceName())));
            displayFrames = 0;
            report = now;
        }
    }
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

} // namespace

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
        } else
            MessageBoxW(nullptr, widen(e.what()).c_str(), L"Undertow", MB_OK | MB_ICONERROR);
        return 1;
    }
    return 0;
}
