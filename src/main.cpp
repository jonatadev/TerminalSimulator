#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include "platform/gl_context.h"
#include "terminal_app.h"

#include <GLFW/glfw3.h>

#if defined(__EMSCRIPTEN__)
#include <emscripten.h>
#include <emscripten/html5.h>
#endif

namespace {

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
    const bbg::platform::ScopedGlfw glfw;
    if (!glfw.IsInitialized()) {
        return 1;
    }

    const bbg::platform::ScopedGlfwWindow window(
        1480, 880,
        "BLOOMBERG PROFESSIONAL TERMINAL v3.0 - C++23 (USSW / FA / GP / ALLQ / WEI / TOP / OMON / PORT / IMAP / QUAD)");
    if (!window) {
        return 1;
    }

    const bbg::platform::ScopedImGuiHost imgui_host(window.Get(), window.GlslVersion());

    TerminalApp app;
    MainLoopContext ctx{window.Get(), &app, false};

#if defined(__EMSCRIPTEN__)
    emscripten_set_main_loop_arg(EmscriptenMainLoop, &ctx, 0, true);
#else
    while (!glfwWindowShouldClose(window.Get())) {
        RenderSingleFrame(ctx);
    }
#endif

    return 0;
}
