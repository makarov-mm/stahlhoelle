#include "render/metal/MetalRenderer.h"
#include "render/metal/TraceScale.h"
#include "platform/macos/Window.h"
#include "render/Bvh.h"
#include "storage/SaveSlots.h"
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL_metal.h>
#include <algorithm>
#include <cstdlib>
#include <cstring>
#include <stdexcept>
#include <unordered_map>

namespace {
template <typename T> T checked(T object, const char *what) {
    if (!object)
        throw std::runtime_error(std::string("Metal: ") + what);
    return object;
}

void waitForCompletion(id<MTLCommandBuffer> commands) {
    if (!commands)
        return;
    [commands waitUntilCompleted];
    if (commands.status != MTLCommandBufferStatusCompleted)
        throw std::runtime_error(commands.error.localizedDescription.UTF8String ?: "Metal command failed");
}

id<MTLComputePipelineState> loadPipeline(id<MTLDevice> device, const std::filesystem::path &path) {
    NSError *error = nil;
    NSString *source = [NSString stringWithContentsOfFile:@(path.c_str()) encoding:NSUTF8StringEncoding error:&error];
    MTLCompileOptions *options = [MTLCompileOptions new];
    options.languageVersion = MTLLanguageVersion2_4;
    id<MTLLibrary> library = source ? [device newLibraryWithSource:source options:options error:&error] : nil;
    auto function = [library newFunctionWithName:@"main0"];
    auto pipeline = function ? [device newComputePipelineStateWithFunction:function error:&error] : nil;
    if (!pipeline)
        throw std::runtime_error(path.string() + ": " +
                                 (error.localizedDescription.UTF8String ?: "kernel main0 unavailable"));
    return pipeline;
}

template <typename T> id<MTLBuffer> upload(id<MTLDevice> device, const std::vector<T> &values, size_t extraBytes = 0) {
    const size_t dataBytes = values.size() * sizeof(T);
    const size_t totalBytes = std::max<size_t>(dataBytes + extraBytes, sizeof(T));
    id<MTLBuffer> buf = checked([device newBufferWithLength:totalBytes options:MTLResourceStorageModeShared], "buffer");
    if (dataBytes > 0)
        std::memcpy(buf.contents, values.data(), dataBytes);
    return buf;
}

id<MTLTexture> texture(id<MTLDevice> device, MTLPixelFormat format, PixelSize size) {
    auto desc = [MTLTextureDescriptor texture2DDescriptorWithPixelFormat:format
                                                                   width:size.width
                                                                  height:size.height
                                                               mipmapped:NO];
    desc.usage = MTLTextureUsageShaderRead | MTLTextureUsageShaderWrite;
    desc.storageMode = MTLStorageModePrivate;
    return checked([device newTextureWithDescriptor:desc], "allocate image");
}

PixelSize scaledTraceSize(PixelSize display, unsigned scalePercent) {
    const unsigned clamped = std::clamp(scalePercent, 50u, 100u);
    if (clamped >= 100u)
        return display;
    const auto scaleDim = [&](unsigned dim) { return std::max(1u, (dim * clamped + 50u) / 100u); };
    return {scaleDim(display.width), scaleDim(display.height)};
}

float halton(unsigned index, unsigned base) {
    float f = 1.f, result = 0.f;
    for (unsigned i = index; i > 0; i /= base) {
        f /= static_cast<float>(base);
        result += f * static_cast<float>(i % base);
    }
    return result;
}

id<MTLAccelerationStructure> build(id<MTLDevice> device, id<MTLAccelerationStructureCommandEncoder> encoder,
                                   MTLAccelerationStructureDescriptor *descriptor) {
    auto sizes = [device accelerationStructureSizesWithDescriptor:descriptor];
    auto structure = checked([device newAccelerationStructureWithSize:sizes.accelerationStructureSize],
                             "allocate acceleration structure");
    auto scratch = checked([device newBufferWithLength:std::max<NSUInteger>(sizes.buildScratchBufferSize, 1)
                                               options:MTLResourceStorageModePrivate],
                           "allocate build scratch");
    [encoder buildAccelerationStructure:structure descriptor:descriptor scratchBuffer:scratch scratchBufferOffset:0];
    return structure;
}
} // namespace

