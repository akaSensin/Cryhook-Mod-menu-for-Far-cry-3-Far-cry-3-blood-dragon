#pragma once
#include <windows.h>
#include <string>
#include <vector>

namespace Logger {
void Init(HMODULE selfModule);
void Shutdown();

void Info(const char* fmt, ...);
void Warn(const char* fmt, ...);
void Error(const char* fmt, ...);

std::vector<std::string> GetRecentLines();
std::wstring GetLogPath();
} // namespace Logger
