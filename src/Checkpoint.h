#pragma once
#include "Level.h"
#include <filesystem>
#include <functional>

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
    explicit Checkpoint(const std::filesystem::path &directory, std::function<void(unsigned, Difficulty, std::span<const unsigned>, LayoutVersion)> rebuild = {});
    ~Checkpoint();
    Checkpoint(const Checkpoint &) = delete;
    Checkpoint &operator=(const Checkpoint &) = delete;

    // The user's application-data folder, or VERHAENGNIS_SAVE_DIR if set.
    [[nodiscard]] static std::filesystem::path user_directory();
    [[nodiscard]] Resume load(Player &, Station &, Scene &);

    // False if the slot is not writable, the state is not finite or the file could not be replaced.
    bool save(Player &, Station &);
    [[nodiscard]] bool writable() const;

    // Allows a damaged save to be overwritten.
    void confirm_new_game() { preserve_damaged_ = false; }

private:
    std::filesystem::path file_;
#ifdef _WIN32
    void *lock_{};
#else
    int lockFd_ = -1;
#endif
    bool preserve_damaged_{}, use_backup_{};
    template <class Visit> static void fields(Visit &, Player &, Station &, LayoutVersion, bool old = false);
    template <class Visit> static bool simulation(Visit &, Player &, Station &, LayoutVersion);
    std::function<void(unsigned, Difficulty, std::span<const unsigned>, LayoutVersion)> rebuild_;
    bool restore(const std::filesystem::path &, Player &, Station &, Scene &);
};
