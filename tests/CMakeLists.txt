find_package(doctest CONFIG REQUIRED)
include(${doctest_DIR}/doctest.cmake)

add_executable(nightshift_tests
    test_main.cpp
    test_core_assert.cpp
    test_core_log.cpp
)
target_link_libraries(nightshift_tests PRIVATE
    nightshift_options
    nightshift_core
    doctest::doctest
)

doctest_discover_tests(nightshift_tests)
