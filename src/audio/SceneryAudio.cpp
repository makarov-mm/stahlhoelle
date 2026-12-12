#include "audio/SceneryAudio.h"

#include <algorithm>
#include <cmath>

float SceneEmitter::attenuation(float distance) const {
    const float d = distance / halfDistance;
    // Keep an inverse-square tail nearby and ease it to silence before the next hall.
    const float fade = std::clamp(3.f - d, 0.f, 1.f);
    return fade * fade * (3 - 2 * fade) / (1 + d * d);
}

void SceneryMix::add(SceneLoop loop, float gain, float pan) {
    constexpr float trim = .56f;
    const float side = .85f * std::clamp(pan, -1.f, 1.f);
    auto &g = gains[static_cast<std::size_t>(loop)];
    g.left += trim * gain * std::sqrt(1 - side);
    g.right += trim * gain * std::sqrt(1 + side);
}

float SceneryAudio::Track::sample(double seconds) const {
    const double position = seconds * rate;
    const auto index = static_cast<std::size_t>(position);
    const auto i = index % samples.size();
    return std::lerp(samples[i], samples[i + 1 == samples.size() ? 0 : i + 1], float(position - double(index)));
}

void SceneryAudio::render(const SceneryMix &target, std::span<Stereo> output, int sampleRate) {
    std::ranges::fill(output, Stereo{});
    // Run at the device rate between game frames. Crossfade after a pause or a clock reset
    // instead of jumping waveforms or changing pitch with the frame rate.
    constexpr double maxDrift = .06;
    const bool seek = std::abs(cursor_ - target.seconds) > maxDrift;
    const double start = seek ? target.seconds : cursor_;
    for (std::size_t i = 0; i < tracks_.size(); ++i) {
        auto &track = tracks_[i];
        const Stereo from = track.previous, to = target.gains[i];
        if (track.samples.empty() || (from.left == 0 && from.right == 0 && to.left == 0 && to.right == 0))
            continue;
        for (std::size_t j = 0; j < output.size(); ++j) {
            const float blend = float(j + 1) / float(output.size());
            const double elapsed = double(j) / sampleRate;
            const float next = track.sample(start + elapsed);
            const float old = seek ? track.sample(cursor_ + elapsed) : next;
            output[j].left += std::lerp(old * from.left, next * to.left, blend);
            output[j].right += std::lerp(old * from.right, next * to.right, blend);
        }
        track.previous = to;
    }
    cursor_ = start + double(output.size()) / sampleRate;
}
