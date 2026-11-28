#include "Renderer.h"

#include "Scene.h"
#include "VulkanContext.h"

#include <algorithm>
#include <bit>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <cstring>
#include <format>
#include <fstream>
#include <iterator>
#include <numbers>
#include <print>
#include <span>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

namespace {

static_assert(sizeof(gpu::FrameConstants) == 128, "push constants must match shaders/shared.h");
static_assert(sizeof(gpu::InstanceData) == 32, "instance data must match the std430 layout");

constexpr VkFormat kOutputFormat = VK_FORMAT_R8G8B8A8_UNORM;            // rgba8 in raygen.rgen
constexpr VkFormat kAccumulationFormat = VK_FORMAT_R32G32B32A32_SFLOAT; // rgba32f in raygen.rgen

// Shader groups, in pipeline order: ray generation, two miss shaders, one hit group.
enum ShaderGroup : std::uint32_t { kRaygen, kMiss, kShadowMiss, kHitGroup, kGroupCount };

constexpr VkTransformMatrixKHR kIdentity{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
constexpr float tau = 2 * std::numbers::pi_v<float>;

constexpr int registerOf(const Reading &reading, unsigned index) {
    return index == 0 ? reading.a : index == 1 ? reading.b : reading.c;
}

gpu::vec4 toVec4(Vec3 v, float w = 0.0f) { return {v.x, v.y, v.z, w}; }

// Maps local +X onto `axis` (keeping its length) at `p`; the other two axes are scaled by `width`.
VkTransformMatrixKHR alongAxis(Vec3 p, Vec3 axis, float width = 1.f) {
    const Vec3 d = normalize(axis);
    const Vec3 side = normalize(cross(d, std::abs(d.y) > .95f ? Vec3{1, 0, 0} : Vec3{0, 1, 0}));
    const Vec3 y = cross(side, d) * width, z = side * width;
    return {{{axis.x, y.x, z.x, p.x}, {axis.y, y.y, z.y, p.y}, {axis.z, y.z, z.z, p.z}}};
}

template <typename T> std::span<const std::byte> bytesOf(const std::vector<T> &values) {
    return std::as_bytes(std::span{values});
}

// UTF-8 for messages; path::string() would use the ANSI code page on Windows.
std::string displayPath(const std::filesystem::path &path) {
    const std::u8string utf8 = path.u8string();
    return {utf8.begin(), utf8.end()};
}

std::vector<std::uint32_t> readSpirv(const std::filesystem::path &path) {
    std::ifstream file(path, std::ios::binary | std::ios::ate);
    if (!file)
        throw std::runtime_error(std::format("Cannot open shader {}", displayPath(path)));
    const auto size = static_cast<std::size_t>(file.tellg());
    if (size == 0 || size % sizeof(std::uint32_t) != 0) {
        throw std::runtime_error(std::format("{} is not SPIR-V", displayPath(path)));
    }
    std::vector<std::uint32_t> code(size / sizeof(std::uint32_t));
    file.seekg(0);
    file.read(reinterpret_cast<char *>(code.data()), static_cast<std::streamsize>(size));
    return code;
}

UniqueShaderModule loadShader(VkDevice device, const std::filesystem::path &path) {
    const std::vector<std::uint32_t> code = readSpirv(path);
    const VkShaderModuleCreateInfo info{.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                                        .codeSize = code.size() * sizeof(std::uint32_t),
                                        .pCode = code.data()};
    VkShaderModule module = VK_NULL_HANDLE;
    check(vkCreateShaderModule(device, &info, nullptr, &module));
    return {device, module};
}

VkImageMemoryBarrier2 imageBarrier(VkImage image, VkImageLayout oldLayout, VkImageLayout newLayout,
                                   VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
                                   VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess) {
    return {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
            .srcStageMask = srcStage,
            .srcAccessMask = srcAccess,
            .dstStageMask = dstStage,
            .dstAccessMask = dstAccess,
            .oldLayout = oldLayout,
            .newLayout = newLayout,
            .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
            .image = image,
            .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
}

void pipelineBarrier(VkCommandBuffer commandBuffer, std::span<const VkImageMemoryBarrier2> barriers) {
    const VkDependencyInfo dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO,
                                      .imageMemoryBarrierCount = static_cast<std::uint32_t>(barriers.size()),
                                      .pImageMemoryBarriers = barriers.data()};
    vkCmdPipelineBarrier2(commandBuffer, &dependency);
}

void memoryBarrier(VkCommandBuffer commandBuffer, VkPipelineStageFlags2 srcStage, VkAccessFlags2 srcAccess,
                   VkPipelineStageFlags2 dstStage, VkAccessFlags2 dstAccess) {
    const VkMemoryBarrier2 barrier{.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
                                   .srcStageMask = srcStage,
                                   .srcAccessMask = srcAccess,
                                   .dstStageMask = dstStage,
                                   .dstAccessMask = dstAccess};
    const VkDependencyInfo dependency{
        .sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &barrier};
    vkCmdPipelineBarrier2(commandBuffer, &dependency);
}

// Gathers the contents of device-local buffers and copies them through one staging buffer.
class UploadBatch {
  public:
    explicit UploadBatch(const VulkanContext &context) : context_{context} {}

    // Creates a device-local buffer that will hold `data`, starting at the first
    // device address aligned to `alignment` (see dataAddress()).
    Buffer add(std::span<const std::byte> data, VkBufferUsageFlags usage, VkDeviceSize alignment = 1) {
        Buffer buffer = context_.createBuffer(data.size() + alignment - 1, usage | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                              VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        const VkDeviceSize staged = align_up<VkDeviceSize>(bytes_.size(), 16);
        bytes_.resize(staged + data.size());
        std::ranges::copy(data, bytes_.begin() + static_cast<std::ptrdiff_t>(staged));
        const VkDeviceSize offset = dataAddress(buffer, alignment) - buffer.address;
        copies_.push_back({buffer.buffer, {.srcOffset = staged, .dstOffset = offset, .size = data.size()}});
        return buffer;
    }

    static VkDeviceAddress dataAddress(const Buffer &buffer, VkDeviceSize alignment) {
        return align_up<VkDeviceAddress>(buffer.address, alignment);
    }

    // Records the copies; the batch must stay alive until they have executed.
    void record(VkCommandBuffer commandBuffer) {
        staging_ = context_.createBuffer(bytes_.size(), VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
                                         VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
        std::memcpy(staging_.mapped, bytes_.data(), bytes_.size());
        for (const auto &[target, region] : copies_)
            vkCmdCopyBuffer(commandBuffer, staging_.buffer, target, 1, &region);
    }

  private:
    const VulkanContext &context_;
    std::vector<std::byte> bytes_;
    std::vector<std::pair<VkBuffer, VkBufferCopy>> copies_;
    Buffer staging_;
};

} // namespace

Renderer::Renderer(const VulkanContext &context, const Scene &scene, const std::filesystem::path &shaderDirectory)
    : context_{context}, level_{scene}, swapchain_{context} {
    createPipeline(shaderDirectory);
    createSceneResources(scene);
    createDescriptorSet();
    createFrames();
}

Renderer::~Renderer() { vkDeviceWaitIdle(context_.device()); }

// ---- Setup -------------------------------------------------------------------

void Renderer::createPipeline(const std::filesystem::path &shaderDirectory) {
    const VkDevice device = context_.device();

    using Binding = VkDescriptorSetLayoutBinding;
    const std::array bindings{
        Binding{gpu::kBindingDeck, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1,
                VK_SHADER_STAGE_RAYGEN_BIT_KHR | VK_SHADER_STAGE_COMPUTE_BIT},
        Binding{gpu::kBindingScene, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1, VK_SHADER_STAGE_RAYGEN_BIT_KHR},
        Binding{gpu::kBindingOutput, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1, VK_SHADER_STAGE_COMPUTE_BIT},
        Binding{gpu::kBindingAccumulation, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1,
                VK_SHADER_STAGE_RAYGEN_BIT_KHR | VK_SHADER_STAGE_COMPUTE_BIT},
        Binding{gpu::kBindingGuide, VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 1,
                VK_SHADER_STAGE_RAYGEN_BIT_KHR | VK_SHADER_STAGE_COMPUTE_BIT},
        Binding{gpu::kBindingWaves, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1,
                VK_SHADER_STAGE_RAYGEN_BIT_KHR | VK_SHADER_STAGE_COMPUTE_BIT},
        Binding{gpu::kBindingLamps, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_RAYGEN_BIT_KHR},
        Binding{gpu::kBindingVertices, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR},
        Binding{gpu::kBindingIndices, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR},
        Binding{gpu::kBindingInstances, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 1, VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR},
    };
    const VkDescriptorSetLayoutCreateInfo setLayoutInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                                        .bindingCount = static_cast<std::uint32_t>(bindings.size()),
                                                        .pBindings = bindings.data()};
    VkDescriptorSetLayout setLayout = VK_NULL_HANDLE;
    check(vkCreateDescriptorSetLayout(device, &setLayoutInfo, nullptr, &setLayout));
    descriptorSetLayout_ = {device, setLayout};

    const VkPushConstantRange pushConstants{VK_SHADER_STAGE_RAYGEN_BIT_KHR | VK_SHADER_STAGE_COMPUTE_BIT, 0,
                                            sizeof(gpu::FrameConstants)};
    const VkPipelineLayoutCreateInfo layoutInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
                                                .setLayoutCount = 1,
                                                .pSetLayouts = &setLayout,
                                                .pushConstantRangeCount = 1,
                                                .pPushConstantRanges = &pushConstants};
    VkPipelineLayout layout = VK_NULL_HANDLE;
    check(vkCreatePipelineLayout(device, &layoutInfo, nullptr, &layout));
    pipelineLayout_ = {device, layout};

    const std::array modules{
        loadShader(device, shaderDirectory / "raygen.rgen.spv"),
        loadShader(device, shaderDirectory / "miss.rmiss.spv"),
        loadShader(device, shaderDirectory / "shadow.rmiss.spv"),
        loadShader(device, shaderDirectory / "closesthit.rchit.spv"),
    };
    const auto stage = [&](VkShaderStageFlagBits kind, std::size_t module) {
        return VkPipelineShaderStageCreateInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                                               .stage = kind,
                                               .module = modules[module],
                                               .pName = "main"};
    };
    const std::array stages{
        stage(VK_SHADER_STAGE_RAYGEN_BIT_KHR, 0),
        stage(VK_SHADER_STAGE_MISS_BIT_KHR, 1),
        stage(VK_SHADER_STAGE_MISS_BIT_KHR, 2),
        stage(VK_SHADER_STAGE_CLOSEST_HIT_BIT_KHR, 3),
    };

