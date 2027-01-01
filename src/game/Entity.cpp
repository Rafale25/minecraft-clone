#include "Entity.hpp"

Entity::Entity(int32_t id): id(id) {
    init();
}

Entity::Entity(int32_t id, const glm::vec3 &position): id(id) {
    transform.position = position;
    smoothTransform.position = position;
    init();
}

Entity::Entity(int32_t id, const glm::vec3 &position, const std::string& name): id(id), name(name) {
    transform.position = position;
    smoothTransform.position = position;
    init();
}

void Entity::init() {
}
