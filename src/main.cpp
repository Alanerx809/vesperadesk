#include "AppCatalog.hpp"
#include "AppTheme.hpp"
#include "ClipboardMonitor.hpp"
#include "DataStorage.hpp"
#include "MainWindow.hpp"
#include "ResourceWatchdog.hpp"

#include <d3d11.h>
#include <dwmapi.h>
#include <imgui.h>
#include <imgui_impl_dx11.h>
#include <imgui_impl_win32.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#include <windows.h>
#include <cstring>
#include <filesystem>
#include <string>
#include <vector>

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);

namespace {

constexpr UINT WM_TRAY_ICON = WM_APP + 1;
constexpr UINT TRAY_ICON_ID = 1001;
constexpr UINT ID_TRAY_OPEN = 2001;
constexpr UINT ID_TRAY_OVERLAY = 2002;
constexpr UINT ID_TRAY_EXIT = 2003;
constexpr ULONG_PTR COPYDATA_SAVE_FILE_TAG = 0x56444649;

ID3D11Device* g_d3dDevice = nullptr;
ID3D11DeviceContext* g_d3dDeviceContext = nullptr;
IDXGISwapChain* g_swapChain = nullptr;
ID3D11RenderTargetView* g_mainRenderTargetView = nullptr;
VesperaDesk::ClipboardMonitor* g_clipboardMonitor = nullptr;
VesperaDesk::MainWindow* g_mainWindow = nullptr;
NOTIFYICONDATAW g_trayIconData{};
HICON g_appIcon = nullptr;

std::filesystem::path resolvePersistentStorageDirectory() {
    PWSTR appDataPath = nullptr;
    std::filesystem::path baseDir;
    if (SUCCEEDED(SHGetKnownFolderPath(FOLDERID_LocalAppData, 0, nullptr, &appDataPath)) && appDataPath != nullptr) {
        baseDir = std::filesystem::path(appDataPath) / "VesperaDesk";
        CoTaskMemFree(appDataPath);
    } else {
        baseDir = std::filesystem::temp_directory_path() / "VesperaDeskData";
    }
    std::filesystem::create_directories(baseDir);
    return baseDir;
}

HICON createProceduralBrandIcon() {
    const int size = 32;
    std::vector<DWORD> pixels(size * size, 0x00000000);
    for (int y = 0; y < size; ++y) {
        for (int x = 0; x < size; ++x) {
            if (x >= 2 && x < size - 2 && y >= 2 && y < size - 2) {
                pixels[y * size + x] = 0xFF0F172A;
            }
            if ((x == 2 || x == size - 3 || y == 2 || y == size - 3) && x >= 2 && x < size - 2 && y >= 2 && y < size - 2) {
                pixels[y * size + x] = 0xFF2563EB;
            }
            if (x >= 8 && x <= 14 && y >= 8 && y <= 23 && (x - 8) == (y - 8) / 2) {
                pixels[y * size + x] = 0xFF38BDF8;
                pixels[y * size + x + 1] = 0xFF38BDF8;
            }
            if (x >= 16 && x <= 23 && y >= 8 && y <= 23 && (23 - x) == (y - 8) / 2) {
                pixels[y * size + x] = 0xFF38BDF8;
                pixels[y * size + x - 1] = 0xFF38BDF8;
            }
        }
    }

    BITMAPV5HEADER header{};
    header.bV5Size = sizeof(BITMAPV5HEADER);
    header.bV5Width = size;
    header.bV5Height = -size;
    header.bV5Planes = 1;
    header.bV5BitCount = 32;
    header.bV5Compression = BI_BITFIELDS;
    header.bV5RedMask = 0x00FF0000;
    header.bV5GreenMask = 0x0000FF00;
    header.bV5BlueMask = 0x000000FF;
    header.bV5AlphaMask = 0xFF000000;

    void* bitmapBits = nullptr;
    HDC screenDc = GetDC(nullptr);
    HBITMAP colorBitmap = CreateDIBSection(screenDc, reinterpret_cast<BITMAPINFO*>(&header), DIB_RGB_COLORS, &bitmapBits, nullptr, 0);
    ReleaseDC(nullptr, screenDc);

    if (colorBitmap != nullptr && bitmapBits != nullptr) {
        std::memcpy(bitmapBits, pixels.data(), pixels.size() * sizeof(DWORD));
    }
    HBITMAP maskBitmap = CreateBitmap(size, size, 1, 1, nullptr);

    ICONINFO iconInfo{};
    iconInfo.fIcon = TRUE;
    iconInfo.hbmMask = maskBitmap;
    iconInfo.hbmColor = colorBitmap;
    HICON icon = CreateIconIndirect(&iconInfo);

    if (colorBitmap != nullptr) {
        DeleteObject(colorBitmap);
    }
    if (maskBitmap != nullptr) {
        DeleteObject(maskBitmap);
    }
    return icon;
}

void setupTrayIcon(HWND windowHandle, HICON icon) {
    g_trayIconData.cbSize = sizeof(NOTIFYICONDATAW);
    g_trayIconData.hWnd = windowHandle;
    g_trayIconData.uID = TRAY_ICON_ID;
    g_trayIconData.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    g_trayIconData.uCallbackMessage = WM_TRAY_ICON;
    g_trayIconData.hIcon = icon;
    wcscpy_s(g_trayIconData.szTip, L"VesperaDesk (Background Active)");
    Shell_NotifyIconW(NIM_ADD, &g_trayIconData);
}

void removeTrayIcon() {
    Shell_NotifyIconW(NIM_DELETE, &g_trayIconData);
}

void showTrayContextMenu(HWND windowHandle) {
    POINT cursorPos{};
    GetCursorPos(&cursorPos);
    HMENU popupMenu = CreatePopupMenu();
    AppendMenuW(popupMenu, MF_STRING, ID_TRAY_OPEN, L"Open VesperaDesk");
    AppendMenuW(popupMenu, MF_STRING, ID_TRAY_OVERLAY, L"Toggle Drop-Zone Overlay");
    AppendMenuW(popupMenu, MF_SEPARATOR, 0, nullptr);
    AppendMenuW(popupMenu, MF_STRING, ID_TRAY_EXIT, L"Exit VesperaDesk");

    SetForegroundWindow(windowHandle);
    TrackPopupMenu(popupMenu, TPM_BOTTOMALIGN | TPM_LEFTALIGN, cursorPos.x, cursorPos.y, 0, windowHandle, nullptr);
    DestroyMenu(popupMenu);
}

std::wstring extractSaveArgumentFromCommandLine() {
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    std::wstring targetFile;
    if (argv != nullptr) {
        for (int i = 1; i + 1 < argc; ++i) {
            if (wcscmp(argv[i], L"--save") == 0) {
                targetFile = argv[i + 1];
                break;
            }
        }
        LocalFree(argv);
    }
    return targetFile;
}

void createRenderTarget() {
    ID3D11Texture2D* backBuffer = nullptr;
    g_swapChain->GetBuffer(0, IID_PPV_ARGS(&backBuffer));
    if (backBuffer != nullptr) {
        g_d3dDevice->CreateRenderTargetView(backBuffer, nullptr, &g_mainRenderTargetView);
        backBuffer->Release();
    }
}

void cleanupRenderTarget() {
    if (g_mainRenderTargetView != nullptr) {
        g_mainRenderTargetView->Release();
        g_mainRenderTargetView = nullptr;
    }
}

bool createDeviceD3D(HWND windowHandle) {
    DXGI_SWAP_CHAIN_DESC swapChainDesc{};
    swapChainDesc.BufferCount = 2;
    swapChainDesc.BufferDesc.Width = 0;
    swapChainDesc.BufferDesc.Height = 0;
    swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    swapChainDesc.BufferDesc.RefreshRate.Numerator = 60;
    swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
    swapChainDesc.Flags = DXGI_SWAP_CHAIN_FLAG_ALLOW_MODE_SWITCH;
    swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    swapChainDesc.OutputWindow = windowHandle;
    swapChainDesc.SampleDesc.Count = 1;
    swapChainDesc.SampleDesc.Quality = 0;
    swapChainDesc.Windowed = TRUE;
    swapChainDesc.SwapEffect = DXGI_SWAP_EFFECT_DISCARD;

    D3D_FEATURE_LEVEL featureLevel;
    const D3D_FEATURE_LEVEL featureLevelArray[2] = { D3D_FEATURE_LEVEL_11_0, D3D_FEATURE_LEVEL_10_0 };
    HRESULT result = D3D11CreateDeviceAndSwapChain(
        nullptr,
        D3D_DRIVER_TYPE_HARDWARE,
        nullptr,
        0,
        featureLevelArray,
        2,
        D3D11_SDK_VERSION,
        &swapChainDesc,
        &g_swapChain,
        &g_d3dDevice,
        &featureLevel,
        &g_d3dDeviceContext
    );

    if (result != S_OK) {
        return false;
    }

    createRenderTarget();
    return true;
}

void cleanupDeviceD3D() {
    cleanupRenderTarget();
    if (g_swapChain != nullptr) {
        g_swapChain->Release();
        g_swapChain = nullptr;
    }
    if (g_d3dDeviceContext != nullptr) {
        g_d3dDeviceContext->Release();
        g_d3dDeviceContext = nullptr;
    }
    if (g_d3dDevice != nullptr) {
        g_d3dDevice->Release();
        g_d3dDevice = nullptr;
    }
}

LRESULT WINAPI windowProc(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam) {
    if (ImGui_ImplWin32_WndProcHandler(hWnd, msg, wParam, lParam)) {
        return true;
    }

    switch (msg) {
        case WM_CLIPBOARDUPDATE:
            if (g_clipboardMonitor != nullptr) {
                g_clipboardMonitor->captureCurrentClipboardText();
            }
            return 0;

        case WM_DROPFILES: {
            if (g_clipboardMonitor != nullptr) {
                HDROP dropHandle = reinterpret_cast<HDROP>(wParam);
                UINT fileCount = DragQueryFileW(dropHandle, 0xFFFFFFFF, nullptr, 0);
                for (UINT i = 0; i < fileCount; ++i) {
                    UINT pathLength = DragQueryFileW(dropHandle, i, nullptr, 0);
                    std::wstring filePath(pathLength, L'\0');
                    DragQueryFileW(dropHandle, i, filePath.data(), pathLength + 1);
                    g_clipboardMonitor->addDroppedFile(std::filesystem::path(filePath));
                }
                DragFinish(dropHandle);
            }
            return 0;
        }

        case WM_COPYDATA: {
            const COPYDATASTRUCT* copyData = reinterpret_cast<const COPYDATASTRUCT*>(lParam);
            if (copyData != nullptr && copyData->dwData == COPYDATA_SAVE_FILE_TAG && g_clipboardMonitor != nullptr) {
                const wchar_t* widePath = static_cast<const wchar_t*>(copyData->lpData);
                if (widePath != nullptr) {
                    g_clipboardMonitor->addDroppedFile(std::filesystem::path(widePath));
                    ShowWindow(hWnd, SW_RESTORE);
                    SetForegroundWindow(hWnd);
                }
            }
            return TRUE;
        }

        case WM_TRAY_ICON:
            if (lParam == WM_LBUTTONDBLCLK || lParam == WM_LBUTTONUP) {
                ShowWindow(hWnd, SW_RESTORE);
                SetForegroundWindow(hWnd);
            } else if (lParam == WM_RBUTTONUP) {
                showTrayContextMenu(hWnd);
            }
            return 0;

        case WM_COMMAND:
            switch (LOWORD(wParam)) {
                case ID_TRAY_OPEN:
                    ShowWindow(hWnd, SW_RESTORE);
                    SetForegroundWindow(hWnd);
                    break;
                case ID_TRAY_OVERLAY:
                    ShowWindow(hWnd, SW_RESTORE);
                    SetForegroundWindow(hWnd);
                    if (g_mainWindow != nullptr) {
                        g_mainWindow->toggleOverlayMode();
                    }
                    break;
                case ID_TRAY_EXIT:
                    PostQuitMessage(0);
                    break;
            }
            return 0;

        case WM_CLOSE:
            ShowWindow(hWnd, SW_HIDE);
            return 0;

        case WM_SIZE:
            if (g_d3dDevice != nullptr && wParam != SIZE_MINIMIZED) {
                cleanupRenderTarget();
                g_swapChain->ResizeBuffers(0, static_cast<UINT>(LOWORD(lParam)), static_cast<UINT>(HIWORD(lParam)), DXGI_FORMAT_UNKNOWN, 0);
                createRenderTarget();
            }
            return 0;

        case WM_SYSCOMMAND:
            if ((wParam & 0xfff0) == SC_KEYMENU) {
                return 0;
            }
            break;

        case WM_DESTROY:
            PostQuitMessage(0);
            return 0;
    }

    return DefWindowProcW(hWnd, msg, wParam, lParam);
}

}

