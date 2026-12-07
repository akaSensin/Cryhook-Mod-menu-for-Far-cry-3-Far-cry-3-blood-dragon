#pragma once
#include <windows.h>

namespace RenderHook {
bool Init(bool isDx11);
void Shutdown();
bool IsMenuOpen();
void SetMenuOpen(bool open);
} // namespace RenderHook
