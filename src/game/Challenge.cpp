#include "game/Challenge.h"
#include "game/Station.h"
#include "levels/Objectives.h"
#include "world/Scene.h"

#include <algorithm>
#include <chrono>
#include <cmath>
#include <format>
#include <random>

namespace {
constexpr unsigned kBossRounds = 5;
constexpr float kUseRange = 3.f;
constexpr std::array kPerks{"LIFE STEAL", "FAST RELOAD", "ARMOUR REGEN", "ARMOUR PLATE", "AMMO CRATE", "WARD"};
constexpr std::array kDailyRules{"NO MEDKITS", "DOUBLE ENEMY HEALTH", "QUICK RELOAD", "SLOW RELOAD"};
constexpr std::array kPrices{30u, 40u, 50u, 100u, 0u};

void supply(Loadout &kit) {
    for (std::size_t i = 0; i < supplies.size(); ++i)
        kit.ammo[i] = std::min(supplies[i].most, kit.ammo[i] + supplies[i].box);
}

std::string clockText(float time) {
    const auto seconds = static_cast<unsigned>(std::max(0.f, time));
    return std::format("{}:{:02}", seconds / 60, seconds % 60);
}

// Breadth-first traversal guarantees each marked threshold is reachable without campaign keys.
std::vector<Vec3> locks(int stage, const DoorSet &locked, std::size_t count) {
    std::vector<Vec3> points;
    std::vector<int> rooms{sectorAt(kArrivals[stage].feet)};
    for (std::size_t head = 0; head < rooms.size(); ++head) {
        for (std::size_t i = 0; i < doors.size(); ++i) {
            const Door &door = doors[i];
            if (locked[i] || (door.a != rooms[head] && door.b != rooms[head]))
                continue;
            const int next = door.a == rooms[head] ? door.b : door.a;
            if (sectors[next].level != stage || std::ranges::find(rooms, next) != rooms.end())
                continue;
            rooms.push_back(next);
            points.push_back({door.x, floorY, door.z});
            if (points.size() == count)
                return points;
        }
    }
    return points;
}
} // namespace

unsigned Challenge::today() {
    using namespace std::chrono;
    return static_cast<unsigned>(std::chrono::floor<days>(system_clock::now()).time_since_epoch().count());
}

int Challenge::dailyLevel(unsigned day) { return static_cast<int>((day * 2654435761u) % kLevels); }

std::string Challenge::dailyRule(unsigned day) { return kDailyRules[day % kDailyRules.size()]; }

void Challenge::begin(Station &s, Scene &scene, Modifier mod) {
    if (type == GameType::Daily) {
        stage = dailyLevel(seed);
        mod = Modifier::Standard;
        switch (seed % kDailyRules.size()) {
        case 0:
            s.noMedkits = true;
            break;
        case 1:
            s.setEnemyHealth(2);
            break;
        case 2:
            s.reloadFactor = .6f;
            break;
        case 3:
            s.reloadFactor = 1.4f;
            break;
        }
    }
    if (arena())
        return;
    if (mod == Modifier::Leech)
        leech_ = 1;
    if (mod == Modifier::FastHands)
        haste_ = 1;
    if (mod == Modifier::IronSkin)
        repair_ = 1;
    if (type != GameType::Daily)
        nextFloor(s);
    auto &kit = s.loadout;
    kit.owned[1] = true;
    kit.weapon = Weapon::Shotgun;
    kit.rounds(Ammo::Shells) = type == GameType::Blackout ? 10 : 30;
    if (waves()) {
        if (type == GameType::BossRush) {
            kit.owned.fill(true);
            kit.weapon = Weapon::SuperShotgun;
            supply(kit);
            supply(kit);
        }
        if (!s.startWave(scene, kArrivals[stage].feet, stage, wave, type == GameType::BossRush))
            end(false, "NO SAFE SPAWN");
    }
    if (field()) {
        s.fieldMission = true;
        s.blackout = type == GameType::Blackout;
        targets = locks(stage, s.lockedDoors(), s.blackout ? 3 : 8);
        if (targets.empty())
            end(false, "NO ACCESSIBLE LOCKS");
    }
}

