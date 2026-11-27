#pragma once
// A small real-time synthesizer: ambient chords, room air and one-shot effects, mixed on its own thread.

#include <atomic>
#include <mutex>
#include <stop_token>
#include <thread>
#include <vector>

enum class Cue { Switch, Reject, Gate, Throw, Impact, Splash, Step, Lift, Chime, Beat, Downbeat, Trickle };

class Sound {
  public:
#ifdef UNDERTOW_WALKTHROUGH
    std::atomic<unsigned> blocksPlayed{}; // audible blocks handed to the device
#endif
    // A silent instance (`live` false) accepts every call and plays nothing.
    explicit Sound(bool live);
    ~Sound();

    // Queues an effect; `pan` runs from -1 (left) to 1 (right).
    void play(Cue cue, float pan = 0);
    // The room of the listener colours the background.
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
