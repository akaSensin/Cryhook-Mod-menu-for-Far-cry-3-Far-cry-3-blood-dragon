#include "render_hook.h"
#include "../core/config.h"
#include "../core/feature_tracker.h"
#include "../core/logger.h"
#include "../engine/fc3_engine.h"
#include "../ui/menu_ui.h"

#include "imgui.h"
#include "imgui_impl_dx11.h"
#include "imgui_impl_dx9.h"
#include "imgui_impl_win32.h"
#include "MinHook.h"

#include <d3d11.h>
#include <dxgi.h>
#include <d3d9.h>
#include <wincodec.h>
#include <vector>
#include <string>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {
bool g_isDx11 = false;
bool g_menuOpen = false;
bool g_justOpened = false;
bool g_wndProcToggleQueued = false;
bool g_imguiReady = false;
HWND g_hwnd = nullptr;
WNDPROC g_origWndProc = nullptr;
bool g_prevHudHidden = false;

// DX11 state
ID3D11Device* g_d3d11Device = nullptr;
ID3D11DeviceContext* g_d3d11Context = nullptr;
ID3D11RenderTargetView* g_d3d11RTV = nullptr;
using Present_t = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT);
using ResizeBuffers_t = HRESULT(STDMETHODCALLTYPE*)(IDXGISwapChain*, UINT, UINT, UINT, DXGI_FORMAT, UINT);
Present_t oPresent = nullptr;
ResizeBuffers_t oResizeBuffers = nullptr;

// DX9 state
using Present9_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, const RECT*, const RECT*, HWND, const RGNDATA*);
using Reset_t = HRESULT(STDMETHODCALLTYPE*)(IDirect3DDevice9*, D3DPRESENT_PARAMETERS*);
Present9_t oPresent9 = nullptr;
Reset_t oReset = nullptr;

bool SaveBGRAToPNG(const std::wstring& path, UINT width, UINT height, const uint8_t* bgraData, UINT stride) {
    CoInitializeEx(nullptr, COINIT_MULTITHREADED);
    IWICImagingFactory* factory = nullptr;
    if (FAILED(CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER, IID_PPV_ARGS(&factory)))) {
        return false;
    }

    IWICStream* stream = nullptr;
    IWICBitmapEncoder* encoder = nullptr;
    IWICBitmapFrameEncode* frame = nullptr;
    bool ok = false;

    if (SUCCEEDED(factory->CreateStream(&stream)) &&
        SUCCEEDED(stream->InitializeFromFilename(path.c_str(), GENERIC_WRITE)) &&
        SUCCEEDED(factory->CreateEncoder(GUID_ContainerFormatPng, nullptr, &encoder)) &&
        SUCCEEDED(encoder->Initialize(stream, WICBitmapEncoderNoCache)) &&
        SUCCEEDED(encoder->CreateNewFrame(&frame, nullptr))) {
        if (SUCCEEDED(frame->Initialize(nullptr)) &&
            SUCCEEDED(frame->SetSize(width, height))) {
            WICPixelFormatGUID fmt = GUID_WICPixelFormat32bppBGRA;
            if (SUCCEEDED(frame->SetPixelFormat(&fmt))) {
                if (SUCCEEDED(frame->WritePixels(height, stride, stride * height, const_cast<BYTE*>(bgraData))) &&
                    SUCCEEDED(frame->Commit()) &&
                    SUCCEEDED(encoder->Commit())) {
                    ok = true;
                }
            }
        }
    }

    if (frame) frame->Release();
    if (encoder) encoder->Release();
    if (stream) stream->Release();
    if (factory) factory->Release();
    return ok;
}

std::wstring BuildScreenshotPath() {
    std::wstring dir = Config::GetGameScreenshotDir();
    CreateDirectoryW(dir.c_str(), nullptr);
    SYSTEMTIME st{};
    GetLocalTime(&st);
    wchar_t file[MAX_PATH]{};
    swprintf_s(file, L"%s\\Screenshot_%04d%02d%02d_%02d%02d%02d.png",
               dir.c_str(), st.wYear, st.wMonth, st.wDay, st.wHour, st.wMinute, st.wSecond);
    return file;
}

