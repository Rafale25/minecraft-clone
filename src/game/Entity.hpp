#pragma once

#include <glm/ext/vector_float3.hpp>
#include "Transform.hpp"
#include <string>

class Entity
{
public:
    Entity(int32_t id);
    Entity(int32_t id, const glm::vec3& position);
    Entity(int32_t id, const glm::vec3& position, const std::string& name);

private:
    void init();

public:
    int32_t id;
    std::string name;
    Transform transform, smoothTransform;
};
