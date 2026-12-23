#pragma once
#include "platform/Input.h"
#include "render/RenderScene.h"
#include <functional>
#include <memory>
#include <utility>

class Window;
class MetalContext {
  public:
    explicit MetalContext(Window &, bool allowHardwareRt = true);
    ~MetalContext();
    std::string deviceName() const;
    std::string deviceKey() const;
    bool hasHardwareRayTracing() const;

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    friend class MetalRenderer;
};

class MetalRenderer {
  public:
    MetalRenderer(MetalContext &, const Scene &, const std::filesystem::path &shaders,
                  std::function<void(float)> progress);
    ~MetalRenderer();
    void await() {} // render() paces itself
    // Resolve Auto into the actual scale on the caller's per-frame copy.
    bool render(const CameraView &, PixelSize, FrameState &);
    void captureBmp(const std::filesystem::path &path, Thumbnail *preview = nullptr) const;
    void resetAccumulation() { samples_ = 0; }
    void resetHistory();
    void setVsync(bool on);
    bool hardwareRtAvailable() const { return hardwareRtAvailable_; }
    bool consumeFallbackNotice() { return std::exchange(fellBackToCompute_, false); }
    unsigned samplesPerPixel() const { return samples_; }

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    unsigned samples_{}, frame_{}, wave_{};
    bool vsync_ = true;
    bool hardwareRtAvailable_ = false;
    bool fellBackToCompute_ = false;
};
