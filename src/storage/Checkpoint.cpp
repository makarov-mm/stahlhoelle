// The save slot: a checksummed text file that is replaced atomically, with the previous autosave kept as a backup.
#include "levels/Objectives.h"
#include "storage/Checkpoint.h"
#include "storage/Profile.h"

#include "game/Player.h"
#include "world/Scene.h"
#include "game/Station.h"
#ifdef _WIN32
#include "platform/windows/Window.h"

#include <shlobj.h> // needs <windows.h>, which Window.h provides

#pragma comment(lib, "shell32.lib")
#pragma comment(lib, "ole32.lib")
#else
#include <cerrno>
#include <cstdlib>
#include <fcntl.h>
#include <sys/file.h>
#include <unistd.h>
#endif

#include <algorithm>
#include <bitset>
#include <charconv>
#include <cmath>
#include <condition_variable>
#include <cstdint>
#include <format>
#include <fstream>
#include <iomanip>
#include <limits>
#include <locale>
#include <mutex>
#include <sstream>
#include <string>
#include <string_view>
#include <system_error>
#include <thread>
#include <type_traits>
#include <utility>

namespace fs = std::filesystem;

namespace {
constexpr int kVersion = 26; // Adds enemy poise and footsteps to the native v23 save format.
constexpr std::size_t kMaxSaveBytes = 8 * 1024 * 1024;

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

fs::path profile::directory(const fs::path &root) {
    const auto target = root / kFolder;
    const auto previous = root / kPreviousFolder;
    std::error_code ec;
    if (!fs::is_directory(previous, ec) || !fs::create_directory(target, ec))
        return target;

    // Only the process that created the new profile may seed it. Never overwrite either slot.
    for (const auto *name : {"base.sav", "base.sav.bak", "settings.cfg"}) {
        const auto source = previous / name;
        if (fs::is_regular_file(fs::symlink_status(source, ec)) && fs::file_size(source, ec) <= kMaxSaveBytes)
            fs::copy_file(source, target / name, fs::copy_options::skip_existing, ec);
    }
    return target;
}

fs::path Checkpoint::userDirectory() {
#ifndef _WIN32
    if (const char *overrideDir = std::getenv("STAHLHOELLE_SAVE_DIR"); overrideDir && *overrideDir)
        return overrideDir;
    if (const char *home = std::getenv("HOME"); home && *home)
        return profile::directory(fs::path(home) / "Library/Application Support");
    return {};
#else
    if (const DWORD size = GetEnvironmentVariableW(L"STAHLHOELLE_SAVE_DIR", nullptr, 0)) {
        std::wstring path(size, L'\0');
        DWORD n = GetEnvironmentVariableW(L"STAHLHOELLE_SAVE_DIR", path.data(), size);

        if (n && n < size) {
            path.resize(n);
            return {path};
        }
    }

    PWSTR dir = nullptr;

    if (FAILED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &dir)))
        return {};

    const fs::path root(dir);
    CoTaskMemFree(dir);
    return profile::directory(root);
#endif
}

bool Checkpoint::owned() const {
#ifdef _WIN32
    return lock_ != nullptr;
#else
    return lockFd_ >= 0;
#endif
}

bool Checkpoint::writable() const {
    return owned() && !preserveDamaged_;
}

bool Checkpoint::setAsideDamaged() {
    if (!preserveDamaged_)
        return true;
    if (!owned())
        return false;
    const auto backup = suffix(file_, L".bak");
    std::error_code ec;
    std::wstring ending = L".damaged";
    for (int n = 2; fs::exists(suffix(file_, ending.c_str()), ec) || fs::exists(suffix(backup, ending.c_str()), ec); ++n)
        ending = std::format(L".damaged-{}", n);
    for (const auto &file : {file_, backup}) {
        if (!fs::exists(file, ec))
            continue;
        fs::rename(file, suffix(file, ending.c_str()), ec);
        if (ec)
            return false;
    }
    preserveDamaged_ = useBackup_ = false;
    return true;
}

