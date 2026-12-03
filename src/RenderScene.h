#pragma once
#include "Hud.h"
#include "Scene.h"
#include <span>

struct MeshRange {
    std::uint32_t firstVertex, vertexCount, firstIndex, indexCount;
};
struct RenderGeometry {
    explicit RenderGeometry(const Scene &scene, size_t bufferAlignment = 1);
    std::vector<Vertex> vertices;
    std::vector<std::uint32_t> indices;
    std::vector<MeshRange> meshes;
    std::vector<gpu::InstanceData> instanceData;
};

struct InstancePose {
    unsigned index;
    struct Transform {
        float matrix[3][4];
    } transform{{{1, 0, 0, 0}, {0, 1, 0, 0}, {0, 0, 1, 0}}};
};

struct RenderScene {
    explicit RenderScene(const Scene &scene);
    std::vector<InstancePose> visibleInstances(const FrameState &state) const;
    static std::array<bool, sector::count> sectorsInView(const FrameState &state);
    gpu::FrameConstants constants(const CameraView &, const FrameState &, unsigned samples, unsigned frame,
                                  unsigned wave) const;
    std::vector<gpu::Lamp> lamps;

  private:
    const Scene &level_;
    std::array<unsigned, sector::count + 1> lampOffsets_{};
    std::array<unsigned, sector::count> ownLamps_{};
    std::vector<unsigned> scenery_;
    std::vector<std::vector<std::vector<unsigned>>> pictures_;
};
