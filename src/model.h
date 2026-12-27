// SPDX-License-Identifier: LicenseRef-MITNC-1.0
#pragma once
#include <windows.h>
#include <wchar.h>
#include <stdio.h>
#include <ctype.h>
#include <stdint.h>
#include <math.h>
#include <stdlib.h>
#include <string.h>
static const wchar_t *names[] = {L"Astra", L"Sol", L"Luna", L"Terra"};
static const wchar_t *bodies[] = {L"银河", L"太阳", L"月亮", L"地球"};
static FILE *logfile;
#define LOG(...)                                                                                       \
    do {                                                                                               \
        if (logfile) {                                                                                 \
            fprintf(logfile, __VA_ARGS__);                                                             \
            fflush(logfile);                                                                           \
        }                                                                                              \
    } while (0)
double now() {
    static LARGE_INTEGER hz = {};
    if (!hz.QuadPart) {
        QueryPerformanceFrequency(&hz);
    }
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return double(t.QuadPart) / hz.QuadPart;
}
bool family(const char *s, const char *key) {
    size_t n = strlen(key);
    for (const char *p = s; (p = strstr(p, key)); p++) {
        if ((p == s || p[-1] == '-') && (!p[n] || p[n] == '-')) {
            return true;
        }
    }
    return false;
}
int sceneId(const char *slug) {
    if (!slug || !*slug) {
        return -1;
    }
    char s[96] = {};
    int n = 0;
    while (n < 95 && slug[n] && slug[n] != '"' && slug[n] != 39 && slug[n] != ' ' && slug[n] != '\r' &&
           slug[n] != '\n') {
        s[n] = (char)tolower((unsigned char)slug[n]);
        ++n;
    }
    if (family(s, "astra")) {
        return 0;
    }
    if (family(s, "sol")) {
        return 1;
    }
    if (family(s, "luna") || family(s, "lunna") || !strcmp(s, "gpt-6")) {
        return 2;
    }
    if (family(s, "terra")) {
        return 3;
    }
    return -1;
}
struct ModelSource {
    wchar_t home[MAX_PATH] = {};
    HMODULE lib = nullptr;
    int (*open)(const char *, void **, int, const char *) = nullptr;
    int (*close)(void *) = nullptr;
    int (*prepare)(void *, const char *, int, void **, const char **) = nullptr;
    int (*step)(void *) = nullptr;
    int (*finalize)(void *) = nullptr;
    int (*bind)(void *, int, const char *, int, void *) = nullptr;
    const char *(*text)(void *, int) = nullptr;
    bool dbok = false;
    char lastRoute[96] = {};
    int pref = -1, threadScene = -1, recent = -1, active = -1;
    bool preferDefault = false;
    ~ModelSource() {
        if (lib) {
            FreeLibrary(lib);
        }
    }
    void init(const wchar_t *sample = nullptr) {
        if (sample) {
            lstrcpynW(home, sample, MAX_PATH);
        } else {
            DWORD count = GetEnvironmentVariableW(L"CODEX_HOME", home, MAX_PATH);
            if (count >= MAX_PATH) {
                home[0] = 0;
                return;
            }
            if (!count) {
                ExpandEnvironmentStringsW(L"%USERPROFILE%\\.codex", home, MAX_PATH);
            }
        }
        lib = LoadLibraryExW(L"winsqlite3.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
        if (!lib) {
            return;
        }
#define DBFN(member, id)                                                                               \
    member = (decltype(member))GetProcAddress(lib, "sqlite3_" #id);                                    \
    if (!member)                                                                                       \
    return
        DBFN(open, open_v2);
        DBFN(close, close);
        DBFN(prepare, prepare_v2);
        DBFN(step, step);
        DBFN(text, column_text);
        DBFN(finalize, finalize);
        DBFN(bind, bind_text);
#undef DBFN
        dbok = true;
    }
    bool field(const wchar_t *name, const char *sql, char *dst, int cap, const char *param = nullptr) {
        if (!dbok) {
            return false;
        }
        wchar_t path[512];
        swprintf(path, 512, L"%ls\\%ls", home, name);
        char p[1536];
        if (!WideCharToMultiByte(CP_UTF8, 0, path, -1, p, sizeof p, 0, 0)) {
            return false;
        }
        void *db = nullptr, *stmt = nullptr;
        bool ok = false;
        if (open(p, &db, 1, nullptr) == 0 && prepare(db, sql, -1, &stmt, nullptr) == 0) {
            if (param) {
                bind(stmt, 1, param, -1, nullptr);
            }
            if (step(stmt) == 100) {
                const char *s = text(stmt, 0);
                if (s && strlen(s) < (unsigned)cap) {
                    strcpy(dst, s);
                    ok = true;
                }
            }
        }
        if (stmt) {
            finalize(stmt);
        }
        if (db) {
            close(db);
        }
        return ok;
    }
    int defaultModel() {
        if (!home[0]) {
            return -1;
        }
        wchar_t path[512];
        swprintf(path, 512, L"%ls\\config.toml", home);
        FILE *f = _wfopen(path, L"rb");
        if (!f) {
            return -1;
        }
        char line[2048];
        int id = -1;
        while (fgets(line, sizeof line, f)) {
            const char *p = line + strspn(line, " \t");
            if (*p == '[') {
                break;
            }
            if (strncmp(p, "model", 5)) {
                continue;
            }
            p += 5;
            p += strspn(p, " \t");
            if (*p != '=') {
                continue;
            }
            p++;
            p += strspn(p, " \t");
            if (*p == '"' || *p == '\'') {
                id = sceneId(p + 1);
                break;
            }
        }
        fclose(f);
        return id;
    }
    // Read only the active route and model metadata. Never fetch message bodies.
    // A new thread wins over a stale MRU. A changed default can be ahead of the first send.
    int read(bool resume = false) {
        const wchar_t *global = L".codex-global-state.sqlite";
        char route[96] = {}, model[128] = {}, pick[128] = {};
        bool got = field(global,
                         "SELECT json_extract(value,'$.route') FROM settings WHERE "
                         "key='desktop-last-route-v1' LIMIT 1",
                         route, sizeof route);
        int d = defaultModel(), a = -1, b = -1;
        if (field(global,
                  "SELECT json_extract(value,'$[0].model') FROM settings WHERE "
                  "key='composer-recent-model-configurations-v1' LIMIT 1",
                  pick, sizeof pick)) {
            b = sceneId(pick);
        }
        if (got && !strncmp(route, "/local/", 7) && strlen(route + 7) == 36 &&
            strspn(route + 7, "0123456789ABCDEFabcdef-") == 36) {
            if (field(L"state_5.sqlite", "SELECT model FROM threads WHERE id=? LIMIT 1", model,
                      sizeof model, route + 7)) {
                a = sceneId(model);
            } else if (!strcmp(route, lastRoute)) {
                a = threadScene;
            }
        }
        if (!got && lastRoute[0]) {
            strcpy(route, lastRoute);
            a = threadScene;
        }
        if (resume || strcmp(route, lastRoute) || a != threadScene) {
            preferDefault = false;
        } else if ((d >= 0 && d != pref && pref >= 0) ||
                   (a < 0 && b >= 0 && b != recent && recent >= 0)) {
            preferDefault = true;
        }
        if (preferDefault && d != pref && d >= 0) {
            active = d;
        } else if (preferDefault && a < 0 && b != recent && b >= 0) {
            active = b;
        } else if (!preferDefault) {
            active = a >= 0 ? a : d >= 0 ? d : b >= 0 ? b : 0;
        }
        if (active < 0) {
            active = 0;
        }
        strcpy(lastRoute, route);
        threadScene = a;
        pref = d;
        recent = b;
        return active;
    }
};
