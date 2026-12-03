#include "Scene.h"

#include <algorithm>
#include <array>
#include <stdexcept>
#ifdef _WIN32
#include "Window.h"
#include <wincodec.h>
#include <wrl/client.h>

#pragma comment(lib, "windowscodecs.lib")
#else
#include <png.h>
#endif

namespace {
#ifdef _WIN32
using Microsoft::WRL::ComPtr;
std::vector<std::uint32_t> readPixels(IWICImagingFactory *factory, const std::filesystem::path &path, unsigned &w, unsigned &h) {
    ComPtr<IWICBitmapDecoder> decoder;
    ComPtr<IWICBitmapFrameDecode> frame;
    ComPtr<IWICFormatConverter> convert;

    if (FAILED(factory->CreateDecoderFromFilename(path.c_str(), nullptr, GENERIC_READ, WICDecodeMetadataCacheOnDemand,
                                                  &decoder)) ||
        FAILED(decoder->GetFrame(0, &frame)) || FAILED(frame->GetSize(&w, &h)) || !w || !h || w > 2048 || h > 2048 ||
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
    if (!png_image_begin_read_from_file(&image, path.c_str()) || image.width > 2048 || image.height > 2048)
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
Skin appendPanel(Scene &scene, const std::vector<std::uint32_t> &pixels, unsigned w, unsigned h) {
    Skin skin{static_cast<std::uint32_t>(scene.texels.size()), w, h};
    for (auto pixel : pixels) {
        const unsigned r = pixel & 255u, g = (pixel >> 8) & 255u, b = (pixel >> 16) & 255u;
        const unsigned height = (r * 3 + g * 6 + b) / 20;
        scene.texels.push_back((pixel & 0xffffffu) | (height << 24));
    }
    return skin;
}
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

void addWallPanels(Scene &scene, const std::filesystem::path &assets) {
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
    std::array<Skin, names.size()> skins;
    for (std::size_t i = 0; i < skins.size(); ++i) {
        unsigned w{}, h{};
        auto pixels = decode(assets / "panels" / (std::string(names[i]) + ".png"), w, h);
        skins[i] = appendPanel(scene, pixels, w, h);
    }
    constexpr std::array<int, 9> byLevel{0, 1, 2, 5, 0, 4, 1, 3, 4};
    for (int id = sector::signalRelay; id < std::ssize(sectors); ++id) {
        const Sector &s = sectors[id];
        const float side = s.compound() && s.bay.x1 == s.x1 ? -1.f : 1.f;
        Vec3 at{side > 0 ? s.x0 + .30f : s.x1 - .30f, s.compound() ? s.roof - 1.3f : 4.6f,
                      s.compound() ? s.bay.centre().z
                                   : s.centre().z + (currentLayout != LayoutVersion::Wings ? 8.f : -5.f)};
        if (s.mainSection.x1 > s.mainSection.x0)
            at.x = side > 0 ? s.bay.x0 + .30f : s.bay.x1 - .30f;
        const Vec3 across{0, 0, -1.7f * side}, up{0, 1.05f, 0}, normal{side, 0, 0};
        Mesh mesh;
        mesh.vertices = {{at - across + up, normal, 0, 0},
                         {at + across + up, normal, 1, 0},
                         {at + across - up, normal, 1, 1},
                         {at - across - up, normal, 0, 1}};
        mesh.indices = {0, 2, 1, 0, 3, 2};
        scene.instances.push_back({.mesh = static_cast<std::uint32_t>(scene.meshes.size()),
                                   .albedo = {1.3f, 1.3f, 1.3f},
                                   .reflectivity = .03f,
                                   .material = gpu::kPaint,
                                   .mask = 1,
                                   .motion = Motion::Fixed,
                                   .firstRoom = id,
                                   .lastRoom = id,
                                   .skin = skins[byLevel[s.level]]});
        scene.meshes.push_back(std::move(mesh));
    }
}
