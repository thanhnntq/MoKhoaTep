#include "App.h"
#include "Theme.h"
#include "Localization.h"
#include "ui/MainWindow.h"
#include "ui/LogPanel.h"
#include "ui/TitleBarRegion.h"
#include "integration/DragDrop.h"

#include <vector>
#include "util/Logger.h"
#include "util/StringConv.h"

#include <windows.h>
#include <windowsx.h>   // GET_X_LPARAM / GET_Y_LPARAM
#include <dwmapi.h>
#include <d3d11.h>
#include <tchar.h>
#pragma comment(lib, "dwmapi.lib")

#include <imgui.h>
#include <backends/imgui_impl_win32.h>
#include <backends/imgui_impl_dx11.h>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam,
                                                             LPARAM lParam);

namespace mkt {

namespace {
// ----- D3D11 globals -----
ID3D11Device*           g_pd3dDevice = nullptr;
ID3D11DeviceContext*    g_pd3dDeviceContext = nullptr;
IDXGISwapChain*         g_pSwapChain = nullptr;
ID3D11RenderTargetView* g_mainRTV = nullptr;
bool                    g_swapChainOccluded = false;
UINT                    g_resizeWidth = 0, g_resizeHeight = 0;

void CreateRenderTarget() {
    ID3D11Texture2D* pBackBuffer = nullptr;
    g_pSwapChain->GetBuffer(0, IID_PPV_ARGS(&pBackBuffer));
    if (pBackBuffer) {
        g_pd3dDevice->CreateRenderTargetView(pBackBuffer, nullptr, &g_mainRTV);
        pBackBuffer->Release();
    }
}

void CleanupRenderTarget() {
    if (g_mainRTV) {
        g_mainRTV->Release();
        g_mainRTV = nullptr;
    }
}

bool CreateDeviceD3D(HWND hWnd) {
    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferDesc.RefreshRate.Numerator = 60;
    sd.BufferDesc.RefreshRate.Denominator = 1;
    sd.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hWnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;
    sd.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    UINT createDeviceFlags = 0;
    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = {D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0};
    HRESULT hr = D3D11CreateDeviceAndSwapChain(
        nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, createDeviceFlags, featureLevelArray, 2,
        D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice, &featureLevel, &g_pd3dDeviceContext);
    if (hr == DXGI_ERROR_UNSUPPORTED) {
        hr = D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_WARP, nullptr,
                                           createDeviceFlags, featureLevelArray, 2,
                                           D3D11_SDK_VERSION, &sd, &g_pSwapChain, &g_pd3dDevice,
                                           &featureLevel, &g_pd3dDeviceContext);
    }
    if (FAILED(hr)) {
        MKT_LOG_ERROR("D3D11CreateDeviceAndSwapChain that bai.");
        return false;
    }
    CreateRenderTarget();
    return true;
}

void CleanupDeviceD3D() {
    CleanupRenderTarget();
    if (g_pSwapChain) {
        g_pSwapChain->Release();
        g_pSwapChain = nullptr;
    }
    if (g_pd3dDeviceContext) {
        g_pd3dDeviceContext->Release();
        g_pd3dDeviceContext = nullptr;
    }
    if (g_pd3dDevice) {
        g_pd3dDevice->Release();
        g_pd3dDevice = nullptr;
    }
}

// Khai bao truoc: dinh nghia o duoi, nhung WndProc can dung tu WM_GETMINMAXINFO.
float GetDpiScale(HWND h);

// WndProc
App* g_app = nullptr;

// Be rong cua "resize border" (pixel) khi cua so KHONG maximize.
static int ResizeBorderPx(HWND h) {
    int border = ::GetSystemMetrics(SM_CXSIZEFRAME) + ::GetSystemMetrics(SM_CXPADDEDBORDER);
    if (border <= 0) border = 6;
    (void)h;
    return border;
}

LRESULT WINAPI WndProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) return 1;

    switch (msg) {
        // Borderless: an non-client area nhung VAN giu logic snap/maximize cua Windows.
        case WM_NCCALCSIZE: {
            if (wParam == TRUE) {
                // Tra ve 0 -> client = full window (khong co title bar/border non-client).
                NCCALCSIZE_PARAMS* p = reinterpret_cast<NCCALCSIZE_PARAMS*>(lParam);
                // Khi maximize, Windows tu them ~8px padding -> tru ra de noi dung khong bi tran.
                if (::IsZoomed(hWnd)) {
                    int border = ResizeBorderPx(hWnd);
                    p->rgrc[0].left   += border;
                    p->rgrc[0].top    += border;
                    p->rgrc[0].right  -= border;
                    p->rgrc[0].bottom -= border;
                }
                return 0;
            }
            break;
        }
        case WM_NCHITTEST: {
            POINT pt = {GET_X_LPARAM(lParam), GET_Y_LPARAM(lParam)};
            POINT lp = pt;
            ::ScreenToClient(hWnd, &lp);
            RECT rc;
            ::GetClientRect(hWnd, &rc);

            int border = ResizeBorderPx(hWnd);
            bool maximized = ::IsZoomed(hWnd) != 0;
            // Resize edges - chi cho phep khi khong maximize
            if (!maximized) {
                bool left   = lp.x < border;
                bool right  = lp.x >= rc.right - border;
                bool top    = lp.y < border;
                bool bottom = lp.y >= rc.bottom - border;
                if (top && left)    return HTTOPLEFT;
                if (top && right)   return HTTOPRIGHT;
                if (bottom && left) return HTBOTTOMLEFT;
                if (bottom && right)return HTBOTTOMRIGHT;
                if (left)   return HTLEFT;
                if (right)  return HTRIGHT;
                if (top)    return HTTOP;
                if (bottom) return HTBOTTOM;
            }

            // Vung title bar tuy chinh (do MainWindow cap nhat moi frame)
            auto& tb = GetTitleBarRegion();
            if (lp.y < tb.titleBarHeight) {
                // Khoang giua menu va nut min/max/close -> kéo cửa sổ
                if (lp.x >= tb.dragLeft && lp.x < tb.dragRight) {
                    return HTCAPTION;
                }
            }
            return HTCLIENT;
        }
        // Nguoi dung keo xong vien cua so -> ngung tu dong chinh kich thuoc,
        // ton trong lua chon cua ho.
        case WM_EXITSIZEMOVE:
            if (g_app) g_app->NotifyUserResized();
            return 0;
        case WM_SIZE:
            if (wParam == SIZE_MINIMIZED) return 0;
            g_resizeWidth = (UINT)LOWORD(lParam);
            g_resizeHeight = (UINT)HIWORD(lParam);
            return 0;
        case WM_GETMINMAXINFO: {
            // Min size + tu mo rong khi maximize
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lParam);
            // Kich thuoc toi thieu du de bo cuc (the tep + bang + thanh hanh dong
            // + nhat ky + trang thai) hien thi day du, khong bi don ep.
            // QUAN TRONG: phai NHAN THEO DPI. Tren man hinh 200%, chu to gap doi
            // nhung neu giu 820x560 pixel VAT LY thi cho hien thi chi bang mot nua
            // -> noi dung bi cat. Day chinh la loi "bi cat het noi dung".
            const float dpi = GetDpiScale(hWnd);
            mmi->ptMinTrackSize.x = static_cast<LONG>(720 * dpi);
            mmi->ptMinTrackSize.y = static_cast<LONG>(360 * dpi);
            return 0;
        }
        case WM_SYSCOMMAND:
            if ((wParam & 0xfff0) == SC_KEYMENU) return 0;
            break;
        // Keo-tha kieu Shell (WM_DROPFILES). Duoc dung khi chay elevated vi OLE
        // drag-drop bi UIPI chan o tang COM.
        case WM_DROPFILES: {
            HandleDropFilesMessage(reinterpret_cast<void*>(wParam));
            ::SetForegroundWindow(hWnd);
            return 0;
        }
        case WM_DESTROY:
            ::PostQuitMessage(0);
            return 0;
    }
    return ::DefWindowProcW(hWnd, msg, wParam, lParam);
}

