// Headless test of python_select with simulated installations
#include "python_select.h"
#include <stdio.h>
#include <windows.h>

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL line %d: %s\n", __LINE__, #cond); } } while (0)

static wchar_t root[MAX_PATH];

static const wchar_t* at(const wchar_t* rel) {
    static wchar_t buf[4][MAX_PATH];
    static int n = 0;
    wchar_t* p = buf[n++ % 4];
    _snwprintf(p, MAX_PATH, L"%ls\\%ls", root, rel);
    return p;
}

// Creates every folder of the path
static void folder(const wchar_t* rel) {
    wchar_t path[MAX_PATH];
    wcscpy(path, at(rel));
    for (wchar_t* c = path + wcslen(root) + 1; *c; c++) {
        if (*c != L'\\') continue;
        *c = L'\0';
        CreateDirectoryW(path, NULL);
        *c = L'\\';
    }
    CreateDirectoryW(path, NULL);
}

static void dll(const wchar_t* rel) {
    HANDLE h = CreateFileW(at(rel), GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) failures++;
    else CloseHandle(h);
}

static void packages(const wchar_t* site) {
    static const wchar_t* const names[] = { L"numpy", L"scipy", L"matplotlib", L"PIL" };
    for (int i = 0; i < 4; i++) {
        wchar_t rel[MAX_PATH];
        _snwprintf(rel, MAX_PATH, L"%ls\\%ls", site, names[i]);
        folder(rel);
    }
}

static python_install choose(const wchar_t* a, const wchar_t* b, const wchar_t* user_base) {
    python_install best = { -1, 0, L"" };
    python_consider_dir(&best, at(a), user_base);
    python_consider_dir(&best, at(b), user_base);
    return best;
}

int main(void) {
    wchar_t temp[MAX_PATH];
    GetTempPathW(MAX_PATH, temp);
    // The space and the accent are on purpose
    _snwprintf(root, MAX_PATH, L"%lsftirdex selecci\u00f3n %lu", temp, GetCurrentProcessId());
    CreateDirectoryW(root, NULL);

    folder(L"p38");  dll(L"p38\\python38.dll");   packages(L"p38\\Lib\\site-packages");
    folder(L"p39");  dll(L"p39\\python39.dll");
    folder(L"p311"); dll(L"p311\\python3.dll");   dll(L"p311\\python311.dll");
    packages(L"p311\\Lib\\site-packages");
    folder(L"p312"); dll(L"p312\\python312.dll"); packages(L"p312\\Lib\\site-packages");
    folder(L"p314"); dll(L"p314\\python314.dll");
    folder(L"p314\\Lib\\site-packages\\numpy"); // only one of the packages
    folder(L"p315t"); dll(L"p315t\\python315t.dll");
    folder(L"empty");
    packages(L"user\\Python314\\site-packages");

    // With the packages goes before a higher version without them, in any order
    CHECK(choose(L"p311", L"p314", NULL).minor == 11);
    CHECK(choose(L"p314", L"p311", NULL).minor == 11);
    CHECK(choose(L"p314", L"p311", NULL).complete);
    // Both complete, or none: the highest version (3.14 is higher than 3.9)
    CHECK(choose(L"p312", L"p311", NULL).minor == 12);
    CHECK(choose(L"p314", L"p39", NULL).minor == 14);
    CHECK(!choose(L"p314", L"p39", NULL).complete);
    // Packages in the site-packages of the user, only for their version
    CHECK(choose(L"p311", L"p314", at(L"user")).minor == 14);
    CHECK(choose(L"p39", L"p314", at(L"user")).complete);
    CHECK(!choose(L"p39", L"empty", at(L"user")).complete);
    // Too old, free-threaded, without Python, not there
    CHECK(choose(L"p38", L"p39", NULL).minor == 9);
    CHECK(choose(L"p315t", L"empty", NULL).minor == -1);
    CHECK(choose(L"nothing", L"p39", NULL).minor == 9);
    CHECK(wcscmp(choose(L"p311", L"empty", NULL).dir, at(L"p311")) == 0);

    wchar_t cmd[MAX_PATH + 32];
    _snwprintf(cmd, MAX_PATH + 32, L"rmdir /s /q \"%ls\"", root);
    _wsystem(cmd);
    puts(failures ? "FAILED" : "OK");
    return failures != 0;
}