void Challenge::nextFloor(Station &s) {
    previousKills_ = s.kills;
    s.reloadFactor = std::max(.45f, 1.f - float(haste_) * .15f);
    if (type == GameType::Expedition)
        s.setEnemyHealth(1.f + .12f * float(floor - 1));
}

void Challenge::end(bool won, std::string reason) {
    finished = true;
    victory = won;
    outcome = std::move(reason);
}

void Challenge::offerPerks() {
    std::array pool{Perk::Leech, Perk::Reload, Perk::Repair, Perk::Armour, Perk::Supply, Perk::Ward};
    std::mt19937 rng(seed ^ (floor * 37u));
    std::shuffle(pool.begin(), pool.end(), rng);
    std::copy_n(pool.begin(), choices.size(), choices.begin());
}

void Challenge::update(Station &s, float dt) {
    if (!active() || arena() || finished || between)
        return;
    const unsigned delta = s.kills - previousKills_;
    previousKills_ = s.kills;
    kills += delta;
    if (s.dead) {
        if (s.fade >= 1)
            end(false, "YOU FELL");
        return;
    }
    if (!s.complete)
        seconds += dt;
    if (leech_ && delta)
        s.loadout.health = std::min(100.f, s.loadout.health + float(leech_ * 3 * delta));
    if (repair_ && (bonusTime_ += dt) >= 1) {
        bonusTime_ -= 1;
        s.loadout.armour = std::min(100.f, s.loadout.armour + float(repair_));
    }
    if (type == GameType::Blackout) {
        charge = std::clamp(charge + (light ? -1.6f : 3.2f) * dt, 0.f, 100.f);
        if (charge <= 0)
            light = false;
        s.setVisibility(light ? 1.f : .32f);
    }
    if (type == GameType::Extraction) {
        if (seconds >= extractionLimit)
            end(false, "LOCKDOWN");
        if (lockdown())
            s.setVisibility(2.f);
    }
    if (waves() && s.remaining() == 0) {
        cleared = wave;
        credits += 30 + 10 * wave;
        if (type == GameType::BossRush && wave == kBossRounds)
            end(true, "BOSSES DEFEATED");
        else
            between = true;
    }
    if (s.complete && s.fade >= 1) {
        if (type == GameType::Daily)
            end(true, "DAILY COMPLETE");
        if (type == GameType::Expedition) {
            cleared = floor;
            between = true;
            offerPerks();
        }
    }
}

Vec3 Challenge::target(Vec3 feet) const {
    const Vec3 exit = kArrivals[stage].feet;
    if (relay >= targets.size() || (loot && length(feet - exit) <= kUseRange))
        return exit;
    return targets[relay];
}

bool Challenge::interact(Vec3 feet) {
    if (!field() || finished)
        return false;
    const bool home = length(feet - kArrivals[stage].feet) <= kUseRange;
    if (home && (loot || relay == targets.size())) {
        end(true, "EVACUATED");
    } else if (relay < targets.size() && length(feet - targets[relay]) <= kUseRange) {
        ++relay;
        if (type == GameType::Extraction)
            loot += 100 * relay;
        else
            charge = 100;
    } else if (type == GameType::Blackout && charge >= 5)
        light = !light;
    else
        return false;
    return true;
}

std::string Challenge::hint(Vec3 feet) const {
    if (!field())
        return {};
    const int distance = int(std::ceil(length(target(feet) - feet)));
    const int home = int(std::ceil(length(kArrivals[stage].feet - feet)));
    if (relay >= targets.size() || (loot && home <= 3))
        return home <= 3 ? "E - EVACUATE" : std::format("RETURN TO ENTRY  {} M", home);
    if (distance <= 3)
        return type == GameType::Blackout ? "E - POWER RELAY" : "E - SECURE SAMPLE";
    if (type == GameType::Blackout)
        return std::format("RELAY {} M   E - LIGHT", distance);
    if (lockdown() && loot)
        return std::format("LOCKDOWN - EXIT {} M", home);
    return std::format("SAMPLE {} M   EXIT {} M", distance, home);
}

