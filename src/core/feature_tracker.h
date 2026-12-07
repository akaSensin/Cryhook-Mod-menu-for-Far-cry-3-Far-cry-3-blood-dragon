#pragma once
#include <windows.h>
#include <string>
#include <vector>

enum class FeatureStatus {
    Untested = 0,
    Worked = 1,
    Broken = 2
};

struct TrackedFeature {
    std::string category;
    std::string name;
    std::string lastDetail;
    std::string timestamp;
    FeatureStatus status = FeatureStatus::Untested;
};

namespace FeatureTracker {
void Init(HMODULE selfModule);
void Record(const char* category, const char* name, const char* detail = "");
void SetStatus(size_t index, FeatureStatus status);
void SaveReport();
std::vector<TrackedFeature> GetAll();
std::wstring GetReportPath();
} // namespace FeatureTracker