uint8_t HalfToByte(uint16_t h) {
    uint32_t s = (h >> 15) & 1;
    uint32_t e = (h >> 10) & 0x1F;
    uint32_t m = h & 0x3FF;
    float f = 0.0f;
    if (e == 0) f = (m / 1024.0f) * (1.0f / 16384.0f);
    else if (e == 31) f = 1.0f;
    else f = (1.0f + m / 1024.0f) * powf(2.0f, static_cast<float>(static_cast<int>(e) - 15));
    if (s) f = 0.0f;
    if (f < 0.0f) f = 0.0f;
    if (f > 1.0f) f = 1.0f;
    return static_cast<uint8_t>(f * 255.0f + 0.5f);
}

void CaptureDX11Screenshot(IDXGISwapChain* swapChain) {
    ID3D11Texture2D* backBuffer = nullptr;
    if (FAILED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) || !backBuffer) return;

    D3D11_TEXTURE2D_DESC desc{};
    backBuffer->GetDesc(&desc);
    D3D11_TEXTURE2D_DESC stDesc = desc;
    stDesc.Usage = D3D11_USAGE_STAGING;
    stDesc.BindFlags = 0;
    stDesc.CPUAccessFlags = D3D11_CPU_ACCESS_READ;
    stDesc.MiscFlags = 0;
    stDesc.SampleDesc.Count = 1;
    stDesc.SampleDesc.Quality = 0;

    ID3D11Texture2D* resolved = nullptr;
    ID3D11Texture2D* srcTex = backBuffer;
    if (desc.SampleDesc.Count > 1) {
        D3D11_TEXTURE2D_DESC rDesc = desc;
        rDesc.Usage = D3D11_USAGE_DEFAULT;
        rDesc.SampleDesc.Count = 1;
        rDesc.SampleDesc.Quality = 0;
        rDesc.BindFlags = 0;
        if (SUCCEEDED(g_d3d11Device->CreateTexture2D(&rDesc, nullptr, &resolved)) && resolved) {
            g_d3d11Context->ResolveSubresource(resolved, 0, backBuffer, 0, desc.Format);
            srcTex = resolved;
        }
    }

    ID3D11Texture2D* staging = nullptr;
    if (SUCCEEDED(g_d3d11Device->CreateTexture2D(&stDesc, nullptr, &staging)) && staging) {
        g_d3d11Context->CopyResource(staging, srcTex);
        D3D11_MAPPED_SUBRESOURCE mapped{};
        if (SUCCEEDED(g_d3d11Context->Map(staging, 0, D3D11_MAP_READ, 0, &mapped))) {
            std::vector<uint8_t> bgra(desc.Width * desc.Height * 4);
            for (UINT y = 0; y < desc.Height; ++y) {
                const uint8_t* src = static_cast<const uint8_t*>(mapped.pData) + y * mapped.RowPitch;
                uint8_t* dst = bgra.data() + y * desc.Width * 4;
                if (desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM || desc.Format == DXGI_FORMAT_B8G8R8A8_UNORM_SRGB) {
                    for (UINT x = 0; x < desc.Width; ++x) {
                        dst[x * 4 + 0] = src[x * 4 + 0];
                        dst[x * 4 + 1] = src[x * 4 + 1];
                        dst[x * 4 + 2] = src[x * 4 + 2];
                        dst[x * 4 + 3] = 255;
                    }
                } else if (desc.Format == DXGI_FORMAT_R10G10B10A2_UNORM) {
                    const uint32_t* p32 = reinterpret_cast<const uint32_t*>(src);
                    for (UINT x = 0; x < desc.Width; ++x) {
                        uint32_t v = p32[x];
                        uint8_t r = static_cast<uint8_t>((v & 0x3FF) >> 2);
                        uint8_t g = static_cast<uint8_t>(((v >> 10) & 0x3FF) >> 2);
                        uint8_t b = static_cast<uint8_t>(((v >> 20) & 0x3FF) >> 2);
                        dst[x * 4 + 0] = b;
                        dst[x * 4 + 1] = g;
                        dst[x * 4 + 2] = r;
                        dst[x * 4 + 3] = 255;
                    }
                } else if (desc.Format == DXGI_FORMAT_R16G16B16A16_FLOAT) {
                    const uint16_t* p16 = reinterpret_cast<const uint16_t*>(src);
                    for (UINT x = 0; x < desc.Width; ++x) {
                        dst[x * 4 + 0] = HalfToByte(p16[x * 4 + 2]);
                        dst[x * 4 + 1] = HalfToByte(p16[x * 4 + 1]);
                        dst[x * 4 + 2] = HalfToByte(p16[x * 4 + 0]);
                        dst[x * 4 + 3] = 255;
                    }
                } else {
                    // R8G8B8A8 -> BGRA
                    for (UINT x = 0; x < desc.Width; ++x) {
                        dst[x * 4 + 0] = src[x * 4 + 2];
                        dst[x * 4 + 1] = src[x * 4 + 1];
                        dst[x * 4 + 2] = src[x * 4 + 0];
                        dst[x * 4 + 3] = 255;
                    }
                }
            }
            g_d3d11Context->Unmap(staging, 0);

            std::wstring path = BuildScreenshotPath();
            if (SaveBGRAToPNG(path, desc.Width, desc.Height, bgra.data(), desc.Width * 4)) {
                Logger::Info("Saved HUD-less PNG screenshot (fmt=%d): %ls", static_cast<int>(desc.Format), path.c_str());
                FeatureTracker::Record("Photo Mode", "Capture PNG", "Saved DX11 PNG");
            } else {
                Logger::Error("Failed to encode PNG screenshot: %ls", path.c_str());
            }
        }
        staging->Release();
    }
    if (resolved) resolved->Release();
    backBuffer->Release();
}

