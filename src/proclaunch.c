#define _POSIX_C_SOURCE 200809L
#include "proclaunch.h"
#include <stddef.h>

#ifdef _WIN32

#include <windows.h>
#include <stdlib.h>
#include <string.h>

static int needs_quotes(const char *s) {
    if (s[0] == '\0') return 1;
    for (const char *p = s; *p != '\0'; ++p) {
        if (*p == ' ' || *p == '\t' || *p == '"') return 1;
    }
    return 0;
}

static size_t append_arg(char *out, const char *arg) {
    size_t len = 0;
    int quote = needs_quotes(arg);

    if (quote) {
        if (out) out[len] = '"';
        len++;
    }

    const char *p = arg;
    while (*p != '\0') {
        size_t bs = 0;
        while (*p == '\\') {
            bs++;
            p++;
        }

        if (*p == '\0') {
            size_t count = quote ? (bs * 2) : bs;
            for (size_t i = 0; i < count; ++i) {
                if (out) out[len] = '\\';
                len++;
            }
            break;
        } else if (*p == '"') {
            size_t count = bs * 2 + 1;
            for (size_t i = 0; i < count; ++i) {
                if (out) out[len] = '\\';
                len++;
            }
            if (out) out[len] = '"';
            len++;
            p++;
        } else {
            for (size_t i = 0; i < bs; ++i) {
                if (out) out[len] = '\\';
                len++;
            }
            if (out) out[len] = *p;
            len++;
            p++;
        }
    }

    if (quote) {
        if (out) out[len] = '"';
        len++;
    }

    return len;
}

static char *build_cmdline(const char *const argv[]) {
    size_t total = 1;
    for (size_t i = 0; argv[i] != NULL; ++i) {
        if (i > 0) total++;
        total += append_arg(NULL, argv[i]);
    }

    char *buf = (char *)malloc(total);
    if (buf == NULL) return NULL;

    size_t pos = 0;
    for (size_t i = 0; argv[i] != NULL; ++i) {
        if (i > 0) buf[pos++] = ' ';
        pos += append_arg(buf + pos, argv[i]);
    }
    buf[pos] = '\0';
    return buf;
}

int pl_start(const char *const argv[], pl_process *proc) {
	if (argv == NULL || argv[0] == NULL || proc == NULL) return -1;

	char *cmdline = build_cmdline(argv);

	if (cmdline == NULL) return -1;

	STARTUPINFOA si;
	PROCESS_INFORMATION pi;

	ZeroMemory(&si, sizeof(si));
	ZeroMemory(&pi, sizeof(pi));

	si.cb = sizeof(si);

	BOOL ok = CreateProcessA(NULL, cmdline, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi);
	free(cmdline);

	if (!ok) return -1;

	CloseHandle(pi.hThread);
	proc->handle = (intptr_t) pi.hProcess;
	proc->pid = (long) pi.dwProcessId;

	return 0;
}

int pl_wait(pl_process *proc, int *exit_code) {
    if (proc == NULL || proc->handle == 0) return -1;

    HANDLE h = (HANDLE)proc->handle;
    DWORD w = WaitForSingleObject(h, INFINITE);
    if (w != WAIT_OBJECT_0) return -1;

    DWORD code = 0;
    BOOL ok = GetExitCodeProcess(h, &code);
    CloseHandle(h);
    proc->handle = 0;
    proc->pid = 0;

    if (!ok) return -1;
    if (exit_code != NULL) *exit_code = (int)code;
    return 0;
}

int pl_poll(pl_process *proc, int *exit_code) {
    if (proc == NULL || proc->handle == 0) return -1;

    HANDLE h = (HANDLE)proc->handle;
    DWORD w = WaitForSingleObject(h, 0);
    if (w == WAIT_TIMEOUT) return 0;
    if (w != WAIT_OBJECT_0) return -1;

    DWORD code = 0;
    BOOL ok = GetExitCodeProcess(h, &code);
    CloseHandle(h);
    proc->handle = 0;
    proc->pid = 0;

    if (!ok) return -1;
    if (exit_code != NULL) *exit_code = (int)code;
    return 1;
}

#else

#include <spawn.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <errno.h>
extern char **environ;

int pl_start(const char *const argv[], pl_process *proc) {

	if (argv == NULL || argv[0] == NULL || proc == NULL) return -1;

	pid_t pid;
	int status = posix_spawnp(&pid, argv[0], NULL, NULL, (char *const *)argv, environ);

	if (status != 0) return -1;

	proc->handle = 0;
	proc->pid = pid;
	return 0;
}

int pl_wait(pl_process *proc, int *exit_code) {
	if (proc == NULL || proc->pid <= 0) return -1;

	int status = 0;
	pid_t r;

	do {
		r = waitpid((pid_t)proc->pid, &status, 0);
	} while (r == -1 && errno == EINTR);

	if (r < 0) return -1;

	if (exit_code != NULL) {
        if (WIFEXITED(status)) {
            *exit_code = WEXITSTATUS(status);
        } else if (WIFSIGNALED(status)) {
            *exit_code = 128 + WTERMSIG(status);
        }
    }

	proc->pid = 0;
	return 0;
}

int pl_poll(pl_process *proc, int *exit_code) {
	if (proc == NULL || proc->pid <= 0) return -1;

	int status = 0;
    pid_t r;

    do {
        r = waitpid((pid_t)proc->pid, &status, WNOHANG);
	} while (r == -1 && errno == EINTR);

	if (r == 0) return 0;
	if (r < 0) return -1;

	if (exit_code != NULL) {
        if (WIFEXITED(status)) {
            *exit_code = WEXITSTATUS(status);
        } else if (WIFSIGNALED(status)) {
            *exit_code = 128 + WTERMSIG(status);
        }
    }

    proc->pid = 0;
    return 1;

}

#endif
