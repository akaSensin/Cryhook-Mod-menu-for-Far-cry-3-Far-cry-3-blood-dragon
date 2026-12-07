#pragma once
#include <windows.h>
#include <string>

struct ModConfig {
    // Hotkeys (Virtual-Key codes stored internally, human-readable names in INI)
    int keyToggleMenu = VK_INSERT;
    int keyNoClip = VK_F7;
    int keyPhotoMode = VK_F8;
    int keyPhotoCapture = VK_F9;
    int keyTeleportMarker = VK_F10;

    // Photo Mode movement keys
    int keyPhotoForward = 'W';
    int keyPhotoBackward = 'S';
    int keyPhotoLeft = 'A';
    int keyPhotoRight = 'D';
    int keyPhotoUp = VK_SPACE;
    int keyPhotoDown = 'C';

    // FOV defaults
    float fovOverride = 90.0f;
    float photoFov = 75.0f;
    float photoSpeed = 12.0f;

    // Screenshot folder (relative to bin\, i.e. ..\Screenshots -> Far Cry 3\Screenshots)
    std::string screenshotSubdir = "..\\Screenshots";

    // UI language: en, ar, es, ru, pt, nl
    std::string language = "en";
};

namespace Config {
void Init(HMODULE selfModule);
void Save();
ModConfig& Get();

int ParseKeyName(const std::string& name, int fallbackVk);
std::string GetKeyName(int vk);
std::wstring GetGameScreenshotDir();
} // namespace Config