void CaptureDX9Screenshot(IDirect3DDevice9* device) {
    IDirect3DSurface9* rt = nullptr;
    if (FAILED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &rt)) || !rt) return;

    D3DSURFACE_DESC desc{};
    rt->GetDesc(&desc);

    IDirect3DSurface9* sysSurf = nullptr;
    if (SUCCEEDED(device->CreateOffscreenPlainSurface(desc.Width, desc.Height, desc.Format, D3DPOOL_SYSTEMMEM, &sysSurf, nullptr)) && sysSurf) {
        if (SUCCEEDED(device->GetRenderTargetData(rt, sysSurf))) {
            D3DLOCKED_RECT lr{};
            if (SUCCEEDED(sysSurf->LockRect(&lr, nullptr, D3DLOCK_READONLY))) {
                std::vector<uint8_t> bgra(desc.Width * desc.Height * 4);
                for (UINT y = 0; y < desc.Height; ++y) {
                    const uint8_t* src = static_cast<const uint8_t*>(lr.pBits) + y * lr.Pitch;
                    uint8_t* dst = bgra.data() + y * desc.Width * 4;
                    for (UINT x = 0; x < desc.Width; ++x) {
                        dst[x * 4 + 0] = src[x * 4 + 0];
                        dst[x * 4 + 1] = src[x * 4 + 1];
                        dst[x * 4 + 2] = src[x * 4 + 2];
                        dst[x * 4 + 3] = 255;
                    }
                }
                sysSurf->UnlockRect();
                std::wstring path = BuildScreenshotPath();
                if (SaveBGRAToPNG(path, desc.Width, desc.Height, bgra.data(), desc.Width * 4)) {
                    Logger::Info("Saved DX9 HUD-less PNG screenshot: %ls", path.c_str());
                    FeatureTracker::Record("Photo Mode", "Capture PNG", "Saved DX9 PNG");
                }
            }
        }
        sysSurf->Release();
    }
    rt->Release();
}

