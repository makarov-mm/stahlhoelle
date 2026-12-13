#include "app/Game.h"
#include "app/CommandLine.h"
#include "app/GpuHealth.h"
#include "app/Menu.h"
#include "app/PhotoMode.h"
#include "app/Settings.h"
#include "audio/Sound.h"
#include "game/Player.h"
#include "game/Simulation.h"
#include "game/Station.h"
#include "game/WaterInteraction.h"
#include "levels/BuildLevel.h"
#include "levels/LevelThemes.h"
#include "levels/Objectives.h"
#include "storage/Checkpoint.h"
#include "storage/Records.h"
#include "tests/CampaignCheck.h"
#ifdef __APPLE__
#include "platform/macos/Window.h"
#include "render/metal/MetalRenderer.h"
#else
#include "platform/windows/Window.h"
#include "render/vulkan/Renderer.h"
#include "render/vulkan/VulkanContext.h"
#endif

#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <exception>
#include <filesystem>
#include <format>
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
constexpr auto kAutosaveInterval = std::chrono::seconds(15);
constexpr unsigned kScriptedSeed = 173;

constexpr float kMaxFrameSeconds = .10f;
constexpr float kAnimationHz = 60.f;
constexpr unsigned kMaxAnimationSteps = static_cast<unsigned>(kMaxFrameSeconds * kAnimationHz);
constexpr float kAnimationPeriod = 7200.f; // wrap before time loses sub-frame precision
constexpr float kTurbineSpeed = 2.25f;     // radians per second
constexpr float kEarshot = 10;             // metres at which a noise is half as loud
constexpr float kPainEvery = .45f;         // seconds between two cries of the player
constexpr float kArcHum = .55f;            // seconds that the hum of the thunderbolt lasts
// Where a door is heard from.
constexpr Vec3 doorway(const Door &door) { return {door.x, floorY + 1.5f, door.z}; }
// Hardware frames that must be presented before a GPU and driver count as working with hardware ray tracing.
constexpr unsigned kProbeFrames = 240;

} // namespace

