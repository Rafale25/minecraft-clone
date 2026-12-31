cmake_minimum_required(VERSION 3.25.0)

set(PROJECT_NAME "Minecraft_Clone")
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
project(${PROJECT_NAME})

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
# set(CMAKE_INTERPROCEDURAL_OPTIMIZATION TRUE) // slower compilation, more optimization

# file(GLOB_RECURSE SRC_C CONFIGURE_DEPENDS ./src/*.c)
# file(GLOB_RECURSE SRC_CPP CONFIGURE_DEPENDS ./src/*.cpp)
# file(GLOB_RECURSE SRC_HEADERS CONFIGURE_DEPENDS ./src/*.hpp)

set(SRC_CPP
    ./src/main.cpp

    ./src/game/GlobalState.cpp
    ./src/game/enums.cpp
    ./src/game/Entity.cpp
    ./src/game/Blueprint.cpp
    ./src/game/BlockTextureManager.cpp

    ./src/game/scenes/GameView.cpp
    ./src/game/scenes/GameViewGui.cpp
    ./src/game/scenes/GameViewGuiWorldEdit.cpp

    ./src/game/renderer/ChunkMesh.cpp
    ./src/game/renderer/WorldRenderer.cpp
    ./src/game/renderer/WorldRendererGui.cpp
    ./src/game/renderer/Shadowmap.cpp


    ./src/game/world/World.cpp
    ./src/game/world/Chunk.cpp

    ./src/game/network/Client/Client.cpp
    ./src/game/network/Client/clientPackets.cpp
    ./src/game/network/Client/serverPackets.cpp
)

add_executable(${PROJECT_NAME} ${SRC_CPP} ${SRC_C} ${SRC_HEADERS})

set(THIRD_PARTY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/submodules/)
set(LUA_DIR ${THIRD_PARTY_DIR}/lua)
add_subdirectory(${LUA_DIR})

# target_compile_options(${PROJECT_NAME} PUBLIC -fsanitize=address)
# target_link_options(${PROJECT_NAME} PUBLIC -fsanitize=address)

target_include_directories(${PROJECT_NAME}
    PRIVATE
        ./src/game/
        # ./src/game/scripting/
        ./src/game/renderer/
        ./src/game/world/
        ./src/game/scenes/
        ./src/game/network/Client/
        ./src/game/network/Client/Packets/
        ${CMAKE_CURRENT_SOURCE_DIR}/submodules/sol2/include/
)

add_subdirectory(engine)

target_link_libraries(${PROJECT_NAME} PRIVATE
    myEngine
    lua_static
)
target_compile_definitions(myEngine PUBLIC
    RESSOURCE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/assets/"
    SCRIPTS_PATH="${CMAKE_CURRENT_SOURCE_DIR}/src/game/scripts/"
)

if (MINGW)
    target_compile_options(${PROJECT_NAME} PRIVATE
        -Wa,-mbig-obj
    )
endif()

set_target_properties(${PROJECT_NAME} PROPERTIES
    RUNTIME_OUTPUT_DIRECTORY "./"
)

## CCache ##
find_program(CCACHE_PROGRAM ccache)

if(CCACHE_PROGRAM)
    message(STATUS "Using ccache: ${CCACHE_PROGRAM}")
    set(CMAKE_C_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${CCACHE_PROGRAM}")
else()
    message(STATUS "ccache not found, building without it")
endif()