// Saving and loading walk the same list, so the two cannot drift apart. The level itself is rebuilt on start.
template <class Visit> void Checkpoint::fields(Visit &visit, Player &p, Station &s, LayoutVersion format, bool old) {
    visit(p.feet_.x, p.feet_.y, p.feet_.z, p.yaw_, p.pitch_, p.vertical_, p.grounded_, p.stairOffset_,
          p.ladderDirection_);
    // Each layout writes exactly as many visit bits as its original sector table.
    const auto visitSubset = [&]<std::size_t N>(std::bitset<N> visits) {
        for (std::size_t i = 0; i < N; ++i)
            visits[i] = s.visited[i];
        visit(visits);
        for (std::size_t i = 0; i < N; ++i)
            s.visited[i] = visits[i];
    };
    if (format >= LayoutVersion::Storeys)
        visit(s.visited);
    else if (format >= LayoutVersion::Compound)
        visitSubset(std::bitset<sector::groundCount>{});
    else
        visitSubset(std::bitset<sector::previousCount>{});
    auto weapon = static_cast<unsigned>(s.loadout.weapon);
    visit(s.loadout.health, s.loadout.armour, s.loadout.keys, weapon, s.protection, s.elapsed, s.score.shots,
          s.score.items, s.score.wounds);
    if (format >= LayoutVersion::Pumpworks) visit(s.pumpSeconds);
    if (format >= LayoutVersion::CastHouse) visit(s.pourProgress);
    s.loadout.weapon = static_cast<Weapon>(weapon);
    for (auto &value : s.loadout.ammo)
        visit(value);
    for (auto &value : s.loadout.owned)
        visit(value);
    for (std::size_t i = 0; i < (old ? authoredPickups.size() : pickupCapacity); ++i)
        visit(s.taken_[i]);
    for (std::size_t i = 0; i < (old ? authoredSpawns.size() : rosterSize(format)); ++i) {
        auto &enemy = s.garrison_.enemies_[i];
        bool dead = !Garrison::alive(enemy.mode);
        visit(dead);
        if (dead && Garrison::alive(enemy.mode))
            enemy.mode = Garrison::Mode::Dead;
    }
    const auto count = old ? authoredDoorCount : layoutDoorCount(format);
    for (std::size_t i = 0; i < count; ++i)
        visit(s.phase_[i]);
    for (std::size_t i = 0; i < count; ++i)
        visit(s.opening_[i]);
}

