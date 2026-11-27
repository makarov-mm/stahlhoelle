#include "Player.h"
#include "Renderer.h"
#include "VulkanContext.h"
#include "Window.h"
#include <shellapi.h>
#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <exception>
#include <format>
#include <fstream>
#include <optional>
#include <stdexcept>

namespace {
struct Options {
    std::filesystem::path capture;
    int frames = 48;
    bool pt = false, clean = false;
};
Options options() {
    int n = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &n);
    Options opts;
    for (int i = 1; i < n; i++) {
        std::wstring_view arg = argv[i];
        if (arg == L"--capture" && i + 1 < n)
            opts.capture = argv[++i];
        else if (arg == L"--frames" && i + 1 < n)
            opts.frames = std::clamp(std::stoi(argv[++i]), 1, 8192);
        else if (arg == L"--pt")
            opts.pt = true;
        else if (arg == L"--clean")
            opts.clean = true;
        else {
            LocalFree(argv);
            throw std::runtime_error("Use --capture FILE.bmp [--pt] [--frames N] [--clean]");
        }
    }
    LocalFree(argv);
    return opts;
}
bool hitBefore(Vec3 eye, Vec3 dir, const Box &b, float limit) {
    float lo = 0, hi = limit;
    auto slab = [&](float x, float d, float a, float z) {
        if (std::abs(d) < .00001f)
            return x >= a && x <= z;
        float t1 = (a - x) / d, t2 = (z - x) / d;
        lo = std::max(lo, std::min(t1, t2));
        hi = std::min(hi, std::max(t1, t2));
        return lo < hi;
    };
    return slab(eye.x, dir.x, b.lo.x, b.hi.x) && slab(eye.y, dir.y, b.lo.y, b.hi.y) &&
           slab(eye.z, dir.z, b.lo.z, b.hi.z);
}
std::optional<Vec3> aimAtPool(const Scene &scene, const CameraView &v) {
    if (v.forward.y >= -.015f)
        return {};
    float t = (gpu::kWaterY - v.eye.y) / v.forward.y;
    Vec3 p = v.eye + v.forward * t;
    if (t <= 0 || std::abs(p.x) >= gpu::kPoolHalfX || std::abs(p.z) >= gpu::kPoolHalfZ)
        return {};
    for (const auto &box : scene.collision)
        if (hitBefore(v.eye, v.forward, box, t))
            return {};
    return p;
}
CameraView departureView(const CameraView &from, float seconds, float aspect) {
    float t = std::clamp(seconds / 4.2f, 0.f, 1.f);
    t = t * t * (3 - 2 * t);
    Vec3 eye = from.eye + (Vec3{cellX(17), 4.6f, -10.8f} - from.eye) * t;
    float yaw = std::atan2(from.forward.x, -from.forward.z);
    yaw += std::remainder(-yaw, 6.2831853f) * t;
    float pitch = std::lerp(std::asin(std::clamp(from.forward.y, -1.f, 1.f)), .15f, t);
    Vec3 f{std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    Vec3 r = normalize(cross(f, {0, 1, 0}));
    return {eye, f, r * (aspect * .665f), cross(r, f) * .665f};
}
#ifdef UNDERTOW_WALKTHROUGH
#include "../tests/Walkthrough.inl"
#endif
void run(const Options &opt) {
    using Clock = std::chrono::steady_clock;
    bool capture = !opt.capture.empty();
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
    Player player;
    Station station;
    Vec3 lastEye{};
    FrameState state{};
    state.flags = (opt.pt ? 1u : 0u) | (opt.clean ? 4u : 0u);
    auto last = Clock::now(), report = last;
    unsigned count = 0, displayFrames = 0;
    float stepClock = 0, waveClock = 0, stepSplash = 0;
    bool jumping = false, ending = false;
    CameraView departureStart{};
    float endTime = 0, exhibitClock = 0;
    gpu::vec4 pendingSplash{};
    while (window.processMessages()) {
        auto now = Clock::now();
        float dt = capture ? 1.f / 60 : std::clamp(std::chrono::duration<float>(now - last).count(), 0.f, .10f);
        last = now;
        VkExtent2D size{window.width(), window.height()};
        if (!capture && (!size.width || !size.height || IsIconic(window.handle()))) {
            window.waitForMessages();
            last = Clock::now();
            continue;
        }
        auto input = window.takeInput();
        if (input.path) {
            state.flags ^= 1u;
            render.resetAccumulation();
        }
        if (input.help) {
            state.flags ^= 2u;
            state.flags &= ~4u;
        }
        if (input.hud)
            state.flags ^= 4u;
        if (input.reset) {
            ending = false;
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
        bool focused = !capture && GetForegroundWindow() == window.handle();
        auto held = [&](int key) { return focused && (GetAsyncKeyState(key) & 0x8000) != 0; };
        Movement move{float(held('D')) - float(held('A')), float(held('W')) - float(held('S')), held(VK_SHIFT), false};
        if (ending)
            move = {};
        jumping |= input.jump && !ending;
        Vec3 old = player.position();
        bool previouslyWet = player.wading();
        int localRoom = roomAt(old.x);
        if (input.localReset && localRoom >= wingFirst && !ending)
            station.wing.resetCell(scene, localRoom);
        auto facing = player.view(1);
        for (stepClock += dt; stepClock >= 1.f / 120; stepClock -= 1.f / 120) {
            move.jump = std::exchange(jumping, false);
            station.stepPlayer(scene, player, move, 1.f / 120, facing.forward);
        }
        auto p = player.position();
        float moved = length(p - old);
        auto v = player.view(float(size.width) / float(std::max(1u, size.height)), stepClock * 120.f);
        int nearby = nearbyTerminal(p, v.forward);
        int object = station.wing.pointed(roomAt(p.x), v.eye, v.forward);
        if (object >= 0) {
            float reach = length(station.wing.poses[object].p - v.eye) - actorSpecs()[object].half.x;
            for (size_t i = 0; i < scene.firstActorBox; ++i)
                if (hitBefore(v.eye, v.forward, scene.collision[i], reach)) {
                    object = -1;
                    break;
                }
        }
        if (!ending && input.grab) {
            if (station.wing.held >= 0)
                station.wing.release(v.forward, false);
            else
                station.wing.grab(object);
        }
        if (!ending && input.ripple && station.wing.held >= 0) {
            station.wing.release(v.forward, true);
            input.ripple = false;
        }
        if (station.finished() && !(state.workshopHud & (1u << 12))) {
            departureStart = v;
            ending = true;
            endTime = 0;
        }
        if (ending) {
            endTime += dt;
            if (input.interact && endTime >= 3.f)
                ending = false;
            else
                v = departureView(departureStart, endTime, float(size.width) / size.height);
        } else if (input.interact)
            station.use(nearby);
        station.advanceOptics(dt);
        if (ending)
            state.flags |= 8u;
        else
            state.flags &= ~8u;
        int room = roomAt(v.eye.x);
        if (length(v.eye - lastEye) > .000001f || input.dx || input.dy || state.stations != station.state ||
            state.lift != station.lift || room != state.room || state.pose != station.pose ||
            state.physicsRevision != station.wing.revision || state.stars != station.stars ||
            (room == 6 && state.phase != station.phase) || ending)
            render.resetAccumulation();
        lastEye = v.eye;
        state.room = room;
        state.lift = station.lift;
        state.stations = station.state;
        state.pose = station.pose;
        state.beam = station.beam;
        state.phase = station.phase;
        state.stars = station.stars;
        state.physicsRevision = station.wing.revision;
        int k = std::max(0, room - wingFirst);
        state.workshopHud = (station.wing.cleared << 3) | (station.wing.score[k] << 13) |
                            (station.wing.switches[k] << 18) | (unsigned(station.wing.held >= 0) << 20) |
                            (unsigned(object >= 0) << 21);
        if (room >= 1 && (!(state.flags & 1u) || ending))
            exhibitClock = std::fmod(exhibitClock + dt, 7200.f);
        state.exhibitTime = exhibitClock;
        state.nearby = unsigned(nearby + 1);
        state.errorTime = ending ? endTime : station.errorTime;
        state.waveSteps = 0;
        if (!(state.flags & 1u) && state.room < 2) {
            stepSplash = std::max(0.f, stepSplash - dt);
            if (player.wading() && ((!previouslyWet) || (moved > .0001f && stepSplash == 0))) {
                pendingSplash = {p.x, p.z, previouslyWet ? .061f : .12f, 0};
                stepSplash = .31f;
            }
            if (input.ripple)
                if (auto aim = aimAtPool(scene, v))
                    pendingSplash = {aim->x, aim->z, .13f, 0};
            waveClock += dt;
            state.waveSteps = std::min(6u, static_cast<unsigned>(waveClock * 60.f));
            waveClock -= float(state.waveSteps) / 60.f;
            state.time += float(state.waveSteps) / 60.f;
            state.rotorAngle = std::fmod(
                state.rotorAngle + ((state.stations & 4u) ? 2.25f : .085f) * float(state.waveSteps) / 60.f, 6.2831853f);
        }
        state.splash = pendingSplash;
        if (render.render(v, size, state)) {
            if (state.waveSteps)
                pendingSplash = {};
            ++displayFrames;
            ++count;
            if (capture && count == static_cast<unsigned>(opt.frames)) {
                render.captureBmp(opt.capture);
                std::fprintf(stdout, "%s | %u x %u | %u frames | %s\n", context.deviceName().c_str(), size.width,
                             size.height, count, (state.flags & 1u) ? "path tracing" : "ray tracing");
                return;
            }
        }
        if (!capture && now - report > std::chrono::milliseconds(600)) {
            float elapsed = std::chrono::duration<float>(now - report).count();
            auto mode =
                (state.flags & 1u) ? std::format(L"PT / {} spp", render.samplesPerPixel()) : std::wstring(L"Live RT");
            window.setTitle(std::format(L"Undertow  |  {}  |  {:.0f} FPS  |  {}", mode, displayFrames / elapsed,
                                        widen(context.deviceName())));
            displayFrames = 0;
            report = now;
        }
    }
}
} // namespace
int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    bool cli = wcsstr(GetCommandLineW(), L"--capture") != nullptr;
    FILE *stream = nullptr;
    bool console = AttachConsole(ATTACH_PARENT_PROCESS) != FALSE;
    for (auto channel : {std::pair{STD_OUTPUT_HANDLE, stdout}, std::pair{STD_ERROR_HANDLE, stderr}}) {
        HANDLE h = GetStdHandle(channel.first);
        if (h && h != INVALID_HANDLE_VALUE && GetFileType(h) != FILE_TYPE_UNKNOWN) {
            if (GetFileType(h) == FILE_TYPE_CHAR && console)
                freopen_s(&stream, "CONOUT$", "w", channel.second);
        } else
            freopen_s(&stream, console ? "CONOUT$" : "NUL", "w", channel.second);
    }
    try {
        run(options());
    } catch (const std::exception &e) {
        if (cli) {
            OutputDebugStringA(e.what());
            std::fprintf(stderr, "%s\n", e.what());
        } else
            MessageBoxW(nullptr, widen(e.what()).c_str(), L"Undertow", MB_OK | MB_ICONERROR);
        return 1;
    }
    return 0;
}
