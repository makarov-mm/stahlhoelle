// The save slot: a checksummed text file that is replaced atomically, with the previous autosave kept as a backup.
#include "Checkpoint.h"

#include "Player.h"
#include "Station.h"
#include "Window.h"

#include <shlobj.h> // needs <windows.h>, which Window.h provides

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <format>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <type_traits>

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")

namespace fs = std::filesystem;

namespace {
    constexpr int kVersion = 5; // of the field list in Checkpoint::fields
    constexpr std::size_t max_save_bytes = 128 * 1024;

    // FNV-1a.
    std::uint32_t checksum(std::string_view bytes) {
        std::uint32_t h = 2166136261u;

        for (const unsigned char c : bytes) {
            h ^= c;
            h *= 16777619u;
        }

        return h;
    }

    fs::path suffix(fs::path file, const wchar_t *ending) {
        file += ending;
        return file;
    }
}

fs::path Checkpoint::user_directory() {
    // An isolated slot also lets walkthrough and packaging checks exercise the normal Windows entry point.
    if (const DWORD size = GetEnvironmentVariableW(L"UNDERTOW_SAVE_DIR", nullptr, 0)) {
        std::wstring path(size, L'\0');
        DWORD n = GetEnvironmentVariableW(L"UNDERTOW_SAVE_DIR", path.data(), size);

        if (n && n < size) {
            path.resize(n);
            return {path};
        }
    }

    PWSTR dir = nullptr;

    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &dir)))
        return {};

    fs::path result = fs::path(dir) / L"Undertow";
    CoTaskMemFree(dir);
    return result;
}

Checkpoint::Checkpoint(const fs::path &dir) {
    if (dir.empty())
        return;
    file_ = dir / L"station.sav";
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec)
        return;
    // Held without sharing for as long as this instance lives: a second copy of the game cannot open it.
    HANDLE handle = CreateFileW((dir / L"station.lock").c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle != INVALID_HANDLE_VALUE)
        lock_ = handle;
}

Checkpoint::~Checkpoint() {
    if (lock_)
        CloseHandle(lock_);
}

bool Checkpoint::writable() const {
    return lock_ && !preserveDamaged_;
}

// The format stores gameplay quantities explicitly. Geometry, contact caches, GPU objects and pointers are rebuilt.
// Saving and loading walk the same list, so the two cannot drift apart; new fields go behind a version check.
template <class Visit> void Checkpoint::fields(Visit &visit, Player &p, Station &s, float &flood, float &wind, float &vane, bool &ending, int version) {
    auto array = [&](auto &seq) {
        for (auto &x : seq)
            visit(x);
    };

    visit(p.feet_.x, p.feet_.y, p.feet_.z, p.yaw_, p.pitch_, p.vertical_, p.grounded_, p.stairOffset_, p.ladderDirection_, ending);
    visit(s.state, s.stars, s.lastPlate, s.phase);
    array(s.pose);
    array(s.startPose);
    array(s.targetPose);
    array(s.turnTime);
    array(s.motor_phase_);
    array(s.approaching_);
    auto &[solved, visited, meters, doors, drive, ascending, clock, plate] = s.decks;
    visit(solved, visited, clock, plate);
    array(doors);
    array(drive);
    array(ascending);

    for (auto &[a, b, c] : meters) {
        visit(a, b, c);
    }

    Workshop &w = s.wing;
    visit(w.cleared, w.held, w.track, w.last_step_, w.relay_hit_, flood, wind, vane);
    array(w.switches);
    array(w.score);
    array(w.machine);
    array(w.dwell_);

    if (version >= 2)
        visit(w.calibrated, w.filterExposure);

    if (version >= 3)
        visit(w.pumpOnline, w.dockFill, w.pontoonRise, w.pontoonSpeed);

    if (version >= 4) {
        visit(s.shaft.powered);
        array(s.shaft.stops);
        array(s.shaft.pose);
    }

    if (version >= 5) {
        auto &[primed, started, held, draining, level, rise, speed, exposure] = s.floatCircuit;
        visit(primed, started, held, draining, level, rise, speed, exposure);
    }

    for (size_t i = 0; i < w.bodies_.size(); ++i) {
        if (version < 3 && actorSpecs()[i].role == Role::Impeller)
            break;

        if (version == 1 && actorSpecs()[i].room >= mainRooms)
            break; // Side-room bodies were appended in version 2.

        Promzona::Body &b = w.bodies_[i];
        visit(b.p.x, b.p.z, b.height, b.angle, b.v.x, b.v.z, b.verticalSpeed, b.w, b.sleeping, b.sleepTimer, w.spin_[i]);
    }
}

