#include <windows.h>
#include <unknwn.h>
#include <dinput.h>
#include <cstdio>

#include "core/logger.h"
#include "core/config.h"
#include "core/feature_tracker.h"
#include "engine/fc3_engine.h"
#include "render/render_hook.h"
#include "MinHook.h"

namespace {
HMODULE g_realDinput8 = nullptr;
HMODULE g_selfModule = nullptr;
HANDLE g_initThread = nullptr;
bool g_diHooked = false;

using DirectInput8Create_t = HRESULT(WINAPI*)(HINSTANCE, DWORD, REFIID, LPVOID*, LPUNKNOWN);
using DllCanUnloadNow_t = HRESULT(WINAPI*)();
using DllGetClassObject_t = HRESULT(WINAPI*)(REFCLSID, REFIID, LPVOID*);
using DllRegisterServer_t = HRESULT(WINAPI*)();
using DllUnregisterServer_t = HRESULT(WINAPI*)();

using GetDeviceState_t = HRESULT(STDMETHODCALLTYPE*)(IDirectInputDevice8A*, DWORD, LPVOID);
using GetDeviceData_t = HRESULT(STDMETHODCALLTYPE*)(IDirectInputDevice8A*, DWORD, LPDIDEVICEOBJECTDATA, LPDWORD, DWORD);
GetDeviceState_t oGetDeviceStateA = nullptr;
GetDeviceData_t oGetDeviceDataA = nullptr;

static bool ShouldBlockGameInput() {
    auto& st = FC3Engine::State();
    return RenderHook::IsMenuOpen() || st.photoMode || st.noClip;
}

HRESULT STDMETHODCALLTYPE Hooked_GetDeviceStateA(IDirectInputDevice8A* dev, DWORD cbData, LPVOID lpvData) {
    HRESULT hr = oGetDeviceStateA(dev, cbData, lpvData);
    if (SUCCEEDED(hr) && lpvData && ShouldBlockGameInput()) {
        std::memset(lpvData, 0, cbData);
    }
    return hr;
}

HRESULT STDMETHODCALLTYPE Hooked_GetDeviceDataA(IDirectInputDevice8A* dev, DWORD cbObjectData, LPDIDEVICEOBJECTDATA rgdod, LPDWORD pdwInOut, DWORD dwFlags) {
    HRESULT hr = oGetDeviceDataA(dev, cbObjectData, rgdod, pdwInOut, dwFlags);
    if (SUCCEEDED(hr) && pdwInOut && ShouldBlockGameInput()) {
        *pdwInOut = 0;
    }
    return hr;
}

void TryHookDirectInputDevice(IDirectInput8A* di) {
    if (g_diHooked || !di) return;
    static const GUID kSysMouse = {0x6F1D2B60, 0xD5A0, 0x11CF, {0xBF, 0xC7, 0x44, 0x45, 0x53, 0x54, 0x00, 0x00}};
    MH_STATUS initSt = MH_Initialize();
    if (initSt != MH_OK && initSt != MH_ERROR_ALREADY_INITIALIZED) return;

    IDirectInputDevice8A* dev = nullptr;
    if (SUCCEEDED(di->CreateDevice(kSysMouse, &dev, nullptr)) && dev) {
        void** vtable = *reinterpret_cast<void***>(dev);
        if (MH_CreateHook(vtable[9], &Hooked_GetDeviceStateA, reinterpret_cast<void**>(&oGetDeviceStateA)) == MH_OK &&
            MH_CreateHook(vtable[10], &Hooked_GetDeviceDataA, reinterpret_cast<void**>(&oGetDeviceDataA)) == MH_OK) {
            MH_EnableHook(vtable[9]);
            MH_EnableHook(vtable[10]);
            g_diHooked = true;
            Logger::Info("Hooked DirectInput8 GetDeviceState & GetDeviceData for menu input blocking");
        }
        dev->Release();
    }
}

DirectInput8Create_t oDirectInput8Create = nullptr;
DllCanUnloadNow_t oDllCanUnloadNow = nullptr;
DllGetClassObject_t oDllGetClassObject = nullptr;
DllRegisterServer_t oDllRegisterServer = nullptr;
DllUnregisterServer_t oDllUnregisterServer = nullptr;

bool EnsureRealDinput8Loaded() {
    if (g_realDinput8) return true;
    wchar_t sysPath[MAX_PATH]{};
    GetSystemDirectoryW(sysPath, MAX_PATH);
    wcscat_s(sysPath, L"\\dinput8.dll");
    g_realDinput8 = LoadLibraryW(sysPath);
    if (!g_realDinput8) return false;

    oDirectInput8Create = reinterpret_cast<DirectInput8Create_t>(GetProcAddress(g_realDinput8, "DirectInput8Create"));
    oDllCanUnloadNow = reinterpret_cast<DllCanUnloadNow_t>(GetProcAddress(g_realDinput8, "DllCanUnloadNow"));
    oDllGetClassObject = reinterpret_cast<DllGetClassObject_t>(GetProcAddress(g_realDinput8, "DllGetClassObject"));
    oDllRegisterServer = reinterpret_cast<DllRegisterServer_t>(GetProcAddress(g_realDinput8, "DllRegisterServer"));
    oDllUnregisterServer = reinterpret_cast<DllUnregisterServer_t>(GetProcAddress(g_realDinput8, "DllUnregisterServer"));
    return oDirectInput8Create != nullptr;
}

DWORD WINAPI ModInitThread(LPVOID) {
    Logger::Init(g_selfModule);
    Logger::Info("CryHook (Far Cry 3 & Blood Dragon) starting...");
    Logger::Info("Build: x86 Release | Author: Made by sensin (akasensin on GitHub)");

    Config::Init(g_selfModule);
    Logger::Info("Config loaded from fc3_mod_menu.ini");
    FeatureTracker::Init(g_selfModule);

    // Wait for either FC3_d3d11.dll (DX11) or FC3.dll (DX9) to finish loading.
    HMODULE engineMod = nullptr;
    bool isDx11 = false;
    for (int i = 0; i < 300; ++i) {
        if ((engineMod = GetModuleHandleA("FC3_d3d11.dll")) != nullptr) {
            isDx11 = true;
            break;
        }
        if ((engineMod = GetModuleHandleA("FC3.dll")) != nullptr) {
            isDx11 = false;
            break;
        }
        Sleep(100);
    }

    if (!engineMod) {
        Logger::Error("Timed out waiting for FC3_d3d11.dll or FC3.dll! Are you running Far Cry 3?");
        return 0;
    }

    Logger::Info("Detected engine module: %s (Base: 0x%p)", isDx11 ? "FC3_d3d11.dll (DirectX 11)" : "FC3.dll (DirectX 9)", engineMod);

    if (!FC3Engine::Init(engineMod, isDx11)) {
        Logger::Warn("FC3Engine::Init completed with partial or missing signatures; some features may be limited.");
    }

    if (!RenderHook::Init(isDx11)) {
        Logger::Error("RenderHook::Init failed! Overlay will not appear.");
        return 0;
    }

    Logger::Info("Initialization complete. Press '%s' to toggle the mod menu.", Config::GetKeyName(Config::Get().keyToggleMenu).c_str());
    return 0;
}
} // namespace