struct MetalContext::Impl {
    id<MTLDevice> device;
    id<MTLCommandQueue> queue;
    CAMetalLayer *layer{};
    id<MTLComputePipelineState> trace, bvhTrace, display, water;
    id<MTLSamplerState> linearClamp;
    bool hardwareRayTracing = false;
};

MetalContext::MetalContext(Window &window, bool allowHardwareRt) : impl_(std::make_unique<Impl>()) {
    if (const char *force = std::getenv("STAHLHOELLE_FORCE_COMPUTE");
        force && (force[0] == '1' || force[0] == 'y' || force[0] == 'Y'))
        allowHardwareRt = false;
    @autoreleasepool {
        auto &c = *impl_;
        c.device = checked(MTLCreateSystemDefaultDevice(), "no Metal device available");
        c.hardwareRayTracing = allowHardwareRt && c.device.supportsRaytracing;
        c.queue = checked([c.device newCommandQueue], "create command queue");
        MTLSamplerDescriptor *samp = [MTLSamplerDescriptor new];
        samp.minFilter = MTLSamplerMinMagFilterLinear;
        samp.magFilter = MTLSamplerMinMagFilterLinear;
        samp.sAddressMode = MTLSamplerAddressModeClampToEdge;
        samp.tAddressMode = MTLSamplerAddressModeClampToEdge;
        c.linearClamp = checked([c.device newSamplerStateWithDescriptor:samp], "create history sampler");
        if (void *rawLayer = window.metalLayer()) {
            c.layer = (__bridge CAMetalLayer *)rawLayer;
            c.layer.device = c.device;
            c.layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
            c.layer.framebufferOnly = NO;
        }
    }
}
MetalContext::~MetalContext() = default;
std::string MetalContext::deviceName() const { return impl_->device.name.UTF8String; }
std::string MetalContext::deviceKey() const {
    NSString *os = NSProcessInfo.processInfo.operatingSystemVersionString;
    std::string key = std::string(impl_->device.name.UTF8String) + "|" + os.UTF8String;
    for (char &c : key)
        if (c == ' ' || c == '\t' || c == '\n')
            c = '_';
    return key;
}
bool MetalContext::hasHardwareRayTracing() const { return impl_->hardwareRayTracing; }

struct MetalRenderer::Impl {
    MetalContext::Impl &context;
    const Scene &scene;
    RenderScene renderScene;
    BvhScene bvh;
    id<MTLBuffer> vertices, indices, materials, skins, lamps, waves, bvhNodes, bvhTris, bvhInstances;
    TraceScale traceScale;
    double previousGpuEnd = 0;
    struct Frame {
        unsigned autoScale{};
        id<MTLBuffer> hud, tlasUpload;
        id<MTLCommandBuffer> commands;
    };
    std::array<Frame, 2> frames{};
    size_t staticBvhNodesBytes = 0;
    TlasCapacity capacity{};
    std::vector<MeshRange> ranges;
    std::vector<id<MTLAccelerationStructure>> meshes;
    id<MTLAccelerationStructure> world;
    NSArray<id<MTLAccelerationStructure>> *visibleMeshes;
    id<MTLTexture> output, accumulation, guide, history[2];
    FrameState previous{};
    CameraView previousView{};
    bool hasPreviousView = false;
    bool rtWorldValid = false;
    uint32_t softwareTlasRoot = gpu::kInvalidBvhIndex;
    Impl(MetalContext::Impl &c, const Scene &s) : context(c), scene(s), renderScene(s) {}