namespace {
template <class Visit, class T, class F> bool sequence(Visit &visit, std::vector<T> &v, std::size_t limit, F element) {
    auto count = v.size();
    visit(count);
    if (count > limit)
        return false;
    v.resize(count);
    for (auto &item : v)
        element(item);
    return true;
}
struct WorldImage {
    struct Platform {
        float offset, shift;
        Box box;
    };
    std::vector<Placement> placements;
    std::vector<Box> actors, panels;
    std::vector<Platform> platforms;
    gpu::vec4 terminal{};
    std::array<gpu::vec4, 8> ripples{};
    float clock{};
    unsigned head{};
    void capture(const Scene &sc) {
        placements = sc.placements;
        actors.assign(sc.collision.begin() + sc.firstMovingBox, sc.collision.end());
        for (auto id : sc.doorColliders)
            panels.push_back(sc.collision[id]);
        for (auto &l : sc.lifts)
            platforms.push_back({l.offset, l.shift, sc.collision[l.collider]});
        terminal = sc.activeTerminal;
        ripples = sc.ripples;
        clock = sc.rippleClock;
        head = sc.rippleHead;
    }
    template <class V> bool fields(V &v) {
        auto box = [&](Box &b) { v(b.lo, b.hi); };
        v(terminal, clock, head);
        for (auto &w : ripples)
            v(w);
        return sequence(v, placements, 16000,
                        [&](Placement &p) { v(p.shown, p.frame, p.room, p.origin, p.x, p.y, p.z); }) &&
               sequence(v, actors, rosterSize(LayoutVersion::Strongholds), box) && sequence(v, panels, doorCapacity, box) &&
               sequence(v, platforms, 500, [&](Platform &l) {
                   v(l.offset, l.shift);
                   box(l.box);
               });
    }
    bool apply(Scene &sc) const {
        if (sc.placements.size() != placements.size() || sc.collision.size() - sc.firstMovingBox != actors.size() ||
            sc.lifts.size() != platforms.size() || panels.size() != doors.size())
            return false;
        for (auto &p : placements)
            if (p.room < -1 || p.room >= std::ssize(sectors))
                return false;
        sc.placements = placements;
        ++sc.revision;
        std::ranges::copy(actors, sc.collision.begin() + sc.firstMovingBox);
        for (std::size_t i = 0; i < panels.size(); ++i)
            sc.collision[sc.doorColliders[i]] = panels[i];
        for (std::size_t i = 0; i < platforms.size(); ++i) {
            auto &l = sc.lifts[i];
            l.offset = platforms[i].offset;
            l.shift = platforms[i].shift;
            l.stepX = l.delta = 0;
            sc.collision[l.collider] = platforms[i].box;
        }
        sc.activeTerminal = terminal;
        sc.ripples = ripples;
        sc.rippleClock = clock;
        sc.rippleHead = head;
        return true;
    }
};
// Keep the text format independent of compiler padding and native enum representations.
template <class IO, class T> void component(IO &io, T &value) {
    using V = std::remove_cvref_t<T>;
    if constexpr (std::is_same_v<V, Vec3>) {
        io(value.x);
        io(value.y);
        io(value.z);
    } else if constexpr (std::is_same_v<V, gpu::vec4>) {
        io(value.x);
        io(value.y);
        io(value.z);
        io(value.w);
    } else if constexpr (std::is_enum_v<V>) {
        auto n = static_cast<unsigned>(value);
        io(n);
        value = static_cast<V>(n);
    } else
        io(value);
}
} // namespace
template <class Visit> bool Checkpoint::simulation(Visit &v, Player &p, Station &s, LayoutVersion format) {
    v(p.punch_, p.poolWading_, p.previousEyeBase_, s.feet_, s.beamFrom_, s.beamEnd_, s.marks_, s.shots_, s.flashHead_,
      s.packHead_, s.sinceShot_, s.spin_, s.speed_, s.scald_, s.spare_, s.briefed_, s.placed_, s.messageLife_, s.recoil,
      s.message, s.fade, s.dead, s.complete);
    const auto panelCount = layoutDoorCount(format);
    for (auto &phase : std::span(s.lift).first(panelCount))
        v(phase);
    for (auto &rounds : s.remaining_)
        v(rounds);
    for (auto &e : s.garrison_.enemies_) {
        v(e.mode, e.position, e.yaw, e.picture, e.placed, e.outbound, e.moving, e.aware, e.clock, e.rest, e.cooldown,
          e.replan, e.health, e.struck, e.strikes);
        if (e.mode > Garrison::Mode::Traverse || !sequence(v, e.way, 16000, [&](Vec3 &at) { v(at); }))
            return false;
    }
    for (auto &b : s.garrison_.projectiles_) {
        v(b.position, b.velocity, b.life, b.damage, b.grenade, b.owner);
        if (b.owner >= Kind::Count)
            return false;
    }
    for (auto &m : s.missiles_)
        v(m.position, m.velocity, m.life, m.trail, m.grenade);
    for (auto &b : s.packs_) {
        v(b.at, b.kind, b.lies);
        if (b.kind >= Kind::Count)
            return false;
    }
    for (auto &f : s.flashes_)
        v(f.at, f.rgb, f.life, f.span);
    if (!sequence(v, s.detonations_, 2048, [&](Vec3 &at) { v(at); }) ||
        !sequence(v, s.trodden_, rosterSize(format), [&](Vec3 &at) { v(at); }))
        return false;
    if (!sequence(v, s.props_.items_, 4000, [&](auto &item) {
            auto &b = item.body;
            v(item.y, item.fall, item.health, item.fuse, item.gone, b.p.x, b.p.z, b.v.x, b.v.z, b.angle, b.w,
              b.sleepTimer, b.sleeping);
        }))
        return false;
    if (!sequence(v, s.props_.shards, 4000, [&](auto &shard) { v(shard.first, shard.second); }))
        return false;
    auto &cache = s.props_.world_.warm_;
    using Entry = std::pair<std::uint64_t, physics::ContactWorld::Warm>;
    std::vector<Entry> contacts(cache.begin(), cache.end());
    std::ranges::sort(contacts, {}, &Entry::first);
    if (!sequence(v, contacts, 20000, [&](Entry &entry) {
            auto &[id, w] = entry;
            v(id, w.normal.x, w.normal.z);
            for (auto &impulse : w.impulses)
                v(impulse.x, impulse.z);
        }))
        return false;
    cache.clear();
    cache.insert(contacts.begin(), contacts.end());
    auto &e = s.effects_;
    v(e.stainHead_, e.dropHead_, e.steps_, e.tread_, e.stride_, e.puffHead_, e.sparkHead_, e.chunkHead_, e.seed_);
    for (auto &d : e.stains_)
        v(d.point, d.normal, d.prop, d.size, d.print, d.collider, d.surfaceOrigin, d.heading);
    for (auto &d : e.drops_)
        v(d.at, d.velocity, d.life);
    for (auto &d : e.sparks_)
        v(d.at, d.velocity, d.life);
    for (auto &d : e.puffs_)
        v(d.at, d.velocity, d.age, d.life, d.size, d.growth, d.from, d.to);
    for (auto &d : e.chunks_)
        v(d.at, d.velocity, d.life, d.turn, d.spin, d.frame);
    return true;
}

