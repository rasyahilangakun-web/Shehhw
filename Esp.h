#pragma once
#include <cstdint>
#include <string>
#include <vector>

#include "Snapshot.h"

struct Color { std::uint8_t r, g, b, a; };

struct Settings {
    bool espPlayers{true};
    bool showHealth{true};
};

struct DrawCmd {
    enum class Type { Box, Text } type;
    Vec2 pos;
    float size{};
    Color color{};
    std::string text;
};

// Pure: no game access, no ImGui.
std::vector<DrawCmd> buildDrawList(const Frame& frame, const Settings& settings);
