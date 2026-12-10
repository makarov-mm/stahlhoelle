#include "Settings.h"

#include <algorithm>
#include <array>
#include <atomic>
#include <cerrno>
#include <cmath>
#include <format>
#include <fstream>
#include <locale>
#include <sstream>
#include <string_view>
#include <system_error>

namespace fs = std::filesystem;

namespace {

constexpr std::array kScales{50, 58, 67, 100};

int snapStep(int value, int lo, int hi, int step) {
    const int clamped = std::clamp(value, lo, hi);
    return std::clamp(((clamped + step / 2) / step) * step, lo, hi);
}

int snapScale(int value) {
    int best = 100;
    int bestDiff = 1000;
    for (int s : kScales) {
        const int diff = std::abs(value - s);
        if (diff < bestDiff) {
            bestDiff = diff;
            best = s;
        }
    }
    return best;
}

std::string_view crosshairName(Crosshair style) {
    switch (style) {
    case Crosshair::Dot:
        return "DOT";
    case Crosshair::Off:
        return "OFF";
    default:
        return "CROSS";
    }
}

std::string_view aaName(AntiAliasing mode) {
    switch (mode) {
    case AntiAliasing::Off:
        return "OFF";
    case AntiAliasing::Fxaa:
        return "FXAA";
    default:
        return "TAA";
    }
}

std::string_view scaleName(int scale) {
    switch (scale) {
    case 50:
        return "PERF 50%";
    case 58:
        return "BALANCED 58%";
    case 67:
        return "QUALITY 67%";
    default:
        return "NATIVE 100%";
    }
}

} // namespace

void Settings::clamp() {
    mouseSensitivity = snapStep(mouseSensitivity, 10, 300, 5);
    fov = snapStep(fov, 80, 120, 5);
    soundVolume = snapStep(soundVolume, 0, 100, 10);
    musicVolume = snapStep(musicVolume, 0, 100, 10);
    renderScale = snapScale(renderScale);
    brightness = snapStep(brightness, 50, 150, 10);
    if (antiAliasing > AntiAliasing::Taa)
        antiAliasing = AntiAliasing::Taa;
    if (crosshair > Crosshair::Off)
        crosshair = Crosshair::Cross;
}

bool Settings::change(int row, int delta, bool toggle, const RenderCaps &caps) {
    if (delta == 0 && !toggle)
        return false;
    const Settings before = *this;
    const int dir = delta != 0 ? (delta > 0 ? 1 : -1) : 1;
    switch (row) {
    case MouseSensitivity:
        if (delta != 0)
            mouseSensitivity = std::clamp(mouseSensitivity + delta * 5, 10, 300);
        break;
    case InvertY:
        invertY = !invertY;
        break;
    case FieldOfView:
        if (delta != 0)
            fov = std::clamp(fov + delta * 5, 80, 120);
        break;
    case SoundVolume:
        if (delta != 0)
            soundVolume = std::clamp(soundVolume + delta * 10, 0, 100);
        else if (toggle)
            soundVolume = soundVolume > 0 ? 0 : 100;
        break;
    case MusicVolume:
        if (delta != 0)
            musicVolume = std::clamp(musicVolume + delta * 10, 0, 100);
        else if (toggle)
            musicVolume = musicVolume > 0 ? 0 : 100;
        break;
    case Fullscreen:
        fullscreen = !fullscreen;
        break;
    case Vsync:
        vsync = !vsync;
        break;
    case RayTracer:
        // Without working hardware ray tracing the compute tracer is the only choice.
        if (caps.hardwareRt)
            computeBvh = !computeBvh;
        break;
    case RenderMode:
        pathTraced = !pathTraced;
        break;
    case AntiAliasingMode:
        // Path tracing accumulates stochastic subpixel rays directly; temporal upscaling requires TAA.
        if (!pathTraced && renderScale == 100) {
            const int next = ((static_cast<int>(antiAliasing) + dir) % 3 + 3) % 3;
            antiAliasing = static_cast<AntiAliasing>(next);
        }
        break;
    case Upscaling: {
        const auto it = std::ranges::find(kScales, snapScale(renderScale));
        const int idx = it != kScales.end() ? static_cast<int>(it - kScales.begin()) : 3;
        const int count = static_cast<int>(kScales.size());
        const int next = toggle && delta == 0 ? ((idx + count - 1) % count) : ((idx + dir + count) % count);
        renderScale = kScales[static_cast<std::size_t>(next)];
        break;
    }
    case CharacterDetail:
        smoothCharacters = !usesSmoothCharacters(caps);
        break;
    case Brightness:
        if (delta != 0)
            brightness = std::clamp(brightness + delta * 10, 50, 150);
        break;
    case CrosshairStyle: {
        const int next = ((static_cast<int>(crosshair) + dir) % 3 + 3) % 3;
        crosshair = static_cast<Crosshair>(next);
        break;
    }
    case ShowFps:
        showFps = !showFps;
        break;
    case ResetDefaults:
        if (toggle)
            *this = Settings{};
        break;
    default:
        break;
    }
    clamp();
    return *this != before;
}

