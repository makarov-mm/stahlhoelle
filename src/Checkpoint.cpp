// The save slot: a checksummed text file that is replaced atomically, with the previous autosave kept as a backup.
#include "Checkpoint.h"

#include "Player.h"
#include "Scene.h"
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
constexpr int kVersion = 8; // of the field list in Checkpoint::fields
constexpr std::size_t max_save_bytes = 64 * 1024;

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
} // namespace

fs::path Checkpoint::user_directory() {
    if (const DWORD size = GetEnvironmentVariableW(L"VERHAENGNIS_SAVE_DIR", nullptr, 0)) {
        std::wstring path(size, L'\0');
        DWORD n = GetEnvironmentVariableW(L"VERHAENGNIS_SAVE_DIR", path.data(), size);

        if (n && n < size) {
            path.resize(n);
            return {path};
        }
    }

    PWSTR dir = nullptr;

    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &dir)))
        return {};

    fs::path result = fs::path(dir) / L"Verhaengnis";
    CoTaskMemFree(dir);
    return result;
}

Checkpoint::Checkpoint(const fs::path &dir) {
    if (dir.empty())
        return;
    file_ = dir / L"base.sav";
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec)
        return;
    // Held without sharing for as long as this instance lives: a second copy of the game cannot open it.
    HANDLE handle = CreateFileW((dir / L"base.lock").c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle != INVALID_HANDLE_VALUE)
        lock_ = handle;
}

Checkpoint::~Checkpoint() {
    if (lock_)
        CloseHandle(lock_);
}

bool Checkpoint::writable() const { return lock_ && !preserveDamaged_; }

// Saving and loading walk the same list, so the two cannot drift apart. The level itself is rebuilt on start.
template <class Visit> void Checkpoint::fields(Visit &visit, Player &p, Station &s) {
    visit(p.feet_.x, p.feet_.y, p.feet_.z, p.yaw_, p.pitch_, p.vertical_, p.grounded_, p.stairOffset_,
          p.ladderDirection_, s.visited);
    auto weapon = static_cast<unsigned>(s.loadout.weapon);
    visit(s.loadout.health, s.loadout.armour, s.loadout.keys, weapon, s.protection, s.elapsed, s.score.shots,
          s.score.items, s.score.wounds);
    s.loadout.weapon = static_cast<Weapon>(weapon);
    for (auto &value : s.loadout.ammo)
        visit(value);
    for (auto &value : s.loadout.owned)
        visit(value);
    for (auto &value : s.taken_)
        visit(value);
    for (auto &enemy : s.garrison_.enemies_) {
        bool dead = !Garrison::alive(enemy.mode);
        visit(dead);
        if (dead && Garrison::alive(enemy.mode))
            enemy.mode = Garrison::Mode::Dead;
    }
    for (auto &phase : s.phase_)
        visit(phase);
    for (auto &opening : s.opening_)
        visit(opening);
}

