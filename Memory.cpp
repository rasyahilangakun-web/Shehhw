#include "Memory.h"

#include <elf.h>
#include <fcntl.h>
#include <link.h>
#include <unistd.h>

#include <algorithm>
#include <cerrno>
#include <cstring>

namespace mem {
namespace {

struct Pipe {
    int r{-1}, w{-1};
    Pipe() {
        int f[2];
        if (pipe2(f, O_NONBLOCK | O_CLOEXEC) == 0) { r = f[0]; w = f[1]; }
    }
    ~Pipe() {
        if (r >= 0) close(r);
        if (w >= 0) close(w);
    }
    void drain() const {
        char buf[512];
        while (read(r, buf, sizeof buf) > 0) {}
    }
};

struct Search {
    std::string_view name;
    std::optional<Module> found;
};

std::string hex(const std::uint8_t* p, std::size_t n) {
    static constexpr char d[] = "0123456789abcdef";
    std::string s;
    for (std::size_t i = 0; i < n; ++i) { s += d[p[i] >> 4]; s += d[p[i] & 15]; }
    return s;
}

int onModule(dl_phdr_info* info, std::size_t, void* user) {
    auto* s = static_cast<Search*>(user);
    if (!info->dlpi_name) return 0;
    std::string_view n = info->dlpi_name;
    if (n.size() < s->name.size() || n.substr(n.size() - s->name.size()) != s->name) return 0;
    if (n.size() > s->name.size() && n[n.size() - s->name.size() - 1] != '/') return 0;

    Module m;
    m.base = info->dlpi_addr;
    std::uintptr_t end = 0;
    for (int i = 0; i < info->dlpi_phnum; ++i) {
        const ElfW(Phdr)& ph = info->dlpi_phdr[i];
        if (ph.p_type == PT_LOAD) end = std::max<std::uintptr_t>(end, ph.p_vaddr + ph.p_memsz);
        if (ph.p_type == PT_NOTE) {
            auto cur = m.base + ph.p_vaddr;
            const auto stop = cur + ph.p_memsz;
            while (cur + sizeof(ElfW(Nhdr)) <= stop) {
                const auto* nh = reinterpret_cast<const ElfW(Nhdr)*>(cur);
                const auto nameLen = (nh->n_namesz + 3u) & ~3u;
                const auto descLen = (nh->n_descsz + 3u) & ~3u;
                const auto desc = cur + sizeof(ElfW(Nhdr)) + nameLen;
                if (desc + descLen > stop) break;
                if (nh->n_type == NT_GNU_BUILD_ID)
                    m.buildId = hex(reinterpret_cast<const std::uint8_t*>(desc), nh->n_descsz);
                cur = desc + descLen;
            }
        }
    }
    m.size = end;
    s->found = std::move(m);
    return 1;
}

}  // namespace

std::optional<Module> findModule(std::string_view soname) {
    Search s{soname, std::nullopt};
    dl_iterate_phdr(onModule, &s);
    return s.found;
}

bool readRaw(std::uintptr_t addr, void* out, std::size_t n) {
    thread_local Pipe p;
    if (p.w < 0 || n == 0 || n > 4096 || addr == 0) return false;
    const ssize_t w = write(p.w, reinterpret_cast<const void*>(addr), n);
    if (w != static_cast<ssize_t>(n)) { p.drain(); return false; }
    return read(p.r, out, n) == static_cast<ssize_t>(n);
}

bool plausiblePtr(std::uintptr_t p) {
    return p >= 0x10000 && (p & 7) == 0 && p < (1ull << 48);
}

}  // namespace mem