float GetDpiScale(HWND h) {
    HMODULE user32 = ::GetModuleHandleW(L"user32.dll");
    using PFN_GetDpiForWindow = UINT(WINAPI*)(HWND);
    auto pFn = user32 ? (PFN_GetDpiForWindow)::GetProcAddress(user32, "GetDpiForWindow") : nullptr;
    if (pFn) {
        UINT dpi = pFn(h);
        return dpi / 96.0f;
    }
    return 1.0f;
}

}  // namespace

App::App() {
    g_app = this;
}
App::~App() {
    Shutdown();
    g_app = nullptr;
}

bool App::InitWindow() {
    WNDCLASSEXW wc{};
    wc.cbSize = sizeof(wc);
    wc.style = CS_CLASSDC;
    wc.lpfnWndProc = WndProc;
    wc.hInstance = ::GetModuleHandleW(nullptr);
    wc.hCursor = ::LoadCursorW(nullptr, IDC_ARROW);
    wc.lpszClassName = L"MoKhoaTepWindowClass";
    // Load icon tu resource (ID 101 trong app.rc)
    wc.hIcon = ::LoadIconW(wc.hInstance, MAKEINTRESOURCEW(101));
    wc.hIconSm = ::LoadIconW(wc.hInstance, MAKEINTRESOURCEW(101));
    if (!::RegisterClassExW(&wc)) {
        MKT_LOG_ERROR("RegisterClassEx that bai");
        return false;
    }

    std::wstring title = ToUtf16(L::kAppTitle);
    // WS_POPUP + WS_THICKFRAME = borderless ma van resize duoc qua WM_NCHITTEST.
    // WS_MINIMIZEBOX/WS_MAXIMIZEBOX cho phep minimize/maximize qua taskbar.
    DWORD style = WS_POPUP | WS_THICKFRAME | WS_CAPTION | WS_SYSMENU |
                  WS_MAXIMIZEBOX | WS_MINIMIZEBOX | WS_CLIPCHILDREN;
    // Kich thuoc ban dau tinh theo DPI cua man hinh chinh, neu khong tren man 200%
    // cua so se chi rong bang mot nua nhu cau -> noi dung bi cat.
    float dpi0 = 1.0f;
    {
        HDC screen = ::GetDC(nullptr);
        if (screen) {
            int dpiX = ::GetDeviceCaps(screen, LOGPIXELSX);
            ::ReleaseDC(nullptr, screen);
            if (dpiX > 0) dpi0 = dpiX / 96.0f;
        }
    }
    const int winW = static_cast<int>(880 * dpi0);
    const int winH = static_cast<int>(560 * dpi0);

    HWND hwnd = ::CreateWindowExW(0, wc.lpszClassName, title.c_str(),
                                  style, CW_USEDEFAULT, CW_USEDEFAULT, winW, winH,
                                  nullptr, nullptr, wc.hInstance, nullptr);
    if (!hwnd) {
        MKT_LOG_ERROR("CreateWindowEx that bai");
        return false;
    }
    hwnd_ = hwnd;

    // Goi SetWindowPos voi SWP_FRAMECHANGED de WM_NCCALCSIZE chay ngay sau khi tao.
    ::SetWindowPos(hwnd, nullptr, 0, 0, 0, 0,
                   SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER |
                       SWP_NOACTIVATE);

    // Bat dark mode cho non-client (chi co tac dung khi co caption thuong; voi borderless
    // van set de title trong taskbar dung mau).
    BOOL useDark = TRUE;
    ::DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &useDark, sizeof(useDark));
    return true;
}

