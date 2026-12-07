#include "logger.h"
#include <cstdarg>
#include <cstdio>
#include <mutex>

namespace {
std::mutex g_logMutex;
FILE* g_logFile = nullptr;
std::wstring g_logPath;
std::vector<std::string> g_recentLines;
constexpr size_t kMaxRecentLines = 250;

void WriteFormatted(const char* level, const char* fmt, va_list args) {
    std::lock_guard<std::mutex> lock(g_logMutex);

    SYSTEMTIME st{};
    GetLocalTime(&st);

    char msgBuf[2048]{};
    vsnprintf(msgBuf, sizeof(msgBuf), fmt, args);

    char lineBuf[2304]{};
    snprintf(lineBuf, sizeof(lineBuf), "[%04d-%02d-%02d %02d:%02d:%02d.%03d] [%s] %s",
             st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond, st.wMilliseconds,
             level, msgBuf);

    if (g_logFile) {
        fprintf(g_logFile, "%s\n", lineBuf);
        fflush(g_logFile);
    }

    if (g_recentLines.size() >= kMaxRecentLines) {
        g_recentLines.erase(g_recentLines.begin());
    }
    g_recentLines.emplace_back(lineBuf);
}
} // namespace

namespace Logger {
void Init(HMODULE selfModule) {
    std::lock_guard<std::mutex> lock(g_logMutex);
    wchar_t modPath[MAX_PATH]{};
    GetModuleFileNameW(selfModule, modPath, MAX_PATH);
    std::wstring dir(modPath);
    size_t slash = dir.find_last_of(L"\\/");
    if (slash != std::wstring::npos) {
        dir = dir.substr(0, slash + 1);
    }
    g_logPath = dir + L"fc3_mod_menu.log";
    g_logFile = _wfopen(g_logPath.c_str(), L"w");

    if (g_logFile) {
        wchar_t exePath[MAX_PATH]{};
        GetModuleFileNameW(nullptr, exePath, MAX_PATH);
        fprintf(g_logFile, "=== CryHook (Far Cry 3 & Blood Dragon) Log ===\n");
        fprintf(g_logFile, "Executable: %ls\n", exePath);
        fprintf(g_logFile, "Author: Made by sensin or akasensin on GitHub\n");
        fprintf(g_logFile, "========================================\n");
        fflush(g_logFile);
    }
}

void Shutdown() {
    std::lock_guard<std::mutex> lock(g_logMutex);
    if (g_logFile) {
        fprintf(g_logFile, "=== Log Closed Cleanly ===\n");
        fclose(g_logFile);
        g_logFile = nullptr;
    }
}

void Info(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteFormatted("INFO", fmt, args);
    va_end(args);
}

void Warn(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteFormatted("WARN", fmt, args);
    va_end(args);
}

void Error(const char* fmt, ...) {
    va_list args;
    va_start(args, fmt);
    WriteFormatted("ERROR", fmt, args);
    va_end(args);
}

std::vector<std::string> GetRecentLines() {
    std::lock_guard<std::mutex> lock(g_logMutex);
    return g_recentLines;
}

std::wstring GetLogPath() {
    std::lock_guard<std::mutex> lock(g_logMutex);
    return g_logPath;
}
} // namespace Logger
