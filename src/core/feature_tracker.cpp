#include "feature_tracker.h"
#include "logger.h"
#include <cstdio>
#include <fstream>
#include <mutex>

namespace {
std::mutex g_ftMutex;
std::vector<TrackedFeature> g_features;
std::wstring g_reportPath;

const char* StatusStr(FeatureStatus st) {
    switch (st) {
        case FeatureStatus::Worked: return "WORKED";
        case FeatureStatus::Broken: return "BROKEN";
        default: return "UNTESTED";
    }
}

std::string CurrentTimeStr() {
    SYSTEMTIME st{};
    GetLocalTime(&st);
    char buf[32]{};
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d", st.wHour, st.wMinute, st.wSecond);
    return buf;
}

void SaveReportUnlocked() {
    if (g_reportPath.empty()) return;
    std::ofstream out(g_reportPath, std::ios::trunc);
    if (!out.is_open()) return;

    wchar_t exePath[MAX_PATH]{};
    GetModuleFileNameW(nullptr, exePath, MAX_PATH);
    char exeUtf8[MAX_PATH * 2]{};
    WideCharToMultiByte(CP_UTF8, 0, exePath, -1, exeUtf8, sizeof(exeUtf8), nullptr, nullptr);

    out << "=== Far Cry 3 Mod Menu - Feature Diagnostic Report ===\n";
    out << "Executable: " << exeUtf8 << "\n";
    out << "Author: Made by sensin or akasensin on GitHub\n";
    out << "Instructions: Send this file + fc3_mod_menu.log when reporting bugs.\n";
    out << "======================================================\n\n";

    for (size_t i = 0; i < g_features.size(); ++i) {
        const auto& f = g_features[i];
        out << "[" << f.timestamp << "] [" << StatusStr(f.status) << "] "
            << f.category << " -> " << f.name;
        if (!f.lastDetail.empty()) out << " (" << f.lastDetail << ")";
        out << "\n";
    }
}
} // namespace

namespace FeatureTracker {
void Init(HMODULE selfModule) {
    std::lock_guard<std::mutex> lock(g_ftMutex);
    wchar_t modPath[MAX_PATH]{};
    GetModuleFileNameW(selfModule, modPath, MAX_PATH);
    std::wstring dir(modPath);
    size_t slash = dir.find_last_of(L"\\/");
    if (slash != std::wstring::npos) dir = dir.substr(0, slash + 1);
    g_reportPath = dir + L"fc3_feature_report.txt";
    SaveReportUnlocked();
}

void Record(const char* category, const char* name, const char* detail) {
    std::lock_guard<std::mutex> lock(g_ftMutex);
    std::string ts = CurrentTimeStr();
    for (auto& f : g_features) {
        if (f.category == category && f.name == name) {
            f.lastDetail = detail ? detail : "";
            f.timestamp = ts;
            SaveReportUnlocked();
            Logger::Info("[Feature] %s -> %s (%s)", category, name, f.lastDetail.c_str());
            return;
        }
    }
    TrackedFeature tf;
    tf.category = category;
    tf.name = name;
    tf.lastDetail = detail ? detail : "";
    tf.timestamp = ts;
    g_features.push_back(std::move(tf));
    SaveReportUnlocked();
    Logger::Info("[Feature] %s -> %s (%s)", category, name, detail ? detail : "");
}

void SetStatus(size_t index, FeatureStatus status) {
    std::lock_guard<std::mutex> lock(g_ftMutex);
    if (index < g_features.size()) {
        g_features[index].status = status;
        SaveReportUnlocked();
        Logger::Info("[FeatureStatus] %s -> %s = %s",
                     g_features[index].category.c_str(),
                     g_features[index].name.c_str(),
                     StatusStr(status));
    }
}

void SaveReport() {
    std::lock_guard<std::mutex> lock(g_ftMutex);
    SaveReportUnlocked();
}

std::vector<TrackedFeature> GetAll() {
    std::lock_guard<std::mutex> lock(g_ftMutex);
    return g_features;
}

std::wstring GetReportPath() {
    std::lock_guard<std::mutex> lock(g_ftMutex);
    return g_reportPath;
}
} // namespace FeatureTracker
