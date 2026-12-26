// Dotreal Launcher - Dear ImGui (Win32 + DirectX 11)
#include <winsock2.h>
#include <windows.h>
#include <winhttp.h>
#include <shellapi.h>
#include <d3d11.h>
#include <atomic>
#include <string>
#include <thread>
#include "imgui.h"
#include "imgui_impl_win32.h"
#include "imgui_impl_dx11.h"

// ===== แก้ค่าเซิร์ฟเวอร์ของคุณตรงนี้ =====
static const wchar_t* SERVER_HOST = L"127.0.0.1";
static const int      SERVER_PORT = 30120;
static const wchar_t* DISCORD_URL = L"https://discord.gg/yourcode";
static const char*    NEWS_TEXT   = "ยินดีต้อนรับสู่ Dotreal";

extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND, UINT, WPARAM, LPARAM);

static std::atomic<int>  g_players{-1};   // -1 = ออฟไลน์
static std::atomic<bool> g_checking{false};

// อ่านจำนวนผู้เล่นจาก http://HOST:PORT/dynamic.json
static int FetchPlayers()
{
    std::string body;
    HINTERNET s = WinHttpOpen(L"Dotreal", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, nullptr, nullptr, 0);
    if (!s) return -1;
    WinHttpSetTimeouts(s, 3000, 3000, 3000, 3000);
    HINTERNET c = WinHttpConnect(s, SERVER_HOST, (INTERNET_PORT)SERVER_PORT, 0);
    HINTERNET r = c ? WinHttpOpenRequest(c, L"GET", L"/dynamic.json", nullptr, nullptr, nullptr, 0) : nullptr;
    if (r && WinHttpSendRequest(r, nullptr, 0, nullptr, 0, 0, 0) && WinHttpReceiveResponse(r, nullptr)) {
        char buf[1024]; DWORD n = 0;
        while (body.size() < 65536 && WinHttpReadData(r, buf, sizeof(buf), &n) && n) body.append(buf, n);
    }
    if (r) WinHttpCloseHandle(r);
    if (c) WinHttpCloseHandle(c);
    WinHttpCloseHandle(s);
    size_t p = body.find("\"clients\":");
    return p == std::string::npos ? -1 : atoi(body.c_str() + p + 10);
}

static void Refresh()
{
    if (g_checking.exchange(true)) return;
    std::thread([] { g_players = FetchPlayers(); g_checking = false; }).detach();
}

static void Open(const std::wstring& url)
{
    ShellExecuteW(nullptr, L"open", url.c_str(), nullptr, nullptr, SW_SHOWNORMAL);
}

static void ApplyTheme()
{
    ImGuiStyle& s = ImGui::GetStyle();
    s.WindowPadding = ImVec2(24, 24);
    s.ItemSpacing = ImVec2(8, 12);
    s.FrameRounding = 4;
    s.WindowBorderSize = 0;
    s.Colors[ImGuiCol_WindowBg]      = ImColor(12, 8, 9);
    s.Colors[ImGuiCol_Text]          = ImColor(240, 232, 232);
    s.Colors[ImGuiCol_Button]        = ImColor(150, 16, 28);
    s.Colors[ImGuiCol_ButtonHovered] = ImColor(200, 28, 42);
    s.Colors[ImGuiCol_ButtonActive]  = ImColor(112, 10, 20);
    s.Colors[ImGuiCol_Separator]     = ImColor(120, 20, 30);
}

