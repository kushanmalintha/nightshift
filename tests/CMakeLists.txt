find_package(doctest CONFIG REQUIRED)
include(${doctest_DIR}/doctest.cmake)

add_executable(nightshift_tests
    test_main.cpp
    test_mission_01.cpp
    test_mission_02.cpp
    test_mission_03.cpp
    test_mission_04.cpp
    test_mission_05.cpp
    test_mission_06.cpp
    test_mission_systems.cpp
    test_ai_alert.cpp
    test_ai_guard.cpp
    test_ai_path.cpp
    test_ai_radio.cpp
    test_ai_dog.cpp
    test_ai_senses.cpp
    test_ai_states.cpp
    test_audio_mix.cpp
    test_core_assert.cpp
    test_core_fixed_timestep.cpp
    test_core_json.cpp
    test_core_log.cpp
    test_core_png.cpp
    test_core_rng.cpp
    test_game_app_config.cpp
    test_game_awareness.cpp
    test_game_flow.cpp
    test_game_free_camera.cpp
    test_game_health.cpp
    test_game_hud_state.cpp
    test_game_interaction.cpp
    test_game_inventory.cpp
    test_game_noise.cpp
    test_game_player.cpp
    test_game_session.cpp
    test_game_settings.cpp
    test_game_progression.cpp
    test_mission_difficulty.cpp
    test_mission_resume.cpp
    test_game_grapple.cpp
    test_game_security.cpp
    test_world_smoke.cpp
    test_game_tools.cpp
    test_platform_crash.cpp
    test_platform_files.cpp
    test_render_canvas.cpp
    test_render_color.cpp
    test_render_humanoid.cpp
    test_render_mesh.cpp
    test_render_shadow.cpp
    test_render_smoke.cpp
    test_render_texture.cpp
    test_ui_hud.cpp
    test_world_collision.cpp
    test_world_doors.cpp
    test_world_level.cpp
    test_world_lights.cpp
    test_world_navgrid.cpp
    test_world_visibility.cpp
)
target_link_libraries(nightshift_tests PRIVATE
    nightshift_options
    nightshift_core
    nightshift_platform
    nightshift_world
    nightshift_render
    nightshift_ai
    nightshift_audio
    nightshift_game
    nightshift_ui
    doctest::doctest
)
target_compile_definitions(nightshift_tests PRIVATE
    NIGHTSHIFT_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
    NIGHTSHIFT_CRASH_PROBE="$<TARGET_FILE:nightshift_crash_probe>"
)

# Crashes in the way it is told to, for test_platform_crash.cpp.
add_executable(nightshift_crash_probe crash_probe.cpp)
target_link_libraries(nightshift_crash_probe PRIVATE
    nightshift_options
    nightshift_core
    nightshift_platform
)
add_dependencies(nightshift_tests nightshift_crash_probe)

doctest_discover_tests(nightshift_tests)
