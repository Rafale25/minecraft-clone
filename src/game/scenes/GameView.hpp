#pragma once

// #include "Context.hpp"
#include "View.hpp"
#include "CameraFps.hpp"
// #include "WorldRenderer.hpp"
#include "BlockRaycastHit.hpp"
// #include "ScriptsManager.hpp"
#include "ServerPacket.hpp"
#include "TaskQueue.hpp"

#include "Pipeline.hpp"
#include "UniformBuffer.hpp"
#include "DescriptorSet.hpp"

class GameView: public View {
public:
    GameView();
    ~GameView();

    void onUpdate(double time_since_start, float dt);
    void onHideView();

    void deleteFarChunks();
    void processNewChunks();
    void networkUpdate();

    void playerMovements(float dt);
    void sendTextMessage();
    void placeSphere(const glm::ivec3& center, float radius, BlockType blocktype);
    void setPlayerPosition(const glm::vec3& p);

    void drawPlayersNames();
    void guiWorldEdit();
    void gui(float dt);

    void onDraw(double time_since_start, float dt);
    void onKeyPress(int key);
    void onMousePress(int x, int y, int button);
    void onMouseDrag(int x, int y, int dx, int dy);
    void onMouseScroll(int scroll_x, int scroll_y);
    void onMouseMotion(int x, int y, int dx, int dy);
    void onResize(int width, int height);

private:
    // WorldRenderer m_worldRenderer{ctx.width, ctx.height};
    // ScriptsManager m_scriptManager;

    // Rendering
    struct ShaderData {
        glm::mat4 projection{1.0f};
        glm::mat4 view{1.0f};
        glm::vec4 viewPosition{0.0f};
        glm::vec4 viewDirection{0.0f};
        float time{0.0f};
    };

    UniformBuffer m_uniformBuffer{};
    ShaderData m_shaderData{};
    Pipeline m_pipelineSkybox{};
    Buffer m_cubemapBufferVertex{};
    Texture m_cubemap{};
    DescriptorSet m_descriptorSetCubemap{};

    FPSCamera m_camera{};


    // ---



    float m_networkTimer = 1.0f;

    bool m_showDebugGui = false;
    bool m_showProfilerGui = false;
    bool m_cursorEnabled = false;
    bool m_vsyncEnabled = true;
    bool m_deleteFarChunks = true;

    bool m_drawChunksBorders = false;
    bool m_drawPlayerChunk = false;
    bool m_drawPlayerColliders = false;
    bool m_drawHitPoint = false;

    // FPSCamera m_camera = {
    //     glm::vec3(0.0f, 0.0, 0.0f), 0.0f, 0.0f,
    //     60.0f, (float)ctx.width / (float)ctx.height, 0.1f, 5000.0f,
    //     true
    // };

    BlockType m_blockInHand = BlockType::Grass;
    float m_bulkEditRadius = 4.0f;

    BlockRaycastHit m_playerBlockRaycastHit;

    // -- Player physic -- //
        bool m_freeCamEnabled = true;
        const float m_playerHeight = 1.8f;
        const float m_playerRadius = 0.3f;
        const float m_playerGravity = 45.0f;
        glm::vec3 m_playerVelocity = {0.0f, 0.0f, 0.0f};
        float m_lastJumpPress = 0;
    // --

    // -- World editor -- //
    bool m_blockSelectionMode = false;
    glm::ivec3 m_blockA = {0.0f, 0.0f, 0.0f};
    glm::ivec3 m_blockB = {0.0f, 0.0f, 0.0f};
    // --

    char m_inputTextBuffer[4096] = {};
    std::vector<std::string> m_tchat;

    std::mutex m_newChunksMutex;
    std::deque<Packet::Server::ChunkPacket*> m_newChunks;

    TaskQueue m_taskQueue;
};
