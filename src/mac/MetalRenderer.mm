#include "MetalRenderer.h"
#include "Window.h"
#import <Metal/Metal.h>
#import <QuartzCore/CAMetalLayer.h>
#include <SDL3/SDL_metal.h>
#include <algorithm>
#include <cstring>
#include <stdexcept>
#include <unordered_map>

namespace {
template <typename T> T checked(T object, const char *what) {
    if (!object)
        throw std::runtime_error(std::string("Metal: ") + what);
    return object;
}

void finish(id<MTLCommandBuffer> commands) {
    [commands commit];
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

template <typename T> id<MTLBuffer> upload(id<MTLDevice> device, const std::vector<T> &values) {
    if (values.empty())
        return checked([device newBufferWithLength:sizeof(T) options:MTLResourceStorageModeShared], "empty buffer");
    return checked([device newBufferWithBytes:values.data()
                                       length:values.size() * sizeof(T)
                                      options:MTLResourceStorageModeShared],
                   "upload buffer");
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
    SDL_MetalView view{};
    CAMetalLayer *layer;
    id<MTLComputePipelineState> trace, display, water;
    ~Impl() {
        if (view)
            SDL_Metal_DestroyView(view);
    }
};

MetalContext::MetalContext(Window &window) : impl_(std::make_unique<Impl>()) {
    @autoreleasepool {
        auto &c = *impl_;
        c.device = checked(MTLCreateSystemDefaultDevice(), "no Metal device available");
        if (!c.device.supportsRaytracing)
            throw std::runtime_error("The GPU must support Metal ray tracing");
        c.queue = checked([c.device newCommandQueue], "create command queue");
        if (window.native()) {
            c.view = checked(SDL_Metal_CreateView(window.native()), SDL_GetError());
            c.layer = (__bridge CAMetalLayer *)SDL_Metal_GetLayer(c.view);
            c.layer.device = c.device;
            c.layer.pixelFormat = MTLPixelFormatBGRA8Unorm;
            c.layer.framebufferOnly = NO; // final image is copied to the drawable
        }
    }
}
MetalContext::~MetalContext() = default;
std::string MetalContext::deviceName() const { return impl_->device.name.UTF8String; }

struct MetalRenderer::Impl {
    MetalContext::Impl &context;
    const Scene &scene;
    RenderScene renderScene;
    id<MTLBuffer> vertices, indices, materials, skins, lamps, waves, hud;
    std::vector<MeshRange> ranges;
    std::vector<id<MTLAccelerationStructure>> meshes;
    id<MTLAccelerationStructure> world;
    NSArray<id<MTLAccelerationStructure>> *visibleMeshes;
    id<MTLTexture> output, accumulation, guide;
    FrameState previous{};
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
};

MetalRenderer::MetalRenderer(MetalContext &context, const Scene &scene, const std::filesystem::path &shaders,
                             std::function<void(float)> progress)
    : impl_(std::make_unique<Impl>(*context.impl_, scene)) {
    @autoreleasepool {
        auto &r = *impl_;
        auto &c = r.context;
        if (!c.display) {
            c.trace = loadPipeline(c.device, shaders / "trace.comp.metal");
            c.water = loadPipeline(c.device, shaders / "water.comp.metal");
            c.display = loadPipeline(c.device, shaders / "display.comp.metal");
        }
        progress(.4f);
        RenderGeometry geometry(scene, 256);
        r.ranges = std::move(geometry.meshes);
        r.meshes.resize(r.ranges.size());
        r.vertices = upload(c.device, geometry.vertices);
        r.indices = upload(c.device, geometry.indices);
        r.materials = upload(c.device, geometry.instanceData);
        r.skins = upload(c.device, scene.texels);
        r.lamps = upload(c.device, r.renderScene.lamps);
        r.waves = upload(c.device, std::vector<float>(gpu::kWaveX * gpu::kWaveZ * 4, 0));
        r.hud =
            checked([c.device newBufferWithLength:sizeof(gpu::HudPacket) options:MTLResourceStorageModeShared], "HUD");
        progress(1);
    }
}
MetalRenderer::~MetalRenderer() = default;

void MetalRenderer::setVsync(bool on) {
    vsync_ = on;
    if (impl_->context.layer)
        impl_->context.layer.displaySyncEnabled = on;
}

bool MetalRenderer::render(const CameraView &view, PixelSize size, const FrameState &state) {
    if (!size.width || !size.height)
        return false;
    @autoreleasepool {
        auto &r = *impl_;
        auto &c = r.context;
        if (r.output.width != size.width || r.output.height != size.height) {
            r.output = texture(c.device, MTLPixelFormatBGRA8Unorm, size);
            r.accumulation = texture(c.device, MTLPixelFormatRGBA32Float, size);
            r.guide = texture(c.device, MTLPixelFormatRGBA32Float, size);
            c.layer.drawableSize = CGSizeMake(size.width, size.height);
            resetAccumulation();
        }
        if (c.layer)
            c.layer.displaySyncEnabled = vsync_;
        id<CAMetalDrawable> drawable = [c.layer nextDrawable];
        if (c.layer && (!drawable || drawable.texture.width != size.width || drawable.texture.height != size.height))
            return false;
        auto cmd = checked([c.queue commandBuffer], "create frame command buffer");
        if (!r.world || state.revision != r.previous.revision || state.room != r.previous.room ||
            state.time != r.previous.time || state.rotor_angle != r.previous.rotor_angle || state.lift != r.previous.lift)
            r.updateWorld(cmd, state);

        const auto packet = hud_packet(view, state, r.scene);
        std::memcpy(r.hud.contents, &packet, sizeof(packet));
        auto constants = r.renderScene.constants(view, state, samples_, frame_, wave_);
        const auto dispatch = [&](id<MTLComputeCommandEncoder> encoder, unsigned width, unsigned height) {
            [encoder setBytes:&constants length:sizeof(constants) atIndex:gpu::kBindingFrame];
            [encoder dispatchThreadgroups:MTLSizeMake((width + 7) / 8, (height + 7) / 8, 1)
                    threadsPerThreadgroup:MTLSizeMake(8, 8, 1)];
            [encoder endEncoding];
        };
        for (unsigned i = 0; i < state.wave_steps; ++i) {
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
        [enc setComputePipelineState:c.trace];
        [enc setAccelerationStructure:r.world atBufferIndex:gpu::kBindingScene];
        for (id<MTLAccelerationStructure> child in r.visibleMeshes)
            [enc useResource:child usage:MTLResourceUsageRead];
        [enc setBuffer:r.vertices offset:0 atIndex:gpu::kBindingVertices];
        [enc setBuffer:r.indices offset:0 atIndex:gpu::kBindingIndices];
        [enc setBuffer:r.materials offset:0 atIndex:gpu::kBindingInstances];
        [enc setBuffer:r.skins offset:0 atIndex:gpu::kBindingSkins];
        [enc setBuffer:r.waves offset:0 atIndex:gpu::kBindingWaves];
        [enc setBuffer:r.lamps offset:0 atIndex:gpu::kBindingLamps];
        [enc setBuffer:r.hud offset:0 atIndex:gpu::kBindingHud];
        [enc setTexture:r.accumulation atIndex:gpu::kBindingAccumulation];
        [enc setTexture:r.guide atIndex:gpu::kBindingGuide];
        dispatch(enc, size.width, size.height);
        enc = [cmd computeCommandEncoder];
        [enc setComputePipelineState:c.display];
        [enc setTexture:r.accumulation atIndex:gpu::kBindingAccumulation];
        [enc setTexture:r.guide atIndex:gpu::kBindingGuide];
        [enc setTexture:r.output atIndex:gpu::kBindingOutput];
        [enc setBuffer:r.hud offset:0 atIndex:gpu::kBindingHud];
        dispatch(enc, size.width, size.height);
        if (drawable) {
            auto blit = [cmd blitCommandEncoder];
            [blit copyFromTexture:r.output toTexture:drawable.texture];
            [blit endEncoding];
            [cmd presentDrawable:drawable];
        }
        finish(cmd);
        r.previous = state;
        ++samples_;
        ++frame_;
        return true;
    }
}

void MetalRenderer::captureBmp(const std::filesystem::path &path) const {
    @autoreleasepool {
        auto &r = *impl_;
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
        finish(cmd);
        auto surface = SDL_CreateSurfaceFrom(static_cast<int>(width), static_cast<int>(height), SDL_PIXELFORMAT_BGRA32,
                                             buffer.contents, static_cast<int>(pitch));
        const bool ok = surface && SDL_SaveBMP(surface, path.c_str());
        SDL_DestroySurface(surface);
        if (!ok)
            throw std::runtime_error(std::string("Write capture: ") + SDL_GetError());
    }
}
