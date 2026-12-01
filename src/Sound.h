#pragma once
// A small real-time synthesizer: ambient chords, room air and one-shot effects, mixed on its own thread.

#include <atomic>
#include <mutex>
#include <stop_token>
#include <thread>
#include <vector>

enum class Cue {
    Gate,
    Splash,
    Step,
    Trickle,
    Shot,
    Nail,
    Laser,
    Bite,
    Alert,
    Grunt,
    Fall,
    Hurt,
    Pickup,
    Blast,
    Launch,
    Boom,
    Arc
};

class Sound {
  public:
    // A silent instance (`live` false) accepts every call and plays nothing.
    explicit Sound(bool live);
    ~Sound();

    // Queues an effect; `pan` runs from -1 (left) to 1 (right).
    void play(Cue cue, float pan = 0);
    // The sector of the listener colours the background.
    void ambience(int room) { sector = room; }
    void toggle() { muted = !muted.load(); }

  private:
    struct Voice {
        Cue cue;
        float time, pan; // seconds since the start
    };

    void mix(std::stop_token stop);

    std::mutex mutex; // guards `pending`
    std::vector<Voice> pending;
    std::atomic<int> sector{};
    std::atomic<bool> muted{};
    std::jthread thread; // last member: it stops and joins before the rest is destroyed
};
