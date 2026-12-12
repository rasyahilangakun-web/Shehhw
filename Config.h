#pragma once
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

// Every build-dependent value lives here. An unset value is std::nullopt, never 0.
// libroblox.so has no exported symbols and no public SDK dumper (unlike IL2CPP games),
// so every entry below must come from YOU disassembling THIS exact binary in IDA/Ghidra/
// Binary Ninja, then confirming the live address in ReClass.NET against this BuildID.
namespace cfg {

inline constexpr std::string_view kModuleName = "libroblox.so";
// Source: ELF note of the libroblox.so inside Roblox_2_748_1527.apks (arm64-v8a).
inline constexpr std::string_view kExpectedBuildId = "c9b85f90f6882869f1f855110f89d3bcc33d6a48";

enum class Kind { Rva, StructOffset, Count };

template <class T>
struct Item {
    std::optional<T> v;
    Kind kind;
    const char* name;
    const char* recipe;
};

struct Offsets {
    // --- root of the live object tree ---
    // RBX::DataModel is a real, demangled C++ type in this binary (RTTI strings confirm it:
    // "%s must be called within a valid DataModel" and friends), but its global/singleton
    // pointer has no exported symbol. Find it the way public Roblox executor writeups do:
    // string-xref "DataModel::DataModel" or a method like DataModel::GetService, then walk
    // up to find the single static/global that holds the current instance.
    Item<std::uint64_t> dataModelPtrRva{{}, Kind::Rva, "dataModelPtrRva",
        "xref the DataModel ctor or a DataModel method, find the global/static pointer that caches the current instance"};
    Item<std::uint64_t> dataModelWorkspaceOffset{{}, Kind::StructOffset, "dataModelWorkspaceOffset",
        "field offset of the Workspace child/service pointer on DataModel - diff two instances in ReClass, or follow GetService(\"Workspace\")"};

    // --- Workspace -> players ---
    Item<std::uint64_t> workspaceChildrenOffset{{}, Kind::StructOffset, "workspaceChildrenOffset",
        "offset of the Instance children array/list on Workspace; Roblox Instances use an internal children container, confirm its layout in ReClass"};
    Item<std::uint32_t> childEntryStride{{}, Kind::Count, "childEntryStride",
        "bytes per entry in that children container; confirm from the container's element type"};
    Item<std::uint64_t> instanceClassNameOffset{{}, Kind::StructOffset, "instanceClassNameOffset",
        "offset to the Instance's ClassName/ClassDescriptor pointer, used to filter for \"Player\" or \"Model\" entries"};

    // --- per-character ---
    Item<std::uint64_t> modelPrimaryPartOffset{{}, Kind::StructOffset, "modelPrimaryPartOffset",
        "offset of the character Model's root BasePart (HumanoidRootPart) pointer"};
    Item<std::uint64_t> partCFrameOffset{{}, Kind::StructOffset, "partCFrameOffset",
        "offset of the BasePart's CFrame (3x3 rotation + position, 12 floats) on its physics/render data"};
    Item<std::uint64_t> humanoidOffset{{}, Kind::StructOffset, "humanoidOffset",
        "offset of the Humanoid instance pointer reachable from the character Model"};
    Item<std::uint64_t> humanoidHealthOffset{{}, Kind::StructOffset, "humanoidHealthOffset",
        "offset of Humanoid.Health (float) - xref the \"Humanoid time\" or Health-related strings to locate the class layout"};
    Item<std::uint64_t> humanoidTeamColorOffset{{}, Kind::StructOffset, "humanoidTeamColorOffset",
        "unset = no team-based coloring; offset of the player's TeamColor if this game uses Teams"};

    // --- camera & projection ---
    Item<std::uint64_t> currentCameraOffset{{}, Kind::StructOffset, "currentCameraOffset",
        "offset of Workspace.CurrentCamera pointer"};
    Item<std::uint64_t> cameraWorldToScreenRva{{}, Kind::Rva, "cameraWorldToScreenRva",
        "RVA of Camera::WorldToScreenPoint / WorldToViewportPoint - xref call sites from any UI code that projects 3D to 2D"};

    // --- local player (to exclude from ESP) ---
    Item<std::uint64_t> localPlayerPtrRva{{}, Kind::Rva, "localPlayerPtrRva",
        "global/static pointer to Players.LocalPlayer, same technique as dataModelPtrRva"};

    // --- frame hook ---
    Item<std::uint64_t> frameHookRva{{}, Kind::Rva, "frameHookRva",
        "RVA of a function that runs exactly once per rendered frame on the main thread (e.g. the RenderStepped dispatch or the render-loop tick)"};
};

inline Offsets& offsets() { static Offsets o; return o; }

inline std::vector<std::string> missing(const Offsets& o) {
    std::vector<std::string> m;
    auto need = [&](const auto& it) { if (!it.v) m.emplace_back(it.name); };
    need(o.dataModelPtrRva); need(o.dataModelWorkspaceOffset);
    need(o.workspaceChildrenOffset); need(o.childEntryStride); need(o.instanceClassNameOffset);
    need(o.modelPrimaryPartOffset); need(o.partCFrameOffset); need(o.humanoidOffset); need(o.humanoidHealthOffset);
    need(o.currentCameraOffset); need(o.cameraWorldToScreenRva);
    need(o.localPlayerPtrRva); need(o.frameHookRva);
    return m;
}

}  // namespace cfg
