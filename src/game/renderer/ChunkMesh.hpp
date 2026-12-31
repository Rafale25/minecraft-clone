#pragma once

#include <glm/ext/vector_int3.hpp>
#include "BufferAllocator.hpp"
#include <cstdint>

struct ChunkRawMesh {
    std::vector<uint64_t> vertices;
    std::vector<uint64_t> vertices_translucent;
};

struct ChunkMesh {
    static constexpr int32_t BASE_SIZE = 2; // header

    BufferSlot slot_vertices = invalid_buffer_slot;
    BufferSlot slot_vertices_translucent = invalid_buffer_slot;

    void updateVAO(
        BufferAllocator& buffer_allocator_vertices,
        const ChunkRawMesh& raw_mesh
    );
};

ChunkRawMesh computeVertexBuffer(const glm::ivec3& chunk_pos);