    const auto group = [](VkRayTracingShaderGroupTypeKHR type, std::uint32_t general, std::uint32_t closestHit) {
        return VkRayTracingShaderGroupCreateInfoKHR{.sType = VK_STRUCTURE_TYPE_RAY_TRACING_SHADER_GROUP_CREATE_INFO_KHR,
                                                    .type = type,
                                                    .generalShader = general,
                                                    .closestHitShader = closestHit,
                                                    .anyHitShader = VK_SHADER_UNUSED_KHR,
                                                    .intersectionShader = VK_SHADER_UNUSED_KHR};
    };
    const std::array groups{
        group(VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR, 0, VK_SHADER_UNUSED_KHR),             // kRaygen
        group(VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR, 1, VK_SHADER_UNUSED_KHR),             // kMiss
        group(VK_RAY_TRACING_SHADER_GROUP_TYPE_GENERAL_KHR, 2, VK_SHADER_UNUSED_KHR),             // kShadowMiss
        group(VK_RAY_TRACING_SHADER_GROUP_TYPE_TRIANGLES_HIT_GROUP_KHR, VK_SHADER_UNUSED_KHR, 3), // kHitGroup
    };
    static_assert(groups.size() == kGroupCount);

    const VkRayTracingPipelineCreateInfoKHR pipelineInfo{
        .sType = VK_STRUCTURE_TYPE_RAY_TRACING_PIPELINE_CREATE_INFO_KHR,
        .stageCount = static_cast<std::uint32_t>(stages.size()),
        .pStages = stages.data(),
        .groupCount = static_cast<std::uint32_t>(groups.size()),
        .pGroups = groups.data(),
        .maxPipelineRayRecursionDepth = 1, // every traceRayEXT call is made from ray generation
        .layout = layout,
    };
    VkPipeline pipeline = VK_NULL_HANDLE;
    check(vkrt.createRayTracingPipelines(device, VK_NULL_HANDLE, VK_NULL_HANDLE, 1, &pipelineInfo, nullptr, &pipeline));
    pipeline_ = {device, pipeline};
    auto compute = [&](const char *file) {
        auto shader = loadShader(device, shaderDirectory / file);
        VkComputePipelineCreateInfo ci{.sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
                                       .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
                                                 .stage = VK_SHADER_STAGE_COMPUTE_BIT,
                                                 .module = shader,
                                                 .pName = "main"},
                                       .layout = layout};
        VkPipeline result{};
        check(vkCreateComputePipelines(device, VK_NULL_HANDLE, 1, &ci, nullptr, &result));
        return UniquePipeline{device, result};
    };
    wavePipeline_ = compute("water.comp.spv");
    displayPipeline_ = compute("display.comp.spv");
}