void HandleGlobalHotkeys() {
    auto& cfg = Config::Get();
    auto& st = FC3Engine::State();

    auto PressedOnce = [](int vk, bool& prev) -> bool {
        bool down = (GetAsyncKeyState(vk) & 0x8000) != 0;
        bool trigger = down && !prev;
        prev = down;
        return trigger;
    };

    static bool pMenu = false, pNoClip = false, pPhoto = false, pCap = false, pTp = false;
    static DWORD lastMenuToggleMs = 0;
    bool menuPressed = PressedOnce(cfg.keyToggleMenu, pMenu);
    if (g_wndProcToggleQueued) {
        g_wndProcToggleQueued = false;
        menuPressed = true;
    }
    if (menuPressed) {
        DWORD now = GetTickCount();
        if (now - lastMenuToggleMs > 120) {
            lastMenuToggleMs = now;
            g_menuOpen = !g_menuOpen;
            if (g_menuOpen) g_justOpened = true;
            Logger::Info("Menu toggled: %s", g_menuOpen ? "OPEN" : "CLOSED");
        }
    }
#if 0 // No-Clip disabled for now (kept in codebase)
    if (PressedOnce(cfg.keyNoClip, pNoClip)) {
        FC3Engine::ToggleNoClip(!st.noClip);
    }
#endif
    (void)pNoClip;
    if (PressedOnce(cfg.keyPhotoMode, pPhoto)) {
        FC3Engine::TogglePhotoMode(!st.photoMode);
    }
    if (PressedOnce(cfg.keyPhotoCapture, pCap)) {
        FC3Engine::RequestScreenshotCapture();
    }
    if (PressedOnce(cfg.keyTeleportMarker, pTp)) {
        FC3Engine::TeleportToMapMarker();
    }
}

LRESULT CALLBACK Hooked_WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && ((lParam & (1 << 30)) == 0)) {
        if (wParam == static_cast<WPARAM>(Config::Get().keyToggleMenu)) {
            g_wndProcToggleQueued = true;
        }
    }

    if (g_menuOpen && g_imguiReady) {
        if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) {
            return TRUE;
        }
        switch (msg) {
            case WM_INPUT:
            case WM_LBUTTONDOWN:
            case WM_LBUTTONUP:
            case WM_RBUTTONDOWN:
            case WM_RBUTTONUP:
            case WM_MBUTTONDOWN:
            case WM_MBUTTONUP:
            case WM_MOUSEWHEEL:
            case WM_MOUSEMOVE:
            case WM_KEYDOWN:
            case WM_KEYUP:
            case WM_CHAR:
                return TRUE;
            default:
                break;
        }
    }
    return CallWindowProcW(g_origWndProc, hWnd, msg, wParam, lParam);
}

void DrawFpsOverlayIfEnabled() {
    auto& st = FC3Engine::State();
    if (!st.showFPS) return;
    ImGui::SetNextWindowPos(ImVec2(12.0f, 12.0f), ImGuiCond_Always);
    ImGui::SetNextWindowBgAlpha(0.65f);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_AlwaysAutoResize |
                             ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoFocusOnAppearing |
                             ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoInputs;
    if (ImGui::Begin("##FpsOverlay", nullptr, flags)) {
        ImGui::TextColored(ImVec4(0.95f, 0.95f, 0.95f, 1.0f), "FPS: %.0f", ImGui::GetIO().Framerate);
    }
    ImGui::End();
}

void CreateDX11RenderTarget(IDXGISwapChain* swapChain) {
    ID3D11Texture2D* backBuffer = nullptr;
    if (SUCCEEDED(swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer))) && backBuffer) {
        g_d3d11Device->CreateRenderTargetView(backBuffer, nullptr, &g_d3d11RTV);
        backBuffer->Release();
    }
}