    void updateWorld(id<MTLCommandBuffer> cmd, const FrameState &state) {
        const auto poses = renderScene.visibleInstances(state);
        auto device = context.device;
        std::vector<MTLAccelerationStructureUserIDInstanceDescriptor> instances;
        instances.reserve(poses.size());
        NSMutableArray *children = [NSMutableArray array];
        std::unordered_map<unsigned, unsigned> used;
        auto encoder = [cmd accelerationStructureCommandEncoder];
        for (const auto &pose : poses) {
            const auto &part = scene.instances[pose.index];
            auto [entry, added] = used.try_emplace(part.mesh, static_cast<unsigned>(children.count));
            if (added) {
                if (!meshes[part.mesh]) {
                    const auto &range = ranges[part.mesh];
                    auto triangles = [MTLAccelerationStructureTriangleGeometryDescriptor descriptor];
                    triangles.vertexBuffer = vertices;
                    triangles.vertexBufferOffset = size_t(range.firstVertex) * sizeof(Vertex);
                    triangles.vertexStride = sizeof(Vertex);
                    triangles.indexBuffer = indices;
                    triangles.indexBufferOffset = size_t(range.firstIndex) * sizeof(uint32_t);
                    triangles.indexType = MTLIndexTypeUInt32;
                    triangles.triangleCount = range.indexCount / 3;
                    triangles.opaque = YES;
                    auto desc = [MTLPrimitiveAccelerationStructureDescriptor descriptor];
                    desc.geometryDescriptors = @[ triangles ];
                    meshes[part.mesh] = build(device, encoder, desc);
                }
                [children addObject:meshes[part.mesh]];
            }
            MTLAccelerationStructureUserIDInstanceDescriptor instance{};
            for (int col = 0; col < 4; ++col)
                for (int row = 0; row < 3; ++row)
                    instance.transformationMatrix.columns[col].elements[row] = pose.transform.matrix[row][col];
            instance.options = MTLAccelerationStructureInstanceOptionDisableTriangleCulling;
            instance.mask = part.mask;
            instance.userID = pose.index;
            instance.accelerationStructureIndex = entry->second;
            instances.push_back(instance);
        }
        [encoder endEncoding];
        auto desc = [MTLInstanceAccelerationStructureDescriptor descriptor];
        desc.instanceDescriptorType = MTLAccelerationStructureInstanceDescriptorTypeUserID;
        desc.instanceDescriptorStride = sizeof(MTLAccelerationStructureUserIDInstanceDescriptor);
        desc.instanceDescriptorBuffer = upload(device, instances);
        desc.instanceCount = instances.size();
        desc.instancedAccelerationStructures = children;
        encoder = [cmd accelerationStructureCommandEncoder];
        world = build(device, encoder, desc);
        [encoder endEncoding];
        visibleMeshes = children;
    }

    void prepareSoftwareBvh() {
        bvh = BvhScene{scene.meshes};
        staticBvhNodesBytes = bvh.blasNodes().size() * sizeof(gpu::BvhNode);
        capacity = tlasCapacity(scene.instances.size());
        auto device = context.device;
        bvhNodes = upload(device, bvh.blasNodes(), capacity.nodes * sizeof(gpu::BvhNode));
        bvhTris = upload(device, bvh.triangles());
        bvhInstances = checked([device newBufferWithLength:capacity.instances * sizeof(gpu::BvhInstance)
                                                    options:MTLResourceStorageModeShared], "BVH instances");
    }

    uint32_t updateSoftwareTlas(id<MTLCommandBuffer> cmd, Frame &frame, std::span<const InstancePose> poses) {
        const BvhFrameTlas tlas = bvh.buildTlas(scene, poses);
        if (tlas.root == gpu::kInvalidBvhIndex)
            return gpu::kInvalidBvhIndex;
        const size_t nodeCount = std::min(tlas.nodes.size(), capacity.nodes);
        const size_t instCount = std::min(tlas.instances.size(), capacity.instances);
        // Only this frame owns the staging bytes. The queue orders the copies after the previous trace.
        const size_t nodeBytes = nodeCount * sizeof(gpu::BvhNode);
        const size_t instanceBytes = instCount * sizeof(gpu::BvhInstance);
        if (frame.tlasUpload.length < nodeBytes + instanceBytes)
            frame.tlasUpload = checked([context.device newBufferWithLength:nodeBytes + instanceBytes
                                                                  options:MTLResourceStorageModeShared], "TLAS upload");
        auto *dst = static_cast<std::byte *>(frame.tlasUpload.contents);
        std::memcpy(dst, tlas.nodes.data(), nodeBytes);
        std::memcpy(dst + nodeBytes, tlas.instances.data(), instanceBytes);
        auto blit = [cmd blitCommandEncoder];
        [blit copyFromBuffer:frame.tlasUpload sourceOffset:0 toBuffer:bvhNodes
           destinationOffset:staticBvhNodesBytes size:nodeBytes];
        [blit copyFromBuffer:frame.tlasUpload sourceOffset:nodeBytes toBuffer:bvhInstances
           destinationOffset:0 size:instanceBytes];
        [blit endEncoding];
        return tlas.root;
    }
};

