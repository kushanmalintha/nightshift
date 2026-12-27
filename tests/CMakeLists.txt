find_package(doctest CONFIG REQUIRED)
include(${doctest_DIR}/doctest.cmake)

add_executable(nightshift_tests
    test_main.cpp
    test_ai_alert.cpp
    test_ai_guard.cpp
    test_ai_path.cpp
    test_ai_senses.cpp
    test_ai_states.cpp
    test_core_assert.cpp
    test_core_fixed_timestep.cpp
    test_core_json.cpp
    test_core_log.cpp
    test_core_png.cpp
    test_core_rng.cpp
    test_game_app_config.cpp
    test_game_awareness.cpp
    test_game_free_camera.cpp
    test_game_health.cpp
    test_game_hud_state.cpp
    test_game_noise.cpp
    test_game_player.cpp
    test_game_session.cpp
    test_platform_files.cpp
    test_render_canvas.cpp
    test_render_humanoid.cpp
    test_render_mesh.cpp
    test_render_shadow.cpp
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
    nightshift_game
    nightshift_ui
    doctest::doctest
)
target_compile_definitions(nightshift_tests PRIVATE
    NIGHTSHIFT_SOURCE_DIR="${PROJECT_SOURCE_DIR}"
)

doctest_discover_tests(nightshift_tests)
