#include "Esp.h"

#include <cstdio>

namespace {
Color healthColor(float h) {
    if (h < 0.f) return {200, 200, 200, 255};
    if (h <= 25.f) return {255, 60, 60, 255};
    if (h <= 60.f) return {250, 200, 60, 255};
    return {80, 220, 120, 255};
}
}  // namespace

std::vector<DrawCmd> buildDrawList(const Frame& frame, const Settings& st) {
    std::vector<DrawCmd> out;
    if (!st.espPlayers) return out;
    out.reserve(frame.players.size() * 2);
    for (const auto& p : frame.players) {
        if (p.isLocal || !p.onScreen) continue;
        const Color col = healthColor(p.health);
        out.push_back({DrawCmd::Type::Box, p.screen, 28.0f, col, {}});
        if (st.showHealth && p.health >= 0.f) {
            char buf[32];
            std::snprintf(buf, sizeof buf, "%.0f HP", p.health);
            out.push_back({DrawCmd::Type::Text, {p.screen.x - 20.0f, p.screen.y - 40.0f}, 0.0f, col, buf});
        }
    }
    return out;
}
