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
    /* FormatMessageA 返回 ANSI（中文 Windows 上是 GBK），不能当 UTF-8 用。
     * 统一走宽字符 + WideCharToMultiByte(CP_UTF8)，保证错误串是 UTF-8。 */
    wchar_t wide[512];
    DWORD n = FormatMessageW(
        FORMAT_MESSAGE_FROM_SYSTEM | FORMAT_MESSAGE_IGNORE_INSERTS, NULL, code,
        MAKELANGID(LANG_NEUTRAL, SUBLANG_DEFAULT), wide,
        (DWORD)(sizeof(wide) / sizeof(wide[0])), NULL);
    if (n == 0) {
        snprintf(error, error_len, "%s (error %lu)", fallback,
                 (unsigned long)code);
        return;
    }
    while (n > 0 && (wide[n - 1] == L'\r' || wide[n - 1] == L'\n' ||
                     wide[n - 1] == L' ')) {
        wide[--n] = L'\0';
    }
    char utf8[1024];
    int written = WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8,
                                      (int)sizeof(utf8), NULL, NULL);
    if (written <= 0) {
        snprintf(error, error_len, "%s (error %lu)", fallback,
                 (unsigned long)code);
        return;
    }
    snprintf(error, error_len, "%s: %s (error %lu)", fallback, utf8,
             (unsigned long)code);
}

