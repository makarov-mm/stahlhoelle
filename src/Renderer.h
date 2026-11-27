#pragma once
// Hardware ray tracer: acceleration structures, ray-tracing pipeline, shader
// binding table and the per-frame trace -> accumulate -> blit -> present loop.

#include <array>
#include <cstdint>
#include <filesystem>
#include <vector>

#include "../shaders/shared.h"
#include "Camera.h"
#include "Scene.h"
#include "Swapchain.h"
#include "Vulkan.h"

class VulkanContext;
struct Scene;

struct FrameState {
    float time{}, rotorAngle{}, errorTime{};
    int room{};
    std::array<float, gates.size()> lift{};
    OpticsPose pose = homePose;
    BeamPath beam{};
    float phase{}, exhibitTime{};
    unsigned stars{}, workshopHud{}, physicsRevision{};
    gpu::vec4 splash{};
    std::uint32_t flags{}, stations{}, nearby{}, waveSteps{};
};

class Renderer {
  public:
    Renderer(const VulkanContext &context, const Scene &scene, const std::filesystem::path &shaderDirectory);
    ~Renderer();
    Renderer(const Renderer &) = delete;
    Renderer &operator=(const Renderer &) = delete;

    // Traces one frame, adds it to the running average and presents it.
    // Returns false if nothing was presented (no window area, or the swapchain
    // was out of date and gets rebuilt on the next call).
    bool render(const CameraView &view, VkExtent2D windowSize, const FrameState &state);
    void captureBmp(const std::filesystem::path &path) const;

    void resetAccumulation() { accumulatedFrames_ = 0; }
    [[nodiscard]] std::uint32_t samplesPerPixel() const { return accumulatedFrames_; }

  private:
    static constexpr std::uint32_t kFramesInFlight = 2;

    struct Frame {
        VkCommandBuffer commandBuffer = VK_NULL_HANDLE;
        UniqueSemaphore imageAcquired;
        UniqueFence done;
    };

    void createPipeline(const std::filesystem::path &shaderDirectory);
    void createSceneResources(const Scene &scene);
    void createDescriptorSet();
    void createFrames();
    bool rebuildSwapchain(VkExtent2D windowSize);
    void createImages(VkExtent2D extent);
    void updateScene(VkCommandBuffer cmd, const FrameState &state, bool rebuild) const;
    std::vector<VkAccelerationStructureInstanceKHR> visibleInstances(const FrameState &state) const;
    void record(VkCommandBuffer commandBuffer, std::uint32_t imageIndex, const CameraView &view,
                const FrameState &state) const;

    const VulkanContext &context_;
    Buffer waves_, lamps_;
    const Scene &level_;
    std::array<unsigned, roomCount + 1> lampOffsets_{};
    std::uint32_t waveTick_{};

    // Scene: shared vertex/index buffers, one BLAS per mesh, one TLAS of instances.
    Buffer vertices_;
    Buffer indices_;
    Buffer instances_;
    std::uint32_t glassBeamData_{};
    std::vector<Buffer> blasStorage_;
    std::vector<UniqueAccelerationStructure> blas_;
    Buffer tlasStorage_;
    UniqueAccelerationStructure tlas_;
    Buffer tlasInstances_, refitScratch_;
    std::vector<VkAccelerationStructureInstanceKHR> templates_;
    FrameState previous_{};

    // Pipeline and shader binding table.
    UniqueDescriptorSetLayout descriptorSetLayout_;
    UniquePipelineLayout pipelineLayout_;
    UniquePipeline pipeline_, wavePipeline_, displayPipeline_;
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
    VkExtent2D windowSize_{};
    Image output_; // rgba8, gamma-encoded; blitted to the swapchain
    Image guide_;
    Image accumulation_; // rgba32f running average, always in GENERAL layout
    VkExtent2D imageExtent_{};

    UniqueCommandPool commandPool_;
    std::array<Frame, kFramesInFlight> frames_;
    std::uint64_t frameIndex_ = 0;
    std::uint32_t accumulatedFrames_ = 0;
};
