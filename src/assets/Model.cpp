#include "assets/Model.h"

#include "core/Parallel.h"
#include "assets/Skin.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <span>
#include <stdexcept>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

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

struct CornerUv {
    float u{}, v{};
};

struct WorkTri {
    std::array<std::uint32_t, 3> canon{};
    std::array<CornerUv, 3> uv{};
};

// Quake has X forward, Y left and Z up.
constexpr Vec3 fromQuake(Vec3 q, float lift) {
    return {q.x * kMetresPerUnit, (q.z + lift) * kMetresPerUnit, -q.y * kMetresPerUnit};
}

std::uint64_t edgeKey(std::uint32_t a, std::uint32_t b) {
    const auto lo = std::min(a, b), hi = std::max(a, b);
    return (static_cast<std::uint64_t>(lo) << 32) | hi;
}

float smoothStep(float edge0, float edge1, float x) {
    const float t = std::clamp((x - edge0) / (edge1 - edge0), 0.f, 1.f);
    return t * t * (3.f - 2.f * t);
}

// Precomputed topological adjacency for one subdivision level (shared across all animation frames of a model).
struct Topology {
    struct EdgeInfo {
        std::uint32_t lo{}, hi{};
        std::int32_t face0 = -1, face1 = -1;
        std::uint8_t corner0Lo{}, corner0Hi{}, corner1Lo{}, corner1Hi{};
        bool manifold = false;
    };
    std::uint32_t canonCount{};
    std::vector<WorkTri> tris;
    std::vector<std::vector<std::uint32_t>> vertFaces;
    std::vector<std::vector<std::uint32_t>> vertNeighbors;
    std::vector<bool> vertBoundary;
    std::vector<EdgeInfo> edges;
    std::vector<std::array<std::uint32_t, 3>> triEdges; // edge index for (0,1), (1,2), (2,0)
};

Topology buildTopology(std::uint32_t canonCount, std::vector<WorkTri> tris) {
    Topology topo;
    topo.canonCount = canonCount;
    topo.tris = std::move(tris);
    topo.vertFaces.resize(canonCount);
    topo.vertNeighbors.resize(canonCount);
    topo.vertBoundary.assign(canonCount, false);
    topo.triEdges.resize(topo.tris.size());

    std::unordered_map<std::uint64_t, std::uint32_t> edgeMap;
    edgeMap.reserve(topo.tris.size() * 2);

    for (std::uint32_t f = 0; f < static_cast<std::uint32_t>(topo.tris.size()); ++f) {
        const auto &c = topo.tris[f].canon;
        for (int k = 0; k < 3; ++k)
            topo.vertFaces[c[k]].push_back(f);
        for (int k = 0; k < 3; ++k) {
            const int m = (k + 1) % 3;
            const std::uint32_t a = c[k], b = c[m];
            const std::uint32_t lo = std::min(a, b), hi = std::max(a, b);
            const std::uint8_t cLo = static_cast<std::uint8_t>(a == lo ? k : m);
            const std::uint8_t cHi = static_cast<std::uint8_t>(a == lo ? m : k);
            const auto [it, inserted] = edgeMap.try_emplace(edgeKey(lo, hi), static_cast<std::uint32_t>(topo.edges.size()));
            if (inserted) {
                topo.edges.push_back({.lo = lo,
                                      .hi = hi,
                                      .face0 = static_cast<std::int32_t>(f),
                                      .corner0Lo = cLo,
                                      .corner0Hi = cHi,
                                      .manifold = false});
                if (lo != hi) {
                    topo.vertNeighbors[lo].push_back(hi);
                    topo.vertNeighbors[hi].push_back(lo);
                }
            } else {
                auto &e = topo.edges[it->second];
                if (e.face1 < 0) {
                    e.face1 = static_cast<std::int32_t>(f);
                    e.corner1Lo = cLo;
                    e.corner1Hi = cHi;
                    e.manifold = (lo != hi);
                } else {
                    e.manifold = false; // non-manifold junction: treat as sharp crease
                }
            }
            topo.triEdges[f][k] = it->second;
        }
    }
    for (const auto &e : topo.edges) {
        if (!e.manifold) {
            topo.vertBoundary[e.lo] = true;
            topo.vertBoundary[e.hi] = true;
        }
    }
    return topo;
}

