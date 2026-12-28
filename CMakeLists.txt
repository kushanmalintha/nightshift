cmake_minimum_required(VERSION 3.25)

project(nightshift VERSION 1.0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# The debug build inlines what is declared inline, and nothing else. Without that every GLM
# operation is a call, and the later missions fall below 60 fps. The checks and stepping of a
# debug build stay.
string(REPLACE "/Ob0" "/Ob1" CMAKE_CXX_FLAGS_DEBUG "${CMAKE_CXX_FLAGS_DEBUG}")

# A release has a .pdb as well. It is not given to players, but turns the addresses of their crash
# reports into lines (packaging/find_line.ps1).
set(CMAKE_MSVC_DEBUG_INFORMATION_FORMAT "$<$<CONFIG:Debug,Release>:ProgramDatabase>")
string(APPEND CMAKE_EXE_LINKER_FLAGS_RELEASE " /DEBUG /OPT:REF /OPT:ICF")

find_package(glad CONFIG REQUIRED)
find_package(glfw3 CONFIG REQUIRED)
find_package(glm CONFIG REQUIRED)
find_package(imgui CONFIG REQUIRED)
find_path(MINIAUDIO_INCLUDE_DIRS "miniaudio.h" REQUIRED)
find_package(nlohmann_json CONFIG REQUIRED)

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
# DEPENDS lists what users of the module also need; PRIVATE_DEPENDS what only its sources use.
function(nightshift_add_module name)
    cmake_parse_arguments(ARG "" "" "SOURCES;DEPENDS;PRIVATE_DEPENDS" ${ARGN})
    set(target nightshift_${name})
    add_library(${target} STATIC ${ARG_SOURCES})
    target_include_directories(${target} PUBLIC ${PROJECT_SOURCE_DIR}/src)
    target_link_libraries(${target}
        PUBLIC ${ARG_DEPENDS}
        PRIVATE nightshift_options ${ARG_PRIVATE_DEPENDS}
    )
endfunction()

nightshift_add_module(core
    SOURCES
        src/core/assert.cpp
        src/core/fixed_timestep.cpp
        src/core/json_reader.cpp
        src/core/log.cpp
        src/core/png.cpp
    DEPENDS nlohmann_json::nlohmann_json
)
nightshift_add_module(platform
    SOURCES
        src/platform/crash.cpp
        src/platform/files.cpp
        src/platform/keys.cpp
        src/platform/system.cpp
        src/platform/window.cpp
    PRIVATE_DEPENDS glfw dbghelp
)
nightshift_add_module(world
    SOURCES
        src/world/collision.cpp
        src/world/level.cpp
        src/world/lighting.cpp
        src/world/nav_grid.cpp
        src/world/visibility.cpp
        src/world/world.cpp
    DEPENDS nightshift_core glm::glm
)
nightshift_add_module(audio
    SOURCES
        src/audio/device.cpp
        src/audio/mixer.cpp
        src/audio/sound.cpp
        src/audio/spatial.cpp
        src/audio/synth.cpp
    DEPENDS nightshift_core glm::glm
)
target_include_directories(nightshift_audio SYSTEM PRIVATE ${MINIAUDIO_INCLUDE_DIRS})
nightshift_add_module(render
    SOURCES
        src/render/bitmap_font.cpp
        src/render/canvas.cpp
        src/render/canvas_renderer.cpp
        src/render/color.cpp
        src/render/debug_lines.cpp
        src/render/gl_context.cpp
        src/render/humanoid.cpp
        src/render/mesh.cpp
        src/render/post.cpp
        src/render/procedural_texture.cpp
        src/render/renderer.cpp
        src/render/shader.cpp
        src/render/shadow.cpp
        src/render/shadow_maps.cpp
        src/render/smoke.cpp
    DEPENDS nightshift_core nightshift_world glad::glad glm::glm
    PRIVATE_DEPENDS nightshift_platform
)
nightshift_add_module(ai
    SOURCES
        src/ai/alert.cpp
        src/ai/camera.cpp
        src/ai/guard.cpp
        src/ai/guard_config.cpp
        src/ai/guard_system.cpp
        src/ai/pathfinding.cpp
        src/ai/senses.cpp
    DEPENDS nightshift_core nightshift_world
)

nightshift_add_module(game
    SOURCES
        src/game/app_config.cpp
        src/game/awareness.cpp
        src/game/campaign.cpp
        src/game/grapple.cpp
        src/game/coins.cpp
        src/game/flow.cpp
        src/game/free_camera.cpp
        src/game/gadget_config.cpp
        src/game/health.cpp
        src/game/hud_state.cpp
        src/game/interaction.cpp
        src/game/minimap.cpp
        src/game/mission.cpp
        src/game/inventory.cpp
        src/game/difficulty.cpp
        src/game/upgrades.cpp
        src/game/look.cpp
        src/game/noise.cpp
        src/game/player.cpp
        src/game/progress.cpp
        src/game/session.cpp
        src/game/settings_page.cpp
        src/game/suspended.cpp
        src/game/subtitles.cpp
        src/game/user_settings.cpp
        src/game/session_tools.cpp
        src/game/security.cpp
        src/game/soundscape.cpp
    DEPENDS
        nightshift_core
        nightshift_platform
        nightshift_render
        nightshift_world
        nightshift_ai
        nightshift_audio
)
nightshift_add_module(ui
    SOURCES
        src/ui/debug_overlay.cpp
        src/ui/hud.cpp
        src/ui/hud_config.cpp
        src/ui/menus.cpp
        src/ui/settings_screen.cpp
    DEPENDS nightshift_core nightshift_render nightshift_game
    PRIVATE_DEPENDS imgui::imgui
)

# The icon is drawn by code, like all the art.
add_executable(nightshift_icon packaging/make_icon.cpp)
target_link_libraries(nightshift_icon PRIVATE nightshift_options)
set(icon ${CMAKE_CURRENT_BINARY_DIR}/nightshift.ico)
add_custom_command(OUTPUT ${icon}
    COMMAND nightshift_icon ${icon}
    DEPENDS nightshift_icon
    COMMENT "Drawing the icon"
)

configure_file(packaging/nightshift.rc.in nightshift.rc @ONLY)
set_source_files_properties(${CMAKE_CURRENT_BINARY_DIR}/nightshift.rc
    PROPERTIES OBJECT_DEPENDS ${icon}
)
add_executable(nightshift
    src/main.cpp
    src/app.cpp
    packaging/nightshift.manifest
    ${CMAKE_CURRENT_BINARY_DIR}/nightshift.rc
    ${icon}
)
target_compile_definitions(nightshift PRIVATE NIGHTSHIFT_VERSION="${PROJECT_VERSION}")
# A player's copy opens no console window. The debug build keeps it.
target_link_options(nightshift PRIVATE
    $<$<CONFIG:Release>:/SUBSYSTEM:WINDOWS>
    $<$<CONFIG:Release>:/ENTRY:mainCRTStartup>
    # Otherwise the program holds the full path of its .pdb, and with it the builder's user name.
    $<$<CONFIG:Release>:/PDBALTPATH:nightshift.pdb>
)
target_link_libraries(nightshift PRIVATE
    nightshift_options
    nightshift_game
    nightshift_ui
    nightshift_audio
)

include(packaging/package.cmake)

include(CTest)
if(BUILD_TESTING)
    add_subdirectory(tests)
endif()
