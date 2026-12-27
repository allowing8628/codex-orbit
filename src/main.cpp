// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "host.h"

static volatile LONG selected = 0, tracking = 0;
static HANDLE stopped = nullptr;
static unsigned __stdcall modelReader(void *) {
    ModelSource m;
    m.init();
    int before = -1;
    bool resume = true;
    do {
        if (!InterlockedCompareExchange(&tracking, 0, 0)) {
            resume = true;
            continue;
        }
        int i = m.read(resume);
        resume = false;
        InterlockedExchange(&selected, i);
        if (i != before) {
            LOG("Model index %d (thread=%d default=%d recent=%d)\n", i, m.threadScene, m.pref,
                m.recent);
        }
        before = i;
    } while (WaitForSingleObject(stopped, 500) == WAIT_TIMEOUT);
    return 0;
}
static int snapshots(Renderer &r) {
    for (int i = 0; i < 4; i++) {
        scene = previous = i;
        auto s = stateFor(1440, 900, 0, 1, 730, 410, 0, 0, 0, true);
        wchar_t buf[64];
        swprintf(buf, 64, L"%ls.bmp", names[i]);
        if (!r.draw(s) || !r.shot(buf)) {
            return 3;
        }
        if (i == 0) {
            for (int j = 1; j <= 3; j++) {
                s.t = 6.f * j;
                swprintf(buf, 64, L"orbit-%d.bmp", j);
                if (!r.draw(s) || !r.shot(buf)) {
                    return 4;
                }
            }
            for (int j = 0; j <= 12; j++) {
                s.t = 1.00f + j * .05f;
                s.transition = fmin(1.f, s.t / 1.35f);
                s.prior = 3;
                swprintf(buf, 64, L"enter-%d.bmp", j);
                if (!r.draw(s) || !r.shot(buf)) {
                    return 4;
                }
            }
            s.t = 0;
            s.prior = 0;
            s.transition = 1;
        }
        s.focus = 1;
        s.mouseX = 940;
        s.mouseY = 310;
        swprintf(buf, 64, L"%ls-spot.bmp", names[i]);
        if (!r.draw(s) || !r.shot(buf)) {
            return 4;
        }
        s.prior = (float)((i + 3) % 4);
        s.transition = .53f;
        swprintf(buf, 64, L"%ls-shift.bmp", names[i]);
        if (!r.draw(s) || !r.shot(buf)) {
            return 5;
        }
    }
    LOG("Snapshots complete\n");
    return 0;
}
static bool fit(RECT rect, Renderer &r) {
    int w = rect.right - rect.left, h = rect.bottom - rect.top;
    if (w <= 0 || h <= 0) {
        return false;
    }
    if (!preview) {
        RECT old;
        GetWindowRect(surface, &old);
        if (!IsWindowVisible(surface) || !(GetWindowLongW(surface, GWL_EXSTYLE) & WS_EX_TOPMOST) ||
            !EqualRect(&rect, &old)) {
            if (!SetWindowPos(surface, HWND_TOPMOST, rect.left, rect.top, w, h,
                              SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER)) {
                return false;
            }
        }
    }
    return r.resize(w, h);
}
static int benchmark(Renderer &r, HINSTANCE h, bool full) {
    int w = GetSystemMetrics(SM_CXSCREEN), height = GetSystemMetrics(SM_CYSCREEN);
    if (!full) {
        w = 680;
        height = 426;
    }
    int ww = full ? 394 : w, hh = full ? 246 : height;
    WNDCLASSW baseClass = {};
    baseClass.hInstance = h;
    baseClass.hbrBackground = (HBRUSH)GetStockObject(BLACK_BRUSH);
    baseClass.lpszClassName = L"OrbitProbe";
    baseClass.lpfnWndProc = DefWindowProcW;
    RegisterClassW(&baseClass);
    HWND dummy = CreateWindowExW(WS_EX_TOOLWINDOW | WS_EX_NOACTIVATE | WS_EX_TOPMOST, L"OrbitProbe",
                                 L"Orbit Test", WS_POPUP, 0, 0, ww, hh, nullptr, nullptr, h, nullptr);
    HWND fg = GetForegroundWindow();
    ShowWindow(dummy, SW_SHOWNOACTIVATE);
    UpdateWindow(dummy);
    ShowWindow(surface, SW_SHOWNOACTIVATE);
    LOG("Bench %dx%d, viewport=%dx%d\n", w, height, ww, hh);
    if (full) {
        SetWindowPos(surface, HWND_TOPMOST, 0, 0, ww, hh,
                     SWP_NOACTIVATE | SWP_SHOWWINDOW | SWP_NOOWNERZORDER);
        if (!r.resize(w, height)) {
            return 22;
        }
        D2D_MATRIX_3X2_F m = {};
        m._11 = float(ww) / w;
        m._22 = float(hh) / height;
        r.visual->SetTransform(m);
        r.dc->Commit();
    }
    Clock clock;
    Metrics stats;
    bool ok = true;
    double t0 = now();
    for (int j = 0; j < 4 && !quit; j++) {
        scene = previous = j;
        bool measuring = false;
        double base = now();
        bool tested = false;
        while (pump()) {
            double t = now();
            if (t - base > (full ? 6.4 : 1.35)) {
                break;
            }
            if (!measuring && t - base > .35) {
                stats.reset(r);
                measuring = true;
            }
            RECT rct = bounds(dummy);
            if (!full && !fit(rct, r)) {
                return 3;
            }
            float cur = (float)(t - t0);
            auto s = stateFor(w, height, cur, 1, w * (.5f + .25f * cosf(cur)),
                              height * (.5f + .2f * sinf(cur)), 0, 0, 1);
            if (r.ready) {
                WaitForSingleObject(r.ready, 100);
            }
            if (!r.draw(s) || !r.present()) {
                return 4;
            }
            if (!tested && t - base > .24) {
                POINT pt = {int(s.centerX * ww / w), int(s.centerY * hh / height)};
                bool through = WindowFromPoint(pt) == dummy;
                bool focusOK = GetForegroundWindow() != surface;
                COLORREF pixel = CLR_INVALID;
                LOG("hitOverlay=%d dummyVisible=%d overlayVisible=%d style=%lx  ",
                    WindowFromPoint(pt) == surface, IsWindowVisible(dummy), IsWindowVisible(surface),
                    (long)GetWindowLongW(surface, GWL_EXSTYLE));
                if (through || WindowFromPoint(pt) == surface) {
                    HDC d = GetDC(nullptr);
                    pixel = GetPixel(d, pt.x, pt.y);
                    ReleaseDC(nullptr, d);
                }
                LOG("%ls hit=%d noFocus=%d center=%06lx\n", names[j], through, focusOK,
                    (unsigned long)pixel);
                ok = ok && through && focusOK && pixel != 0 && pixel != CLR_INVALID;
                tested = true;
            }
            clock.pace();
            if (measuring) {
                stats.step(r);
            }
        }
        stats.report();
    }
    for (int i = 0; i < 3; i++) {
        SetWindowPos(dummy, HWND_NOTOPMOST, 90 + i * 51, 90 + i * 30, 700 + i * 110, 500 + i * 50,
                     SWP_NOACTIVATE);
        RECT goal = bounds(dummy);
        if (!fit(goal, r)) {
            return 5;
        }
        State s = stateFor(r.width, r.height, 0, 1, 20, 40, 0, 0, 0);
        if (!r.draw(s) || !r.present()) {
            return 6;
        }
        RECT got = bounds(surface);
        LOG("Follow resize: %d\n", EqualRect(&goal, &got));
        ok = ok && EqualRect(&goal, &got);
    }
    ShowWindow(dummy, SW_SHOWMINNOACTIVE);
    if (IsIconic(dummy)) {
        ShowWindow(surface, SW_HIDE);
    }
    LOG("Minimized hidden=%d; original foreground=%d; composite=%d\n", !IsWindowVisible(surface),
        fg == GetForegroundWindow(), ok);
    DestroyWindow(dummy);
    return ok ? 0 : 7;
}
static int run(Renderer &r, bool measure, bool tour = false) {
    HANDLE reader = nullptr;
    ModelSource m;
    m.init();
    scene = previous = m.read();
    selected = scene;
    if (!preview && !measure) {
        trayRestart = RegisterWindowMessageW(L"TaskbarCreated");
        tray(NIM_ADD);
        stopped = CreateEventW(nullptr, TRUE, FALSE, nullptr);
        if (stopped) {
            reader = (HANDLE)_beginthreadex(nullptr, 0, modelReader, nullptr, 0, nullptr);
        }
        LOG("Tray=%d reader=%d\n", trayOK, reader != nullptr);
        if (!trayOK || !reader) {
            if (stopped) {
                SetEvent(stopped);
                if (reader) {
                    WaitForSingleObject(reader, INFINITE);
                    CloseHandle(reader);
                }
                CloseHandle(stopped);
                stopped = nullptr;
            }
            tray(NIM_DELETE);
            return 12;
        }
    }
    if (preview) {
        forced = scene;
        ShowWindow(surface, SW_SHOWNORMAL);
        if (!IsWindowVisible(surface)) {
            ShowWindow(surface, SW_SHOWNORMAL);
        }
    }
    double t0 = now(), start = t0, last = t0, sim = 0;
    bool shown = false;
    HWND lastHost = nullptr, candidate = nullptr;
    double nextCheck = 0;
    float mx = 0, my = 0, inside = 0, vx = 0, vy = 0;
    Clock clock;
    Metrics stats;
    int titleMode = -1;
    int result = 0;
    bool testStarted = false;
    double lastReset = -100;
    auto recover = [&]() {
        if (measure || now() - lastReset < 5.) {
            return false;
        }
        lastReset = now();
        LOG("Recreating graphics device\n");
        r.release();
        Sleep(180);
        return r.start(surface, 1440, 900);
    };
    while (pump()) {
        double t = now();
        if (measure && t - t0 > 540) {
            break;
        }
        HWND host = preview ? surface : GetForegroundWindow();
        if (host != candidate || t >= nextCheck) {
            candidate = host;
            nextCheck = t + 1;
            lastHost = preview || codex(host) ? host : nullptr;
        }
        InterlockedExchange(&tracking, !paused && lastHost && forced < 0 && !IsIconic(lastHost));

        if (paused || !lastHost || !IsWindowVisible(host) || IsIconic(host)) {
            if (!preview && shown) {
                ShowWindow(surface, SW_HIDE);
                shown = false;
                LOG("Hidden, drawing suspended\n");
            }
            if (measure && testStarted) {
                break;
            }
            MsgWaitForMultipleObjects(0, nullptr, FALSE, 125, QS_ALLINPUT);
            last = now();
            continue;
        }
        RECT b = bounds(host);
        int w = b.right - b.left, h = b.bottom - b.top;
        if (w < 280 || h < 180) {
            if (!preview) {
                ShowWindow(surface, SW_HIDE);
            }
            shown = false;
            Sleep(125);
            continue;
        }
        if (!fit(b, r)) {
            if (recover()) {
                continue;
            }
            result = 8;
            break;
        }
        if (!shown) {
            LOG("Visible %dx%d, model=%ls\n", w, h, names[scene]);
            shown = true;
            start = t;
            last = t;
        }
        int chosen = forced < 0 ? int(InterlockedCompareExchange(&selected, 0, 0)) : forced;
        if (tour) {
            chosen = (int((t - start) / 4.2) + selected) % 4;
        }
        if (scene != chosen && t - changed >= 1.35) {
            setScene(chosen);
            if (!measure) {
                tray(NIM_MODIFY);
            }
        }
        if (preview && titleMode != scene) {
            wchar_t title[160];
            StringCchPrintfW(title, 160,
                             L"星轨   ·   %ls  %ls       1–4 切换天体     方向键翻页     Esc 关闭",
                             names[scene], bodies[scene]);
            SetWindowTextW(surface, title);
            titleMode = scene;
        }
        double dt = fmin(.05, fmax(.0001, t - last));
        last = t;
        sim += dt;
        POINT p;
        GetCursorPos(&p);
        bool here = PtInRect(&b, p);
        float ax = float(p.x - b.left), ay = float(p.y - b.top), ease = 1 - expf(-dt * 22);
        if (here && inside < .02f) {
            mx = ax;
            my = ay;
        }
        float dx = here ? ax - mx : 0, dy = here ? ay - my : 0;
        inside += ((here ? 1.f : 0.f) - inside) * ease;
        vx += ((float)fmax(-890., fmin(890., dx * 8.)) - vx) * ease;
        vy += ((float)fmax(-890., fmin(890., dy * 8.)) - vy) * ease;
        mx += dx * ease;
        my += dy * ease;
        State s =
            stateFor(w, h, (float)sim, fmin(1., (t - changed) / 1.35), mx, my, vx, vy, inside, preview);
        if (r.ready) {
            WaitForSingleObject(r.ready, 100);
        }
        if (!r.draw(s) || !r.present()) {
            if (recover()) {
                continue;
            }
            result = 9;
            break;
        }
        clock.pace();
        if (measure) {
            if (!testStarted && t - start > .65) {
                stats.reset(r);
                testStarted = true;
            } else if (testStarted) {
                stats.step(r);
            }
            if (t - start > (tour ? 17.45 : 6.7)) {
                break;
            }
        }
    }
    if (measure) {
        if (!testStarted) {
            LOG("Target was not active\n");
            result = 10;
        } else {
            stats.report();
            LOG("foregroundStillMatches=%d hitBypasses=%d\n", GetForegroundWindow() == lastHost,
                WindowFromPoint(POINT{int(r.width / 2) + bounds(surface).left,
                                      int(r.height / 2) + bounds(surface).top}) != surface);
        }
    }
    if (!preview && !measure) {
        tray(NIM_DELETE);
    }
    if (stopped) {
        SetEvent(stopped);
        WaitForSingleObject(reader, INFINITE);
        CloseHandle(reader);
        CloseHandle(stopped);
        stopped = nullptr;
    }
    return result;
}
int WINAPI wWinMain(HINSTANCE ins, HINSTANCE, PWSTR cmd, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    SetDefaultDllDirectories(LOAD_LIBRARY_SEARCH_SYSTEM32);
    wchar_t folder[MAX_PATH];
    DWORD length = GetModuleFileNameW(nullptr, folder, MAX_PATH);
    if (!length || length >= MAX_PATH) {
        return 1;
    }
    auto slash = wcsrchr(folder, L'\\');
    if (!slash) {
        return 1;
    }
    *slash = 0;
    if (!SetCurrentDirectoryW(folder)) {
        return 1;
    }
    if (!wcscmp(cmd, L"/stop")) {
        HWND layer = FindWindowW(L"CelestialOrbitLayerV1", L"Orbit · Codex");
        if (layer) {
            PostMessageW(layer, WM_APP + 13, 0, 0);
        }
        return layer ? 0 : 1;
    }
    if (!wcscmp(cmd, L"/fixtureloop")) {
        ModelSource m;
        m.init(L"fixture");
        while (getchar() != EOF) {
            printf("%d\n", m.read());
            fflush(stdout);
        }
        return 0;
    }
    bool snap = !wcscmp(cmd, L"/shots");
    bool bench = !wcscmp(cmd, L"/bench") || !wcscmp(cmd, L"/bench long");
    bool measure = !wcscmp(cmd, L"/live") || !wcscmp(cmd, L"/live tour");
    bool probe = !wcscmp(cmd, L"/probe") || !wcscmp(cmd, L"/probe fixture");
    preview = !wcscmp(cmd, L"/preview") || !wcscmp(cmd, L"/preview /debug");
    if (!snap && !bench && !measure && !probe) {
        HANDLE mutex =
            CreateMutexW(nullptr, FALSE, preview ? L"Local\\OrbitViewer-v1" : L"Local\\OrbitCodex-v1");
        if (mutex && GetLastError() == ERROR_ALREADY_EXISTS) {
            if (!preview) {
                wchar_t path[MAX_PATH];
                GetModuleFileNameW(nullptr, path, MAX_PATH);
                ShellExecuteW(nullptr, L"open", path, L"/preview", nullptr, SW_SHOWNORMAL);
            }
            return 0;
        }
    }
    if (snap || bench || measure || probe || wcsstr(cmd, L"/debug")) {
        logfile = _wfopen(snap      ? L"check.log"
                          : bench   ? L"bench.log"
                          : measure ? L"live.log"
                          : probe   ? L"model.log"
                          : preview ? L"preview.log"
                                    : L"Orbit.log",
                          L"w");
    }
    if (probe) {
        ModelSource m;
        m.init(wcsstr(cmd, L"fixture") ? L"fixture" : nullptr);
        int i = m.read();
        LOG("Read model=%d thread=%d default=%d recent=%d\n", i, m.threadScene, m.pref, m.recent);
        return 0;
    }
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    surface = makeWindow(ins);
    if (!surface) {
        return 1;
    }
    int status;
    {
        Renderer r;
        if (!r.start(surface, 1440, 900)) {
            if (!logfile) {
                MessageBoxW(nullptr, L"请检查显卡是否支持 Direct3D 11，或重新启动星轨。",
                            L"星轨无法启动", MB_ICONERROR);
            }
            return 2;
        }
        if (snap) {
            status = snapshots(r);
        } else if (bench) {
            status = benchmark(r, ins, wcsstr(cmd, L"long"));
        } else {
            status = run(r, measure, wcsstr(cmd, L"tour") != nullptr);
        }
    }
    DestroyWindow(surface);
    CoUninitialize();
    LOG("Exit %d\n", status);
    return status;
}
