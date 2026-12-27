#ifndef PYTHON_RUNNER_H
#define PYTHON_RUNNER_H

// Runs Python scripts inside this process through the official C API
// (python3.dll, stable ABI), instead of launching python.exe.

// Runs a script as "__main__", like `python script.py args...`.
// argv is NULL-terminated, UTF-8, and argv[0] is the script path.
// The script runs in a worker thread; `pump` (may be NULL) is called from the
// calling thread about every 15 ms so that the window keeps responding.
// Returns the exit code of the script, 1 on an unhandled exception, or -1 if
// no Python could be started. Always call it from the same thread.
int python_run_script(const char* argv[], void (*pump)(void));

// Why the last python_run_script() failed (UTF-8), or "".
const char* python_last_error(void);

// Folder of the Python in use (UTF-8), or "" if it is the one the system found.
const char* python_home(void);

// Packages of requirements.txt that were not found when the last script failed,
// separated by spaces as pip takes them, or "".
const char* python_missing_packages(void);

#endif // PYTHON_RUNNER_H
