#include "Model.h"

#include "Skin.h"

#include <algorithm>
#include <array>
#include <cstdint>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <unordered_map>

namespace {

constexpr float kMetresPerUnit = 1.f / 32; // a Quake soldier is 56 units tall
constexpr float kFeet = 24;                // units from the floor to the origin of a monster
constexpr std::int32_t kMaxSkinSide = 4096, kMaxElements = 1 << 16;
constexpr float kCrease = .34f; // cosine of the angle beyond which two faces meet in an edge: 70 degrees

std::string displayPath(const std::filesystem::path &path) {
    const std::u8string utf8 = path.u8string();
    return {utf8.begin(), utf8.end()};
}

std::vector<std::uint8_t> readFile(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw std::runtime_error(std::format("Cannot open {}", displayPath(path)));
    return {std::istreambuf_iterator<char>(file), std::istreambuf_iterator<char>()};
}

// Sequential reader of little-endian plain data that refuses to run past the end of the file.
class Reader {
  public:
    Reader(std::span<const std::uint8_t> bytes, std::string name) : bytes_{bytes}, name_{std::move(name)} {}

    template <typename T> T take() {
        T value;
        std::memcpy(&value, block(sizeof(T)).data(), sizeof(T));
        return value;
    }
    std::span<const std::uint8_t> block(std::size_t size) {
        if (size > bytes_.size() - at_)
            fail("is truncated");
        const auto part = bytes_.subspan(at_, size);
        at_ += size;
        return part;
    }
    [[noreturn]] void fail(std::string_view what) const { throw std::runtime_error(std::format("{} {}", name_, what)); }

  private:
    std::span<const std::uint8_t> bytes_;
    std::size_t at_{};
    std::string name_;
};

struct SkinVertex {
    std::int32_t onSeam, s, t;
};
struct Triangle {
    std::int32_t facesFront;
    std::array<std::int32_t, 3> vertex;
};
struct PackedVertex {
    std::uint8_t x, y, z, normal;
};

// Quake has X forward, Y left and Z up.
constexpr Vec3 fromQuake(Vec3 q, float lift) {
    return {q.x * kMetresPerUnit, (q.z + lift) * kMetresPerUnit, -q.y * kMetresPerUnit};
}

} // namespace

