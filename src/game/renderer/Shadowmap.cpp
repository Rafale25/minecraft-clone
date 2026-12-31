#include "Shadowmap.hpp"
#include "BoundingSphere.hpp"
#include "Context.hpp"
#include "Frustum.hpp"
#include "Camera.hpp"
// #include "Logger.hpp"
#include <glm/gtc/matrix_transform.hpp>

Shadowmap::Shadowmap(int32_t shadowmap_size):
    _shadowmap_size(shadowmap_size)
{
    const uint32_t layerCount = shadowCascadeLevels.size() + 1;
    m_layerViews.resize(layerCount);

    m_depthTextureArray.create(
        VK_FORMAT_D32_SFLOAT,
        shadowmap_size, shadowmap_size,
        VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, // VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT
        VK_IMAGE_ASPECT_DEPTH_BIT,
        layerCount, // 4,
        VK_IMAGE_VIEW_TYPE_2D_ARRAY);

    m_depthTextureArray.createSampler();

    for (uint32_t i = 0; i < layerCount; ++i) {
        VkImageViewCreateInfo ci{
            .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
            .image = m_depthTextureArray.image,
            .viewType = VK_IMAGE_VIEW_TYPE_2D,          // single layer, not 2D_ARRAY
            .format = VK_FORMAT_D32_SFLOAT,
            .subresourceRange{
                .aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT,
                .baseMipLevel = 0, .levelCount = 1,
                .baseArrayLayer = i, .layerCount = 1 }
        };
        vkCreateImageView(Context::instance().getDevice(), &ci, nullptr, &m_layerViews[i]);
    }
    // glCreateTextures(GL_TEXTURE_2D_ARRAY, 1, &m_depthTextureArray);

    // glTextureParameteri(m_depthTextureArray, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    // glTextureParameteri(m_depthTextureArray, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    // glTextureParameteri(m_depthTextureArray, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
    // glTextureParameteri(m_depthTextureArray, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);

    // glTextureStorage3D(m_depthTextureArray, 1, GL_DEPTH_COMPONENT32F, shadowmap_size, shadowmap_size, shadowCascadeLevels.size() + 1);

    // constexpr float bordercolor[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    // glTextureParameterfv(m_depthTextureArray, GL_TEXTURE_BORDER_COLOR, borderColor);
}

Shadowmap::~Shadowmap() {
    const uint32_t layerCount = shadowCascadeLevels.size() + 1;
    for (uint32_t i = 0; i < layerCount; ++i) {
        vkDestroyImageView(Context::instance().getDevice(), m_layerViews[i], nullptr);
    };
}

glm::mat4 Shadowmap::begin(const glm::mat4& projection, const glm::mat4& view, int32_t layer)
{
    // auto corners = extractFrustumCornersWorldSpace(projection * view);
    // glm::mat4 lightViewMatrix = getLightViewMatrix(corners, _sunDir);
    // FrustumBounds bounds = computeFrustumBounds(lightViewMatrix, corners);
    // glm::mat4 lightProjectionMatrix = getLightProjectionMatrix(bounds);
    // _lightSpaceMatrix = lightProjectionMatrix * lightViewMatrix;
    // _lightSpaceMatrix = getLightSpaceMatrix(projection );

    // glNamedFramebufferTextureLayer(_depthFBO.m_framebuffer, GL_DEPTH_ATTACHMENT, m_depthTextureArray, 0, layer);

    // program.use();

    // glGetIntegerv(GL_VIEWPORT, _cached_viewport);

    // glViewport(0, 0, _shadowmap_size, _shadowmap_size);
    // _depthFBO.bind();
    // glClear(GL_DEPTH_BUFFER_BIT);

    return m_lightSpaceMatrix;
}

void Shadowmap::end() {
    // glBindFramebuffer(GL_FRAMEBUFFER, 0);
    // glViewport(_cached_viewport[0], _cached_viewport[1], _cached_viewport[2], _cached_viewport[3]);
}

void Shadowmap::setSunDir(const glm::vec3& sunDir) {
    _sunDir = sunDir;
}