static void DrawUI(ImFont* big)
{
    ImGui::SetNextWindowPos(ImVec2(0, 0));
    ImGui::SetNextWindowSize(ImGui::GetIO().DisplaySize);
    ImGui::Begin("Dotreal", nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings);

    ImGui::PushFont(big, 44.0f);
    ImGui::TextColored(ImColor(230, 34, 50), "Dotreal");
    ImGui::PopFont();
    ImGui::Separator();

    int n = g_players;
    if (g_checking)  ImGui::TextUnformatted("กำลังตรวจสอบเซิร์ฟเวอร์...");
    else if (n < 0)  ImGui::TextUnformatted("เซิร์ฟเวอร์ออฟไลน์ ลองรีเฟรชอีกครั้ง");
    else             ImGui::Text("ออนไลน์ %d คน", n);

    ImGui::TextWrapped("%s", NEWS_TEXT);
    ImGui::Dummy(ImVec2(0, 80));

    if (ImGui::Button("เข้าเซิร์ฟเวอร์", ImVec2(-1, 48)))
        Open(L"fivem://connect/" + std::wstring(SERVER_HOST) + L":" + std::to_wstring(SERVER_PORT));
    if (ImGui::Button("เข้า Discord", ImVec2(-1, 36))) Open(DISCORD_URL);
    if (ImGui::Button("รีเฟรชสถานะ", ImVec2(-1, 36))) Refresh();
    ImGui::End();
}

static LRESULT WINAPI WndProc(HWND h, UINT m, WPARAM w, LPARAM l)
{
    if (ImGui_ImplWin32_WndProcHandler(h, m, w, l)) return 1;
    if (m == WM_DESTROY) { PostQuitMessage(0); return 0; }
    return DefWindowProcW(h, m, w, l);
}

int WINAPI WinMain(HINSTANCE inst, HINSTANCE, LPSTR, int show)
{
    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = inst;
    wc.hCursor = LoadCursor(nullptr, IDC_ARROW);
    wc.lpszClassName = L"DotrealLauncher";
    RegisterClassW(&wc);

    DWORD style = WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX;
    RECT rc{0, 0, 360, 460};
    AdjustWindowRect(&rc, style, FALSE);
    HWND hwnd = CreateWindowW(wc.lpszClassName, L"Dotreal", style, CW_USEDEFAULT, CW_USEDEFAULT,
                              rc.right - rc.left, rc.bottom - rc.top, nullptr, nullptr, inst, nullptr);

    DXGI_SWAP_CHAIN_DESC sd{};
    sd.BufferCount = 2;
    sd.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
    sd.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
    sd.OutputWindow = hwnd;
    sd.SampleDesc.Count = 1;
    sd.Windowed = TRUE;

    ID3D11Device* dev = nullptr;
    ID3D11DeviceContext* ctx = nullptr;
    IDXGISwapChain* swap = nullptr;
    if (FAILED(D3D11CreateDeviceAndSwapChain(nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, 0, nullptr, 0,
                                             D3D11_SDK_VERSION, &sd, &swap, &dev, nullptr, &ctx)))
        return 1;
    ID3D11Texture2D* back = nullptr;
    ID3D11RenderTargetView* rtv = nullptr;
    swap->GetBuffer(0, IID_PPV_ARGS(&back));
    dev->CreateRenderTargetView(back, nullptr, &rtv);
    back->Release();

    ImGui::CreateContext();
    ImGuiIO& io = ImGui::GetIO();
    io.IniFilename = nullptr;
    ImFont* font = io.Fonts->AddFontFromFileTTF("C:\\Windows\\Fonts\\tahoma.ttf", 18.0f, nullptr,
                                                io.Fonts->GetGlyphRangesThai());
    ApplyTheme();
    ImGui_ImplWin32_Init(hwnd);
    ImGui_ImplDX11_Init(dev, ctx);
    ShowWindow(hwnd, show);
    Refresh();

    MSG msg{};
    while (msg.message != WM_QUIT) {
        if (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
            TranslateMessage(&msg);
            DispatchMessageW(&msg);
            continue;
        }
        ImGui_ImplDX11_NewFrame();
        ImGui_ImplWin32_NewFrame();
        ImGui::NewFrame();
        DrawUI(font);
        ImGui::Render();
        ctx->OMSetRenderTargets(1, &rtv, nullptr);
        ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
        swap->Present(1, 0);
    }

    ImGui_ImplDX11_Shutdown();
    ImGui_ImplWin32_Shutdown();
    ImGui::DestroyContext();
    rtv->Release(); swap->Release(); ctx->Release(); dev->Release();
    return 0;
}