HRESULT STDMETHODCALLTYPE Hooked_Present(IDXGISwapChain* swapChain, UINT syncInterval, UINT flags) {
    if (!g_imguiReady) {
        if (SUCCEEDED(swapChain->GetDevice(__uuidof(ID3D11Device), reinterpret_cast<void**>(&g_d3d11Device)))) {
            g_d3d11Device->GetImmediateContext(&g_d3d11Context);
            DXGI_SWAP_CHAIN_DESC sd{};
            swapChain->GetDesc(&sd);
            g_hwnd = sd.OutputWindow;
            CreateDX11RenderTarget(swapChain);
            g_origWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(Hooked_WndProc)));

            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
            MenuUI::LoadFonts();
            MenuUI::ApplyTheme();
            ImGui_ImplWin32_Init(g_hwnd);
            ImGui_ImplDX11_Init(g_d3d11Device, g_d3d11Context);
            g_imguiReady = true;
            Logger::Info("DX11 ImGui initialized on HWND 0x%p", g_hwnd);
        }
    }

    if (g_imguiReady) {
        HandleGlobalHotkeys();
        FC3Engine::TickOnRenderThread();

        auto& st = FC3Engine::State();
        bool hideOverlayForCapture = false;
        if (st.capturePhase == 1) {
            g_prevHudHidden = st.hudHidden;
            FC3Engine::ApplyHudVisibility(false);
            st.capturePhase = 2;
            hideOverlayForCapture = true;
        } else if (st.capturePhase >= 2 && st.capturePhase <= 4) {
            ++st.capturePhase;
            hideOverlayForCapture = true;
        } else if (st.capturePhase == 5) {
            CaptureDX11Screenshot(swapChain);
            if (!g_prevHudHidden) {
                FC3Engine::ApplyHudVisibility(true);
            }
            st.capturePhase = 0;
            st.captureRequested = false;
        }

        if (!hideOverlayForCapture && (g_menuOpen || st.showFPS)) {
            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();
            DrawFpsOverlayIfEnabled();
            if (g_menuOpen) {
                if (g_justOpened) {
                    ImGui::SetNextWindowCollapsed(false, ImGuiCond_Always);
                    g_justOpened = false;
                }
                ImGui::GetIO().MouseDrawCursor = true;
                MenuUI::Draw(&g_menuOpen);
            } else {
                ImGui::GetIO().MouseDrawCursor = false;
            }
            ImGui::EndFrame();
            ImGui::Render();
            g_d3d11Context->OMSetRenderTargets(1, &g_d3d11RTV, nullptr);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        } else if (ImGui::GetCurrentContext()) {
            ImGui::GetIO().MouseDrawCursor = false;
        }
    }

    return oPresent(swapChain, syncInterval, flags);
}

HRESULT STDMETHODCALLTYPE Hooked_ResizeBuffers(IDXGISwapChain* swapChain, UINT bufferCount, UINT w, UINT h, DXGI_FORMAT fmt, UINT flags) {
    if (g_d3d11RTV) {
        g_d3d11RTV->Release();
        g_d3d11RTV = nullptr;
    }
    HRESULT hr = oResizeBuffers(swapChain, bufferCount, w, h, fmt, flags);
    if (g_d3d11Device) CreateDX11RenderTarget(swapChain);
    return hr;
}