bool Checkpoint::save(Player &p, Station &s) {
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
    fields(write, p, s);
    // "nan" and "inf" do not load: a simulation that has blown up must not replace a good save.
    if (!finite)
        return false;
    const auto data = values.str();
    const std::string bytes = std::format("VERHAENGNIS {} {}\n{}", kVersion, checksum(data), data);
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

bool Checkpoint::restore(const fs::path &file, Player &player, Station &station, Scene &scene) {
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
    // Header: "VERHAENGNIS <version> <checksum of the rest>".
    const std::string payload = bytes.substr(split + 1);
    const auto header = std::string_view{bytes}.substr(0, split);
    const auto sum = checksum(payload);
    const bool legacy = header == std::format("VERHAENGNIS 7 {}", sum);
    if (!legacy && header != std::format("VERHAENGNIS {} {}", kVersion, sum))
        return false;
    std::istringstream values(payload);
    values.imbue(std::locale::classic());
    // Everything is read and checked on copies: a rejected file leaves the running game untouched.
    Player p;
    Station s;
    bool valid = true;
    auto scalar = [&](auto &v) {
        values >> v;
        if constexpr (std::is_floating_point_v<std::remove_reference_t<decltype(v)>>)
            valid &= std::isfinite(v) && std::abs(v) < 1.e9;
    };
    auto read = [&](auto &...v) { (scalar(v), ...); };
    if (legacy) {
        // Version 7 stored the original 52 sectors and 53 doors. Keep its checkpoint usable.
        std::uint64_t visits{};
        read(p.feet_.x, p.feet_.y, p.feet_.z, p.yaw_, p.pitch_, p.vertical_, p.grounded_, p.stairOffset_,
             p.ladderDirection_, visits);
        s.visited = SectorSet{visits};
        for (std::size_t i = 0; i < 53; ++i)
            read(s.phase_[i]);
        for (std::size_t i = 0; i < 53; ++i)
            read(s.opening_[i]);
        s.loadout.owned[static_cast<std::size_t>(Weapon::Shotgun)] = true;
        s.loadout.weapon = Weapon::Shotgun;
        s.loadout.rounds(Ammo::Shells) = 25;
        const int room = sectorAt(p.feet_);
        const int stage = sectors[room].level;
        // A legacy save inside a keyed wing must still be able to leave it.
        SectorSet reachable;
        reachable.set(sectorAt(kArrivals[stage].feet));
        for (auto last = SectorSet{}; last != reachable;) {
            last = reachable;
            for (std::size_t i = 0; i < doors.size(); ++i)
                if (!kLocks[stage].doors[i] && (reachable[doors[i].a] || reachable[doors[i].b]))
                    reachable.set(doors[i].a).set(doors[i].b);
        }
        if (!reachable[room])
            s.loadout.keys |= 1u << stage;
    } else {
        fields(read, p, s);
    }
    if (!values || !valid)
        return false;
    values >> std::ws;
    if (!values.eof())
        return false;
    if (p.ladderDirection_ < -1 || p.ladderDirection_ > 1 || s.loadout.weapon >= Weapon::Count ||
        !s.loadout.owned[static_cast<std::size_t>(s.loadout.weapon)] || s.loadout.armour < 0 ||
        s.loadout.armour > kArmourSuit || (s.loadout.keys >> kLevels) != 0 || s.elapsed < 0 ||
        !s.loadout.owned[static_cast<std::size_t>(Weapon::Axe)] || s.loadout.health <= 0 ||
        s.loadout.health > kMaxHealth || s.protection < 0 || s.protection > 30 ||
        std::ranges::any_of(s.phase_, [](float phase) { return phase < 0 || phase > 1; }))
        return false;
    for (std::size_t i = 0; i < supplies.size(); ++i)
        if (s.loadout.ammo[i] < 0 || s.loadout.ammo[i] > supplies[i].most)
            return false;
    // Rebuilt geometry may invalidate a checkpoint. Fall back to the entrance of the same level.
    const Vec3 feet = p.feet_;
    const auto embedded = [&](std::size_t id) {
        const Box &b = scene.collision[id];
        return feet.x + .24f > b.lo.x && feet.x - .24f < b.hi.x && feet.z + .24f > b.lo.z && feet.z - .24f < b.hi.z &&
               feet.y + 1.6f > b.lo.y + .02f && feet.y < b.hi.y - .025f;
    };
    const Sector &home = sectors[static_cast<std::size_t>(sectorAt(feet))];
    station = s;
    station.tick(scene, feet, 0);
    if (!home.contains(feet.x, feet.z) || feet.y < floorY - 3 || feet.y > home.roof ||
        std::ranges::any_of(scene.solids[static_cast<std::size_t>(sectorAt(feet))], embedded)) {
        const auto &arrival = kArrivals[home.level];
        p.arrive(arrival.feet, arrival.yaw);
        station.tick(scene, p.feet_, 0);
    }
    p.previousEyeBase_ = p.feet_ + Vec3{0, p.stairOffset_, 0};
    player = p;
    return true;
}

Checkpoint::Resume Checkpoint::load(Player &p, Station &s, Scene &sc) {
    if (file_.empty())
        return Resume::fresh;
    if (restore(file_, p, s, sc))
        return Resume::loaded;
    auto backup = suffix(file_, L".bak");
    if (restore(backup, p, s, sc)) {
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
