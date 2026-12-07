#pragma once
// Hardware ray tracer with automatic fallback to a software BVH compute ray tracer.

#include "../shaders/shared.h"
#include "Bvh.h"
#include "Camera.h"
#include "Hud.h"
#include "RenderScene.h"
#include "Swapchain.h"
#include "Vulkan.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <functional>
#include <string>
#include <utility>
#include <vector>

class VulkanContext;

class Renderer {
  public:
    // `progress`, if given, is called now and then with the share of the setup that is done, 0 .. 1.
    Renderer(const VulkanContext &context, const Scene &scene, const std::filesystem::path &shaderDirectory,
             std::function<void(float)> progress = {});
    ~Renderer();
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;

    // Traces one frame, adds it to the running average and presents it.
    bool render(const CameraView &view, VkExtent2D windowSize, const FrameState &state);
    void captureBmp(const std::filesystem::path &path) const;

    void resetAccumulation() { accumulatedFrames_ = 0; }
    void setVsync(bool on) {
        if (vsync_ != on) {
            vsync_ = on;
            swapchainValid_ = false;
        }
    }
    [[nodiscard]] bool hardwareRtAvailable() const { return hardwareRtAvailable_; }
    [[nodiscard]] bool consumeFallbackNotice() { return std::exchange(fellBackToCompute_, false); }
    [[nodiscard]] std::uint32_t samplesPerPixel() const { return accumulatedFrames_; }

  private:
    static constexpr std::uint32_t kFramesInFlight = 2;

    struct Frame {
        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        UniqueSemaphore imageAcquired;
        UniqueFence done;
        Buffer bvhStaging;
    };

    void createPipeline(const std::filesystem::path &shaderDirectory);
    void createSceneResources(const Scene &scene);
    void createHardwareAccelerationStructures(const RenderGeometry &geometry, const Scene &scene);
    void releaseHardwareRt() noexcept;
    void createDescriptorSet();
    void createFrames();
    bool rebuildSwapchain(VkExtent2D windowSize);
    void createImages(VkExtent2D extent);
    void updateScene(VkCommandBuffer cmd, const FrameState &state, bool rebuild) const;
    [[nodiscard]] std::uint32_t updateSoftwareTlas(VkCommandBuffer cmd, const Frame &frame,
                                                   const FrameState &state) const;
    [[nodiscard]] std::vector<VkAccelerationStructureInstanceKHR> visibleInstances(const FrameState &state) const;
    void record(const Frame &frame, std::uint32_t imageIndex, const CameraView &view, const FrameState &state);

    const VulkanContext &context_;
    Buffer waves_, lamps_, hudBuffer_; // hudBuffer_: gpu::HudPacket
    const Scene &level_;
    RenderScene renderScene_;
    BvhScene bvh_;
    std::function<void(float)> progress_; // only while the constructor runs
    std::uint32_t waveTick_{};

    // Scene: shared vertex/index buffers, software BVH buffers, and optional hardware BLAS/TLAS.
    Buffer vertices_, skins_; // skins_: the texels of all models
    Buffer indices_;
    Buffer instances_;
    Buffer bvhNodes_, bvhTris_, bvhInstances_;
    VkDeviceSize staticBvhNodesBytes_ = 0;
    std::size_t maxTlasNodes_ = 0;
    std::size_t maxBvhInstances_ = 0;

    std::vector<Buffer> blasStorage_;
    std::vector<UniqueAccelerationStructure> blas_;
    Buffer tlasStorage_;
    UniqueAccelerationStructure tlas_;
    Buffer tlasInstances_, refitScratch_;
    std::vector<VkAccelerationStructureInstanceKHR> templates_; // one per scene instance, at rest
    FrameState previous_{};                                     // state of the last frame presented
    bool rtTlasValid_ = false;
    bool hardwareRtAvailable_ = false;
    bool fellBackToCompute_ = false;

    // Pipelines and optional shader binding table.
    UniqueDescriptorSetLayout descriptorSetLayout_;
    UniquePipelineLayout pipelineLayout_;
    UniquePipeline pipeline_, bvhPipeline_, wavePipeline_, displayPipeline_;
    Buffer shaderBindingTable_;
    VkStridedDeviceAddressRegionKHR raygenRegion_{};
    VkStridedDeviceAddressRegionKHR missRegion_{};
    VkStridedDeviceAddressRegionKHR hitRegion_{};
    VkStridedDeviceAddressRegionKHR callableRegion_{};
    UniqueDescriptorPool descriptorPool_;
    VkDescriptorSet descriptorSet_ = VK_NULL_HANDLE;

    // Presentation.
    Swapchain swapchain_;
    bool swapchainValid_ = false;
    bool vsync_ = true;
    VkExtent2D windowSize_{};
    Image output_;       // rgba8, gamma-encoded; blitted to the swapchain
    Image guide_;        // rgba32f first-hit data for the display filter
    Image accumulation_; // rgba32f running average, always in GENERAL layout
    VkExtent2D imageExtent_{};

    UniqueCommandPool commandPool_;
    std::array<Frame, kFramesInFlight> frames_;
    std::uint64_t frameIndex_ = 0;
    std::uint32_t accumulatedFrames_ = 0;
};
