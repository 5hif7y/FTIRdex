#ifndef PYTHON_SELECT_H
#define PYTHON_SELECT_H

#include <wchar.h>

// Chooses between the installed versions of Python (Windows only)

#define PYTHON_DIR_MAX 260

typedef struct {
    int minor;     // 3.<minor>, or -1 if none was found
    int complete;  // it has all the packages of the Python backend
    wchar_t dir[PYTHON_DIR_MAX];
} python_install;

// Keeps in `best` the better one of `best` and the Python in `dir`, if any: one
// with all the packages goes first, then the highest version. The packages are
// looked for in <dir>\Lib\site-packages and, if user_base is not NULL, in
// <user_base>\Python3XX\site-packages (pip install --user).
void python_consider_dir(python_install* best, const wchar_t* dir, const wchar_t* user_base);

#endif // PYTHON_SELECT_H
