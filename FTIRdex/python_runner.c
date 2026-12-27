// Only the stable ABI is used, so one build works with any Python >= 3.9.
#define Py_LIMITED_API 0x03090000
#define PY_SSIZE_T_CLEAN
#ifdef _DEBUG
  // The python.org installer does not ship python3_d.lib by default
  #undef _DEBUG
  #include <Python.h>
  #define _DEBUG
#else
  #include <Python.h>
#endif

#include "python_runner.h"
#include <stdio.h>
#include <string.h>

#ifdef _WIN32
  #include <windows.h>
  #include "python_select.h"
#else
  #include <pthread.h>
  #include <unistd.h>
#endif

static char last_error[512] = "";
static char home_utf8[1024] = "";
static char missing[128] = "";

const char* python_last_error(void) { return last_error; }
const char* python_home(void) { return home_utf8; }
const char* python_missing_packages(void) { return missing; }

static void set_error(const char* msg) {
    snprintf(last_error, sizeof(last_error), "%s", msg);
}

#ifdef _WIN32
// Which Python: the ones registered by their installer (PEP 514) and an
// optional copy in "<app folder>\python". See python_select.h for the order.
static void consider_registry(python_install* best, HKEY root, const wchar_t* user_base) {
    HKEY core;
    if (RegOpenKeyExW(root, L"Software\\Python\\PythonCore", 0, KEY_READ, &core) != ERROR_SUCCESS) return;

    wchar_t tag[64];
    DWORD tag_len = 64;
    for (DWORD i = 0; RegEnumKeyExW(core, i, tag, &tag_len, NULL, NULL, NULL, NULL) == ERROR_SUCCESS; i++, tag_len = 64) {
        // "3.12" is the native build; "3.12-32" and "3.12-arm64" cannot be loaded here
        if (wcschr(tag, L'-')) continue;
        wchar_t sub[96], dir[MAX_PATH] = L"";
        DWORD bytes = sizeof(dir);
        _snwprintf(sub, 96, L"%ls\\InstallPath", tag);
        sub[95] = L'\0';
        if (RegGetValueW(core, sub, NULL, RRF_RT_REG_SZ, NULL, dir, &bytes) != ERROR_SUCCESS) continue;
        size_t n = wcslen(dir);
        if (n > 0 && (dir[n - 1] == L'\\' || dir[n - 1] == L'/')) dir[n - 1] = L'\0';
        if (dir[0]) python_consider_dir(best, dir, user_base);
    }
    RegCloseKey(core);
}

// python3.dll is delay-loaded (see CMakeLists.txt): it has to be in memory
// before the first call to the C API. Returns 0 if there is no Python.
static int load_python_dll(void) {
    python_install best = { -1, 0, L"" };

    // Where pip install --user puts the packages
    wchar_t user_base[MAX_PATH] = L"";
    DWORD n = GetEnvironmentVariableW(L"APPDATA", user_base, MAX_PATH - 8);
    if (n > 0 && n < MAX_PATH - 8) wcscat(user_base, L"\\Python");
    else user_base[0] = L'\0';
    const wchar_t* user = user_base[0] ? user_base : NULL;

    wchar_t app[MAX_PATH] = L"";
    if (GetModuleFileNameW(NULL, app, MAX_PATH - 8)) {
        wchar_t* slash = wcsrchr(app, L'\\');
        if (slash) {
            wcscpy(slash, L"\\python");
            python_consider_dir(&best, app, user);
        }
    }
    consider_registry(&best, HKEY_CURRENT_USER, user);
    consider_registry(&best, HKEY_LOCAL_MACHINE, user);

    // Not registered (conda, for instance): whatever is in the PATH
    if (best.minor < 0) return LoadLibraryW(L"python3.dll") != NULL;

    wchar_t path[MAX_PATH + 32];
    _snwprintf(path, MAX_PATH + 32, L"%ls\\python3%d.dll", best.dir, best.minor);
    if (!LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH)) return 0;
    _snwprintf(path, MAX_PATH + 32, L"%ls\\python3.dll", best.dir);
    if (!LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH)) return 0;

    WideCharToMultiByte(CP_UTF8, 0, best.dir, -1, home_utf8, sizeof(home_utf8), NULL, NULL);
    return 1;
}
#else
static int load_python_dll(void) { return 1; }
#endif

