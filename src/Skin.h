#pragma once
// Refines the skin of a Quake model while it is loaded.

#include <cstdint>
#include <span>
#include <vector>

// Turns a `width` x `height` image of palette indices into one `scale` times finer in each direction
// (`scale` is 1, 2 or 4):
//  - edges are enlarged with Scale2x, which keeps the outlines of pixel art crisp instead of blocky;
//  - the result is softened a little, and fine grain is added so that close up it does not look flat;
//  - a height is derived from the brightness, from which the shader shades relief.
// A texel is 0xHHBBGGRR in sRGB; of HH the top bit marks a colour that glows by itself (the last 32 of the
// Quake palette) and the other seven are the height.
[[nodiscard]] std::vector<std::uint32_t> refineSkin(std::span<const std::uint8_t> indices, std::uint32_t width,
                                                    std::uint32_t height, std::span<const std::uint8_t> palette,
                                                    unsigned scale);
