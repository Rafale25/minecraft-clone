#include "GlobalState.hpp"
#include "WorldRenderer.hpp"
#include "Frustum.hpp"
#include "GraphicsPipelineBuilder.hpp"
#include "Logger.hpp"
#include "PushConstants.hpp"
#include "RenderPass.hpp"
#include "TextureManager.hpp"
#include "World.hpp"
#include "Chunk.hpp"
#include "camera/Camera.hpp"
#include "AABB.hpp"
#include "BlockTextureManager.hpp"
#include "DebugDraw.hpp"
// #include "Profiler.hpp"
#include "geometry/geometry.hpp"

#include "glm/ext/quaternion_float.hpp"
#include "glm/gtc/quaternion.hpp"
#include "imgui_impl_vulkan.h"
// #include <GLFW/glfw3.h>

inline double nsToMs(int64_t ns) {
    return double(ns) / 1e6;
}

inline double nsToS(int64_t ns) {
    return double(ns) / 1e9;
}

WorldRenderer::WorldRenderer() {
    auto& ctx = Context::instance();

    onResize(ctx.width(), ctx.height());

    m_linearBufferAllocator.create(sizeof(VkDrawIndexedIndirectCommand) * MAX_COMMANDS, VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT);

    // m_drawCommandBuffer.create(sizeof(VkDrawIndexedIndirectCommand) * MAX_COMMANDS, VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT);
    m_ssboChunkPositions.create(sizeof(float)*4 * MAX_COMMANDS, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT);
    m_ssboChunkElementBuffer.create(sizeof(uint32_t) * CHUNK_BLOCK_COUNT * 6 * 6, VK_BUFFER_USAGE_INDEX_BUFFER_BIT);

    uint32_t* dst = static_cast<uint32_t*>(m_ssboChunkElementBuffer.getMappedPtr());

    for (int i = 0 ; i < CHUNK_BLOCK_COUNT * 6 * 6 ; i += 6) {
        dst[i + 0] = i + 0;
        dst[i + 1] = i + 2;
        dst[i + 2] = i + 1;

        dst[i + 3] = i + 0;
        dst[i + 4] = i + 3;
        dst[i + 5] = i + 2;
    }
    // Needed if memory is not coherent
    // vmaFlushAllocation(ctx.getVmaAllocator(), m_ssboChunkElementBuffer.allocation, 0, sizeof(uint32_t) * CHUNK_BLOCK_COUNT * 6 * 6);

    BlockTextureManager::loadAllTextures();

    const auto& textureManager = TextureManager::instance();

    m_descLayoutCube
        .add({ .binding = 0, .count = 1, .type = VK_DESCRIPTOR_TYPE_SAMPLER })
        .add({ .binding = 1, .count = 1, .type = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .flags = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT})
        .add({ .binding = 2, .count = static_cast<uint32_t>(textureManager.m_textures.size()), .type = VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE, .flags = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_VARIABLE_DESCRIPTOR_COUNT_BIT})
        .build();

    m_sampler.create(VK_FILTER_NEAREST, VK_FILTER_NEAREST, VK_SAMPLER_MIPMAP_MODE_LINEAR);
    m_descriptorSetCube.create(m_descLayoutCube);
    m_descriptorSetCube.writeSampler(0, 0, m_sampler.handle);
    m_descriptorSetCube.writeCombined(1, 0, m_shadowmap.m_depthTextureArray.imageView, m_shadowmap.m_depthTextureArray.sampler);
    for (const ManagedTexture& m : textureManager.m_textures) {
        m_descriptorSetCube.writeTexture(2, m.index, m.texture.imageView);
    }

    m_pipelineCube = GraphicsPipelineBuilder{}
        .setShaders("cube", RESSOURCE_PATH "shaders/cube.slang")
        .addColorAttachmentFormat(m_textureColor.imageCI.format)
        .addColorAttachmentFormat(m_textureNormals.imageCI.format)
        .addColorAttachmentFormat(m_textureWorldPosition.imageCI.format)
        .setDepthAttachmentFormat(ctx.getDepthImageFormat())
        .setTopology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST)
        .addDescriptorLayout(m_descriptorSetCube.getLayout())
        .setCullMode(VK_CULL_MODE_BACK_BIT)
        .build();

    Geometry::cube(m_cubemapBufferVertex, glm::vec3(100.0f), glm::vec3(0.0f));

    m_pipelineSkybox = GraphicsPipelineBuilder{}
        .setShaders("skybox", RESSOURCE_PATH "shaders/skybox.slang")
        .addColorAttachmentFormat(m_textureColor.imageCI.format)
        .addColorAttachmentFormat(m_textureWorldPosition.imageCI.format)
        .setDepthAttachmentFormat(ctx.getDepthImageFormat())
        .addVertexBinding(0, sizeof(float) * 3)
        .addVertexAttribute(0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0)
        .setTopology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST)
        .setPolygonMode(VK_POLYGON_MODE_FILL)
        .setCullMode(VK_CULL_MODE_NONE)
        .setDepthTest(VK_FALSE)
        .setDepthWrite(VK_FALSE)
        .build();

    m_pipelineShadowmap = GraphicsPipelineBuilder{}
        .setShaders("shadowmapping", RESSOURCE_PATH "shaders/cube_depth_only.slang")
        .setDepthAttachmentFormat(m_shadowmap.m_depthTextureArray.imageCI.format)
        .addVertexBinding(0, sizeof(float) * 3)
        .addVertexAttribute(0, 0, VK_FORMAT_R32G32B32_SFLOAT, 0)
        .addDescriptorLayout(m_descriptorSetCube.getLayout())
        .setTopology(VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST)
        .setPolygonMode(VK_POLYGON_MODE_FILL)
        .setCullMode(VK_CULL_MODE_NONE)
        .build();

    {
        auto& shaderData = GlobalState::Get().shaderData;

        shaderData.fogDensity = 0.0005f;
        shaderData.ambient_occlusion_strength = 0.67f;
        shaderData.exposure = 1.0;
        shaderData.volumetricDensity = 0.004f;
        shaderData.volumetricHGphaseFront = 0.65f;
        shaderData.volumetricHGphaseBack = -0.35f;
        shaderData.ambient_occlusion_enabled = 1;
        shaderData.tonemapping_enabled = 1;
        shaderData.cascadeCount = 4;
        shaderData.shadows_enabled = 1;
    }

    // Note: For imgui with opengl
    // glGenTextures(m_uniformParameters.cascadeCount, m_textureView);
    // for (int i = 0 ; i < m_uniformParameters.cascadeCount ; ++i) {
    //     glTextureView(
    //         m_textureView[i], GL_TEXTURE_2D,
    //         m_shadowmap.m_depthTextureArray, GL_DEPTH_COMPONENT32F,
    //         0, 1, i, 1
    //     );
    //     constexpr GLint rgba[4] = { GL_RED, GL_RED, GL_RED, GL_ONE };
    //     glTextureParameteriv(m_textureView[i], GL_TEXTURE_SWIZZLE_RGBA, (GLint*)&rgba); // to make the texture grayscale in imgui
    // }
}