struct Checkpoint::Snapshot {
    unsigned seed = campaignSeed;
    Difficulty skill = difficulty;
    LayoutVersion format = currentLayout;
    std::vector<unsigned> rolls = campaignRolls;
    Player player;
    Station station;
    WorldImage world;

    Snapshot(const Player &p, const Station &s) : player(p), station(s) {
        world.capture(*s.props_.scene_);
        station.props_.scene_ = nullptr;
    }
};

struct Checkpoint::Writer {
    std::mutex mutex;
    std::condition_variable changed;
    std::unique_ptr<Snapshot> current, queued;
    std::optional<bool> result;
    bool stopping{};
    std::thread thread;

    explicit Writer(Checkpoint &slot) : thread([this, &slot] {
        std::unique_lock lock(mutex);
        for (;;) {
            changed.wait(lock, [&] { return current || stopping; });
            if (!current)
                return;
            auto &snapshot = *current;
            lock.unlock();
            bool ok = false;
            try {
                ok = slot.writeSnapshot(snapshot);
            } catch (const std::exception &) {
                // Surface encoding and disk failures through the normal save warning.
            }
            lock.lock();
            result = ok;
            auto completed = std::move(current);
            current = std::move(queued);
            lock.unlock();
            changed.notify_all();
            completed.reset();
            lock.lock();
        }
    }) {}

    ~Writer() {
        {
            std::lock_guard lock(mutex);
            stopping = true;
        }
        changed.notify_one();
        thread.join();
    }
};

Checkpoint::Checkpoint(const fs::path &dir, Rebuild rebuild) : rebuild_(std::move(rebuild)) {
    if (dir.empty())
        return;
    file_ = dir / L"base.sav";
    std::error_code ec;
    fs::create_directories(dir, ec);
    if (ec)
        return;
    // Held without sharing for as long as this instance lives: a second copy of the game cannot open it.
#ifdef _WIN32
    HANDLE handle = CreateFileW((dir / L"base.lock").c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS,
                                FILE_ATTRIBUTE_NORMAL, nullptr);
    if (handle != INVALID_HANDLE_VALUE)
        lock_ = handle;
#else
    lockFd_ = ::open((dir / "base.lock").c_str(), O_CREAT | O_WRONLY | O_CLOEXEC, 0600);
    if (lockFd_ >= 0 && flock(lockFd_, LOCK_EX | LOCK_NB) != 0) {
        ::close(lockFd_);
        lockFd_ = -1;
    }
#endif
}

Checkpoint::~Checkpoint() {
    writer_.reset(); // Drain the writer before releasing the slot lock.
#ifdef _WIN32
    if (lock_)
        CloseHandle(lock_);
#else
    if (lockFd_ >= 0) ::close(lockFd_);
#endif
}

