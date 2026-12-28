#pragma once

#include <Texture.hpp>
#include <vulkan/vulkan_core.h>
#include <string>
#include <tuple>
#include <vector>
#include <unordered_map>

struct ManagedTexture {
    uint32_t index;
    std::string path;
    Texture texture;
};

class TextureManager
{
private:
    TextureManager() = default;

public:
    TextureManager(const TextureManager&) = delete;
    TextureManager& operator=(const TextureManager&) = delete;
    TextureManager(TextureManager&&) = delete;
    TextureManager& operator=(TextureManager&&) = delete;

    static TextureManager& instance() {
        static TextureManager instance;
        return instance;
    }

    ManagedTexture loadTexture(const char* path, VkFilter minFilter, VkFilter magFilter);

// private:
    // std::unordered_map<std::string, Texture> m_textures;
    std::vector<ManagedTexture> m_textures;
};