WorldRenderer::~WorldRenderer() {
    m_pipelineCube.destroy();
}

void WorldRenderer::setDefaultRenderState() {
    // glEnable(GL_MULTISAMPLE); // enabled by default

    // glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);

    // glEnable(GL_DEPTH_TEST);
    // // glDepthFunc(GL_LESS);

    // glEnable(GL_CULL_FACE);
    // glCullFace(GL_BACK);
    // glFrontFace(GL_CCW);

    // // glEnable(GL_FRAMEBUFFER_SRGB);

    // /* reversed-Z */
    // glClearDepth(0.0f);
    // glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
    // glDepthFunc(GL_GEQUAL);
}

void WorldRenderer::render(const Camera &camera) {
    const auto& ctx = Context::instance();
    const auto& cb = ctx.getCommandBuffer();
    auto& globalState = GlobalState::Get();

    const glm::mat4 camera_projection = camera.getProjection();
    const glm::mat4 camera_view = camera.getView();
    const glm::mat4 view_projection = camera_projection * camera_view;

    if (!m_isShadowCameraFreezed) {
        m_shadowCamera = dynamic_cast<const FPSCamera &>(camera);
    }

    std::vector<VkDrawIndexedIndirectCommand> commands_opaque;
    std::vector<VkDrawIndexedIndirectCommand> commands_translucent;

    m_linearBufferAllocator.reset();

    auto& shaderData = globalState.shaderData;

    {
        auto projection = camera.getProjection();
        auto view = camera.getView();

        shaderData.projection = projection;
        shaderData.view = view;
        shaderData.projection_view = projection * view;
        shaderData.projection_view_noviewtranslate = projection * glm::mat4(glm::mat3(view));

        shaderData.resolution = glm::vec2(ctx.width(), ctx.height());
        shaderData.aspectRatio = (float)ctx.width() / ctx.height();

        shaderData.viewPosition = glm::vec4(camera.getPosition(), 0);
        shaderData.viewDirection = glm::vec4(camera.forward(), 0);
        shaderData.FOV = glm::radians(camera.fov);

        shaderData.resolution = glm::vec2(ctx.m_framebufferWidth, ctx.m_framebufferHeight);
        shaderData.aspectRatio = (float)ctx.m_framebufferWidth / (float)ctx.m_framebufferHeight;
        shaderData.chunkSize = CHUNK_SIZE;

        const auto sunDirection = getSunDirection();
        const auto sunQuat = getSunQuaternionRotation();
        const float sun_dot_angle = glm::dot(sunDirection, {0.0f, 1.0f, 0.0f});

        shaderData.sunDotAngle = sun_dot_angle;
        shaderData.sunDirection = glm::vec4(sunDirection, 0);
        shaderData.sunQuaternionRotation = glm::vec4(sunQuat.x, sunQuat.y, sunQuat.z, sunQuat.w);
        // shaderData.lightSpaceMatrix = m_shadowmap.m_lightSpaceMatrix;
        shaderData.shadow_bias = m_shadowmap.m_shadowBias;
        shaderData.cascadePlaneDistances = *(glm::vec4*)m_shadowmap.shadowCascadeLevels.data();

        shaderData.blocks_faces = m_bufferAllocatorVertices.m_buffer.deviceAddress;
        shaderData.chunk_positions = m_ssboChunkPositions.deviceAddress;

        m_shadowmap.setSunDir(getSunDirection());
        const auto lightSpaceMatrices = m_shadowmap.getLightSpaceMatrices(m_shadowCamera);
        std::memcpy(shaderData.lightSpaceMatrices, lightSpaceMatrices.data(), sizeof(shaderData.lightSpaceMatrices));

        // Upload to GPU //
        globalState.uniformBuffer.upload(&globalState.shaderData, sizeof(uniformsParameters));
    }

    auto passCube = RenderPass()
        .defaultViewportScissor()
        .color(
            m_textureColor,
            { .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD, })
        .color(
            m_textureNormals,
            { .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR })
        .color(
            m_textureWorldPosition,
            { .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD })
        .depth(
            ctx.getDepthTexture(),
            { .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR });

    auto passCubemap = RenderPass()
        .defaultViewportScissor()
        .color(
            m_textureColor,
            { .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR })
        .color(
            m_textureWorldPosition,
            { .loadOp = VK_ATTACHMENT_LOAD_OP_LOAD })
        .depth(
            ctx.getDepthTexture(),
            { .loadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE,
            .storeOp = VK_ATTACHMENT_STORE_OP_NONE
            });

    if (shaderData.shadows_enabled)
    { // SHADOWMAP //
        // glClearDepth(1.0f);
        // glClipControl(GL_LOWER_LEFT, GL_NEGATIVE_ONE_TO_ONE );
        // glDepthFunc(GL_LESS);

        for (int i = 0 ; i < 4 ; ++i) {
            // m_shadowmap.begin(lightSpaceMatrices[i], m_shadowCamera.getView(), _shaders.at("cube_depth_only"), i);

            // if (m_debugDrawShadowmapFrustums) {
            //     constexpr glm::vec3 debug_colors[4] = {{1,0,0}, {0,1,0}, {0,0,1}, {1,0,1}};
            //     DebugDraw::instance().drawFrustum(lightSpaceMatrices[i], debug_colors[i]);
            // }

            {
                // ScopedTask(std::string("shadowmap: generateDrawCommands ") + std::to_string(i));
                generateDrawCommands(commands_opaque, commands_translucent, shaderData.lightSpaceMatrices[i], false);
            }

            // glDisable(GL_CULL_FACE);
            {
                auto barrier = defaultDepthBarrier;
                barrier.subresourceRange = { VK_IMAGE_ASPECT_DEPTH_BIT, 0, 1, (uint32_t)i, 1 };

                auto passCubeShadowmap = RenderPass()
                    .setExtents(m_shadowmap.getShadowmapSize(), m_shadowmap.getShadowmapSize())
                    .defaultViewportScissor()
                    .depth(
                        m_shadowmap.m_depthTextureArray.image,
                        m_shadowmap.m_layerViews[i],
                        { .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR }, barrier
                    );

                // ScopedTaskGPU(std::string("shadowmap: render ") + std::to_string(i));
                renderTerrain(passCubeShadowmap, m_pipelineShadowmap, commands_opaque, commands_translucent, false, i);
            }
            // glEnable(GL_CULL_FACE);

            commands_opaque.clear();
            commands_translucent.clear();

            m_shadowmap.end();
        }
    }

    // m_framebuffer.bind();
    // uint32_t attachments[3] = { GL_COLOR_ATTACHMENT0, GL_COLOR_ATTACHMENT1, GL_COLOR_ATTACHMENT2 };
    // m_framebuffer.drawBuffers(3, attachments); // tell OpenGL which color attachments we'll use (of this framebuffer) for rendering

    // glClearDepth(0.0f);
    // glClipControl(GL_LOWER_LEFT, GL_ZERO_TO_ONE);
    // glDepthFunc(GL_GEQUAL);

    // glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    // glPolygonMode(GL_FRONT_AND_BACK, m_wireframeEnabled ? GL_LINE : GL_FILL);

    // // ZPrePass
    // // TODO: should use a framebuffer with glDrawBuffer(GL_NONE) to completely disable fragment stage
    // // cube_shader_depth_only.use();
    // // cube_shader_depth_only.setMat4("u_lightSpaceMatrix", view_projection);
    // renderTerrain();

    // glBindTextureUnit(0, m_shadowmap.m_depthTextureArray);

    { // skybox (render before terrain for transparent geometry)

        // ScopedTaskGPU("skybox: render");

        passCubemap.execute([&]() {
            VkDeviceSize _vOffset{ 0 };

            {
                // Cubemap
                vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, m_pipelineSkybox.pipeline);

                vkCmdBindVertexBuffers(cb, 0, 1, &m_cubemapBufferVertex.buffer, &_vOffset);
                globalState.uniformBuffer.pushConstant(m_pipelineSkybox.layout, VkShaderStageFlagBits(VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT));

                const VkDeviceSize vertexCount{6*6};
                vkCmdDraw(cb, vertexCount, 1, 0, 0);
            }
        });
    }

    // {
    //     ScopedTask("terrain: generateDrawCommands");
        generateDrawCommands(commands_opaque, commands_translucent, view_projection, true);
    // }

    // {
    //     _shaders.at("cube").use();
    //     // glDepthFunc(GL_EQUAL); // used for depth prepass
    //     ScopedTaskGPU("terrain: render");
        renderTerrain(passCube, m_pipelineCube, commands_opaque, commands_translucent);
    //     // glDepthFunc(GL_LESS); // used for depth prepass
    // }

    // {
    //     ScopedTaskGPU("entities");
    //     renderEntities(camera, _shaders.at("mesh"));
    // }

    // DebugDraw::instance().drawAndFlush(Context::instance().getCommandBuffer(), view_projection);

    // // Raymarch volumetric lighting at low res
    // {
    //     ScopedTaskGPU("Volumetrics");

    //     m_framebufferVolumetrics.bind();
    //     glDisable(GL_DEPTH_TEST); // disable depth test so screen-space quad isn't discarded due to depth test.
    //     glClear(GL_COLOR_BUFFER_BIT);
    //     glViewport(0, 0, m_textureVolumetrics._width, m_textureVolumetrics._height);

    //     glBindTextureUnit(1, m_textureWorldPosition._texture);
    //     glBindTextureUnit(3, m_shadowmap.m_depthTextureArray);

    //     const auto& shader_volumetrics = _shaders.at("volumetrics");
    //     shader_volumetrics.use();
    //     shader_volumetrics.setInt("worldPosTexture", 1);
    //     shader_volumetrics.setInt("u_shadowmap", 3);

    //     m_quadFS.draw();
    // }

    // glViewport(0, 0, m_framebufferWidth, m_framebufferHeight);

    // // - Extract bright areas
    // // - Combine bright areas with volumetrics
    // // - Apply bloom

    // // Combine Volumetrics with scene
    // {
    //     ScopedTaskGPU("Combine Volumetrics");

    //     m_framebuffer.bind();
    //     m_framebuffer.drawBuffers(1, attachments);

    //     const auto& shader_combine = _shaders.at("bloom_combine");
    //     shader_combine.use();
    //     shader_combine.setInt("u_scene", 0);
    //     shader_combine.setInt("u_bloomBlur", 1);

    //     glBindTextureUnit(0, m_textureColor._texture);
    //     glBindTextureUnit(1, m_textureVolumetrics._texture);

    //     m_quadFS.draw();
    // }

    // // Post Processing
    // {
    //     glPolygonMode(GL_FRONT_AND_BACK, GL_FILL); // disable wires mode
    //     glBindFramebuffer(GL_FRAMEBUFFER, 0);
    //     glDisable(GL_DEPTH_TEST); // disable depth test so screen-space quad isn't discarded due to depth test.

    //     const auto& shader_post_processing = _shaders.at("postprocessing");
    //     shader_post_processing.use();
    //     shader_post_processing.setInt("colorTexture", 0);
    //     // shader_post_processing.setInt("depthTexture", 2);

    //     glBindTextureUnit(0, m_textureColor._texture);
    //     // glBindTextureUnit(2, _depth_texture._texture);

    //     {
    //         ScopedTaskGPU("postProcessing");
    //         m_quadFS.draw();
    //     }
    // }
}

