#include "Sound.h"

#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <mmsystem.h> // needs <windows.h>

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdint>
#include <numbers>

#pragma comment(lib, "winmm.lib")

namespace {

constexpr int kRate = 24000;      // samples per second
constexpr int kBlockFrames = 480; // 20 ms
constexpr int kBlocks = 4;        // queued ahead: 80 ms of latency
constexpr std::size_t kMaxPending = 32, kMaxVoices = 24;
constexpr float kVoiceLife = 1.8f; // seconds; every effect has died away by then
constexpr double kTau = 2 * std::numbers::pi;
constexpr double kChordSeconds = 12;
// The background drifts through four open fifths with an added ninth.
constexpr double kChords[4][3]{{110, 164.81, 246.94}, {87.31, 130.81, 196}, {98, 146.83, 220}, {82.41, 123.47, 185}};

// A decaying tone mixed with filtered noise.
struct Timbre {
    double hz = 180, decay = 9, rough = .2, volume = .18; // `rough` is the share of noise
};

Timbre timbre(Cue cue, double age) {
    switch (cue) {
    case Cue::Gate:
        return {.hz = 54 + 36 * std::sin(age * 4), .decay = 3.6, .rough = .78};
    case Cue::Trickle:
        return {.hz = 360 + 70 * std::sin(age * 21), .decay = 7, .rough = .94, .volume = .032};
    case Cue::Splash:
        return {.hz = 440 + 160 * std::sin(age * 43), .decay = 5.9, .rough = .87};
    case Cue::Shot:
        return {.hz = 95 - 40 * age, .decay = 9, .rough = .9, .volume = .34};
    case Cue::Boom: // both barrels of the super shotgun
        return {.hz = 80 - 36 * age, .decay = 7, .rough = .94, .volume = .42};
    case Cue::Arc: // the crackle of the thunderbolt
        return {.hz = 210 + 90 * age, .decay = 16, .rough = .9, .volume = .16};
    case Cue::Blast:
        return {.hz = 52 - 14 * age, .decay = 3.2, .rough = .97, .volume = .5};
    case Cue::Launch:
        return {.hz = 130 + 190 * age, .decay = 6, .rough = .8, .volume = .22};
    case Cue::Nail:
        return {.hz = 240 - 120 * age, .decay = 22, .rough = .6, .volume = .14};
    case Cue::Bite:
        return {.hz = 320 - 200 * age, .decay = 16, .rough = .8, .volume = .2};
    case Cue::Alert:
        return {.hz = 180 + 140 * age, .decay = 7, .rough = .3, .volume = .16};
    case Cue::Pickup:
        return {.hz = 660 + 500 * age, .decay = 9, .rough = 0, .volume = .14};
    case Cue::Laser:
        return {.hz = 1500 - 2600 * age, .decay = 11, .rough = .12, .volume = .13};
    case Cue::Grunt:
        return {.hz = 150 - 110 * age, .decay = 10, .rough = .45, .volume = .2};
    case Cue::Fall:
        return {.hz = 70, .decay = 6, .rough = .7, .volume = .24};
    case Cue::Hurt:
        return {.hz = 210 - 150 * age, .decay = 8, .rough = .35, .volume = .26};
    case Cue::Step:
        return {.hz = 56, .decay = 24, .rough = .74, .volume = .09};
    }
    return {};
}

} // namespace

Sound::Sound(bool live) {
    if (live) {
        thread = std::jthread([this](const std::stop_token &stop) { mix(stop); });
    }
}

Sound::~Sound() = default;

void Sound::play(Cue cue, float pan) {
    if (!thread.joinable())
        return;

    const std::scoped_lock lock(mutex);

    if (pending.size() < kMaxPending) {
        pending.push_back({.cue = cue, .time = 0, .pan = std::clamp(pan, -1.f, 1.f)});
    }
}