HoloLibrary *holo_library_open(const char *path, char *error,
                               size_t error_len) {
    wchar_t wide[4096];
    int n = MultiByteToWideChar(CP_UTF8, 0, path, -1, wide,
                                (int)(sizeof(wide) / sizeof(wide[0])));
    if (n == 0) {
        write_error(error, error_len, path);
        return NULL;
    }
    /*
     * Resolve the path against the current directory before loading.
     *
     * LoadLibraryExW with a relative path resolves through the DLL search
     * order (the executable's directory first, then system directories, then
     * the working directory), and that order depends on the process-wide
     * SetDefaultDllDirectories/AddDllDirectory state and host policy. The same
     * relative plugin argument therefore loaded on one machine and failed on
     * another. An absolute path removes the search order from the question.
     */
    const wchar_t *target = wide;
    /*
     * Only a path that names a location is resolved; a bare module name such
     * as "kernel32.dll" must go through the normal search order, or resolving
     * it against the working directory would make it unfindable.
     */
    int names_a_location = strchr(path, '\\') != NULL || strchr(path, '/') != NULL;
    wchar_t absolute[4096];
    if (names_a_location) {
        DWORD resolved =
            GetFullPathNameW(wide,
                             (DWORD)(sizeof(absolute) / sizeof(absolute[0])),
                             absolute, NULL);
        if (resolved > 0 &&
            resolved < (DWORD)(sizeof(absolute) / sizeof(absolute[0]))) {
            target = absolute;
        }
    }
    HMODULE handle = LoadLibraryExW(target, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    if (handle == NULL) {
        /* Name the resolved path: the caller passed the other one. */
        char resolved_utf8[4096];
        int written = WideCharToMultiByte(CP_UTF8, 0, target, -1, resolved_utf8,
                                          (int)sizeof(resolved_utf8), NULL, NULL);
        write_error(error, error_len,
                    written > 0 && strcmp(resolved_utf8, path) != 0 ? resolved_utf8
                                                                    : path);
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

int holo_path_exists(const char *path) {
    wchar_t wide[1024];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wide,
                            (int)(sizeof(wide) / sizeof(wide[0]))) == 0) {
        return 0;
    }
    return GetFileAttributesW(wide) != INVALID_FILE_ATTRIBUTES;
}

int holo_file_replace(const char *from, const char *to, char *error,
                      size_t error_len) {
    wchar_t wide_from[1024];
    wchar_t wide_to[1024];
    int n_from = MultiByteToWideChar(CP_UTF8, 0, from, -1, wide_from,
                                     (int)(sizeof(wide_from) / sizeof(wide_from[0])));
    int n_to = MultiByteToWideChar(CP_UTF8, 0, to, -1, wide_to,
                                   (int)(sizeof(wide_to) / sizeof(wide_to[0])));
    if (n_from == 0 || n_to == 0) {
        write_error(error, error_len, "invalid path");
        return -1;
    }
    if (!MoveFileExW(wide_from, wide_to,
                     MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
        write_error(error, error_len, "cannot replace file");
        return -1;
    }
    return 0;
}

static int remove_tree_wide(const wchar_t *path) {
    wchar_t pattern[4096];
    int n = swprintf(pattern, sizeof(pattern) / sizeof(pattern[0]), L"%s\\*",
                     path);
    if (n <= 0 || (size_t)n >= sizeof(pattern) / sizeof(pattern[0])) {
        return -1;
    }
    WIN32_FIND_DATAW entry;
    HANDLE handle = FindFirstFileW(pattern, &entry);
    if (handle != INVALID_HANDLE_VALUE) {
        do {
            if (wcscmp(entry.cFileName, L".") == 0 ||
                wcscmp(entry.cFileName, L"..") == 0) {
                continue;
            }
            wchar_t child[4096];
            int m = swprintf(child, sizeof(child) / sizeof(child[0]), L"%s\\%s",
                             path, entry.cFileName);
            if (m <= 0 || (size_t)m >= sizeof(child) / sizeof(child[0])) {
                FindClose(handle);
                return -1;
            }
            if ((entry.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
                if (remove_tree_wide(child) != 0) {
                    FindClose(handle);
                    return -1;
                }
            }
            else if (!DeleteFileW(child)) {
                FindClose(handle);
                return -1;
            }
        } while (FindNextFileW(handle, &entry));
        FindClose(handle);
    }
    return RemoveDirectoryW(path) ? 0 : -1;
}

int holo_remove_tree(const char *path, char *error, size_t error_len) {
    if (path == NULL || !holo_path_exists(path)) {
        return 0;
    }
    wchar_t wide[4096];
    if (MultiByteToWideChar(CP_UTF8, 0, path, -1, wide,
                            (int)(sizeof(wide) / sizeof(wide[0]))) == 0) {
        write_error(error, error_len, path);
        return -1;
    }
    if (GetFileAttributesW(wide) != INVALID_FILE_ATTRIBUTES &&
        (GetFileAttributesW(wide) & FILE_ATTRIBUTE_DIRECTORY) == 0) {
        if (!DeleteFileW(wide)) {
            write_error(error, error_len, path);
            return -1;
        }
        return 0;
    }
    if (remove_tree_wide(wide) != 0) {
        write_error(error, error_len, path);
        return -1;
    }
    return 0;
}

#else
#include <dirent.h>
#include <dlfcn.h>
#include <errno.h>
#include <sys/stat.h>
#include <unistd.h>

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

int holo_path_exists(const char *path) {
    return access(path, F_OK) == 0;
}

int holo_file_replace(const char *from, const char *to, char *error,
                      size_t error_len) {
    if (rename(from, to) != 0) {
        snprintf(error, error_len, "cannot replace file: %s", strerror(errno));
        return -1;
    }
    return 0;
}

int holo_remove_tree(const char *path, char *error, size_t error_len) {
    (void)error;
    (void)error_len;
    if (path == NULL || !holo_path_exists(path)) {
        return 0;
    }
    struct stat info;
    if (stat(path, &info) == 0 && !S_ISDIR(info.st_mode)) {
        return unlink(path) == 0 ? 0 : -1;
    }
    DIR *directory = opendir(path);
    if (directory == NULL) {
        return -1;
    }
    struct dirent *entry;
    while ((entry = readdir(directory)) != NULL) {
        if (strcmp(entry->d_name, ".") == 0 || strcmp(entry->d_name, "..") == 0) {
            continue;
        }
        char child[4096];
        int n = snprintf(child, sizeof(child), "%s/%s", path, entry->d_name);
        if (n <= 0 || (size_t)n >= sizeof(child)) {
            closedir(directory);
            return -1;
        }
        if (holo_remove_tree(child, NULL, 0) != 0) {
            closedir(directory);
            return -1;
        }
    }
    closedir(directory);
    return rmdir(path) == 0 ? 0 : -1;
}

#endif
