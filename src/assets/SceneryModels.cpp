#include "assets/SceneryModels.h"
#include "assets/AssetCache.h"
#include "shaders/shared.h"
#include "world/Scene.h"

#include <cmath>
#include <cstdint>
#include <cstring>
#include <fstream>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

namespace {

constexpr std::uint32_t kMaxVertices = 262'144;
constexpr std::uint32_t kMaxIndices = 1'048'576;
constexpr std::uint32_t kMaxSkinDim = 2048;
constexpr std::uint32_t kMaxCompressedBytes = 32 * 1024 * 1024;

struct Header {
    char magic[4];
    std::uint32_t vertexCount;
    std::uint32_t indexCount;
    std::uint32_t skinWidth;
    std::uint32_t skinHeight;
    float minX, minY, minZ;
    float extX, extY, extZ;
    std::uint32_t compressedBytes;
};
static_assert(sizeof(Header) == 48);

std::uint16_t readU16(const std::uint8_t *p) {
    return static_cast<std::uint16_t>(p[0]) | static_cast<std::uint16_t>(static_cast<std::uint16_t>(p[1]) << 8);
}

std::int16_t readI16(const std::uint8_t *p) { return static_cast<std::int16_t>(readU16(p)); }

std::uint32_t readU32(const std::uint8_t *p) {
    return static_cast<std::uint32_t>(p[0]) | (static_cast<std::uint32_t>(p[1]) << 8) |
           (static_cast<std::uint32_t>(p[2]) << 16) | (static_cast<std::uint32_t>(p[3]) << 24);
}

std::vector<std::uint8_t> decompressLz4Block(const std::vector<std::uint8_t> &src, std::size_t expectedSize) {
    std::vector<std::uint8_t> dst(expectedSize);
    std::size_t sp = 0, dp = 0;
    while (sp < src.size()) {
        const std::uint8_t token = src[sp++];
        std::size_t litLen = token >> 4;
        if (litLen == 15) {
            for (;;) {
                if (sp >= src.size())
                    throw std::runtime_error("Truncated LZ4 literal length in scenery model");
                const std::uint8_t extra = src[sp++];
                litLen += extra;
                if (extra != 255)
                    break;
            }
        }
        if (sp + litLen > src.size() || dp + litLen > dst.size())
            throw std::runtime_error("Corrupt LZ4 literal run in scenery model");
        std::memcpy(dst.data() + dp, src.data() + sp, litLen);
        sp += litLen;
        dp += litLen;
        if (sp == src.size())
            break;
        if (sp + 2 > src.size())
            throw std::runtime_error("Truncated LZ4 match offset in scenery model");
        const std::size_t offset = readU16(src.data() + sp);
        sp += 2;
        if (offset == 0 || offset > dp)
            throw std::runtime_error("Invalid LZ4 match offset in scenery model");
        std::size_t matchLen = (token & 0x0Fu) + 4;
        if ((token & 0x0Fu) == 15) {
            for (;;) {
                if (sp >= src.size())
                    throw std::runtime_error("Truncated LZ4 match length in scenery model");
                const std::uint8_t extra = src[sp++];
                matchLen += extra;
                if (extra != 255)
                    break;
            }
        }
        if (dp + matchLen > dst.size())
            throw std::runtime_error("Corrupt LZ4 match run in scenery model");
        for (std::size_t i = 0; i < matchLen; ++i) {
            dst[dp] = dst[dp - offset];
            ++dp;
        }
    }
    if (dp != expectedSize)
        throw std::runtime_error("Unexpected decompressed size in scenery model");
    return dst;
}

AssetCache::SceneryModel loadSceneryFile(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary);
    if (!file)
        throw std::runtime_error("Cannot open scenery model " + path.filename().string());

    Header h{};
    if (!file.read(reinterpret_cast<char *>(&h), sizeof(h)) || std::memcmp(h.magic, "SMD1", 4) != 0)
        throw std::runtime_error("Invalid scenery model header in " + path.filename().string());

    if (h.vertexCount < 3 || h.vertexCount > kMaxVertices || h.indexCount < 3 || h.indexCount > kMaxIndices ||
        h.indexCount % 3 != 0 || !h.skinWidth || h.skinWidth > kMaxSkinDim || !h.skinHeight ||
        h.skinHeight > kMaxSkinDim || !std::isfinite(h.minX) || !std::isfinite(h.minY) || !std::isfinite(h.minZ) ||
        !std::isfinite(h.extX) || !std::isfinite(h.extY) || !std::isfinite(h.extZ) || h.extX < 0.f || h.extY < 0.f ||
        h.extZ < 0.f || h.compressedBytes > kMaxCompressedBytes)
        throw std::runtime_error("Out-of-range scenery model dimensions in " + path.filename().string());

    const bool shortIndices = h.vertexCount <= 65'535u;
    const std::size_t vertexBytes = std::size_t(h.vertexCount) * 16;
    const std::size_t indexBytes = std::size_t(h.indexCount) * (shortIndices ? 2 : 4);
    const std::size_t texelCount = std::size_t(h.skinWidth) * h.skinHeight;
    const std::size_t texelBytes = texelCount * 4;
    const std::size_t payloadBytes = vertexBytes + indexBytes + texelBytes;