bool App::InitGraphics() {
    HWND hwnd = static_cast<HWND>(hwnd_);
    if (!CreateDeviceD3D(hwnd)) return false;

    ::ShowWindow(hwnd, SW_SHOWDEFAULT);
    ::UpdateWindow(hwnd);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
    io.IniFilename = nullptr;  // khong ghi imgui.ini

    float dpi = GetDpiScale(hwnd);
    ApplyTheme(io, dpi);

    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(g_pd3dDevice, g_pd3dDeviceContext);
    return true;
}

void App::NotifyUserResized() {
    if (mainWindow_) mainWindow_->NotifyUserResized();
}

bool App::Init() {
    if (!InitWindow()) return false;
    if (!InitGraphics()) return false;

    mainWindow_ = std::make_unique<MainWindow>();
    if (!initialFile_.empty()) {
        mainWindow_->SetTargetFile(initialFile_);
    }

    // Drag & Drop - nhan toan bo danh sach trong 1 lan tha.
    EnableDragDropForHwnd(static_cast<HWND>(hwnd_),
                          [this](const std::vector<std::wstring>& paths) {
        if (!mainWindow_ || paths.empty()) return;
        // Nhieu muc: dat hang doi de nguoi dung xu ly lan luot, khong quet chong cheo.
        mainWindow_->SetDroppedFiles(paths);
        // Dua cua so len truoc sau khi tha (Explorer dang giu focus).
        ::SetForegroundWindow(static_cast<HWND>(hwnd_));
    });

    initialized_ = true;
    MKT_LOG_INFO("Khởi tạo thành công.");
    return true;
}

