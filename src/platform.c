/* SPDX-License-Identifier: Apache-2.0 */
#include "holotheca/platform.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <windows.h>

struct HoloLibrary {
    HMODULE handle;
};

static void write_error(char *error, size_t error_len, const char *fallback) {
    if (error == NULL || error_len == 0) {
        return;
    }
    DWORD code = GetLastError();
    char message[512];
    DWORD n = FormatMessageA(
        FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, code,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), message,
        (DWORD)sizeof(message), NULL);
    if (n == 0) {
        snprintf(error, error_len, "%s (error %lu)", fallback,
                 (unsigned long)code);
        return;
    }
    while (n > 0 && (message[n - 1] == '\r' || message[n - 1] == '\n' ||
                     message[n - 1] == ' ')) {
        message[--n] = '\0';
    }
    snprintf(error, error_len, "%s: %s (error %lu)", fallback, message,
             (unsigned long)code);
}

HoloLibrary *holo_library_open(const char *path, char *error,
                               size_t error_len) {
    wchar_t wide[1024];
    int n = MultiByteToWideChar(CP_UTF8, 0, path, -1, wide,
                                (int)(sizeof(wide) / sizeof(wide[0])));
    if (n == 0) {
        write_error(error, error_len, path);
        return NULL;
    }
    HMODULE handle = LoadLibraryExW(wide, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (handle == NULL) {
        write_error(error, error_len, path);
        return NULL;
    }
    HoloLibrary *library = (HoloLibrary *)calloc(1, sizeof(HoloLibrary));
    if (library == NULL) {
        FreeLibrary(handle);
        snprintf(error, error_len, "out of memory");
        return NULL;
    }
    library->handle = handle;
    return library;
}

void *holo_library_symbol(HoloLibrary *library, const char *name) {
    if (library == NULL || name == NULL) {
        return NULL;
    }
    return (void *)GetProcAddress(library->handle, name);
}

void holo_library_close(HoloLibrary *library) {
    if (library != NULL) {
        if (library->handle != NULL) {
            FreeLibrary(library->handle);
        }
        free(library);
    }
}

#else
#include <dlfcn.h>

struct HoloLibrary {
    void *handle;
};

HoloLibrary *holo_library_open(const char *path, char *error,
                               size_t error_len) {
    void *handle = dlopen(path, RTLD_NOW | RTLD_LOCAL);
    if (handle == NULL) {
        snprintf(error, error_len, "%s: %s", path, dlerror());
        return NULL;
    }
    HoloLibrary *library = (HoloLibrary *)calloc(1, sizeof(HoloLibrary));
    if (library == NULL) {
        dlclose(handle);
        snprintf(error, error_len, "out of memory");
        return NULL;
    }
    library->handle = handle;
    return library;
}

void *holo_library_symbol(HoloLibrary *library, const char *name) {
    if (library == NULL || name == NULL) {
        return NULL;
    }
    return dlsym(library->handle, name);
}

void holo_library_close(HoloLibrary *library) {
    if (library != NULL) {
        if (library->handle != NULL) {
            dlclose(library->handle);
        }
        free(library);
    }
}

#endif
