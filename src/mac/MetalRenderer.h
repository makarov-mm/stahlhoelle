#pragma once
#include "../Input.h"
#include "../RenderScene.h"
#include <memory>

class Window;
class MetalContext {
  public:
    explicit MetalContext(Window &);
    ~MetalContext();
    std::string deviceName() const;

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
    bool render(const CameraView &, PixelSize, const FrameState &);
    void captureBmp(const std::filesystem::path &) const;
    void resetAccumulation() { samples_ = 0; }
    void setVsync(bool on);
    unsigned samplesPerPixel() const { return samples_; }

  private:
    struct Impl;
    std::unique_ptr<Impl> impl_;
    unsigned samples_{}, frame_{}, wave_{};
    bool vsync_ = true;
};
