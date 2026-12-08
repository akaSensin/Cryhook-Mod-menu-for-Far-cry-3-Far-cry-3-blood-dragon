#pragma once
#include <windows.h>
#include <cstdint>
#include <string>
#include <vector>

struct Vec3 {
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
};

struct WeaponPreset {
    const char* displayName;
    const char* internalId;
    const char* exactArchetype;
    const char* category;
    bool supportsSuppressor;
    bool supportsOptic;
    bool supportsExtMag;
};

struct ModState {
    // Player
    bool godMode = false;
    bool hiddenFromEnemies = false;
    bool unlimitedAmmo = false; // guns + grenades + molotovs + arrows + c4
    bool unlimitedReliability = false;
    bool infiniteMoneyFreeze = false;
    bool infiniteOxygen = false;
    bool fireImmunity = false;
    bool alwaysSlide = false;
    bool noClip = false;

    // Weapons & Mods
    bool oneHitKillArrows = false;
    bool unlockAllShop = false;
    bool replaceHeldWeapon = true;
    int selectedWeaponIdx = 0;
    bool modSuppressor = true;
    bool modOptic = true;
    bool modExtMag = true;
    float fpCamOffset[3] = {0.0f, 0.0f, 0.0f};
    float wepCamOffset[3] = {0.0f, 0.0f, 0.0f};

    // Camera & FOV
    bool overrideFov = false;

    // Photo Mode
    bool photoMode = false;
    bool photoInitCaptured = false;
    bool hudHidden = false;
    bool hideTagIcons = false;
    bool captureRequested = false;
    int capturePhase = 0; // 0=idle, 1..4=wait frames with HUD/UI hidden, 5=capture
    float photoYaw = 0.0f;
    float photoPitch = 0.0f;
    Vec3 photoPos{0.0f, 0.0f, 0.0f};
    Vec3 liveCamPos{0.0f, 0.0f, 0.0f};

    // Map / Radar & Teleport
    bool alwaysHighlightEnemies = false; // tagging_forced
    bool hasMapMarker = false;
    Vec3 mapMarkerPos{0.0f, 0.0f, 0.0f};
    bool hasPrevTeleportPos = false;
    Vec3 prevTeleportPos{0.0f, 0.0f, 0.0f};

    // Time & Weather
    float timeOfDay = 12.0f;
    bool lockTime = false;
    int cloudPreset = 0; // 0=clear, 1=medium, 2=dense, 3=cumulonimbus
    bool stormActive = false;
    float stormFactor = 0.0f;
    float windForce = 10.0f;
    float windDir = 0.0f;
    bool disableRain = false;
    float fogDensity = -1.0f; // <0 default
    float sunYaw = 0.0f;

    // World & Graphics
    bool disableDOF = false;
    bool disableMotionBlur = false;
    bool disableSSAO = false;
    bool showFPS = false;

    // Status
    bool isDx11 = false;
    bool isBloodDragon = false;
    bool consoleReady = false;
    bool luaReady = false;
    bool cameraHookReady = false;
    std::string statusBanner;
};

namespace FC3Engine {
bool Init(HMODULE engineMod, bool isDx11);
void Shutdown();
void TickOnRenderThread();

ModState& State();
const std::vector<WeaponPreset>& GetWeaponCatalog();

void ExecConsole(const std::string& cmd);
void ExecLua(const std::string& code);

// Direct engine helpers
void ApplyHudVisibility(bool visible);
void SetHiddenFromEnemies(bool enable);
void ToggleNoClip(bool enable);

// High-level actions
void AddMoney(int amount);
void AddXP(int amount);
void AddSkillPoints(int points);
void GiveMedkits(int count);
void GiveArmor(float amount);
void RefillAllAmmoAndGadgets();
void UnlockAllSkillsAndCrafting();
void UnlockAllWeaponsAndSlots();
void EquipSelectedWeaponWithMods();
void EquipBestLoadout();
void TeleportToMapMarker();
void TeleportToCoords(float x, float y, float z);
void TeleportBack();
void ApplyTimeOfDay(float hour, bool lock);
void ApplyWeather();
void ResetWeatherToNatural();
void TogglePhotoMode(bool enable);
void RequestScreenshotCapture();
} // namespace FC3Engine
