#pragma once
#include <chrono>
#include <cstdint>
#include <mutex>
#include <optional>
#include <string>
#include <vector>

#include "Config.h"
#include "Math.h"
#include "Memory.h"

struct PlayerSnap {
    Vec3 world;
    Vec2 screen;       // overlay space (top-left origin), already what Roblox's projection returns
    bool onScreen{};    // Roblox's WorldToScreenPoint reports visibility directly, no manual z-check needed
    float health{-1.f}; // -1 = not read
    bool isLocal{};
};

struct InputState {
    bool valid{};
    Vec2 pos{};
    bool down{};
};

struct Frame {
    std::vector<PlayerSnap> players;
    InputState input;
    std::chrono::steady_clock::time_point taken{};
};

// Main thread only (call from the frame hook). Returns false on any failed step.
bool captureFrame(const mem::Module& m, const cfg::Offsets& c, Frame& out);

class FrameStore {
public:
    void publish(Frame&& f);
    std::optional<Frame> latest(std::chrono::milliseconds maxAge) const;
private:
    mutable std::mutex mu_;
    Frame frame_;
    bool has_{};
};
