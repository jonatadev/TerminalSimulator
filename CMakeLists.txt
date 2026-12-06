cmake_minimum_required(VERSION 3.21)
project(BloombergTerminalCpp VERSION 3.0.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

option(BBG_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)
option(BBG_BUILD_GUI "Build the OpenGL/ImGui desktop application" ON)
option(BBG_BUILD_TESTS "Build automated unit tests" ON)
option(BBG_BUILD_BENCHMARKS "Build Google Benchmark micro-benchmarks" OFF)
option(BBG_ENABLE_ASAN "Enable AddressSanitizer and UndefinedBehaviorSanitizer" OFF)
option(BBG_ENABLE_TSAN "Enable ThreadSanitizer" OFF)

if(BBG_ENABLE_ASAN AND BBG_ENABLE_TSAN)
    message(FATAL_ERROR "BBG_ENABLE_ASAN and BBG_ENABLE_TSAN cannot be enabled simultaneously.")
endif()

include(CTest)
include(FetchContent)

find_package(Threads REQUIRED)

function(bbg_apply_strict_flags target_name)
    if(MSVC)
        # /wd4324: intentional cache-line padding via alignas(64) in lock-free structures
        target_compile_options(${target_name} PRIVATE /W4 /utf-8 /wd4324)
        target_compile_definitions(${target_name} PRIVATE NOMINMAX)
        if(BBG_WARNINGS_AS_ERRORS)
            target_compile_options(${target_name} PRIVATE /WX)
        endif()
    else()
        target_compile_options(${target_name} PRIVATE -Wall -Wextra -Wpedantic)
        if(BBG_WARNINGS_AS_ERRORS)
            target_compile_options(${target_name} PRIVATE -Werror)
        endif()
    endif()

    if(BBG_ENABLE_ASAN)
        if(MSVC)
            target_compile_options(${target_name} PRIVATE /fsanitize=address)
        else()
            target_compile_options(${target_name} PRIVATE -fsanitize=address,undefined -fno-omit-frame-pointer)
            target_link_options(${target_name} PRIVATE -fsanitize=address,undefined)
        endif()
    elseif(BBG_ENABLE_TSAN)
        if(NOT MSVC)
            target_compile_options(${target_name} PRIVATE -fsanitize=thread -fno-omit-frame-pointer)
            target_link_options(${target_name} PRIVATE -fsanitize=thread)
        endif()
    endif()
endfunction()

# ---------------------------------------------------------------------------
# Headless Domain & Quantitative Engine Library (bbg_core)
# ---------------------------------------------------------------------------
add_library(bbg_core STATIC
    src/commands/command_parser.cpp
    src/export/report_exporter.cpp
    src/feed/binance_feed_client.cpp
    src/market/market_data_seed.cpp
    src/market/market_simulator.cpp
)
target_include_directories(bbg_core PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/src)
target_link_libraries(bbg_core PUBLIC Threads::Threads)
if(WIN32)
    target_link_libraries(bbg_core PUBLIC winhttp)
endif()
bbg_apply_strict_flags(bbg_core)

# ---------------------------------------------------------------------------
# Desktop / WebAssembly GUI Application (Dear ImGui + ImPlot + GLFW + OpenGL/WebGL2)
# ---------------------------------------------------------------------------
if(BBG_BUILD_GUI)
    if(NOT EMSCRIPTEN)
        set(GLFW_BUILD_DOCS OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_TESTS OFF CACHE BOOL "" FORCE)
        set(GLFW_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
        set(GLFW_INSTALL OFF CACHE BOOL "" FORCE)

        FetchContent_Declare(
            glfw
            GIT_REPOSITORY https://github.com/glfw/glfw.git
            GIT_TAG 3.4
            GIT_SHALLOW TRUE
        )
        FetchContent_MakeAvailable(glfw)

        find_package(OpenGL REQUIRED)
    endif()

    FetchContent_Declare(
        imgui
        GIT_REPOSITORY https://github.com/ocornut/imgui.git
        GIT_TAG v1.91.5-docking
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(imgui)

    FetchContent_Declare(
        implot
        GIT_REPOSITORY https://github.com/epezent/implot.git
        GIT_TAG v0.16
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(implot)

    add_library(bbg_imgui_implot STATIC
        ${imgui_SOURCE_DIR}/imgui.cpp
        ${imgui_SOURCE_DIR}/imgui_draw.cpp
        ${imgui_SOURCE_DIR}/imgui_tables.cpp
        ${imgui_SOURCE_DIR}/imgui_widgets.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
        ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
        ${implot_SOURCE_DIR}/implot.cpp
        ${implot_SOURCE_DIR}/implot_items.cpp
    )
    target_include_directories(bbg_imgui_implot SYSTEM PUBLIC
        ${imgui_SOURCE_DIR}
        ${imgui_SOURCE_DIR}/backends
        ${implot_SOURCE_DIR}
    )
    if(EMSCRIPTEN)
        target_compile_options(bbg_imgui_implot PUBLIC -sUSE_GLFW=3)
    else()
        target_link_libraries(bbg_imgui_implot PUBLIC glfw OpenGL::GL)
    endif()

    add_executable(bloomberg_terminal
        src/main.cpp
        src/theme.cpp
        src/terminal_app.cpp
        src/ui/chrome_bar.cpp
        src/ui/screen_ussw.cpp
        src/ui/screen_fa.cpp
        src/ui/screen_gp.cpp
        src/ui/screen_market_views.cpp
        src/ui/screen_omon.cpp
        src/ui/screen_port_emsx.cpp
        src/ui/screen_imap_fxc.cpp
        src/ui/screen_quad_ib.cpp
    )
    target_link_libraries(bloomberg_terminal PRIVATE
        bbg_core
        bbg_imgui_implot
    )
    bbg_apply_strict_flags(bloomberg_terminal)

    if(EMSCRIPTEN)
        set_target_properties(bloomberg_terminal PROPERTIES
            OUTPUT_NAME "index"
            SUFFIX ".html"
        )
        target_link_options(bloomberg_terminal PRIVATE
            -sUSE_GLFW=3
            -sUSE_WEBGL2=1
            -sFULL_ES3=1
            -sALLOW_MEMORY_GROWTH=1
            -sINITIAL_MEMORY=67108864
            -sSTACK_SIZE=2097152
            "--shell-file=${CMAKE_CURRENT_SOURCE_DIR}/web/shell.html"
        )
    elseif(WIN32)
        target_link_libraries(bloomberg_terminal PRIVATE gdi32 dwmapi)
        if(MINGW)
            target_link_options(bloomberg_terminal PRIVATE -static -static-libgcc -static-libstdc++)
        endif()
    endif()
endif()

# ---------------------------------------------------------------------------
# Automated Unit & Concurrency Test Suite (doctest + CTest)
# ---------------------------------------------------------------------------
if(BBG_BUILD_TESTS AND BUILD_TESTING)
    set(CMAKE_POLICY_VERSION_MINIMUM 3.5)
    FetchContent_Declare(
        doctest
        GIT_REPOSITORY https://github.com/doctest/doctest.git
        GIT_TAG v2.5.3
        GIT_SHALLOW TRUE
    )
    set(DOCTEST_WITH_TESTS OFF CACHE BOOL "" FORCE)
    set(DOCTEST_WITH_MAIN_IN_STATIC_LIB OFF CACHE BOOL "" FORCE)
    FetchContent_MakeAvailable(doctest)

    add_executable(bloomberg_tests
        tests/unit_tests.cpp
    )
    target_include_directories(bloomberg_tests SYSTEM PRIVATE ${doctest_SOURCE_DIR}/doctest)
    target_link_libraries(bloomberg_tests PRIVATE bbg_core)
    bbg_apply_strict_flags(bloomberg_tests)

    if(WIN32 AND MINGW)
        target_link_options(bloomberg_tests PRIVATE -static -static-libgcc -static-libstdc++)
    endif()

    add_test(NAME BloombergQuantAndConcurrencyTests COMMAND bloomberg_tests)
endif()

# ---------------------------------------------------------------------------
# Reproducible Micro-Benchmarks (Google Benchmark)
# ---------------------------------------------------------------------------
if(BBG_BUILD_BENCHMARKS)
    set(BENCHMARK_ENABLE_TESTING OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_GTEST_TESTS OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    set(BENCHMARK_ENABLE_WERROR OFF CACHE BOOL "" FORCE)

    FetchContent_Declare(
        googlebenchmark
        GIT_REPOSITORY https://github.com/google/benchmark.git
        GIT_TAG v1.9.1
        GIT_SHALLOW TRUE
    )
    FetchContent_MakeAvailable(googlebenchmark)

    add_executable(bloomberg_benchmarks
        benchmarks/hotpath_benchmarks.cpp
    )
    target_link_libraries(bloomberg_benchmarks PRIVATE bbg_core benchmark::benchmark_main)
    bbg_apply_strict_flags(bloomberg_benchmarks)

    if(WIN32 AND MINGW)
        target_link_options(bloomberg_benchmarks PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endif()
