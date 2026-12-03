#pragma once
#include "Garrison.h"
#include "Loadout.h"
#include <optional>
#include <random>
#include <string>
#include <vector>

struct Scene;
class Station;

class Deathmatch {
  public:
    static constexpr int botCount = 5, participants = botCount + 1;
    // A fighter cannot die more than once every four seconds (respawn plus protection).
    static constexpr int bodiesPerFighter = 2;
    static constexpr Clip deathClip{41, 9};
    static constexpr unsigned crumbleFrames = 20;
    static constexpr float restUntil = 5.f, bodyLifetime = 6.6f;
    static constexpr double duration = 600;
    static constexpr std::array names{"YOU", "COBALT", "RUST", "JADE", "GOLD", "VIOLET"};
    Deathmatch(const Scene &, int level, unsigned seed);
    void tick(Station &, Scene &, Vec3 player, float dt);
    [[nodiscard]] float trace(Vec3 eye, Vec3 dir, float reach, int shooter, int &victim) const;
    void damage(Station &, int victim, int shooter, float amount);
    [[nodiscard]] std::string status() const;
    [[nodiscard]] std::vector<std::string> results() const;
    [[nodiscard]] Vec3 position(int id) const { return fighters_[id].feet; }
    [[nodiscard]] bool alive(int id) const { return fighters_[id].respawn <= 0; }
    [[nodiscard]] int frags(int id) const { return fighters_[id].frags; }
    [[nodiscard]] bool finished() const { return remaining <= 0; }
    std::optional<Vec3> playerSpawn;
    double remaining = duration;

  private:
    struct Fighter {
        Vec3 feet{}, goal{};
        Loadout kit;
        float respawn{}, shield{}, think{}, reload{}, yaw{}, gait{}, blocked{}, detour{};
        bool moving{};
        int frags{}, deaths{}, target = -1;
        std::vector<Vec3> route;
    };
    struct Corpse {
        Vec3 feet{};
        float yaw{}, age = bodyLifetime, speed{};
    };
    void fall(int id);
    void updateBodies(Scene &, float dt);
    std::array<Corpse, participants * bodiesPerFighter> bodies_{};
    void spawn(Station &, int id);
    void bot(Station &, Scene &, int id, float dt);
    void collect(Station &, Scene &, float dt);
    std::array<Fighter, participants> fighters_{};
    std::vector<Vec3> starts_;
    std::vector<std::size_t> supplies_;
    std::vector<float> refill_;
    std::mt19937 rng_;
    float quiet_{};
    bool started_{};
};