void run(const Options &opt) {
    if (opt.checkDeathmatch) {
        checkDeathmatch(resourceDirectory() / "assets", opt.seed.value_or(kScriptedSeed), opt.captureLevel);
        return;
    }
    if (opt.checkCampaign) {
        checkCampaign(resourceDirectory() / "assets", opt.seed.value_or(kScriptedSeed));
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
    Window window{L"Stahlhölle", opt.width, opt.height, capture, settings.fullscreen};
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
        constexpr int kHighDetailMemoryMiB = 16 * 1024;
        return SDL_GetSystemRAM() >= kHighDetailMemoryMiB;
#else
        return context->ampleVideoMemory();
#endif
    };
    bool smoothCharactersLoaded = true;
    const auto renderCaps = [&] {
        return RenderCaps{render->hardwareRtAvailable(), ampleVideoMemory(), smoothCharactersLoaded};
    };
    auto buildWorld = [&](unsigned seed, Difficulty skill, std::span<const unsigned> rolls = {},
                          LayoutVersion format = kLatestLayout, int arenaLevel = -1) {
        render.reset();
        scene = Scene{};
        generateCampaign(seed, skill, rolls, format);
        smoothCharactersLoaded = settings.usesSmoothCharacters({.ampleVideoMemory = ampleVideoMemory()});
        scene = buildBase(
            resourceDirectory() / "assets",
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
    buildWorld(opt.seed.value_or(capture ? kScriptedSeed : std::random_device{}()), Difficulty::Normal);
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
    enum class Mode {
        Menu,
        Skill,
        Modes,
        ArenaLevel,
        Settings,
        Records,
        About,
        Playing,
        Photo,
        Ending,
        Results,
        Reward,
        RunResults
    };
    Mode mode = capture ? Mode::Playing : Mode::Menu;
    bool begun = capture; // a game is under way that the menu can go back to
    int chosen = 0;
    Challenge run;
    Records records;
    records.load(saveDir);
    unsigned countedKills = 0;
    Modifier modifier = Modifier::Standard;
    GameType pending = GameType::Survival;
    const auto saveRecords = [&] {
        if (checkpoint && checkpoint->writable() && !records.save(saveDir))
            announce("RECORDS COULD NOT BE SAVED");
    };
    const auto showCaptureMenu = [&](Options::MenuPage page) {
        begun = page == Options::MenuPage::Pause;
        mode = page == Options::MenuPage::Modes ? Mode::Modes :
               page == Options::MenuPage::Records ? Mode::Records : Mode::Menu;
        chosen = 0;
    };
    if (!opt.menus.empty())
        showCaptureMenu(opt.menus.front());
    PhotoMode photo;
    const bool cameraCapture = !opt.cameras.empty();
    std::size_t shot = 0;
    std::uint32_t lastPhotoMask = 0;

    const auto reportSave = [&](bool ok) {
        if (!ok && !saveWarning)
            window.warnSave("Could not write the game save. Check available disk space and folder access.");
        saveWarning = !ok;
    };
    const auto saveGame = [&] {
        if (run.active() || scene.arenaLevel >= 0 || !checkpoint || !checkpoint->writable() || !begun ||
            station.complete || station.dead)
            return;
        if (!checkpoint->requestSave(player, station))
            reportSave(false);
    };
    int savedRoom = sectorAt(player.position());
    auto nextSave = Clock::now() + kAutosaveInterval;
    while (window.processMessages()) {
        if (checkpoint)
            if (const auto result = checkpoint->pollSave())
                reportSave(*result);
        const auto now = Clock::now();
        const float dt = capture ? 1.f / kAnimationHz
                                 : std::clamp(std::chrono::duration<float>(now - last).count(), 0.f, kMaxFrameSeconds);
        last = now;
        const PixelSize size{window.width(), window.height()};
        if (!capture && (!size.width || !size.height || window.minimized())) {
            sound.ambience(state.room, {});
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
                photo.pathTraced = !photo.pathTraced;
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
            state.flags = (state.flags & ~kPathTraced) | (photo.pathTraced ? kPathTraced : 0u);
        const bool pathTraced = (state.flags & kPathTraced) != 0;
        // Let the first capture frame populate actors and items before accumulating a still; Photo Mode freezes time.
        scene.freezeFx = mode == Mode::Photo || (capture && pathTraced && (shot > 0 || count > 0));
        if (input.help && mode != Mode::Photo) {
            state.flags ^= kHelpShown;
            state.flags &= ~kHudHidden;
        }
        if (input.hud) {
            if (mode == Mode::Photo)
                photo.hudHidden = !photo.hudHidden;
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
            countedKills = 0;
            scene.ripples = {};
            scene.rippleHead = 0;
            scene.flashes.clear();
            scene.activeTerminal = {};
            for (unsigned slot = 0; slot < scene.placements.size(); slot++)
                scene.place(slot, {});
            resetFrameState();
        };
        const auto startRun = [&](GameType type, int level, unsigned seed) {
            run = {};
            run.type = type;
            run.seed = seed;
            run.stage = level;
            if (type == GameType::Daily)
                level = Challenge::dailyLevel(seed);
            if (run.arena() || !freshPreview || type == GameType::Daily)
                buildWorld(seed, Difficulty::Normal, {}, kLatestLayout, run.arena() ? level : -1);
            else
                run.seed = campaignSeed;
            freshPreview = false;
            restart();
            run.begin(station, scene, modifier);
            if (run.arena())
                station.match.emplace(scene, level, seed, type == GameType::Infection);
            const auto &arrival = kArrivals[level];
            station.tick(scene, arrival.feet, 0);
            player.arrive(station.match ? *station.match->playerSpawn : arrival.feet, arrival.yaw);
            if (station.match)
                station.match->playerSpawn.reset();
            state.flags &= ~(kHelpShown | kHudHidden);
            noticeLife = 0;
            mode = Mode::Playing;
            begun = true;
            chosen = 0;
        };
        if (input.reset && !capture && !run.active() && mode == Mode::Playing && window.confirmRestart()) {
            mode = Mode::Skill;
            chosen = static_cast<int>(Difficulty::Normal);
        }

        // ---- Menu & Photo Mode transitions ------------------------------------------
        const bool canPhoto = begun && !station.dead && !station.complete && !capture;
        const auto mainMenu = [&] { return MainMenu{run.active(), begun, canPhoto || (begun && !opt.menus.empty())}; };
        std::vector<std::string> lines;
        const auto selectMenuItem = [&](MenuAction action) {
            const auto menu = mainMenu();
            lines = menu.labels();
            chosen = menu.rowOf(action);
        };
        const auto enterPhotoMode = [&] {
            const CameraView cur = player.view(aspect, stepClock / kPhysicsStep, settings.tanHalfVerticalFov());
            photo.eye = cur.eye;
            photo.yaw = player.yaw();
            photo.pitch = player.pitch();
            photo.fov = settings.fov;
            photo.pathTraced = true;
            photo.hudHidden = false;
            photo.notice.clear();
            photo.noticeLife = 0.f;
            photo.autofocus(scene, station, player.position(), normalize(cur.forward));
            mode = Mode::Photo;
            state.flags = (state.flags & ~(kHelpShown | kMapOverview | kHudHidden)) | kPathTraced;
            scene.freezeFx = true;
            window.captureMouseIfFocused();
            render->resetAccumulation();
            render->resetHistory();
        };
        const auto leavePhotoMode = [&](Mode target) {
            mode = target;
            photo.hudHidden = false;
            lastPhotoMask = 0;
            state.flags = (state.flags & ~(kPathTraced | kPhotoHud | kPhotoBodyShown | kPhotoHideSelf | kHudHidden)) |
                          (settings.pathTraced ? kPathTraced : 0u) | (opt.clean ? kHudHidden : 0u);
            scene.freezeFx = false;
            render->resetAccumulation();
            render->resetHistory();
        };
        bool takePhotoSnapshot = false;
        noticeLife = std::max(0.f, noticeLife - dt);
        photo.noticeLife = std::max(0.f, photo.noticeLife - dt);
        if (mode == Mode::Menu) {
            const auto menu = mainMenu();
            lines = menu.labels();
            const int choices = static_cast<int>(lines.size());
            chosen = (chosen + input.step + choices) % choices;
            if (input.step)
                sound.play(Cue::MenuMove);
            const auto choice = menu.action(chosen);
            if (input.back && begun)
                mode = Mode::Playing;
            else if (input.photo && canPhoto) {
                sound.play(Cue::MenuChoose);
                enterPhotoMode();
            } else if (input.accept) {
                sound.play(Cue::MenuChoose);
                if (choice == MenuAction::Resume)
                    mode = Mode::Playing;
                else if (choice == MenuAction::Photo) {
                    enterPhotoMode();
                } else if (choice == MenuAction::NewGame) {
                    mode = Mode::Skill;
                } else if (choice == MenuAction::Modes) {
                    mode = Mode::Modes;
                } else if (choice == MenuAction::Records) {
                    mode = Mode::Records;
                } else if (choice == MenuAction::EndMatch) {
                    run.end(false, "RUN ENDED");
                    mode = station.match ? Mode::Results : Mode::RunResults;
                } else if (choice == MenuAction::Load) {
                    if (scene.arenaLevel >= 0)
                        buildWorld(std::random_device{}(), Difficulty::Normal);
                    const auto resumed = checkpoint->load(player, station, scene);
                    if (resumed == Checkpoint::Resume::loaded || resumed == Checkpoint::Resume::backup) {
                        resetFrameState();
                        countedKills = station.kills;
                        freshPreview = false;
                        savedRoom = sectorAt(player.position());
                        nextSave = Clock::now() + kAutosaveInterval;
                        begun = true;
                        mode = Mode::Playing;
                    } else {
                        notice = resumed == Checkpoint::Resume::damaged ? "THE SAVED GAME CANNOT BE READ"
                                                                        : "THERE IS NO SAVED GAME";
                        noticeLife = 3;
                    }
                } else if (choice == MenuAction::Settings) {
                    mode = Mode::Settings;
                } else if (choice == MenuAction::About)
                    mode = Mode::About;
                else if (choice == MenuAction::Quit) {
                    window.close();
                    break;
                }
                chosen = mode == Mode::Skill ? static_cast<int>(Difficulty::Normal) : 0;
            }
        } else if (mode == Mode::Modes) {
            constexpr int countModes = static_cast<int>(kModes.size());
            chosen = (chosen + input.step + countModes) % countModes;
            if (input.step)
                sound.play(Cue::MenuMove);
            if (input.back) {
                mode = Mode::Menu;
                selectMenuItem(MenuAction::Modes);
            } else if (input.accept) {
                pending = static_cast<GameType>(chosen);
                sound.play(Cue::MenuChoose);
                if (pending == GameType::Daily || pending == GameType::Expedition) {
                    saveGame();
                    startRun(pending, 0, pending == GameType::Daily ? Challenge::today() : std::random_device{}());
                } else {
                    mode = Mode::ArenaLevel;
                    chosen = 0;
                }
            } else if (input.adjust && chosen != int(GameType::Daily) && chosen < int(GameType::Infection)) {
                modifier = records.cycle(modifier, input.adjust);
                sound.play(Cue::MenuMove);
            }
        } else if (mode == Mode::Records) {
            if (input.back || input.accept) {
                mode = Mode::Menu;
                selectMenuItem(MenuAction::Records);
            }
        } else if (mode == Mode::Reward) {
            const int n = int(run.offers().size());
            chosen = (chosen + input.step + n) % n;
            if (input.step)
                sound.play(Cue::MenuMove);
            if (input.back) {
                run.end(false, "RUN ENDED");
                mode = Mode::RunResults;
                chosen = 0;
            } else if (input.accept && run.choose(chosen, station, scene, player.position())) {
                sound.play(Cue::MenuChoose);
                if (!run.between) {
                    if (run.type == GameType::Expedition) {
                        if (run.stage == 0) {
                            const auto kit = station.loadout;
                            const float ward = station.protection;
                            buildWorld(++run.seed, Difficulty::Normal);
                            restart();
                            station.loadout = kit;
                            station.loadout.keys = 0;
                            station.protection = ward;
                        } else
                            station.advance();
                        run.nextFloor(station);
                        const auto &arrival = kArrivals[run.stage];
                        player.arrive(arrival.feet, arrival.yaw);
                        station.tick(scene, player.position(), 0);
                    }
                    mode = Mode::Playing;
                    chosen = 0;
                }
            } else if (input.accept)
                announce("UNAVAILABLE - CHECK CREDIT OR CAPACITY");
        } else if (mode == Mode::RunResults) {
            if (input.back || input.accept) {
                restart();
                run = {};
                begun = false;
                mode = Mode::Menu;
                selectMenuItem(MenuAction::Modes);
            }
        } else if (mode == Mode::Settings) {
            if (input.step) {
                chosen = (chosen + input.step + Settings::kRowCount) % Settings::kRowCount;
                sound.play(Cue::MenuMove);
            }
            const auto returnToMenu = [&] {
                mode = Mode::Menu;
                selectMenuItem(MenuAction::Settings);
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
            chosen = (chosen + input.step + kLevels) % kLevels;
            if (input.step)
                sound.play(Cue::MenuMove);
            if (input.back) {
                mode = Mode::Modes;
                chosen = int(pending);
            } else if (input.accept) {
                sound.play(Cue::MenuChoose);
                saveGame();
                startRun(pending, chosen, std::random_device{}());
            }
        } else if (mode == Mode::Results) {
            const int moveChoice = input.adjust ? input.adjust : input.step;
            constexpr int actionCount = static_cast<int>(kResultLabels.size());
            chosen = (chosen + moveChoice + actionCount) % actionCount;
            const auto resultAction = static_cast<ResultAction>(chosen);
            if (moveChoice)
                sound.play(Cue::MenuMove);
            if (input.back || (input.accept && resultAction == ResultAction::MainMenu)) {
                restart();
                run = {};
                mode = Mode::Menu;
                begun = false;
                lines = mainMenu().labels();
                chosen = 0;
            } else if (input.accept) {
                unsigned seed = campaignSeed;
                if (resultAction == ResultAction::NewLayout) {
                    seed = std::random_device{}();
                    if (seed == campaignSeed)
                        ++seed;
                }
                startRun(run.type, scene.arenaLevel, seed);
            }
        } else if (mode == Mode::Skill) {
            constexpr int skillCount = 4;
            chosen = (chosen + input.step + skillCount) % skillCount;
            if (input.step)
                sound.play(Cue::MenuMove);
            if (input.back) {
                mode = Mode::Menu;
                selectMenuItem(MenuAction::NewGame);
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
            lines = {"ABOUT STAHLHÖLLE",
                     "MODELS / PANELS / SFX - LIBREQUAKE",
                     "SFX - FREEDOOM AND BLASPHEMER",
                     "MUSIC DECODER - STB VORBIS",
                     "LICENCES IN ASSETS/NOTICES.TXT",
                     "",
                     "2026 MYKHAILO MAKAROV"};
            if (input.back || input.accept) {
                mode = Mode::Menu;
                selectMenuItem(MenuAction::About);
            }
        } else if (mode == Mode::Photo) {
            if (input.photo) {
                sound.play(Cue::MenuChoose);
                leavePhotoMode(Mode::Playing);
            } else if (input.back) {
                leavePhotoMode(Mode::Menu);
                selectMenuItem(MenuAction::Photo);
            } else {
                turnCamera(photo.yaw, photo.pitch, input.dx, input.dy, settings.mouseScale(), settings.invertY);
                if (input.adjust && photo.changeAperture(input.adjust)) {
                    sound.play(Cue::MenuMove);
                    render->resetAccumulation();
                }
                const int focusSteps = input.wheel - input.step;
                if (focusSteps && photo.changeFocus(focusSteps))
                    render->resetAccumulation();
                if (input.zoom && photo.zoom(input.zoom))
                    render->resetAccumulation();
                if (input.focusPick || input.fire) {
                    photo.autofocus(scene, station, player.position(), normalize(photo.view(aspect).forward));
                    photo.notice = std::format("FOCUS {:.1f} M", photo.focus);
                    photo.noticeLife = 1.6f;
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
                lines = mainMenu().labels();
                chosen = 0;
            }
        } else if (run.active() && !station.match && (station.dead || station.complete)) {
            // Fade and results are advanced by the fixed-step challenge clock.
        } else if (station.dead && !station.match) {
            // The player has been killed: once the picture has gone dark, Enter goes back to the menu.
            if (station.fade >= 1 && (input.accept || input.back)) {
                restart();
                begun = false;
                mode = Mode::Menu;
                lines = mainMenu().labels();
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
            lines = mainMenu().labels();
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
            run.update(station, kPhysicsStep);
            if (run.finished || run.between) {
                mode = run.finished ? Mode::RunResults : Mode::Reward;
                chosen = 0;
                stepClock = 0;
                break;
            }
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
            if (!station.dead)
                player.move(scene, move, kPhysicsStep);
        }
        const Vec3 p = player.position();
        const float moved = length(p - old);
        // The camera is blended between the last two physics steps.
        const CameraView playerView = player.view(aspect, stepClock / kPhysicsStep, settings.tanHalfVerticalFov());
        if (photoMode) {
            const CameraView basis = photo.view(aspect);
            const float flyAdvance = float(held(HeldKey::Forward)) - float(held(HeldKey::Backward));
            const float flyStrafe = float(held(HeldKey::Right)) - float(held(HeldKey::Left));
            const float flyVertical = float(held(HeldKey::Ascend)) - float(held(HeldKey::Descend));
            Vec3 wish = normalize(basis.forward) * flyAdvance + normalize(basis.right) * flyStrafe +
                        Vec3{0.f, flyVertical, 0.f};
            if (length(wish) > 1.f)
                wish = normalize(wish);
            if (length(wish) > 1e-4f) {
                const float flySpeed = held(HeldKey::Walk) ? 2.0f : 6.8f;
                photo.move(scene, station, wish * (flySpeed * dt));
            }
        }
        if (cameraCapture && count == 0) {
            const auto &camera = opt.cameras[shot];
            photo.eye = camera.eye;
            photo.yaw = camera.yaw;
            photo.pitch = camera.pitch;
            photo.fov = camera.fov;
        }
        const CameraView v = photoMode || cameraCapture ? photo.view(aspect) : playerView;

        const bool fieldUse = playing && !station.dead && run.field() && input.use;
        if (fieldUse && run.interact(p)) {
            sound.play(Cue::Gate);
            if (run.finished) {
                mode = Mode::RunResults;
                chosen = 0;
            }
        }
        const bool atPour = playing && !run.field() && station.atPourControl(scene, v);
        if (atPour && input.use && station.startPour(scene, v))
            sound.play(Cue::Gate);
        const bool atPump = playing && !run.field() && station.atPump(scene, v);
        if (atPump && input.use)
            station.usePump(scene, v);
        bool atTerminal = false;
        if (playing && !run.field()) {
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
        station.hold(scene, playerView, !photoMode && !cameraCapture);
        // What happens somewhere is heard from there: to the side it lies on, fainter with the distance and
        // through a wall, fainter still through a shut door, and not at all from another level.
        const int room = sectorAt(v.eye);
        const auto hear = [&](Cue cue, Vec3 at, int variant = 0) {
            const Vec3 to = at - v.eye;
            const float distance = length(to);
            const float gain =
                station.soundTransmission(scene, at, v.eye) / (1 + distance * distance / (kEarshot * kEarshot));
            if (gain > .015f)
                sound.play(cue, distance > .5f ? dot(to, normalize(v.right)) / distance : 0, gain, variant);
        };
        if (station.pumpSeconds > beforePump)
            hear(Cue::Gate, scene.pump.control, kLevelThemes[levels::Reservoir].doorSound);
        if (beforePump > 0 && station.pumpSeconds <= 4 && std::ceil(beforePump) != std::ceil(station.pumpSeconds))
            hear(station.pumpSeconds > 0 ? Cue::MenuMove : Cue::Gate, scene.pump.control);
        constexpr std::array botCues{Cue::Swing, Cue::Shot, Cue::Boom,   Cue::Nail,
                                     Cue::Nail,  Cue::Lob,  Cue::Launch, Cue::Arc};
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
            sound.play(cues[static_cast<std::size_t>(take)], 0, 1, kLevelThemes[level].lockSound);
        }
        if (const int door = std::exchange(station.refused, -1); door >= 0)
            hear(Cue::Locked, doorway(doors[static_cast<std::size_t>(door)]), kLevelThemes[level].lockSound);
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
            const bool outsideBody = !station.dead && photo.outsidePlayer(playerView.eye, player.position().y);
            photoMask = outsideBody ? kPhotoBodyShown : kPhotoHideSelf;
            state.flags = (state.flags & ~(kPhotoBodyShown | kPhotoHideSelf | kPhotoHud | kHudHidden)) | photoMask |
                          kPhotoHud | (photo.pathTraced ? kPathTraced : 0u) | (photo.hudHidden ? kHudHidden : 0u);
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
        state.matchStatus = station.match ? station.match->status() : run.status(station);
        state.markObjective = run.field() && playing && !station.dead;
        if (state.markObjective) {
            const bool showExit = run.loot && ((state.flags & kMapOverview) || run.lockdown());
            state.objective = showExit ? kArrivals[run.stage].feet : run.target(p);
        }
        state.flags &= ~(kBlackout | kFlashlight | kLockdown);
        if (run.lockdown() && playing)
            state.flags |= kLockdown;
        if (station.blackout && (playing || photoMode))
            state.flags |= kBlackout | (run.light ? kFlashlight : 0u);
        state.message = photoMode ? (photo.noticeLife > 0 ? photo.notice : "")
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
            else if (atPump)
                state.message = "E - DRAIN CHANNEL";
        }
        if (!photoMode && atTerminal && state.message.empty())
            state.message = "E - SWITCH TERMINAL PAGE";
        if (state.markObjective) {
            state.message = run.hint(p);
            if (run.loot && (state.flags & kMapOverview))
                state.message = "EVACUATION POINT - E TO EXIT";
        }
        state.fade = playing ? station.fade : 0;
        state.banner = station.match && station.dead ? "RESPAWNING" : station.dead ? "YOU ARE DEAD" : "LEVEL COMPLETE";
        state.summary = station.complete ? station.message : "";
        state.framesPerSecond = settings.showFps ? framesPerSecond : 0;
        state.brightness = static_cast<std::uint32_t>(settings.brightness);
        state.crosshair = static_cast<std::uint32_t>(settings.crosshair);
        state.aaMode = static_cast<std::uint32_t>(settings.effectiveAa());
        state.renderScale = static_cast<std::uint32_t>(settings.renderScale);
        if (!capture && station.kills > countedKills) {
            records.kills += station.kills - countedKills;
            countedKills = station.kills;
            records.dirty = true;
        }
        const bool enteringResults = previousMode != mode && (mode == Mode::Results || mode == Mode::RunResults);
        if (enteringResults && !capture) {
            if (station.match) {
                const auto &match = *station.match;
                const bool infection = run.type == GameType::Infection;
                bool won = match.finished() && (!infection || match.infected(0) == (match.humans() == 0));
                if (!infection)
                    for (int id = 1; id < Deathmatch::participants; ++id)
                        won = won && match.frags(0) > match.frags(id);
                const unsigned points = unsigned(std::max(0, match.frags(0))) + (infection && won ? 100u : 0u);
                records.record(run, points, won);
            } else
                records.record(run, run.score(), run.victory);
            saveRecords();
        }
        if (mode == Mode::Reward && previousMode != Mode::Reward && !capture) {
            records.record(run, run.score(), false);
            saveRecords();
            sound.play(Cue::Protect);
        }
        if (mode == Mode::Menu && previousMode != Mode::Menu)
            saveRecords();
        state.menuHeading.clear();
        if (mode == Mode::Modes) {
            lines.assign(kModes.begin(), kModes.end());
            state.menuHeading = "GAME MODES";
        } else if (mode == Mode::Menu) {
            lines = mainMenu().labels();
            state.menuHeading = begun ? "PAUSED" : "MAIN MENU";
            if (run.active() && !station.match)
                lines[mainMenu().rowOf(MenuAction::EndMatch)] = "END RUN";
        } else if (mode == Mode::Records) {
            lines = records.lines();
        } else if (mode == Mode::RunResults) {
            lines = run.results();
        } else if (mode == Mode::Reward) {
            lines = run.offers();
            state.menuHeading = run.type == GameType::Survival   ? std::format("SUPPLIES   {} CR", run.credits)
                                : run.type == GameType::BossRush ? "CHOOSE SUPPLIES"
                                                                 : "CHOOSE A PERK";
        } else if (mode == Mode::ArenaLevel) {
            state.menuHeading = kModes[static_cast<unsigned>(pending)];
            lines.clear();
            for (int i = 0; i < kLevels; ++i)
                lines.push_back(std::format("{}  {}", i + 1, kLevelThemes[i].name));
        } else if (mode == Mode::Skill) {
            state.menuHeading = "NEW CAMPAIGN";
            lines = {"EASY", "NORMAL", "HARD", "HELL"};
        }
        state.screen = mode == Mode::Records || mode == Mode::RunResults ? Screen::About
                       : mode == Mode::Reward || mode == Mode::Modes     ? Screen::Menu
                       : mode == Mode::Results                           ? Screen::About
                       : mode == Mode::Settings                          ? Screen::Settings
                       : mode == Mode::ArenaLevel                        ? Screen::Menu
                       : mode == Mode::Skill                             ? Screen::Menu
                       : mode == Mode::Menu                              ? Screen::Menu
                       : mode == Mode::About                             ? Screen::About
                       : mode == Mode::Ending                            ? Screen::Ending
                                                                         : Screen::Game;
        if (mode == Mode::Results) {
            lines = station.match->results();
            lines.push_back(resultButtons(chosen));
        }
        state.lines = std::move(lines);
        state.chosen = chosen;
        state.prompt = photoMode                  ? "- + FOV   F2 PT   F3 HUD   F12 SAVE   ESC EXIT"
                       : mode == Mode::ArenaLevel ? "CHOOSE LEVEL    ESC - BACK"
                       : mode == Mode::Modes      ? kModeHints[chosen]
                       : mode == Mode::Records || mode == Mode::RunResults ? "ENTER OR ESC - BACK"
                       : mode == Mode::Reward   ? (noticeLife > 0 ? notice : "ENTER - CHOOSE   ESC - END RUN")
                       : mode == Mode::Settings ? "ARROWS - CHANGE    ENTER - TOGGLE    ESC - BACK"
                       : mode == Mode::Results  ? "ARROWS - CHOOSE    ENTER - CONFIRM"
                       : station.match && station.dead && playing    ? "BACK IN THE FIGHT SHORTLY"
                       : mode == Mode::Skill                         ? "CHOOSE DIFFICULTY"
                       : mode == Mode::About || mode == Mode::Ending ? "ENTER OR ESC - BACK"
                       : mode == Mode::Menu ? (noticeLife > 0 ? notice : "ARROWS - CHOOSE     ENTER - CONFIRM")
                       : station.fade >= 1  ? "PRESS ENTER"
                                            : "";
        if (mode == Mode::Modes && chosen == int(GameType::Daily))
            state.menuHeading = std::format("UTC - {}", Challenge::dailyRule(Challenge::today()));
        else if (mode == Mode::Modes && chosen < int(GameType::Infection) && records.cycle(modifier, 1) != modifier)
            state.menuHeading = std::format("< {} >", kModifiers[int(modifier)]);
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
        state.dofAperture = photoMode ? photo.aperture() : 0.f;
        state.dofFocus = photoMode ? photo.focus : 5.f;
        state.photoSamples = render->samplesPerPixel() + 1u;
        state.photoLens = photoMode ? photo.lensLabel() : "";

        // ---- Clocks ----------------------------------------------------------------
        // Everything animated advances in 60 Hz steps and stands still while a path-traced image converges.
        // The wave simulation of the intake channel only runs where the channel can be seen.
        state.waveSteps = 0;
        if (!scene.freezeFx && playing) {
            state.playerEye = playerView.eye;
            waveClock += dt;
            const unsigned steps = std::min(kMaxAnimationSteps, static_cast<unsigned>(waveClock * kAnimationHz));
            waveClock -= float(steps) / kAnimationHz;
            state.time = std::fmod(state.time + float(steps) / kAnimationHz, kAnimationPeriod);
            state.rotorAngle = std::fmod(state.rotorAngle + kTurbineSpeed * float(steps) / kAnimationHz, tau);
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
        SceneryMix sceneryMix{state.time};
        if (playing && !capture && !scene.freezeFx) {
            const Vec3 right = normalize(playerView.right);
            for (const auto &source : scene.emitters) {
                const Vec3 offset = source.position - playerView.eye;
                const float distance = length(offset);
                const float gain = source.attenuation(distance);
                if (gain > 0) {
                    const float heard = station.soundTransmission(scene, source.position, playerView.eye);
                    sceneryMix.add(source.loop, gain * heard, dot(offset, right) / std::max(.5f, distance));
                }
            }
        }
        sound.ambience(room, sceneryMix);
        sound.music(playing ? 1 + station.level() : 0);
        if (input.jump && playing && !station.dead && !station.complete)
            sound.play(Cue::Jump);
        const float stride = std::hypot(p.x - old.x, p.z - old.z);
        if (playing && !station.dead && stride < 1.5f)
            pace += stride;
        const bool footstep = pace > 1.45f;
        if (footstep) {
            pace = 0;
            const auto surface = scene.footSurface(p);
            if (surface != StepSurface::Air)
                sound.play(stepCue(surface), 0, move.walk ? .24f : 1.f);
        }
        if (pendingSplash.z > 0 && state.waveSteps)
            sound.play(Cue::Splash);
        // A door sounds when it starts to move or reverses.
        for (std::size_t i = 0; i < doors.size(); i++) {
            const float delta = station.lift[i] - beforeLifts[i];
            const int direction = (delta > 0) - (delta < 0);
            if (direction && direction != doorDirection[i])
                hear(Cue::Gate, doorway(doors[i]), kLevelThemes[level].doorSound);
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
                    photo.notice = std::format("SAVED SHOT-{:04}.BMP", shotNumber);
                    photo.noticeLife = 3.5f;
                } catch (const std::exception &) {
                    photo.notice = "COULD NOT SAVE SCREENSHOT";
                    photo.noticeLife = 3.5f;
                }
            }
            if (state.waveSteps)
                pendingSplash = {};
            ++displayFrames;
            ++count;
            if (capture && count == static_cast<unsigned>(opt.frames)) {
                render->captureBmp(opt.capturePath(shot));
                std::println("{} | {} x {} | {} frames | {} | {}", context->deviceName(), size.width, size.height,
                             count, pathTraced ? "path tracing" : "ray tracing",
                             computeTracer ? "compute BVH" : "hardware RT");
                if (++shot >= std::max(opt.cameras.size(), opt.menus.size()))
                    return;
                if (!opt.menus.empty())
                    showCaptureMenu(opt.menus[shot]);
                count = 0;
                render->resetAccumulation();
                render->resetHistory();
            }
        }
        const int occupied = sectorAt(player.position());
        if (checkpoint && (now >= nextSave || occupied != savedRoom)) {
            if (now >= nextSave)
                saveRecords();
            saveGame();
            savedRoom = occupied;
            nextSave = now + kAutosaveInterval;
        }
        if (!capture && now - report > std::chrono::milliseconds(600)) {
            const float elapsed = std::chrono::duration<float>(now - report).count();
            const auto effectiveAa = settings.effectiveAa();
            const std::wstring aaSuffix =
                pathTraced ? (settings.renderScale < 100 ? std::format(L" / {}%", settings.renderScale) : L"")
                : settings.renderScale < 100        ? std::format(L" / TSR {}%", settings.renderScale)
                : effectiveAa == AntiAliasing::Taa  ? L" / TAA"
                : effectiveAa == AntiAliasing::Fxaa ? L" / FXAA"
                                                    : L"";
            const std::wstring renderMode =
                (pathTraced ? std::format(L"PT / {} spp", render->samplesPerPixel()) : std::wstring{L"Live RT"}) +
                aaSuffix + (computeTracer ? L" (compute)" : L"");
            framesPerSecond = static_cast<int>(std::lround(float(displayFrames) / elapsed));
            window.setTitle(std::format(L"Stahlhölle  |  {}  |  {} FPS  |  {}", renderMode, framesPerSecond,
                                        widen(context->deviceName())));
            displayFrames = 0;
            report = now;
        }
    }
    saveGame();
    saveRecords();
    if (checkpoint)
        reportSave(checkpoint->finishSaves());
    health.endSession();
}