MetalRenderer::MetalRenderer(MetalContext &context, const Scene &scene, const std::filesystem::path &shaders,
                             std::function<void(float)> progress)
    : impl_(std::make_unique<Impl>(*context.impl_, scene)), hardwareRtAvailable_(context.hasHardwareRayTracing()) {
    const auto report = [&](float done) {
        if (progress)
            progress(done);
    };
    @autoreleasepool {
        report(0.f);
        auto &r = *impl_;
        auto &c = r.context;
        if (!c.display) {
            c.bvhTrace = loadPipeline(c.device, shaders / "bvh.comp.metal");
            report(.1f);
            c.water = loadPipeline(c.device, shaders / "water.comp.metal");
            report(.2f);
            c.display = loadPipeline(c.device, shaders / "display.comp.metal");
            report(.3f);
            if (c.hardwareRayTracing) {
                try {
                    c.trace = loadPipeline(c.device, shaders / "trace.comp.metal");
                } catch (...) {
                    c.hardwareRayTracing = false;
                    hardwareRtAvailable_ = false;
                    fellBackToCompute_ = true;
                }
            }
        }
        report(.4f);
        RenderGeometry geometry(scene, 256);
        report(.75f);
        r.ranges = std::move(geometry.meshes);
        r.meshes.resize(r.ranges.size());
        r.vertices = upload(c.device, geometry.vertices);
        r.indices = upload(c.device, geometry.indices);
        r.materials = upload(c.device, geometry.instanceData);
        r.skins = upload(c.device, scene.texels);
        r.lamps = upload(c.device, r.renderScene.lamps);
        r.waves = upload(c.device, std::vector<float>(gpu::kWaveX * gpu::kWaveZ * 4, 0));
        for (auto &frame : r.frames)
            frame.hud = checked([c.device newBufferWithLength:sizeof(gpu::HudPacket)
                                                      options:MTLResourceStorageModeShared], "HUD");
        report(1.f);
    }
}
MetalRenderer::~MetalRenderer() {
    for (auto &frame : impl_->frames)
        [frame.commands waitUntilCompleted];
}

void MetalRenderer::resetHistory() { impl_->hasPreviousView = false; }

void MetalRenderer::setVsync(bool on) {
    vsync_ = on;
    if (impl_->context.layer)
        impl_->context.layer.displaySyncEnabled = on;
}

