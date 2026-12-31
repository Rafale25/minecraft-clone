#pragma once

#include "Logger.hpp"
#include "UniformBuffer.hpp"
#include "uniforms_struct.hpp"
#include <cstdint>

constexpr int32_t MIN_RENDER_DISTANCE = 1;
constexpr int32_t MAX_RENDER_DISTANCE = 64;

struct _GameState {
    int32_t renderDistance = MIN_RENDER_DISTANCE;
};

namespace GameState {
    void setRenderDistance(int value);
    int32_t getRenderDistance();
}

class GlobalState {
public:
    inline static GlobalState* globalStateInstance;

    GlobalState() {
        if (globalStateInstance != nullptr) {
            logE("GlobalState instance already exist");
            abort();
        }
        globalStateInstance = this;
    }

   static GlobalState& Get() {
        return *globalStateInstance;
    }

private:
    GlobalState(const GlobalState&) = delete;
    GlobalState& operator=(const GlobalState&) = delete;
    GlobalState(GlobalState&&) = delete;
    GlobalState& operator=(GlobalState&&) = delete;

public:
    uniformsParameters shaderData{};
    UniformBuffer uniformBuffer{};
};
