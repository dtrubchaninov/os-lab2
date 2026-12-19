#define _POSIX_C_SOURCE 200809L

#include "proclaunch.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>
static void sleep_ms(int ms) {
    Sleep((DWORD)ms);
}
#else
#include <time.h>
static void sleep_ms(int ms) {
    struct timespec ts;
    ts.tv_sec = ms / 1000;
    ts.tv_nsec = (long)(ms % 1000) * 1000000L;
    nanosleep(&ts, NULL);
}
#endif

static const char *TRICKY_ARG = "hello \"big\" world\\";

int main(int argc, char *argv[]) {
#ifdef _WIN32
    SetConsoleOutputCP(CP_UTF8);
#endif

    if (argc >= 4 && strcmp(argv[1], "--child") == 0) {
        sleep_ms(atoi(argv[3]));
        return atoi(argv[2]);
    }


    if (argc >= 3 && strcmp(argv[1], "--check-arg") == 0) {
        return strcmp(argv[2], TRICKY_ARG) == 0 ? 0 : 1;
    }

    const char *self = argv[0];
    int failed = 0;

     {
        const char *cmd[] = { self, "--child", "42", "1000", NULL };
        pl_process proc;
        int code = -1;
        int iters = 0;
        int ok = 0;

        if (pl_start(cmd, &proc) == 0) {
            int st;
            while ((st = pl_poll(&proc, &code)) == 0) {
                iters++;
                sleep_ms(100);
            }
            if (st == 1 && iters > 3 && code == 42) ok = 1;
        }
        printf("[%s] Тест 1: фоновый запуск (итераций=%d, код=%d)\n",
               ok ? " OK " : "FAIL", iters, code);
        if (!ok) failed++;
    }

    {
        const char *cmd[] = { self, "--child", "7", "300", NULL };
        pl_process proc;
        int code = -1;
        int ok = (pl_start(cmd, &proc) == 0 &&
                  pl_wait(&proc, &code) == 0 &&
                  code == 7);
        printf("[%s] Тест 2: pl_wait (код=%d)\n",
               ok ? " OK " : "FAIL", code);
        if (!ok) failed++;
    }

    {
        const char *cmd[] = { self, "--check-arg", TRICKY_ARG, NULL };
        pl_process proc;
        int code = -1;
        int ok = (pl_start(cmd, &proc) == 0 &&
                  pl_wait(&proc, &code) == 0 &&
                  code == 0);
        printf("[%s] Тест 3: аргумент hello \"big\" world\\ (код=%d)\n",
               ok ? " OK " : "FAIL", code);
        if (!ok) failed++;
    }

    {
        const char *cmd[] = { "no_such_program_12345", NULL };
        pl_process proc;
        int ok = (pl_start(cmd, &proc) == -1);
        printf("[%s] Тест 4: несуществующая программа\n",
               ok ? " OK " : "FAIL");
        if (!ok) failed++;
    }

    {
        const char *cmd[] = { self, "--child", "300", "0", NULL };
        pl_process proc;
        int code = -1;

#ifdef _WIN32
        int expected = 300;
#else
        int expected = 44;
#endif
        int ok = (pl_start(cmd, &proc) == 0 &&
                  pl_wait(&proc, &code) == 0 &&
                  code == expected);
        printf("[%s] Тест 5: код 300 (получено=%d, ожидалось=%d)\n",
               ok ? " OK " : "FAIL", code, expected);
        if (!ok) failed++;
    }

    return failed == 0 ? 0 : 1;
}
