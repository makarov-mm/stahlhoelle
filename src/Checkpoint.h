#pragma once
#include <filesystem>

class Player;
class Station;
struct Scene;

// A single local game slot. Only the first live instance may update it.
class Checkpoint {
  public:
    enum class Resume {
        fresh, // no save
        loaded,
        backup, // the save was unreadable; the previous autosave was restored
        damaged // neither could be read; both are kept until confirmNewGame()
    };
    // An empty directory gives a slot that never loads or saves.
    explicit Checkpoint(const std::filesystem::path &directory);
    ~Checkpoint();
    Checkpoint(const Checkpoint &) = delete;
    Checkpoint &operator=(const Checkpoint &) = delete;

    // %LOCALAPPDATA%\Undertow, or UNDERTOW_SAVE_DIR if that is set.
    [[nodiscard]] static std::filesystem::path user_directory();
    [[nodiscard]] Resume load(Player &, Station &, Scene &, bool &endingSeen);
    // False if the slot is not writable, the state is not finite or the file could not be replaced.
    bool save(Player &, Station &, Scene &, bool endingSeen);
    [[nodiscard]] bool writable() const;
    // Allows a damaged save to be overwritten.
    void confirmNewGame() { preserveDamaged_ = false; }

  private:
    std::filesystem::path file_;
    void *lock_{}; // handle of the lock file
    bool preserveDamaged_{}, useBackup_{};
    template <class Visit> static void fields(Visit &, Player &, Station &, float &, float &, float &, bool &, int);
    static bool restore(const std::filesystem::path &, Player &, Station &, Scene &, bool &);
};
