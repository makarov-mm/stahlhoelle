#pragma once
#include "core/Vec3.h"

#include <cstdint>
#include <functional>
#include <span>
#include <vector>

// Requests to the Rattle worker (rattle/stahl), a process that generates campaigns, plans rooms and finds ways.
// A message consists of 32-bit little-endian words, except for a grid's lists of bytes.
namespace rattle {
    using Bytes = std::vector<std::uint8_t>;
    using Exchange = std::function<Bytes(std::span<const std::uint8_t> request)>;

    inline constexpr std::uint32_t kProtocol = 8; // Raise this with PROTOCOL in rattle/stahl/src/wire.rs.
    enum class Request : std::uint32_t { Campaign = 1, Grid, Route, Survey, Dress, Furnish };

    // The game needs a worker before its first campaign.
    void connect(Exchange exchange);
    [[nodiscard]] Bytes exchange(std::span<const std::uint8_t> request);

    class Writer {
    public:
        Bytes bytes;

        explicit Writer(Request kind);
        void byte(std::uint8_t value) { bytes.push_back(value); }
        void word(std::uint32_t value);
        void number(auto value) { word(static_cast<std::uint32_t>(value)); }
        void real(float value);
        void vector(const Vec3 &v);
    };

    class Reader {
        std::span<const std::uint8_t> bytes_;

    public:
        // Throws the worker's own message if it refused the request.
        explicit Reader(std::span<const std::uint8_t> reply);
        std::uint8_t byte();
        std::uint32_t word();
        std::uint32_t below(std::size_t limit);
        // The length of a list whose entries take this many words each.
        std::size_t count(std::size_t words = 1);
        bool flag() { return below(2) != 0; }
        float real();
        Vec3 vector();
        void finish() const; // throws if anything is left
    };
}
