#include "Overlay.h"

#include <EGL/egl.h>
#include <android/log.h>
#include <dlfcn.h>
#include <dobby.h>

#include <algorithm>
#include <chrono>
#include <optional>

#include "Esp.h"
#include "imgui.h"
#include "imgui_impl_opengl3.h"

namespace {

using SwapFn = EGLBoolean (*)(EGLDisplay, EGLSurface);

SwapFn g_origSwap = nullptr;
const FrameStore* g_store = nullptr;
std::vector<std::string> g_missing;

EGLContext g_ctx = EGL_NO_CONTEXT;
bool g_imguiReady = false;
std::chrono::steady_clock::time_point g_last;

void teardownGl() {
    if (!g_imguiReady) return;
    ImGui_ImplOpenGL3_Shutdown();
    ImGui::DestroyContext();
    g_imguiReady = false;
}

bool setupGl() {
    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;
    if (!ImGui_ImplOpenGL3_Init("#version 300 es")) { ImGui::DestroyContext(); return false; }
    g_imguiReady = true;
    g_last = std::chrono::steady_clock::now();
    return true;
}

ImU32 toU32(const Color& c) { return IM_COL32(c.r, c.g, c.b, c.a); }

Settings g_settings;
bool g_menuOpen = false;
float g_uiScale = 2.5f;  // untuned starting value for phone screens

void drawMenu(std::size_t playerCount) {
    ImGui::SetNextWindowPos(ImVec2(16, 16), ImGuiCond_FirstUseEver);
    if (!g_menuOpen) {
        ImGui::Begin("##open", nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoScrollbar);
        if (ImGui::Button("Menu")) g_menuOpen = true;
        ImGui::End();
        return;
    }
    ImGui::Begin("Mod Menu", nullptr, ImGuiWindowFlags_AlwaysAutoResize | ImGuiWindowFlags_NoCollapse);
    ImGui::Checkbox("ESP pemain", &g_settings.espPlayers);
    ImGui::Checkbox("Tampilkan HP", &g_settings.showHealth);
    ImGui::SliderFloat("Ukuran UI", &g_uiScale, 1.0f, 4.0f, "%.1f");
    ImGui::Text("Entitas terbaca: %zu", playerCount);
    if (ImGui::Button("Tutup")) g_menuOpen = false;
    ImGui::End();
}

EGLBoolean hkSwap(EGLDisplay dpy, EGLSurface surf) {
    EGLint w = 0, h = 0;
    const EGLContext ctx = eglGetCurrentContext();
    if (ctx != EGL_NO_CONTEXT && eglQuerySurface(dpy, surf, EGL_WIDTH, &w) && eglQuerySurface(dpy, surf, EGL_HEIGHT, &h) && w > 0 && h > 0) {
        if (ctx != g_ctx) {  // device/context loss or first frame: rebuild
            teardownGl();
            g_ctx = ctx;
        }
        if (!g_imguiReady) setupGl();
        if (g_imguiReady) {
            const float fw = static_cast<float>(w), fh = static_cast<float>(h);
            const auto now = std::chrono::steady_clock::now();
            ImGuiIO& io = ImGui::GetIO();
            io.DisplaySize = ImVec2(fw, fh);
            io.DeltaTime = std::max(1.0f / 1000.0f, std::chrono::duration<float>(now - g_last).count());
            io.FontGlobalScale = g_uiScale;
            g_last = now;

            std::optional<Frame> frame;
            if (g_store) frame = g_store->latest(std::chrono::milliseconds(250));
            if (frame && frame->input.valid) {
                io.AddMousePosEvent(frame->input.pos.x, fh - frame->input.pos.y);
                io.AddMouseButtonEvent(0, frame->input.down);
            } else {
                io.AddMouseButtonEvent(0, false);  // stale input must never leave a button held
            }

            ImGui_ImplOpenGL3_NewFrame();
            ImGui::NewFrame();
            ImDrawList* dl = ImGui::GetBackgroundDrawList();

            if (!g_missing.empty()) {
                std::string msg = "ESP off - missing config: ";
                for (std::size_t i = 0; i < g_missing.size(); ++i) { if (i) msg += ", "; msg += g_missing[i]; }
                dl->AddText(ImVec2(16, fh - 40), IM_COL32(255, 90, 90, 255), msg.c_str());
            } else if (g_store) {
                if (frame) {
                    for (const auto& c : buildDrawList(*frame, g_settings)) {
                        if (c.type == DrawCmd::Type::Box)
                            dl->AddRect(ImVec2(c.pos.x - c.size, c.pos.y - c.size), ImVec2(c.pos.x + c.size, c.pos.y + c.size), toU32(c.color), 0.0f, 0, 2.0f);
                        else
                            dl->AddText(ImVec2(c.pos.x, c.pos.y), toU32(c.color), c.text.c_str());
                    }
                }
                drawMenu(frame ? frame->players.size() : 0);
            }
            ImGui::Render();
            ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        }
    }
    return g_origSwap(dpy, surf);
}

}  // namespace

namespace overlay {

bool install(const FrameStore* store, std::vector<std::string> missingConfig) {
    g_store = store;
    g_missing = std::move(missingConfig);
    void* target = dlsym(RTLD_DEFAULT, "eglSwapBuffers");
    if (!target) return false;
    if (DobbyHook(target, reinterpret_cast<void*>(hkSwap), reinterpret_cast<void**>(&g_origSwap)) != 0) return false;
    return g_origSwap != nullptr;
}

}  // namespace overlay
