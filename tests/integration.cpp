// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "model.h"
#include <shellapi.h>
#include <mmsystem.h>
#include <strsafe.h>
#include "renderer.h"

// Use the native menu tree and its real event handler. Substitute only the
// choice normally returned by Windows, without focusing apps or moving the mouse.
static UINT wanted;
static int errors = 0;
static void check(bool good, const char *label) {
    LOG("%s %s\n", good ? "ok" : "FAIL", label);
    if (!good) {
        errors++;
    }
}
static BOOL chooseMenu(HMENU menu, UINT flags, int, int, int, HWND, LPCRECT) {
    if (GetMenuState(menu, wanted, MF_BYCOMMAND) == (UINT)-1 || !(flags & TPM_RETURNCMD)) {
        errors++;
        return 0;
    }
    return wanted;
}
#define TrackPopupMenu chooseMenu
#define SetForegroundWindow(x) (TRUE)
#include "host.h"
#undef TrackPopupMenu
#undef SetForegroundWindow
static HWND fixture;
static bool active = true;
#define codex(hwnd) ((hwnd) == fixture)
#define GetForegroundWindow() (active ? fixture : nullptr)
#define wWinMain appMain
#include "main.cpp"
#undef wWinMain
#undef codex
#undef GetForegroundWindow
static int phase = 0;
static Renderer *tested;
static void choose(UINT id) {
    wanted = id;
    SendMessageW(surface, trayMsg, 1, WM_RBUTTONUP);
}
static UINT presents() {
    UINT n = 0;
    tested->swap->GetLastPresentCount(&n);
    return n;
}
static void CALLBACK advance(HWND, UINT, UINT_PTR timer, DWORD) {
    static UINT stoppedAt;
    switch (phase++) {
    case 0:
        check(trayOK && icon && IsWindowVisible(surface) && presents() > 1,
              "running with tray and visible overlay");
        check(SendMessageW(surface, WM_NCHITTEST, 0, 0) == HTTRANSPARENT, "mouse click through");
        SendMessageW(surface, trayMsg, 1, WM_LBUTTONUP);
        break;
    case 1:
        check(paused && !IsWindowVisible(surface) && !tracking,
              "pause hides overlay and disarms model reading");
        stoppedAt = presents();
        break;
    case 2:
        check(stoppedAt == presents(), "no new presents when paused");
        SendMessageW(surface, trayMsg, 1, WM_LBUTTONUP);
        break;
    case 3:
        check(!paused && IsWindowVisible(surface) && tracking && stoppedAt < presents(), "resume");
        choose(21);
        check(intensity == .21f, "reading brightness");
        choose(23);
        check(intensity == .51f, "bright");
        choose(22);
        check(intensity == .35f, "standard brightness");
        choose(32);
        check(targetRate == 60, "60 Hz option");
        choose(31);
        check(targetRate == 120, "120 Hz option");
        choose(12);
        break;
    case 4:
        check(forced == 1 && scene == 1 && !tracking, "Sol from menu");
        choose(13);
        choose(14);
        break;
    case 5:
        check(forced == 3 && scene == 1, "rapid switches queued without discontinuity");
        break;
    case 8:
        check(scene == 3 && forced == 3, "Terra from menu");
        active = false;
        break;
    case 9:
        check(!IsWindowVisible(surface) && !tracking, "inactive application suspends");
        stoppedAt = presents();
        break;
    case 10:
        check(presents() == stoppedAt, "zero extra frames in background");
        active = true;
        break;
    case 11:
        check(IsWindowVisible(surface) && presents() > stoppedAt, "application returned");
        choose(13);
        break;
    case 13:
        check(scene == 2, "Luna from menu");
        choose(11);
        break;
    case 17:
        check(scene == 0, "Astra from menu");
        choose(10);
        break;
    case 18:
        check(forced == -1 && tracking && trayOK, "model following reenabled");
        choose(41);
        break;
    case 19:
        check(paused && !IsWindowVisible(surface), "pause from context menu");
        choose(41);
        break;
    case 20:
        check(!paused && IsWindowVisible(surface), "resume from context menu");
        ShowWindow(fixture, SW_SHOWMINNOACTIVE);
        break;
    case 21:
        check(!IsWindowVisible(surface) && !tracking, "minimize hides overlay and stops model reading");
        ShowWindow(fixture, SW_SHOWNOACTIVATE);
        break;
    case 22:
        check(IsWindowVisible(surface), "restore after minimize");
        tested->release();
        check(tested->start(surface, 320, 200), "device recreation");
        break;
    case 23:
        LOG("New device first tick %u frames, visible=%d\n", presents(), IsWindowVisible(surface));
        break;
    case 24:
        LOG("New device after quiet interval %u frames, visible=%d\n", presents(),
            IsWindowVisible(surface));
        check(IsWindowVisible(surface) && presents() > 1, "recreated device draws");
        KillTimer(nullptr, timer);
        choose(43);
        break;
    }
}
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    logfile = _wfopen(L"integration.log", L"w");
    WNDCLASSW c = {};
    c.lpszClassName = L"OrbitFixture";
    c.hInstance = h;
    c.lpfnWndProc = DefWindowProcW;
    c.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    RegisterClassW(&c);
    fixture = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE, c.lpszClassName, L"Starfield QA",
                              WS_POPUP, -450, -340, 320, 200, nullptr, nullptr, h, nullptr);
    SetWindowPos(fixture, nullptr, -450, -340, 320, 200,
                 SWP_SHOWWINDOW | SWP_NOACTIVATE | SWP_NOZORDER);
    surface = makeWindow(h);
    {
        Renderer r;
        tested = &r;
        if (!r.start(surface, 320, 200)) {
            return 5;
        }
        SetTimer(nullptr, 0, 365, advance);
        int result = run(r, false);
        check(result == 0 && quit && !trayOK, "exit stops reader and removes tray");
    }
    DestroyWindow(surface);
    DestroyWindow(fixture);
    LOG("Errors %d\n", errors);
    CoUninitialize();
    return errors;
}
