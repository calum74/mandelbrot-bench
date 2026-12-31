add_library(test-plugin MODULE test_plugin.cpp)
target_include_directories(test-plugin PRIVATE
    ${CMAKE_SOURCE_DIR}/include ${CMAKE_SOURCE_DIR}/shims/common)
target_compile_definitions(test-plugin PRIVATE
    FAKE_RENDERER="${CMAKE_CURRENT_SOURCE_DIR}/fake_renderer.sh")
target_link_libraries(test-plugin PRIVATE Threads::Threads)
set_target_properties(test-plugin PROPERTIES
    LIBRARY_OUTPUT_DIRECTORY ${CMAKE_CURRENT_BINARY_DIR}/plugins)

add_test(NAME driver COMMAND ${CMAKE_CURRENT_SOURCE_DIR}/run_tests.sh
    $<TARGET_FILE:mandelbrot-bench> ${CMAKE_CURRENT_BINARY_DIR}/plugins)