bool Checkpoint::requestSave(const Player &p, const Station &s) {
    if (s.match || !writable() || !s.props_.scene_)
        return false;
    auto snapshot = std::make_unique<Snapshot>(p, s);
    if (!writer_) {
        try {
            writer_ = std::make_unique<Writer>(*this);
        } catch (const std::system_error &) {
            return false;
        }
    }
    {
        std::lock_guard lock(writer_->mutex);
        auto &target = writer_->current ? writer_->queued : writer_->current;
        target.swap(snapshot);
    }
    writer_->changed.notify_one();
    return true;
}

std::optional<bool> Checkpoint::pollSave() {
    if (!writer_)
        return {};
    std::lock_guard lock(writer_->mutex);
    return std::exchange(writer_->result, std::nullopt);
}

bool Checkpoint::finishSaves() {
    if (!writer_)
        return true;
    std::unique_lock lock(writer_->mutex);
    writer_->changed.wait(lock, [&] { return !writer_->current; });
    return std::exchange(writer_->result, std::nullopt).value_or(true);
}

bool Checkpoint::save(Player &p, Station &s) {
    return requestSave(p, s) && finishSaves();
}

bool Checkpoint::writeSnapshot(Snapshot &snapshot) {
    std::ostringstream values;
    values.imbue(std::locale::classic());
    values << std::setprecision(std::numeric_limits<double>::max_digits10);
    bool finite = true;
    const auto put = [&](const auto &v) {
        if constexpr (std::is_floating_point_v<std::remove_cvref_t<decltype(v)>>) {
            finite &= std::isfinite(v);
            // A velocity that has decayed into the subnormal range is rest; not every runtime reads such text back.
            values << (std::fpclassify(v) == FP_SUBNORMAL ? 0 : v) << ' ';
        } else if constexpr (std::is_same_v<std::remove_cvref_t<decltype(v)>, std::string>)
            values << std::quoted(v) << ' ';
        else
            values << v << ' ';
    };
    const auto write = [&](auto &...v) { (component(put, v), ...); };
    write(snapshot.seed, snapshot.skill, snapshot.format);
    if (!sequence(write, snapshot.rolls, 16000, [&](unsigned &n) { write(n); }))
        return false;
    fields(write, snapshot.player, snapshot.station, snapshot.format);
    if (!simulation(write, snapshot.player, snapshot.station, snapshot.format) || !snapshot.world.fields(write))
        return false;
    const auto &s = snapshot.station;
    if (s.brokenLights_ || s.openPods_)
        values << "FX1 " << s.brokenLights_ << ' ' << s.openPods_ << ' ';
    // Keep the fixed simulation record readable for saves predating acid effects.
    const auto &effects = s.effects_;
    std::bitset<kStains> stains;
    std::bitset<kDrops> drops;
    for (unsigned i = 0; i < kStains; ++i)
        stains[i] = effects.stains_[i].fluid == WoundFluid::Acid;
    for (unsigned i = 0; i < kDrops; ++i)
        drops[i] = effects.drops_[i].life > 0 && effects.drops_[i].fluid == WoundFluid::Acid;
    const bool tread = effects.tread_ > 0 && effects.treadFluid_ == WoundFluid::Acid;
    if (stains.any() || drops.any() || tread)
        values << "ACID1 " << stains.to_ullong() << ' ' << drops.to_ullong() << ' ' << tread << ' ';
    if (const auto specimens = s.garrison_.activeSpecimens(); !specimens.empty()) {
        values << "POD2 " << specimens.size() << ' ';
        for (const auto &sp : specimens) {
            put(sp.slot);
            put(sp.variant);
            put(sp.leap);
            put(sp.leapFrom.x);
            put(sp.leapFrom.y);
            put(sp.leapFrom.z);
        }
    }
    // Keep the v23 record intact for campaigns resumed from older layouts.
    values << "POISE1 ";
    for (const auto &enemy : s.garrison_.enemies_)
        write(enemy.shaken, enemy.braced, enemy.tread);
    // "nan" and "inf" do not load: a simulation that has blown up must not replace a good save.
    if (!finite)
        return false;
    const auto data = std::move(values).str();
    const std::string bytes = std::format("{} {} {}\n{}", profile::kSignature, kVersion, checksum(data), data);
    auto tmp = suffix(file_, L".tmp"), backup = suffix(file_, L".bak");
#ifdef _WIN32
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
#else
    int fd = ::open(tmp.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC, 0600);
    if (fd < 0) return false;
    size_t written = 0;
    while (written < bytes.size()) {
        auto n = ::write(fd, bytes.data() + written, bytes.size() - written);
        if (n < 0 && errno == EINTR) continue;
        if (n <= 0) break;
        written += static_cast<size_t>(n);
    }
    bool ok = written == bytes.size() && ::fsync(fd) == 0;
    if (::close(fd) != 0) ok = false;
    if (ok && !useBackup_) {
        // Link the last complete generation before replacing either visible name.
        const auto pending = suffix(backup, L".tmp");
        ::unlink(pending.c_str());
        if (::link(file_.c_str(), pending.c_str()) == 0) {
            ok = ::rename(pending.c_str(), backup.c_str()) == 0;
            if (!ok) ::unlink(pending.c_str());
        } else ok = errno == ENOENT;
    }
    if (ok) ok = ::rename(tmp.c_str(), file_.c_str()) == 0;
#endif
    if (ok)
        useBackup_ = false;
    else {
        std::error_code ignored;
        fs::remove(tmp, ignored);
    }
    return ok;
}

