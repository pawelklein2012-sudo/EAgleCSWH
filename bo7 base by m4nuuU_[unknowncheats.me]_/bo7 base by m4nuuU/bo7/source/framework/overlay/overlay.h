#pragma once
#include "../imgui/imgui.h"
#include "../imgui/imgui_impl_dx11.h"
#include "../imgui/imgui_impl_win32.h"
#include "../imgui/imgui_internal.h"

#include <Windows.h>
#include <iostream>
#include <fstream>
#include <string>
#include <vector>
#include <chrono>

#include <d3d11.h>
#include <dxgi.h>
#include <dwmapi.h>

#include "menu/menu.h"
#include "../../utility/globals.h"
#include "../../world/loop/visual.h"
#include "../../utility/protections/lazy.h"
#include "../../utility/protections/sk.h"

#define LI(x) LI_FN(x).cached()

namespace ov
{
    inline HWND hwnd = nullptr;
    inline ID3D11Device* device = nullptr;
    inline ID3D11DeviceContext* context = nullptr;
    inline IDXGISwapChain* swapchain = nullptr;
    inline ID3D11RenderTargetView* renderTarget = nullptr;
    inline bool menuOpen = false;

    namespace imgui
    {
        inline void imguiSetup()
        {
            IMGUI_CHECKVERSION();
            ImGui::CreateContext();
            ImGuiIO& io = ImGui::GetIO();
            io.IniFilename = nullptr;

            io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\arial.ttf", 16.0f);

            ImGui::StyleColorsDark();

            ImGui_ImplWin32_Init(hwnd);
            ImGui_ImplDX11_Init(device, context);
        }
    }

    inline bool CreateDeviceD3D(HWND hWnd)
    {
        DXGI_SWAP_CHAIN_DESC sd = {};
        sd.BufferCount = 2;
        sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
        sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
        sd.OutputWindow = hWnd;
        sd.SampleDesc.Count = 1;
        sd.Windowed = TRUE;
        sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

        D3D_FEATURE_LEVEL featureLevel;
        const D3D_FEATURE_LEVEL levels[] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };

        if (D3D11CreateDeviceAndSwapChain(
            nullptr,
            D3D_DRIVER_TYPE_HARDWARE,
            nullptr,
            0,
            levels,
            2,
            D3D11_SDK_VERSION,
            &sd,
            &swapchain,
            &device,
            &featureLevel,
            &context) != S_OK)
            return false;

        ID3D11Texture2D* backBuffer = nullptr;
        swapchain->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&backBuffer);
        device->CreateRenderTargetView(backBuffer, nullptr, &renderTarget);
        backBuffer->Release();
        return true;
    }

    inline void CleanupDeviceD3D()
    {
        if (renderTarget) { renderTarget->Release(); renderTarget = nullptr; }
        if (swapchain) { swapchain->Release(); swapchain = nullptr; }
        if (context) { context->Release(); context = nullptr; }
        if (device) { device->Release(); device = nullptr; }
    }

    inline void applyOvF(bool open)
    {
        LONG exStyle = open
            ? (WS_EX_LAYERED | WS_EX_TOOLWINDOW | WS_EX_TOPMOST)
            : (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW | WS_EX_TOPMOST);

        LI(SetWindowLongA)(hwnd, GWL_EXSTYLE, exStyle);
        LI(SetWindowPos)(
            hwnd,
            HWND_TOPMOST,
            0, 0, 0, 0,
            SWP_NOMOVE | SWP_NOSIZE | SWP_FRAMECHANGED
            );
    }

    inline void ovSetup()
    {
        WNDCLASSEXA wc = {};
        wc.cbSize = sizeof(WNDCLASSEXA);
        wc.style = CS_CLASSDC;
        wc.lpfnWndProc = DefWindowProcA;
        wc.hInstance = LI(GetModuleHandleA)(nullptr);
        wc.lpszClassName = "unknowncheatsC";

        LI(RegisterClassExA)(&wc);

        hwnd = LI(CreateWindowExA)(
            WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW,
            wc.lpszClassName,
            skCrypt("unknowncheatsN"),
            WS_POPUP,
            0, 0,
            LI(GetSystemMetrics)(SM_CXSCREEN),
            LI(GetSystemMetrics)(SM_CYSCREEN),
            nullptr,
            nullptr,
            wc.hInstance,
            nullptr
            );

        LI(SetLayeredWindowAttributes)(hwnd, RGB(0, 0, 0), 255, LWA_ALPHA);

        MARGINS margins = { -1 };
        DwmExtendFrameIntoClientArea(hwnd, &margins);

        if (!CreateDeviceD3D(hwnd))
        {
            CleanupDeviceD3D();
            LI(UnregisterClassA)(wc.lpszClassName, wc.hInstance);
            return;
        }

        LI(ShowWindow)(hwnd, SW_SHOWDEFAULT);
        LI(UpdateWindow)(hwnd);

        imgui::imguiSetup();
        applyOvF(menuOpen);

        MSG msg = {};
        bool running = true;

        while (running)
        {
            while (LI(PeekMessageA)(&msg, nullptr, 0, 0, PM_REMOVE))
            {
                LI(TranslateMessage)(&msg);
                LI(DispatchMessageA)(&msg);
                if (msg.message == WM_QUIT)
                    running = false;
            }

            if (!running)
                break;

            if (LI(GetAsyncKeyState)(VK_INSERT) & 1)
            {
                menuOpen = !menuOpen;
                applyOvF(menuOpen);
            }

            if (LI(GetAsyncKeyState)(VK_END) & 1)
                LI_FN(exit).forwarded_safe_cached()(-1);

            ImGui_ImplDX11_NewFrame();
            ImGui_ImplWin32_NewFrame();
            ImGui::NewFrame();

            ImGuiIO& io = ImGui::GetIO();
            POINT p;
            LI(GetCursorPos)(&p);
            io.MousePos = ImVec2((float)p.x, (float)p.y);
            io.MouseDown[0] = (LI(GetAsyncKeyState)(VK_LBUTTON) & 0x8000) != 0;

            renderLoop();

            if (menuOpen)
                menu::menu();

            ImGui::EndFrame();
            ImGui::Render();

            const float clear[4] = { 0.f, 0.f, 0.f, 0.f };
            context->OMSetRenderTargets(1, &renderTarget, nullptr);
            context->ClearRenderTargetView(renderTarget, clear);
            ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

            swapchain->Present(globals::settings::vsync ? 1 : 0, 0);
        }

        ImGui_ImplDX11_Shutdown();
        ImGui_ImplWin32_Shutdown();
        ImGui::DestroyContext();

        CleanupDeviceD3D();
        LI(DestroyWindow)(hwnd);
        LI(UnregisterClassA)(wc.lpszClassName, wc.hInstance);
    }
}