std::vector<std::string> Settings::menuLines(int chosen, const RenderCaps &caps) const {
    const auto entry = [&](int index, std::string_view label, std::string_view value, bool adjustable = true) {
        const std::string framed =
            index == chosen && adjustable ? std::format("< {} >", value) : std::format("  {}  ", value);
        return std::format("{:<18}{:>16}", label, framed);
    };
    const auto percent = [](int v) { return std::format("{}%", v); };
    const auto onOff = [](bool on) -> std::string_view { return on ? "ON" : "OFF"; };

    const bool aaAdjustable = !pathTraced && renderScale == 100;
    const std::string_view aaLabel = pathTraced ? "PT ACCUM" : (renderScale < 100 ? "TAA" : aaName(antiAliasing));

    std::vector<std::string> rows;
    rows.reserve(kRowCount);
    rows.push_back(entry(MouseSensitivity, "MOUSE SENSITIVITY", percent(mouseSensitivity)));
    rows.push_back(entry(InvertY, "INVERT MOUSE Y", onOff(invertY)));
    rows.push_back(entry(FieldOfView, "FIELD OF VIEW", std::format("{} DEG", fov)));
    rows.push_back(entry(SoundVolume, "SOUND VOLUME", percent(soundVolume)));
    rows.push_back(entry(MusicVolume, "MUSIC VOLUME", percent(musicVolume)));
    rows.push_back(entry(Fullscreen, "FULL SCREEN", onOff(fullscreen)));
    rows.push_back(entry(Vsync, "VSYNC", onOff(vsync)));
    rows.push_back(entry(RayTracer, "RAY TRACING", usesComputeBvh(caps) ? "COMPUTE" : "HARDWARE", caps.hardwareRt));
    rows.push_back(entry(RenderMode, "RENDER MODE", pathTraced ? "PATH TRACE" : "LIVE RT"));
    rows.push_back(entry(AntiAliasingMode, "ANTI-ALIASING", aaLabel, aaAdjustable));
    rows.push_back(entry(Upscaling, "UPSCALING", scaleName(renderScale)));
    // The levels in memory keep the meshes they were built with until they are built again.
    const bool smooth = usesSmoothCharacters(caps);
    rows.push_back(entry(CharacterDetail, "MODEL DETAIL",
                         std::format("{}{}", smooth ? "HIGH" : "LOW",
                                     smooth != caps.smoothCharactersLoaded ? " (RESTART)" : "")));
    rows.push_back(entry(Brightness, "BRIGHTNESS", percent(brightness)));
    rows.push_back(entry(CrosshairStyle, "CROSSHAIR", crosshairName(crosshair)));
    rows.push_back(entry(ShowFps, "SHOW FPS", onOff(showFps)));
    rows.emplace_back("RESET DEFAULTS");
    rows.emplace_back("BACK");
    return rows;
}