std::string Challenge::status(const Station &s) const {
    switch (type) {
    case GameType::Survival:
        return std::format("WAVE {}{}  {} LEFT  {} CR", wave, wave % 5 ? "" : " BOSS", s.remaining(), credits);
    case GameType::BossRush:
        return std::format("BOSS {} OF {}   {}%  {}  {}", wave, kBossRounds, int(std::ceil(s.bossHealth() * 100)),
                           s.bossHealth() > .5f ? "PHASE 1"
                           : s.bossHealth() > 0 ? "RAGE"
                                                : "ESCORT",
                           clockText(seconds));
    case GameType::Expedition:
        return std::format("FLOOR {}   {} KILLS", floor, kills);
    case GameType::Daily:
        return std::format("DAILY  {}   {}", dailyRule(seed), clockText(seconds));
    case GameType::Blackout:
        return std::format("POWER {} OF {}   LIGHT {}%", relay, targets.size(), int(charge));
    case GameType::Extraction:
        return std::format("LOOT {}   LOCKDOWN {}", loot, clockText(extractionLimit - seconds));
    default:
        return {};
    }
}

std::vector<std::string> Challenge::offers() const {
    if (type == GameType::Expedition)
        return {kPerks[int(choices[0])], kPerks[int(choices[1])], kPerks[int(choices[2])]};
    if (type == GameType::BossRush)
        return {"HEAL 30", "REPLENISH AMMO", "ARMOUR 40"};
    return {"HEAL 30 - 30 CR", "AMMO - 40 CR", "ARMOUR - 50 CR", "NEW GUN - 100 CR", "NEXT WAVE"};
}

bool Challenge::choose(int index, Station &s, Scene &scene, Vec3 feet) {
    if (!between || index < 0 || index >= int(offers().size()))
        return false;
    auto &kit = s.loadout;
    if (type == GameType::Expedition) {
        switch (choices[index]) {
        case Perk::Leech:
            ++leech_;
            break;
        case Perk::Reload:
            ++haste_;
            break;
        case Perk::Repair:
            ++repair_;
            break;
        case Perk::Armour:
            kit.armour = 100;
            break;
        case Perk::Supply:
            supply(kit);
            supply(kit);
            break;
        case Perk::Ward:
            s.protection = 30;
            break;
        default:
            break;
        }
        ++floor;
        stage = (stage + 1) % kLevels;
    } else {
        const bool shop = type == GameType::Survival;
        if (shop && credits < kPrices[index])
            return false;
        if (index == 0) {
            if (shop && kit.health >= 100)
                return false;
            kit.health = std::min(100.f, kit.health + 30);
        }
        if (index == 1)
            supply(kit);
        if (index == 2) {
            if (shop && kit.armour >= 100)
                return false;
            kit.armour = std::min(100.f, kit.armour + 40);
        }
        if (index == 3) {
            auto slot = std::ranges::find(kit.owned, false);
            if (slot == kit.owned.end())
                return false;
            *slot = true;
            kit.weapon = static_cast<Weapon>(slot - kit.owned.begin());
            supply(kit);
        }
        if (shop && index < 4) {
            credits -= kPrices[index];
            return true;
        }
        if (!s.startWave(scene, feet, stage, ++wave, !shop))
            end(false, "NO SAFE SPAWN");
    }
    between = false;
    return true;
}

unsigned Challenge::score() const {
    const unsigned timeBonus = victory ? 10000u - std::min(9999u, unsigned(seconds)) : 0u;
    return 10 * kills + 100 * cleared + (victory ? loot : 0) + timeBonus;
}

std::vector<std::string> Challenge::results() const {
    return {outcome,
            kModes[static_cast<unsigned>(type)],
            "",
            std::format("SCORE  {}", score()),
            std::format("KILLS  {}", kills),
            std::format("TIME  {}", clockText(seconds)),
            type == GameType::Extraction ? std::format("LOOT BANKED  {}", victory ? loot : 0)
                                         : std::format("STAGES CLEARED  {}", cleared)};
}
