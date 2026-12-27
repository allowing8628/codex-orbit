// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include "model.h"
#include <process.h>
#include "renderer.h"
#include <shellapi.h>
#include <mmsystem.h>
#include <strsafe.h>

constexpr UINT trayMsg = WM_APP + 10;
static HWND surface = nullptr;
static UINT trayRestart;
static bool quit = false, paused = false, preview = false;
static int forced = -1, scene = 0, previous = 0, targetRate = 120;
static float intensity = .35f;
static double changed = -100;
static NOTIFYICONDATAW ni = {};
static HICON icon;
void setScene(int m) {
    if (m == scene || m < 0 || m > 3) {
        return;
    }
    previous = scene;
    scene = m;
    changed = now();
    LOG("scene %ls\n", names[scene]);
}
static bool trayOK = false;
void tray(DWORD msg) {
    if (preview || !surface) {
        return;
    }
    ni.cbSize = sizeof ni;
    ni.hWnd = surface;
    ni.uID = 1;
    ni.uFlags = NIF_ICON | NIF_MESSAGE | NIF_TIP;
    ni.uCallbackMessage = trayMsg;
    ni.hIcon = icon;
    StringCchPrintfW(ni.szTip, 128, L"星轨 Orbit   ·   %ls %ls   ·   %ls   ·   %d FPS", names[scene],
                     bodies[scene],
                     paused       ? L"暂停"
                     : forced < 0 ? L"跟随模型"
                                  : L"手动",
                     targetRate);
    if (msg == NIM_ADD || msg == NIM_MODIFY) {
        trayOK = Shell_NotifyIconW(msg, &ni) != FALSE;
        if (!trayOK && msg == NIM_MODIFY) {
            trayOK = Shell_NotifyIconW(NIM_ADD, &ni) != FALSE;
        }
    } else if (msg == NIM_DELETE) {
        Shell_NotifyIconW(msg, &ni);
        trayOK = false;
    }
}
void apply(int id);
void menu() {
    HMENU popup = CreatePopupMenu();
    auto choice = [&](UINT id, const wchar_t *text, bool check) {
        AppendMenuW(popup, MF_STRING | (check ? MF_CHECKED : 0), id, text);
    };
    auto sep = [&]() { AppendMenuW(popup, MF_SEPARATOR, 0, L""); };
    if (!preview) {
        choice(10, L"自动跟随当前模型", forced < 0);
        sep();
    }
    for (int i = 0; i < 4; i++) {
        wchar_t label[54];
        StringCchPrintfW(label, 54, L"%ls     %ls", names[i], bodies[i]);
        choice(11 + i, label, forced == i);
    }
    sep();
    if (!preview) {
        choice(21, L"阅读亮度", intensity < .29f);
        choice(22, L"标准亮度", intensity > .29f && intensity < .45f);
        choice(23, L"明亮", intensity > .45f);
        sep();
    }
    choice(31, L"120 FPS", targetRate == 120);
    choice(32, L"60 FPS", targetRate == 60);
    sep();
    if (!preview) {
        choice(41, paused ? L"恢复显示" : L"暂停并隐藏", paused);
        choice(42, L"打开全亮度预览", false);
    }
    choice(43, L"退出", false);
    POINT pt;
    GetCursorPos(&pt);
    SetForegroundWindow(surface);
    int id = TrackPopupMenu(popup, TPM_RETURNCMD | TPM_RIGHTBUTTON | TPM_NONOTIFY, pt.x, pt.y, 0,
                            surface, nullptr);
    DestroyMenu(popup);
    PostMessageW(surface, WM_NULL, 0, 0);
    if (id) {
        apply(id);
    }
}
void apply(int id) {
    if (id >= 10 && id <= 14) {
        forced = id - 11;
        paused = false;
    }
    if (id == 21) {
        intensity = .21f;
    }
    if (id == 22) {
        intensity = .35f;
    }
    if (id == 23) {
        intensity = .51f;
    }
    if (id == 31 || id == 32) {
        targetRate = id == 31 ? 120 : 60;
    }
    if (id == 41) {
        paused = !paused;
    }
    if (id == 42) {
        wchar_t path[MAX_PATH];
        GetModuleFileNameW(nullptr, path, MAX_PATH);
        ShellExecuteW(nullptr, L"open", path, L"/preview", nullptr, SW_SHOWNORMAL);
    }
    if (id == 43) {
        quit = true;
    }
    tray(NIM_MODIFY);
}
LRESULT CALLBACK procedure(HWND hwnd, UINT msg, WPARAM w, LPARAM l) {
    if (msg == WM_APP + 13) {
        quit = true;
        return 0;
    }
    if (msg == trayRestart && trayRestart) {
        tray(NIM_ADD);
        return 0;
    }
    switch (msg) {
    case WM_NCHITTEST:
        if (!preview) {
            return HTTRANSPARENT;
        }
        break;
    case WM_MOUSEACTIVATE:
        if (!preview) {
            return MA_NOACTIVATE;
        }
        break;
    case WM_ERASEBKGND:
        return 1;
    case WM_CLOSE:
        quit = true;
        return 0;
    case WM_ENDSESSION:
        if (w) {
            quit = true;
        }
        return 0;
    case WM_DESTROY:
        quit = true;
        return 0;
    case trayMsg:
        if (l == WM_RBUTTONUP && !preview) {
            menu();
        } else if (l == WM_LBUTTONUP) {
            paused = !paused;
            tray(NIM_MODIFY);
        }
        return 0;
    case WM_KEYDOWN:
        if (preview) {
            if (w == VK_ESCAPE) {
                quit = true;
            }
            if (w >= '1' && w <= '4') {
                forced = int(w - '1');
            }
            if (w == VK_LEFT) {
                forced = (forced + 3) % 4;
            }
            if (w == VK_RIGHT || w == VK_SPACE) {
                forced = (forced + 1) % 4;
            }
        }
        break;
    case WM_RBUTTONUP:
        if (preview) {
            menu();
        }
        return 0;
    case WM_DPICHANGED:
        if (preview) {
            RECT r = *(RECT *)l;
            SetWindowPos(hwnd, nullptr, r.left, r.top, r.right - r.left, r.bottom - r.top,
                         SWP_NOZORDER | SWP_NOACTIVATE);
        }
        return 0;
    }
    return DefWindowProcW(hwnd, msg, w, l);
}
bool pump() {
    MSG msg;
    while (PeekMessageW(&msg, nullptr, 0, 0, PM_REMOVE)) {
        if (msg.message == WM_QUIT) {
            quit = true;
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return !quit;
}
RECT bounds(HWND window) {
    RECT r = {};
    GetClientRect(window, &r);
    MapWindowPoints(window, nullptr, (POINT *)&r, 2);
    return r;
}
bool codex(HWND w) {
    if (!w || !IsWindowVisible(w) || IsIconic(w)) {
        return false;
    }
    DWORD id = 0;
    GetWindowThreadProcessId(w, &id);
    HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, id);
    if (!p) {
        return false;
    }
    wchar_t path[2048] = {};
    DWORD n = 2048;
    bool ok = QueryFullProcessImageNameW(p, 0, path, &n);
    CloseHandle(p);
    if (!ok) {
        return false;
    }
    CharLowerBuffW(path, n);
    return wcsstr(path, L"\\windowsapps\\openai.codex_") &&
           (wcsstr(path, L"\\app\\chatgpt.exe") || wcsstr(path, L"\\app\\codex.exe"));
}
HWND makeWindow(HINSTANCE h) {
    icon = LoadIconW(h, MAKEINTRESOURCEW(1));
    if (!icon) {
        icon = LoadIconW(nullptr, IDI_APPLICATION);
    }
    WNDCLASSW wc = {};
    wc.lpfnWndProc = procedure;
    wc.hInstance = h;
    wc.lpszClassName = L"CelestialOrbitLayerV1";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    wc.hIcon = icon;
    RegisterClassW(&wc);
    DWORD ex = WS_EX_NOREDIRECTIONBITMAP;
    if (!preview) {
        ex |= WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOOLWINDOW;
    }
    RECT r;
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &r, 0);
    int w = (r.right - r.left) * 4 / 5, hgt = (r.bottom - r.top) * 4 / 5;
    HWND hwnd = CreateWindowExW(ex, wc.lpszClassName, preview ? L"Orbit Preview" : L"Orbit · Codex",
                                preview ? WS_OVERLAPPEDWINDOW : WS_POPUP, r.left + w / 8,
                                r.top + hgt / 8, w, hgt, nullptr, nullptr, h, nullptr);
    if (!preview) {
        SetLayeredWindowAttributes(hwnd, 0, 255, LWA_ALPHA);
    }
    return hwnd;
}
struct Clock {
    HANDLE alarm = CreateWaitableTimerExW(nullptr, nullptr, 0x2, TIMER_ALL_ACCESS);
    double tick = 0;
    Clock() {
        if (!alarm) {
            alarm = CreateWaitableTimerW(nullptr, FALSE, nullptr);
        }
        timeBeginPeriod(1);
    }
    ~Clock() {
        if (alarm) {
            CloseHandle(alarm);
        }
        timeEndPeriod(1);
    }
    void pace() {
        double delta = 1. / targetRate;
        // A late frame is already paced. Do not delay it by a second interval.
        double t = now();
        if (t - tick > delta * 2) {
            tick = t;
            return;
        }
        tick += delta;
        double wait = tick - t;
        if (wait > .00018 && alarm) {
            LARGE_INTEGER t;
            t.QuadPart = -(LONGLONG)((wait - .00014) * 1e7);
            if (SetWaitableTimer(alarm, &t, 0, nullptr, nullptr, FALSE)) {
                WaitForSingleObject(alarm, 32);
            }
        }
        while (now() < tick) {
            YieldProcessor();
        }
    }
};
State stateFor(int w, int h, float t, float b, float x, float y, float vx, float vy, float inside,
               bool full = false) {
    float cx = w * (full ? .5f : .56f), cy = h * (full ? .5f : .475f);
    float r = fminf(h * .456f, w * (full ? .465f : .408f));
    State st = {(float)w,     (float)h,        t, full ? 1.f : intensity, x,  y,  vx, vy,
                (float)scene, (float)previous, b, full ? 1.f : 0.f,       cx, cy, r,  inside};
    return st;
}
// Sample DXGI's last displayed frame several times per refresh, independently of submissions.
struct Scan {
    IDXGISwapChain2 *swap = nullptr;
    volatile LONG stop = 0;
    HANDLE thread = nullptr;
    UINT unique = 0, observed = 0, jumps = 0, missed = 0, maxGap = 0;
    double samplingGap = 0, previous = 0;
    static unsigned __stdcall run(void *data) {
        auto &a = *(Scan *)data;
        DXGI_FRAME_STATISTICS prev = {};
        double latest = 0;
        while (!InterlockedCompareExchange(&a.stop, 0, 0)) {
            DXGI_FRAME_STATISTICS cur = {};
            if (SUCCEEDED(a.swap->GetFrameStatistics(&cur))) {
                double t = now();
                if (latest > 0) {
                    a.samplingGap = fmax(a.samplingGap, t - latest);
                }
                latest = t;
                if (prev.PresentCount && cur.PresentCount != prev.PresentCount) {
                    a.unique++;
                    if (cur.PresentCount > prev.PresentCount + 1) {
                        a.jumps++;
                        a.missed += cur.PresentCount - prev.PresentCount - 1;
                    }
                    a.maxGap = (UINT)fmax(a.maxGap, cur.PresentRefreshCount - prev.PresentRefreshCount);
                }
                a.observed++;
                prev = cur;
            }
            Sleep(1);
        }
        return 0;
    }
    void start(IDXGISwapChain2 *s) {
        swap = s;
        thread = (HANDLE)_beginthreadex(nullptr, 0, run, this, 0, nullptr);
    }
    void end(double duration) {
        if (!thread) {
            return;
        }
        InterlockedExchange(&stop, 1);
        WaitForSingleObject(thread, INFINITE);
        CloseHandle(thread);
        thread = nullptr;
        LOG("Display sampled: unique=%u rate=%.3f jumps=%u skippedIDs=%u maxRefreshGap=%u polls=%u "
            "maxPollGapMs=%.3f\n",
            unique, unique / duration, jumps, missed, maxGap, observed, samplingGap * 1000.);
    }
};
struct Metrics {
    Scan scan;
    ~Metrics() {
        if (scan.thread) {
            scan.end(fmax(.001, now() - t0));
        }
    }

