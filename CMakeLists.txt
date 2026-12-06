cmake_minimum_required(VERSION 3.20)
project(BloombergTerminalCpp VERSION 3.0.0 LANGUAGES CXX C)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

enable_testing()
include(FetchContent)

# 1. Fetch GLFW (Cross-platform windowing & input for Windows/Linux)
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

# 2. Fetch Dear ImGui (Docking branch for multi-window docking & viewports)
FetchContent_Declare(
    imgui
    GIT_REPOSITORY https://github.com/ocornut/imgui.git
    GIT_TAG v1.91.5-docking
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(imgui)

# 3. Fetch ImPlot (Financial charts, yield curves, candlesticks)
FetchContent_Declare(
    implot
    GIT_REPOSITORY https://github.com/epezent/implot.git
    GIT_TAG v0.16
    GIT_SHALLOW TRUE
)
FetchContent_MakeAvailable(implot)

find_package(OpenGL REQUIRED)
find_package(Threads REQUIRED)

set(IMGUI_SOURCES
    ${imgui_SOURCE_DIR}/imgui.cpp
    ${imgui_SOURCE_DIR}/imgui_demo.cpp
    ${imgui_SOURCE_DIR}/imgui_draw.cpp
    ${imgui_SOURCE_DIR}/imgui_tables.cpp
    ${imgui_SOURCE_DIR}/imgui_widgets.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_glfw.cpp
    ${imgui_SOURCE_DIR}/backends/imgui_impl_opengl3.cpp
)

set(IMPLOT_SOURCES
    ${implot_SOURCE_DIR}/implot.cpp
    ${implot_SOURCE_DIR}/implot_items.cpp
)

set(APP_SOURCES
    src/main.cpp
    src/theme.cpp
    src/market_data.cpp
    src/terminal_app.cpp
)

# Strict C++20 compiler warnings on our own source files
if(MSVC)
    set(STRICT_CXX_FLAGS /W4)
else()
    set(STRICT_CXX_FLAGS -Wall -Wextra -Wpedantic)
endif()
set_source_files_properties(${APP_SOURCES} tests/unit_tests.cpp PROPERTIES COMPILE_OPTIONS "${STRICT_CXX_FLAGS}")

add_executable(bloomberg_terminal
    ${APP_SOURCES}
    ${IMGUI_SOURCES}
    ${IMPLOT_SOURCES}
)

target_include_directories(bloomberg_terminal PRIVATE
    src
    ${imgui_SOURCE_DIR}
    ${imgui_SOURCE_DIR}/backends
    ${implot_SOURCE_DIR}
)

target_link_libraries(bloomberg_terminal PRIVATE
    glfw
    OpenGL::GL
    Threads::Threads
)

# Automated C++20 Unit & Concurrency Test Suite Target
add_executable(bloomberg_tests
    tests/unit_tests.cpp
    src/market_data.cpp
)

target_include_directories(bloomberg_tests PRIVATE src)
target_link_libraries(bloomberg_tests PRIVATE Threads::Threads)

if(WIN32)
    target_link_libraries(bloomberg_terminal PRIVATE gdi32 dwmapi winhttp)
    target_link_libraries(bloomberg_tests PRIVATE winhttp)
    if(MINGW)
        target_link_options(bloomberg_terminal PRIVATE -static -static-libgcc -static-libstdc++)
        target_link_options(bloomberg_tests PRIVATE -static -static-libgcc -static-libstdc++)
    endif()
endif()

add_test(NAME BloombergQuantAndConcurrencyTests COMMAND bloomberg_tests)
