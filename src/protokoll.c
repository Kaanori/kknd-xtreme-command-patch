#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
static CRITICAL_SECTION cs; static int init;
#include "einstellungen.h"
void prot(const char *fmt, ...) {
    if (!cfg.protokoll) return;
    if (!init) { InitializeCriticalSection(&cs); init = 1; }
    EnterCriticalSection(&cs);
    FILE *f = fopen("kknd-patch.log", "a");
    if (f) {
        SYSTEMTIME t; GetLocalTime(&t);
        fprintf(f, "[%02d:%02d:%02d.%03d] ", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds);
        va_list a; va_start(a, fmt); vfprintf(f, fmt, a); va_end(a);
        fputc('\n', f); fclose(f);
    }
    LeaveCriticalSection(&cs);
}
