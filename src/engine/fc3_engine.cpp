#include "fc3_engine.h"
#include "../core/config.h"
#include "../core/feature_tracker.h"
#include "../core/logger.h"
#include "../core/memory.h"
#include "../render/render_hook.h"
#include "MinHook.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <mutex>
#include <queue>

namespace {
ModState g_state;
HMODULE g_engineMod = nullptr;

std::mutex g_cmdMutex;
std::queue<std::string> g_consoleQueue;
std::queue<std::string> g_luaQueue;

// Console execution + Dunia CString helper
struct FCString {
    void* ptr = nullptr;
};
using CStringAssign_t = void(__thiscall*)(FCString* self, const char* str, size_t len);
using ConsoleExec_t = void(__thiscall*)(void* pConsole, const FCString* cmdStr);
CStringAssign_t g_fnCStringAssign = nullptr;
ConsoleExec_t g_fnConsoleExec = nullptr;
void** g_ppConsole = nullptr;

// Direct CVar / engine pointers resolved via AOB
float* g_pFovOverride = nullptr;
uint8_t** g_ppZombieAIConfig = nullptr;

// Lua VM capture & execution
using LuaLoadString_t = int(__cdecl*)(void* L, const char* s);
using LuaPCall_t = int(__cdecl*)(void* L, int nargs, int nresults, int errfunc);
using LuaGetTop_t = int(__cdecl*)(void* L);
using LuaSetTop_t = void(__cdecl*)(void* L, int idx);
LuaLoadString_t oLuaLoadString = nullptr;
LuaLoadString_t g_fnLuaLoadString = nullptr;
LuaPCall_t g_fnLuaPCall = nullptr;
LuaGetTop_t g_fnLuaGetTop = nullptr;
LuaSetTop_t g_fnLuaSetTop = nullptr;
void* g_luaState = nullptr;
DWORD g_luaThreadId = 0;
DWORD g_camThreadId = 0;

void DrainQueuedCommandsAndMaintain(float dt);
void ExecuteLuaNow(const std::string& code);

// Camera ComputeMatrices(float* cam, float dt)
using ComputeMatrices_t = void(__cdecl*)(float* cam, float dt);
ComputeMatrices_t oComputeMatrices = nullptr;

// Map Marker hook: CShowPlayerMarkerEvent(bool show, float x, float y, float z)
using ShowPlayerMarker_t = void*(__thiscall*)(void* pThis, bool show, float x, float y, float z);
ShowPlayerMarker_t oShowPlayerMarker = nullptr;

void* __fastcall Hooked_ShowPlayerMarker(void* pThis, void*, bool show, float x, float y, float z) {
    if (show || (x != 0.0f && y != 0.0f)) {
        g_state.hasMapMarker = true;
        g_state.mapMarkerPos = {x, y, z};
        Logger::Info("Map marker captured: show=%d pos=(%.2f, %.2f, %.2f)", show ? 1 : 0, x, y, z);
    } else {
        g_state.hasMapMarker = false;
        Logger::Info("Map marker cleared");
    }
    return oShowPlayerMarker(pThis, show, x, y, z);
}

int __cdecl Hooked_LuaLoadString(void* L, const char* s) {
    static thread_local bool s_inHook = false;
    if (s_inHook) {
        return oLuaLoadString(L, s);
    }
    s_inHook = true;
    if (L) {
        g_luaThreadId = GetCurrentThreadId();
        if (g_luaState != L) {
            g_luaState = L;
            g_state.luaReady = (g_fnLuaLoadString != nullptr && g_fnLuaPCall != nullptr);
            Logger::Info("Captured gameplay lua_State* = 0x%p (TID=%lu)", L, g_luaThreadId);
        }
    }
    int res = oLuaLoadString(L, s);
    // Fallback: if ComputeMatrices runs on a different thread than Lua, drain queued commands here on Lua's thread
    if (L && g_camThreadId != 0 && g_camThreadId != g_luaThreadId) {
        DrainQueuedCommandsAndMaintain(0.0f);
    }
    s_inHook = false;
    return res;
}

void UpdatePhotoCameraInput(float* cam) {
    static DWORD lastMs = GetTickCount();
    static POINT lastMouse{};
    static bool hadMouse = false;

    DWORD now = GetTickCount();
    float realDt = (now - lastMs) / 1000.0f;
    lastMs = now;
    if (realDt > 0.1f) realDt = 0.1f;
    if (realDt < 0.001f) realDt = 0.008f;

    if (!g_state.photoInitCaptured) {
        g_state.photoPos = {cam[2], cam[3], cam[4]};
        float fx = cam[29], fy = cam[30], fz = cam[31];
        g_state.photoYaw = std::atan2(fy, fx);
        g_state.photoPitch = std::asin(std::clamp(fz, -0.99f, 0.99f));
        g_state.photoInitCaptured = true;
        hadMouse = false;
        Logger::Info("Photo Mode captured initial camera pos=(%.2f, %.2f, %.2f)",
                     g_state.photoPos.x, g_state.photoPos.y, g_state.photoPos.z);
    }

    const bool acceptInput = !RenderHook::IsMenuOpen();

    // Mouse look while Right Mouse Button is held (or Arrow keys for camera angle)
    if (acceptInput && (GetAsyncKeyState(VK_RBUTTON) & 0x8000)) {
        POINT cur{};
        GetCursorPos(&cur);
        if (hadMouse) {
            float dx = static_cast<float>(cur.x - lastMouse.x);
            float dy = static_cast<float>(cur.y - lastMouse.y);
            g_state.photoYaw -= dx * 0.0035f;
            g_state.photoPitch = std::clamp(g_state.photoPitch - dy * 0.0035f, -1.45f, 1.45f);
        }
        lastMouse = cur;
        hadMouse = true;
    } else {
        hadMouse = false;
    }

    if (acceptInput) {
        constexpr float kRotSpeed = 1.6f;
        if (GetAsyncKeyState(VK_LEFT) & 0x8000) g_state.photoYaw += kRotSpeed * realDt;
        if (GetAsyncKeyState(VK_RIGHT) & 0x8000) g_state.photoYaw -= kRotSpeed * realDt;
        if (GetAsyncKeyState(VK_UP) & 0x8000) g_state.photoPitch = std::clamp(g_state.photoPitch + kRotSpeed * realDt, -1.45f, 1.45f);
        if (GetAsyncKeyState(VK_DOWN) & 0x8000) g_state.photoPitch = std::clamp(g_state.photoPitch - kRotSpeed * realDt, -1.45f, 1.45f);
    }

    float cp = std::cos(g_state.photoPitch);
    float sp = std::sin(g_state.photoPitch);
    float cy = std::cos(g_state.photoYaw);
    float sy = std::sin(g_state.photoYaw);

    // Dunia Z-up basis: Forward, Right, Up
    float fx = cp * cy, fy = cp * sy, fz = sp;
    float rx = sy, ry = -cy, rz = 0.0f;
    float ux = ry * fz - rz * fy;
    float uy = rz * fx - rx * fz;
    float uz = rx * fy - ry * fx;

    if (acceptInput) {
        auto& cfg = Config::Get();
        float speed = cfg.photoSpeed * realDt;
        if (GetAsyncKeyState(VK_SHIFT) & 0x8000) speed *= 3.0f;
        if (GetAsyncKeyState(VK_CONTROL) & 0x8000) speed *= 0.25f;

        if (GetAsyncKeyState(cfg.keyPhotoForward) & 0x8000) {
            g_state.photoPos.x += fx * speed;
            g_state.photoPos.y += fy * speed;
            g_state.photoPos.z += fz * speed;
        }
        if (GetAsyncKeyState(cfg.keyPhotoBackward) & 0x8000) {
            g_state.photoPos.x -= fx * speed;
            g_state.photoPos.y -= fy * speed;
            g_state.photoPos.z -= fz * speed;
        }
        if (GetAsyncKeyState(cfg.keyPhotoRight) & 0x8000) {
            g_state.photoPos.x += rx * speed;
            g_state.photoPos.y += ry * speed;
        }
        if (GetAsyncKeyState(cfg.keyPhotoLeft) & 0x8000) {
            g_state.photoPos.x -= rx * speed;
            g_state.photoPos.y -= ry * speed;
        }
        auto isArrowKey = [](int vk) {
            return vk == VK_UP || vk == VK_DOWN || vk == VK_LEFT || vk == VK_RIGHT;
        };
        if (!isArrowKey(cfg.keyPhotoUp) && (GetAsyncKeyState(cfg.keyPhotoUp) & 0x8000)) {
            g_state.photoPos.z += speed;
        }
        if (!isArrowKey(cfg.keyPhotoDown) && (GetAsyncKeyState(cfg.keyPhotoDown) & 0x8000)) {
            g_state.photoPos.z -= speed;
        }
    }

    cam[2] = g_state.photoPos.x;
    cam[3] = g_state.photoPos.y;
    cam[4] = g_state.photoPos.z;

    cam[26] = rx; cam[27] = ry; cam[28] = rz;
    cam[29] = fx; cam[30] = fy; cam[31] = fz;
    cam[32] = ux; cam[33] = uy; cam[34] = uz;
}

// SEH-guarded low-level call wrappers (anti-crash protection + Lua stack hygiene)
static bool SafeCallLuaLoadAndRun(void* L, const char* code, int* outLoadRes, int* outCallRes) {
    if (!L || !g_fnLuaLoadString || !g_fnLuaPCall) return false;
    __try {
        int savedTop = g_fnLuaGetTop ? g_fnLuaGetTop(L) : -1;
        int lr = g_fnLuaLoadString(L, code);
        if (outLoadRes) *outLoadRes = lr;
        if (lr == 0) {
            int cr = g_fnLuaPCall(L, 0, 0, 0);
            if (outCallRes) *outCallRes = cr;
        }
        // Always restore Lua stack top so failed loads/calls never leak stack slots
        if (g_fnLuaSetTop && savedTop >= 0) {
            g_fnLuaSetTop(L, savedTop);
        }
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        g_luaState = nullptr;
        g_state.luaReady = false;
        return false;
    }
}

static bool SafeCallConsoleExec(void* pConsole, const char* str, size_t len) {
    __try {
        FCString fcStr{};
        g_fnCStringAssign(&fcStr, str, len);
        g_fnConsoleExec(pConsole, &fcStr);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

static void SafeComputeMatrices(float* cam, float dt) {
    __try {
        oComputeMatrices(cam, dt);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        Logger::Error("SEH exception caught in ComputeMatrices!");
    }
}

void __cdecl Hooked_ComputeMatrices(float* cam, float dt) {
    g_camThreadId = GetCurrentThreadId();
    // Run queued Lua/Console commands on the main simulation/Lua thread (never from DX11 Present!)
    if (g_luaThreadId == 0 || g_camThreadId == g_luaThreadId) {
        DrainQueuedCommandsAndMaintain(dt);
    }

    if (cam) {
        const bool freeCamActive = (g_state.photoMode || g_state.noClip);
        // Skip inverted reflection cameras (uz < 0) while keeping all upright main cameras
        const bool isUpright = (cam[34] >= -0.05f);
        if (isUpright) {
            if (freeCamActive) {
                UpdatePhotoCameraInput(cam);
                g_state.liveCamPos = {cam[2], cam[3], cam[4]};
            } else {
                g_state.liveCamPos = {cam[2], cam[3], cam[4]};
                if (g_state.fpCamOffset[0] != 0.0f || g_state.fpCamOffset[1] != 0.0f || g_state.fpCamOffset[2] != 0.0f) {
                    float rx = cam[26], ry = cam[27], rz = cam[28];
                    float fx = cam[29], fy = cam[30], fz = cam[31];
                    float ux = cam[32], uy = cam[33], uz = cam[34];

                    cam[2] += rx * g_state.fpCamOffset[0] + fx * g_state.fpCamOffset[1] + ux * g_state.fpCamOffset[2];
                    cam[3] += ry * g_state.fpCamOffset[0] + fy * g_state.fpCamOffset[1] + uy * g_state.fpCamOffset[2];
                    cam[4] += rz * g_state.fpCamOffset[0] + fz * g_state.fpCamOffset[1] + uz * g_state.fpCamOffset[2];
                }
            }
        }
    }
    SafeComputeMatrices(cam, dt);
}

// Verified weapon presets with real Far Cry 3 archetype paths where present in binary
const std::vector<WeaponPreset> g_weaponCatalog = {
    {"AK-47", "AK47", "weapons:FC3/AK47", "Assault Rifle", false, false, false},
    {"1911 (KW1911)", "KW1911", "weapons:FC3/KW1911", "Sidearm", true, true, true},
    {"6P9 (Silenced Pistol)", "6P9", "weapons:FC3/6P9", "Sidearm", true, true, true},
    {"Desert Eagle (D50)", "DesertEagle", "weapons:Secondary/DesertEagle", "Sidearm", false, true, true},
    {"Flamethrower (LPO-50)", "LPO50", "weapons:FC3/LPO50", "Special", false, false, false},
    {"Machete", "Machete", "weapons:FC3/Machete", "Melee", false, false, false},
    {"40mm Grenade Launcher", "40mmGrenade", "weapons:FC3/40mmGrenade", "Launcher", false, false, false},
    {"Proximity Mine", "ProximityMine", "weapons:FC3/ProximityMine", "Explosive", false, false, false},
    {"IED / C4", "IED", "Weapons:Secondary/IED", "Explosive", false, false, false},
    {"A2000", "A2000", "weapons:FC3/A2000", "SMG", true, true, true},
    {"MP5", "MP5", "weapons:FC3/MP5", "SMG", true, true, true},
    {"BZ19", "BZ19", "weapons:FC3/BZ19", "SMG", true, true, true},
    {"Vector .45 ACP (KSV)", "KSV", "weapons:FC3/KSV", "SMG", true, true, true},
    {"F1 (FAMAS)", "F1", "weapons:FC3/F1", "Assault Rifle", true, true, true},
    {"MS16 (MK16)", "MK16", "weapons:FC3/MK16", "Assault Rifle", true, true, true},
    {"P416 (AR160)", "AR160", "weapons:FC3/AR160", "Assault Rifle", true, true, true},
    {"Ace (A52)", "A52", "weapons:FC3/A52", "Assault Rifle", true, true, true},
    {"SPAS-12", "SPAS12", "weapons:FC3/SPAS12", "Shotgun", false, true, true},
    {"M133 (Hunter)", "Hunter", "weapons:FC3/Hunter", "Shotgun", false, true, true},
    {"PKM", "PKM", "weapons:FC3/PKM", "LMG", false, false, false},
    {"U100", "U100", "weapons:FC3/U100", "LMG", false, true, true},
    {"MKG", "MKG", "weapons:FC3/MKG", "LMG", false, true, true},
    {"M-700 (R700)", "R700", "weapons:FC3/R700", "Sniper", true, true, true},
    {"SVD", "SVD", "weapons:FC3/SVD", "Sniper", false, true, false},
    {"Z93", "Z93", "weapons:FC3/Z93", "Sniper", true, true, true},
    {"Recurve Bow", "BOW", "weapons:FC3/BOW", "Special", false, true, false},
    {"RPG-7", "RPG", "weapons:FC3/RPG", "Launcher", false, false, false},
};

void ExecuteConsoleNow(const std::string& cmd) {
    if (g_state.luaReady && g_luaState && g_fnLuaLoadString && g_fnLuaPCall) {
        std::string escaped;
        escaped.reserve(cmd.size() + 8);
        for (char c : cmd) {
            if (c == '"' || c == '\\') escaped.push_back('\\');
            escaped.push_back(c);
        }
        std::string wrapped = "local _ok = pcall(function() if DoConsoleCommand then DoConsoleCommand(\"" + escaped + "\") end end)";
        int lr = 0, cr = 0;
        if (!SafeCallLuaLoadAndRun(g_luaState, wrapped.c_str(), &lr, &cr)) {
            Logger::Error("SEH exception caught executing console via Lua: %s", cmd.c_str());
        }
    }
    if (g_fnConsoleExec && g_fnCStringAssign && g_ppConsole && *g_ppConsole) {
        if (!SafeCallConsoleExec(*g_ppConsole, cmd.c_str(), cmd.size())) {
            Logger::Error("SEH exception caught in IConsole::ExecuteString: %s", cmd.c_str());
        }
    }
}

void ExecuteLuaNow(const std::string& code) {
    if (!g_luaState || !g_fnLuaLoadString || !g_fnLuaPCall) return;

    static void* s_helperInitState = nullptr;
    if (s_helperInitState != g_luaState) {
        s_helperInitState = g_luaState;
        const char* helper =
            "function _fc3_call(fn, ...) "
            "  for _,t in ipairs({_G, Game, System, CAPI_Player, CAPI_Pawn, CAPI_Entity, CAPI_Vehicle, CAPI_AI, CAPI_Weapon, CAPI_Cinema}) do "
            "    if type(t)=='table' and type(t[fn])=='function' then return t[fn](...) end "
            "  end "
            "end "
            "for _,t in ipairs({Game, System, CAPI_Player, CAPI_Pawn, CAPI_Entity, CAPI_Vehicle, CAPI_AI, CAPI_Weapon, CAPI_Cinema}) do "
            "  if type(t)=='table' then "
            "    for k,v in pairs(t) do if type(v)=='function' and _G[k]==nil then _G[k]=v end end "
            "  end "
            "end";
        int lr = 0, cr = 0;
        if (SafeCallLuaLoadAndRun(g_luaState, helper, &lr, &cr) && lr == 0) {
            Logger::Info("Installed _fc3_call & flattened CAPI tables on Lua state 0x%p (pcall=%d)", g_luaState, cr);
        }
    }

    std::string wrapped = "local _ok = pcall(function() " + code + " end)";
    int loadRes = 0, callRes = 0;
    if (!SafeCallLuaLoadAndRun(g_luaState, wrapped.c_str(), &loadRes, &callRes)) {
        Logger::Error("SEH exception caught in ExecuteLuaNow: %s", code.c_str());
        return;
    }
    if (loadRes != 0) {
        Logger::Warn("Lua loadstring failed (%d) for: %s", loadRes, code.c_str());
    } else if (callRes != 0) {
        Logger::Warn("Lua outer pcall failed (%d) for: %s", callRes, code.c_str());
    }
}

void ApplyDirectMemoryOverrides() {
    // Direct memory FOV override (static globals, safe from any thread)
    if (g_pFovOverride) {
        if (g_state.overrideFov || g_state.photoMode || g_state.noClip) {
            auto& cfg = Config::Get();
            float targetFov = (g_state.photoMode || g_state.noClip) ? cfg.photoFov : cfg.fovOverride;
            *g_pFovOverride = std::clamp(targetFov, 30.0f, 145.0f);
        } else if (*g_pFovOverride != 0.0f) {
            *g_pFovOverride = 0.0f;
        }
    }
}

static bool SafeSetZombieAIFlag(bool enable) {
    if (!g_ppZombieAIConfig) return false;
    __try {
        uint8_t* cfg = *g_ppZombieAIConfig;
        if (!cfg) return false;
        cfg[0x28] = enable ? 1 : 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        return false;
    }
}

void ApplyPeriodicLuaMaintenances(float dt) {
    if (!g_luaState || !g_state.luaReady) return;
    static DWORD lastMs = GetTickCount();
    DWORD now = GetTickCount();
    float realDt = (now - lastMs) / 1000.0f;
    lastMs = now;
    if (realDt > 0.25f) realDt = 0.25f;
    (void)dt;

    static float accum = 0.0f;
    accum += realDt;
    if (accum < 0.75f) return;
    accum = 0.0f;

    if (g_state.godMode) {
        ExecuteLuaNow("if EnableGodMode then EnableGodMode(1) end");
    }
    if (g_state.hiddenFromEnemies) {
        SafeSetZombieAIFlag(true);
    }
    if (g_state.unlimitedAmmo) {
        ExecuteLuaNow("if RefillAllPlayersAmmo then RefillAllPlayersAmmo() end");
    }
    if (g_state.infiniteMoneyFreeze) {
        ExecuteLuaNow("local p = GetPlayerId(0); if p and SetPlayerMoney then SetPlayerMoney(p, 999999) end");
    }
    if (g_state.infiniteOxygen) {
        ExecuteLuaNow("local p = GetPlayerId(0); if p and SetOxygenLevel then SetOxygenLevel(p, true, 1.0) end");
    }
    if (g_state.lockTime) {
        int h = static_cast<int>(g_state.timeOfDay) % 24;
        int m = static_cast<int>((g_state.timeOfDay - h) * 60.0f) % 60;
        char buf[96]{};
        snprintf(buf, sizeof(buf), "if SetTimeOfDay then SetTimeOfDay(%d, %d, 0) end", h, m);
        ExecuteLuaNow(buf);
    }
}

void DrainQueuedCommandsAndMaintain(float dt) {
    std::queue<std::string> cQueue;
    std::queue<std::string> lQueue;
    {
        std::lock_guard<std::mutex> lock(g_cmdMutex);
        std::swap(cQueue, g_consoleQueue);
        std::swap(lQueue, g_luaQueue);
    }

    while (!cQueue.empty()) {
        ExecuteConsoleNow(cQueue.front());
        cQueue.pop();
    }
    while (!lQueue.empty()) {
        ExecuteLuaNow(lQueue.front());
        lQueue.pop();
    }

    ApplyPeriodicLuaMaintenances(dt);
}
} // namespace

namespace FC3Engine {
bool Init(HMODULE engineMod, bool isDx11) {
    g_engineMod = engineMod;
    g_state.isDx11 = isDx11;

    char exePath[MAX_PATH]{};
    if (GetModuleFileNameA(nullptr, exePath, MAX_PATH)) {
        std::string exeLower(exePath);
        for (char& ch : exeLower) ch = static_cast<char>(std::tolower(static_cast<unsigned char>(ch)));
        g_state.isBloodDragon = (exeLower.find("blooddragon") != std::string::npos);
    }
    Logger::Info("Detected game profile: %s", g_state.isBloodDragon ? "Far Cry 3: Blood Dragon" : "Far Cry 3");

    MH_STATUS initSt = MH_Initialize();
    if (initSt != MH_OK && initSt != MH_ERROR_ALREADY_INITIALIZED) {
        Logger::Error("MH_Initialize failed!");
        return false;
    }

    // 1. Locate CString::Assign, g_pConsole, and IConsole::ExecuteString
    uintptr_t consoleSite = Memory::FindPattern(
        engineMod,
        "56 89 5D F8 E8 ?? ?? ?? ?? 59 50 56 8D 4D F8 E8 ?? ?? ?? ?? 8B 0D ?? ?? ?? ?? 8D 45 F8 50 E8");
    if (consoleSite) {
        g_fnCStringAssign = reinterpret_cast<CStringAssign_t>(Memory::FollowRel32(consoleSite + 15));
        g_ppConsole = *reinterpret_cast<void***>(consoleSite + 22);
        g_fnConsoleExec = reinterpret_cast<ConsoleExec_t>(Memory::FollowRel32(consoleSite + 30));
        Logger::Info("Found CString::Assign=0x%p, g_pConsole=0x%p, IConsole::ExecuteString=0x%p",
                     reinterpret_cast<void*>(g_fnCStringAssign),
                     reinterpret_cast<void*>(g_ppConsole),
                     reinterpret_cast<void*>(g_fnConsoleExec));
    }
    g_state.consoleReady = (g_fnConsoleExec != nullptr && g_fnCStringAssign != nullptr && g_ppConsole != nullptr);

    // 2. Direct CVar pointers: g_gfxFovOverride & g_disableRecoil (1-of-1 in D11 & D9)
    uintptr_t fovSite = Memory::FindPattern(
        engineMod,
        "F3 0F 10 05 ?? ?? ?? ?? F3 0F 10 0D ?? ?? ?? ?? 0F 2E C2 9F 84 E1 7B 07");
    if (fovSite) {
        g_pFovOverride = *reinterpret_cast<float**>(fovSite + 4);
        Logger::Info("Resolved g_gfxFovOverride float* at 0x%p", reinterpret_cast<void*>(g_pFovOverride));
    } else {
        Logger::Warn("Could not resolve g_gfxFovOverride float*");
    }

    uintptr_t zombieSite = Memory::FindPattern(
        engineMod,
        "6A 01 6A 01 50 68 ?? ?? ?? ?? 51 8D 4D F4 E8 ?? ?? ?? ?? 3A C3 74 09 A1 ?? ?? ?? ?? C6 40 28 01");
    if (zombieSite) {
        g_ppZombieAIConfig = *reinterpret_cast<uint8_t***>(zombieSite + 24);
        Logger::Info("Resolved g_ppZombieAIConfig uint8_t** at 0x%p", reinterpret_cast<void*>(g_ppZombieAIConfig));
    } else {
        Logger::Warn("Could not resolve g_ppZombieAIConfig");
    }

    // 3. Hook ComputeMatrices for native Photo Mode free-cam & FP offset
    uintptr_t cmAddr = Memory::FindPattern(
        engineMod,
        "55 8B EC 83 EC 70 56 8B 75 08 F3 0F 10 86 98 00 00 00 8A 86 A0 00 00 00");
    if (cmAddr) {
        if (MH_CreateHook(reinterpret_cast<void*>(cmAddr), &Hooked_ComputeMatrices, reinterpret_cast<void**>(&oComputeMatrices)) == MH_OK) {
            MH_EnableHook(reinterpret_cast<void*>(cmAddr));
            g_state.cameraHookReady = true;
            Logger::Info("Hooked CCamera::ComputeMatrices at 0x%p", reinterpret_cast<void*>(cmAddr));
        }
    } else {
        Logger::Warn("Could not find ComputeMatrices AOB");
    }

    // 4. Locate & hook Lua VM functions
    uintptr_t luaLoadStrAddr = Memory::FindPattern(
        engineMod,
        "55 8B EC 8B 45 0C 8D 48 01 8A 10 40 84 D2 75 F9 FF 75 0C 2B C1 50 FF 75");
    if (luaLoadStrAddr) {
        g_fnLuaLoadString = reinterpret_cast<LuaLoadString_t>(luaLoadStrAddr);
        if (MH_CreateHook(reinterpret_cast<void*>(luaLoadStrAddr), &Hooked_LuaLoadString, reinterpret_cast<void**>(&oLuaLoadString)) == MH_OK) {
            MH_EnableHook(reinterpret_cast<void*>(luaLoadStrAddr));
            Logger::Info("Hooked luaL_loadstring at 0x%p", reinterpret_cast<void*>(luaLoadStrAddr));
        }
    }

    uintptr_t luaPCallAddr = Memory::FindPattern(
        engineMod,
        "55 8B EC 51 51 8B 55 14 56 8B 75 08 85 D2 75 04 33 C9 EB 0C 8B CE E8 ?? ?? ?? ??");
    if (luaPCallAddr) {
        g_fnLuaPCall = reinterpret_cast<LuaPCall_t>(luaPCallAddr);
        Logger::Info("Found lua_pcall at 0x%p", reinterpret_cast<void*>(luaPCallAddr));
    }

    uintptr_t luaGetTopAddr = Memory::FindPattern(
        engineMod,
        "55 8B EC 8B 4D 08 8B 41 08 2B 41 0C C1 F8 03 5D C3");
    if (luaGetTopAddr) {
        g_fnLuaGetTop = reinterpret_cast<LuaGetTop_t>(luaGetTopAddr);
        g_fnLuaSetTop = reinterpret_cast<LuaSetTop_t>(luaGetTopAddr + 17);
        Logger::Info("Found lua_gettop=0x%p, lua_settop=0x%p",
                     reinterpret_cast<void*>(g_fnLuaGetTop),
                     reinterpret_cast<void*>(g_fnLuaSetTop));
    }

    // 6. Hook ShowPlayerMarker
    uintptr_t markerAddr = Memory::FindPattern(
        engineMod,
        "55 8B EC 56 68 ?? ?? ?? ?? 8B F1 E8 ?? ?? ?? ?? 83 4E 10 FF 83 4E 14 FF 8A 45 08 F3 0F 10 45 0C 88 46 18");
    if (markerAddr) {
        if (MH_CreateHook(reinterpret_cast<void*>(markerAddr), &Hooked_ShowPlayerMarker, reinterpret_cast<void**>(&oShowPlayerMarker)) == MH_OK) {
            MH_EnableHook(reinterpret_cast<void*>(markerAddr));
            Logger::Info("Hooked ShowPlayerMarker at 0x%p", reinterpret_cast<void*>(markerAddr));
        }
    }

    g_state.statusBanner = std::string(g_state.isBloodDragon ? "Blood Dragon " : "FC3 ") +
                          (isDx11 ? "DX11 (FC3_d3d11.dll)" : "DX9 (FC3.dll)");
    return g_state.consoleReady;
}

void Shutdown() {
    if (g_pFovOverride) *g_pFovOverride = 0.0f;
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
}

void TickOnRenderThread() {
    // Only touch thread-safe static globals on the render thread; Lua/Console run on the game thread in ComputeMatrices
    ApplyDirectMemoryOverrides();
    if (!g_state.cameraHookReady) {
        static DWORD lastTick = GetTickCount();
        DWORD now = GetTickCount();
        float dt = (now - lastTick) / 1000.0f;
        lastTick = now;
        if (dt > 0.1f) dt = 0.1f;
        DrainQueuedCommandsAndMaintain(dt);
    }
}

ModState& State() { return g_state; }
const std::vector<WeaponPreset>& GetWeaponCatalog() { return g_weaponCatalog; }

void ExecConsole(const std::string& cmd) {
    std::lock_guard<std::mutex> lock(g_cmdMutex);
    g_consoleQueue.push(cmd);
}

void ExecLua(const std::string& code) {
    std::lock_guard<std::mutex> lock(g_cmdMutex);
    g_luaQueue.push(code);
}

void ApplyHudVisibility(bool visible) {
    g_state.hudHidden = !visible;
    ExecuteConsoleNow(visible ? "g_keepHUDHidden 0" : "g_keepHUDHidden 1");
    ExecuteLuaNow(visible ? "if SetHudVisible then SetHudVisible(true) end" : "if SetHudVisible then SetHudVisible(false) end");
}

void SetHiddenFromEnemies(bool enable) {
    g_state.hiddenFromEnemies = enable;
    bool ok = SafeSetZombieAIFlag(enable);
    Logger::Info("Hidden from Enemies (-zombieai flag) %s (ptrReady=%d)", enable ? "ON" : "OFF", ok ? 1 : 0);
    FeatureTracker::Record("Player", "Hidden from Enemies (-zombieai)", enable ? "ON" : "OFF");
}

void ToggleNoClip(bool enable) {
    if (enable) {
        g_state.photoMode = false;
        g_state.noClip = true;
        g_state.photoInitCaptured = false;
        Logger::Info("No-Clip ENABLED (CameraHook=%d)", g_state.cameraHookReady ? 1 : 0);
    } else {
        bool shouldTeleport = g_state.noClip && g_state.photoInitCaptured;
        Vec3 dest = g_state.photoPos;
        g_state.noClip = false;
        g_state.photoInitCaptured = false;
        if (shouldTeleport) {
            TeleportToCoords(dest.x, dest.y, dest.z);
            Logger::Info("No-Clip DISABLED -> Teleported player to (%.2f, %.2f, %.2f)", dest.x, dest.y, dest.z);
        } else {
            Logger::Info("No-Clip DISABLED");
        }
    }
    FeatureTracker::Record("Player", "No-Clip", enable ? "ON" : "OFF");
}

void AddMoney(int amount) {
    char buf[128]{};
    snprintf(buf, sizeof(buf), "local p = GetPlayerId(0); if p and AddPlayerMoney then AddPlayerMoney(p, %d) end", amount);
    ExecLua(buf);
    FeatureTracker::Record("Player", "Add Money", std::to_string(amount).c_str());
}

void AddXP(int amount) {
    char buf[128]{};
    snprintf(buf, sizeof(buf), "local p = GetPlayerId(0); if p and GivePlayerXP then GivePlayerXP(p, %d) end", amount);
    ExecLua(buf);
    FeatureTracker::Record("Progression", "Add XP", std::to_string(amount).c_str());
}

void AddSkillPoints(int points) {
    char buf[96]{};
    snprintf(buf, sizeof(buf), "local p = GetPlayerId(0); if p and GiveSkillPoints then GiveSkillPoints(p, %d) end", points);
    ExecLua(buf);
    FeatureTracker::Record("Progression", "Add Skill Points", std::to_string(points).c_str());
}

void GiveMedkits(int count) {
    char buf[96]{};
    snprintf(buf, sizeof(buf), "local p = GetPlayerId(0); if p and GiveMedpacksToPlayer then GiveMedpacksToPlayer(p, %d) end", count);
    ExecLua(buf);
    FeatureTracker::Record("Player", "Give Medkits", std::to_string(count).c_str());
}

void GiveArmor(float amount) {
    char buf[96]{};
    snprintf(buf, sizeof(buf), "local p = GetPlayerId(0); if p and AddArmor then AddArmor(p, %d) end", static_cast<int>(amount));
    ExecLua(buf);
    FeatureTracker::Record("Player", "Give Armor", std::to_string(static_cast<int>(amount)).c_str());
}

void RefillAllAmmoAndGadgets() {
    ExecLua("if RefillAllPlayersAmmo then RefillAllPlayersAmmo() end");
    ExecLua("local p = GetPlayerId(0); if p and ForceFullAmmoInClip then ForceFullAmmoInClip(p) end");
}

void UnlockAllSkillsAndCrafting() {
    ExecLua("if SetIgnoreSkillLock then SetIgnoreSkillLock(true) end "
            "if SetCraftingUnlockAll then SetCraftingUnlockAll(true) end "
            "if SetCraftingFulfill then SetCraftingFulfill(true) end");
    ExecConsole("g_ignoreSkillLocking 1");
    ExecConsole("EnableAllAbilities 1");
    ExecConsole("crafting_unlock_all 1");
    ExecConsole("crafting_fulfill 1");
    FeatureTracker::Record("Progression", "Unlock All Skills & Crafting", "Lua+Console");
}

void UnlockAllWeaponsAndSlots() {
    ExecLua("local p = GetPlayerId(0); if p and SetNumberOfWeaponSlots then SetNumberOfWeaponSlots(p, 4) end "
            "if SetShopItemsUnlockAll then SetShopItemsUnlockAll(true) end");
    ExecConsole("cheat_AllWeaponsUnlock 1");
    ExecConsole("g_UnlockAllShopItems 1");
}

void EquipSelectedWeaponWithMods() {
    if (g_state.selectedWeaponIdx < 0 || g_state.selectedWeaponIdx >= static_cast<int>(g_weaponCatalog.size())) return;
    const auto& w = g_weaponCatalog[g_state.selectedWeaponIdx];
    UnlockAllWeaponsAndSlots();
    char buf[1024]{};
    if (g_state.replaceHeldWeapon) {
        snprintf(buf, sizeof(buf),
                 "local p = GetPlayerId(0); if p then "
                 "if SetNumberOfWeaponSlots then pcall(SetNumberOfWeaponSlots, p, 4) end; "
                 "if GetEquippedWeaponEntityID then "
                 "local eq = GetEquippedWeaponEntityID(p); "
                 "if eq and eq ~= 0 then "
                 "if RemoveWeaponByID then pcall(RemoveWeaponByID, p, eq); pcall(RemoveWeaponByID, eq) end; "
                 "if RemoveWeapon then pcall(RemoveWeapon, p, eq) end; "
                 "end end; "
                 "if DropWeapon then pcall(DropWeapon, p) end; "
                 "if ForceAddWeapon then "
                 "pcall(ForceAddWeapon, p, \"%s\"); "
                 "pcall(ForceAddWeapon, p, \"weapons:FC3/%s\"); "
                 "pcall(ForceAddWeapon, p, \"weapons:Primary/%s\"); "
                 "pcall(ForceAddWeapon, p, \"weapons:Secondary/%s\"); "
                 "pcall(ForceAddWeapon, p, \"weapons:Special/%s\"); "
                 "end; "
                 "if AddWeaponInSlot then pcall(AddWeaponInSlot, p, \"%s\", 0) end; "
                 "end",
                 w.exactArchetype, w.internalId, w.internalId, w.internalId, w.internalId, w.exactArchetype);
    } else {
        snprintf(buf, sizeof(buf),
                 "local p = GetPlayerId(0); if p and ForceAddWeapon then "
                 "pcall(ForceAddWeapon, p, \"%s\"); "
                 "pcall(ForceAddWeapon, p, \"weapons:FC3/%s\"); "
                 "pcall(ForceAddWeapon, p, \"weapons:Primary/%s\"); "
                 "pcall(ForceAddWeapon, p, \"weapons:Secondary/%s\"); "
                 "pcall(ForceAddWeapon, p, \"weapons:Special/%s\"); "
                 "end",
                 w.exactArchetype, w.internalId, w.internalId, w.internalId, w.internalId);
    }
    ExecLua(buf);
    FeatureTracker::Record("Weapons", "Give Weapon", w.exactArchetype);
}

void EquipBestLoadout() {
    UnlockAllWeaponsAndSlots();
    ExecLua("local p = GetPlayerId(0); if p then "
            "if SetNumberOfWeaponSlots then SetNumberOfWeaponSlots(p, 4) end; "
            "if RemoveAllPrimaryWeapons then RemoveAllPrimaryWeapons(p) end; "
            "if ForceAddWeapon then "
            "ForceAddWeapon(p, \"weapons:FC3/AK47\"); "
            "ForceAddWeapon(p, \"weapons:FC3/KW1911\"); "
            "ForceAddWeapon(p, \"weapons:Secondary/DesertEagle\"); "
            "ForceAddWeapon(p, \"weapons:FC3/RPG\"); "
            "end end");
    RefillAllAmmoAndGadgets();
    FeatureTracker::Record("Weapons", "Equip Best Loadout", "AK47, KW1911, DesertEagle, RPG");
}

void TeleportToMapMarker() {
    if (!g_state.hasMapMarker) {
        Logger::Warn("No map marker captured yet. Place a waypoint on the map or use Custom XYZ.");
        FeatureTracker::Record("Teleport", "Teleport to Map Marker", "No marker active");
        return;
    }
    TeleportToCoords(g_state.mapMarkerPos.x, g_state.mapMarkerPos.y, g_state.mapMarkerPos.z + 2.5f);
}

void TeleportToCoords(float x, float y, float z) {
    if (std::fabs(g_state.liveCamPos.x) > 0.1f || std::fabs(g_state.liveCamPos.y) > 0.1f) {
        g_state.prevTeleportPos = g_state.liveCamPos;
        g_state.hasPrevTeleportPos = true;
    }
    char buf[512]{};
    // Safe TeleportEntityPos with 3-element Lua vector {x, y, z} and SetEntityPosition(p, axis, val)
    snprintf(buf, sizeof(buf),
             "local p = GetPlayerId(0); if p then "
             "if TeleportEntityPos then TeleportEntityPos(p, {%.2f, %.2f, %.2f}, true) "
             "elseif SetEntityPosition then SetEntityPosition(p, 0, %.2f); SetEntityPosition(p, 1, %.2f); SetEntityPosition(p, 2, %.2f) end end",
             x, y, z, x, y, z);
    ExecLua(buf);
    char msg[96]{};
    snprintf(msg, sizeof(msg), "%.1f, %.1f, %.1f", x, y, z);
    FeatureTracker::Record("Teleport", "Teleport to Coords", msg);
}

void TeleportBack() {
    if (!g_state.hasPrevTeleportPos) {
        Logger::Warn("No previous teleport position saved yet.");
        return;
    }
    Vec3 target = g_state.prevTeleportPos;
    TeleportToCoords(target.x, target.y, target.z);
    FeatureTracker::Record("Teleport", "Teleport Back", "Returned to previous position");
}

void ApplyTimeOfDay(float hour, bool lock) {
    g_state.timeOfDay = hour;
    g_state.lockTime = lock;
    int h = static_cast<int>(hour) % 24;
    int m = static_cast<int>((hour - h) * 60.0f) % 60;
    char buf[160]{};
    snprintf(buf, sizeof(buf), "if SetTimeOfDay then SetTimeOfDay(%d, %d, 0) end if SetTimeScale then SetTimeScale(%.2f) end",
             h, m, lock ? 0.0f : 1.0f);
    ExecLua(buf);
    snprintf(buf, sizeof(buf), "Hour %02d:%02d Lock=%d", h, m, lock ? 1 : 0);
    FeatureTracker::Record("Time & Weather", "Time of Day", buf);
}

void ApplyWeather() {
    char buf[256]{};
    if (g_state.stormActive) {
        snprintf(buf, sizeof(buf),
                 "if SetScriptedStormFactorOverride then SetScriptedStormFactorOverride(%.2f, 0.5) end "
                 "if StartStorm then StartStorm(%.2f) end",
                 g_state.stormFactor, g_state.stormFactor);
        ExecLua(buf);
    } else {
        ExecLua("if StopStorm then StopStorm(0.5) end "
                "if RemoveScriptedStormFactorOverride then RemoveScriptedStormFactorOverride(0.5) end");
    }

    snprintf(buf, sizeof(buf), "if SetSunYaw then SetSunYaw(%.2f) end", g_state.sunYaw);
    ExecLua(buf);
    FeatureTracker::Record("Time & Weather", "Weather", g_state.stormActive ? "Storm ON" : "Storm OFF");
}

void ResetWeatherToNatural() {
    g_state.stormActive = false;
    g_state.stormFactor = 0.0f;
    g_state.cloudPreset = 0;
    g_state.fogDensity = -1.0f;
    ExecLua("if StopStorm then StopStorm(0.5) end "
            "if RemoveScriptedStormFactorOverride then RemoveScriptedStormFactorOverride(0.5) end "
            "if RemoveCloudOverride then RemoveCloudOverride(\"\", 0.5) end "
            "if RemoveWindOverride then RemoveWindOverride(\"\", 0.5) end "
            "if RemoveFogOverride then RemoveFogOverride(\"\", 0.5) end");
    FeatureTracker::Record("Time & Weather", "Reset Weather", "Cleared all overrides");
}

void TogglePhotoMode(bool enable) {
    if (enable && g_state.noClip) {
        g_state.noClip = false;
    }
    g_state.photoMode = enable;
    g_state.photoInitCaptured = false;
    Logger::Info("Photo Mode %s (CameraHook=%d)", enable ? "ENABLED" : "DISABLED", g_state.cameraHookReady ? 1 : 0);
    FeatureTracker::Record("Photo Mode", "Toggle Photo Mode", enable ? "ON" : "OFF");
}

void RequestScreenshotCapture() {
    if (g_state.capturePhase == 0) {
        g_state.capturePhase = 1;
        g_state.captureRequested = true;
    }
}
} // namespace FC3Engine
