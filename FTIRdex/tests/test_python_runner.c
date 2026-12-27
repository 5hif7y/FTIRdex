// Headless test of python_runner. Usage:
//   test_python_runner basics
//   test_python_runner quit            (closing the app while a script runs)
//   test_python_runner run script.py args...
#include "python_runner.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static int pumps = 0;
static void pump(void) { pumps++; }

static void pump_and_quit(void) { if (++pumps == 10) exit(0); }

static int failures = 0;
#define CHECK(cond) do { if (!(cond)) { failures++; printf("FAIL %s:%d: %s [%s]\n", __FILE__, __LINE__, #cond, python_last_error()); } } while (0)

static void write_script(const char* path, const char* code) {
    FILE* f = fopen(path, "wb");
    if (!f) { failures++; return; }
    fputs(code, f);
    fclose(f);
}

static int run(const char* code, const char* arg) {
    write_script("runner_test_script.py", code);
    const char* argv[] = { "runner_test_script.py", arg, NULL };
    return python_run_script(argv, pump);
}

static int basics(void) {
    CHECK(run("import sys, os\n"
              "assert __name__ == '__main__'\n"
              "assert os.path.basename(__file__) == 'runner_test_script.py'\n"
              "assert sys.argv[1] == 'se\\u00f1al \"x\\' 1', ascii(sys.argv)\n",
              "se\xc3\xb1" "al \"x' 1") == 0);
    CHECK(python_last_error()[0] == '\0');

    CHECK(run("import sys\nsys.exit(3)\n", "a") == 3);
    CHECK(run("import sys\nsys.exit()\n", "a") == 0);
    CHECK(run("import sys\nsys.exit('sin grupos')\n", "a") == 1);
    CHECK(strcmp(python_last_error(), "sys.exit: sin grupos") == 0);

    CHECK(run("import modulo_que_no_existe\n", "a") == 1);
    CHECK(strstr(python_last_error(), "ModuleNotFoundError: No module named 'modulo_que_no_existe'") != NULL);
    CHECK(run("esto no es python\n", "a") == 1);
    CHECK(strstr(python_last_error(), "SyntaxError") != NULL);

    // A failed run must not affect the next one, and the caller keeps running
    pumps = 0;
    CHECK(run("import time\ntime.sleep(0.3)\n", "a") == 0);
    CHECK(pumps >= 5);

    const char* missing[] = { "no_existe.py", NULL };
    CHECK(python_run_script(missing, NULL) == 1);
    CHECK(python_last_error()[0] != '\0');

    remove("runner_test_script.py");
    printf("Python: %s\n%s\n", python_home(), failures ? "FAILED" : "OK");
    return failures != 0;
}

int main(int argc, char* argv[]) {
    if (argc > 1 && strcmp(argv[1], "basics") == 0) return basics();
    if (argc > 1 && strcmp(argv[1], "quit") == 0) {
        write_script("runner_quit_script.py", "while True: pass\n");
        const char* endless[] = { "runner_quit_script.py", NULL };
        python_run_script(endless, pump_and_quit);
        return 1; // must have exited from the pump
    }
    if (argc > 2 && strcmp(argv[1], "run") == 0) {
        // Twice: the interpreter is kept between runs
        for (int i = 0; i < 2; i++) {
            pumps = 0;
            int code = python_run_script((const char**)argv + 2, pump);
            printf("run %d: exit code %d, %d pumps, %s\n", i + 1, code, pumps, python_last_error());
            if (code != 0) return code;
        }
        return 0;
    }
    printf("usage: test_python_runner basics | quit | run script.py args...\n");
    return 2;
}
