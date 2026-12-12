#pragma once
#include <cmath>
#include <cstdint>

// Roblox: right-handed, Y up, in studs. Camera:WorldToScreenPoint returns pixels with the
// origin at the top-left already, and a visibility bool for "in front of camera".
struct Vec2 { float x{}, y{}; };
struct Vec3 { float x{}, y{}, z{}; };

constexpr float kMaxWorldAbs = 1.0e7f;  // assumption: sanity bound in studs, not a game value

inline bool finite3(const Vec3& v) { return std::isfinite(v.x) && std::isfinite(v.y) && std::isfinite(v.z); }
inline bool plausibleWorld(const Vec3& v) {
    return finite3(v) && std::fabs(v.x) < kMaxWorldAbs && std::fabs(v.y) < kMaxWorldAbs && std::fabs(v.z) < kMaxWorldAbs;
}