bool MetalRenderer::render(const CameraView &view, PixelSize size, FrameState &state) {
    if (!size.width || !size.height)
        return false;
    @autoreleasepool {
        auto &r = *impl_;
        auto &c = r.context;
        auto &frame = r.frames[frame_ % r.frames.size()];
        waitForCompletion(frame.commands);
        const bool automatic = state.renderScale == 0;
        if (automatic) {
            // Metal overlaps successive command buffers. Count only the part of this
            // buffer that extends the GPU timeline, excluding idle time between submissions.
            const double start = std::max(frame.commands.GPUStartTime, r.previousGpuEnd);
            const double end = frame.commands.GPUEndTime;
            state.renderScale = r.traceScale.update(size, frame.autoScale, (end - start) * 1000.);
            r.previousGpuEnd = end;
        }
        frame.commands = nil;
        const PixelSize traceSize = scaledTraceSize(size, state.renderScale);
        if (!r.output || r.output.width != size.width || r.output.height != size.height) {
            r.output = texture(c.device, MTLPixelFormatBGRA8Unorm, size);
            r.history[0] = texture(c.device, MTLPixelFormatRGBA16Float, size);
            r.history[1] = texture(c.device, MTLPixelFormatRGBA16Float, size);
            c.layer.drawableSize = CGSizeMake(size.width, size.height);
            r.hasPreviousView = false;
            resetAccumulation();
        }
        if (!r.accumulation || r.accumulation.width != traceSize.width || r.accumulation.height != traceSize.height) {
            r.accumulation = texture(c.device, MTLPixelFormatRGBA32Float, traceSize);
            r.guide = texture(c.device, MTLPixelFormatRGBA32Float, traceSize);
            // Temporal history and reprojection use output coordinates, even across Auto scale steps.
            if (!automatic)
                r.hasPreviousView = false;
            resetAccumulation();
        }
        if (c.layer)
            c.layer.displaySyncEnabled = vsync_;
        id<CAMetalDrawable> drawable = [c.layer nextDrawable];
        if (c.layer && (!drawable || drawable.texture.width != size.width || drawable.texture.height != size.height))
            return false;
        auto cmd = checked([c.queue commandBuffer], "create frame command buffer");
        const bool useComputeBvh = !hardwareRtAvailable_ || (state.flags & kComputeBvh) != 0;
        uint32_t tlasRoot = gpu::kInvalidBvhIndex;
        if (useComputeBvh) {
            if (!r.bvhInstances)
                r.prepareSoftwareBvh();
            r.rtWorldValid = false;
            if (const auto poses = r.renderScene.changedSoftwarePoses(state))
                r.softwareTlasRoot = r.updateSoftwareTlas(cmd, frame, *poses);
            tlasRoot = r.softwareTlasRoot;
        } else {
            if (!r.rtWorldValid || !r.world || state.revision != r.previous.revision || state.room != r.previous.room ||
                state.time != r.previous.time || state.rotorAngle != r.previous.rotorAngle ||
                state.playerEye != r.previous.playerEye || state.lift != r.previous.lift)
                r.updateWorld(cmd, state);
            r.rtWorldValid = true;
        }

        auto packet = hudPacket(view, state, r.scene);
        const bool pathTraced = (state.flags & kPathTraced) != 0;
        const bool upscaled = traceSize.width != size.width || traceSize.height != size.height;
        const unsigned effectiveAa = pathTraced ? 0u : (upscaled ? 2u : state.aaMode);
        const bool cameraCut = !r.hasPreviousView || length(view.eye - r.previousView.eye) > 2.5f ||
                               dot(normalize(view.forward), normalize(r.previousView.forward)) < .25f ||
                               ((state.flags ^ r.previous.flags) & kPathTraced) != 0;
        const CameraView &prevCam = cameraCut ? view : r.previousView;
        packet.prevEye = {prevCam.eye.x, prevCam.eye.y, prevCam.eye.z, 0.f};
        packet.prevForward = {prevCam.forward.x, prevCam.forward.y, prevCam.forward.z, 0.f};
        packet.prevRight = {prevCam.right.x, prevCam.right.y, prevCam.right.z, 0.f};
        packet.prevUp = {prevCam.up.x, prevCam.up.y, prevCam.up.z, 0.f};
        float jx = 0.f, jy = 0.f;
        if (effectiveAa == 2u) {
            const unsigned phases = upscaled ? 32u : 16u;
            const unsigned phase = 1u + (frame_ % phases);
            jx = halton(phase, 2u) - .5f;
            jy = halton(phase, 3u) - .5f;
        }
        packet.temporal = {jx, jy, static_cast<float>(effectiveAa), !cameraCut && effectiveAa == 2u ? 1.f : 0.f};
        std::memcpy(frame.hud.contents, &packet, sizeof(packet));

        auto constants = r.renderScene.constants(view, state, samples_, frame_, wave_);
        constants.state.w = tlasRoot;
        const auto dispatch = [&](id<MTLComputeCommandEncoder> encoder, unsigned width, unsigned height) {
            [encoder setBytes:&constants length:sizeof(constants) atIndex:gpu::kBindingFrame];
            [encoder dispatchThreadgroups:MTLSizeMake((width + 7) / 8, (height + 7) / 8, 1)
                    threadsPerThreadgroup:MTLSizeMake(8, 8, 1)];
            [encoder endEncoding];
        };
        for (unsigned i = 0; i < state.waveSteps; ++i) {
            auto enc = [cmd computeCommandEncoder];
            [enc setComputePipelineState:c.water];
            [enc setBuffer:r.waves offset:0 atIndex:gpu::kBindingWaves];
            if (i)
                constants.splash.z = 0;
            constants.counters.z = wave_++;
            dispatch(enc, gpu::kWaveX, gpu::kWaveZ);
        }
        constants.counters.z = wave_;
        auto enc = [cmd computeCommandEncoder];
        if (useComputeBvh) {
            [enc setComputePipelineState:c.bvhTrace];
            [enc setBuffer:r.bvhNodes offset:0 atIndex:gpu::kBindingBvhNodes];
            [enc setBuffer:r.bvhTris offset:0 atIndex:gpu::kBindingBvhTris];
            [enc setBuffer:r.bvhInstances offset:0 atIndex:gpu::kBindingBvhInstances];
        } else {
            [enc setComputePipelineState:c.trace];
            [enc setAccelerationStructure:r.world atBufferIndex:gpu::kBindingScene];
            for (id<MTLAccelerationStructure> child in r.visibleMeshes)
                [enc useResource:child usage:MTLResourceUsageRead];
        }
        [enc setBuffer:r.vertices offset:0 atIndex:gpu::kBindingVertices];
        [enc setBuffer:r.indices offset:0 atIndex:gpu::kBindingIndices];
        [enc setBuffer:r.materials offset:0 atIndex:gpu::kBindingInstances];
        [enc setBuffer:r.skins offset:0 atIndex:gpu::kBindingSkins];
        [enc setBuffer:r.waves offset:0 atIndex:gpu::kBindingWaves];
        [enc setBuffer:r.lamps offset:0 atIndex:gpu::kBindingLamps];
        [enc setBuffer:frame.hud offset:0 atIndex:gpu::kBindingHud];
        [enc setTexture:r.accumulation atIndex:gpu::kBindingAccumulation];
        [enc setTexture:r.guide atIndex:gpu::kBindingGuide];
        dispatch(enc, traceSize.width, traceSize.height);

        const unsigned ping = frame_ & 1u;
        enc = [cmd computeCommandEncoder];
        [enc setComputePipelineState:c.display];
        [enc setTexture:r.accumulation atIndex:gpu::kBindingAccumulation];
        [enc setTexture:r.guide atIndex:gpu::kBindingGuide];
        [enc setTexture:r.output atIndex:gpu::kBindingOutput];
        [enc setTexture:r.history[ping] atIndex:gpu::kBindingHistoryIn];
        [enc setSamplerState:c.linearClamp atIndex:gpu::kBindingHistoryIn];
        [enc setTexture:r.history[ping ^ 1u] atIndex:gpu::kBindingHistoryOut];
        [enc setBuffer:frame.hud offset:0 atIndex:gpu::kBindingHud];
        dispatch(enc, size.width, size.height);
        if (drawable) {
            auto blit = [cmd blitCommandEncoder];
            [blit copyFromTexture:r.output toTexture:drawable.texture];
            [blit endEncoding];
            [cmd presentDrawable:drawable];
        }
        [cmd commit];
        frame.autoScale = automatic ? state.renderScale : 0;
        frame.commands = cmd;
        r.previous = state;
        r.previousView = view;
        r.hasPreviousView = true;
        ++samples_;
        ++frame_;
        return true;
    }
}

