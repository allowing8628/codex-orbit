// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#include "host.h"
int WINAPI wWinMain(HINSTANCE h, HINSTANCE, PWSTR, int) {
    SetProcessDpiAwarenessContext(DPI_AWARENESS_CONTEXT_PER_MONITOR_AWARE_V2);
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    logfile = _wfopen(L"stability.log", L"w");
    preview = true;
    surface = makeWindow(h);
    int failures = 0;
    {
        Renderer r;
        if (!r.start(surface, 1440, 900)) {
            return 1;
        }
        scene = previous = 0;
        forced = 0;
        auto s = stateFor(1440, 900, 0, 1, 720, 450, 0, 0, 0, true);
        int times[] = {0, 3600, 21600, 86400};
        for (int sec : times) {
            for (int i = 0; i < 2; i++) {
                s.t = sec + 6 * i;
                wchar_t name[64];
                swprintf(name, 64, L"sample-%d.bmp", sec + 6 * i);
                if (!r.draw(s) || !r.shot(name)) {
                    return 2;
                }
            }
        }
        for (int i = 1; i <= 2; i++) {
            for (int j = 0; j < 5; j++) {
                s.t = 600.0f + j * .08f;
                s.prior = i;
                s.transition = fminf(1.f, (1.12f + j * .08f) / 1.35f);
                wchar_t name[64];
                swprintf(name, 64, L"join-%d-%d.bmp", i, j);
                if (!r.draw(s) || !r.shot(name)) {
                    return 3;
                }
            }
        }
        if (!r.resize(960, 1200)) {
            return 8;
        }
        for (int j = 0; j < 4; j++) {
            scene = previous = j;
            State sample = stateFor(960, 1200, 0, 1, 536, 570, 0, 0, 1, false);
            wchar_t name[64];
            swprintf(name, 64, L"alpha-%d.bmp", j);
            if (!r.draw(sample) || !r.shot(name)) {
                return 9;
            }
        }
        auto key = [&](UINT vk, int expected) {
            SendMessageW(surface, WM_KEYDOWN, vk, 0);
            LOG("key %d -> %d expected %d\n", vk, forced, expected);
            failures += forced != expected;
        };
        for (int i = 0; i < 4; i++) {
            key('1' + i, i);
        }
        key(VK_RIGHT, 0);
        key(VK_LEFT, 3);
        key(VK_SPACE, 0);
        key(VK_ESCAPE, 0);
        failures += !quit;
    }
    DestroyWindow(surface);
    CoUninitialize();
    LOG("Preview key failures %d\n", failures);
    return failures;
}