HRESULT STDMETHODCALLTYPE Hooked_Present9(IDirect3DDevice9* device, const RECT* src, const RECT* dst, HWND hDest, const RGNDATA* dirty) {
    if (!g_imguiReady) {
        D3DDEVICE_CREATION_PARAMETERS cp{};
        if (SUCCEEDED(device->GetCreationParameters(&cp))) {
            g_hwnd = cp.hFocusWindow;
            g_origWndProc = reinterpret_cast<WNDPROC>(SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(Hooked_WndProc)));
            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
            MenuUI::LoadFonts();
            MenuUI::ApplyTheme();
            ImGui_ImplWin32_Init(g_hwnd);
            ImGui_ImplDX9_Init(device);
            g_imguiReady = true;
            Logger::Info("DX9 ImGui initialized on HWND 0x%p (via Present)", g_hwnd);
        }
    }

    if (g_imguiReady) {
        HandleGlobalHotkeys();
        FC3Engine::TickOnRenderThread();

        auto& st = FC3Engine::State();
        bool hideOverlayForCapture = false;
        if (st.capturePhase == 1) {
            g_prevHudHidden = st.hudHidden;
            FC3Engine::ApplyHudVisibility(false);
            st.capturePhase = 2;
            hideOverlayForCapture = true;
        } else if (st.capturePhase >= 2 && st.capturePhase <= 4) {
            ++st.capturePhase;
            hideOverlayForCapture = true;
        } else if (st.capturePhase == 5) {
            CaptureDX9Screenshot(device);
            if (!g_prevHudHidden) {
                FC3Engine::ApplyHudVisibility(true);
            }
            st.capturePhase = 0;
            st.captureRequested = false;
        }

        if (!hideOverlayForCapture && (g_menuOpen || st.showFPS)) {
            IDirect3DStateBlock9* stateBlock = nullptr;
            if (SUCCEEDED(device->CreateStateBlock(D3DSBT_ALL, &stateBlock)) && stateBlock) {
                stateBlock->Capture();
            }

            IDirect3DSurface9* backBuffer = nullptr;
            if (SUCCEEDED(device->GetBackBuffer(0, 0, D3DBACKBUFFER_TYPE_MONO, &backBuffer)) && backBuffer) {
                device->SetRenderTarget(0, backBuffer);
            }

            if (SUCCEEDED(device->BeginScene())) {
                device->SetRenderState(D3DRS_ZENABLE, FALSE);
                device->SetRenderState(D3DRS_ALPHATESTENABLE, FALSE);
                device->SetRenderState(D3DRS_STENCILENABLE, FALSE);
                device->SetRenderState(D3DRS_SCISSORTESTENABLE, FALSE);
                device->SetRenderState(D3DRS_CLIPPLANEENABLE, 0);
                device->SetRenderState(D3DRS_SRGBWRITEENABLE, FALSE);
                device->SetRenderState(D3DRS_COLORWRITEENABLE, D3DCOLORWRITEENABLE_RED | D3DCOLORWRITEENABLE_GREEN | D3DCOLORWRITEENABLE_BLUE | D3DCOLORWRITEENABLE_ALPHA);
                ImGui_ImplDX9_NewFrame();
                ImGui_ImplWin32_NewFrame();
                ImGui::NewFrame();
                DrawFpsOverlayIfEnabled();
                if (g_menuOpen) {
                    if (g_justOpened) {
                        ImGui::SetNextWindowCollapsed(false, ImGuiCond_Always);
                        g_justOpened = false;
                    }
                    ImGui::GetIO().MouseDrawCursor = true;
                    MenuUI::Draw(&g_menuOpen);
                } else {
                    ImGui::GetIO().MouseDrawCursor = false;
                }
                ImGui::EndFrame();
                ImGui::Render();
                ImGui_ImplDX9_RenderDrawData(ImGui::GetDrawData());
                device->EndScene();
            }

            if (backBuffer) backBuffer->Release();
            if (stateBlock) {
                stateBlock->Apply();
                stateBlock->Release();
            }
        } else if (ImGui::GetCurrentContext()) {
            ImGui::GetIO().MouseDrawCursor = false;
        }
    }
    return oPresent9(device, src, dst, hDest, dirty);
}

HRESULT STDMETHODCALLTYPE Hooked_Reset(IDirect3DDevice9* device, D3DPRESENT_PARAMETERS* pPresentationParameters) {
    if (g_imguiReady) ImGui_ImplDX9_InvalidateDeviceObjects();
    HRESULT hr = oReset(device, pPresentationParameters);
    if (g_imguiReady && SUCCEEDED(hr)) ImGui_ImplDX9_CreateDeviceObjects();
    return hr;
}