    double t0 = 0, last = 0, dt[5000] = {};
    int count = 0;
    DXGI_FRAME_STATISTICS start = {}, end = {};
    int samples = 0, changes = 0;
    UINT lastPresented = 0;
    void reset(Renderer &r) {
        count = samples = changes = 0;
        scan = Scan();
        scan.start(r.swap);
        t0 = last = now();
        r.swap->GetFrameStatistics(&start);
        lastPresented = start.PresentCount;
    }
    void step(Renderer &r) {
        double t = now();
        if (count < 5000) {
            dt[count++] = (t - last) * 1000;
        }
        last = t;
        DXGI_FRAME_STATISTICS fs = {};
        if (SUCCEEDED(r.swap->GetFrameStatistics(&fs))) {
            end = fs;
            samples++;
            if (fs.PresentCount != lastPresented) {
                changes++;
            }
            lastPresented = fs.PresentCount;
        }
    }
    void report() {
        if (!count) {
            if (scan.thread) {
                scan.end(1);
            }
            return;
        }
        scan.end(last - t0);
        qsort(dt, count, sizeof(double), [](const void *x, const void *y) {
            double a = *(double *)x, b = *(double *)y;
            return a < b ? -1 : a > b;
        });
        double elapsed = last - t0;
        LOG("%ls frames=%d duration=%.3f present/s=%.3f p50=%.3f p95=%.3f p99=%.3f max=%.3f stats=%d "
            "observedChanges=%d countDelta=%u refreshDelta=%u\n",
            names[scene], count, elapsed, count / elapsed, dt[count / 2], dt[(int)(count * .95)],
            dt[(int)(count * .99)], dt[count - 1], samples, changes,
            end.PresentCount - start.PresentCount, end.PresentRefreshCount - start.PresentRefreshCount);
    }
};
