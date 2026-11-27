#include "Sound.h"
#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <windows.h>

#include <mmsystem.h> // Requires Windows multimedia types.
#pragma comment(lib, "winmm.lib")
Sound::Sound(bool live) {
    if (live)
        thread = std::jthread([this](std::stop_token s) { mix(s); });
}
Sound::~Sound() {
    if (thread.joinable()) {
        thread.request_stop();
        thread.join();
    }
}
void Sound::play(Cue cue, float pan) {
    if (!thread.joinable())
        return;
    std::lock_guard l(mutex);
    if (pending.size() < 32)
        pending.push_back({cue, 0, std::clamp(pan, -1.f, 1.f)});
}
void Sound::mix(std::stop_token stop) {
    constexpr int rate = 24000, count = 480, n = 4;
    constexpr double tau = 6.28318530718;
    WAVEFORMATEX format{WAVE_FORMAT_PCM, 2, rate, rate * 4, 4, 16, 0};
    HWAVEOUT out{};
    if (waveOutOpen(&out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
        return;
    std::array<std::array<short, count * 2>, n> samples{};
    std::array<WAVEHDR, n> hdr{};
    int ready = 0;
    for (; ready < n; ++ready) {
        auto &h = hdr[ready];
        h.lpData = (char *)samples[ready].data();
        h.dwBufferLength = count * 4;
        if (waveOutPrepareHeader(out, &h, sizeof h) != MMSYSERR_NOERROR)
            break;
    }
    std::vector<Voice> voices;
    unsigned seed = 27843;
    uint64_t frame = 0;
    double lp = 0, phases[3]{}, air = 0;
    float gain = 0;
    constexpr double chords[4][3] = {
        {110, 164.81, 246.94}, {87.31, 130.81, 196}, {98, 146.83, 220}, {82.41, 123.47, 185}};
    while (ready && !stop.stop_requested()) {
        for (int j = 0; j < ready; j++) {
            auto &h = hdr[j];
            if (h.dwFlags & WHDR_INQUEUE)
                continue;
            {
                std::lock_guard l(mutex);
                for (auto v : pending)
                    if (voices.size() < 24)
                        voices.push_back(v);
                pending.clear();
            }
            int room = sector;
            bool silent = muted;
            for (int i = 0; i < count; i++, frame++) {
                double t = double(frame) / rate;
                int chord = int(t / 12) % 4;
                double beat = std::fmod(t, 12.) / 12.;
                double env = .24 + .76 * std::pow(std::sin(3.14159265 * beat), 2), l = 0, r = 0;
                for (int k = 0; k < 3; k++) {
                    double f = chords[chord][k];
                    phases[k] = std::fmod(phases[k] + tau * f / rate, tau);
                    double p = phases[k];
                    l += (std::sin(p) + .14 * std::sin(2 * p + .23 * std::sin(t * .19))) * .024 * env;
                    r += (std::sin(p + .27 * std::sin(t * .16 + k)) + .13 * std::sin(2 * p)) * .024 * env;
                }
                seed = 1664525u * seed + 1013904223u;
                double noise = (int(seed >> 8) / 8388608. - 1);
                lp += .09 * (noise - lp);
                air += .012 * (noise - air);
                l += air * (room < 2 ? .085 : .035);
                r += air * .046;
                for (auto &v : voices) {
                    double a = v.time, hz = 180, decay = 9, rough = .2, volume = .18;
                    switch (v.cue) {
                    case Cue::Switch:
                        hz = 830;
                        decay = 29;
                        break;
                    case Cue::Reject:
                        hz = 120;
                        decay = 9;
                        break;
                    case Cue::Gate:
                        hz = 54 + 36 * std::sin(a * 4);
                        decay = 3.6;
                        rough = .78;
                        break;
                    case Cue::Throw:
                        hz = 270 - 140 * a;
                        decay = 12;
                        rough = .81;
                        break;
                    case Cue::Impact:
                        hz = 77;
                        decay = 14;
                        rough = .6;
                        break;
                    case Cue::Splash:
                        hz = 440 + 160 * std::sin(a * 43);
                        rough = .87;
                        decay = 5.9;
                        break;
                    case Cue::Step:
                        hz = 56;
                        rough = .74;
                        decay = 24;
                        volume = .09;
                        break;
                    case Cue::Lift:
                        hz = 82;
                        decay = 3;
                        break;
                    case Cue::Chime:
                        hz = 660;
                        decay = 3;
                        rough = .02;
                        volume = .12;
                        break;
                    }
                    double s = volume * std::min(1., a * 170) * std::exp(-decay * a) *
                               ((1 - rough) * std::sin(tau * a * hz) + rough * lp * 2.6);
                    l += s * (1 - .5 * v.pan);
                    r += s * (1 + .5 * v.pan);
                    v.time += 1.f / rate;
                }
                gain += (float(!silent) - gain) * .001f;
                samples[j][2 * i] = short(std::clamp(l * gain, -.90, .90) * 32767);
                samples[j][2 * i + 1] = short(std::clamp(r * gain, -.90, .90) * 32767);
            }
            std::erase_if(voices, [](auto v) { return v.time > 1.8f; });
            if (waveOutWrite(out, &h, sizeof h) == MMSYSERR_NOERROR) {
#ifdef UNDERTOW_WALKTHROUGH
                if (std::ranges::any_of(samples[j], [](short s) { return s > 20; }))
                    ++blocksPlayed;
#endif
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    waveOutReset(out);
    for (int i = 0; i < ready; i++)
        waveOutUnprepareHeader(out, &hdr[i], sizeof(WAVEHDR));
    waveOutClose(out);
}
