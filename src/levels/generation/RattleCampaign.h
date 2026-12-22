#pragma once
#include "platform/RattleLink.h"

#include <optional>

// The generator for layouts from Storeys on also exists in Rattle. The worker receives the seed and the
// authored tables and returns the finished campaign.
namespace rattle {
    // The worker's reply for this seed, or no value if the native generator should run alone.
    std::optional<Bytes> generateCampaign(unsigned seed, std::span<const unsigned> savedRolls);

    // Replaces the campaign's tables.
    void applyCampaign(std::span<const std::uint8_t> reply);

    // Compares the reply bit by bit with the campaign that the native generator has just made.
    void compareCampaign(std::span<const std::uint8_t> reply);
}
