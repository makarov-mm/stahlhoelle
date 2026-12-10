// Entry point: the game loop, the command line and the capture mode used for screenshots.
#include "../tests/CampaignCheck.h"
#include "Checkpoint.h"
#include "GpuHealth.h"
#include "Player.h"
#include "Settings.h"
#ifdef __APPLE__
#include "mac/MetalRenderer.h"
#include "mac/Window.h"
#else
#include "Renderer.h"
#include "VulkanContext.h"
#include "Window.h"
#include <shellapi.h>
#endif
#include "Sound.h"
#include "Station.h"

#include <algorithm>
#include <array>
#include <cerrno>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cwchar>
#include <exception>
#include <format>
#include <limits>
#include <memory>
#include <numbers>
#include <optional>
#include <print>
#include <random>

#include <span>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include <vector>

namespace {
constexpr float tau = 2 * std::numbers::pi_v<float>;
constexpr float kPhysicsStep = 1.f / 120; // seconds
constexpr float kTurbineSpeed = 2.25f;    // radians per second
constexpr float kEarshot = 10;            // metres at which a noise is half as loud
constexpr float kPainEvery = .45f;        // seconds between two cries of the player
constexpr float kArcHum = .55f;           // seconds that the hum of the thunderbolt lasts
// The sound of the doors of every level (Cue::Gate), and of its locks and keys (Cue::Locked, Cue::Key).
constexpr std::array<int, kLevels> kDoorKinds{0, 1, 2, 0, 3, 2, 0, 1, 2}, kLockKinds{0, 1, 1, 0, 0, 1, 1, 1, 1};

// Where a door is heard from.
constexpr Vec3 doorway(const Door &door) { return {door.x, floorY + 1.5f, door.z}; }
constexpr char kUsage[] =
    "Use --capture FILE.bmp [--level 1..9] [--seed N] [--pt] [--compute] [--frames N] [--clean] or --check-campaign or "
    "--check-deathmatch";
// Hardware frames that must be presented before a GPU and driver count as working with hardware ray tracing.
constexpr unsigned kProbeFrames = 240;

struct Options {
    std::filesystem::path capture; // render `frames` frames, save the last one here and quit
    std::optional<unsigned> seed;
    bool checkCampaign{}, checkDeathmatch{};
    int captureLevel = 0;
    int frames = 48;
    bool pt = false, clean = false; // start path traced; hide the HUD
    bool compute = false;           // use the software BVH compute tracer even where hardware ray tracing works
};

Options options(std::span<const wchar_t *const> args) {
    Options opts;
    for (std::size_t i = 1; i < args.size(); i++) {
        const std::wstring_view arg = args[i];
        const bool hasValue = i + 1 < args.size();
        if (arg == L"--capture" && hasValue) {
            opts.capture = args[++i];
            if (opts.capture.empty())
                throw std::runtime_error(kUsage);
        } else if (arg == L"--level" && hasValue) {
            wchar_t *end = nullptr;
            const long n = std::wcstol(args[++i], &end, 10);
            if (*end || n < 1 || n > kLevels)
                throw std::runtime_error(kUsage);
            opts.captureLevel = static_cast<int>(n - 1);
        } else if (arg == L"--seed" && hasValue) {
            wchar_t *end = nullptr;
            const auto digits = args[++i];
            errno = 0;
            const unsigned long value = std::wcstoul(digits, &end, 10);
            if (value > std::numeric_limits<unsigned>::max() || end == digits || *digits == L'-' || *end || errno == ERANGE)
                throw std::runtime_error(kUsage);
            opts.seed = value;
        } else if (arg == L"--frames" && hasValue) {
            const wchar_t *text = args[++i];
            wchar_t *end = nullptr;
            errno = 0;
            const long frames = std::wcstol(text, &end, 10);
            if (end == text || *end != L'\0' || errno == ERANGE)
                throw std::runtime_error(kUsage);
            opts.frames = static_cast<int>(std::clamp(frames, 1L, 8192L));
        } else if (arg == L"--check-campaign")
            opts.checkCampaign = true;
        else if (arg == L"--check-deathmatch")
            opts.checkDeathmatch = true;
        else if (arg == L"--pt")
            opts.pt = true;
        else if (arg == L"--compute")
            opts.compute = true;
        else if (arg == L"--clean")
            opts.clean = true;
        else
            throw std::runtime_error(kUsage);
    }
    if (opts.captureLevel && opts.capture.empty() && !opts.checkDeathmatch)
        throw std::runtime_error(kUsage);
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
    const float t = (pool.center.y - view.eye.y) / view.forward.y;
    const Vec3 hit = view.eye + view.forward * t;
    if (t <= 0 || std::abs(hit.x - pool.center.x) >= pool.w || std::abs(hit.z - pool.center.z) >= pool.d)
        return false;
    for (const std::size_t n : scene.solids[static_cast<std::size_t>(pool.room)])
        if (hitBefore(view.eye, view.forward, scene.collision[n], t - .015f))
            return false;
    scene.disturb(hit, .38f);
    return true;
}

struct LensStop {
    std::string_view label;
    float radius; // thin-lens aperture radius in metres
};
constexpr std::array<LensStop, 6> kPhotoApertures{{
    {"OFF", 0.f},
    {"F/8", .006f},
    {"F/4", .014f},
    {"F/2.8", .024f},
    {"F/1.8", .040f},
    {"F/1.2", .065f},
}};

CameraView makePhotoView(Vec3 eye, float yaw, float pitch, float aspect, int fovDegrees) {
    const float clampedFov = static_cast<float>(std::clamp(fovDegrees, 30, 120));
    const float halfHoriz = clampedFov * (std::numbers::pi_v<float> / 360.f);
    const float tanHalfVert = std::tan(halfHoriz) / (16.f / 9.f);
    const Vec3 f{std::sin(yaw) * std::cos(pitch), std::sin(pitch), -std::cos(yaw) * std::cos(pitch)};
    const Vec3 r = normalize(cross(f, {0, 1, 0}));
    return {.eye = eye, .forward = f, .right = r * (tanHalfVert * aspect), .up = cross(r, f) * tanHalfVert};
}

bool canOccupyPhotoEye(const Scene &scene, const Station &station, Vec3 cand) {
    const int room = sectorAt(cand);
    if (room < 0 || room >= std::ssize(sectors))
        return false;
    const bool allowed =
        station.match ? scene.arenaRooms[static_cast<std::size_t>(room)] : station.visited[static_cast<std::size_t>(room)];
    if (!allowed)
        return false;
    const Sector &sec = sectors[static_cast<std::size_t>(room)];
    if (!sec.contains(cand.x, cand.z, -.14f) || cand.y > sec.roof - .18f || cand.y < floorY - 3.5f)
        return false;
    constexpr float r = .20f;
    for (const std::size_t id : scene.solids[static_cast<std::size_t>(room)]) {
        const Box &b = scene.collision[id];
        if (cand.x + r > b.lo.x && cand.x - r < b.hi.x && cand.y + r > b.lo.y && cand.y - r < b.hi.y &&
            cand.z + r > b.lo.z && cand.z - r < b.hi.z)
            return false;
    }
    return true;
}

Vec3 movePhotoEye(const Scene &scene, const Station &station, Vec3 eye, Vec3 delta) {
    const float dist = length(delta);
    if (dist < 1e-6f)
        return eye;
    const int steps = std::max(1, static_cast<int>(std::ceil(dist / .10f)));
    const Vec3 step = delta * (1.f / static_cast<float>(steps));
    for (int s = 0; s < steps; ++s) {
        if (step.x != 0.f && canOccupyPhotoEye(scene, station, {eye.x + step.x, eye.y, eye.z}))
            eye.x += step.x;
        if (step.y != 0.f && canOccupyPhotoEye(scene, station, {eye.x, eye.y + step.y, eye.z}))
            eye.y += step.y;
        if (step.z != 0.f && canOccupyPhotoEye(scene, station, {eye.x, eye.y, eye.z + step.z}))
            eye.z += step.z;
    }
    return eye;
}

float photoFocusRay(const Scene &scene, const Station &station, Vec3 playerFeet, Vec3 eye, Vec3 dir) {
    float best = scene.castRay(eye, dir, 60.f);
    Vec3 dummyNormal{};
    for (std::size_t i = 0; i < scene.props.size(); ++i)
        (void)scene.strikeProp(i, eye, dir, best, dummyNormal);
    if (!station.dead) {
        const Vec3 playerMid = playerFeet + Vec3{0, 1.05f, 0};
        if (std::hypot(eye.x - playerFeet.x, eye.z - playerFeet.z) >= .55f || std::abs(eye.y - playerMid.y) >= .95f) {
            const Box body{playerFeet - Vec3{.28f, 0, .28f}, playerFeet + Vec3{.28f, 1.72f, .28f}};
            best = body.enteredBy(eye, dir, best);
        }
    }
    if (station.match) {
        for (int id = 1; id < Deathmatch::participants; ++id) {
            if (!station.match->alive(id))
                continue;
            const Vec3 feet = station.match->position(id);
            const Box bot{feet - Vec3{.32f, 0, .32f}, feet + Vec3{.32f, 1.72f, .32f}};
            best = bot.enteredBy(eye, dir, best);
        }
    }
    return std::clamp(best, .45f, 60.f);
}

std::filesystem::path nextPhotoScreenshotPath(const std::filesystem::path &saveDir, int &outNumber) {
    namespace fs = std::filesystem;
    std::error_code ec;
#ifdef __APPLE__
    fs::path dir = saveDir / "screenshots";
    if (const char *home = std::getenv("HOME"); home && *home)
        dir = fs::path(home) / "Pictures/Verhaengnis";
#else
    fs::path dir = resourceDirectory() / "screenshots";
#endif
    fs::create_directories(dir, ec);
    if (ec && !saveDir.empty()) {
        ec.clear();
        dir = saveDir / "screenshots";
        fs::create_directories(dir, ec);
    }
    for (int n = 1; n <= 9999; ++n) {
        const fs::path candidate = dir / std::format("shot-{:04}.bmp", n);
        if (!fs::exists(candidate, ec)) {
            outNumber = n;
            return candidate;
        }
    }
    outNumber = 9999;
    return dir / "shot-9999.bmp";
}

void run(const Options &opt) {
    if (opt.checkDeathmatch) {
        checkDeathmatch(resourceDirectory() / "assets", opt.seed.value_or(173), opt.captureLevel);
        return;
    }
    if (opt.checkCampaign) {
        checkCampaign(resourceDirectory() / "assets", opt.seed.value_or(173));
        return;
    }
    using Clock = std::chrono::steady_clock;
    const bool capture = !opt.capture.empty();
    const std::filesystem::path saveDir = capture ? std::filesystem::path{} : Checkpoint::userDirectory();
    Settings settings;
    if (!capture)
        settings.load(saveDir);
    if (capture && opt.pt)
        settings.pathTraced = true;
    Window window{L"Verhängnis", 1920, 1080, capture, settings.fullscreen};
    // Remembers per GPU and driver whether hardware ray tracing worked; a crash in a previous launch shows up here.
    GpuHealth health(saveDir);
    const bool crashedLastTime = health.recoverFromCrash();
    std::string notice; // what the menu has to say, for a few seconds
    float noticeLife = 0;
    const auto announce = [&](std::string text) {
        notice = std::move(text);
        noticeLife = 6;
    };
    if (crashedLastTime)
        announce("HARDWARE RT CRASHED - COMPUTE TRACER ACTIVE");
    // Loading takes a while; the window shows how far it has got.
#ifdef __APPLE__
    using Context = MetalContext;
    using Renderer = MetalRenderer;
#else
    using Context = VulkanContext;
#endif
    std::optional<Context> context;
    Scene scene;
    std::optional<Renderer> render; // after `context`: it is destroyed first
    // Opens the GPU, with hardware ray tracing if it is allowed, supported and not known to fail on this driver.
    const auto openContext = [&](bool allowHardwareRt) {
        render.reset();
        context.reset();
#ifdef __APPLE__
        window.showProgress(0, L"STARTING METAL");
        context.emplace(window, allowHardwareRt);
#else
        window.showProgress(0, L"STARTING VULKAN");
        context.emplace(window.instance(), window.handle(), allowHardwareRt);
#endif
        if (context->hasHardwareRayTracing() && health.hardwareBlocked(context->deviceKey())) {
            std::println("Hardware ray tracing failed before with this GPU and driver; using the compute tracer.");
            context.reset();
#ifdef __APPLE__
            context.emplace(window, false);
#else
            context.emplace(window.instance(), window.handle(), false);
#endif
        }
        // An unverified hardware path is probed: if the game dies before it is confirmed, the next launch knows.
        if (context->hasHardwareRayTracing() && health.verdict(context->deviceKey()) != GpuHealth::Verdict::Good)
            health.beginProbe(context->deviceKey());
    };
    unsigned probeFrames = 0;
    // Drops hardware ray tracing for good on this driver and reopens the GPU with the compute tracer.
    const auto switchToCompute = [&](std::string_view why) {
        std::println(stderr, "Hardware ray tracing failed ({}); switching to the compute BVH tracer.", why);
        if (context)
            health.markFailed(context->deviceKey());
        openContext(false);
        probeFrames = 0;
        announce("HARDWARE RT FAILED - COMPUTE TRACER ACTIVE");
    };
    const auto makeRenderer = [&] {
        render.emplace(*context, scene, resourceDirectory() / "shaders",
                       [&](float done) { window.showProgress(.65f + .35f * done, L"PREPARING THE RENDERER"); });
        render->setVsync(settings.vsync);
        // The device opened with ray tracing, but its pipeline or structures could not be built.
        if (render->consumeFallbackNotice()) {
            health.markFailed(context->deviceKey());
            announce("HARDWARE RT UNAVAILABLE - COMPUTE TRACER ACTIVE");
        }
    };
    openContext(!opt.compute);
    // Whether the GPU has room for the subdivided character meshes, and whether the levels in memory have them.
    const auto ampleVideoMemory = [&] {
#ifdef __APPLE__
        return SDL_GetSystemRAM() >= 16 * 1024; // MiB of unified memory
#else
        return context->ampleVideoMemory();
#endif
    };
    bool smoothCharactersLoaded = true;
    const auto renderCaps = [&] {
        return RenderCaps{render->hardwareRtAvailable(), ampleVideoMemory(), smoothCharactersLoaded};
    };
    auto buildWorld = [&](unsigned seed, Difficulty skill, std::span<const unsigned> rolls = {},
                          LayoutVersion format = LayoutVersion::CastHouse, int arenaLevel = -1) {
        render.reset();
        scene = Scene{};
        generateCampaign(seed, skill, rolls, format);
        smoothCharactersLoaded = settings.usesSmoothCharacters({.ampleVideoMemory = ampleVideoMemory()});
        scene = buildBase(resourceDirectory() / "assets",
                          [&](float done) { window.showProgress(.05f + .6f * done, L"BUILDING THE LEVELS"); }, arenaLevel,
                          smoothCharactersLoaded);
        try {
            makeRenderer();
        } catch (const std::exception &e) {
            if (!context->hasHardwareRayTracing())
                throw;
            switchToCompute(e.what());
            makeRenderer();
        }
        window.endProgress();
    };
    buildWorld(opt.seed.value_or(capture ? 173u : std::random_device{}()), Difficulty::Normal);
    bool freshPreview = true;
    Sound sound(!capture, resourceDirectory() / "assets");
    sound.setVolumes(settings.sfxGain(), settings.musicGain());
    Player player;
    Station station;
    if (capture && opt.captureLevel) {
        const auto &start = kArrivals[opt.captureLevel];
        player.arrive(start.feet, start.yaw);
    }
    std::array<int, doorCapacity> doorDirection{};
    Vec3 lastEye{};
    FrameState state{};
    state.flags = (settings.pathTraced ? kPathTraced : 0u) | (opt.clean ? kHudHidden : 0u);
    state.brightness = static_cast<std::uint32_t>(settings.brightness);
    state.crosshair = static_cast<std::uint32_t>(settings.crosshair);
    state.aaMode = static_cast<std::uint32_t>(settings.effectiveAa());
    state.renderScale = static_cast<std::uint32_t>(settings.renderScale);
    auto last = Clock::now(), report = last;
    unsigned count = 0, displayFrames = 0;
    float stepClock = 0, waveClock = 0, stepSplash = 0, pace = 0;
    bool jumping = false, wasDead = false, wasComplete = false;
    int framesPerSecond = 0;
    float sinceArc = 10, sincePain = 10; // seconds
    float hurt = 0;
    std::optional<Vec3> hurtSource;
    gpu::vec4 pendingSplash{};

    // ---- Save slot ---------------------------------------------------------------------
    // Capture runs neither load nor save. The game saves on entering a sector, every 15 seconds and on exit.
    std::optional<Checkpoint> checkpoint;
    bool saveWarning = false; // a failed write is reported once, not every 15 seconds
    bool settingsSaveFailed = false;
    if (!capture)
        checkpoint.emplace(saveDir, buildWorld);

    // ---- The menu: the game starts in it, and Esc comes back to it ----
    enum class Mode { Menu, Skill, ArenaLevel, Settings, About, Playing, Photo, Ending, Results };
    Mode mode = capture ? Mode::Playing : Mode::Menu;
    bool begun = capture; // a game is under way that the menu can go back to
    int chosen = 0;
    Vec3 photoEye{};
    float photoYaw{}, photoPitch{}, photoFocus = 5.f, photoNoticeLife = 0.f;
    int photoFov = 90, photoApertureIdx = 2;
    bool photoPt = true, photoHudHidden = false;
    std::uint32_t lastPhotoMask = 0;
    std::string photoNotice;
    const auto reportSave = [&](bool ok) {
        if (!ok && !saveWarning)
            window.warnSave("Could not write the game save. Check available disk space and folder access.");
        saveWarning = !ok;
    };
    const auto saveGame = [&] {
        if (scene.arenaLevel >= 0 || !checkpoint || !checkpoint->writable() || !begun || station.complete || station.dead)
            return;
        if (!checkpoint->requestSave(player, station))
            reportSave(false);
    };
    int savedRoom = sectorAt(player.position());
    auto nextSave = Clock::now() + std::chrono::seconds(15);
    while (window.processMessages()) {
        if (checkpoint)
            if (const auto result = checkpoint->pollSave())
                reportSave(*result);
        const auto now = Clock::now();
        const float dt = capture ? 1.f / 60 : std::clamp(std::chrono::duration<float>(now - last).count(), 0.f, .10f);
        last = now;
        const PixelSize size{window.width(), window.height()};
        if (!capture && (!size.width || !size.height || window.minimized())) {
            window.waitForMessages();
            last = Clock::now();
            continue;
        }
        const float aspect = float(size.width) / float(std::max(1u, size.height));

        // ---- Input ---------------------------------------------------------------
        const Mode previousMode = mode;
        const Input input = window.takeInput();
        bool settingsDirty = false;
        if (!capture && window.fullscreen() != settings.fullscreen) {
            settings.fullscreen = window.fullscreen();
            settingsDirty = true;
        }
        if (input.audio)
            sound.toggle();
        if (input.path) {
            if (mode == Mode::Photo) {
                photoPt = !photoPt;
                render->resetAccumulation();
                render->resetHistory();
            } else {
                settings.pathTraced = !settings.pathTraced;
                state.flags = (state.flags & ~kPathTraced) | (settings.pathTraced ? kPathTraced : 0u);
                render->resetAccumulation();
                render->resetHistory();
                settingsDirty = true;
            }
        }
        if (mode == Mode::Photo)
            state.flags = (state.flags & ~kPathTraced) | (photoPt ? kPathTraced : 0u);
        const bool pathTraced = (state.flags & kPathTraced) != 0;
        // Let the first capture frame populate actors and items before accumulating a still; Photo Mode freezes time.
        scene.freezeFx = mode == Mode::Photo || (capture && pathTraced && count > 0);
        if (input.help && mode != Mode::Photo) {
            state.flags ^= kHelpShown;
            state.flags &= ~kHudHidden;
        }
        if (input.hud) {
            if (mode == Mode::Photo)
                photoHudHidden = !photoHudHidden;
            else
                state.flags ^= kHudHidden;
        }
        if (input.rate) {
            settings.showFps = !settings.showFps;
            settingsDirty = true;
        }
        const auto applySettings = [&](const Settings &previous) {
            if (!capture && settings.fullscreen != window.fullscreen())
                window.setFullscreen(settings.fullscreen);
            render->setVsync(settings.vsync);
            sound.setVolumes(settings.sfxGain(), settings.musicGain());
            if ((settings.soundVolume != previous.soundVolume || settings.musicVolume != previous.musicVolume) &&
                sound.isMuted())
                sound.setMuted(false);
            state.flags = (state.flags & ~kPathTraced) | (settings.pathTraced ? kPathTraced : 0u);
            if (settings.fov != previous.fov || settings.pathTraced != previous.pathTraced ||
                settings.computeBvh != previous.computeBvh || settings.antiAliasing != previous.antiAliasing ||
                settings.renderScale != previous.renderScale) {
                render->resetAccumulation();
                render->resetHistory();
            }
            settingsDirty = true;
        };
        const auto resetFrameState = [&] {
            pendingSplash = {};
            waveClock = stepClock = stepSplash = pace = 0;
            doorDirection.fill(0);
            jumping = false;
            wasDead = wasComplete = false;
            hurt = 0;
            hurtSource.reset();
            sincePain = 10;
            sinceArc = 10;
            render->resetAccumulation();
            render->resetHistory();
        };
        // Starts again at the intake with a fresh garrison.
        const auto restart = [&] {
            player = Player{};
            station = Station{};
            scene.ripples = {};
            scene.rippleHead = 0;
            scene.flashes.clear();
            scene.activeTerminal = {};
            for (unsigned slot = 0; slot < scene.placements.size(); slot++)
                scene.place(slot, {});
            resetFrameState();
        };
        const auto startMatch = [&](int level, unsigned seed) {
            buildWorld(seed, Difficulty::Normal, {}, LayoutVersion::CastHouse, level);
            freshPreview = false;
            restart();
            station.match.emplace(scene, level, seed);
            station.tick(scene, kArrivals[level].feet, 0);
            player.arrive(*station.match->playerSpawn, kArrivals[level].yaw);
            station.match->playerSpawn.reset();
            mode = Mode::Playing;
            begun = true;
            chosen = 0;
        };
        if (input.reset && !capture && mode == Mode::Playing && window.confirmRestart()) {
            mode = station.match ? Mode::ArenaLevel : Mode::Skill;
            chosen = station.match ? scene.arenaLevel : 1;
        }

        // ---- Menu & Photo Mode transitions ------------------------------------------
        const bool canPhoto = begun && !station.dead && !station.complete && !capture;
        const auto mainMenuLines = [&] {
            auto items = station.match
                             ? std::vector<std::string>{"SETTINGS", "END MATCH", "QUIT"}
                             : std::vector<std::string>{"NEW GAME", "DEATHMATCH", "LOAD GAME", "SETTINGS", "ABOUT", "QUIT"};
            if (canPhoto)
                items.insert(items.begin(), "PHOTO MODE");
            if (begun)
                items.insert(items.begin(), "RESUME");
            return items;
        };
        std::vector<std::string> lines;
        const auto selectMenuItem = [&](std::string_view label) {
            lines = mainMenuLines();
            const auto it = std::ranges::find(lines, label);
            chosen = it != lines.end() ? static_cast<int>(it - lines.begin()) : 0;
        };
        const auto enterPhotoMode = [&] {
            const CameraView cur = player.view(aspect, stepClock / kPhysicsStep, settings.tanHalfVerticalFov());
            photoEye = cur.eye;
            photoYaw = player.yaw();
            photoPitch = player.pitch();
            photoFov = settings.fov;
            photoPt = true;
            photoHudHidden = false;
            photoNotice.clear();
            photoNoticeLife = 0.f;
            photoFocus = photoFocusRay(scene, station, player.position(), photoEye, normalize(cur.forward));
            mode = Mode::Photo;
            state.flags = (state.flags & ~(kHelpShown | kMapOverview | kHudHidden)) | kPathTraced;
            scene.freezeFx = true;
            window.captureMouseIfFocused();
            render->resetAccumulation();
            render->resetHistory();
        };
        const auto leavePhotoMode = [&](Mode target) {
            mode = target;
            photoHudHidden = false;
            lastPhotoMask = 0;
            state.flags = (state.flags & ~(kPathTraced | kPhotoHud | kPhotoBodyShown | kPhotoHideSelf | kHudHidden)) |
                          (settings.pathTraced ? kPathTraced : 0u) | (opt.clean ? kHudHidden : 0u);
            scene.freezeFx = false;
            render->resetAccumulation();
            render->resetHistory();
        };
        bool takePhotoSnapshot = false;
        noticeLife = std::max(0.f, noticeLife - dt);
        photoNoticeLife = std::max(0.f, photoNoticeLife - dt);
        if (mode == Mode::Menu) {
            lines = mainMenuLines();
            const int choices = static_cast<int>(lines.size());
            chosen = (chosen + input.step + choices) % choices;
            if (input.step)
                sound.play(Cue::MenuMove);
            const std::string_view choice = lines[static_cast<std::size_t>(chosen)];
            if (input.back && begun)
                mode = Mode::Playing;
            else if (input.photo && canPhoto) {
                sound.play(Cue::MenuChoose);
                enterPhotoMode();
            } else if (input.accept) {
                sound.play(Cue::MenuChoose);
                if (choice == "RESUME")
                    mode = Mode::Playing;
                else if (choice == "PHOTO MODE") {
                    enterPhotoMode();
                } else if (choice == "NEW GAME") {
                    mode = Mode::Skill;
                } else if (choice == "DEATHMATCH") {
                    mode = Mode::ArenaLevel;
                } else if (choice == "END MATCH") {
                    mode = Mode::Results;
                } else if (choice == "LOAD GAME") {
                    if (scene.arenaLevel >= 0) buildWorld(std::random_device{}(), Difficulty::Normal);
                    const auto resumed = checkpoint->load(player, station, scene);
                    if (resumed == Checkpoint::Resume::loaded || resumed == Checkpoint::Resume::backup) {
                        resetFrameState();
                        freshPreview = false;
                        savedRoom = sectorAt(player.position());
                        nextSave = Clock::now() + std::chrono::seconds(15);
                        begun = true;
                        mode = Mode::Playing;
                    } else {
                        notice = resumed == Checkpoint::Resume::damaged ? "THE SAVED GAME CANNOT BE READ"
                                                                        : "THERE IS NO SAVED GAME";
                        noticeLife = 3;
                    }
                } else if (choice == "SETTINGS") {
                    mode = Mode::Settings;
                } else if (choice == "ABOUT")
                    mode = Mode::About;
                else {
                    window.close();
                    break;
                }
                chosen = mode == Mode::Skill ? 1 : 0;
            }
        } else if (mode == Mode::Settings) {
            if (input.step) {
                chosen = (chosen + input.step + Settings::kRowCount) % Settings::kRowCount;
                sound.play(Cue::MenuMove);
            }
            const auto returnToMenu = [&] {
                mode = Mode::Menu;
                selectMenuItem("SETTINGS");
            };
            if (input.back) {
                returnToMenu();
            } else if (input.accept && chosen == Settings::kBackRow) {
                sound.play(Cue::MenuChoose);
                returnToMenu();
            } else if (input.adjust != 0 || input.accept) {
                const Settings previous = settings;
                if (settings.change(chosen, input.adjust, input.accept, renderCaps())) {
                    applySettings(previous);
                    sound.play(chosen == Settings::kResetRow || input.accept ? Cue::MenuChoose : Cue::MenuMove);
                }
            }
            if (mode == Mode::Settings)
                lines = settings.menuLines(chosen, renderCaps());
        } else if (mode == Mode::ArenaLevel) {
            constexpr std::array<std::string_view, kLevels> arenas{"THE BASE", "THE FOUNDRY", "THE TEMPLE",
                "THE GLACIER", "THE ORBITAL", "THE INFERNO", "THE RESERVOIR", "THE ARCHIVE", "THE CITADEL"};
            for (int i = 0; i < kLevels; ++i)
                lines.push_back(std::format("{}  {}", i + 1, arenas[i]));
            chosen = (chosen + input.step + kLevels) % kLevels;
            if (input.step)
                sound.play(Cue::MenuMove);
            if (input.back) {
                mode = Mode::Menu;
                selectMenuItem("DEATHMATCH");
            } else if (input.accept) {
                sound.play(Cue::MenuChoose);
                saveGame();
                startMatch(chosen, std::random_device{}());
            }
        } else if (mode == Mode::Results) {
            const int moveChoice = input.adjust ? input.adjust : input.step;
            chosen = (chosen + moveChoice + 3) % 3;
            if (moveChoice) sound.play(Cue::MenuMove);
            if (input.back || (input.accept && chosen == 2)) {
                restart();
                mode = Mode::Menu;
                begun = false;
                lines = mainMenuLines();
                chosen = 0;
            } else if (input.accept) {
                unsigned seed = campaignSeed;
                if (chosen == 1) {
                    seed = std::random_device{}();
                    if (seed == campaignSeed) ++seed;
                }
                startMatch(scene.arenaLevel, seed);
            }
        } else if (mode == Mode::Skill) {
            lines = {"EASY", "NORMAL", "HARD", "HELL"};
            chosen = (chosen + input.step + 4) % 4;
            if (input.step)
                sound.play(Cue::MenuMove);
            if (input.back) {
                mode = Mode::Menu;
                selectMenuItem("NEW GAME");
            } else if (input.accept) {
                sound.play(Cue::MenuChoose);
                const auto selected = static_cast<Difficulty>(chosen);
                if (!freshPreview)
                    buildWorld(std::random_device{}(), selected);
                else
                    setDifficulty(selected);
                freshPreview = false;
                restart();
                checkpoint->confirmNewGame();
                begun = true;
                mode = Mode::Playing;
                chosen = 0;
                station.tick(scene, player.position(), 0);
                saveGame();
            }
        } else if (mode == Mode::About) {
            lines = {"ABOUT VERHÄNGNIS",
                     "A FIRST-PERSON SHOOTER IN C++",
                     "WITH HARDWARE RAY TRACING",
                     "",
                     "MODELS: LIBREQUAKE, BSD LICENCE",
                     "",
                     "2026 MYKHAILO MAKAROV"};
            if (input.back || input.accept) {
                mode = Mode::Menu;
                selectMenuItem("ABOUT");
            }
        } else if (mode == Mode::Photo) {
            if (input.photo) {
                sound.play(Cue::MenuChoose);
                leavePhotoMode(Mode::Playing);
            } else if (input.back) {
                leavePhotoMode(Mode::Menu);
                selectMenuItem("PHOTO MODE");
            } else {
                const float lookStep = .00205f * settings.mouseScale();
                photoYaw = std::remainder(photoYaw + input.dx * lookStep, tau);
                photoPitch = std::clamp(photoPitch + (settings.invertY ? input.dy : -input.dy) * lookStep, -1.48f, 1.48f);
                if (input.adjust != 0) {
                    const int nextIdx =
                        std::clamp(photoApertureIdx + input.adjust, 0, static_cast<int>(kPhotoApertures.size()) - 1);
                    if (nextIdx != photoApertureIdx) {
                        photoApertureIdx = nextIdx;
                        sound.play(Cue::MenuMove);
                        render->resetAccumulation();
                    }
                }
                if (const int focusSteps = input.wheel - input.step; focusSteps != 0) {
                    const float nextFocus =
                        std::clamp(photoFocus * std::pow(1.10f, static_cast<float>(focusSteps)), .45f, 60.f);
                    if (std::abs(nextFocus - photoFocus) > 1e-4f) {
                        photoFocus = nextFocus;
                        render->resetAccumulation();
                    }
                }
                if (input.zoom != 0) {
                    const int nextFov = std::clamp(photoFov + input.zoom * 5, 30, 120);
                    if (nextFov != photoFov) {
                        photoFov = nextFov;
                        render->resetAccumulation();
                    }
                }
                const CameraView aimView = makePhotoView(photoEye, photoYaw, photoPitch, aspect, photoFov);
                if (input.focusPick || input.fire) {
                    photoFocus = photoFocusRay(scene, station, player.position(), photoEye, normalize(aimView.forward));
                    photoNotice = std::format("FOCUS {:.1f} M", photoFocus);
                    photoNoticeLife = 1.6f;
                    sound.play(Cue::MenuMove);
                    render->resetAccumulation();
                }
                if (input.snapshot || input.accept)
                    takePhotoSnapshot = true;
            }
        } else if (mode == Mode::Ending) {
            // The game is over: what it came to, until Enter goes back to the menu.
            const int seconds = static_cast<int>(station.elapsed);
            const auto row = [](std::string_view what, const std::string &value) {
                return std::format("{:<16}{:>12}", what, value);
            };
            lines = {"THE GAME IS COMPLETE",
                     "",
                     row("TIME", std::format("{}:{:02}:{:02}", seconds / 3600, seconds / 60 % 60, seconds % 60)),
                     row("ENEMIES KILLED", std::format("{} OF {}", station.fallen(), spawns.size())),
                     row("ITEMS FOUND", std::format("{} OF {}", station.score.items, collectibleCount())),
                     row("SHOTS FIRED", std::format("{}", station.score.shots)),
                     row("WOUNDS TAKEN", std::format("{}", static_cast<int>(station.score.wounds))),
                     row("HEALTH LEFT", std::format("{}", static_cast<int>(std::ceil(station.loadout.health))))};
            if (input.back || input.accept) {
                restart();
                begun = false;
                mode = Mode::Menu;
                lines = mainMenuLines();
                chosen = 0;
            }
        } else if (station.dead && !station.match) {
            // The player has been killed: once the picture has gone dark, Enter goes back to the menu.
            if (station.fade >= 1 && (input.accept || input.back)) {
                restart();
                begun = false;
                mode = Mode::Menu;
                lines = mainMenuLines();
                chosen = 0;
            }
        } else if (station.complete) {
            // A level is over. Once the picture has gone dark, Enter leads on to the next level, and from
            // the last one to the page that sums the game up.
            if (station.fade >= 1 && (input.accept || input.back)) {
                if (station.level() + 1 < kLevels) {
                    const Arrival &next = kArrivals[static_cast<std::size_t>(station.level() + 1)];
                    station.advance();
                    player.arrive(next.feet, next.yaw);
                    saveGame();
                } else
                    mode = Mode::Ending;
            }
        } else if (input.photo && canPhoto) {
            sound.play(Cue::MenuChoose);
            enterPhotoMode();
        } else if (input.back && !capture) {
            mode = Mode::Menu;
            lines = mainMenuLines();
            chosen = 0;
        }
        if (settingsDirty && !capture) {
            const bool failed = !settings.save(saveDir);
            if (failed && !settingsSaveFailed)
                window.warnSave("Could not save your settings. Check available disk space and folder access.");
            settingsSaveFailed = failed;
        }
        const bool playing = mode == Mode::Playing;
        const bool photoMode = mode == Mode::Photo;
        if ((playing || photoMode) && previousMode != mode && !capture)
            window.captureMouseIfFocused();
        // Behind the first menu the camera turns slowly at the start of the level.
        if (playing && !station.dead)
            player.look(input.dx, input.dy, settings.mouseScale(), settings.invertY);
        else if (!begun)
            player.look(25 * dt, 0);
        const auto held = [&](HeldKey key) { return !capture && window.held(key); };
        if (playing && held(HeldKey::Map))
            state.flags |= kMapOverview;
        else
            state.flags &= ~kMapOverview;
        Movement move{.strafe = float(held(HeldKey::Right)) - float(held(HeldKey::Left)),
                      .advance = float(held(HeldKey::Forward)) - float(held(HeldKey::Backward)),
                      .walk = held(HeldKey::Walk)};
        if (!playing || station.complete || station.dead)
            move = {};
        jumping = playing && (jumping || input.jump);

        // ---- Simulation at a fixed step ------------------------------------------
        const Vec3 old = player.position();
        const bool previouslyWet = player.wading();
        const unsigned beforeRipples = scene.rippleHead;
        const float beforePump = station.pumpSeconds;
        const auto beforeLifts = station.lift;
        // The game stands still behind the menu.
        for (stepClock += playing ? dt : 0; stepClock >= kPhysicsStep; stepClock -= kPhysicsStep) {
            move.jump = std::exchange(jumping, false);
            station.tick(scene, player.position(), kPhysicsStep);
            if (station.match && station.match->playerSpawn) {
                player.arrive(*station.match->playerSpawn, kArrivals[scene.arenaLevel].yaw);
                station.match->playerSpawn.reset();
            }
            if (station.match && station.match->finished()) {
                mode = Mode::Results;
                chosen = 0;
                stepClock = 0;
                break;
            }
            if (!station.dead) player.move(scene, move, kPhysicsStep);
        }
        const Vec3 p = player.position();
        const float moved = length(p - old);
        // The camera is blended between the last two physics steps.
        const CameraView playerView = player.view(aspect, stepClock / kPhysicsStep, settings.tanHalfVerticalFov());
        if (photoMode) {
            const CameraView basis = makePhotoView(photoEye, photoYaw, photoPitch, aspect, photoFov);
            const float flyAdvance = float(held(HeldKey::Forward)) - float(held(HeldKey::Backward));
            const float flyStrafe = float(held(HeldKey::Right)) - float(held(HeldKey::Left));
            const float flyVertical = float(held(HeldKey::Ascend)) - float(held(HeldKey::Descend));
            Vec3 wish = normalize(basis.forward) * flyAdvance + normalize(basis.right) * flyStrafe +
                        Vec3{0.f, flyVertical, 0.f};
            if (length(wish) > 1.f)
                wish = normalize(wish);
            if (length(wish) > 1e-4f) {
                const float flySpeed = held(HeldKey::Walk) ? 2.0f : 6.8f;
                photoEye = movePhotoEye(scene, station, photoEye, wish * (flySpeed * dt));
            }
        }
        const CameraView v =
            photoMode ? makePhotoView(photoEye, photoYaw, photoPitch, aspect, photoFov) : playerView;

        const bool atPour = playing && station.atPourControl(scene, v);
        if (atPour && input.use && station.startPour(scene, v))
            sound.play(Cue::Gate);
        const bool atPump = playing && station.atPump(scene, v);
        if (atPump && input.use)
            station.usePump(scene, v);
        bool atTerminal = false;
        if (playing) {
            for (const Vec3 screen : scene.terminals) {
                const Vec3 delta = screen - v.eye;
                const float range = length(delta);
                if (range > 2.65f || dot(normalize(delta), normalize(v.forward)) < .83f ||
                    scene.castRay(v.eye, normalize(delta), range) < range - .08f)
                    continue;
                atTerminal = true;
                if (input.use) {
                    auto &page = scene.activeTerminal;
                    const bool same = Vec3{page.x, page.y, page.z} == screen;
                    page = {screen.x, screen.y, screen.z, same && page.w > 0 ? 0.f : 1.f};
                    render->resetAccumulation();
                    sound.play(Cue::MenuChoose);
                }
                break;
            }
        }
        // ---- Combat ---------------------------------------------------------------
        if (playing) {
            if (input.weapon && station.select(static_cast<Weapon>(input.weapon - 1)))
                sound.play(Cue::MenuMove);
            if (input.wheel != 0 && station.cycleWeapon(input.wheel))
                sound.play(Cue::MenuMove);
            if (input.quickSwap && station.quickSwitch())
                sound.play(Cue::MenuMove);
            station.sway(input.dx, input.dy, dt, player.grounded(), player.verticalSpeed());
        }
        // An automatic weapon fires for as long as the button is held.
        const bool trigger =
            playing && mode == Mode::Playing &&
            (input.fire || (gunOf(station.loadout.weapon).automatic && window.captured() && held(HeldKey::Fire)));
        const bool fired = trigger && station.fire(scene, playerView);
        sinceArc += dt;
        if (fired) {
            constexpr std::array reports{Cue::Swing, Cue::Shot, Cue::Boom,   Cue::Nail,
                                         Cue::Nail,  Cue::Lob,  Cue::Launch, Cue::Arc}; // by Weapon
            // The thunderbolt strikes up once and then hums on, instead of sounding for every discharge.
            if (const Cue cue = reports[static_cast<std::size_t>(station.loadout.weapon)]; cue != Cue::Arc)
                sound.play(cue);
            else if (sinceArc > kArcHum)
                sound.play(cue, 0, 1, std::exchange(sinceArc, 0.f) > 3 * kArcHum ? 0 : 1);
            player.punch(std::exchange(station.recoil, 0.f));
        }
        station.hold(scene, playerView, !photoMode);
        // What happens somewhere is heard from there: to the side it lies on, fainter with the distance and
        // through a wall, fainter still through a shut door, and not at all from another level.
        const int room = sectorAt(v.eye);
        const auto hear = [&](Cue cue, Vec3 at, int variant = 0) {
            const Vec3 to = at - v.eye;
            const float distance = length(to);
            const float gain = station.soundTransmission(scene,at,v.eye) / (1 + distance*distance/(kEarshot*kEarshot));
            if (gain > .015f)
                sound.play(cue, distance > .5f ? dot(to, normalize(v.right)) / distance : 0, gain, variant);
        };
        if (station.pumpSeconds > beforePump)
            hear(Cue::Gate, scene.pump.control, kDoorKinds[6]);
        if (beforePump > 0 && station.pumpSeconds <= 4 && std::ceil(beforePump) != std::ceil(station.pumpSeconds))
            hear(station.pumpSeconds > 0 ? Cue::MenuMove : Cue::Gate, scene.pump.control);
        constexpr std::array botCues{Cue::Swing, Cue::Shot, Cue::Boom, Cue::Nail, Cue::Nail, Cue::Lob, Cue::Launch, Cue::Arc};
        for (const auto &[weapon, at] : station.botReports)
            hear(botCues[static_cast<std::size_t>(weapon)], at);
        station.botReports.clear();
        const auto stepCue = [](StepSurface surface) {
            return surface == StepSurface::Metal   ? Cue::MetalStep
                   : surface == StepSurface::Water ? Cue::WadeStep
                                                   : Cue::Step;
        };
        for (const auto &[surface, at] : station.botSteps)
            hear(stepCue(surface), at + Vec3{0, .4f, 0});
        station.botSteps.clear();
        Combat combat = std::exchange(station.combat, {});
        // Of several noises of one kind in a frame only the nearest is played, except for attacks.
        std::ranges::sort(combat.heard, {}, [&](const Combat::Heard &heard) { return length(heard.at - v.eye); });
        std::array<bool, static_cast<std::size_t>(Noise::Count)> played{};
        for (const Combat::Heard &heard : combat.heard) {
            constexpr std::array cues{Cue::Attack, Cue::Pain,   Cue::Fall,    Cue::Sight,
                                      Cue::Blast,  Cue::Bounce, Cue::Ricochet}; // by Noise
            const auto noise = static_cast<std::size_t>(heard.noise);
            if (!std::exchange(played[noise], heard.noise != Noise::Attack))
                hear(cues[noise], heard.at, static_cast<int>(heard.kind));
        }
        const auto level = static_cast<std::size_t>(station.level());
        for (const Take take : std::exchange(station.taken, {})) {
            constexpr std::array cues{Cue::Health, Cue::Armour, Cue::Ammo,
                                      Cue::Weapon, Cue::Key,    Cue::Protect}; // by Take
            sound.play(cues[static_cast<std::size_t>(take)], 0, 1, kLockKinds[level]);
        }
        if (const int door = std::exchange(station.refused, -1); door >= 0)
            hear(Cue::Locked, doorway(doors[static_cast<std::size_t>(door)]), kLockKinds[level]);
        // A wound is cried out at, but not more often than a cry lasts.
        hurt = std::max(0.f, hurt - dt * 2.2f);
        sincePain += dt;
        if (combat.damage > 0) {
            hurt = 1;
            hurtSource = combat.damageFrom;
            if (sincePain > kPainEvery && !station.dead) {
                sound.play(combat.scalded ? Cue::Burn : Cue::Hurt);
                sincePain = 0;
            }
        }
        // Death and the rift are heard once, as they happen.
        if (std::exchange(wasDead, station.dead) != station.dead && station.dead)
            sound.play(Cue::Death);
        if (std::exchange(wasComplete, station.complete) != station.complete && playing)
            sound.play(Cue::Teleport);

        // ---- Frame state ---------------------------------------------------------
        std::uint32_t photoMask = 0;
        if (photoMode) {
            const Vec3 bodyMid = player.position() + Vec3{0, 1.05f, 0};
            const bool outsideBody =
                !station.dead && (std::hypot(photoEye.x - playerView.eye.x, photoEye.z - playerView.eye.z) >= .55f ||
                                  std::abs(photoEye.y - bodyMid.y) >= .95f);
            photoMask = outsideBody ? kPhotoBodyShown : kPhotoHideSelf;
            state.flags = (state.flags & ~(kPhotoBodyShown | kPhotoHideSelf | kPhotoHud | kHudHidden)) | photoMask |
                          kPhotoHud | (photoPt ? kPathTraced : 0u) | (photoHudHidden ? kHudHidden : 0u);
        } else {
            state.flags &= ~(kPhotoBodyShown | kPhotoHideSelf | kPhotoHud);
        }
        // Anything that changes the picture restarts the path tracer's accumulation.
        if (length(v.eye - lastEye) > .000001f || input.dx != 0 || input.dy != 0 || state.lift != station.lift ||
            room != state.room || state.revision != scene.revision || (!photoMode && hurt > 0) ||
            photoMask != lastPhotoMask)
            render->resetAccumulation();
        lastPhotoMask = photoMask;
        lastEye = v.eye;
        state.room = room;
        state.lift = station.lift;
        state.openDoors = station.openDoors();
        state.visited = station.visited;
        state.portalReady = station.portalReady();
        state.revision = scene.revision;
        state.lockedDoors = station.lockedDoors();
        const Loadout &kit = station.loadout;
        state.health = std::max(0, static_cast<int>(std::ceil(kit.health)));
        state.armour = static_cast<int>(std::ceil(kit.armour));
        state.ammunition = kit.ammunition();
        state.ammoName =
            kit.weapon == Weapon::Axe ? "MELEE" : supplies[static_cast<std::size_t>(gunOf(kit.weapon).ammo)].name;
        state.weaponName = gunOf(kit.weapon).name;
        for (std::size_t i = 0; i < guns.size(); ++i) {
            const auto weapon = static_cast<Weapon>(i);
            state.arsenal[i] = !kit.owned[i] ? 0 : weapon == kit.weapon ? 3 : kit.ready(weapon) ? 2 : 1;
            state.rounds[i] = kit.ammo[static_cast<std::size_t>(guns[i].ammo)];
        }
        state.dead = station.dead;
        state.matchStatus = station.match ? station.match->status() : "";
        state.message = photoMode ? (photoNoticeLife > 0 ? photoNotice : "")
                                  : (station.complete || station.dead ? "" : station.message);
        if (!photoMode && state.message.empty() && station.protection > 0 && !station.complete && !station.dead)
            state.message = std::format("INVULNERABILITY  {} S", int(std::ceil(station.protection)));
        if (!photoMode && state.message.empty() && playing && noticeLife > 0)
            state.message = notice;
        const auto encounter = encounters[level];
        if (!photoMode && state.message.empty() && room == scene.casting.room && !station.dead && !station.complete &&
            !station.pourProgress)
            state.message = atPour ? "E - START METAL POUR" : "FIND THE AMBER POUR CONTROL";
        if (!photoMode && !station.match && state.message.empty() &&
            (room == encounter.approach || room == encounter.chamber) && !station.complete)
            state.message = station.guardsLeft()    ? std::format("PORTAL GUARDS  {}", station.guardsLeft())
                            : station.portalReady() ? "PORTAL ACTIVE"
                                                    : "FIND THE KEY";
        if (!photoMode && state.message.empty() && room == scene.pump.room && !station.match && !station.dead) {
            if (station.pumpSeconds > 0)
                state.message = std::format("CHANNEL REFILLS IN {} S", int(std::ceil(station.pumpSeconds)));
            else if (atPump) state.message = "E - DRAIN CHANNEL";
        }
        if (!photoMode && atTerminal && state.message.empty())
            state.message = "E - SWITCH TERMINAL PAGE";
        state.fade = playing ? station.fade : 0;
        state.banner = station.match && station.dead ? "RESPAWNING" : station.dead ? "YOU ARE DEAD" : "LEVEL COMPLETE";
        state.summary = station.complete ? station.message : "";
        state.framesPerSecond = settings.showFps ? framesPerSecond : 0;
        state.brightness = static_cast<std::uint32_t>(settings.brightness);
        state.crosshair = static_cast<std::uint32_t>(settings.crosshair);
        state.aaMode = static_cast<std::uint32_t>(settings.effectiveAa());
        state.renderScale = static_cast<std::uint32_t>(settings.renderScale);
        state.screen = mode == Mode::Results      ? Screen::About
                       : mode == Mode::Settings   ? Screen::Settings
                       : mode == Mode::ArenaLevel ? Screen::Menu
                       : mode == Mode::Skill      ? Screen::Menu
                       : mode == Mode::Menu       ? Screen::Menu
                       : mode == Mode::About      ? Screen::About
                       : mode == Mode::Ending     ? Screen::Ending
                                                  : Screen::Game;
        if (mode == Mode::Results) {
            lines = station.match->results();
            constexpr std::array actions{"REMATCH", "NEW LAYOUT", "MAIN MENU"};
            std::string buttons;
            for (int i = 0; i < 3; ++i)
                buttons += std::format("{}{}{} ", i == chosen ? ">" : " ", actions[i], i == chosen ? "<" : " ");
            lines.push_back(buttons);
        }
        state.lines = std::move(lines);
        state.chosen = chosen;
        state.prompt = photoMode ? "- + FOV   F2 PT   F3 HUD   F12 SAVE   ESC EXIT"
                       : mode == Mode::ArenaLevel ? "CHOOSE ARENA - TEN MINUTES"
                       : mode == Mode::Settings ? "ARROWS - CHANGE    ENTER - TOGGLE    ESC - BACK"
                       : mode == Mode::Results ? "ARROWS - CHOOSE    ENTER - CONFIRM"
                       : station.match && station.dead && playing ? "BACK IN THE FIGHT SHORTLY"
                       : mode == Mode::Skill                           ? "CHOOSE DIFFICULTY"
                       : mode == Mode::About || mode == Mode::Ending ? "ENTER OR ESC - BACK"
                       : mode == Mode::Menu ? (noticeLife > 0 ? notice : "ARROWS - CHOOSE     ENTER - CONFIRM")
                       : station.fade >= 1  ? "PRESS ENTER"
                                            : "";
        state.hurt = photoMode ? 0.f : hurt;
        state.hurtX = state.hurtY = 0.f;
        if (state.hurt > 0.f && hurtSource) {
            const Vec3 rel = *hurtSource - playerView.eye;
            const Vec3 hFwd = normalize(Vec3{playerView.forward.x, 0.f, playerView.forward.z});
            const Vec3 hRight = normalize(Vec3{playerView.right.x, 0.f, playerView.right.z});
            const float sx = dot(rel, hRight);
            const float sy = -dot(rel, hFwd);
            const float len = std::hypot(sx, sy);
            if (len > .05f) {
                state.hurtX = sx / len;
                state.hurtY = sy / len;
            }
        }
        state.dofAperture =
            photoMode ? kPhotoApertures[static_cast<std::size_t>(photoApertureIdx)].radius : 0.f;
        state.dofFocus = photoMode ? photoFocus : 5.f;
        state.photoSamples = render->samplesPerPixel() + 1u;
        state.photoLens =
            photoMode
                ? (photoApertureIdx == 0
                       ? std::format("FOV {}   DOF OFF   FOCUS {:.1f} M", photoFov, photoFocus)
                       : std::format("FOV {}   DOF {}   FOCUS {:.1f} M", photoFov,
                                     kPhotoApertures[static_cast<std::size_t>(photoApertureIdx)].label, photoFocus))
                : "";

        // ---- Clocks ----------------------------------------------------------------
        // Everything animated advances in 60 Hz steps and stands still while a path-traced image converges.
        // The wave simulation of the intake channel only runs where the channel can be seen.
        state.waveSteps = 0;
        if (!scene.freezeFx && playing) {
            waveClock += dt;
            const unsigned steps = std::min(6u, static_cast<unsigned>(waveClock * 60.f));
            waveClock -= float(steps) / 60.f;
            state.time = std::fmod(state.time + float(steps) / 60.f, 7200.f);
            state.rotorAngle = std::fmod(state.rotorAngle + kTurbineSpeed * float(steps) / 60.f, tau);
            if (adjoining(room, sector::intake)) {
                state.waveSteps = steps;
                stepSplash = std::max(0.f, stepSplash - dt);
                if (player.wading() && (!previouslyWet || (moved > .0001f && stepSplash == 0))) {
                    pendingSplash = {p.x, p.z, previouslyWet ? .061f : .12f, 0};
                    stepSplash = .31f;
                }
                if (fired)
                    if (const auto target = aimAtPool(scene, v))
                        pendingSplash = {target->x, target->z, .13f, 0};
            }
        }

        // ---- Sound --------------------------------------------------------------------
        sound.ambience(room);
        sound.music(playing ? 1 + station.level() : 0);
        if (input.jump && playing && !station.dead && !station.complete)
            sound.play(Cue::Jump);
        const float stride = std::hypot(p.x - old.x, p.z - old.z);
        if (playing && !station.dead && stride < 1.5f) pace += stride;
        const bool footstep = pace > 1.45f;
        if (footstep) {
            pace = 0;
            const auto surface = scene.footSurface(p);
            if (surface != StepSurface::Air) sound.play(stepCue(surface), 0, move.walk ? .24f : 1.f);
        }
        if (pendingSplash.z > 0 && state.waveSteps)
            sound.play(Cue::Splash);
        // A door sounds when it starts to move or reverses.
        for (std::size_t i = 0; i < doors.size(); i++) {
            const float delta = station.lift[i] - beforeLifts[i];
            const int direction = (delta > 0) - (delta < 0);
            if (direction && direction != doorDirection[i])
                hear(Cue::Gate, doorway(doors[i]), kDoorKinds[level]);
            doorDirection[i] = direction;
        }
        for (const PoolSurface &water : scene.pools) {
            if (water.room != room)
                continue;
            const bool inside = std::abs(p.x - water.center.x) < water.w && std::abs(p.z - water.center.z) < water.d;
            if (footstep && inside && p.y < water.center.y + .06f)
                scene.disturb(p, .24f);
            if (fired && disturbFromView(scene, water, v))
                render->resetAccumulation();
        }
        if (scene.rippleHead != beforeRipples && !footstep) {
            const auto &wave = scene.ripples[(scene.rippleHead - 1) % scene.ripples.size()];
            sound.play(wave.w < .20f ? Cue::Trickle : Cue::Splash);
        }
        state.splash = pendingSplash;

        // ---- Render ----------------------------------------------------------------
        const bool computeTracer = settings.usesComputeBvh(renderCaps());
        state.flags = (state.flags & ~kComputeBvh) | (computeTracer ? kComputeBvh : 0u);
        FrameState renderState = state;
        if (takePhotoSnapshot)
            renderState.flags |= kHudHidden;
        bool presented = false;
        try {
            presented = render->render(v, {size.width, size.height}, renderState);
        } catch (const std::exception &e) {
            // A lost device or a failing driver on the hardware path: carry on with the compute tracer.
            if (!context->hasHardwareRayTracing())
                throw;
            switchToCompute(e.what());
            makeRenderer();
            window.endProgress();
            resetFrameState();
            continue;
        }
        if (presented && !computeTracer && health.probing() && ++probeFrames >= kProbeFrames)
            health.confirm();
        if (presented) {
            if (takePhotoSnapshot) {
                int shotNumber = 0;
                const auto shotPath = nextPhotoScreenshotPath(saveDir, shotNumber);
                try {
                    render->captureBmp(shotPath);
                    sound.play(Cue::MenuChoose);
                    photoNotice = std::format("SAVED SHOT-{:04}.BMP", shotNumber);
                    photoNoticeLife = 3.5f;
                } catch (const std::exception &) {
                    photoNotice = "COULD NOT SAVE SCREENSHOT";
                    photoNoticeLife = 3.5f;
                }
            }
            if (state.waveSteps)
                pendingSplash = {};
            ++displayFrames;
            ++count;
            if (capture && count == static_cast<unsigned>(opt.frames)) {
                render->captureBmp(opt.capture);
                std::println("{} | {} x {} | {} frames | {} | {}", context->deviceName(), size.width, size.height,
                             count, pathTraced ? "path tracing" : "ray tracing",
                             computeTracer ? "compute BVH" : "hardware RT");
                return;
            }
        }
        const int occupied = sectorAt(player.position());
        if (checkpoint && (now >= nextSave || occupied != savedRoom)) {
            saveGame();
            savedRoom = occupied;
            nextSave = now + std::chrono::seconds(15);
        }
        if (!capture && now - report > std::chrono::milliseconds(600)) {
            const float elapsed = std::chrono::duration<float>(now - report).count();
            const auto effectiveAa = settings.effectiveAa();
            const std::wstring aaSuffix =
                pathTraced                  ? (settings.renderScale < 100 ? std::format(L" / {}%", settings.renderScale) : L"")
                : settings.renderScale < 100 ? std::format(L" / TSR {}%", settings.renderScale)
                : effectiveAa == AntiAliasing::Taa  ? L" / TAA"
                : effectiveAa == AntiAliasing::Fxaa ? L" / FXAA"
                                                    : L"";
            const std::wstring renderMode =
                (pathTraced ? std::format(L"PT / {} spp", render->samplesPerPixel()) : std::wstring{L"Live RT"}) +
                aaSuffix + (computeTracer ? L" (compute)" : L"");
            framesPerSecond = static_cast<int>(std::lround(float(displayFrames) / elapsed));
            window.setTitle(std::format(L"Verhängnis  |  {}  |  {} FPS  |  {}", renderMode, framesPerSecond,
                                        widen(context->deviceName())));
            displayFrames = 0;
            report = now;
        }
    }
    saveGame();
    if (checkpoint)
        reportSave(checkpoint->finishSaves());
    health.endSession();
}

// A GUI process starts without usable standard streams. Send them to the console of the parent
// process if there is one, keep redirections to files or pipes, and discard the output otherwise.
#ifdef _WIN32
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
    const bool scripted = std::wstring_view{GetCommandLineW()}.contains(L"--capture") ||
                          std::wstring_view{GetCommandLineW()}.contains(L"--check-");