bool Checkpoint::save(Player &p, Station &s, Scene &sc, bool ending) {
    if (!writable())
        return false;
    std::ostringstream values;
    values.imbue(std::locale::classic());
    values << std::setprecision(std::numeric_limits<double>::max_digits10);
    bool finite = true;
    const auto put = [&](const auto &v) {
        if constexpr (std::is_floating_point_v<std::remove_cvref_t<decltype(v)>>) {
            finite &= std::isfinite(v);
            // A velocity that has decayed into the subnormal range is rest; not every runtime reads such text back.
            values << (std::fpclassify(v) == FP_SUBNORMAL ? 0 : v) << ' ';
        } else
            values << v << ' ';
    };
    const auto write = [&](const auto &...v) { (put(v), ...); };
    fields(write, p, s, sc.floodLevel, sc.windAngle, sc.vaneAngle, ending, kVersion);
    // "nan" and "inf" do not load: a simulation that has blown up must not replace a good save.
    if (!finite)
        return false;
    const auto data = values.str();
    const std::string bytes = std::format("UNDERTOW {} {}\n{}", kVersion, checksum(data), data);
    auto tmp = suffix(file_, L".tmp"), backup = suffix(file_, L".bak");
    HANDLE out = CreateFileW(tmp.c_str(), GENERIC_WRITE, 0, nullptr, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, nullptr);
    if (out == INVALID_HANDLE_VALUE)
        return false;
    DWORD written = 0;
    bool ok = WriteFile(out, bytes.data(), DWORD(bytes.size()), &written, nullptr) && written == bytes.size() &&
              FlushFileBuffers(out);
    CloseHandle(out);
    if (ok) {
        if (!useBackup_ && GetFileAttributesW(file_.c_str()) != INVALID_FILE_ATTRIBUTES)
            ok = ReplaceFileW(file_.c_str(), tmp.c_str(), backup.c_str(), 0, nullptr, nullptr) != FALSE;
        else
            ok = MoveFileExW(tmp.c_str(), file_.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH) != FALSE;
    }
    if (ok)
        useBackup_ = false;
    else
        DeleteFileW(tmp.c_str());
    return ok;
}

