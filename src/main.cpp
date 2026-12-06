#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "implot.h"
#include <GLFW/glfw3.h>
#include <cstdio>
#include <filesystem>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

#include "terminal_app.h"
#include "theme.h"

namespace {

void glfw_error_callback(int error, const char* description) {
    std::fprintf(stderr, "GLFW Error %d: %s\n", error, description);
}

void LoadSystemMonospaceFont(ImGuiIO& io) {
#if !defined(__EMSCRIPTEN__)
    const char* font_candidates[] = {
        "C:/Windows/Fonts/consola.ttf",
        "C:/Windows/Fonts/consolab.ttf",
        "C:/Windows/Fonts/CascadiaMono.ttf",
        "C:/Windows/Fonts/cour.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSansMono.ttf",
        "/usr/share/fonts/truetype/liberation/LiberationMono-Regular.ttf",
        "/usr/share/fonts/TTF/DejaVuSansMono.ttf",
    };

    for (const char* path : font_candidates) {
        if (std::filesystem::exists(path)) {
            if (ImFont* font = io.Fonts->AddFontFromFileTTF(path, 15.0f); font != nullptr) {
                return;
            }
        }
    }
#endif
    io.Fonts->AddFontDefault();
}

struct MainLoopContext {
    GLFWwindow* window = nullptr;
    TerminalApp* app = nullptr;
    bool animating = false;
};

void RenderSingleFrame(MainLoopContext& ctx) {
#if defined(__EMSCRIPTEN__)
    double css_w = 0.0;
    double css_h = 0.0;
    emscripten_get_element_css_size("#canvas", &css_w, &css_h);
    const int target_w = static_cast<int>(css_w);
    const int target_h = static_cast<int>(css_h);
    int cur_w = 0;
    int cur_h = 0;
    glfwGetWindowSize(ctx.window, &cur_w, &cur_h);
    if (target_w > 0 && target_h > 0 && (target_w != cur_w || target_h != cur_h)) {
        glfwSetWindowSize(ctx.window, target_w, target_h);
    }
    glfwPollEvents();
#else
    if (ctx.animating) {
        glfwPollEvents();
    } else {
        glfwWaitEventsTimeout(0.04);
    }
#endif

    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplGlfw_NewFrame();
    ImGui::NewFrame();

    ctx.animating = ctx.app->RenderUI(ImGui::GetIO().DeltaTime);

    ImGui::Render();
    int display_w = 0;
    int display_h = 0;
    glfwGetFramebufferSize(ctx.window, &display_w, &display_h);
    glViewport(0, 0, display_w, display_h);
    glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    glfwSwapBuffers(ctx.window);
}

#if defined(__EMSCRIPTEN__)
void EmscriptenMainLoop(void* arg) {
    RenderSingleFrame(*static_cast<MainLoopContext*>(arg));
}
#endif

} // namespace

int main(int, char**) {
    glfwSetErrorCallback(glfw_error_callback);
    if (!glfwInit()) {
        return 1;
    }

#if defined(__EMSCRIPTEN__)
    const char* glsl_version = "#version 300 es";
    glfwWindowHint(GLFW_CLIENT_API, GLFW_OPENGL_ES_API);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 0);
#else
    const char* glsl_version = "#version 130";
    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);
#endif

    GLFWwindow* window = glfwCreateWindow(
        1480, 880,
        "BLOOMBERG PROFESSIONAL TERMINAL v3.0 - C++23 (USSW / FA / GP / ALLQ / WEI / TOP / OMON / PORT / IMAP / QUAD)",
        nullptr, nullptr);
    if (window == nullptr) {
        glfwTerminate();
        return 1;
    }
    glfwMakeContextCurrent(window);
#if !defined(__EMSCRIPTEN__)
    glfwSwapInterval(1);
#endif

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImPlot::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
#if defined(__EMSCRIPTEN__)
    io.IniFilename = nullptr;
#endif

    LoadSystemMonospaceFont(io);
    BloombergTheme::ApplyStyle();

    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init(glsl_version);

    TerminalApp app;
    MainLoopContext ctx{window, &app, false};

#if defined(__EMSCRIPTEN__)
    emscripten_set_main_loop_arg(EmscriptenMainLoop, &ctx, 0, true);
#else
    while (!glfwWindowShouldClose(window)) {
        RenderSingleFrame(ctx);
    }
#endif

    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImPlot::DestroyContext();
    ImGui::DestroyContext();

    glfwDestroyWindow(window);
    glfwTerminate();
    return 0;
}
