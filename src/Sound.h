#pragma once
// The sound of the game, mixed on its own thread: music, the air of the room, and effects that are recordings
// or, for a few, synthesized.

#include <array>
#include <atomic>
#include <filesystem>
#include <mutex>
#include <stop_token>
#include <string>
#include <thread>
#include <vector>

// What can be heard. The first three are synthesized; the rest are recordings from LibreQuake, and a plain
// tone stands in for any whose file is missing.
enum class Cue {
    Step,
    Splash,
    Trickle,
    Gate,   // a door moving; the variant is the kind of door
    Locked, // a door that needs a key; the variant is the kind of lock, as for Key
    Shot,
    Swing,
    Protect,
    Boom,
    Nail,
    Lob,
    Launch,
    Arc, // variant 0 as the thunderbolt strikes up, 1 while it goes on
    Blast,
    Bounce,
    Ricochet,
    Hurt,
    Burn,
    Death,
    Jump,
    Health,
    Armour,
    Ammo,
    Weapon,
    Key,
    Teleport,
    MenuMove,
    MenuChoose,
    // The voice of an enemy; the variant is its kind.
    Sight,
    Pain,
    Fall,
    Attack,
    Count
};

class Sound {
  public:
    // Loads the recordings from `assets`/sounds and the music from `assets`/music. A silent instance (`live`
    // false) accepts every call and plays nothing.
    Sound(bool live, const std::filesystem::path &assets);
    ~Sound();

    // Queues an effect; `pan` runs from -1 (left) to 1 (right), `gain` from 0 (silent) to 1. A cue with
    // several variants plays the one asked for, or the last if there are fewer.
    void play(Cue cue, float pan = 0, float gain = 1, int variant = 0);
    // Changes to a piece of music, which then plays round and round: 0 for the menu, 1 and up for the levels.
    void music(int piece) { wanted = piece; }
    // The sector of the listener colours the background.
    void ambience(int room) { sector = room; }
    void toggle() { muted = !muted.load(); }

  private:
    struct Clip {
        std::vector<float> samples; // -1 .. 1
        float rate{};               // samples per second
    };
    struct Voice {
        Cue cue;
        int clip;              // index into `clips`, or -1 for a synthesized effect
        float time, pan, gain; // seconds since the start
    };

    void mix(std::stop_token stop);

    std::vector<Clip> clips; // loaded once, then only read
    // For every cue its variants, and for every variant the clips to take turns with.
    std::array<std::vector<std::vector<int>>, static_cast<std::size_t>(Cue::Count)> takes;
    unsigned turn{};
    std::vector<std::string> pieces; // the music, still packed as Ogg Vorbis; an empty one could not be read
    std::atomic<int> wanted{-1};
    std::mutex mutex; // guards `pending`
    std::vector<Voice> pending;
    std::atomic<int> sector{};
    std::atomic<bool> muted{};
    std::jthread thread; // last member: it stops and joins before the rest is destroyed
};