// "hijack" alternative for the overlay (crosshairx) // i used this since bo6 and i got no ban, so don't say this is shitty
/*inline void ovSetup()
{

    hwnd = FindWindowA(skCrypt("Chrome_WidgetWin_1"), skCrypt("CrosshairX"));

    if (!hwnd)
    {
        MessageBoxA(nullptr, "Finestra target non trovata!", "Error", MB_ICONERROR);
        return;
    }

    LONG exStyle = GetWindowLong(hwnd, GWL_EXSTYLE);
    exStyle |= WS_EX_TOPMOST | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_TOOLWINDOW;
    SetWindowLong(hwnd, GWL_EXSTYLE, exStyle);

    SetLayeredWindowAttributes(hwnd, RGB(0, 0, 0), 255, LWA_ALPHA);

    MARGINS margins = { -1 };
    DwmExtendFrameIntoClientArea(hwnd, &margins);

    SetWindowPos(
        hwnd,
        HWND_TOPMOST,
        0, 0,
        GetSystemMetrics(SM_CXSCREEN),
        GetSystemMetrics(SM_CYSCREEN),
        SWP_SHOWWINDOW
    );

    if (!CreateDeviceD3D(hwnd))
    {
        CleanupDeviceD3D();
        return;
    }

    ShowWindow(hwnd, SW_SHOW);
    UpdateWindow(hwnd);

    imgui::imguiSetup();
    applyOvF(menuOpen);

    MSG msg = {};
    bool running = true;
    while (running)
    {
        while (PeekMessage(&msg, nullptr, 0, 0, PM_REMOVE))
        {
            TranslateMessage(&msg);
            DispatchMessage(&msg);
            if (msg.message == WM_QUIT)
                running = false;
        }

        if (!running)
            break;

        if (GetAsyncKeyState(VK_INSERT) & 1)
        {
            menuOpen = !menuOpen;
            applyOvF(menuOpen);
        }

        if (GetAsyncKeyState(VK_END) & 1)
            running = false;

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        ImGuiIO& io = ImGui::GetIO();
        POINT p;
        GetCursorPos(&p);
        io.MousePos = ImVec2((float)p.x, (float)p.y);
        io.MouseDown[0] = (GetAsyncKeyState(VK_LBUTTON) & 0x8000) != 0;

        renderLoop();

        if (menuOpen)
            menu::menu();

        ImGui::EndFrame();
        ImGui::Render();

        const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
        context->OMSetRenderTargets(1, &renderTarget, nullptr);
        context->ClearRenderTargetView(renderTarget, clear);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        if (globals::settings::vsync) // enable/disable vsync
        {
            swapchain->Present(1, 0); // enabled
        }
        else
        {
            swapchain->Present(0, 0); // disabled
        }
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    CleanupDeviceD3D();
}*/