extern "C" {
HRESULT WINAPI Proxy_DirectInput8Create(HINSTANCE hinst, DWORD dwVersion, REFIID riidltf, LPVOID* ppvOut, LPUNKNOWN punkOuter) {
    if (!EnsureRealDinput8Loaded() || !oDirectInput8Create) return E_FAIL;
    HRESULT hr = oDirectInput8Create(hinst, dwVersion, riidltf, ppvOut, punkOuter);
    if (SUCCEEDED(hr) && ppvOut && *ppvOut) {
        TryHookDirectInputDevice(reinterpret_cast<IDirectInput8A*>(*ppvOut));
    }
    return hr;
}

HRESULT WINAPI Proxy_DllCanUnloadNow() {
    if (!EnsureRealDinput8Loaded() || !oDllCanUnloadNow) return S_FALSE;
    return oDllCanUnloadNow();
}

HRESULT WINAPI Proxy_DllGetClassObject(REFCLSID rclsid, REFIID riid, LPVOID* ppv) {
    if (!EnsureRealDinput8Loaded() || !oDllGetClassObject) return CLASS_E_CLASSNOTAVAILABLE;
    return oDllGetClassObject(rclsid, riid, ppv);
}

HRESULT WINAPI Proxy_DllRegisterServer() {
    if (!EnsureRealDinput8Loaded() || !oDllRegisterServer) return E_FAIL;
    return oDllRegisterServer();
}

HRESULT WINAPI Proxy_DllUnregisterServer() {
    if (!EnsureRealDinput8Loaded() || !oDllUnregisterServer) return E_FAIL;
    return oDllUnregisterServer();
}
}

BOOL APIENTRY DllMain(HMODULE hModule, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        g_selfModule = hModule;
        DisableThreadLibraryCalls(hModule);
        EnsureRealDinput8Loaded();
        g_initThread = CreateThread(nullptr, 0, ModInitThread, nullptr, 0, nullptr);
    } else if (reason == DLL_PROCESS_DETACH) {
        RenderHook::Shutdown();
        FC3Engine::Shutdown();
        Logger::Shutdown();
        if (g_initThread) {
            CloseHandle(g_initThread);
            g_initThread = nullptr;
        }
        if (g_realDinput8) {
            FreeLibrary(g_realDinput8);
            g_realDinput8 = nullptr;
        }
    }
    return TRUE;
}
