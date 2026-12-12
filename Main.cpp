#include <android/log.h>
#include <dobby.h>

#include <atomic>
#include <chrono>
#include <thread>

#include "Config.h"
#include "Overlay.h"
#include "Snapshot.h"

#define TAG "RobloxModMenu"
#define LOGI(...) __android_log_print(ANDROID_LOG_INFO, TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, TAG, __VA_ARGS__)

namespace {

using FrameHookFn = void (*)(void* self, const void* method);

FrameHookFn g_origFrameHook = nullptr;
std::atomic<bool> g_enabled{false};
mem::Module g_module;
FrameStore g_store;
std::chrono::steady_clock::time_point g_lastCapture;

void hkFrame(void* self, const void* method) {
    g_origFrameHook(self, method);
    if (!g_enabled.load(std::memory_order_acquire)) return;
    const auto now = std::chrono::steady_clock::now();
    if (now - g_lastCapture < std::chrono::milliseconds(8)) return;
    g_lastCapture = now;
    Frame f;
    if (captureFrame(g_module, cfg::offsets(), f)) g_store.publish(std::move(f));
}

// Hooks are never removed and the library is never unloaded: they may still be reachable
// from game threads and quiescence cannot be proven. The thunk always forwards to the original.
void run() {
    std::optional<mem::Module> m;
    for (int i = 0; i < 240 && !(m = mem::findModule(cfg::kModuleName)); ++i)
        std::this_thread::sleep_for(std::chrono::milliseconds(250));
    if (!m) { LOGE("%s never loaded", std::string(cfg::kModuleName).c_str()); return; }

    if (m->buildId != cfg::kExpectedBuildId) {
        LOGE("build id mismatch: got %s, expected %s", m->buildId.c_str(), std::string(cfg::kExpectedBuildId).c_str());
        overlay::install(nullptr, {"module build id mismatch - config is for another build"});
        return;
    }
    g_module = *m;
    LOGI("module ok: base=%p size=%zu", reinterpret_cast<void*>(m->base), m->size);

    auto missing = cfg::missing(cfg::offsets());
    if (!missing.empty()) {
        for (const auto& n : missing) LOGE("config unset: %s", n.c_str());
        if (!overlay::install(nullptr, missing)) LOGE("overlay hook failed");
        return;
    }

    const auto rva = *cfg::offsets().frameHookRva.v;
    if (rva >= m->size) { LOGE("frameHookRva outside image"); overlay::install(nullptr, {"frameHookRva outside image"}); return; }
    if (DobbyHook(reinterpret_cast<void*>(m->base + rva), reinterpret_cast<void*>(hkFrame),
                  reinterpret_cast<void**>(&g_origFrameHook)) != 0 || !g_origFrameHook) {
        LOGE("frame hook failed");
        overlay::install(nullptr, {"frame hook failed"});
        return;
    }
    if (!overlay::install(&g_store, {})) { LOGE("overlay hook failed; capture stays disabled"); return; }
    g_enabled.store(true, std::memory_order_release);
    LOGI("mod menu active");
}

}  // namespace

__attribute__((constructor)) static void onLoad() { std::thread(run).detach(); }
