#include "BlockTextureManager.hpp"
#include "TextureManager.hpp"
#include <vulkan/vulkan_core.h>
#include <string>

void BlockTextureManager::_loadAllTextures()
{
    const std::string textures_path = RESSOURCE_PATH "textures/";
    auto& texManager = TextureManager::instance();

    for (int32_t i = 0 ; i <= (int32_t)BlockType::INVALID ; ++i) {
        const auto& [lz, hz, lx, hx, ly, hy] = g_blocksInfo[i].textures;

        std::string filepath_lz = textures_path + textures_name[lz];
        std::string filepath_hz = textures_path + textures_name[hz];
        std::string filepath_lx = textures_path + textures_name[lx];
        std::string filepath_hx = textures_path + textures_name[hx];
        std::string filepath_ly = textures_path + textures_name[ly];
        std::string filepath_hy = textures_path + textures_name[hy];

        ManagedTexture texture_lz = texManager.loadTexture(filepath_lz.c_str(), VK_FILTER_NEAREST, VK_FILTER_NEAREST);
        ManagedTexture texture_hz = texManager.loadTexture(filepath_hz.c_str(), VK_FILTER_NEAREST, VK_FILTER_NEAREST);
        ManagedTexture texture_lx = texManager.loadTexture(filepath_lx.c_str(), VK_FILTER_NEAREST, VK_FILTER_NEAREST);
        ManagedTexture texture_hx = texManager.loadTexture(filepath_hx.c_str(), VK_FILTER_NEAREST, VK_FILTER_NEAREST);
        ManagedTexture texture_ly = texManager.loadTexture(filepath_ly.c_str(), VK_FILTER_NEAREST, VK_FILTER_NEAREST);
        ManagedTexture texture_hy = texManager.loadTexture(filepath_hy.c_str(), VK_FILTER_NEAREST, VK_FILTER_NEAREST);

        m_blockTexturesIds.insert( {(BlockType)i, {texture_lz.index, texture_hz.index, texture_lx.index, texture_hx.index, texture_ly.index, texture_hy.index}} );
    }
}