bool Checkpoint::restore(const fs::path &file, Player &player, Station &station, Scene &scene) {
    std::error_code ec;
    auto size = fs::file_size(file, ec);
    if (ec || !size || size > kMaxSaveBytes)
        return false;
    std::ifstream in(file, std::ios::binary);
    std::string bytes(size, '\0');
    if (!in.read(bytes.data(), std::streamsize(size)))
        return false;
    auto split = bytes.find('\n');
    if (split == bytes.npos)
        return false;
    const std::string payload = bytes.substr(split + 1);
    const auto header = std::string_view{bytes}.substr(0, split);
    const auto signature = header.substr(0, header.find(' '));
    if ((signature != profile::kSignature && signature != profile::kPreviousSignature) || header.size() <= signature.size())
        return false;
    const auto fieldsText = header.substr(signature.size() + 1);
    int version = 0;
    const auto parsed = std::from_chars(fieldsText.data(), fieldsText.data() + fieldsText.size(), version);
    if (parsed.ec != std::errc{} || version < 7 || (version > 23 && version != kVersion) ||
        fieldsText != std::format("{} {}", version, checksum(payload)))
        return false;
    const bool legacy = version == 7;
    const bool version8 = version == 8;
    std::istringstream values(payload);
    values.imbue(std::locale::classic());
    // Everything is read and checked on copies: a rejected file leaves the running game untouched.
    Player p;
    Station s;
    bool valid = true;
    auto scalar = [&](auto &v) {
        if constexpr (std::is_same_v<std::remove_cvref_t<decltype(v)>, std::string>)
            values >> std::quoted(v);
        else
            values >> v;
        if constexpr (std::is_floating_point_v<std::remove_reference_t<decltype(v)>>)
            valid &= std::isfinite(v) && std::abs(v) < 1.e9;
    };
    auto read = [&](auto &...v) { (component(scalar, v), ...); };
    unsigned savedSeed = 0;
    Difficulty savedSkill = Difficulty::Normal;
    std::vector<unsigned> layout;
    WorldImage image;
    const bool full = !legacy && !version8;
    LayoutVersion format = LayoutVersion::Wings;
    if (full) {
        read(savedSeed, savedSkill);
        if (version > 9)
            read(format);
        // Save v19 kept the v18 generator. Saves 20 through 23 lead the layout by one.
        const auto newestFormat = static_cast<LayoutVersion>(version >= 19 ? version - 1 : version);
        if (format < LayoutVersion::Wings || format > newestFormat || format > kLatestLayout)
            return false;
        if (savedSkill > Difficulty::Hell || !sequence(read, layout, 16000, [&](unsigned &n) { read(n); }) ||
            layout.empty())
            return false;
    }
    s.garrison_.enemies_.resize(rosterSize(format));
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
    } else {
        fields(read, p, s, format, version8);
        if (full && (!simulation(read, p, s, format) || !image.fields(read)))
            return false;
    }
    if (!values || !valid)
        return false;
    values >> std::ws;
    bool seenPoise = false, seenFx = false, seenPod = false, seenAcid = false;
    std::vector<Garrison::SavedSpecimen> pendingSpecimens;
    while (full && !values.eof()) {
        std::string tag;
        if (!(values >> tag))
            return false;
        if (tag == "POISE1" && version >= 26 && !std::exchange(seenPoise, true)) {
            for (auto &enemy : s.garrison_.enemies_) {
                read(enemy.shaken, enemy.braced, enemy.tread);
                if (!values || !valid || enemy.shaken < 0 || enemy.braced < 0 || enemy.tread < 0)
                    return false;
            }
        } else if (tag == "FX1" && !std::exchange(seenFx, true)) {
            if (!(values >> s.brokenLights_ >> s.openPods_) || (s.brokenLights_ >> kLevels) != 0)
                return false;
        } else if (tag == "ACID1" && !std::exchange(seenAcid, true)) {
            static_assert(kStains <= 64 && kDrops <= 32);
            std::uint64_t stains{};
            std::uint32_t drops{};
            bool tread{};
            if (!(values >> stains >> drops >> tread))
                return false;
            const auto fluid = [](bool acid) { return acid ? WoundFluid::Acid : WoundFluid::Blood; };
            for (unsigned i = 0; i < kStains; ++i)
                s.effects_.stains_[i].fluid = fluid((stains >> i) & 1u);
            for (unsigned i = 0; i < kDrops; ++i)
                s.effects_.drops_[i].fluid = fluid((drops >> i) & 1u);
            s.effects_.treadFluid_ = fluid(tread);
        } else if (tag == "POD1" && !std::exchange(seenPod, true)) {
            int pod0 = -1, pod1 = -1;
            float leap0 = 0.f, leap1 = 0.f;
            if (!(values >> pod0 >> leap0 >> pod1 >> leap1) || !std::isfinite(leap0) || !std::isfinite(leap1) ||
                pod0 < -1 || pod1 < -1 || (pod0 >= 0 && pod0 == pod1))
                return false;
            if (pod0 >= 0)
                pendingSpecimens.push_back({pod0, 1u, leap0, {-12.225f, 1.28f, 13.05f}});
            if (pod1 >= 0)
                pendingSpecimens.push_back({pod1, 2u, leap1, {-12.225f, 1.28f, 10.95f}});
        } else if (tag == "POD2" && !std::exchange(seenPod, true)) {
            std::size_t count = 0;
            // Roaming specimens also use POD2 slots, independently of the open-pod bitmask.
            if (!(values >> count) || count == 0 || count > rosterSize(format))
                return false;
            pendingSpecimens.reserve(count);
            for (std::size_t k = 0; k < count; ++k) {
                Garrison::SavedSpecimen sp;
                if (!(values >> sp.slot >> sp.variant >> sp.leap >> sp.leapFrom.x >> sp.leapFrom.y >> sp.leapFrom.z) ||
                    !std::isfinite(sp.leap) || !std::isfinite(sp.leapFrom.x) || !std::isfinite(sp.leapFrom.y) ||
                    !std::isfinite(sp.leapFrom.z))
                    return false;
                pendingSpecimens.push_back(sp);
            }
        } else
            return false;
        values >> std::ws;
    }
    if (!values.eof() || (version >= 26 && !seenPoise))
        return false;
    if (p.ladderDirection_ < -1 || p.ladderDirection_ > 1 || s.loadout.weapon >= Weapon::Count ||
        !s.loadout.owned[static_cast<std::size_t>(s.loadout.weapon)] || s.loadout.armour < 0 ||
        s.loadout.armour > kArmourSuit || (s.loadout.keys >> kLevels) != 0 || s.elapsed < 0 || s.pumpSeconds < 0 || s.pumpSeconds > Station::pumpCycle || s.pourProgress<0 || s.pourProgress>1 ||
        !s.loadout.owned[static_cast<std::size_t>(Weapon::Axe)] || s.loadout.health <= 0 ||
        s.loadout.health > kMaxHealth || s.protection < 0 || s.protection > 30 ||
        std::ranges::any_of(s.phase_, [](float phase) { return phase < 0 || phase > 1; }))
        return false;
    for (std::size_t i = 0; i < supplies.size(); ++i)
        if (s.loadout.ammo[i] < 0 || s.loadout.ammo[i] > supplies[i].most)
            return false;
    if (full) {
        const auto applyImage = [&] {
            return (scene.pods.size() >= Scene::kMaxPods || (s.openPods_ >> scene.pods.size()) == 0) &&
                   s.garrison_.restoreSpecimens(pendingSpecimens) && s.props_.items_.size() == scene.props.size() &&
                   image.apply(scene);
        };
        if (format == currentLayout && savedSeed == campaignSeed && savedSkill == difficulty && layout == campaignRolls) {
            if (!applyImage())
                return false;
        } else {
            if (!rebuild_)
                return false;
            // A well-formed file can still reference objects absent from its regenerated map.
            // Keep the live simulation resumable if this slot and its backup both fail.
            const auto oldSeed = campaignSeed;
            const auto oldSkill = difficulty;
            const auto oldLayout = currentLayout;
            const auto oldRolls = campaignRolls;
            WorldImage previous;
            previous.capture(scene);
            const auto oldFlashes = scene.flashes;
            const float oldDepth = scene.pump.depth;
            const float oldPour = scene.casting.depth;
            const float oldMachineTime = scene.machineTime;
            bool applied = false;
            try {
                rebuild_(savedSeed, savedSkill, layout, format, p.position());
                applied = applyImage();
            } catch (const std::logic_error &) {
                // Inconsistent generation decisions in the candidate slot.
            }
            if (!applied) {
                rebuild_(oldSeed, oldSkill, oldRolls, oldLayout, player.position());
                if (!previous.apply(scene))
                    throw std::logic_error("Could not reconstruct the active campaign");
                scene.flashes = oldFlashes;
                scene.machineTime = oldMachineTime;
                scene.setPumpDepth(oldDepth);
                scene.setPour(oldPour);
                return false;
            }
        }
        auto saved = std::exchange(s.props_.items_, {});
        s.props_.prepare(scene);
        for (std::size_t i = 0; i < saved.size(); ++i) {
            auto &item = saved[i];
            if (scene.props[i].retiredMineral()) {
                item.gone = true;
                scene.placements[scene.slots.props + i].shown = false;
            }
            auto body = s.props_.items_[i].body;
            body.p = item.body.p;
            body.v = item.body.v;
            body.w = item.body.w;
            body.angle = item.body.angle;
            body.sleepTimer = item.body.sleepTimer;
            body.sleeping = item.body.sleeping;
            item.body = body;
        }
        s.props_.items_ = std::move(saved);
        scene.flashes.clear();
        scene.brokenLights = s.brokenLights_;
        scene.openPods = s.openPods_;
        scene.cableAngle = 0;
        scene.machineTime = s.elapsed;
        scene.setPumpDepth(s.pumpDepth());
        scene.setPour(s.pourProgress);
        ++scene.revision;
        station = std::move(s);
        player = p;
        return true;
    }
    // These formats have no world image. Start with clean actors, lifts and effects.
    if (rebuild_)
        rebuild_(0, Difficulty::Normal, {}, LayoutVersion::Wings, p.position());
    else if (difficulty != Difficulty::Normal || campaignSeed != 0 || currentLayout != LayoutVersion::Wings)
        return false;
    if (legacy) {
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
    }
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
    if (!home.contains(feet.x, feet.z) || feet.y < home.base - 3 || feet.y > home.roof ||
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
    // Loading must wait for a stable file, but the UI owns the completion notification.
    if (writer_) {
        std::unique_lock lock(writer_->mutex);
        writer_->changed.wait(lock, [&] { return !writer_->current; });
    }
    if (file_.empty())
        return Resume::fresh;
    if (restore(file_, p, s, sc)) {
        preserveDamaged_ = useBackup_ = false;
        return Resume::loaded;
    }
    auto backup = suffix(file_, L".bak");
    if (restore(backup, p, s, sc)) {
        useBackup_ = true;
        preserveDamaged_ = false;
        return Resume::backup;
    }
    std::error_code ec;
    if (fs::exists(file_, ec) || fs::exists(backup, ec)) {
        preserveDamaged_ = true;
        return Resume::damaged;
    }
    return Resume::fresh;
}