static glm::mat4 getlightProjectionMatrix(const glm::mat4& cameraViewProjection)
{
    BoundingSphere sphere = BoundingSphere::createFromFrustum(cameraViewProjection);
    sphere.radius = glm::ceil(sphere.radius); // fix micro shimmering cause by radius changing by very tiny amount

    const float extraBackup = 20.0f;
    const float nearClip = -100.0f; // need to be back enough to take mountains
    // float backupDist = extraBackup + nearClip + sphere.radius;

    float bounds = sphere.radius * 2.0f;
    float farClip = extraBackup + sphere.radius;

    return glm::orthoZO(-bounds*0.5f, bounds*0.5f, -bounds*0.5f, bounds*0.5f, nearClip, farClip);
}

static glm::mat4 getLightViewMatrix(const std::vector<glm::vec3>& cameraFrustumCorners, const glm::vec3& lightDir)
{
    glm::vec3 center = glm::vec3(0, 0, 0);
    for (const auto& v : cameraFrustumCorners) {
        center += v;
    }
    center /= cameraFrustumCorners.size();

    return glm::lookAt(
        center + lightDir,
        center,
        glm::dot(lightDir, glm::vec3(0.0f, 1.0f, 0.0f)) < 0.999f ?
            glm::vec3(0.0f, 1.0f, 0.0f)
            : glm::vec3{0.0f, 0.0f, 1.0f}
    );
}

glm::mat4 Shadowmap::getLightSpaceMatrix(const glm::mat4& cameraViewProjection)
{
    glm::mat4 lightProjectionMatrix = getlightProjectionMatrix(cameraViewProjection);
    auto corners = extractFrustumCornersWorldSpace(cameraViewProjection);

    glm::mat4 lightViewMatrix = getLightViewMatrix(corners, _sunDir);

    // shimmering fix // https://stackoverflow.com/questions/33499053/cascaded-shadow-map-shimmering
    // Create the rounding matrix, by projecting the world-space origin and determining the fractional offset in texel space
    glm::mat4 shadowMatrix = lightProjectionMatrix * lightViewMatrix;
    glm::vec4 shadowOrigin = glm::vec4(0.0f, 0.0f, 0.0f, 1.0f);
    shadowOrigin = shadowMatrix * shadowOrigin;
    shadowOrigin = shadowOrigin * (_shadowmap_size / 2.0f);

    glm::vec4 roundedOrigin = glm::round(shadowOrigin);
    glm::vec4 roundOffset = roundedOrigin - shadowOrigin;
    roundOffset = roundOffset * (2.0f / float(_shadowmap_size));
    roundOffset.z = 0.0f;
    roundOffset.w = 0.0f;

    glm::mat4 shadowProj = lightProjectionMatrix;
    shadowProj[3] += roundOffset;
    // --

    return shadowProj * lightViewMatrix;
}

std::vector<glm::mat4> Shadowmap::getLightSpaceMatrices(const Camera& camera)
{
    const auto viewMatrix = camera.getView();

    std::vector<glm::mat4> ret;
    for (size_t i = 0; i < shadowCascadeLevels.size() + 1; ++i)
    {
        if (i == 0)
        {
            const glm::mat4 m = glm::perspective(glm::radians(camera.fov), camera.aspectRatio, camera.nearPlane, shadowCascadeLevels[i]) * viewMatrix;
            ret.push_back(getLightSpaceMatrix(m));
        }
        else if (i < shadowCascadeLevels.size())
        {
            const glm::mat4 m = glm::perspective(glm::radians(camera.fov), camera.aspectRatio, shadowCascadeLevels[i - 1], shadowCascadeLevels[i]) * viewMatrix;
            ret.push_back(getLightSpaceMatrix(m));
        }
        else
        {
            const glm::mat4 m = glm::perspective(glm::radians(camera.fov), camera.aspectRatio, shadowCascadeLevels[i - 1],  camera.farPlane) * viewMatrix;
            ret.push_back(getLightSpaceMatrix(m));
        }
    }
    return ret;
}