void MetalRenderer::captureBmp(const std::filesystem::path &path, Thumbnail *preview) const {
    @autoreleasepool {
        auto &r = *impl_;
        for (const auto &frame : r.frames)
            waitForCompletion(frame.commands);
        auto width = r.output.width, height = r.output.height;
        auto pitch = (width * 4 + 255) / 256 * 256;
        auto buffer = checked([r.context.device newBufferWithLength:pitch * height
                                                            options:MTLResourceStorageModeShared],
                              "capture buffer");
        auto cmd = [r.context.queue commandBuffer];
        auto blit = [cmd blitCommandEncoder];
        [blit copyFromTexture:r.output
                         sourceSlice:0
                         sourceLevel:0
                        sourceOrigin:MTLOriginMake(0, 0, 0)
                          sourceSize:MTLSizeMake(width, height, 1)
                            toBuffer:buffer
                   destinationOffset:0
              destinationBytesPerRow:pitch
            destinationBytesPerImage:pitch * height];
        [blit endEncoding];
        [cmd commit];
        waitForCompletion(cmd);
        if (preview) {
            preview->sample(buffer.contents, unsigned(width), unsigned(height), unsigned(pitch), true);
            return;
        }
        auto surface = SDL_CreateSurfaceFrom(static_cast<int>(width), static_cast<int>(height), SDL_PIXELFORMAT_BGRA32,
                                             buffer.contents, static_cast<int>(pitch));
        const bool ok = surface && SDL_SaveBMP(surface, path.c_str());
        SDL_DestroySurface(surface);
        if (!ok)
            throw std::runtime_error(std::string("Write capture: ") + SDL_GetError());
    }
}
