#include "Snapshot.h"

#include <algorithm>
#include <cmath>

namespace {

constexpr std::size_t kMaxChildren = 4096;  // assumption: sanity cap, not a game value

std::optional<std::uintptr_t> readPtr(std::uintptr_t addr) {
    auto v = mem::read<std::uintptr_t>(addr);
    if (!v || !mem::plausiblePtr(*v)) return std::nullopt;
    return *v;
}

bool inImage(const mem::Module& m, std::uint64_t rva) { return rva < m.size; }

// Signature only: the real container layout (array vs. linked structure, element stride)
// is unknown until workspaceChildrenOffset/childEntryStride are filled from a live dump.
using WorldToScreenFn = bool (*)(void* camera, Vec3 world, Vec2* outScreen, const void* method);

}  // namespace

bool captureFrame(const mem::Module& m, const cfg::Offsets& c, Frame& out) {
    out.players.clear();
    out.taken = std::chrono::steady_clock::now();
    if (!cfg::missing(c).empty()) return false;

    for (auto rva : {*c.dataModelPtrRva.v, *c.cameraWorldToScreenRva.v, *c.localPlayerPtrRva.v})
        if (!inImage(m, rva)) return false;

    const auto worldToScreen = reinterpret_cast<WorldToScreenFn>(m.base + *c.cameraWorldToScreenRva.v);

    const auto dataModel = readPtr(m.base + *c.dataModelPtrRva.v);
    if (!dataModel) return true;  // engine not fully up yet
    const auto workspace = readPtr(*dataModel + *c.dataModelWorkspaceOffset.v);
    if (!workspace) return true;
    const auto camera = readPtr(*workspace + *c.currentCameraOffset.v);
    if (!camera) return true;  // not rendering a 3D view yet (e.g. on a menu screen)

    const auto localPlayer = readPtr(m.base + *c.localPlayerPtrRva.v).value_or(0);

    const auto childrenBase = readPtr(*workspace + *c.workspaceChildrenOffset.v);
    if (!childrenBase) return true;
    const auto countOpt = mem::read<std::uint32_t>(*childrenBase);  // placeholder: count field location is unconfirmed
    if (!countOpt) return false;
    const auto count = std::min<std::uint64_t>(*countOpt, kMaxChildren);

    for (std::uint64_t i = 0; i < count; ++i) {
        const auto child = readPtr(*childrenBase + i * *c.childEntryStride.v);
        if (!child) continue;
        // Filtering by ClassName (e.g. == "Model" and has a Humanoid) happens here once
        // instanceClassNameOffset is confirmed; left as a gated no-op until then.
        const auto part = readPtr(*child + *c.modelPrimaryPartOffset.v);
        if (!part) continue;
        const auto world = mem::read<Vec3>(*part + *c.partCFrameOffset.v);
        if (!world || !plausibleWorld(*world)) continue;

        const auto humanoid = readPtr(*child + *c.humanoidOffset.v);
        float health = -1.f;
        if (humanoid) {
            if (auto h = mem::read<float>(*humanoid + *c.humanoidHealthOffset.v); h && std::isfinite(*h)) health = *h;
        }

        Vec2 sp{};
        if (!worldToScreen(reinterpret_cast<void*>(*camera), *world, &sp, nullptr)) continue;

        PlayerSnap s;
        s.world = *world;
        s.screen = sp;
        s.onScreen = true;
        s.health = health;
        s.isLocal = (localPlayer != 0 && *child == localPlayer);
        out.players.push_back(s);
    }
    return true;
}

void FrameStore::publish(Frame&& f) {
    std::scoped_lock lk(mu_);
    frame_ = std::move(f);
    has_ = true;
}

std::optional<Frame> FrameStore::latest(std::chrono::milliseconds maxAge) const {
    std::scoped_lock lk(mu_);
    if (!has_) return std::nullopt;
    if (std::chrono::steady_clock::now() - frame_.taken > maxAge) return std::nullopt;
    return frame_;
}