void Sound::mix(std::stop_token stop) {
    constexpr int channels = 2;
    constexpr int bytes_per_frame = channels * sizeof(short);

    WAVEFORMATEX format{.wFormatTag = WAVE_FORMAT_PCM,
                        .nChannels = channels,
                        .nSamplesPerSec = kRate,
                        .nAvgBytesPerSec = kRate * bytes_per_frame,
                        .nBlockAlign = bytes_per_frame,
                        .wBitsPerSample = 16,
                        .cbSize = 0};

    HWAVEOUT out{};

    if (waveOutOpen(&out, WAVE_MAPPER, &format, 0, 0, CALLBACK_NULL) != MMSYSERR_NOERROR)
        return; // no audio device: the game stays silent

    std::array<std::array<short, kBlockFrames * channels>, kBlocks> samples{};
    std::array<WAVEHDR, kBlocks> headers{};
    int ready = 0;

    for (; ready < kBlocks; ++ready) {
        WAVEHDR &h = headers[ready];
        h.lpData = reinterpret_cast<char *>(samples[ready].data());
        h.dwBufferLength = kBlockFrames * bytes_per_frame;

        if (waveOutPrepareHeader(out, &h, sizeof h) != MMSYSERR_NOERROR)
            break;
    }

    std::vector<Voice> voices;
    unsigned seed = 27843;
    std::uint64_t frame = 0;
    double lowpass = 0, air = 0, phases[3]{};
    float gain = 0;

    while (ready && !stop.stop_requested()) {
        // Refill every block the device has finished with.
        for (int j = 0; j < ready; j++) {
            WAVEHDR &h = headers[j];
            if (h.dwFlags & WHDR_INQUEUE)
                continue;
            {
                const std::lock_guard lock(mutex);
                for (const Voice &v : pending)
                    if (voices.size() < kMaxVoices)
                        voices.push_back(v);
                pending.clear();
            }
            const int room = sector;
            const bool silent = muted;
            for (int i = 0; i < kBlockFrames; i++, frame++) {
                const double t = double(frame) / kRate;
                double l = 0, r = 0;
                // Background chord, swelling and fading once per chord.
                const int chord = int(t / kChordSeconds) % 4;
                const double swell = std::sin(std::numbers::pi * std::fmod(t, kChordSeconds) / kChordSeconds);
                const double env = .24 + .76 * swell * swell;
                for (int k = 0; k < 3; k++) {
                    phases[k] = std::fmod(phases[k] + kTau * kChords[chord][k] / kRate, kTau);
                    const double p = phases[k];
                    l += (std::sin(p) + .14 * std::sin(2 * p + .23 * std::sin(t * .19))) * .024 * env;
                    r += (std::sin(p + .27 * std::sin(t * .16 + k)) + .13 * std::sin(2 * p)) * .024 * env;
                }
                // Noise through two one-pole filters: the air of the room and the body of the effects.
                seed = 1664525u * seed + 1013904223u;
                const double noise = int(seed >> 8) / 8388608. - 1;
                lowpass += .09 * (noise - lowpass);
                air += .012 * (noise - air);
                l += air *
                     (room < 2 ? .085 : .035); // the turbine roars on the left in the intake and the bay next to it
                r += air * .046;
                for (Voice &v : voices) {
                    const double age = v.time;
                    const Timbre tone = timbre(v.cue, age);
                    const double attack = std::min(1., age * 170);
                    const double s = tone.volume * attack * std::exp(-tone.decay * age) *
                                     ((1 - tone.rough) * std::sin(kTau * age * tone.hz) + tone.rough * lowpass * 2.6);
                    l += s * (1 - .5 * v.pan);
                    r += s * (1 + .5 * v.pan);
                    v.time += 1.f / kRate;
                }
                gain += (float(!silent) - gain) * .001f; // muting fades instead of clicking
                samples[j][2 * i] = short(std::clamp(l * gain, -.90, .90) * 32767);
                samples[j][2 * i + 1] = short(std::clamp(r * gain, -.90, .90) * 32767);
            }
            std::erase_if(voices, [](const Voice &v) { return v.time > kVoiceLife; });
            if (waveOutWrite(out, &h, sizeof h) == MMSYSERR_NOERROR) {
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(4));
    }
    waveOutReset(out);

    for (int i = 0; i < ready; i++) {
        waveOutUnprepareHeader(out, &headers[i], sizeof(WAVEHDR));
    }

    waveOutClose(out);
}