Topology subdivideTopology(const Topology &in) {
    const std::uint32_t baseCanon = in.canonCount;
    std::vector<WorkTri> nextTris;
    nextTris.reserve(in.tris.size() * 4);
    for (std::size_t f = 0; f < in.tris.size(); ++f) {
        const WorkTri &t = in.tris[f];
        const auto &e = in.triEdges[f];
        const std::uint32_t m01 = baseCanon + e[0];
        const std::uint32_t m12 = baseCanon + e[1];
        const std::uint32_t m20 = baseCanon + e[2];
        const auto midUv = [](CornerUv a, CornerUv b) -> CornerUv { return {(a.u + b.u) * .5f, (a.v + b.v) * .5f}; };
        const CornerUv uv01 = midUv(t.uv[0], t.uv[1]);
        const CornerUv uv12 = midUv(t.uv[1], t.uv[2]);
        const CornerUv uv20 = midUv(t.uv[2], t.uv[0]);

        nextTris.push_back({{t.canon[0], m01, m20}, {t.uv[0], uv01, uv20}});
        nextTris.push_back({{m01, t.canon[1], m12}, {uv01, t.uv[1], uv12}});
        nextTris.push_back({{m20, m12, t.canon[2]}, {uv20, uv12, t.uv[2]}});
        nextTris.push_back({{m01, m12, m20}, {uv01, uv12, uv20}});
    }
    return buildTopology(baseCanon + static_cast<std::uint32_t>(in.edges.size()), std::move(nextTris));
}

void computeFaceAndCornerNormals(const Topology &topo, std::span<const Vec3> cPos, std::vector<Vec3> &areaFaces,
                                 std::vector<Vec3> &unitFaces, std::vector<std::array<Vec3, 3>> &cornerNormals) {
    const std::size_t nTris = topo.tris.size();
    areaFaces.resize(nTris);
    unitFaces.resize(nTris);
    cornerNormals.resize(nTris);
    for (std::size_t i = 0; i < nTris; ++i) {
        const auto &c = topo.tris[i].canon;
        // Quake winds its triangles clockwise.
        const Vec3 area = cross(cPos[c[2]] - cPos[c[0]], cPos[c[1]] - cPos[c[0]]);
        areaFaces[i] = area;
        unitFaces[i] = normalize(area);
    }
    for (std::size_t i = 0; i < nTris; ++i) {
        const Vec3 own = unitFaces[i];
        for (int k = 0; k < 3; ++k) {
            const std::uint32_t cv = topo.tris[i].canon[k];
            Vec3 normal{};
            for (const std::uint32_t face : topo.vertFaces[cv])
                if (face == i || dot(unitFaces[face], own) > kCrease)
                    normal = normal + areaFaces[face];
            cornerNormals[i][k] = normalize(normal);
        }
    }
}

