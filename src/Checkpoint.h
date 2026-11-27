#pragma once
#include <filesystem>
#include <string>
class Player;
class Station;
struct Scene;

// A single local game slot. Only the first live instance may update it.
class Checkpoint {
  public:
    enum class Resume { fresh, loaded, backup, damaged };
    explicit Checkpoint(std::filesystem::path directory);
    ~Checkpoint();
    Checkpoint(const Checkpoint &) = delete;
    Checkpoint &operator=(const Checkpoint &) = delete;
    static std::filesystem::path userDirectory();
    Resume load(Player &, Station &, Scene &, bool &endingSeen);
    bool save(Player &, Station &, Scene &, bool endingSeen);
    bool writable() const;
    void confirmNewGame() { preserveDamaged_ = false; }

  private:
    std::filesystem::path file_;
    void *lock_{};
    bool preserveDamaged_{}, useBackup_{};
    template <class Visit> static void fields(Visit &, Player &, Station &, float &, float &, float &, bool &, int);
    static bool restore(const std::filesystem::path &, Player &, Station &, Scene &, bool &);
};
