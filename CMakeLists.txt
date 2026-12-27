cmake_minimum_required(VERSION 3.25)

project(nightshift VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Compile settings shared by every target in this project.
add_library(nightshift_options INTERFACE)
target_compile_features(nightshift_options INTERFACE cxx_std_20)
target_compile_options(nightshift_options INTERFACE
    /W4
    /permissive-
    /utf-8
    $<$<CONFIG:Debug>:/WX>
)

# One static library per module. Dependencies point one way (docs/ARCHITECTURE.md section 2).
function(nightshift_add_module name)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDS" ${ARGN})
    set(target nightshift_${name})
    add_library(${target} STATIC ${ARG_SOURCES})
    target_include_directories(${target} PUBLIC ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(${target}
        PUBLIC ${ARG_DEPENDS}
        PRIVATE nightshift_options
    )
endfunction()

nightshift_add_module(core
    SOURCES
        src/core/assert.cpp
        src/core/log.cpp
)
nightshift_add_module(platform SOURCES src/platform/module.cpp)

nightshift_add_module(world  SOURCES src/world/module.cpp  DEPENDS nightshift_core)
nightshift_add_module(audio  SOURCES src/audio/module.cpp  DEPENDS nightshift_core)
nightshift_add_module(render SOURCES src/render/module.cpp DEPENDS nightshift_core nightshift_world)
nightshift_add_module(ai     SOURCES src/ai/module.cpp     DEPENDS nightshift_core nightshift_world)

nightshift_add_module(game
    SOURCES src/game/module.cpp
    DEPENDS
        nightshift_core
        nightshift_platform
        nightshift_render
        nightshift_world
        nightshift_ai
        nightshift_audio
)
nightshift_add_module(ui SOURCES src/ui/module.cpp DEPENDS nightshift_core nightshift_render)

add_executable(nightshift src/main.cpp)
target_link_libraries(nightshift PRIVATE
    nightshift_options
    nightshift_game
    nightshift_ui
)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
