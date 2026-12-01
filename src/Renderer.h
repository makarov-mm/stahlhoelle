#pragma once
// Hardware ray tracer: acceleration structures, ray-tracing pipeline, shader
// binding table and the per-frame trace -> accumulate -> blit -> present loop.

#include "../shaders/shared.h"
#include "Camera.h"
#include "Scene.h"
#include "Swapchain.h"
#include "Vulkan.h"

#include <array>
#include <cstdint>
#include <filesystem>
#include <string>
#include <vector>

class VulkanContext;

// Bits of FrameState::flags; the shaders read them as FrameConstants::state.x.
inline constexpr std::uint32_t kPathTraced = 1u << 0, kHelpShown = 1u << 1, kHudHidden = 1u << 2;

// Everything about the game that one frame depends on.
struct FrameState {
    float time{};       // animation clock, seconds; stands still while a path-traced image converges
    float rotorAngle{}; // turbine
    int room{};         // sector of the camera
    std::array<float, doors.size()> lift{};
    unsigned openDoors{};   // Station::openDoors
    unsigned visited{};     // Station::visited
    unsigned revision{};    // Scene::revision
    unsigned lockedDoors{}; // Station::lockedDoors
    float hurt{};           // 1 right after a hit, fading to 0
    std::string status;     // health, armour and ammunition
    std::string message;    // a notice below the top of the picture
    std::string banner;     // large, across the middle
    gpu::vec4 splash{};     // x, z and strength of a new ripple in the intake channel
    std::uint32_t flags{};
    std::uint32_t waveSteps{}; // water simulation steps to run before this frame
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
    // Rewrites the instance list and rebuilds (`rebuild`) or refits the top-level structure.
    void updateScene(VkCommandBuffer cmd, const FrameState &state, bool rebuild) const;
    // Instances of the current sector and its neighbours, posed for this frame.
    [[nodiscard]] std::vector<VkAccelerationStructureInstanceKHR> visibleInstances(const FrameState &state) const;
    [[nodiscard]] gpu::HudPacket hudPacket(const CameraView &view, const FrameState &state) const;
    void record(VkCommandBuffer commandBuffer, std::uint32_t imageIndex, const CameraView &view,
                const FrameState &state) const;

    const VulkanContext &context_;
    Buffer waves_, lamps_, hudBuffer_; // hudBuffer_: gpu::HudPacket
    const Scene &level_;
    // lamps_ holds, for every sector, the lamps lit from it: [lampOffsets_[r], lampOffsets_[r + 1]).
    std::array<unsigned, sector::count + 1> lampOffsets_{};
    std::uint32_t waveTick_{};

    // Scene: shared vertex/index buffers, one BLAS per mesh, one TLAS of instances.
    Buffer vertices_, skins_; // skins_: the texels of all models
    Buffer indices_;
    Buffer instances_;
    std::vector<Buffer> blasStorage_;
    std::vector<UniqueAccelerationStructure> blas_;
    Buffer tlasStorage_;
    UniqueAccelerationStructure tlas_;
    Buffer tlasInstances_, refitScratch_;
    std::vector<VkAccelerationStructureInstanceKHR> templates_; // one per scene instance, at rest
    FrameState previous_{};                                     // state of the last frame presented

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
    Image output_;       // rgba8, gamma-encoded; blitted to the swapchain
    Image guide_;        // rgba32f first-hit data for the display filter
    Image accumulation_; // rgba32f running average, always in GENERAL layout
    VkExtent2D imageExtent_{};

    UniqueCommandPool commandPool_;
    std::array<Frame, kFramesInFlight> frames_;
    std::uint64_t frameIndex_ = 0;
    std::uint32_t accumulatedFrames_ = 0;
};