// Uploads the geometry, the instance data and the shader binding table, and
// builds the acceleration structures, all in one submission.
void Renderer::createSceneResources(const Scene &scene) {
    const VkDevice device = context_.device();
    UploadBatch upload{context_};
    // From any room only its own lamps and those of its neighbours are lit. Rooms no longer lie
    // in one row, so every room gets its own contiguous copy of the lamps it can see.
    std::vector<gpu::Lamp> local;
    for (int r = 0; r < totalRooms; r++) {
        std::size_t offset = 0;
        for (int j = 0; j < totalRooms; j++) {
            const std::size_t n = scene.lightCounts[j];
            visibleRooms_[r][j] = graphDistance(r, j) <= 1;
            if (visibleRooms_[r][j])
                local.append_range(std::span{scene.lamps}.subspan(offset, n));
            offset += n;
        }
        lampOffsets_[r + 1] = static_cast<unsigned>(local.size());
    }
    lamps_ = upload.add(bytesOf(local), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    deckBuffer_ = context_.createBuffer(sizeof(gpu::DeckPacket),
                                        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    std::vector<float> stillWater(gpu::kWaveX * gpu::kWaveZ * 4, 0.f);
    waves_ = upload.add(bytesOf(stillWater), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);

    // ---- Geometry: all meshes in one vertex and one index buffer -------------
    struct MeshRange {
        std::uint32_t firstVertex, vertexCount, firstIndex, indexCount;
    };
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<MeshRange> meshes;
    for (const Mesh &mesh : scene.meshes) {
        meshes.push_back({static_cast<std::uint32_t>(vertices.size()), static_cast<std::uint32_t>(mesh.vertices.size()),
                          static_cast<std::uint32_t>(indices.size()), static_cast<std::uint32_t>(mesh.indices.size())});
        vertices.append_range(mesh.vertices);
        indices.append_range(mesh.indices);
    }

    std::vector<gpu::InstanceData> instanceData;
    for (const Instance &instance : scene.instances) {
        const MeshRange &mesh = meshes.at(instance.mesh);
        instanceData.push_back({.albedo = toVec4(instance.albedo, instance.reflectivity),
                                .geometry = {instance.material, mesh.firstIndex, mesh.firstVertex, 0}});
        // Materials that show live state carry the index of what they show instead of a colour.
        const std::uint32_t m = instance.material;
        gpu::InstanceData &data = instanceData.back();
        if (m == gpu::kPulseLamp || m == gpu::kDeckPlate || m == gpu::kCircuitLamp || m == gpu::kBeatLamp ||
            m == gpu::kCargoLamp)
            data.albedo.x = float(instance.motionIndex);
        if (m == gpu::kFilament)
            data.albedo.x = float(instance.firstRoom - mainRooms);
        // Every door lamp is drawn as an interlock that looks up its door: a gate of the main deck
        // is found by the room in front of it.
        const bool gateLamp = (m >= gpu::kGateLamp && m < gpu::kGateLamp + 4) ||
                              (m >= gpu::kOuterGate && m < gpu::kOuterGate + 3) || m == gpu::kWingGate;
        if (m == gpu::kInterlock || gateLamp) {
            data.geometry.x = gpu::kInterlock;
            data.albedo.x = float(m == gpu::kInterlock ? instance.motionIndex : instance.firstRoom);
        }
    }

    // Reuse the beam BLAS for the brighter light scattered along the path in glass.
    if (const auto beam = std::ranges::find(scene.instances, Motion::Beam, &Instance::motion);
        beam != scene.instances.end()) {
        gpu::InstanceData core = instanceData[static_cast<std::size_t>(std::distance(scene.instances.begin(), beam))];
        core.albedo = {1.8f, 6.4f, 3.1f, 0.f};
        glassBeamData_ = static_cast<std::uint32_t>(instanceData.size());
        instanceData.push_back(core);
    }
    constexpr VkBufferUsageFlags kGeometryUsage =
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR;
    vertices_ = upload.add(bytesOf(vertices), kGeometryUsage);
    indices_ = upload.add(bytesOf(indices), kGeometryUsage);
    instances_ = upload.add(bytesOf(instanceData), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);

    // ---- Acceleration structures -------------------------------------------
    const auto createStructure = [&](VkAccelerationStructureTypeKHR type, VkDeviceSize size, Buffer &storage) {
        storage = context_.createBuffer(size, VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_STORAGE_BIT_KHR,
                                        VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
        const VkAccelerationStructureCreateInfoKHR info{.sType =
                                                            VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_CREATE_INFO_KHR,
                                                        .buffer = storage.buffer,
                                                        .size = size,
                                                        .type = type};
        VkAccelerationStructureKHR handle = VK_NULL_HANDLE;
        check(vkrt.createAccelerationStructure(device, &info, nullptr, &handle));
        return UniqueAccelerationStructure{device, handle};
    };
    const auto addressOf = [&](VkAccelerationStructureKHR structure) {
        const VkAccelerationStructureDeviceAddressInfoKHR info{
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_DEVICE_ADDRESS_INFO_KHR,
            .accelerationStructure = structure};
        return vkrt.getAccelerationStructureDeviceAddress(device, &info);
    };

    // Each build gets its own region of one scratch buffer.
    const VkDeviceSize scratchAlignment =
        context_.accelerationStructureProperties().minAccelerationStructureScratchOffsetAlignment;
    std::vector<VkDeviceSize> scratchOffsets;
    VkDeviceSize scratchSize = 0;
    const auto reserveScratch = [&](VkDeviceSize size) {
        scratchOffsets.push_back(scratchSize);
        scratchSize = align_up(scratchSize + size, scratchAlignment);
    };

    // One bottom-level structure per mesh.
    std::vector<VkAccelerationStructureGeometryKHR> blasGeometries(meshes.size());
    std::vector<VkAccelerationStructureBuildGeometryInfoKHR> blasBuilds(meshes.size());
    std::vector<VkAccelerationStructureBuildRangeInfoKHR> blasRanges(meshes.size());
    std::vector<VkDeviceAddress> blasAddresses(meshes.size());
    blasStorage_.resize(meshes.size());
    for (std::size_t i = 0; i < meshes.size(); ++i) {
        const MeshRange &mesh = meshes[i];
        blasGeometries[i] = {
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
            .geometryType = VK_GEOMETRY_TYPE_TRIANGLES_KHR,
            .geometry = {.triangles = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_TRIANGLES_DATA_KHR,
                                       .vertexFormat = VK_FORMAT_R32G32B32_SFLOAT,
                                       .vertexData = {.deviceAddress =
                                                          vertices_.address + mesh.firstVertex * sizeof(Vertex)},
                                       .vertexStride = sizeof(Vertex),
                                       .maxVertex = mesh.vertexCount - 1,
                                       .indexType = VK_INDEX_TYPE_UINT32,
                                       .indexData = {.deviceAddress =
                                                         indices_.address + mesh.firstIndex * sizeof(std::uint32_t)}}},
            .flags = VK_GEOMETRY_OPAQUE_BIT_KHR,
        };
        blasBuilds[i] = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
                         .type = VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
                         .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR,
                         .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
                         .geometryCount = 1,
                         .pGeometries = &blasGeometries[i]};
        blasRanges[i] = {.primitiveCount = mesh.indexCount / 3};

        VkAccelerationStructureBuildSizesInfoKHR sizes{
            .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
        vkrt.getAccelerationStructureBuildSizes(device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &blasBuilds[i],
                                                &blasRanges[i].primitiveCount, &sizes);
        blas_.push_back(createStructure(VK_ACCELERATION_STRUCTURE_TYPE_BOTTOM_LEVEL_KHR,
                                        sizes.accelerationStructureSize, blasStorage_[i]));
        blasBuilds[i].dstAccelerationStructure = blas_.back();
        blasAddresses[i] = addressOf(blas_.back());
        reserveScratch(sizes.buildScratchSize);
    }

    // Identity transforms place the material batches. The rotor transforms are updated as it turns.
    std::vector<VkAccelerationStructureInstanceKHR> tlasInstances;
    for (std::uint32_t i = 0; const Instance &instance : scene.instances) {
        // Each batch contains world-space geometry sharing one finish.
        VkAccelerationStructureInstanceKHR &entry = tlasInstances.emplace_back();
        entry.transform = kIdentity;
        entry.instanceCustomIndex = i++; // indexes the instance data in the closest-hit shader
        entry.mask = static_cast<std::uint8_t>(instance.mask);
        entry.instanceShaderBindingTableRecordOffset = 0;
        entry.flags = VK_GEOMETRY_INSTANCE_TRIANGLE_FACING_CULL_DISABLE_BIT_KHR;
        entry.accelerationStructureReference = blasAddresses.at(instance.mesh);
    }
    // The buffer has room for every instance; only those near the current room are in the structure.
    templates_ = tlasInstances;
    const auto initial = visibleInstances(FrameState{});
    std::ranges::copy(initial, tlasInstances.begin());
    tlasInstances_ =
        upload.add(bytesOf(tlasInstances), VK_BUFFER_USAGE_ACCELERATION_STRUCTURE_BUILD_INPUT_READ_ONLY_BIT_KHR);

    const VkAccelerationStructureGeometryKHR tlasGeometry{
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
        .geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR,
        .geometry = {.instances = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
                                   .data = {.deviceAddress = tlasInstances_.address}}},
    };
    VkAccelerationStructureBuildGeometryInfoKHR tlasBuild{
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR |
                 VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR,
        .mode = VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR,
        .geometryCount = 1,
        .pGeometries = &tlasGeometry};
    VkAccelerationStructureBuildRangeInfoKHR tlasRange{.primitiveCount =
                                                           static_cast<std::uint32_t>(tlasInstances.size())};
    VkAccelerationStructureBuildSizesInfoKHR tlasSizes{
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_SIZES_INFO_KHR};
    vkrt.getAccelerationStructureBuildSizes(device, VK_ACCELERATION_STRUCTURE_BUILD_TYPE_DEVICE_KHR, &tlasBuild,
                                            &tlasRange.primitiveCount, &tlasSizes);
    tlas_ = createStructure(VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR, tlasSizes.accelerationStructureSize,
                            tlasStorage_);
    tlasBuild.dstAccelerationStructure = tlas_;
    reserveScratch(tlasSizes.buildScratchSize);
    tlasRange.primitiveCount = static_cast<std::uint32_t>(initial.size());
    refitScratch_ =
        context_.createBuffer(std::max(tlasSizes.buildScratchSize, tlasSizes.updateScratchSize) + scratchAlignment,
                              VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);

    const Buffer scratch = context_.createBuffer(scratchSize + scratchAlignment, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
                                                 VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT);
    const VkDeviceAddress scratchBase = align_up(scratch.address, scratchAlignment);
    for (std::size_t i = 0; i < blasBuilds.size(); ++i) {
        blasBuilds[i].scratchData.deviceAddress = scratchBase + scratchOffsets[i];
    }
    tlasBuild.scratchData.deviceAddress = scratchBase + scratchOffsets.back();

    // ---- Shader binding table: raygen | miss, shadow miss | hit group --------
    const auto &properties = context_.rayTracingProperties();
    const std::uint32_t handleSize = properties.shaderGroupHandleSize;
    const std::uint32_t handleStride = align_up(handleSize, properties.shaderGroupHandleAlignment);
    const std::uint32_t baseAlignment = properties.shaderGroupBaseAlignment;
    std::vector<std::byte> handles(std::size_t{kGroupCount} * handleSize);
    check(vkrt.getRayTracingShaderGroupHandles(device, pipeline_, 0, kGroupCount, handles.size(), handles.data()));

    // Every region starts on the base alignment; ray generation's size must equal its stride.
    raygenRegion_ = {.stride = align_up(handleStride, baseAlignment), .size = align_up(handleStride, baseAlignment)};
    missRegion_ = {.stride = handleStride, .size = align_up(2 * handleStride, baseAlignment)};
    hitRegion_ = {.stride = handleStride, .size = align_up(handleStride, baseAlignment)};
    std::vector<std::byte> table(raygenRegion_.size + missRegion_.size + hitRegion_.size);
    const auto place = [&](ShaderGroup group, VkDeviceSize offset) {
        std::ranges::copy_n(handles.begin() + std::ptrdiff_t{group} * handleSize, handleSize,
                            table.begin() + static_cast<std::ptrdiff_t>(offset));
    };
    place(kRaygen, 0);
    place(kMiss, raygenRegion_.size);
    place(kShadowMiss, raygenRegion_.size + handleStride);
    place(kHitGroup, raygenRegion_.size + missRegion_.size);

    shaderBindingTable_ = upload.add(table, VK_BUFFER_USAGE_SHADER_BINDING_TABLE_BIT_KHR, baseAlignment);
    const VkDeviceAddress tableAddress = UploadBatch::dataAddress(shaderBindingTable_, baseAlignment);
    raygenRegion_.deviceAddress = tableAddress;
    missRegion_.deviceAddress = tableAddress + raygenRegion_.size;
    hitRegion_.deviceAddress = tableAddress + raygenRegion_.size + missRegion_.size;

    context_.submitAndWait([&](VkCommandBuffer commandBuffer) {
        upload.record(commandBuffer);
        // Acceleration-structure builds read their inputs as shader reads.
        memoryBarrier(commandBuffer, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                      VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR, VK_ACCESS_2_SHADER_READ_BIT);

        std::vector<const VkAccelerationStructureBuildRangeInfoKHR *> rangePointers;
        for (const auto &range : blasRanges)
            rangePointers.push_back(&range);
        vkrt.cmdBuildAccelerationStructures(commandBuffer, static_cast<std::uint32_t>(blasBuilds.size()),
                                            blasBuilds.data(), rangePointers.data());

        memoryBarrier(commandBuffer, VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
                      VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
                      VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
                      VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR);
        const VkAccelerationStructureBuildRangeInfoKHR *tlasRangePointer = &tlasRange;
        vkrt.cmdBuildAccelerationStructures(commandBuffer, 1, &tlasBuild, &tlasRangePointer);

        // Everything above is read by the ray-tracing stages from now on.
        memoryBarrier(commandBuffer,
                      VK_PIPELINE_STAGE_2_COPY_BIT | VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR,
                      VK_ACCESS_2_TRANSFER_WRITE_BIT | VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR,
                      VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                      VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT);
    });

    std::println("Scene: {} meshes, {} instances, {} triangles", meshes.size(), scene.instances.size(),
                 indices.size() / 3);
}

void Renderer::createDescriptorSet() {
    const VkDevice device = context_.device();
    const std::array sizes{
        VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, 1},
        VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_STORAGE_IMAGE, 3},
        VkDescriptorPoolSize{VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, 6},
    };
    const VkDescriptorPoolCreateInfo poolInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
                                              .maxSets = 1,
                                              .poolSizeCount = static_cast<std::uint32_t>(sizes.size()),
                                              .pPoolSizes = sizes.data()};
    VkDescriptorPool pool = VK_NULL_HANDLE;
    check(vkCreateDescriptorPool(device, &poolInfo, nullptr, &pool));
    descriptorPool_ = {device, pool};

    const VkDescriptorSetAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
                                                   .descriptorPool = pool,
                                                   .descriptorSetCount = 1,
                                                   .pSetLayouts = descriptorSetLayout_.address()};
    check(vkAllocateDescriptorSets(device, &allocateInfo, &descriptorSet_));

    // The images are bound in createImages(), once the window size is known.
    const VkWriteDescriptorSetAccelerationStructureKHR scene{
        .sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET_ACCELERATION_STRUCTURE_KHR,
        .accelerationStructureCount = 1,
        .pAccelerationStructures = tlas_.address()};
    const VkDescriptorBufferInfo waveInfo{waves_.buffer, 0, VK_WHOLE_SIZE}, lampInfo{lamps_.buffer, 0, VK_WHOLE_SIZE};
    const VkDescriptorBufferInfo vertices{vertices_.buffer, 0, VK_WHOLE_SIZE};
    const VkDescriptorBufferInfo indices{indices_.buffer, 0, VK_WHOLE_SIZE};
    const VkDescriptorBufferInfo instances{instances_.buffer, 0, VK_WHOLE_SIZE};
    const auto write = [&](std::uint32_t binding, VkDescriptorType type, const VkDescriptorBufferInfo *buffer) {
        return VkWriteDescriptorSet{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                    .dstSet = descriptorSet_,
                                    .dstBinding = binding,
                                    .descriptorCount = 1,
                                    .descriptorType = type,
                                    .pBufferInfo = buffer};
    };
    const VkDescriptorBufferInfo deckInfo{deckBuffer_.buffer, 0, VK_WHOLE_SIZE};
    std::array writes{
        write(gpu::kBindingScene, VK_DESCRIPTOR_TYPE_ACCELERATION_STRUCTURE_KHR, nullptr),
        write(gpu::kBindingVertices, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, &vertices),
        write(gpu::kBindingIndices, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, &indices),
        write(gpu::kBindingInstances, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, &instances),
        write(gpu::kBindingDeck, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, &deckInfo),
        write(gpu::kBindingWaves, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, &waveInfo),
        write(gpu::kBindingLamps, VK_DESCRIPTOR_TYPE_STORAGE_BUFFER, &lampInfo),
    };
    writes[0].pNext = &scene;
    vkUpdateDescriptorSets(device, static_cast<std::uint32_t>(writes.size()), writes.data(), 0, nullptr);
}