    std::vector<std::uint8_t> payload;
    if (h.compressedBytes == 0) {
        payload.resize(payloadBytes);
        if (!file.read(reinterpret_cast<char *>(payload.data()), static_cast<std::streamsize>(payloadBytes)))
            throw std::runtime_error("Truncated scenery model payload in " + path.filename().string());
    } else {
        std::vector<std::uint8_t> compressed(h.compressedBytes);
        if (!file.read(reinterpret_cast<char *>(compressed.data()), static_cast<std::streamsize>(h.compressedBytes)))
            throw std::runtime_error("Truncated compressed scenery model in " + path.filename().string());
        payload = decompressLz4Block(compressed, payloadBytes);
    }
    if (file.peek() != std::char_traits<char>::eof())
        throw std::runtime_error("Trailing bytes in scenery model " + path.filename().string());

    auto mesh = std::make_shared<Mesh>();
    mesh->vertices.resize(h.vertexCount);
    const std::uint8_t *vp = payload.data();
    constexpr float kInvU16 = 1.f / 65535.f;
    constexpr float kInvI16 = 1.f / 32767.f;
    for (std::uint32_t i = 0; i < h.vertexCount; ++i, vp += 16) {
        const Vec3 pos{h.minX + h.extX * (float(readU16(vp)) * kInvU16),
                       h.minY + h.extY * (float(readU16(vp + 2)) * kInvU16),
                       h.minZ + h.extZ * (float(readU16(vp + 4)) * kInvU16)};
        const float u = float(readU16(vp + 6)) * kInvU16;
        const float v = float(readU16(vp + 8)) * kInvU16;
        const Vec3 rawN{float(readI16(vp + 10)) * kInvI16, float(readI16(vp + 12)) * kInvI16,
                        float(readI16(vp + 14)) * kInvI16};
        const Vec3 n = dot(rawN, rawN) > 1e-12f ? normalize(rawN) : Vec3{0, 1, 0};
        mesh->vertices[i] = {pos, n, u, v};
    }

    mesh->indices.resize(h.indexCount);
    const std::uint8_t *ip = payload.data() + vertexBytes;
    if (shortIndices) {
        for (std::uint32_t i = 0; i < h.indexCount; ++i, ip += 2) {
            const std::uint32_t idx = readU16(ip);
            if (idx >= h.vertexCount)
                throw std::runtime_error("Out-of-bounds triangle index in " + path.filename().string());
            mesh->indices[i] = idx;
        }
    } else {
        for (std::uint32_t i = 0; i < h.indexCount; ++i, ip += 4) {
            const std::uint32_t idx = readU32(ip);
            if (idx >= h.vertexCount)
                throw std::runtime_error("Out-of-bounds triangle index in " + path.filename().string());
            mesh->indices[i] = idx;
        }
    }

    std::vector<std::uint32_t> texels(texelCount);
    const std::uint8_t *tp = payload.data() + vertexBytes + indexBytes;
    for (std::size_t i = 0; i < texelCount; ++i, tp += 4)
        texels[i] = readU32(tp);

    return {std::move(mesh), {h.skinWidth, h.skinHeight, std::move(texels)}};
}

} // namespace

void addSceneryModels(Scene &scene, const std::filesystem::path &assets, AssetCache &cache) {
    if (scene.sceneryMounts.empty())
        return;

    std::map<std::string, Skin, std::less<>> boundSkins;
    std::map<std::string, std::uint32_t, std::less<>> boundDirectMeshes;

    for (const auto &mount : scene.sceneryMounts) {
        auto it = cache.scenery.find(mount.model);
        if (it == cache.scenery.end()) {
            auto loaded = loadSceneryFile(assets / "models" / (mount.model + ".smdl"));
            it = cache.scenery.emplace(mount.model, std::move(loaded)).first;
        }
        const auto &entry = it->second;

        Skin skin{};
        if (auto sit = boundSkins.find(mount.model); sit != boundSkins.end()) {
            skin = sit->second;
        } else {
            skin = entry.skin.append(scene);
            boundSkins.emplace(mount.model, skin);
        }

        std::uint32_t meshId{};
        const bool directDecoration =
            mount.motion == Motion::Decoration && dot(mount.offset, mount.offset) == 0.f;
        if (directDecoration) {
            if (auto mit = boundDirectMeshes.find(mount.model); mit != boundDirectMeshes.end()) {
                meshId = mit->second;
            } else {
                meshId = static_cast<std::uint32_t>(scene.meshes.size());
                scene.meshes.push_back(entry.mesh);
                boundDirectMeshes.emplace(mount.model, meshId);
            }
        } else {
            auto transformed = std::make_shared<Mesh>(*entry.mesh);
            if (mount.motion == Motion::Decoration) {
                for (auto &v : transformed->vertices)
                    v.position = v.position + mount.offset;
            } else {
                for (auto &v : transformed->vertices) {
                    v.position = mount.frame.origin + mount.frame.toWorld(v.position + mount.offset);
                    v.normal = normalize(mount.frame.toWorld(v.normal));
                }
            }
            meshId = static_cast<std::uint32_t>(scene.meshes.size());
            scene.meshes.push_back(std::move(transformed));
        }

        scene.instances.push_back({.mesh = meshId,
                                   .albedo = mount.albedo,
                                   .reflectivity = .05f,
                                   .material = gpu::kPaint,
                                   .mask = 1,
                                   .motion = mount.motion,
                                   .firstRoom = mount.firstRoom,
                                   .lastRoom = mount.lastRoom,
                                   .motionIndex = mount.motionIndex,
                                   .skin = skin});
    }
}