// Started once and kept: numpy cannot be loaded again after Py_Finalize(), and
// keeping it makes every run after the first one skip the imports.
static int start_python(void) {
    static int started = 0;
    if (started) return 1;
    if (!load_python_dll()) {
        set_error("No se encontro una instalacion de Python 3.9 o superior de 64 bits.");
        return 0;
    }
    Py_InitializeEx(0);
    if (!Py_IsInitialized()) {
        set_error("Python no pudo iniciarse.");
        return 0;
    }
    PyEval_SaveThread(); // release the GIL: the scripts run in worker threads
    started = 1;
    return 1;
}

// Asks the running Python itself, so that every place it looks in counts
static void find_missing_packages(void) {
    static const char* const packages[][2] = { // import name, pip name
        { "numpy", "numpy" }, { "scipy", "scipy" }, { "matplotlib", "matplotlib" }, { "PIL", "pillow" }
    };
    PyObject* util = PyImport_ImportModule("importlib.util");
    PyObject* none = Py_BuildValue("");
    for (int i = 0; util && i < 4; i++) {
        PyObject* spec = PyObject_CallMethod(util, "find_spec", "s", packages[i][0]);
        if (spec == none) {
            size_t used = strlen(missing);
            snprintf(missing + used, sizeof(missing) - used, "%s%s", used ? " " : "", packages[i][1]);
        }
        Py_XDECREF(spec);
        PyErr_Clear();
    }
    Py_XDECREF(none);
    Py_XDECREF(util);
    PyErr_Clear();
}

// Turns the pending exception into an exit code, as python.exe does.
// Py_None and PyExc_SystemExit are data, which a delay-loaded DLL cannot
// export, so they are obtained through functions.
static int exit_code_from_exception(void) {
    PyObject *type = NULL, *value = NULL, *tb = NULL;
    int code = 1;
    PyErr_Fetch(&type, &value, &tb);
    PyErr_NormalizeException(&type, &value, &tb);

    PyObject* none = Py_BuildValue("");
    PyObject* builtins = PyImport_ImportModule("builtins");
    PyObject* system_exit = builtins ? PyObject_GetAttrString(builtins, "SystemExit") : NULL;
    int is_exit = system_exit && PyErr_GivenExceptionMatches(type, system_exit);
    Py_XDECREF(system_exit);
    Py_XDECREF(builtins);

    PyObject* detail = value;
    Py_XINCREF(detail);
    if (is_exit && value) {
        Py_DECREF(detail);
        detail = PyObject_GetAttrString(value, "code");
        if (detail == none) code = 0;
        else if (detail && PyLong_Check(detail)) code = (int)PyLong_AsLong(detail);
    }
    if (code != 0 && detail) {
        PyObject* text = PyObject_Str(detail);
        PyObject* utf8 = text ? PyUnicode_AsEncodedString(text, "utf-8", "replace") : NULL;
        PyObject* name = is_exit ? NULL : PyObject_GetAttrString(type, "__name__");
        PyObject* name8 = name ? PyUnicode_AsUTF8String(name) : NULL;
        if (utf8) {
            snprintf(last_error, sizeof(last_error), "%s: %s",
                     name8 ? PyBytes_AsString(name8) : "sys.exit", PyBytes_AsString(utf8));
        }
        Py_XDECREF(name8);
        Py_XDECREF(name);
        Py_XDECREF(utf8);
        Py_XDECREF(text);
    }
    Py_XDECREF(detail);
    Py_XDECREF(none);
    if (!is_exit) {
        PyErr_Restore(type, value, tb);
        PyErr_Print();
    } else {
        Py_XDECREF(type);
        Py_XDECREF(value);
        Py_XDECREF(tb);
    }
    PyErr_Clear();
    return code;
}

