#pragma once
#include <cstddef>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>

namespace mem {

struct Module {
    std::uintptr_t base{};
    std::size_t size{};       // highest PT_LOAD end, i.e. mapped image size
    std::string buildId;      // lowercase hex of NT_GNU_BUILD_ID, empty if absent
};

std::optional<Module> findModule(std::string_view soname);

// Fault-safe copy from this process. Partial read = failure.
bool readRaw(std::uintptr_t addr, void* out, std::size_t n);

template <class T>
std::optional<T> read(std::uintptr_t addr) {
    T v{};
    if (!readRaw(addr, &v, sizeof(T))) return std::nullopt;
    return v;
}

bool plausiblePtr(std::uintptr_t p);

}  // namespace mem
