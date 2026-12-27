#include "python_select.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#define PY_MIN_MINOR 9
#define PATH_LEN (PYTHON_DIR_MAX + 128)

// Folders of the packages in requirements.txt (pillow installs PIL)
static const wchar_t* const package_dirs[] = { L"numpy", L"scipy", L"matplotlib", L"PIL" };

static int is_dir(const wchar_t* path) {
    DWORD a = GetFileAttributesW(path);
    return a != INVALID_FILE_ATTRIBUTES && (a & FILE_ATTRIBUTE_DIRECTORY);
}

// Minor version of the python3XX.dll in dir, or -1
static int minor_in_dir(const wchar_t* dir) {
    wchar_t pattern[PATH_LEN];
    _snwprintf(pattern, PATH_LEN, L"%ls\\python3*.dll", dir);
    pattern[PATH_LEN - 1] = L'\0';

    int best = -1;
    WIN32_FIND_DATAW fd;
    HANDLE h = FindFirstFileW(pattern, &fd);
    if (h == INVALID_HANDLE_VALUE) return -1;
    do {
        // Rejects python3.dll, and the python3XXt.dll of free-threaded builds
        wchar_t* end = NULL;
        long minor = wcstol(fd.cFileName + 7, &end, 10);
        if (end != fd.cFileName + 7 && _wcsicmp(end, L".dll") == 0 && minor > best) best = (int)minor;
    } while (FindNextFileW(h, &fd));
    FindClose(h);
    return best;
}

static int has_packages(const wchar_t* dir, int minor, const wchar_t* user_base) {
    for (size_t i = 0; i < sizeof(package_dirs) / sizeof(package_dirs[0]); i++) {
        wchar_t path[PATH_LEN];
        _snwprintf(path, PATH_LEN, L"%ls\\Lib\\site-packages\\%ls", dir, package_dirs[i]);
        path[PATH_LEN - 1] = L'\0';
        if (is_dir(path)) continue;
        if (!user_base) return 0;
        _snwprintf(path, PATH_LEN, L"%ls\\Python3%d\\site-packages\\%ls", user_base, minor, package_dirs[i]);
        path[PATH_LEN - 1] = L'\0';
        if (!is_dir(path)) return 0;
    }
    return 1;
}

void python_consider_dir(python_install* best, const wchar_t* dir, const wchar_t* user_base) {
    if (wcslen(dir) >= PYTHON_DIR_MAX) return;
    int minor = minor_in_dir(dir);
    if (minor < PY_MIN_MINOR) return;
    int complete = has_packages(dir, minor, user_base);
    if (complete < best->complete || (complete == best->complete && minor <= best->minor)) return;
    best->minor = minor;
    best->complete = complete;
    wcscpy(best->dir, dir);
}
