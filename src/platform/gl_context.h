#pragma once

#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"
#include "theme.h"

#include <GLFW/glfw3.h>

#include <array>
#include <cstdio>
#include <filesystem>
#include <memory>

namespace bbg::platform {

namespace detail {

inline void GlfwErrorCallback(int error, const char* description) {
    std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

struct GlfwWindowDeleter {
    void operator()(GLFWwindow* win) const noexcept {
        if (win != nullptr) {
            glfwDestroyWindow(win);
        }
    }
};

inline void LoadSystemMonospaceFont(ImGuiIO& io) {
#if !defined(__EMSCRIPTEN__)
    constexpr std::array<const char*, 7> kFontCandidates = {
        "C:/Windows/Fonts/consola.ttf",
        "C:/Windows/Fonts/consolab.ttf",
        "C:/Windows/Fonts/CascadiaMono.ttf",
        "C:/Windows/Fonts/cour.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
        "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
    };

    for (const char* path : kFontCandidates) {
        if (std::filesystem::exists(path)) {
            if (ImFont* font = io.Fonts->AddFontFromFileTTF(path, 15.0f); font != nullptr) {
                return;
            }
        }
    }
#endif
    io.Fonts->AddFontDefault();
}

} // namespace detail

/**
 * @brief RAII guard for GLFW global library initialization and teardown.
 */
class ScopedGlfw {
public:
    ScopedGlfw() noexcept {
        glfwSetErrorCallback(detail::GlfwErrorCallback);
        initialized_ = (glfwInit() != 0);
    }

    ~ScopedGlfw() noexcept {
        if (initialized_) {
            glfwTerminate();
        }
    }

    ScopedGlfw(const ScopedGlfw&) = delete;
    ScopedGlfw& operator=(const ScopedGlfw&) = delete;
    ScopedGlfw(ScopedGlfw&&) = delete;
    ScopedGlfw& operator=(ScopedGlfw&&) = delete;

    [[nodiscard]] bool IsInitialized() const noexcept { return initialized_; }

private:
    bool initialized_ = false;
};

/**
 * @brief RAII owner for a GLFWwindow and its active OpenGL / WebGL2 context.
 */
class ScopedGlfwWindow {
public:
    ScopedGlfwWindow(int width, int height, const char* title) noexcept {
#if defined(__EMSCRIPTEN__)
        glsl_version_ = "#version 300 es";
        glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#else
        glsl_version_ = "#version 130";
        glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
        glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
        glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#endif

        window_.reset(glfwCreateWindow(width, height, title, nullptr, nullptr));
        if (window_ != nullptr) {
            glfwMakeContextCurrent(window_.get());
#if !defined(__EMSCRIPTEN__)
            glfwSwapInterval(1);
#endif
        }
    }

    ~ScopedGlfwWindow() noexcept = default;

    ScopedGlfwWindow(const ScopedGlfwWindow&) = delete;
    ScopedGlfwWindow& operator=(const ScopedGlfwWindow&) = delete;
    ScopedGlfwWindow(ScopedGlfwWindow&&) = delete;
    ScopedGlfwWindow& operator=(ScopedGlfwWindow&&) = delete;

    [[nodiscard]] GLFWwindow* Get() const noexcept { return window_.get(); }
    [[nodiscard]] const char* GlslVersion() const noexcept { return glsl_version_; }
    [[nodiscard]] explicit operator bool() const noexcept { return window_ != nullptr; }

private:
    const char* glsl_version_ = "#version 130";
    std::unique_ptr<GLFWwindow, detail::GlfwWindowDeleter> window_;
};

/**
 * @brief RAII owner for Dear ImGui, ImPlot, and the GLFW/OpenGL3 rendering backends.
 */
class ScopedImGuiHost {
public:
    ScopedImGuiHost(GLFWwindow* window, const char* glsl_version) {
        IMGUI_CHECKVERSION();
        ImGui::CreateContext();
        ImPlot::CreateContext();

        ImGuiIO& io = ImGui::GetIO();
        io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
        io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
#if defined(__EMSCRIPTEN__)
        io.IniFilename = nullptr;
#endif

        detail::LoadSystemMonospaceFont(io);
        BloombergTheme::ApplyStyle();

        ImGui_ImplGlfw_InitForOpenGL(window, true);
        ImGui_ImplOpenGL3_Init(glsl_version);
    }

    ~ScopedImGuiHost() noexcept {
        ImGui_ImplOpenGL3_Shutdown();
        ImGui_ImplGlfw_Shutdown();
        ImPlot::DestroyContext();
        ImGui::DestroyContext();
    }

    ScopedImGuiHost(const ScopedImGuiHost&) = delete;
    ScopedImGuiHost& operator=(const ScopedImGuiHost&) = delete;
    ScopedImGuiHost(ScopedImGuiHost&&) = delete;
    ScopedImGuiHost& operator=(ScopedImGuiHost&&) = delete;
};

} // namespace bbg::platform