void Renderer::createFrames() {
    const VkDevice device = context_.device();
    const VkCommandPoolCreateInfo poolInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                           .flags = VK_COMMAND_POOL_CREATE_RESET_COMMAND_BUFFER_BIT,
                                           .queueFamilyIndex = context_.queueFamily()};
    VkCommandPool pool = VK_NULL_HANDLE;
    check(vkCreateCommandPool(device, &poolInfo, nullptr, &pool));
    commandPool_ = {device, pool};

    std::array<VkCommandBuffer, kFramesInFlight> commandBuffers{};
    const VkCommandBufferAllocateInfo allocateInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                                                   .commandPool = pool,
                                                   .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY,
                                                   .commandBufferCount = kFramesInFlight};
    check(vkAllocateCommandBuffers(device, &allocateInfo, commandBuffers.data()));

    const VkSemaphoreCreateInfo semaphoreInfo{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    const VkFenceCreateInfo fenceInfo{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                                      .flags = VK_FENCE_CREATE_SIGNALED_BIT};
    for (std::uint32_t i = 0; i < kFramesInFlight; ++i) {
        Frame &frame = frames_[i];
        frame.commandBuffer = commandBuffers[i];
        VkSemaphore semaphore = VK_NULL_HANDLE;
        check(vkCreateSemaphore(device, &semaphoreInfo, nullptr, &semaphore));
        frame.imageAcquired = {device, semaphore};
        VkFence fence = VK_NULL_HANDLE;
        check(vkCreateFence(device, &fenceInfo, nullptr, &fence));
        frame.done = {device, fence};
    }
}

std::vector<VkAccelerationStructureInstanceKHR> Renderer::visibleInstances(const FrameState &state) const {
    using enum Motion;
    std::vector<VkAccelerationStructureInstanceKHR> visible;
    visible.reserve(templates_.size());
    for (std::size_t i = 0; i < templates_.size(); ++i) {
        const Instance &part = level_.instances[i];
        const auto &visibleFromHere = visibleRooms_[state.room];
        if (part.motion == Actor ? !visibleFromHere[level_.actorPoses[part.motionIndex].room]
                                 : !visibleFromHere[part.firstRoom] && !visibleFromHere[part.lastRoom])
            continue;
        VkAccelerationStructureInstanceKHR e = templates_[i];
        const Vec3 p = part.pivot;
        const BeamPath &beam = part.firstRoom == lightWell::room    ? level_.shaftBeam
                               : part.firstRoom == mirrorPool::room ? level_.poolBeam
                                                                    : state.beam;
        switch (part.motion) {
        case BranchDoor:
            e.transform.matrix[1][3] = level_.extraLift[part.motionIndex];
            break;
        case ReturnJet: {
            const bool pool = part.firstRoom == mirrorPool::room;
            if (pool ? !level_.mirrorCircuit.started || level_.mirrorCircuit.held || level_.mirrorCircuit.draining
                     : !level_.pumpOnline)
                e.mask = 0;
            e.transform.matrix[0][3] = p.x;
            e.transform.matrix[1][3] = p.y;
            e.transform.matrix[2][3] = p.z;
            e.transform.matrix[1][1] =
                p.y - (pool ? mirrorPool::world({0, mirrorPool::waterBase + level_.mirrorCircuit.level, 0}).y
                            : deck_room(transferPump::dock_room).base + .15f + level_.dockFill);
            break;
        }
        case MirrorWater:
            e.transform.matrix[1][3] = level_.mirrorCircuit.level;
            break;
        case MirrorFloat:
            e.transform.matrix[1][3] = level_.mirrorCircuit.rise;
            break;
        case PoolSignal:
            if (!(part.motionIndex ? level_.poolBeam.received : level_.mirrorCircuit.started))
                e.mask = 0;
            break;
        case ReturnLevel:
            e.transform.matrix[1][3] = level_.dockFill;
            break;
        case Pontoon:
            e.transform.matrix[1][3] = level_.pontoonRise;
            break;
        case ServiceShutter:
            e.transform.matrix[1][3] = level_.shutterRise;
            break;
        case Platform:
            e.transform.matrix[1][3] = level_.platformHeight[part.motionIndex];
            break;
        case Orbit: { // the moons of the orrery: 3 and 5 positions to a revolution
            const Reading &m = level_.meters[part.firstRoom - mainRooms];
            const float angle = (part.motionIndex ? m.b / 5.f : m.a / 3.f) * tau;
            const float sn = std::sin(angle), cs = std::cos(angle);
            e.transform = {{{cs, -sn, 0, p.x}, {sn, cs, 0, p.y}, {0, 0, 1, p.z}}};
            break;
        }
        case MeterColumn: { // a unit column of liquid, one step per unit in the register
            const float h =
                .09f + .42f * float(registerOf(level_.meters[part.firstRoom - mainRooms], part.motionIndex));
            e.transform = {{{1, 0, 0, p.x}, {0, h, 0, p.y}, {0, 0, 1, p.z}}};
            break;
        }
        case InstrumentDial: { // a pointer that turns a tenth of a revolution per unit
            const float angle =
                float(registerOf(level_.meters[part.firstRoom - mainRooms], part.motionIndex)) * (tau / 10);
            const float sn = std::sin(angle), cs = std::cos(angle);
            e.transform = {{{1, 0, 0, p.x}, {0, cs, -sn, p.y}, {0, sn, cs, p.z}}};
            break;
        }
        case Cloth: {
            // Two unit triangles per cell of the 6 x 4 node grid, each stretched over three nodes.
            const unsigned n = part.motionIndex;
            const int cell = int(n / 2), k = (cell / 5) * 6 + cell % 5;
            const bool lower = n % 2 != 0;
            const auto at = [&](int j) { // the rest pose until the cloth has been simulated
                return level_.fabric[5].x != 0 ? level_.fabric[j] : Vec3{(j % 6) * .62f, -(j / 6) * .57f, 0};
            };
            const Vec3 a = at(k + (lower ? 7 : 0)), u = at(k + (lower ? 6 : 1)) - a, v = at(k + (lower ? 1 : 6)) - a;
            const Vec3 w = normalize(cross(u, v)), o = part.pivot + a;
            e.transform = {{{u.x, v.x, w.x, o.x}, {u.y, v.y, w.y, o.y}, {u.z, v.z, w.z, o.z}}};
            break;
        }
        case Mote: {
            // Analytic emitter: each lifetime gives a particle new launch velocity without storing dead particles.
            const float n = float(part.motionIndex), seed = n * 17.71f + part.firstRoom * 2.33f;
            const int kind = (part.firstRoom / 3) % 3;
            const float lifetime = kind == 0 ? 1.25f : kind == 1 ? 3.5f : 5.1f;
            const float clock = state.exhibitTime / lifetime + n * .618034f;
            const float cycle = std::floor(clock), age = (clock - cycle) * lifetime;
            const float angle = seed + cycle * 2.39996f, speed = .27f + .13f * std::sin(seed);
            const Vec3 v{speed * std::sin(angle), kind == 0 ? 3.8f : kind == 1 ? .90f : .53f, speed * std::cos(angle)};
            const Vec3 drift{.17f * std::sin(seed + age * 2.f) * age, kind == 0 ? -2.6f * age * age : .06f * age * age,
                             0};
            const Vec3 o = p + v * age + drift;
            const float scale = .06f + .92f * std::sin(age / lifetime * std::numbers::pi_v<float>);
            e.transform = {{{scale, 0, 0, o.x}, {0, scale, 0, o.y}, {0, 0, scale, o.z}}};
            break;
        }
        case Fixed:
            break;
        case Rotor: { // about the turbine shaft, which runs along Z
            const float c = std::cos(state.rotorAngle), s = std::sin(state.rotorAngle);
            e.transform = {{{c, -s, 0, s * kTurbineHub.y}, {s, c, 0, (1 - c) * kTurbineHub.y}, {0, 0, 1, 0}}};
            break;
        }
        case Door:
            e.transform.matrix[1][3] = state.lift[part.motionIndex];
            break;
        case Fan: { // every blower turns at its own speed and phase
            const float a = state.exhibitTime * (2.5f + .24f * (part.firstRoom % 5)) + p.x;
            const float c = std::cos(a), s = std::sin(a);
            e.transform = {{{c, -s, 0, p.x}, {s, c, 0, p.y}, {0, 0, 1, p.z}}};
            break;
        }
        case WindRotor: {
            const float c = std::cos(level_.windAngle), s = std::sin(level_.windAngle);
            e.transform = {{{1, 0, 0, p.x}, {0, c, -s, p.y}, {0, s, c, p.z}}};
            break;
        }
        case Vane: {
            const float c = std::cos(level_.vaneAngle), s = std::sin(level_.vaneAngle);
            e.transform = {{{c, 0, -s, p.x}, {0, 1, 0, p.y}, {s, 0, c, p.z}}};
            break;
        }
        case Spring: { // a unit coil stretched from the floor to the underside of its step
            const Vec3 top = level_.actorPoses[part.motionIndex].p;
            const float height = std::max(.07f, top.y - actorSpecs()[part.motionIndex].half.y - floorY);
            e.transform = {{{1, 0, 0, top.x}, {0, height, 0, floorY}, {0, 0, 1, top.z}}};
            break;
        }
        case Flood: { // a unit slab of water scaled up from the basin floor
            constexpr float basinFloor = 1.24f;
            e.transform.matrix[1][1] = level_.floodLevel - basinFloor;
            e.transform.matrix[1][3] = basinFloor;
            break;
        }
        case Cable:
            e.transform = alongAxis(p, level_.actorPoses[part.motionIndex].p - p);
            break;
        case Actor: { // yaw about Y after the roll of a ball about its own Z
            const ActorPose &pose = level_.actorPoses[part.motionIndex];
            const float yaw = level_.pumpOnline && actorSpecs()[part.motionIndex].role == Role::Impeller
                                  ? state.exhibitTime * 4.8f
                                  : pose.yaw;
            const float c = std::cos(yaw), s = std::sin(yaw), v = std::cos(pose.roll), u = std::sin(pose.roll);
            e.transform = {{{c * v, c * u, -s, pose.p.x}, {-u, v, 0, pose.p.y}, {s * v, s * u, c, pose.p.z}}};
            break;
        }
        case TankA:
        case TankB: { // a unit column of coolant, one step per litre
            const bool a = part.motion == TankA;
            const unsigned level = (a ? stationBits::tankA : stationBits::tankB).get(state.stations);
            if (!level)
                e.mask = 0;
            else
                e.transform = {{{1, 0, 0, a ? 74.9f : 79.6f}, {0, level * .72f, 0, 1.75f}, {0, 0, 1, -12.0f}}};
            break;
        }
        case ShaftMirror:
            e.transform = alongAxis(p, lightWell::normal(level_.shaftPose, int(part.motionIndex)));
            break;
        case ShaftPrism:
            e.transform = alongAxis(p, {std::cos(level_.shaftPose[2]), 0, std::sin(level_.shaftPose[2])});
            break;
        case ShaftSignal:
            if (!(part.motionIndex ? level_.shaftBeam.received : level_.emitterOpen))
                e.mask = 0;
            break;
        case Mirror0:
        case Mirror1: {
            const int mirror = part.motion == Mirror0 ? 0 : 1;
            e.transform = alongAxis(mirrorCenters[mirror], mirrorNormal(state.pose, mirror));
            break;
        }
        case Crystal: {
            const float angle = state.pose[2];
            e.transform = alongAxis(crystalPivot, {std::cos(angle), 0, std::sin(angle)});
            break;
        }
        case Beam: // one instance per possible segment of the path; unused ones are hidden
            if (part.motionIndex >= static_cast<unsigned>(beam.count))
                e.mask = 0;
            else {
                const BeamSegment &segment = beam.segments[part.motionIndex];
                e.transform = alongAxis(segment.a, segment.b - segment.a, segment.inGlass ? 1.48f : 1.f);
                if (segment.inGlass)
                    e.instanceCustomIndex = glassBeamData_;
            }
            break;
        case Impact: // glow where the beam ends, slightly off the surface
            if (!beam.count || beam.impactNormal == Vec3{})
                e.mask = 0;
            else
                e.transform = alongAxis(beam.segments[beam.count - 1].b + beam.impactNormal * .017f, beam.impactNormal);
            break;
        }
        visible.push_back(e);
    }
    return visible;
}