// runpy.run_path(argv[0], run_name="__main__"), with sys.argv = argv
static int run_main(const char** argv) {
    int code = 1;
    PyObject *list = PyList_New(0), *runpy = NULL, *run_path = NULL, *args = NULL, *kwargs = NULL, *result = NULL;
    if (!list) goto done;
    for (int i = 0; argv[i]; i++) {
        PyObject* s = PyUnicode_DecodeUTF8(argv[i], (Py_ssize_t)strlen(argv[i]), "replace");
        if (!s || PyList_Append(list, s) != 0) { Py_XDECREF(s); goto done; }
        Py_DECREF(s);
    }
    if (PySys_SetObject("argv", list) != 0) goto done;

    runpy = PyImport_ImportModule("runpy");
    run_path = runpy ? PyObject_GetAttrString(runpy, "run_path") : NULL;
    args = run_path ? Py_BuildValue("(O)", PyList_GetItem(list, 0)) : NULL;
    kwargs = args ? Py_BuildValue("{s:s}", "run_name", "__main__") : NULL;
    result = kwargs ? PyObject_Call(run_path, args, kwargs) : NULL;
    if (result) code = 0;
done:
    if (!result && PyErr_Occurred()) {
        code = exit_code_from_exception();
        if (code != 0) find_missing_packages();
    }
    Py_XDECREF(result);
    Py_XDECREF(kwargs);
    Py_XDECREF(args);
    Py_XDECREF(run_path);
    Py_XDECREF(runpy);
    Py_XDECREF(list);
    return code;
}

typedef struct {
    const char** argv;
    int exit_code;
} run_job;

static void run_job_with_gil(run_job* job) {
    PyGILState_STATE gil = PyGILState_Ensure();
    job->exit_code = run_main(job->argv);
    PyGILState_Release(gil);
}

#ifdef _WIN32
static DWORD WINAPI worker(LPVOID param) {
    run_job_with_gil((run_job*)param);
    return 0;
}

int python_run_script(const char* argv[], void (*pump)(void)) {
    last_error[0] = missing[0] = '\0';
    if (!argv || !argv[0] || !start_python()) return -1;

    run_job job = { argv, 1 };
    HANDLE thread = CreateThread(NULL, 0, worker, &job, 0, NULL);
    if (!thread) {
        set_error("No se pudo crear el hilo de Python.");
        return -1;
    }
    while (WaitForSingleObject(thread, 15) == WAIT_TIMEOUT) {
        if (pump) pump();
    }
    CloseHandle(thread);
    return job.exit_code;
}
#else
typedef struct {
    run_job job;
    int done;
    pthread_mutex_t lock;
} posix_job;

static void* worker(void* param) {
    posix_job* p = (posix_job*)param;
    run_job_with_gil(&p->job);
    pthread_mutex_lock(&p->lock);
    p->done = 1;
    pthread_mutex_unlock(&p->lock);
    return NULL;
}

int python_run_script(const char* argv[], void (*pump)(void)) {
    last_error[0] = missing[0] = '\0';
    if (!argv || !argv[0] || !start_python()) return -1;

    posix_job p = { { argv, 1 }, 0, PTHREAD_MUTEX_INITIALIZER };
    pthread_t thread;
    if (pthread_create(&thread, NULL, worker, &p) != 0) {
        set_error("No se pudo crear el hilo de Python.");
        return -1;
    }
    for (int done = 0; !done;) {
        if (pump) pump();
        usleep(15000);
        pthread_mutex_lock(&p.lock);
        done = p.done;
        pthread_mutex_unlock(&p.lock);
    }
    pthread_join(thread, NULL);
    return p.job.exit_code;
}
#endif
