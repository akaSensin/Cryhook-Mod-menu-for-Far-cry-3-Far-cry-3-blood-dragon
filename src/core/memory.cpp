#include "memory.h"
#include <psapi.h>
#include <cstdlib>

namespace {
std::vector<int> ParseIdaPattern(const char* pat) {
    std::vector<int> bytes;
    const char* p = pat;
    while (*p) {
        if (*p == ' ') { ++p; continue; }
        if (*p == '?') {
            bytes.push_back(-1);
            if (*(p + 1) == '?') ++p;
            ++p;
        } else {
            char* end = nullptr;
            bytes.push_back(static_cast<int>(std::strtoul(p, &end, 16)));
            p = end;
        }
    }
    return bytes;
}
} // namespace

namespace Memory {
std::vector<uintptr_t> FindAllPatterns(HMODULE mod, const char* idaPattern) {
    std::vector<uintptr_t> results;
    if (!mod) return results;

    MODULEINFO mi{};
    if (!GetModuleInformation(GetCurrentProcess(), mod, &mi, sizeof(mi))) return results;

    auto pat = ParseIdaPattern(idaPattern);
    if (pat.empty()) return results;

    const auto* scan = reinterpret_cast<const uint8_t*>(mi.lpBaseOfDll);
    const size_t size = mi.SizeOfImage;
    const size_t plen = pat.size();

    for (size_t i = 0; i + plen <= size; ++i) {
        bool match = true;
        for (size_t j = 0; j < plen; ++j) {
            if (pat[j] != -1 && scan[i + j] != static_cast<uint8_t>(pat[j])) {
                match = false;
                break;
            }
        }
        if (match) {
            results.push_back(reinterpret_cast<uintptr_t>(scan + i));
        }
    }
    return results;
}

uintptr_t FindPattern(HMODULE mod, const char* idaPattern) {
    auto all = FindAllPatterns(mod, idaPattern);
    return all.empty() ? 0 : all[0];
}

uintptr_t FollowRel32(uintptr_t callAddr) {
    if (!callAddr) return 0;
    int32_t rel = *reinterpret_cast<const int32_t*>(callAddr + 1);
    return callAddr + 5 + rel;
}

bool PatchBytes(uintptr_t addr, const uint8_t* data, size_t len) {
    DWORD oldProt = 0;
    if (!VirtualProtect(reinterpret_cast<void*>(addr), len, PAGE_EXECUTE_READWRITE, &oldProt)) return false;
    memcpy(reinterpret_cast<void*>(addr), data, len);
    VirtualProtect(reinterpret_cast<void*>(addr), len, oldProt, &oldProt);
    return true;
}
} // namespace Memory