void WorldRenderer::onDeletedChunk(const glm::ivec3 &chunk_pos) {
    const auto& it = m_meshes.find(chunk_pos);
    if (it == m_meshes.end()) return;

    m_bufferAllocatorVertices.deallocate(it->second.slot_vertices);
    m_bufferAllocatorVertices.deallocate(it->second.slot_vertices_translucent);
    m_meshes.erase(it);
}

void WorldRenderer::onAddedChunk(const glm::ivec3 &chunk_pos) {
    for (int32_t z = -1 ; z <= 1; ++z) {
    for (int32_t y = -1 ; y <= 1; ++y) {
    for (int32_t x = -1 ; x <= 1; ++x) {
        const glm::ivec3 offset = {x, y, z};
        m_chunksToRemesh.insert(chunk_pos + offset);
    }}}
}

void WorldRenderer::onResize(int32_t width, int32_t height) {
    const auto& ctx = Context::instance();

    width = glm::max(8, width);
    height = glm::max(8, height);

    vkDeviceWaitIdle(ctx.getDevice());

    m_textureColor.destroy();
    m_textureColor.create(VK_FORMAT_R8G8B8A8_UNORM, width, height, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);
    // VK_FORMAT_R8G8B8A8_SRGB

    m_textureWorldPosition.destroy();
    m_textureWorldPosition.create(VK_FORMAT_R32G32B32A32_SFLOAT, width, height, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

    m_textureNormals.destroy();
    m_textureNormals.create(VK_FORMAT_R32G32B32A32_SFLOAT, width, height, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

    m_textureVolumetrics.destroy();
    m_textureVolumetrics.create(VK_FORMAT_R16G16B16A16_SFLOAT, width/4, height/4, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, VK_IMAGE_ASPECT_COLOR_BIT);

    ImGui_ImplVulkan_RemoveTexture(m_textureColorDS);
    m_textureColorDS = ImGui_ImplVulkan_AddTexture(m_textureColor.imageView, VK_IMAGE_LAYOUT_GENERAL);
    ImGui_ImplVulkan_RemoveTexture(m_textureNormalsDS);
    m_textureNormalsDS = ImGui_ImplVulkan_AddTexture(m_textureNormals.imageView, VK_IMAGE_LAYOUT_GENERAL);
    ImGui_ImplVulkan_RemoveTexture(m_textureWorldPositionDS);
    m_textureWorldPositionDS = ImGui_ImplVulkan_AddTexture(m_textureWorldPosition.imageView, VK_IMAGE_LAYOUT_GENERAL);
    ImGui_ImplVulkan_RemoveTexture(m_textureVolumetricsDS);
    m_textureVolumetricsDS = ImGui_ImplVulkan_AddTexture(m_textureVolumetrics.imageView, VK_IMAGE_LAYOUT_GENERAL);

    ImGui_ImplVulkan_RemoveTexture(m_textureColorDS);
    m_textureColorDS = ImGui_ImplVulkan_AddTexture(m_textureColor.imageView, VK_IMAGE_LAYOUT_GENERAL);

    // ImGui_ImplVulkan_RemoveTexture(m_textureShadowmapDS[0]);
    // m_textureShadowmapDS[0] = ImGui_ImplVulkan_AddTexture(m_shadowmap.m_layerViews[0], VK_IMAGE_LAYOUT_GENERAL);
    // ImGui_ImplVulkan_RemoveTexture(m_textureShadowmapDS[1]);
    // m_textureShadowmapDS[1] = ImGui_ImplVulkan_AddTexture(m_shadowmap.m_layerViews[1], VK_IMAGE_LAYOUT_GENERAL);

    // ImGui_ImplVulkan_RemoveTexture(m_textureShadowmapDS[2]);
    // m_textureShadowmapDS[2] = ImGui_ImplVulkan_AddTexture(m_shadowmap.m_layerViews[2], VK_IMAGE_LAYOUT_GENERAL);

    // ImGui_ImplVulkan_RemoveTexture(m_textureShadowmapDS[3]);
    // m_textureShadowmapDS[3] = ImGui_ImplVulkan_AddTexture(m_shadowmap.m_layerViews[3], VK_IMAGE_LAYOUT_GENERAL);


    // for (uint32_t i = 0 ; i < m_shadowmap.m_layerViews.size() - 1 ; ++i ) {
    //     auto& ds = m_textureShadowmapDS[i];
    //     ImGui_ImplVulkan_RemoveTexture(ds);
    //     ds = ImGui_ImplVulkan_AddTexture(m_shadowmap.m_layerViews[i], VK_IMAGE_LAYOUT_GENERAL);
    // }

    // m_textureDepth = Texture(width, height, GL_DEPTH_COMPONENT32F, GL_LINEAR, GL_LINEAR, GL_CLAMP_TO_BORDER); // floating point buffer needed for reversed depth
    // m_framebuffer.attachTexture(m_textureDepth._texture, GL_DEPTH_ATTACHMENT);
}

void WorldRenderer::update() {
    processChunksToMesh();
    allocateVAOforWaitingChunks();
}

void WorldRenderer::processChunksToMesh()
{
    for (const auto& pos : m_chunksToRemesh) {
        m_threadPool.enqueue([this, pos] {
            Chunk* chunk = World::instance().getChunk(pos);
            if (chunk != nullptr) {
                ChunkRawMesh raw_mesh = computeVertexBuffer(pos);

                std::lock_guard<std::mutex> lock(m_chunksWaitingBufferslot_mutex);
                m_chunksWaitingBufferslot.push_back(std::tuple(pos, raw_mesh));
            }
        });
    }
    m_chunksToRemesh.clear();
}

void WorldRenderer::allocateVAOforWaitingChunks() {
    const std::lock_guard<std::mutex> lock(m_chunksWaitingBufferslot_mutex);

    for (const auto& [chunk_pos, chunk_raw_mesh]: m_chunksWaitingBufferslot) {
        const Chunk* c = World::instance().getChunkUnsafe(chunk_pos);
        if (c == nullptr) continue;

        // find old chunk and delete its vertices
        const auto& it = m_meshes.find(chunk_pos);
        if (it != m_meshes.end()) {
            m_bufferAllocatorVertices.deallocate(it->second.slot_vertices);
            m_bufferAllocatorVertices.deallocate(it->second.slot_vertices_translucent);
        }

        ChunkMesh new_mesh;
        new_mesh.updateVAO(m_bufferAllocatorVertices, chunk_raw_mesh);
        m_meshes[chunk_pos] = new_mesh;
    }

    m_chunksWaitingBufferslot.clear();
}

void WorldRenderer::generateDrawCommands(
    std::vector<VkDrawIndexedIndirectCommand>& commands_opaque,
    std::vector<VkDrawIndexedIndirectCommand>& commands_translucent,
    const glm::mat4 &view_projection,
    bool use_frustum_culling
) {
    Frustum camera_frustum = createFrustumFromViewProjection(view_projection);

    m_chunksDrawn = 0;

    for (const auto& [chunk_pos, mesh] : m_meshes)
    {
        if (mesh.slot_vertices.start == -1 && mesh.slot_vertices_translucent.start == -1) continue;

        if (use_frustum_culling) {
            AABB chunk_aabb = {(chunk_pos * CHUNK_SIZE), (chunk_pos * CHUNK_SIZE) + CHUNK_SIZE};
            if (!isAABBOnFrustum(chunk_aabb, camera_frustum)) continue;
        }

        if (mesh.slot_vertices.start != -1) {
            commands_opaque.push_back({
                .indexCount    = (uint32_t)(mesh.slot_vertices.size / VERTEX_SIZE - ChunkMesh::BASE_SIZE) * 6, // one face if 2 triangles, 6 vertices, -2 for header chunkpos
                .instanceCount = 1u,
                .firstIndex    = 0u,
                .vertexOffset  = 0, // don't need it first vertex so set it at 0 to avoid crash/bug
                .firstInstance = (uint32_t)(mesh.slot_vertices.start / VERTEX_SIZE), // pass first vertex information by using this field that get sent to gl_BaseInstance
            });
        }

        // if (mesh.slot_vertices_translucent.start != -1) {
        //     commands_translucent.push_back({
        //         (uint32_t)(mesh.slot_vertices_translucent.size / VERTEX_SIZE - ChunkMesh::BASE_SIZE) * 6, // one face if 2 triangles, 6 vertices
        //         1u,
        //         0u,
        //         0, // don't need it first vertex so set it at 0 to avoid crash/bug
        //         (uint32_t)(mesh.slot_vertices_translucent.start / VERTEX_SIZE), // pass first vertex information by using this field that get sent to gl_BaseInstance
        //     });
        // }

        ++m_chunksDrawn;
    }
}

void WorldRenderer::renderTerrain(
    RenderPass& renderpass,
    Pipeline& pipeline,
    const std::vector<VkDrawIndexedIndirectCommand>& commands_opaque,
    const std::vector<VkDrawIndexedIndirectCommand>& commands_translucent,
    bool drawTranslucent,
    int32_t cascade
) {
    auto& ctx = Context::instance();
    auto& globalState = GlobalState::Get();
    auto cb = ctx.getCommandBuffer();

    // Wait for gpu to finish with previous frame becore overwriting data
    // TODO: replace this with something more efficient
    vkDeviceWaitIdle(ctx.getDevice());

    auto slot = m_linearBufferAllocator.allocate(commands_opaque.data(), sizeof(commands_opaque[0]) * commands_opaque.size());

    // m_drawCommandBuffer.upload(commands_opaque.data(), sizeof(commands_opaque[0]) * commands_opaque.size());
    // auto cmds = m_transient.allocate<VkDrawIndexedIndirectCommand>(commands_opaque);
    // cmds.buffer, cmds.offset,

    renderpass.execute([&]() {
        VkDeviceSize _vOffset{ 0 };
        {
            vkCmdBindPipeline(cb, VK_PIPELINE_BIND_POINT_GRAPHICS, pipeline.pipeline);
            m_descriptorSetCube.bind(cb, pipeline.layout);

            vkCmdBindIndexBuffer(cb, m_ssboChunkElementBuffer.buffer, 0, VK_INDEX_TYPE_UINT32);

            auto address = globalState.uniformBuffer.getAddress();

            PushConstants(cb)
                .add(&address, sizeof(VkDeviceAddress))
                .add(&cascade, sizeof(uint32_t))
                .push(pipeline.layout);

            // vkCmdDrawIndexedIndirect(cb, m_drawCommandBuffer.buffer, 0, commands_opaque.size(), sizeof(VkDrawIndexedIndirectCommand));
            vkCmdDrawIndexedIndirect(cb, slot.buffer, slot.offset, commands_opaque.size(), sizeof(VkDrawIndexedIndirectCommand));
        }
    });

    // // translucent //
    // if (!drawTranslucent) return;
    // glNamedBufferSubData(m_ssboChunkPositions, 0, sizeof(GLfloat) * 4 * chunk_positions_translucent.size(), (const void *)chunk_positions_translucent.data());
    // glNamedBufferSubData(m_drawCommandBuffer, 0, sizeof(commands_translucent[0]) * commands_translucent.size(), (const void *)commands_translucent.data());

    // glEnable(GL_BLEND);
    // // glDisable(GL_DEPTH_TEST);
    // // glDepthMask(GL_FALSE);
    // glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    // glMultiDrawElementsIndirect(GL_TRIANGLES, GL_UNSIGNED_INT, (const void *)0, commands_translucent.size(), 0);
    // glDisable(GL_BLEND);
    // // glEnable(GL_DEPTH_TEST);
    // // glDepthMask(GL_TRUE);
}

void WorldRenderer::renderEntities(const Camera &camera, const ShaderProgram& program) const
{
    // program.use();

    // for (const auto& entity : World::instance().m_entities) {
    //     program.setMat4("u_modelMatrix", entity.smoothTransform.getMatrix());
    //     entity.draw();
    // }
}

glm::vec3 WorldRenderer::getSunDirection() const
{
    return glm::normalize(
        glm::vec3(
            glm::yawPitchRoll(m_sunYaw, m_sunPitch, m_sunRotation) * glm::vec4{1.0f, 0.0f, 0.0f, 1.0f}
        )
    );
}

glm::quat WorldRenderer::getSunQuaternionRotation() const
{
    return glm::quat_cast(glm::yawPitchRoll(m_sunYaw, m_sunPitch, m_sunRotation));
}

// void WorldRenderer::imguiRender()
// {
//     // static bool _gbuffer_window = false;
//     // ImGui::Checkbox("G-Buffer window", &_gbuffer_window);
//     // if (_gbuffer_window) {
//     //     ImGui::Begin("G-buffer");
//     //         ImGui::BeginGroup();
//     //             ImGui::Text("Volumetrics");
//     //             ImGui::Image((ImTextureID)(intptr_t) world_renderer.m_textureVolumetrics._texture, ImVec2(world_renderer.m_textureVolumetrics._width/1, world_renderer.m_textureVolumetrics._height/1), ImVec2(0, 1), ImVec2(1, 0));
//     //         ImGui::EndGroup();
//     //         ImGui::SameLine();
//     //         ImGui::BeginGroup();
//     //             ImGui::Text("World Position");
//     //             ImGui::Image((ImTextureID)(intptr_t) world_renderer._texture_world_position._texture, ImVec2(world_renderer._texture_world_position._width/4, world_renderer._texture_world_position._height/4), ImVec2(0, 1), ImVec2(1, 0));
//     //         ImGui::EndGroup();
//     //         ImGui::BeginGroup();
//     //             ImGui::Text("Normals");
//     //             ImGui::Image((ImTextureID)(intptr_t) world_renderer._texture_normals._texture, ImVec2(world_renderer._texture_normals._width/4, world_renderer._texture_normals._height/4), ImVec2(0, 1), ImVec2(1, 0));
//     //         ImGui::EndGroup();
//     //     ImGui::End();
//     // }
// }
