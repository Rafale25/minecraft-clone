#pragma once

#include "IWorldRender.hpp"
#include "DescriptorSet.hpp"
#include "ChunkMesh.hpp"
#include "LinearBufferAllocator.hpp"
#include "RenderPass.hpp"
#include "Sampler.hpp"
#include "Pipeline.hpp"
#include "ShaderProgram.hpp"
#include "Shadowmap.hpp"
#include "BufferAllocator.hpp"
#include "Buffer.hpp"
#include "ThreadPool.hpp"
#include "CameraFps.hpp"
#include "unordered_dense.h"
#include <glm/gtx/hash.hpp>
#include <glm/gtx/euler_angles.hpp>
#include <unordered_set>
// #include "StructGPUBuffer.hpp"

struct ChunkMesh;
struct ChunkRawMesh;
class Camera;

class WorldRenderer : public IWorldRenderer
{
    static constexpr int VERTEX_SIZE = sizeof(uint64_t);

public:
    WorldRenderer();
    ~WorldRenderer();

    void onDeletedChunk(const glm::ivec3& chunk_pos) override;
    void onAddedChunk(const glm::ivec3& chunk_pos) override;
    void onResize(int32_t width, int32_t height) override;

    void render(const Camera &camera) override;
    void update() override;
    void imguiRender() override;

private:
    void processChunksToMesh();
    void allocateVAOforWaitingChunks();

    void setDefaultRenderState();

    void generateDrawCommands(
        std::vector<VkDrawIndirectCommand>& commands_opaque,
        std::vector<VkDrawIndirectCommand>& commands_translucent,
        const glm::mat4 &view_projection,
        bool use_frustum_culling);

    void renderTerrain(
        RenderPass& renderpass,
        Pipeline& pipeline,
        const std::vector<VkDrawIndirectCommand>& commands_opaque,
        const std::vector<VkDrawIndirectCommand>& commands_translucent,
        bool drawTranslucent = true,
        int32_t cascade = 0
    );

    void renderEntities() const;

    glm::vec3 getSunDirection() const;
    glm::quat getSunQuaternionRotation() const;

public:
    Shadowmap m_shadowmap{2048};
    // GLuint m_textureView[4]{};

    float m_maxShadowDistance = 350.0f;
    float m_sunRotation = glm::radians(90.0f);
    float m_sunPitch = glm::radians(20.0f);
    float m_sunYaw = glm::radians(128.0f);

    FPSCamera m_shadowCamera; // camera used for shadow calculations
    bool m_isShadowCameraFreezed = false;
    bool m_debugDrawShadowmapFrustums = false;

    int32_t m_chunksDrawn;
    bool m_wireframeEnabled = false;

    Texture my_texture{};

    Pipeline m_pipelineSkybox{};
    Buffer m_cubemapBufferVertex{};

    Pipeline m_pipelineShadowmap{};

    DescriptorSetLayout m_descLayoutVolumetrics{};
    DescriptorSet m_descriptorSetVolumetrics{};
    Pipeline m_pipelineVolumetrics{};

    // ankerl::unordered_dense::map<std::string, Pipeline> m_pipelines;

    Sampler m_sampler{};
    DescriptorSetLayout m_descLayoutCube{};
    DescriptorSet m_descriptorSetCube{};
    Pipeline m_pipelineCube{};

    Texture m_textureColor;
    Texture m_textureWorldPosition;
    Texture m_textureNormals;
    Texture m_textureVolumetrics;

    VkDescriptorSet m_textureColorDS{ VK_NULL_HANDLE };
    VkDescriptorSet m_textureWorldPositionDS{ VK_NULL_HANDLE };
    VkDescriptorSet m_textureNormalsDS{ VK_NULL_HANDLE };
    VkDescriptorSet m_textureVolumetricsDS{ VK_NULL_HANDLE };

    VkDescriptorSet m_textureShadowmapDS[4] { VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE, VK_NULL_HANDLE };

    Buffer m_fullscreenquadVertices;
    Buffer m_fullscreenquadIndices;
    // Texture m_textureDepth;

    // m_meshQuadFullscreen
    // Mesh m_quadFS = Geometry::quad_2d();
    // Mesh _skybox_cube = Geometry::cube(glm::vec3(1000.0f), glm::vec3(0.0f)); // make it big to avoid clipping with high FOV (>120)

    // std::unordered_map<std::string, ShaderProgram> _shaders = {
    //     {"cube",                {RESSOURCE_PATH "shaders/cube.vs",              RESSOURCE_PATH "shaders/cube.fs"            }},
    //     {"cube_depth_only",     {RESSOURCE_PATH "shaders/cube_depth_only.vs",   RESSOURCE_PATH "shaders/cube_depth_only.fs" }},
    //     {"mesh",                {RESSOURCE_PATH "shaders/mesh.vs",              RESSOURCE_PATH "shaders/mesh.fs"            }},
    //     {"postprocessing",      {RESSOURCE_PATH "shaders/texcoords.vs",         RESSOURCE_PATH "shaders/postprocess.fs"     }},
    //     {"skybox",              {RESSOURCE_PATH "shaders/skybox.vs",            RESSOURCE_PATH "shaders/skybox.fs"          }},
    //     {"volumetrics",         {RESSOURCE_PATH "shaders/texcoords.vs",         RESSOURCE_PATH "shaders/volumetrics.fs"     }},
    //     {"bloom_combine",       {RESSOURCE_PATH "shaders/texcoords.vs",         RESSOURCE_PATH "shaders/bloom_combine.fs"   }},
    // };

    const int32_t CHUNK_DELETE_DISTANCE_OFFSET = 2;

    const uint32_t MAX_COMMANDS = 800'000;
    const uint32_t MAX_MEMORY = 2'147'483'647;

    BufferAllocator m_bufferAllocatorVertices {"BufferAllocatorVertice", MAX_MEMORY, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT};

    LinearBufferAllocator m_linearBufferAllocator;

    ThreadPool m_threadPool;

    std::unordered_set<glm::ivec3> m_chunksToRemesh;
    std::vector<std::tuple<glm::ivec3, ChunkRawMesh>> m_chunksWaitingBufferslot;
    std::mutex m_chunksWaitingBufferslot_mutex;

    ankerl::unordered_dense::map<glm::ivec3, ChunkMesh> m_meshes;
};
