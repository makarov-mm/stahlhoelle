#include "Skin.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <utility>

namespace {
    constexpr std::uint8_t kFirstGlowing = 224; // of the palette
    constexpr float kSoften = .55f; // share of the blurred image in the result
    constexpr float kGrain = .05f; // strength of the added grain

    // Scale2x (EPX): a texel becomes four; a corner takes the colour of its two neighbours where they agree.
    std::vector<std::uint8_t> doubled(const std::vector<std::uint8_t> &in, const std::uint32_t w, const std::uint32_t h) {
        std::vector<std::uint8_t> out(std::size_t{w} * h * 4);

        const auto at = [&](const std::int64_t x, const std::int64_t y) {
            return in[static_cast<std::size_t>(std::clamp<std::int64_t>(y, 0, h - 1) * w +
                                               std::clamp<std::int64_t>(x, 0, w - 1))];
        };

        for (std::int64_t y = 0; std::cmp_less(y, h); ++y)
            for (std::int64_t x = 0; std::cmp_less(x, w); ++x) {
                const std::uint8_t p = at(x, y), up = at(x, y - 1), left = at(x - 1, y), right = at(x + 1, y), down = at(x, y + 1);
                const bool plain = up == down || left == right;
                const std::array q{!plain && left == up ? left : p, !plain && up == right ? right : p, !plain && left == down ? left : p, !plain && down == right ? right : p};

                for (std::size_t k = 0; k < 4; ++k) {
                    out[static_cast<std::size_t>((y * 2 + static_cast<std::int64_t>(k / 2)) * w * 2 + x * 2 + static_cast<std::int64_t>(k % 2))] = q[k];
                }
            }

        return out;
    }

    float from_srgb(const std::uint8_t c) {
        return std::pow(static_cast<float>(c) / 255, 2.2f);
    }

    std::uint32_t to_srgb(const float c) {
        return static_cast<std::uint32_t>(std::lround(std::pow(std::clamp(c, 0.f, 1.f), 1 / 2.2f) * 255));
    }

    // Repeatable noise in [-1, 1] for a texel.
    float grain(std::uint32_t x, std::uint32_t y) {
        std::uint32_t n = x * 0x9e3779b1u ^ y * 0x85ebca6bu;
        n = (n ^ n >> 15) * 0x2c1b3c6du;
        n = (n ^ n >> 12) * 0x297a2d39u;
        return static_cast<float>((n ^ n >> 15) & 0xffffu) / 32767.5f - 1;
    }
}

std::vector<std::uint32_t> refineSkin(std::span<const std::uint8_t> indices, std::uint32_t width, std::uint32_t height, std::span<const std::uint8_t> palette, unsigned scale) {
    std::vector index(indices.begin(), indices.end());
    std::uint32_t w = width, h = height;

    for (unsigned s = 1; s < scale; s *= 2) {
        index = doubled(index, w, h);
        w *= 2;
        h *= 2;
    }

    struct rgb {
        float r, g, b;
    };

    std::vector<rgb> sharp(index.size());
    std::ranges::transform(index, sharp.begin(), [&](const std::uint8_t i) {
        const std::uint8_t *c = &palette[std::size_t{i} * 3];

        return rgb{
            .r = from_srgb(c[0]),
            .g = from_srgb(c[1]),
            .b = from_srgb(c[2])
        };
    });

    if (scale == 1) {
        std::vector<std::uint32_t> texels(index.size());

        for (std::size_t i = 0; i < index.size(); ++i)
            texels[i] = (index[i] >= kFirstGlowing ? 0x80000000u : 0u) | 0x40000000u | to_srgb(sharp[i].b) << 16 |
                        to_srgb(sharp[i].g) << 8 | to_srgb(sharp[i].r);
        return texels;
    }

    // A separable blur, wide enough to round off the steps that are left
    const int reach = static_cast<int>(scale) / 2;
    const auto blurred = [&](const std::vector<rgb> &in, bool alongX) {
        std::vector<rgb> out(in.size());
        for (std::uint32_t y = 0; y < h; ++y)
            for (std::uint32_t x = 0; x < w; ++x) {
                rgb sum{};
                float weights = 0;
                for (int k = -reach; k <= reach; ++k) {
                    const auto sx = static_cast<std::uint32_t>(std::clamp(int(x) + (alongX ? k : 0), 0, int(w) - 1));
                    const auto sy = static_cast<std::uint32_t>(std::clamp(int(y) + (alongX ? 0 : k), 0, int(h) - 1));
                    const float weight = float(reach + 1 - std::abs(k));
                    const rgb &c = in[std::size_t{sy} * w + sx];
                    sum = {sum.r + c.r * weight, sum.g + c.g * weight, sum.b + c.b * weight};
                    weights += weight;
                }
                out[std::size_t{y} * w + x] = {sum.r / weights, sum.g / weights, sum.b / weights};
            }
        return out;
    };

    const std::vector<rgb> soft = blurred(blurred(sharp, true), false);
    std::vector<std::uint32_t> texels(index.size());

    for (std::uint32_t y = 0; y < h; ++y)
        for (std::uint32_t x = 0; x < w; ++x) {
            const std::size_t i = std::size_t{y} * w + x;
            const bool glowing = index[i] >= kFirstGlowing;

            // Two octaves of grain: one as fine as the new texels, one as coarse as the old ones.
            const float noise = glowing ? 0 : .6f * grain(x, y) + .4f * grain(x / scale + 977, y / scale + 131);
            const float gain = 1 + kGrain * noise;

            const auto mixed = [&](const float a, const float b) { return (a + (b - a) * kSoften) * gain; };

            const rgb c{
                .r = mixed(sharp[i].r, soft[i].r), 
                .g = mixed(sharp[i].g, soft[i].g), 
                .b = mixed(sharp[i].b, soft[i].b)
            };

            // Bright paint stands proud of dark paint: seams, rivets and folds are painted darker.
            const float luma = .2126f * soft[i].r + .7152f * soft[i].g + .0722f * soft[i].b;
            const float relief = std::clamp(std::sqrt(luma) * 1.15f + .03f * noise, 0.f, 1.f);
            texels[i] = (glowing ? 0x80000000u : 0u) | static_cast<std::uint32_t>(relief * 127) << 24 | to_srgb(c.b) << 16 | to_srgb(c.g) << 8 | to_srgb(c.r);
        }

    return texels;
}
