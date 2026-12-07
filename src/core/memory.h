#pragma once
#include <windows.h>
#include <cstdint>
#include <vector>

namespace Memory {
uintptr_t FindPattern(HMODULE mod, const char* idaPattern);
std::vector<uintptr_t> FindAllPatterns(HMODULE mod, const char* idaPattern);
uintptr_t FollowRel32(uintptr_t callAddr);
bool PatchBytes(uintptr_t addr, const uint8_t* data, size_t len);
} // namespace Memory