Model loadModel(const std::filesystem::path &file, const std::filesystem::path &paletteFile, Stance stance,
                unsigned detail, unsigned frameLimit, int shirt) {
    const auto bytes = readFile(file);
    auto palette = readFile(paletteFile);
    Reader in{bytes, displayPath(file)};
    if (palette.size() != 768)
        throw std::runtime_error(std::format("{} is not a 256-colour palette", displayPath(paletteFile)));

    if (shirt >= 0) {
        const auto original = palette;
        for (int band : {16, 96})
            for (int shade = 0; shade < 16; ++shade) {
                const int source = shirt + (shirt >= 128 ? 15 - shade : shade);
                std::copy_n(original.begin() + 3 * source, 3, palette.begin() + 3 * (band + shade));
            }
    }
    // ---- Header ----
    if (in.take<std::uint32_t>() != 0x4f504449u || in.take<std::int32_t>() != 6) // "IDPO"
        in.fail("is not a Quake MDL of version 6");
    const auto scale = in.take<Vec3>(), origin = in.take<Vec3>();
    in.block(sizeof(float) + sizeof(Vec3)); // bounding radius and eye position
    const auto skins = in.take<std::int32_t>(), width = in.take<std::int32_t>(), height = in.take<std::int32_t>();
    const auto vertexCount = in.take<std::int32_t>(), triangleCount = in.take<std::int32_t>();
    const auto frameCount = in.take<std::int32_t>();
    in.block(2 * sizeof(std::int32_t) + sizeof(float)); // sync type, flags and average triangle size
    const auto within = [](std::int32_t value, std::int32_t limit) { return value > 0 && value <= limit; };
    if (!within(skins, 64) || !within(width, kMaxSkinSide) || !within(height, kMaxSkinSide) ||
        !within(vertexCount, kMaxElements) || !within(triangleCount, kMaxElements) || !within(frameCount, kMaxElements))
        in.fail("has an implausible header");

    // ---- Skins: the first picture is used, the rest are skipped ----
    const auto pixels = static_cast<std::size_t>(width) * static_cast<std::size_t>(height);
    std::span<const std::uint8_t> skin;
    for (std::int32_t i = 0; i < skins; ++i) {
        std::int32_t pictures = 1;
        if (in.take<std::int32_t>() != 0) { // a group of animated skins
            pictures = in.take<std::int32_t>();
            if (!within(pictures, 64))
                in.fail("has an implausible skin group");
            in.block(static_cast<std::size_t>(pictures) * sizeof(float));
        }
        for (std::int32_t j = 0; j < pictures; ++j) {
            const auto picture = in.block(pixels);
            if (skin.empty())
                skin = picture;
        }
    }

    std::vector<SkinVertex> skinVertices(static_cast<std::size_t>(vertexCount));
    for (SkinVertex &v : skinVertices)
        v = in.take<SkinVertex>();
    std::vector<Triangle> triangles(static_cast<std::size_t>(triangleCount));
    for (Triangle &t : triangles) {
        t = in.take<Triangle>();
        if (std::ranges::any_of(t.vertex, [&](std::int32_t v) { return v < 0 || v >= vertexCount; }))
            in.fail("refers to a vertex it does not have");
    }

    // ---- Skin: palette indices to colours ----
    Model model;
    model.width = static_cast<std::uint32_t>(width) * detail;
    model.height = static_cast<std::uint32_t>(height) * detail;
    model.texels =
        refineSkin(skin, static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), palette, detail);
    // Every corner of a triangle gets its own vertex: a vertex on the seam lies at two places of the skin.
    struct Corner {
        float u, v;
    };
    std::vector<Corner> corners;
    corners.reserve(triangles.size() * 3);
    for (const Triangle &t : triangles)
        for (const std::int32_t index : t.vertex) {
            const SkinVertex &v = skinVertices[static_cast<std::size_t>(index)];
            // The back half of the skin lies half a picture to the right of the front half.
            const float s = float(v.s + (v.onSeam && !t.facesFront ? width / 2 : 0)) + .5f;
            corners.push_back({s / float(width), (float(v.t) + .5f) / float(height)});
        }

    // ---- Frames; groups of frames are flattened into the same list ----
    std::vector<Vec3> positions(static_cast<std::size_t>(vertexCount)), faces(triangles.size());
    std::vector<std::uint32_t> places(positions.size());                // where each vertex lies, packed
    std::unordered_map<std::uint32_t, std::vector<std::size_t>> around; // the faces that meet at a place
    const auto readFrame = [&] {
        if (model.frames.size() >= frameLimit) {
            in.block(2 * sizeof(PackedVertex) + 16 + positions.size() * sizeof(PackedVertex));
            return;
        }
        in.block(2 * sizeof(PackedVertex) + 16); // bounding box and name
        for (std::size_t i = 0; i < positions.size(); ++i) {
            const auto v = in.take<PackedVertex>();
            positions[i] = fromQuake(Vec3{float(v.x) * scale.x, float(v.y) * scale.y, float(v.z) * scale.z} + origin,
                                     stance == Stance::Standing ? kFeet : 0.f);
            places[i] = std::uint32_t{v.x} | std::uint32_t{v.y} << 8 | std::uint32_t{v.z} << 16;
        }
        // The file has a vertex for every place on the skin, so that wherever the skin has a seam two or more
        // of them share a place in space: the faces are gathered by place, not by vertex.
        around.clear();
        for (std::size_t i = 0; i < triangles.size(); ++i) {
            const auto at = [&](int k) { return positions[static_cast<std::size_t>(triangles[i].vertex[k])]; };
            faces[i] = cross(at(2) - at(0), at(1) - at(0)); // Quake winds its triangles clockwise
            for (const std::int32_t v : triangles[i].vertex)
                around[places[static_cast<std::size_t>(v)]].push_back(i);
        }
        Mesh &mesh = model.frames.emplace_back();
        mesh.vertices.reserve(triangles.size() * 3);
        mesh.indices.reserve(triangles.size() * 3);
        for (std::size_t i = 0; i < triangles.size(); ++i)
            for (std::size_t k = 0; k < 3; ++k) {
                const auto v = static_cast<std::size_t>(triangles[i].vertex[k]);
                // Smooth normals: of the faces around the corner, weighted by area, those that are not
                // turned away from its own face by more than the crease angle. A blade keeps its edge.
                const Vec3 own = normalize(faces[i]);
                Vec3 normal{};
                for (const std::size_t face : around[places[v]])
                    if (face == i || dot(normalize(faces[face]), own) > kCrease)
                        normal = normal + faces[face];
                mesh.indices.push_back(static_cast<std::uint32_t>(mesh.vertices.size()));
                mesh.vertices.push_back({positions[v], normalize(normal), corners[i * 3 + k].u, corners[i * 3 + k].v});
            }
    };
    for (std::int32_t i = 0; i < frameCount; ++i) {
        if (in.take<std::int32_t>() == 0) {
            readFrame();
            continue;
        }
        const auto members = in.take<std::int32_t>();
        if (!within(members, kMaxElements))
            in.fail("has an implausible frame group");
        in.block(2 * sizeof(PackedVertex) + static_cast<std::size_t>(members) * sizeof(float)); // box and timing
        for (std::int32_t j = 0; j < members; ++j)
            readFrame();
    }
    return model;
}
