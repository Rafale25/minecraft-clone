#pragma once

#include "enums.hpp"
#include "ByteBuffer.hpp"
#include "Network.hpp"
#include "ServerPacket.hpp"
#include <unordered_map>
#include <thread>
#include <vector>

class World;
struct Chunk;

enum PacketId {
    IDENTIFICATION = 0x00,
    ADD_ENTITY = 0x01,
    REMOVE_ENTITY = 0x02,
    UPDATE_ENTITY = 0x03,
    CHUNK = 0x04,
    MONOTYPE_CHUNK = 0x05,
    CHAT_MESSAGE = 0x06,
    UPDATE_ENTITY_METADATA = 0x07
};

// TODO: divide client into Connection and PacketManager
// Connection //
class Client
{

// static constexpr int32_t DEFAULT_PORT = 20000;

public:
    void init(const char* ip, int32_t port);

    void Start();
    void Stop();

    void sendBreakBlockPacket(const glm::ivec3& world_pos);
    void sendBlockBulkEditPacket(const std::vector<std::tuple<glm::ivec3, BlockType>> blocks);
    void sendBlockBulkEditPacketMonotype(const std::vector<glm::ivec3>& world_pos, BlockType blocktype);
    void sendPlaceBlockPacket(const glm::ivec3& world_pos, BlockType blocktype);
    void sendUpdateEntityPacket(const glm::vec3& pos, float yaw, float pitch);
    void sendChatMessagePacket(const char *buffer);
    void sendClientMetadataPacket(int32_t render_distance, const char* name);

    void setCallbackAddEntity(std::function<void(Packet::Server::AddEntity)> func) { m_callbackAddEntity = func; }
    void setCallbackRemoveEntity(std::function<void(Packet::Server::RemoveEntity)> func) { m_callbackRemoveEntity = func; }
    void setCallbackUpdateEntity(std::function<void(Packet::Server::UpdateEntity)> func) { m_callbackUpdateEntity = func; }
    void setCallbackChunk(std::function<void(Packet::Server::ChunkPacket*)> func) { m_callbackChunk = func; }
    void setCallbackMonotypeChunk(std::function<void(Packet::Server::ChunkPacket*)> func) { m_callbackMonotypeChunk = func; }
    void setCallbackEntityMetadata(std::function<void(Packet::Server::UpdateEntityMetadata)> func) { m_callbackEntityMetadata = func; }
    void setCallbackChatMessage(std::function<void(const char*)> func) { m_callbackChatMessage = func; }

    static Client& instance() {
        static Client instance;
        return instance;
    }

    int32_t m_clientId = -1;

private:
    Client() = default;
    ~Client() = default;

    static void decodePacketIdentification(ByteBuffer buffer);
    static void decodePacketAddEntity(ByteBuffer buffer);
    static void decodePacketRemoveEntity(ByteBuffer buffer);
    static void decodePacketUpdateEntity(ByteBuffer buffer);
    static void decodePacketChunk(ByteBuffer buffer);
    static void decodePacketMonotypeChunk(ByteBuffer buffer);
    static void decodePacketEntityMetadata(ByteBuffer buffer);
    static void decodePacketChatMessage(ByteBuffer buffer);

    void clientThreadFunc();
    void decode(PacketId id, ByteBuffer buffer);
    void sendPacket(const void *buf, size_t size);

    struct PacketInfo {
        std::function<void(ByteBuffer)> decode;
        size_t size;
    };

    const std::unordered_map<PacketId, PacketInfo> packets = {
        { PacketId::IDENTIFICATION,             { decodePacketIdentification,   sizeof(Packet::Server::Identification)        } },
        { PacketId::ADD_ENTITY,                 { decodePacketAddEntity,        sizeof(Packet::Server::AddEntity)             } },
        { PacketId::REMOVE_ENTITY,              { decodePacketRemoveEntity,     sizeof(Packet::Server::RemoveEntity)          } },
        { PacketId::UPDATE_ENTITY,              { decodePacketUpdateEntity,     sizeof(Packet::Server::UpdateEntity)          } },
        { PacketId::CHUNK,                      { decodePacketChunk,            sizeof(Packet::Server::ChunkPacket)           } },
        { PacketId::MONOTYPE_CHUNK,             { decodePacketMonotypeChunk,    sizeof(Packet::Server::MonoChunkPacket)       } },
        { PacketId::CHAT_MESSAGE,               { decodePacketChatMessage,      sizeof(Packet::Server::ChatMessage)           } },
        { PacketId::UPDATE_ENTITY_METADATA,     { decodePacketEntityMetadata,   sizeof(Packet::Server::UpdateEntityMetadata)  } },
    };

    std::function<void(Packet::Server::AddEntity)> m_callbackAddEntity = nullptr;
    std::function<void(Packet::Server::RemoveEntity)> m_callbackRemoveEntity = nullptr;
    std::function<void(Packet::Server::UpdateEntity)> m_callbackUpdateEntity = nullptr;
    std::function<void(Packet::Server::ChunkPacket*)> m_callbackChunk = nullptr;
    std::function<void(Packet::Server::ChunkPacket*)> m_callbackMonotypeChunk = nullptr;
    std::function<void(Packet::Server::UpdateEntityMetadata)> m_callbackEntityMetadata = nullptr;
    std::function<void(const char*)> m_callbackChatMessage = nullptr;

    NetworkConnection m_client;

    bool m_stopThread;
    std::thread m_clientThread;
};
