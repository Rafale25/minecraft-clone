#include "TextureManager.hpp"

ManagedTexture TextureManager::loadTexture(const char* path, VkFilter minFilter, VkFilter magFilter) {
    const std::string path_string = std::string(path);

    auto it = std::find_if(m_textures.begin(), m_textures.end(), [&](ManagedTexture tex){
        return tex.path == std::string(path);
    });

    if (it != m_textures.end()) {
        return *it;
    }

    Texture texture;
    texture.createFromFile(path);
    // texture.createSampler(minFilter, magFilter, VK_SAMPLER_MIPMAP_MODE_LINEAR);

    ManagedTexture mTexture;
    mTexture.index = m_textures.size();
    mTexture.path = path;
    mTexture.texture = texture;

    m_textures.push_back(mTexture);

    return mTexture;
}