void Renderer::updateScene(VkCommandBuffer cmd, const FrameState &state, bool rebuild) const {
    const auto entries = visibleInstances(state);
    constexpr auto build = VK_PIPELINE_STAGE_2_ACCELERATION_STRUCTURE_BUILD_BIT_KHR;
    constexpr auto asRead = VK_ACCESS_2_ACCELERATION_STRUCTURE_READ_BIT_KHR;
    constexpr auto asWrite = VK_ACCESS_2_ACCELERATION_STRUCTURE_WRITE_BIT_KHR;
    memoryBarrier(cmd, build | VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR,
                  VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
                  build | VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, asRead | asWrite | VK_ACCESS_2_TRANSFER_WRITE_BIT);
    // A room transition changes the primitive list and requires BUILD. With the same
    // list, doors, mirrors, masked beam legs and the impeller may be refitted in place.
    constexpr std::size_t entrySize = sizeof(VkAccelerationStructureInstanceKHR);
    constexpr std::size_t perChunk = 65536 / entrySize; // limit of vkCmdUpdateBuffer
    for (std::size_t i = 0; i < entries.size(); i += perChunk)
        vkCmdUpdateBuffer(cmd, tlasInstances_.buffer, i * entrySize, std::min(perChunk, entries.size() - i) * entrySize,
                          entries.data() + i);
    memoryBarrier(cmd, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, build,
                  VK_ACCESS_2_SHADER_READ_BIT);
    VkAccelerationStructureGeometryKHR geo{
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_KHR,
        .geometryType = VK_GEOMETRY_TYPE_INSTANCES_KHR,
        .geometry = {.instances = {.sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_GEOMETRY_INSTANCES_DATA_KHR,
                                   .data = {.deviceAddress = tlasInstances_.address}}}};
    auto alignment = context_.accelerationStructureProperties().minAccelerationStructureScratchOffsetAlignment;
    VkAccelerationStructureBuildGeometryInfoKHR update{
        .sType = VK_STRUCTURE_TYPE_ACCELERATION_STRUCTURE_BUILD_GEOMETRY_INFO_KHR,
        .type = VK_ACCELERATION_STRUCTURE_TYPE_TOP_LEVEL_KHR,
        .flags = VK_BUILD_ACCELERATION_STRUCTURE_PREFER_FAST_TRACE_BIT_KHR |
                 VK_BUILD_ACCELERATION_STRUCTURE_ALLOW_UPDATE_BIT_KHR,
        .mode =
            rebuild ? VK_BUILD_ACCELERATION_STRUCTURE_MODE_BUILD_KHR : VK_BUILD_ACCELERATION_STRUCTURE_MODE_UPDATE_KHR,
        .srcAccelerationStructure = rebuild ? VK_NULL_HANDLE : tlas_.get(),
        .dstAccelerationStructure = tlas_,
        .geometryCount = 1,
        .pGeometries = &geo,
        .scratchData = {.deviceAddress = align_up<VkDeviceAddress>(refitScratch_.address, alignment)}};
    VkAccelerationStructureBuildRangeInfoKHR range{.primitiveCount = static_cast<std::uint32_t>(entries.size())};
    const auto *rangePtr = &range;
    vkrt.cmdBuildAccelerationStructures(cmd, 1, &update, &rangePtr);
    memoryBarrier(cmd, build, asWrite, VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR, asRead);
}

void Renderer::captureBmp(const std::filesystem::path &path) const {
    const VkDeviceSize bytes = VkDeviceSize{imageExtent_.width} * imageExtent_.height * 4;
    const Buffer staging =
        context_.createBuffer(bytes, VK_BUFFER_USAGE_TRANSFER_DST_BIT,
                              VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT);
    context_.submitAndWait([&](VkCommandBuffer cmd) {
        auto ready =
            imageBarrier(output_.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                         VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_MEMORY_WRITE_BIT,
                         VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_READ_BIT);
        pipelineBarrier(cmd, {&ready, 1});
        VkBufferImageCopy copy{.imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                               .imageExtent = {imageExtent_.width, imageExtent_.height, 1}};
        vkCmdCopyImageToBuffer(cmd, output_.image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, staging.buffer, 1, &copy);
        memoryBarrier(cmd, VK_PIPELINE_STAGE_2_COPY_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, VK_PIPELINE_STAGE_2_HOST_BIT,
                      VK_ACCESS_2_HOST_READ_BIT);
    });
    constexpr DWORD headerBytes = sizeof(BITMAPFILEHEADER) + sizeof(BITMAPINFOHEADER);
    const BITMAPFILEHEADER file{.bfType = 0x4d42, // "BM"
                                .bfSize = headerBytes + static_cast<DWORD>(bytes),
                                .bfOffBits = headerBytes};
    const BITMAPINFOHEADER info{.biSize = sizeof(BITMAPINFOHEADER),
                                .biWidth = static_cast<LONG>(imageExtent_.width),
                                .biHeight = -static_cast<LONG>(imageExtent_.height), // negative: top row first
                                .biPlanes = 1,
                                .biBitCount = 32};
    // The image is RGBA, the file wants BGRA.
    const std::span pixels{static_cast<std::uint8_t *>(staging.mapped), static_cast<std::size_t>(bytes)};
    for (std::size_t i = 0; i < pixels.size(); i += 4)
        std::swap(pixels[i], pixels[i + 2]);
    std::ofstream out(path, std::ios::binary);
    out.write(reinterpret_cast<const char *>(&file), sizeof(file));
    out.write(reinterpret_cast<const char *>(&info), sizeof(info));
    out.write(reinterpret_cast<const char *>(pixels.data()), static_cast<std::streamsize>(pixels.size()));
    if (!out)
        throw std::runtime_error(std::format("Could not write frame capture {}", displayPath(path)));
}

