#pragma once
#include "game/ai/Garrison.h"
#include "game/Loadout.h"
#include <optional>
#include <random>
#include <string>
#include <vector>

struct Scene;
class Station;

struct ArenaRules {
    int minutes = 10, bots = 5, skill = 1;
    void change(int row, int direction);
    [[nodiscard]] std::vector<std::string> lines() const;
};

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
    Deathmatch(const Scene &, int level, unsigned seed, bool infection = false, ArenaRules rules = {});
    int size() const { return active_; }
    float transformation() const { return changing_[0]; }
    static constexpr double evacuation = 180, incubation = 8;
    [[nodiscard]] bool infected(int id) const { return infected_[id]; }
    [[nodiscard]] int humans() const;
    [[nodiscard]] bool allies(int a, int b) const {
        return infection_ && a >= 0 && b >= 0 && infected(a) == infected(b);
    }
    void tick(Station &, Scene &, Vec3 player, float dt);
    [[nodiscard]] float trace(Vec3 eye, Vec3 dir, float reach, int shooter, int &victim) const;
    void hear(const Station &, const Scene &, int source, Vec3 at, float range);
    void damage(Station &, int victim, int shooter, float amount, std::optional<Vec3> from = {});
    [[nodiscard]] bool playerWon() const;
    [[nodiscard]] std::string status() const;
    [[nodiscard]] std::vector<std::string> results() const;
    [[nodiscard]] Vec3 position(int id) const { return fighters_[id].feet; }
    [[nodiscard]] bool alive(int id) const { return fighters_[id].respawn <= 0; }
    [[nodiscard]] int frags(int id) const { return fighters_[id].frags; }
    [[nodiscard]] bool finished() const { return remaining <= 0; }
    std::optional<Vec3> playerSpawn;
    double remaining = duration;

private:
    friend struct DeathmatchCheck;
    [[nodiscard]] std::array<int, participants> standings() const;
    int active_ = participants, skill_ = 1;
    std::array<float, participants> changing_{};
    bool infection_{}, outbreak_{};
    std::array<bool, participants> infected_{};
    struct CoverMove {
        Vec3 shelter, edge;
        float remaining = 2.8f, shelteredTime{};
        bool peeking{};
    };
    struct Fighter {
        Vec3 feet{}, goal{}, contact{}, patrol{};
        float memory{}, stride{}, patrolTime{}, aimTime{};
        Vec3 flankOrigin{}, flankPoint{};
        bool hasSearchFlank{}, coveringKit{};
        std::optional<CoverMove> cover;
        float coverCooldown{};
        int hitBy = -1, contactId = -1;
        Loadout kit;
        float respawn{}, shield{}, think{}, reload{}, yaw{}, gait{}, blocked{}, detour{};
        bool moving{}, seekingHealth{};
        unsigned burstShots{};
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
    void footsteps(Station &, const Scene &, int id, float travelled, bool quiet = false);
    void spawn(Station &, int id);
    bool sees(const Scene &, const Fighter &observer, const Fighter &other) const;
    void seekCover(const Scene &, Fighter &);
    struct CandidateRoute {
        Vec3 goal{};
        std::vector<Vec3> way;
        bool find(const Scene &, Vec3 from, Vec3 to);
    };
    Vec3 searchGoal(const Scene &, int id, CandidateRoute &);
    [[nodiscard]] Vec3 searchLook(const Scene &, const Fighter &, int id) const;
    void bot(Station &, Scene &, int id, float dt);
    void collect(Station &, Scene &, float dt);
    std::array<Fighter, participants> fighters_{};
    std::vector<Vec3> starts_, perches_;
    std::vector<std::size_t> supplies_;
    std::vector<float> refill_;
    std::mt19937 rng_;
    float quiet_{};
    bool started_{}, reservoir_{};
};