void App::RenderFrame() {
    if (g_resizeWidth != 0 && g_resizeHeight != 0) {
        CleanupRenderTarget();
        g_pSwapChain->ResizeBuffers(0, g_resizeWidth, g_resizeHeight, DXGI_FORMAT_UNKNOWN, 0);
        g_resizeWidth = g_resizeHeight = 0;
        CreateRenderTarget();
    }

    ImGui_ImplDX11_NewFrame();
    ImGui_ImplWin32_NewFrame();
    ImGui::NewFrame();

    // Veo cua so full-screen ImGui de chua MainWindow
    const ImGuiViewport* vp = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(vp->WorkPos);
    ImGui::SetNextWindowSize(vp->WorkSize);
    ImGui::SetNextWindowViewport(vp->ID);
    ImGuiWindowFlags flags = ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize |
                             ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoBringToFrontOnFocus |
                             ImGuiWindowFlags_NoNavFocus | ImGuiWindowFlags_NoCollapse |
                             ImGuiWindowFlags_MenuBar |
                             ImGuiWindowFlags_NoScrollbar | ImGuiWindowFlags_NoScrollWithMouse;
    ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.0f);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowBorderSize, 0.0f);
    ImGui::Begin("##root", nullptr, flags);
    ImGui::PopStyleVar(2);

    if (mainWindow_) mainWindow_->Draw();

    ImGui::End();

    ImGui::Render();
    const float clearColor[4] = {0.06f, 0.06f, 0.07f, 1.0f};
    g_pd3dDeviceContext->OMSetRenderTargets(1, &g_mainRTV, nullptr);
    g_pd3dDeviceContext->ClearRenderTargetView(g_mainRTV, clearColor);
    ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

    HRESULT hr = g_pSwapChain->Present(1, 0);
    g_swapChainOccluded = (hr == DXGI_STATUS_OCCLUDED);
}

int App::Run() {
    if (!initialized_) return 1;

    if (!initialFile_.empty() && mainWindow_) {
        // tu dong scan luc khoi dong neu duoc dua path tu command line
        mainWindow_->RequestScan();
    }

    bool done = false;
    while (!done) {
        MSG msg;
        while (::PeekMessageW(&msg, nullptr, 0U, 0U, PM_REMOVE)) {
            ::TranslateMessage(&msg);
            ::DispatchMessageW(&msg);
            if (msg.message == WM_QUIT) done = true;
        }
        if (done) break;

        if (g_swapChainOccluded && g_pSwapChain->Present(0, DXGI_PRESENT_TEST) == DXGI_STATUS_OCCLUDED) {
            ::Sleep(10);
            continue;
        }
        g_swapChainOccluded = false;

        RenderFrame();
    }
    return 0;
}

void App::Shutdown() {
    if (!initialized_) return;
    initialized_ = false;

    DisableDragDropForHwnd(static_cast<HWND>(hwnd_));
    mainWindow_.reset();

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    CleanupDeviceD3D();
    if (hwnd_) {
        ::DestroyWindow(static_cast<HWND>(hwnd_));
        hwnd_ = nullptr;
    }
    ::UnregisterClassW(L"MoKhoaTepWindowClass", ::GetModuleHandleW(nullptr));
}

}  // namespace mkt
