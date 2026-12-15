cmake_minimum_required(VERSION 3.24)
project(BeijingClock VERSION 1.1.0 LANGUAGES CXX)

if(NOT WIN32)
    message(FATAL_ERROR "BeijingClock is currently a Windows-only application.")
endif()

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

add_library(calendar_core src/calendar_core.cpp src/lunar_calendar.cpp)
target_include_directories(calendar_core PUBLIC include)
target_compile_definitions(calendar_core PUBLIC UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN)

if(MSVC)
    target_compile_options(calendar_core PRIVATE /W4 /utf-8 /permissive-)
endif()

configure_file(
    ${CMAKE_CURRENT_SOURCE_DIR}/include/version.h.in
    ${CMAKE_CURRENT_BINARY_DIR}/generated/version.h
    @ONLY
)

add_executable(BeijingClock WIN32 src/app.cpp src/icons.cpp src/taskbar_clock.cpp src/app.rc)
target_include_directories(BeijingClock PRIVATE ${CMAKE_CURRENT_BINARY_DIR}/generated include)
target_link_libraries(BeijingClock PRIVATE calendar_core user32 gdi32 shell32 comctl32 gdiplus ole32 oleaut32 dwmapi uxtheme)
target_compile_definitions(BeijingClock PRIVATE UNICODE _UNICODE NOMINMAX WIN32_LEAN_AND_MEAN WINVER=0x0A00 _WIN32_WINNT=0x0A00)
if(MSVC)
    configure_file(src/app.manifest.in generated/app.manifest @ONLY)
    target_compile_options(BeijingClock PRIVATE /W4 /utf-8 /permissive-)
    target_link_options(BeijingClock PRIVATE "/MANIFESTINPUT:${CMAKE_CURRENT_BINARY_DIR}/generated/app.manifest")
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(calendar_core_tests tests/calendar_core_tests.cpp)
    target_link_libraries(calendar_core_tests PRIVATE calendar_core)
    add_test(NAME calendar_core_tests COMMAND calendar_core_tests)

    add_executable(app_geometry_tests tests/app_geometry_tests.cpp)
    target_include_directories(app_geometry_tests PRIVATE include)
    add_test(NAME app_geometry_tests COMMAND app_geometry_tests)

    add_executable(ui_motion_tests tests/ui_motion_tests.cpp)
    target_include_directories(ui_motion_tests PRIVATE include)
    add_test(NAME ui_motion_tests COMMAND ui_motion_tests)

    if(MSVC)
        target_compile_options(calendar_core_tests PRIVATE /utf-8 /W4 /permissive-)
        target_compile_options(app_geometry_tests PRIVATE /utf-8 /W4 /permissive-)
        target_compile_options(ui_motion_tests PRIVATE /utf-8 /W4 /permissive-)
    endif()
endif()