// Gentle volume-preserving Taubin (lambda/mu) fairing on smooth interior vertices to remove 8-bit MDL coordinate
// quantization staircase facets without shrinking thin limbs, moving grounded soles or dulling blades/sights.
void fairQuantizedPositions(const Topology &topo, std::vector<Vec3> &cPos, std::span<const Vec3> unitFaces) {
    std::vector<float> smoothWeight(topo.canonCount, 0.f);
    for (std::uint32_t v = 0; v < topo.canonCount; ++v) {
        if (topo.vertBoundary[v] || topo.vertNeighbors[v].size() < 3 || topo.vertFaces[v].size() < 3)
            continue;
        float minDot = 1.f;
        const auto &inc = topo.vertFaces[v];
        for (std::size_t a = 0; a < inc.size(); ++a)
            for (std::size_t b = a + 1; b < inc.size(); ++b)
                minDot = std::min(minDot, dot(unitFaces[inc[a]], unitFaces[inc[b]]));
        smoothWeight[v] = smoothStep(.52f, .80f, minDot);
    }

    std::vector<Vec3> scratch(topo.canonCount);
    const auto laplacianStep = [&](float factor) {
        scratch = cPos;
        for (std::uint32_t v = 0; v < topo.canonCount; ++v) {
            const float w = smoothWeight[v];
            if (w <= 0.f)
                continue;
            const auto &nbrs = topo.vertNeighbors[v];
            Vec3 avg{};
            for (const std::uint32_t n : nbrs)
                avg = avg + cPos[n];
            avg = avg * (1.f / static_cast<float>(nbrs.size()));
            scratch[v] = cPos[v] + (avg - cPos[v]) * (factor * w);
        }
        cPos.swap(scratch);
    };
    laplacianStep(+.25f);
    laplacianStep(-.26f);
}

// Watertight curved PN-triangle position subdivision: every undirected canonical edge computes a single symmetric
// cubic-Bezier midpoint, weighted smoothly above `kCrease` so UV seams never crack and sharp creases stay sharp.
std::vector<Vec3> subdividePositions(const Topology &topo, std::span<const Vec3> cPos, std::span<const Vec3> unitFaces,
                                     std::span<const std::array<Vec3, 3>> cornerNormals) {
    std::vector<Vec3> nextPos(topo.canonCount + topo.edges.size());
    std::copy(cPos.begin(), cPos.end(), nextPos.begin());

    for (std::size_t eIdx = 0; eIdx < topo.edges.size(); ++eIdx) {
        const auto &e = topo.edges[eIdx];
        const Vec3 pLo = cPos[e.lo], pHi = cPos[e.hi];
        const Vec3 linearMid = (pLo + pHi) * .5f;
        Vec3 curvedMid = linearMid;
        if (e.manifold && e.face0 >= 0 && e.face1 >= 0) {
            const float faceAgree = dot(unitFaces[static_cast<std::size_t>(e.face0)],
                                        unitFaces[static_cast<std::size_t>(e.face1)]);
            const float curveWeight = smoothStep(kCrease, kCrease + .24f, faceAgree);
            if (curveWeight > 0.f) {
                const Vec3 nLo = normalize(cornerNormals[static_cast<std::size_t>(e.face0)][e.corner0Lo] +
                                           cornerNormals[static_cast<std::size_t>(e.face1)][e.corner1Lo]);
                const Vec3 nHi = normalize(cornerNormals[static_cast<std::size_t>(e.face0)][e.corner0Hi] +
                                           cornerNormals[static_cast<std::size_t>(e.face1)][e.corner1Hi]);
                const Vec3 edge = pHi - pLo;
                // Symmetric cubic Bezier midpoint at t = 0.5 from tangent-plane control points b1 and b2.
                const Vec3 lift = (nLo * dot(edge, nLo) - nHi * dot(edge, nHi)) * (-.125f * curveWeight);
                curvedMid = linearMid + lift;
            }
        }
        nextPos[topo.canonCount + eIdx] = curvedMid;
    }
    return nextPos;
}

// These two skins paint stains into the base material, even before the first hit.
// Remap indices before filtering so the soldier's red flecks also lose their emissive bit.
void toneDownStains(const std::filesystem::path &name, std::span<const std::uint8_t> &skin,
                    std::vector<std::uint8_t> &storage) {
    const bool soldier = name == "soldier.mdl";
    if (!soldier && name != "dog.mdl")
        return;
    constexpr int stain = 64, copper = 96, canvas = 160, fieldGrey = 176, bandSize = 16, glowingStain = 224;
    storage.assign(skin.begin(), skin.end());
    for (auto &index : storage) {
        if (index >= stain && index < stain + bandSize) {
            // The cloth ramps run from light to dark. Keep the shading in their darker half.
            const int material = soldier ? fieldGrey : canvas;
            index = static_cast<std::uint8_t>(material + bandSize - 1 - (index - stain) / 2);
        } else if (soldier && index >= copper && index < copper + bandSize) {
            // The lighter flecks on the trousers use the same ramp as oxidised copper.
            index = static_cast<std::uint8_t>(canvas + bandSize - 1 - (index - copper));
        } else if (soldier && index == glowingStain)
            index = fieldGrey + 8;
    }
    skin = storage;
}

} // namespace

