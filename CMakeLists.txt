cmake_minimum_required(VERSION 3.20)
project(HerdMentality VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
    set(CMAKE_BUILD_TYPE Release CACHE STRING "Build type" FORCE)
endif()

find_package(SDL2 REQUIRED)
find_package(glm REQUIRED)

# Vendored single-header libraries (cgltf, stb) compiled once, without our warning flags.
add_library(hm_third_party STATIC third_party/third_party.cpp)
target_include_directories(hm_third_party SYSTEM PUBLIC third_party third_party/khronos)

file(GLOB_RECURSE HM_SOURCES CONFIGURE_DEPENDS src/*.cpp src/*.h)
add_executable(herd_mentality ${HM_SOURCES})
target_include_directories(herd_mentality PRIVATE src)
target_link_libraries(herd_mentality PRIVATE hm_third_party SDL2::SDL2 glm::glm)
target_compile_definitions(herd_mentality PRIVATE
    HM_SOURCE_ASSET_DIR="${CMAKE_SOURCE_DIR}/assets"
    GLM_FORCE_RADIANS GLM_ENABLE_EXPERIMENTAL)

if(MSVC)
    target_compile_options(herd_mentality PRIVATE /W4 /permissive-)
else()
    target_compile_options(herd_mentality PRIVATE -Wall -Wextra -Wpedantic -Wshadow -Wnon-virtual-dtor
                                                  -Wold-style-cast -Woverloaded-virtual)
endif()

install(TARGETS herd_mentality RUNTIME DESTINATION .)
install(DIRECTORY assets/models assets/shaders DESTINATION assets)