    try {
        int count = 0;
        using ArgumentList = std::unique_ptr<LPWSTR[], decltype([](LPWSTR *list) { LocalFree(list); })>;
        const ArgumentList owner{CommandLineToArgvW(GetCommandLineW(), &count)};
        if (!owner)
            throw std::runtime_error("Could not read the command line");
        const std::span args{owner.get(), static_cast<std::size_t>(count)};
        run(options(args));
    } catch (const std::exception &e) {
        if (scripted) {
            OutputDebugStringA(e.what());
            std::println(stderr, "{}", e.what());
        } else {
            MessageBoxW(nullptr, widen(e.what()).c_str(), L"Verhängnis", MB_OK | MB_ICONERROR);
        }

        return 1;
    }

    return 0;
}

#else
} // namespace

int main(int argc, char **argv) {
    try {
        std::vector<std::wstring> values;
        std::vector<const wchar_t *> args;
        for (int i = 0; i < argc; ++i)
            values.push_back(widen(argv[i]));
        for (const auto &value : values)
            args.push_back(value.c_str());
        run(options(args));
        return 0;
    } catch (const std::exception &error) {
        std::println(stderr, "{}", error.what());
        if (argc == 1) SDL_ShowSimpleMessageBox(SDL_MESSAGEBOX_ERROR, "Verhängnis", error.what(), nullptr);
        return 1;
    }
}
#endif