Model loadModel(const std::filesystem::path &file, const std::filesystem::path &paletteFile, Stance stance,
                unsigned detail, unsigned frameLimit, int shirt, unsigned subdivisions) {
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

    // ---- Skin: palette indices to refined high-resolution texels (capped at 4096 per side) ----
    unsigned effectiveDetail = std::max(1u, detail);
    while (effectiveDetail > 1u && (std::uint64_t(width) * effectiveDetail > 4096u ||
                                    std::uint64_t(height) * effectiveDetail > 4096u))
        effectiveDetail /= 2u;

    Model model;
    model.width = static_cast<std::uint32_t>(width) * effectiveDetail;
    model.height = static_cast<std::uint32_t>(height) * effectiveDetail;
    std::vector<std::uint8_t> adjustedSkin;
    toneDownStains(file.filename(), skin, adjustedSkin);
    model.texels = refineSkin(skin, static_cast<std::uint32_t>(width), static_cast<std::uint32_t>(height), palette,
                              effectiveDetail);

    // ---- Read raw packed frames first so seam-twin vertices are unified across all frames ----
    std::vector<std::vector<PackedVertex>> rawFrames;
    const auto collectRawFrame = [&] {
        if (rawFrames.size() >= frameLimit) {
            in.block(2 * sizeof(PackedVertex) + 16 + static_cast<std::size_t>(vertexCount) * sizeof(PackedVertex));
            return;
        }
        in.block(2 * sizeof(PackedVertex) + 16); // bounding box and name
        auto &verts = rawFrames.emplace_back(static_cast<std::size_t>(vertexCount));
        for (PackedVertex &v : verts)
            v = in.take<PackedVertex>();
    };
    for (std::int32_t i = 0; i < frameCount; ++i) {
        if (in.take<std::int32_t>() == 0) {
            collectRawFrame();
            continue;
        }
        const auto members = in.take<std::int32_t>();
        if (!within(members, kMaxElements))
            in.fail("has an implausible frame group");
        in.block(2 * sizeof(PackedVertex) + static_cast<std::size_t>(members) * sizeof(float));
        for (std::int32_t j = 0; j < members; ++j)
            collectRawFrame();
    }

    if (rawFrames.empty())
        return model;

    // Two MDL vertices share a canonical 3D vertex iff they occupy the exact same packed coordinates in every
    // loaded frame (i.e. UV-seam duplicates, never an accidental single-frame limb contact).
    std::vector<std::uint32_t> vertToCanon(static_cast<std::size_t>(vertexCount));
    std::vector<std::size_t> canonRep;
    canonRep.reserve(static_cast<std::size_t>(vertexCount));
    std::unordered_map<std::uint32_t, std::vector<std::uint32_t>> firstFrameBuckets;
    firstFrameBuckets.reserve(static_cast<std::size_t>(vertexCount));
    for (std::size_t v = 0; v < static_cast<std::size_t>(vertexCount); ++v) {
        const PackedVertex p0 = rawFrames[0][v];
        const std::uint32_t key0 = std::uint32_t{p0.x} | (std::uint32_t{p0.y} << 8) | (std::uint32_t{p0.z} << 16);
        auto &bucket = firstFrameBuckets[key0];
        std::uint32_t matched = UINT32_MAX;
        for (const std::uint32_t cId : bucket) {
            const std::size_t rep = canonRep[cId];
            bool allEqual = true;
            for (std::size_t f = 1; f < rawFrames.size(); ++f) {
                const PackedVertex a = rawFrames[f][v], b = rawFrames[f][rep];
                if (a.x != b.x || a.y != b.y || a.z != b.z) {
                    allEqual = false;
                    break;
                }
            }
            if (allEqual) {
                matched = cId;
                break;
            }
        }
        if (matched == UINT32_MAX) {
            matched = static_cast<std::uint32_t>(canonRep.size());
            canonRep.push_back(v);
            bucket.push_back(matched);
        }
        vertToCanon[v] = matched;
    }

    // Build level-0 and subdivided topologies once for the entire model.
    std::vector<WorkTri> baseTris(triangles.size());
    for (std::size_t i = 0; i < triangles.size(); ++i) {
        const Triangle &t = triangles[i];
        for (int k = 0; k < 3; ++k) {
            const auto vIdx = static_cast<std::size_t>(t.vertex[k]);
            const SkinVertex &sv = skinVertices[vIdx];
            const float s = float(sv.s + (sv.onSeam && !t.facesFront ? width / 2 : 0)) + .5f;
            baseTris[i].canon[k] = vertToCanon[vIdx];
            baseTris[i].uv[k] = {s / float(width), (float(sv.t) + .5f) / float(height)};
        }
    }

    // Models that already ship >= 550 triangles need only 1 pass (~3,000 curved triangles) to match 200-triangle
    // models at 2 passes (~3,200 curved triangles), keeping BVH memory lean while smoothing every silhouette.
    const unsigned maxPasses = triangles.size() >= 550 ? 1u : 2u;
    const unsigned levels = std::min(subdivisions, maxPasses);
    std::vector<Topology> chain;
    chain.reserve(levels + 1);
    chain.push_back(buildTopology(static_cast<std::uint32_t>(canonRep.size()), std::move(baseTris)));
    for (unsigned lvl = 0; lvl < levels; ++lvl)
        chain.push_back(subdivideTopology(chain.back()));

    // ---- Reconstruct, de-quantize and PN-subdivide each key frame ----
    // The key frames share the topology and nothing else, so they are worked out side by side.
    model.frames.resize(rawFrames.size());
    const float lift = stance == Stance::Standing ? kFeet : 0.f;

    parallelFor(rawFrames.size(), [&](std::size_t frame) {
        const auto &raw = rawFrames[frame];
        std::vector<Vec3> areaFaces, unitFaces;
        std::vector<std::array<Vec3, 3>> cornerNormals;
        std::vector<Vec3> cPos(canonRep.size());
        for (std::size_t c = 0; c < canonRep.size(); ++c) {
            const PackedVertex pv = raw[canonRep[c]];
            cPos[c] = fromQuake(Vec3{float(pv.x) * scale.x, float(pv.y) * scale.y, float(pv.z) * scale.z} + origin,
                                lift);
        }

        computeFaceAndCornerNormals(chain[0], cPos, areaFaces, unitFaces, cornerNormals);
        if (levels > 0) {
            fairQuantizedPositions(chain[0], cPos, unitFaces);
            computeFaceAndCornerNormals(chain[0], cPos, areaFaces, unitFaces, cornerNormals);
        }
        for (unsigned lvl = 0; lvl < levels; ++lvl) {
            cPos = subdividePositions(chain[lvl], cPos, unitFaces, cornerNormals);
            computeFaceAndCornerNormals(chain[lvl + 1], cPos, areaFaces, unitFaces, cornerNormals);
        }

        const Topology &finalTopo = chain.back();
        Mesh &mesh = model.frames[frame];
        mesh.vertices.reserve(finalTopo.tris.size() * 3);
        mesh.indices.reserve(finalTopo.tris.size() * 3);
        for (std::size_t i = 0; i < finalTopo.tris.size(); ++i) {
            const WorkTri &wt = finalTopo.tris[i];
            for (int k = 0; k < 3; ++k) {
                mesh.indices.push_back(static_cast<std::uint32_t>(mesh.vertices.size()));
                mesh.vertices.push_back({cPos[wt.canon[k]], cornerNormals[i][k], wt.uv[k].u, wt.uv[k].v});
            }
        }
    });
    return model;
}
