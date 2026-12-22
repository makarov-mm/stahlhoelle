#include "assets/WallPanels.h"
#include "assets/AssetCache.h"
#include "assets/Skin.h"
#include "levels/LevelThemes.h"
#include "world/Scene.h"

#include <algorithm>
#include <array>
#include <stdexcept>
#ifdef _WIN32
#include "platform/windows/Window.h"
#include <wincodec.h>
#include <wrl/client.h>

#pragma comment(lib, "windowscodecs.lib")
#else
#include <png.h>
#endif

namespace {
constexpr unsigned kMaxPanelDimension = 2048;
#ifdef _WIN32
using Microsoft::WRL::ComPtr;
std::vector<std::uint32_t> readPixels(IWICImagingFactory *factory, const std::filesystem::path &path, unsigned &w, unsigned &h) {
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> convert;

    if (FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
                                                  &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h || w > kMaxPanelDimension || h > kMaxPanelDimension ||
        FAILED(factory->CreateFormatConverter(&convert)) ||
        FAILED(convert->Initialize(frame.Get(), GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone, nullptr, 0,
                                   WICBitmapPaletteTypeCustom)))
        throw std::runtime_error("Cannot decode wall panel " + path.filename().string());
    std::vector<std::uint32_t> pixels(std::size_t(w) * h);
    if (FAILED(convert->CopyPixels(nullptr, w * 4, w * h * 4, reinterpret_cast<BYTE *>(pixels.data()))))
        throw std::runtime_error("Cannot read wall panel pixels");
    return pixels;
}
#else
std::vector<std::uint32_t> readPixels(const std::filesystem::path &path, unsigned &w, unsigned &h) {
    png_image image{};
    image.version = PNG_IMAGE_VERSION;
    struct Cleanup {
        png_image *image;
        ~Cleanup() { png_image_free(image); }
    } cleanup{&image};
    if (!png_image_begin_read_from_file(&image, path.c_str()) || image.width > kMaxPanelDimension || image.height > kMaxPanelDimension)
        throw std::runtime_error("Cannot decode wall panel " + path.string());
    w = image.width;
    h = image.height;
    image.format = PNG_FORMAT_RGBA;
    std::vector<std::uint32_t> pixels(size_t(w) * h);
    if (!png_image_finish_read(&image, nullptr, pixels.data(), 0, nullptr))
        throw std::runtime_error("Cannot read wall panel " + path.string());
    return pixels;
}
#endif
#ifdef _WIN32
struct Apartment {
    HRESULT status = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    ~Apartment() {
        if (SUCCEEDED(status))
            CoUninitialize();
    }
};
#endif
} // namespace

void addWallPanels(Scene &scene, const std::filesystem::path &assets, AssetCache &cache) {
#ifdef _WIN32
    Apartment apartment;
    ComPtr<IWICImagingFactory> factory;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory))))
        throw std::runtime_error("Windows imaging component is unavailable");
    const auto decode = [&](const auto &path, auto &w, auto &h) { return readPixels(factory.Get(), path, w, h); };
#else
    const auto decode = readPixels;
