#ifndef CAMPUS_FILE_UTIL_H
#define CAMPUS_FILE_UTIL_H
#include <stdio.h>
#ifdef _WIN32
#include <windows.h>
#include <stdlib.h>
/* Windows wide-character fopen keeps Chinese folder names usable. */
static FILE *campus_fopen(const char *path, const char *mode) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, NULL, 0);
    wchar_t wmode[8];
    if (!n || !MultiByteToWideChar(CP_UTF8, 0, mode, -1, wmode, 8)) return NULL;
    wchar_t *wide = malloc((size_t)n * sizeof *wide);
    if (!wide) return NULL;
    MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, path, -1, wide, n);
    FILE *f = _wfopen(wide, wmode); free(wide); return f;
}
#else
#define campus_fopen fopen
#endif
#endif