bool Checkpoint::restore(const fs::path &file, Player &player, Station &station, Scene &scene, bool &ending) {
    std::error_code ec;
    auto size = fs::file_size(file, ec);
    if (ec || !size || size > max_save_bytes)
        return false;
    std::ifstream in(file, std::ios::binary);
    std::string bytes(size, '\0');
    if (!in.read(bytes.data(), std::streamsize(size)))
        return false;
    auto split = bytes.find('\n');
    if (split == bytes.npos)
        return false;
    // Header: "UNDERTOW <version> <checksum of the rest>".
    const std::string_view header = std::string_view{bytes}.substr(0, split);
    const std::string payload = bytes.substr(split + 1);
    int version = 0;
    for (int v = 1; v <= kVersion; ++v)
        if (header == std::format("UNDERTOW {} {}", v, checksum(payload)))
            version = v;
    if (!version)
        return false;
    std::istringstream values(payload);
    values.imbue(std::locale::classic());
    // Everything is read and checked on copies: a rejected file leaves the running game untouched.
    Player p;
    Station s;
    float flood{}, wind{}, vane{};
    bool seen{}, valid = true;
    auto scalar = [&](auto &v) {
        values >> v;
        if constexpr (std::is_floating_point_v<std::remove_reference_t<decltype(v)>>)
            valid &= std::isfinite(v) && std::abs(v) < 1.e9;
    };
    auto read = [&](auto &...v) { (scalar(v), ...); };
    fields(read, p, s, flood, wind, vane, seen, version);
    if (!values || !valid)
        return false;
    values >> std::ws;
    if (!values.eof())
        return false;
    // Mechanisms added after a save was written start in the state that its solved rooms imply.
    auto &f = s.floatCircuit;
    if (version < 5 && s.decks.complete(mirrorPool::room)) {
        f.primed = f.started = f.held = true;
        f.level = f.rise = mirrorPool::receiver.y - mirrorPool::mirror.y;
        f.exposure = .55f;
    }
    if (f.level < 0 || f.level > mirrorPool::maxLevel || f.rise < 0 || f.rise > mirrorPool::maxLevel + .05f ||
        std::abs(f.speed) > 3.f || f.exposure < 0 || f.exposure > .55f || (f.started && !f.primed) ||
        (!f.started && (f.held || f.draining || f.level != 0 || f.rise != 0 || f.speed != 0 || f.exposure != 0)))
        return false;
    if (version < 4 && s.decks.complete(lightWell::room)) {
        s.shaft.powered = true;
        s.shaft.stops = {1, 2, 2};
        for (int i = 0; i < 3; ++i)
            s.shaft.pose[i] = s.shaft.target(i);
    }
    for (int i = 0; i < 3; ++i)
        if (s.shaft.stops[i] >= lightWell::stopCounts[i] || std::abs(s.shaft.pose[i]) > 7.f)
            return false;
    if (version < 3 && s.decks.complete(transferPump::dock_room)) {
        s.wing.pumpOnline = true;
        s.wing.dockFill = s.wing.pontoonRise = transferPump::head;
    }
    if (s.wing.dockFill < 0 || s.wing.dockFill > transferPump::head || s.wing.pontoonRise < 0 ||
        s.wing.pontoonRise > transferPump::head + .01f || std::abs(s.wing.pontoonSpeed) > 3.f)
        return false;
    const auto &d = s.decks;
    const auto &w = s.wing;
    if (s.stars > starRoute.size() || (s.stars == starRoute.size() && !(s.state & stationBits::flightPathAccepted)) ||
        stationBits::pressure.get(s.state) > 9 || stationBits::tankA.get(s.state) > 5 ||
        (stationBits::latches.get(s.state) == 3 && !s.localDone(rooms::resonance)) || d.clock < 0 ||
        d.clock >= 7200.f || w.held < -1 || w.held >= int(w.bodies_.size()) || d.meters[sideRoom::lensMemory].a < 0 ||
        d.meters[sideRoom::lensMemory].a > 2 || d.meters[sideRoom::footfallCipher].a < 0 ||
        d.meters[sideRoom::footfallCipher].a > 3 || p.ladderDirection_ < -1 || p.ladderDirection_ > 1 ||
        (d.visited >> totalRooms) != 0 || (w.cleared >> wingRooms) != 0)
        return false;
    for (auto m : d.meters)
        if (m.a < 0 || m.a > 32 || m.b < -3 || m.b > 32 || m.c < 0 || m.c > 32)
            return false;
    s.beam = traceBench(s.pose);
    p.previousEyeBase_ = p.feet_ + Vec3{0, p.stairOffset_, 0};
    player = p;
    station = std::move(s);
    ending = seen;
    scene.floodLevel = flood;
    scene.windAngle = wind;
    scene.vaneAngle = vane;
    for (size_t i = 0; i < station.wing.bodies_.size(); ++i)
        station.wing.sync(scene, i);
    ++station.wing.revision;
    station.tick(scene, player.position(), 0);
    // Legacy saves can place the player inside the new stair structure or pump landing.
    const int room = room_at(player.position());
    if (version < 3 && (room == transferPump::lift_room || room == transferPump::dock_room)) {
        const Vec3 feet = player.position();
        const auto embedded = [&](std::size_t id) {
            if (id >= scene.firstActorBox)
                return false;
            const Box &b = scene.collision[id];
            return feet.x + .24f > b.lo.x && feet.x - .24f < b.hi.x && feet.z + .24f > b.lo.z &&
                   feet.z - .24f < b.hi.z && feet.y + 1.6f > b.lo.y + .02f && feet.y < b.hi.y - .025f;
        };
        if (std::ranges::any_of(scene.solids[room], embedded)) {
            const DeckRoom bay = deck_room(room);
            player.feet_ = room == transferPump::dock_room ? bay.center
                           : feet.y < floorY - 2.7f       ? elevator_position(room) + Vec3{-2.7f, 0, 0}
                                                          : bay.entrance + Vec3{1.12f, 0, -2.7f};
            player.vertical_ = player.stairOffset_ = 0;
            player.ladderDirection_ = 0;
            player.grounded_ = true;
            player.previousEyeBase_ = player.feet_;
            station.tick(scene, player.position(), 0);
        }
    }
    return true;
}

Checkpoint::Resume Checkpoint::load(Player &p, Station &s, Scene &sc, bool &ending) {
    if (file_.empty())
        return Resume::fresh;
    if (restore(file_, p, s, sc, ending))
        return Resume::loaded;
    auto backup = suffix(file_, L".bak");
    if (restore(backup, p, s, sc, ending)) {
        useBackup_ = true;
        return Resume::backup;
    }
    std::error_code ec;
    if (fs::exists(file_, ec) || fs::exists(backup, ec)) {
        preserveDamaged_ = true;
        return Resume::damaged;
    }
    return Resume::fresh;
}
