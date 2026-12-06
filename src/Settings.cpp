#include "Settings.h"

#include <algorithm>
#include <format>
#include <fstream>
#include <locale>
#include <sstream>
#include <string_view>
#include <system_error>

namespace fs = std::filesystem;

namespace {

int snapStep(int value, int lo, int hi, int step) {
    const int clamped = std::clamp(value, lo, hi);
    return std::clamp(((clamped + step / 2) / step) * step, lo, hi);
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

} // namespace

void Settings::clamp() {
    mouseSensitivity = snapStep(mouseSensitivity, 10, 300, 5);
    fov = snapStep(fov, 80, 120, 5);
    soundVolume = snapStep(soundVolume, 0, 100, 10);
    musicVolume = snapStep(musicVolume, 0, 100, 10);
    brightness = snapStep(brightness, 50, 150, 10);
    if (crosshair > Crosshair::Off)
        crosshair = Crosshair::Cross;
}

bool Settings::change(int row, int delta, bool toggle) {
    if (delta == 0 && !toggle)
        return false;
    const Settings before = *this;
    const int dir = delta != 0 ? (delta > 0 ? 1 : -1) : 1;
    switch (row) {
    case 0:
        if (delta != 0)
            mouseSensitivity = std::clamp(mouseSensitivity + delta * 5, 10, 300);
        break;
    case 1:
        invertY = !invertY;
        break;
    case 2:
        if (delta != 0)
            fov = std::clamp(fov + delta * 5, 80, 120);
        break;
    case 3:
        if (delta != 0)
            soundVolume = std::clamp(soundVolume + delta * 10, 0, 100);
        else if (toggle)
            soundVolume = soundVolume > 0 ? 0 : 100;
        break;
    case 4:
        if (delta != 0)
            musicVolume = std::clamp(musicVolume + delta * 10, 0, 100);
        else if (toggle)
            musicVolume = musicVolume > 0 ? 0 : 100;
        break;
    case 5:
        fullscreen = !fullscreen;
        break;
    case 6:
        vsync = !vsync;
        break;
    case 7:
        pathTraced = !pathTraced;
        break;
    case 8:
        if (delta != 0)
            brightness = std::clamp(brightness + delta * 10, 50, 150);
        break;
    case 9: {
        const int next = ((static_cast<int>(crosshair) + dir) % 3 + 3) % 3;
        crosshair = static_cast<Crosshair>(next);
        break;
    }
    case 10:
        showFps = !showFps;
        break;
    case kResetRow:
        if (toggle)
            *this = Settings{};
        break;
    default:
        break;
    }
    clamp();
    return *this != before;
}

std::vector<std::string> Settings::menuLines(int chosen) const {
    const auto entry = [&](int index, std::string_view label, std::string_view value) {
        const std::string framed =
            index == chosen ? std::format("< {} >", value) : std::format("  {}  ", value);
        return std::format("{:<18}{:>16}", label, framed);
    };
    const auto percent = [](int v) { return std::format("{}%", v); };
    const auto onOff = [](bool on) -> std::string_view { return on ? "ON" : "OFF"; };

    std::vector<std::string> rows;
    rows.reserve(kRowCount);
    rows.push_back(entry(0, "MOUSE SENSITIVITY", percent(mouseSensitivity)));
    rows.push_back(entry(1, "INVERT MOUSE Y", onOff(invertY)));
    rows.push_back(entry(2, "FIELD OF VIEW", std::format("{} DEG", fov)));
    rows.push_back(entry(3, "SOUND VOLUME", percent(soundVolume)));
    rows.push_back(entry(4, "MUSIC VOLUME", percent(musicVolume)));
    rows.push_back(entry(5, "FULL SCREEN", onOff(fullscreen)));
    rows.push_back(entry(6, "VSYNC", onOff(vsync)));
    rows.push_back(entry(7, "RENDER MODE", pathTraced ? "PATH TRACE" : "LIVE RT"));
    rows.push_back(entry(8, "BRIGHTNESS", percent(brightness)));
    rows.push_back(entry(9, "CROSSHAIR", crosshairName(crosshair)));
    rows.push_back(entry(10, "SHOW FPS", onOff(showFps)));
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
        else if (key == "path_traced")
            loaded.pathTraced = value != 0;
        else if (key == "brightness")
            loaded.brightness = value;
        else if (key == "crosshair")
            loaded.crosshair = static_cast<Crosshair>(std::clamp(value, 0, 2));
        else if (key == "show_fps")
            loaded.showFps = value != 0;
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

    fs::path tmp = path;
    tmp += L".tmp";
    {
        std::ofstream out(tmp, std::ios::binary | std::ios::trunc);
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
            "path_traced {}\n"
            "brightness {}\n"
            "crosshair {}\n"
            "show_fps {}\n",
            clean.mouseSensitivity, clean.invertY ? 1 : 0, clean.fov, clean.soundVolume, clean.musicVolume,
            clean.fullscreen ? 1 : 0, clean.vsync ? 1 : 0, clean.pathTraced ? 1 : 0, clean.brightness,
            static_cast<unsigned>(clean.crosshair), clean.showFps ? 1 : 0);
        out.flush();
        if (!out) {
            out.close();
            fs::remove(tmp, ec);
            return false;
        }
    }
    fs::rename(tmp, path, ec);
    if (ec) {
        fs::remove(path, ec);
        ec.clear();
        fs::rename(tmp, path, ec);
        if (ec) {
            fs::remove(tmp, ec);
            return false;
        }
    }
    return true;
}
