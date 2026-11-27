#pragma once
#include <atomic>
#include <mutex>
#include <thread>
#include <vector>
enum class Cue { Switch, Reject, Gate, Throw, Impact, Splash, Step, Lift, Chime };
class Sound {
  public:
#ifdef UNDERTOW_WALKTHROUGH
    std::atomic<unsigned> blocksPlayed{};
#endif
    explicit Sound(bool live);
    ~Sound();
    void play(Cue cue, float pan = 0);
    void ambience(int room) { sector = room; }
    void toggle() { muted = !muted.load(); }

  private:
    struct Voice {
        Cue cue;
        float time, pan;
    };
    std::mutex mutex;
    std::vector<Voice> pending;
    std::atomic<int> sector{};
    std::atomic<bool> muted{};
    std::jthread thread;
    void mix(std::stop_token stop);
};