#endif
    constexpr std::array names{"comp1_4", "aqmetl01", "grk_arch_tcap", "plank4", "gig1_skull", "aqconc03"};
    std::array<Skin, names.size()> skins{};
    for (int id = sector::signalRelay; id < std::ssize(sectors); ++id) {
        if (!scene.includes(id))
            continue;
        const Sector &s = sectors[id];
        if (s.stairwell)
            continue;
        const float preferredSide = s.compound() && s.bay.x1 == s.x1 ? -1.f : 1.f;
        const float preferredPlane = s.mainSection.x1 > s.mainSection.x0
                                         ? (preferredSide > 0 ? s.bay.x0 : s.bay.x1)
                                         : (preferredSide > 0 ? s.x0 : s.x1);
        const float preferredZ =
            s.compound() ? s.bay.centre().z : s.centre().z + (currentLayout != LayoutVersion::Wings ? 8.f : -5.f);
        const float y = s.compound() ? s.roof - 1.3f : std::min(s.base + 3.4f, s.roof - 1.3f);

        struct Spot {
            Vec3 at, across, normal;
            int rank = 99;
        } best;

        const auto clearOfDoors = [&](bool alongX, float plane, float along, Vec3 pos) {
            for (const auto doorIndex : roomDoors[id]) {
                const Door &d = doors[doorIndex];
                if (currentLayout >= LayoutVersion::Storeys && std::abs(d.base - s.base) > 3.5f)
                    continue;
                if (d.alongX == alongX && std::abs((alongX ? d.z : d.x) - plane) < .45f) {
                    if (std::abs((alongX ? d.x : d.z) - along) < doorHalfWidth + 2.15f)
                        return false;
                } else if (std::hypot(pos.x - d.x, pos.z - d.z) < doorHalfWidth + 1.85f) {
                    return false;
                }
            }
            return true;
        };

        s.perimeter([&](bool alongX, float plane, float lo, float hi, float inward) {
            if (hi - lo < 4.4f)
                return;
            const float mid = (lo + hi) * .5f;
            const std::array<float, 4> candidates{!alongX ? preferredZ : mid, mid, lo + 2.5f, hi - 2.5f};
            for (std::size_t c = 0; c < candidates.size(); ++c) {
                const float along = candidates[c];
                if (along < lo + 2.2f || along > hi - 2.2f)
                    continue;
                const Vec3 pos = alongX ? Vec3{along, y, plane + .30f * inward}
                                        : Vec3{plane + .30f * inward, y, along};
                if (!clearOfDoors(alongX, plane, along, pos))
                    continue;
                const int rank = alongX                                                           ? 3
                                 : (inward == preferredSide && std::abs(plane - preferredPlane) < .05f && c == 0) ? 0
                                 : (inward == preferredSide)                                      ? 1
                                                                                                  : 2;
                if (rank < best.rank) {
                    const Vec3 normal = alongX ? Vec3{0, 0, inward} : Vec3{inward, 0, 0};
                    best = {pos, Vec3{normal.z, 0, -normal.x} * 1.7f, normal, rank};
                }
            }
        });
        if (best.rank == 99)
            continue;

        const auto index = kLevelThemes[s.level].wallPanel;
        if (!skins[index].width) {
            const std::string name = names[index];
            auto it = cache.panels.find(name);
            if (it == cache.panels.end()) {
                constexpr unsigned scale = 4;
                unsigned w{}, h{};
                auto pixels = decode(assets / "panels" / (name + ".png"), w, h);
                AssetCache::Surface surface{w * scale, h * scale, refineRgba(pixels, w, h, scale), {}};
                it = cache.panels.emplace(name, std::move(surface)).first;
            }
            skins[index] = it->second.append(scene);
        }
        const Vec3 up{0, 1.05f, 0};
        Mesh mesh;
        mesh.vertices = {{best.at - best.across + up, best.normal, 0, 0},
                         {best.at + best.across + up, best.normal, 1, 0},
                         {best.at + best.across - up, best.normal, 1, 1},
                         {best.at - best.across - up, best.normal, 0, 1}};
        mesh.indices = {0, 2, 1, 0, 3, 2};
        scene.instances.push_back({.mesh = static_cast<std::uint32_t>(scene.meshes.size()),
                                   .albedo = {1.3f, 1.3f, 1.3f},
                                   .reflectivity = .03f,
                                   .material = gpu::kPaint,
                                   .mask = 1,
                                   .motion = Motion::Fixed,
                                   .firstRoom = id,
                                   .lastRoom = id,
                                   .skin = skins[index]});
        scene.meshes.push_back(std::make_shared<Mesh>(std::move(mesh)));
    }
}