int WINAPI wWinMain(HINSTANCE hInstance, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    OleInitialize(nullptr);

    std::wstring pendingSaveFile = extractSaveArgumentFromCommandLine();
    HWND existingInstance = FindWindowW(L"VesperaDeskWindowClass", L"VesperaDesk");
    if (existingInstance != nullptr) {
        if (!pendingSaveFile.empty()) {
            COPYDATASTRUCT copyData{};
            copyData.dwData = COPYDATA_SAVE_FILE_TAG;
            copyData.cbData = static_cast<DWORD>((pendingSaveFile.size() + 1) * sizeof(wchar_t));
            copyData.lpData = const_cast<wchar_t*>(pendingSaveFile.c_str());
            SendMessageW(existingInstance, WM_COPYDATA, 0, reinterpret_cast<LPARAM>(&copyData));
        } else {
            ShowWindow(existingInstance, SW_RESTORE);
            SetForegroundWindow(existingInstance);
        }
        OleUninitialize();
        return 0;
    }

    g_appIcon = createProceduralBrandIcon();

    WNDCLASSEXW windowClass{
        sizeof(WNDCLASSEXW),
        CS_CLASSDC,
        windowProc,
        0L,
        0L,
        hInstance,
        g_appIcon,
        LoadCursorW(nullptr, MAKEINTRESOURCEW(32512)),
        nullptr,
        nullptr,
        L"VesperaDeskWindowClass",
        g_appIcon
    };
    RegisterClassExW(&windowClass);

    HWND windowHandle = CreateWindowW(
        windowClass.lpszClassName,
        L"VesperaDesk",
        WS_POPUP | WS_THICKFRAME | WS_MINIMIZEBOX,
        120,
        120,
        1180,
        740,
        nullptr,
        nullptr,
        windowClass.hInstance,
        nullptr
    );

    DWM_WINDOW_CORNER_PREFERENCE cornerPreference = DWMWCP_ROUND;
    DwmSetWindowAttribute(windowHandle, DWMWA_WINDOW_CORNER_PREFERENCE, &cornerPreference, sizeof(cornerPreference));
    COLORREF borderColor = RGB(37, 99, 235);
    DwmSetWindowAttribute(windowHandle, DWMWA_BORDER_COLOR, &borderColor, sizeof(borderColor));

    if (!createDeviceD3D(windowHandle)) {
        cleanupDeviceD3D();
        UnregisterClassW(windowClass.lpszClassName, windowClass.hInstance);
        OleUninitialize();
        return 1;
    }

    DragAcceptFiles(windowHandle, TRUE);
    AddClipboardFormatListener(windowHandle);
    setupTrayIcon(windowHandle, g_appIcon);

    std::filesystem::path persistentDir = resolvePersistentStorageDirectory();
    std::filesystem::path shelfCachePath = persistentDir / "ShelfCache";
    VesperaDesk::ClipboardMonitor clipboardMonitor(shelfCachePath);
    g_clipboardMonitor = &clipboardMonitor;

    VesperaDesk::DataStorage dataStorage(persistentDir / "Database");
    VesperaDesk::AppCatalog appCatalog(g_d3dDevice, dataStorage);
    VesperaDesk::ResourceWatchdog resourceWatchdog;

    if (!pendingSaveFile.empty()) {
        clipboardMonitor.addDroppedFile(std::filesystem::path(pendingSaveFile));
    }

    ShowWindow(windowHandle, SW_SHOWDEFAULT);
    UpdateWindow(windowHandle);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;

    UINT windowDpi = GetDpiForWindow(windowHandle);
    float dpiScale = (windowDpi > 0) ? (static_cast<float>(windowDpi) / 96.0f) : 1.0f;

    VesperaDesk::AppTheme::loadSystemFonts(dpiScale);
    VesperaDesk::AppTheme::applyMinimalistDarkBlue();
    ImGui::GetStyle().ScaleAllSizes(dpiScale);

    ImGui_ImplWin32_Init(windowHandle);
    ImGui_ImplDX11_Init(g_d3dDevice, g_d3dDeviceContext);

    VesperaDesk::MainWindow mainWindow(windowHandle, clipboardMonitor, dataStorage, appCatalog, resourceWatchdog);
    g_mainWindow = &mainWindow;

    const float clearColor[4] = { 0.039f, 0.047f, 0.059f, 1.00f };
    bool running = true;

    while (running) {
        MSG message;
        while (PeekMessage(&message, nullptr, 0U, 0U, PM_REMOVE)) {
            TranslateMessage(&message);
            DispatchMessage(&message);
            if (message.message == WM_QUIT) {
                running = false;
            }
        }
        if (!running) {
            break;
        }

        if (!IsWindowVisible(windowHandle)) {
            Sleep(40);
            continue;
        }

        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();

        mainWindow.renderFrame();

        ImGui::Render();
        g_d3dDeviceContext->OMSetRenderTargets(1, &g_mainRenderTargetView, nullptr);
        g_d3dDeviceContext->ClearRenderTargetView(g_mainRenderTargetView, clearColor);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());

        g_swapChain->Present(1, 0);
    }

    dataStorage.saveAll();
    removeTrayIcon();
    RemoveClipboardFormatListener(windowHandle);
    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();

    cleanupDeviceD3D();
    DestroyWindow(windowHandle);
    if (g_appIcon != nullptr) {
        DestroyIcon(g_appIcon);
    }
    UnregisterClassW(windowClass.lpszClassName, windowClass.hInstance);
    OleUninitialize();

    return 0;
}
