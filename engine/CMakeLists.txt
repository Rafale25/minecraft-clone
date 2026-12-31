cmake_minimum_required(VERSION 3.25.0)

set(PROJECT_NAME "myEngine")
project(${PROJECT_NAME})

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)

set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)


# file(GLOB_RECURSE SRC_C CONFIGURE_DEPENDS ./*.c)
file(GLOB_RECURSE SRC_CPP CONFIGURE_DEPENDS ./*.cpp)

set(SRC_CPP
    ./stb_image.cpp
    ./stb_include.cpp
    ./Network.cpp
    ./TaskQueue.cpp
    ./bounds/AABB.cpp
    ./BufferAllocator.cpp
    ./Frustum.cpp
    ./ThreadPool.cpp
    ./TextureManager.cpp

    ./bounds/BoundingSphere.cpp

    ./utils/mem_info.c
)

# file(GLOB_RECURSE SRC_C CONFIGURE_DEPENDS ./*.c)
# file(GLOB_RECURSE SRC_CPP CONFIGURE_DEPENDS ./*.cpp)


set(THIRD_PARTY_DIR ${CMAKE_CURRENT_SOURCE_DIR}/../submodules/)


add_subdirectory(${THIRD_PARTY_DIR}/wishengine ${CMAKE_CURRENT_BINARY_DIR}/wishengine)
# include_directories("submodules/wishengine")

add_library(${PROJECT_NAME} STATIC ${SRC_C} ${SRC_CPP})

target_compile_definitions(${PROJECT_NAME} PUBLIC
    ENGINE_RESSOURCE_PATH="${CMAKE_CURRENT_SOURCE_DIR}/assets/"
    # GLFW_INCLUDE_NONE
    # GLM_ENABLE_EXPERIMENTAL
)

target_include_directories(${PROJECT_NAME}
    PUBLIC
        ${CMAKE_CURRENT_SOURCE_DIR}/
        ${CMAKE_CURRENT_SOURCE_DIR}/camera/
        ${CMAKE_CURRENT_SOURCE_DIR}/utils/
        ${CMAKE_CURRENT_SOURCE_DIR}/bounds/
        ${CMAKE_CURRENT_SOURCE_DIR}/include/
)

target_link_libraries(${PROJECT_NAME} PUBLIC
    WishEngine
)

IF (WIN32)
    target_compile_definitions(${PROJECT_NAME} PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN) # Removes a lot of includes from windows.h and less namespace pollution
ENDIF()


IF (WIN32)
    target_link_libraries(${PROJECT_NAME} PRIVATE
        ws2_32 # networking
    )

    IF (CMAKE_CXX_COMPILER_ID STREQUAL "GNU")
        target_link_libraries(${PROJECT_NAME} PRIVATE
            -lstdc++exp # std::print, std::format
        )
    ENDIF()
ENDIF()

IF (CMAKE_CXX_COMPILER_ID STREQUAL "Clang")
    target_compile_definitions(${PROJECT_NAME} PUBLIC NO_CHRONO_CURRENT_ZONE)
ENDIF()
