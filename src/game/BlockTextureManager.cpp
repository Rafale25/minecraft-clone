#include "BlockTextureManager.hpp"
#include "Logger.hpp"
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

        // uint32_t id_base_offset = m_textures.size();
        // uint32_t texture_id_lz = id_base_offset + 0;
        // uint32_t texture_id_hz = id_base_offset + 1;
        // uint32_t texture_id_lx = id_base_offset + 2;
        // uint32_t texture_id_hx = id_base_offset + 3;
        // uint32_t texture_id_ly = id_base_offset + 4;
        // uint32_t texture_id_hy = id_base_offset + 5;

        // m_textures.push_back(texture_lz);
        // m_textures

        m_blockTexturesIds.insert( {(BlockType)i, {texture_lz.index, texture_hz.index, texture_lx.index, texture_hx.index, texture_ly.index, texture_hy.index}} );
        // m_blockTexturesIds.insert( {(BlockType)i, {texture_id_lz, texture_id_hz, texture_id_lx, texture_id_hx, texture_id_ly, texture_id_hy}} );
    }
}
