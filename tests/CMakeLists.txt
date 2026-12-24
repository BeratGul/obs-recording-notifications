# Runs the real controller and widgets against a simulated OBS (see obs-stubs.cpp).
#   cmake -S . -B build -DBUILD_TESTS=ON ...
#   cmake --build build --config RelWithDebInfo
#   ctest --test-dir build -C RelWithDebInfo -j 8 --output-on-failure

option(TESTS_USE_ASAN "Check the tests for memory errors with AddressSanitizer" OFF)

list(TRANSFORM PLUGIN_SOURCES PREPEND "${PROJECT_SOURCE_DIR}/")
add_executable(recnotify-tests tests.cpp obs-stubs.cpp obs-stubs.hpp ${PLUGIN_SOURCES})
target_include_directories(recnotify-tests PRIVATE
    "${PROJECT_SOURCE_DIR}/src"
    "${OBS_SRC_DIR}/libobs"
    "${OBS_SRC_DIR}/frontend/api"
    "${OBS_BUILD_DIR}/config"
)
target_link_libraries(recnotify-tests PRIVATE Qt6::Core Qt6::Gui Qt6::Widgets)
if(WIN32)
    target_link_libraries(recnotify-tests PRIVATE user32)
endif()

set(TEST_PATHS "PATH=path_list_prepend:$<TARGET_FILE_DIR:Qt6::Core>")
if(TESTS_USE_ASAN AND MSVC)
    target_compile_options(recnotify-tests PRIVATE /fsanitize=address)
    target_link_options(recnotify-tests PRIVATE /INCREMENTAL:NO)
    get_filename_component(COMPILER_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
    list(APPEND TEST_PATHS "PATH=path_list_prepend:${COMPILER_DIR}")
endif()

# Every scenario runs in its own process, so they can run in parallel.
file(STRINGS tests.cpp SCENARIO_LINES REGEX "^SCENARIO\\(")
foreach(line IN LISTS SCENARIO_LINES)
    string(REGEX REPLACE "^SCENARIO\\(([A-Za-z0-9]+)\\).*" "\\1" scenario "${line}")
    add_test(NAME ${scenario} COMMAND recnotify-tests ${scenario})
    set_tests_properties(${scenario} PROPERTIES
        TIMEOUT 30
        ENVIRONMENT "QT_QPA_PLATFORM=minimal;QT_PLUGIN_PATH=$<TARGET_FILE_DIR:Qt6::Core>/../plugins"
        ENVIRONMENT_MODIFICATION "${TEST_PATHS}"
    )
endforeach()