// ---- Window size -------------------------------------------------------------

bool Renderer::rebuildSwapchain(VkExtent2D windowSize) {
    check(vkDeviceWaitIdle(context_.device()));
    if (!swapchain_.recreate(windowSize))
        return false;
    swapchainValid_ = true;
    windowSize_ = windowSize;
    if (swapchain_.extent() != imageExtent_) {
        createImages(swapchain_.extent());
        resetAccumulation();
    }
    return true;
}

void Renderer::createImages(VkExtent2D extent) {
    output_ = context_.createImage(extent, kOutputFormat, VK_IMAGE_USAGE_STORAGE_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT);
    accumulation_ = context_.createImage(extent, kAccumulationFormat, VK_IMAGE_USAGE_STORAGE_BIT);
    guide_ = context_.createImage(extent, kAccumulationFormat, VK_IMAGE_USAGE_STORAGE_BIT);
    imageExtent_ = extent;

    // The accumulation image stays in GENERAL; the output image is transitioned every frame.
    context_.submitAndWait([&](VkCommandBuffer commandBuffer) {
        const auto barrier =
            imageBarrier(accumulation_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL,
                         VK_PIPELINE_STAGE_2_NONE, VK_ACCESS_2_NONE, VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR,
                         VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT);
        auto guideBarrier = barrier;
        guideBarrier.image = guide_.image;
        const std::array initialize{barrier, guideBarrier};
        pipelineBarrier(commandBuffer, initialize);
    });

    const VkDescriptorImageInfo output{.imageView = output_.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    const VkDescriptorImageInfo guide{.imageView = guide_.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    const VkDescriptorImageInfo accumulation{.imageView = accumulation_.view, .imageLayout = VK_IMAGE_LAYOUT_GENERAL};
    const auto write = [&](std::uint32_t binding, const VkDescriptorImageInfo *image) {
        return VkWriteDescriptorSet{.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET,
                                    .dstSet = descriptorSet_,
                                    .dstBinding = binding,
                                    .descriptorCount = 1,
                                    .descriptorType = VK_DESCRIPTOR_TYPE_STORAGE_IMAGE,
                                    .pImageInfo = image};
    };
    const std::array writes{write(gpu::kBindingOutput, &output), write(gpu::kBindingAccumulation, &accumulation),
                            write(gpu::kBindingGuide, &guide)};
    vkUpdateDescriptorSets(context_.device(), static_cast<std::uint32_t>(writes.size()), writes.data(), 0, nullptr);
}

// ---- Frame -------------------------------------------------------------------

bool Renderer::render(const CameraView &view, VkExtent2D windowSize, const FrameState &state) {
    if (windowSize.width == 0 || windowSize.height == 0)
        return false; // minimised
    if (!swapchainValid_ || windowSize != windowSize_) {
        if (!rebuildSwapchain(windowSize))
            return false;
    }

    const VkDevice device = context_.device();
    const Frame &frame = frames_[frameIndex_ % kFramesInFlight];
    check(vkWaitForFences(device, 1, frame.done.address(), VK_TRUE, UINT64_MAX));

    std::uint32_t imageIndex = 0;
    const VkResult acquired = vkAcquireNextImageKHR(device, swapchain_.handle(), UINT64_MAX, frame.imageAcquired,
                                                    VK_NULL_HANDLE, &imageIndex);
    if (acquired == VK_ERROR_OUT_OF_DATE_KHR) {
        swapchainValid_ = false;
        return false;
    }
    if (acquired != VK_SUBOPTIMAL_KHR)
        check(acquired);

    // Reset the fence only now that a submission is certain to signal it again.
    check(vkResetFences(device, 1, frame.done.address()));
    check(vkResetCommandBuffer(frame.commandBuffer, 0));
    record(frame.commandBuffer, imageIndex, view, state);

    // Ray tracing starts right away; only the blit waits for the swapchain image.
    const VkSemaphoreSubmitInfo wait{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                                     .semaphore = frame.imageAcquired,
                                     .stageMask = VK_PIPELINE_STAGE_2_BLIT_BIT};
    const VkSemaphore renderFinished = swapchain_.render_finished(imageIndex);
    const VkSemaphoreSubmitInfo signal{.sType = VK_STRUCTURE_TYPE_SEMAPHORE_SUBMIT_INFO,
                                       .semaphore = renderFinished,
                                       .stageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT};
    const VkCommandBufferSubmitInfo commands{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO,
                                             .commandBuffer = frame.commandBuffer};
    const VkSubmitInfo2 submit{.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2,
                               .waitSemaphoreInfoCount = 1,
                               .pWaitSemaphoreInfos = &wait,
                               .commandBufferInfoCount = 1,
                               .pCommandBufferInfos = &commands,
                               .signalSemaphoreInfoCount = 1,
                               .pSignalSemaphoreInfos = &signal};
    check(vkQueueSubmit2(context_.queue(), 1, &submit, frame.done));

    const VkSwapchainKHR swapchain = swapchain_.handle();
    const VkPresentInfoKHR present{.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR,
                                   .waitSemaphoreCount = 1,
                                   .pWaitSemaphores = &renderFinished,
                                   .swapchainCount = 1,
                                   .pSwapchains = &swapchain,
                                   .pImageIndices = &imageIndex};
    const VkResult presented = vkQueuePresentKHR(context_.queue(), &present);
    if (presented == VK_ERROR_OUT_OF_DATE_KHR || presented == VK_SUBOPTIMAL_KHR || acquired == VK_SUBOPTIMAL_KHR) {
        swapchainValid_ = false; // rebuilt at the start of the next frame
    } else {
        check(presented);
    }

    previous_ = state;
    waveTick_ += state.waveSteps;
    ++frameIndex_;
    ++accumulatedFrames_;
    return true;
}

// Local map, ripples and the HUD text of the side rooms.
gpu::DeckPacket Renderer::deckPacket(const CameraView &view, const FrameState &state) const {
    gpu::DeckPacket packet{};

    // ---- Map: the rooms within two doors, in an oblique projection centred on the current room ----
    constexpr float mapScale = 1.30f;
    const Vec3 anchor = room_center(state.room);
    const auto project = [&](Vec3 p) {
        p = p - anchor;
        return gpu::vec4{(p.x * .84f - p.z * .68f) * mapScale, (p.x * .27f + p.z * .32f - p.y * 1.05f) * mapScale, 0,
                         0};
    };
    const auto onMap = [&](int room) { return graphDistance(state.room, room) <= 2; };
    const auto bit = [](std::uint64_t mask, int index) { return ((mask >> index) & 1) != 0; };
    int count = 0, edges = 0;
    for (int j = 0; j < totalRooms; j++) {
        if (!onMap(j))
            continue;
        const float halfX =
            j >= mainRooms ? 7.f : ((j < mainRooms - 1 ? gates[j].x : wingEnd) - (j ? gates[j - 1].x : -11.f)) * .5f;
        const float halfZ = j >= mainRooms ? 9.f : j ? 13.f : 19.f;
        // The eight stair galleries rise by 5.4 m as their Z coordinate increases.
        const float rise = j >= mainRooms && deck_room(j).slot == 0 ? 2.7f : 0.f;
        packet.roomAxes[count] = {halfX * .84f * mapScale, halfX * .27f * mapScale, -halfZ * .68f * mapScale,
                                  (halfZ * .32f - rise * 1.05f) * mapScale};
        gpu::vec4 node = project(room_center(j));
        node.z = float(j);
        node.w = j == state.room ? 3.f : bit(level_.solved, j) ? 2.f : bit(level_.visited, j) ? 1.f : 0.f;
        packet.nodes[count++] = node;
    }
    // Fit whatever is shown into the map panel.
    float spreadX = 32, spreadY = 10;
    for (int n = 0; n < count; n++) {
        const gpu::vec4 axes = packet.roomAxes[n];
        spreadX = std::max(spreadX, std::abs(packet.nodes[n].x) + std::abs(axes.x) + std::abs(axes.z));
        spreadY = std::max(spreadY, std::abs(packet.nodes[n].y) + std::abs(axes.y) + std::abs(axes.w));
    }
    const float mapX = 93.f / spreadX, mapY = 39.f / spreadY;
    for (int n = 0; n < count; n++) {
        gpu::vec4 &axes = packet.roomAxes[n];
        axes.x *= mapX;
        axes.z *= mapX;
        axes.y *= mapY;
        axes.w *= mapY;
        packet.nodes[n].x *= mapX;
        packet.nodes[n].y *= mapY;
    }
    constexpr int mainGates = int(gates.size());
    for (int j = 1; j < totalRooms; j++) {
        if (!onMap(j) || !onMap(parent_room(j)))
            continue;
        const int id = edge_for(j);
        const float lift = id < mainGates ? state.lift[id] : level_.extraLift[id - mainGates];
        const Vec3 door = id < mainGates ? Vec3{gates[id].x, floorY, gates[id].z} : deck_room(j).entrance;
        const gpu::vec4 marker = project(door);
        const float status = !bit(level_.unlocked, id) ? 0.f : lift > 1.65f ? 2.f : 1.f;
        packet.links[edges++] = {marker.x * mapX, marker.y * mapY, status, 0};
    }
    const gpu::vec4 marker = project(view.eye - Vec3{0, k_eye_height, 0});
    packet.navigation = {marker.x * mapX, marker.y * mapY, (view.forward.x * .84f - view.forward.z * .68f) * mapX,
                         (view.forward.x * .27f + view.forward.z * .32f) * mapY};
    packet.route = {static_cast<std::uint32_t>(level_.unlocked), static_cast<std::uint32_t>(level_.unlocked >> 32),
                    static_cast<std::uint32_t>(count), static_cast<std::uint32_t>(edges)};

    // ---- Ripples: the shader wants the age of each ----
    std::ranges::copy(level_.ripples, packet.ripples);
    for (gpu::vec4 &wave : packet.ripples)
        wave.z = std::fmod(level_.rippleClock - wave.z + 7200.f, 7200.f);

    // ---- HUD text, four characters to a word ----
    const auto line = [&](int row, std::string_view text) {
        constexpr std::size_t rowChars = gpu::kTextRowWords * 4;
        for (std::size_t j = 0; j < std::min(text.size(), rowChars); j++) {
            gpu::uvec4 &word = packet.textLines[row * gpu::kTextRowWords + j / 4];
            const std::uint32_t code = static_cast<std::uint8_t>(text[j]);
            (j % 4 == 0 ? word.x : j % 4 == 1 ? word.y : j % 4 == 2 ? word.z : word.w) = code;
        }
    };
    const Reading &mixer = level_.meters[sideRoom::spectralMixer];
    packet.telemetry = {static_cast<std::uint32_t>(pulsePhase(level_.clock)),
                        static_cast<std::uint32_t>(level_.pressedPlate + 1),
                        static_cast<std::uint32_t>(mixer.a | (mixer.b << 1) | (mixer.c << 2)),
                        static_cast<uint32_t>(level_.solved >> mainRooms)};
    // The two optical annexes never share a visibility set; both use the same strike-light slot.
    const auto &shaft = visibleRooms_[state.room][mirrorPool::room] ? level_.poolBeam : level_.shaftBeam;
    if (shaft.count && shaft.impactNormal != Vec3{})
        packet.shaftSpot = toVec4(shaft.segments[shaft.count - 1].b + shaft.impactNormal * .14f, 1.f);
    const Reading &scale = level_.meters[sideRoom::trackScale];
    const auto accepted = [&](int i) { return ((level_.calibrated >> i) | (level_.solved >> (mainRooms + i))) & 1u; };
    packet.cargo = {unsigned(accepted(sideRoom::zenithReader)), unsigned(accepted(sideRoom::gasChromatograph)),
                    unsigned(scale.a), unsigned(scale.b)};
    line(4, std::format("STATION   {}/{} RESTORED", std::popcount(level_.solved), totalRooms));
    const auto done = [&](int room) { return bit(level_.solved, room); };
    if (state.room >= mainRooms) {
        const Instrument &device = instrument(state.room);
        const Reading m = level_.meters[state.room - mainRooms];
        const DeckRoom d = deck_room(state.room);
        line(0, device.name);
        // Once the room is solved the clue gives way to where to go next.
        std::string_view hint = (state.flags & kHelpShown) ? device.clue : instrumentGoal(state.room);
        if (done(state.room)) {
            if (d.slot == 0 && !done(state.room + 1))
                hint = "LANDING UNSEALED / FOLLOW THE STAIRS";
            else if (d.slot == 1 && !(done(state.room + 1) && done(state.room + 2)))
                hint = "DISTRIBUTOR ONLINE / RESTORE BOTH SIDE LABS";
            else
                hint = "CIRCUIT RESTORED / RETURN TO JUNCTION";
        }
        if (!done(state.room) && state.errorTime > 0)
            hint = "INPUT REJECTED / CHECK THE INSTRUMENT";
        const int index = state.room - mainRooms;
        if (!done(state.room) && !(level_.calibrated & (1u << index))) {
            if (index == sideRoom::zenithReader)
                hint = "HOLD THE MIXER FILTER IN THE GREEN SCANNER BEAM.";
            if (index == sideRoom::gasChromatograph)
                hint = "SEND THE FOOTFALL CAPSULE DOWN THROUGH THE AMBER INLET.";
        }
        if (done(state.room)) {
            if (index == sideRoom::spectralMixer && !done(mainRooms + sideRoom::zenithReader))
                hint = "TAKE THE CYAN FILTER TO THE ZENITH READER.";
            if (index == sideRoom::siphon && !done(mainRooms + sideRoom::trackScale))
                hint = "THE TRACK SCALE NEEDS THE TWO CALIBRATION WEIGHTS.";
            if (index == sideRoom::footfallCipher && !done(mainRooms + sideRoom::gasChromatograph))
                hint = "BRING THE VIOLET SAMPLE TO THE GAS CHROMATOGRAPH.";
        }
        if (state.room == transferPump::store_room && done(state.room) && !level_.pumpOnline)
            hint = "TAKE THE BRASS IMPELLER TO THE SALT SEPARATOR FREIGHT LIFT.";
        if (state.room == transferPump::lift_room && done(state.room) && !level_.pumpOnline)
            hint = "B1 ECHO VAULT / TAKE ITS IMPELLER UP TO THE DECK 00 PUMP.";
        if (state.room == transferPump::lift_room && level_.pumpOnline && !done(transferPump::dock_room))
            hint = "PUMP ONLINE / RETURN BELOW TO THE RELAY LOOM.";
        if (state.room == transferPump::dock_room && !done(state.room)) {
            if (!level_.pumpOnline)
                hint = "DRY DOCK / FIT THE ECHO VAULT IMPELLER IN THE DECK 00 PUMP.";
            else if (level_.dockFill < 2.45f)
                hint = "RETURN LINE FILLING / WATCH THE PONTOON.";
            else if (m == Reading{1, 0, 1})
                hint = "RELAYS ALIGNED / CROSS THE PONTOON AND ENGAGE BYPASS.";
        }
        const auto rays = std::span{level_.shaftBeam.segments}.first(level_.shaftBeam.count);
        const bool prismLit = state.room == lightWell::room && std::ranges::any_of(rays, &BeamSegment::inGlass);
        if (state.room == lightWell::room && done(state.room))
            hint = "INTERLOCK LATCHED / SIPHON HATCH RELEASED ON B1.";
        if (state.room == lightWell::room && level_.emitterOpen && !done(state.room)) {
            hint = prismLit ? "LIGHT BELOW / TURN THE PRISM TOWARD RX."
                            : "SHUTTER OPEN / STEER BOTH UPPER MIRRORS INTO THE WELL.";
        }
        if (state.room == mirrorPool::room && level_.mirrorCircuit.primed) {
            const auto &f = level_.mirrorCircuit;
            if (done(state.room) && f.started && f.exposure >= .55f)
                hint = "OPTICAL LOCK LATCHED / CARRIER WAVE HATCH OPEN.";
            else if (!f.started)
                hint = "FILTER READY / START THE CIRCULATION PUMP ON B1.";
            else if (f.held && !level_.poolBeam.received)
                hint = "LEVEL HELD / RELEASE THE VALVE FOR ANOTHER PASS.";
            else
                hint = "SIGHT THROUGH THE DECK OPENING / HOLD THE SPOT ON RX.";
        }
        line(1, hint);
        const int beat = pulsePhase(level_.clock);
        if (state.room == mirrorPool::room && level_.mirrorCircuit.started) {
            const auto &f = level_.mirrorCircuit;
            line(2, std::format("{}   RX {}",
                                f.held       ? "HOLD"
                                : f.draining ? "RETURN"
                                             : "FILL",
                                level_.poolBeam.received ? "LIT" : "DARK"));
        } else if (state.room == lightWell::room && level_.emitterOpen) {
            const float lowerFace = deck_room(lightWell::room).base - lightWell::slab;
            const bool down =
                std::ranges::any_of(rays, [&](const BeamSegment &leg) { return leg.b.y < lowerFace - .01f; });
            line(2, std::format("SHAFT {}   PRISM {}   RX {}", down ? "LIT" : "DARK", prismLit ? "LIT" : "DARK",
                                level_.shaftBeam.received ? "ONLINE" : "DARK"));
        } else if (state.room == mainRooms + sideRoom::lensMemory && !done(state.room)) {
            constexpr std::string_view signals[]{"THREE", "ONE", "TWO", "---"};
            line(2, std::format("MEMORY   {}    RECORDED {}", signals[beat], m.a));
        } else
            line(2, instrumentReadout(state.room, m, beat));
        if (done(state.room) && state.room >= mainRooms + sideRoom::loomTension &&
            state.room <= mainRooms + sideRoom::tidalAbacus) {
            constexpr std::string_view records[]{"RECORDER LOG I   /   1:2", "RECORDER LOG II   /   2:0",
                                                 "RECORDER LOG III   /   3:1"};
            line(2, records[state.room - mainRooms - sideRoom::loomTension]);
        }
        // FrameState::nearby is the device id + 1.
        if (state.nearby == mirrorPool::startPump + 1)
            line(3, level_.mirrorCircuit.started ? "PUMP ONLINE" : "E   START PUMP");
        else if (state.nearby == mirrorPool::holdValve + 1)
            line(3, level_.mirrorCircuit.held ? "E   RELEASE LEVEL" : "E   HOLD LEVEL");
        else if (state.nearby > lightWell::firstConsole && state.nearby <= lightWell::firstConsole + 3) {
            constexpr std::string_view names[]{"E   TURN AZIMUTH MIRROR", "E   TILT SHAFT MIRROR",
                                               "E   ROTATE RETURN PRISM"};
            line(3, names[state.nearby - lightWell::firstConsole - 1]);
        } else if (state.nearby == freightLowerCall + 1 || state.nearby == freightUpperCall + 1)
            line(3, "E   CALL FREIGHT LIFT TO THIS DECK");
        else if (state.nearby == pumpSocketConsole + 1)
            line(3, level_.pumpOnline ? "TRANSFER PUMP ONLINE" : "E   FIT IMPELLER");
        else if (state.nearby == bypassConsole + 1)
            line(3, "E   ENGAGE RETURN BYPASS");
        else if (const int device0 = int(state.nearby) - 1 - firstDeckDevice;
                 device0 >= 0 && device0 < annexCount * devicesPerRoom) {
            const int key = device0 % devicesPerRoom;
            line(3, key == liftKey ? "E   CALL / RIDE LIFT" : std::format("E   {}", device.labels[key]));
        }
    } else if (branch_index(state.room) >= 0 && done(state.room) && !bit(level_.unlocked, state.room)) {
        int start = mainRooms + branch_index(state.room) * rooms_per_junction;
        unsigned mask = unsigned(level_.solved >> start);
        line(3, std::format("JUNCTION   UPPER {}/4    LOWER {}/4", std::popcount(mask & 15u),
                            std::popcount((mask >> 4) & 15u)));
    }
    return packet;
}

void Renderer::record(VkCommandBuffer commandBuffer, std::uint32_t imageIndex, const CameraView &view,
                      const FrameState &state) const {
    const VkCommandBufferBeginInfo beginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                             .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    check(vkBeginCommandBuffer(commandBuffer, &beginInfo));

    // The instances only need rewriting when something visible from this room has moved.
    const auto beside = [&](int room) { return visibleRooms_[state.room][room]; };
    constexpr unsigned tankBits = stationBits::tankA.mask() | stationBits::tankB.mask();
    const bool changedRoom = state.room != previous_.room || state.actorRoomRevision != previous_.actorRoomRevision;
    const bool fansTurned = state.room >= rooms::pressure_trim && state.exhibitTime != previous_.exhibitTime;
    const bool rotorTurned = beside(rooms::intake) && state.rotorAngle != previous_.rotorAngle;
    const bool opticsTurned = beside(rooms::optics) && state.pose != previous_.pose;
    const bool tanksChanged = beside(rooms::cryogenics) && ((state.stations ^ previous_.stations) & tankBits);
    if (state.geometryRevision != previous_.geometryRevision || changedRoom ||
        state.physicsRevision != previous_.physicsRevision || fansTurned || rotorTurned ||
        state.lift != previous_.lift || opticsTurned || tanksChanged)
        updateScene(commandBuffer, state, changedRoom);

    // The previous frame's blit must finish reading the output image before it
    // is overwritten, and its average must be written before it is read again.
    const std::array beforeTrace{
        imageBarrier(guide_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL,
                     VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT,
                     VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR, VK_ACCESS_2_SHADER_WRITE_BIT),
        imageBarrier(output_.image, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_GENERAL, VK_PIPELINE_STAGE_2_BLIT_BIT,
                     VK_ACCESS_2_NONE, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT),
        imageBarrier(accumulation_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_GENERAL,
                     VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
                     VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR,
                     VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT),
    };
    pipelineBarrier(commandBuffer, beforeTrace);

    const gpu::DeckPacket packet = deckPacket(view, state);
    constexpr auto readers = VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT;
    memoryBarrier(commandBuffer, readers | VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT,
                  VK_ACCESS_2_SHADER_STORAGE_READ_BIT | VK_ACCESS_2_TRANSFER_WRITE_BIT,
                  VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT);
    vkCmdUpdateBuffer(commandBuffer, deckBuffer_.buffer, 0, sizeof(packet), &packet);
    memoryBarrier(commandBuffer, VK_PIPELINE_STAGE_2_ALL_TRANSFER_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT, readers,
                  VK_ACCESS_2_SHADER_STORAGE_READ_BIT);
    gpu::FrameConstants constants{
        .eye = toVec4(view.eye),
        .forward = toVec4(view.forward),
        .right = toVec4(view.right),
        .up = toVec4(view.up),
        .effects = {state.room >= rooms::optics ? state.exhibitTime : state.time, float(lampOffsets_[state.room]),
                    float(state.room), state.errorTime},
        .splash = state.splash,
        .counters = {accumulatedFrames_, static_cast<std::uint32_t>(frameIndex_), waveTick_,
                     lampOffsets_[state.room + 1]},
        .state = {state.flags, state.stations, state.nearby, state.stars | state.workshopHud},
    };
    constants.splash.w = state.phase;
    constexpr auto stages = VK_SHADER_STAGE_COMPUTE_BIT | VK_SHADER_STAGE_RAYGEN_BIT_KHR;
    const auto push = [&] {
        vkCmdPushConstants(commandBuffer, pipelineLayout_, stages, 0, sizeof(constants), &constants);
    };
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, pipelineLayout_, 0, 1, &descriptorSet_, 0,
                            nullptr);
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, wavePipeline_);
    // Water: one dispatch per simulation step; only the first carries the new splash.
    for (std::uint32_t i = 0; i < state.waveSteps; ++i) {
        memoryBarrier(
            commandBuffer, VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR | VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
            VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT,
            VK_ACCESS_2_SHADER_READ_BIT | VK_ACCESS_2_SHADER_WRITE_BIT);
        constants.counters.z = waveTick_ + i;
        if (i > 0)
            constants.splash.z = 0;
        push();
        vkCmdDispatch(commandBuffer, (gpu::kWaveX + 7) / 8, (gpu::kWaveZ + 7) / 8, 1);
    }
    memoryBarrier(commandBuffer, VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_WRITE_BIT,
                  VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR, VK_ACCESS_2_SHADER_READ_BIT);
    constants.counters.z = waveTick_ + state.waveSteps;
    push();
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR, pipeline_);
    vkCmdBindDescriptorSets(commandBuffer, VK_PIPELINE_BIND_POINT_RAY_TRACING_KHR, pipelineLayout_, 0, 1,
                            &descriptorSet_, 0, nullptr);
    vkrt.cmdTraceRays(commandBuffer, &raygenRegion_, &missRegion_, &hitRegion_, &callableRegion_, imageExtent_.width,
                      imageExtent_.height, 1);

    memoryBarrier(commandBuffer, VK_PIPELINE_STAGE_2_RAY_TRACING_SHADER_BIT_KHR, VK_ACCESS_2_SHADER_WRITE_BIT,
                  VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_READ_BIT);
    vkCmdBindPipeline(commandBuffer, VK_PIPELINE_BIND_POINT_COMPUTE, displayPipeline_);
    vkCmdDispatch(commandBuffer, (imageExtent_.width + 7) / 8, (imageExtent_.height + 7) / 8, 1);

    // The swapchain image barrier uses the blit stage that the submission's
    // acquire wait is tied to, so its layout change happens after the wait.
    const VkImage target = swapchain_.image(imageIndex);
    const std::array beforeBlit{
        imageBarrier(output_.image, VK_IMAGE_LAYOUT_GENERAL, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                     VK_PIPELINE_STAGE_2_COMPUTE_SHADER_BIT, VK_ACCESS_2_SHADER_STORAGE_WRITE_BIT,
                     VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_READ_BIT),
        imageBarrier(target, VK_IMAGE_LAYOUT_UNDEFINED, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                     VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_NONE, VK_PIPELINE_STAGE_2_BLIT_BIT,
                     VK_ACCESS_2_TRANSFER_WRITE_BIT),
    };
    pipelineBarrier(commandBuffer, beforeBlit);

    // A blit (not a copy) converts between RGBA and the swapchain's BGRA if needed.
    const VkOffset3D corner{static_cast<std::int32_t>(imageExtent_.width),
                            static_cast<std::int32_t>(imageExtent_.height), 1};
    const VkImageBlit2 region{.sType = VK_STRUCTURE_TYPE_IMAGE_BLIT_2,
                              .srcSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                              .srcOffsets = {{0, 0, 0}, corner},
                              .dstSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
                              .dstOffsets = {{0, 0, 0}, corner}};
    const VkBlitImageInfo2 blit{.sType = VK_STRUCTURE_TYPE_BLIT_IMAGE_INFO_2,
                                .srcImage = output_.image,
                                .srcImageLayout = VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL,
                                .dstImage = target,
                                .dstImageLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                                .regionCount = 1,
                                .pRegions = &region,
                                .filter = VK_FILTER_NEAREST};
    vkCmdBlitImage2(commandBuffer, &blit);

    // The second scope must meet the semaphore signal (ALL_COMMANDS) so that the
    // layout change is ordered before presentation.
    const auto toPresent = imageBarrier(target, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_PRESENT_SRC_KHR,
                                        VK_PIPELINE_STAGE_2_BLIT_BIT, VK_ACCESS_2_TRANSFER_WRITE_BIT,
                                        VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT, VK_ACCESS_2_NONE);
    pipelineBarrier(commandBuffer, {&toPresent, 1});
    check(vkEndCommandBuffer(commandBuffer));
}