bool InitDX11Hook() {
    WNDCLASSEXA wc{sizeof(WNDCLASSEXA), CS_CLASSDC, DefWindowProcA, 0, 0, GetModuleHandleA(nullptr), nullptr, nullptr, nullptr, nullptr, "FC3DummyDX11", nullptr};
    RegisterClassExA(&wc);
    HWND dummyWnd = CreateWindowA(wc.lpszClassName, "", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, wc.hInstance, nullptr);

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 1;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = dummyWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    IDXGISwapChain* sc = nullptr;
    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    D3D_FEATURE_LEVEL fl = D3D_FEATURE_LEVEL_11_0;
    HRESULT hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, &fl, 1, D3D11_SDK_VERSION, &sd, &sc, &dev, nullptr, &ctx);

    bool ok = false;
    if (SUCCEEDED(hr) && sc) {
        void** vtable = *reinterpret_cast<void***>(sc);
        if (MH_CreateHook(vtable[8], &Hooked_Present, reinterpret_cast<void**>(&oPresent)) == MH_OK &&
            MH_CreateHook(vtable[13], &Hooked_ResizeBuffers, reinterpret_cast<void**>(&oResizeBuffers)) == MH_OK) {
            MH_EnableHook(vtable[8]);
            MH_EnableHook(vtable[13]);
            ok = true;
            Logger::Info("Hooked DX11 SwapChain::Present & ResizeBuffers");
        }
        sc->Release();
        dev->Release();
        ctx->Release();
    } else {
        Logger::Error("D3D11CreateDeviceAndSwapChain dummy failed (hr=0x%08X)", hr);
    }

    DestroyWindow(dummyWnd);
    UnregisterClassA(wc.lpszClassName, wc.hInstance);
    return ok;
}

bool InitDX9Hook() {
    WNDCLASSEXA wc{sizeof(WNDCLASSEXA), CS_CLASSDC, DefWindowProcA, 0, 0, GetModuleHandleA(nullptr), nullptr, nullptr, nullptr, nullptr, "FC3DummyDX9", nullptr};
    RegisterClassExA(&wc);
    HWND dummyWnd = CreateWindowA(wc.lpszClassName, "", WS_OVERLAPPEDWINDOW, 0, 0, 100, 100, nullptr, nullptr, wc.hInstance, nullptr);

    IDirect3D9* d3d = Direct3DCreate9(D3D_SDK_VERSION);
    bool ok = false;
    if (d3d) {
        D3DPRESENT_PARAMETERS pp{};
        pp.Windowed = TRUE;
        pp.SwapEffect = D3DSWAPEFFECT_DISCARD;
        pp.hDeviceWindow = dummyWnd;
        IDirect3DDevice9* dev = nullptr;
        if (SUCCEEDED(d3d->CreateDevice(D3DADAPTER_DEFAULT, D3DDEVTYPE_HAL, dummyWnd, D3DCREATE_SOFTWARE_VERTEXPROCESSING, &pp, &dev)) && dev) {
            void** vtable = *reinterpret_cast<void***>(dev);
            if (MH_CreateHook(vtable[17], &Hooked_Present9, reinterpret_cast<void**>(&oPresent9)) == MH_OK &&
                MH_CreateHook(vtable[16], &Hooked_Reset, reinterpret_cast<void**>(&oReset)) == MH_OK) {
                MH_EnableHook(vtable[17]);
                MH_EnableHook(vtable[16]);
                ok = true;
                Logger::Info("Hooked DX9 IDirect3DDevice9::Present & Reset");
            }
            dev->Release();
        }
        d3d->Release();
    }

    DestroyWindow(dummyWnd);
    UnregisterClassA(wc.lpszClassName, wc.hInstance);
    return ok;
}
} // namespace

namespace RenderHook {
bool Init(bool isDx11) {
    g_isDx11 = isDx11;
    return isDx11 ? InitDX11Hook() : InitDX9Hook();
}

void Shutdown() {
    if (g_hwnd && g_origWndProc) {
        SetWindowLongPtrW(g_hwnd, GWLP_WNDPROC, reinterpret_cast<LONG_PTR>(g_origWndProc));
        g_origWndProc = nullptr;
    }
    if (g_imguiReady) {
        if (g_isDx11) ImGui_ImplDX11_Shutdown();
        else ImGui_ImplDX9_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();
        g_imguiReady = false;
    }
    if (g_d3d11RTV) { g_d3d11RTV->Release(); g_d3d11RTV = nullptr; }
    if (g_d3d11Context) { g_d3d11Context->Release(); g_d3d11Context = nullptr; }
    if (g_d3d11Device) { g_d3d11Device->Release(); g_d3d11Device = nullptr; }
}

bool IsMenuOpen() { return g_menuOpen; }
void SetMenuOpen(bool open) { g_menuOpen = open; }
} // namespace RenderHook