fs::path Settings::filePath(const fs::path &directory) {
    return directory.empty() ? fs::path{} : directory / L"settings.cfg";
}

bool Settings::load(const fs::path &directory) {
    const fs::path path = filePath(directory);
    if (path.empty())
        return false;
    std::ifstream in(path);
    if (!in)
        return false;
    in.imbue(std::locale::classic());

    Settings loaded = *this;
    std::string line;
    while (std::getline(in, line)) {
        std::istringstream row(line);
        row.imbue(std::locale::classic());
        std::string key;
        int value = 0;
        if (!(row >> key >> value))
            continue;
        if (key == "mouse_sensitivity")
            loaded.mouseSensitivity = value;
        else if (key == "invert_y")
            loaded.invertY = value != 0;
        else if (key == "fov")
            loaded.fov = value;
        else if (key == "sound_volume")
            loaded.soundVolume = value;
        else if (key == "music_volume")
            loaded.musicVolume = value;
        else if (key == "fullscreen")
            loaded.fullscreen = value != 0;
        else if (key == "vsync")
            loaded.vsync = value != 0;
        else if (key == "compute_bvh")
            loaded.computeBvh = value != 0;
        else if (key == "path_traced")
            loaded.pathTraced = value != 0;
        else if (key == "anti_aliasing")
            loaded.antiAliasing = static_cast<AntiAliasing>(std::clamp(value, 0, 2));
        else if (key == "render_scale")
            loaded.renderScale = value;
        else if (key == "brightness")
            loaded.brightness = value;
        else if (key == "crosshair")
            loaded.crosshair = static_cast<Crosshair>(std::clamp(value, 0, 2));
        else if (key == "show_fps")
            loaded.showFps = value != 0;
        else if (key == "smooth_characters")
            loaded.smoothCharacters = value != 0;
    }
    loaded.clamp();
    *this = loaded;
    return true;
}

bool Settings::save(const fs::path &directory) const {
    const fs::path path = filePath(directory);
    if (path.empty())
        return false;
    std::error_code ec;
    fs::create_directories(directory, ec);
    if (ec)
        return false;

    Settings clean = *this;
    clean.clamp();

    // Reserve a sibling exclusively so two game instances never truncate each other's pending settings.
    static std::atomic_uint64_t serial{};
    fs::path tmp;
    std::ofstream out;
    do {
        tmp = path;
        tmp += std::format(".{}.tmp", serial.fetch_add(1, std::memory_order_relaxed));
        errno = 0;
        out.open(tmp, std::ios::binary | std::ios::noreplace);
    } while (!out && errno == EEXIST);
    if (!out)
        return false;
    out << std::format(
        "mouse_sensitivity {}\n"
        "invert_y {}\n"
        "fov {}\n"
        "sound_volume {}\n"
        "music_volume {}\n"
        "fullscreen {}\n"
        "vsync {}\n"
        "compute_bvh {}\n"
        "path_traced {}\n"
        "anti_aliasing {}\n"
        "render_scale {}\n"
        "brightness {}\n"
        "crosshair {}\n"
        "show_fps {}\n",
        clean.mouseSensitivity, clean.invertY ? 1 : 0, clean.fov, clean.soundVolume, clean.musicVolume,
        clean.fullscreen ? 1 : 0, clean.vsync ? 1 : 0, clean.computeBvh ? 1 : 0, clean.pathTraced ? 1 : 0,
        static_cast<unsigned>(clean.antiAliasing), clean.renderScale, clean.brightness,
        static_cast<unsigned>(clean.crosshair), clean.showFps ? 1 : 0);
    // Left out while the GPU decides, so that a new GPU gets its own default.
    if (clean.smoothCharacters)
        out << std::format("smooth_characters {}\n", *clean.smoothCharacters ? 1 : 0);
    out.close();
    if (out) {
        fs::rename(tmp, path, ec);
        if (!ec)
            return true;
    }
    fs::remove(tmp, ec);
    return false;
}
