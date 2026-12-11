#ifndef HOLOTHECA_PLATFORM_H
#define HOLOTHECA_PLATFORM_H

/*
 * Minimal dynamic-library loader shared by the host and test harnesses.
 * Windows uses LoadLibraryExW/GetProcAddress; POSIX uses dlopen/dlsym.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef struct HoloLibrary HoloLibrary;

HoloLibrary *holo_library_open(const char *path, char *error,
                               size_t error_len);
void *holo_library_symbol(HoloLibrary *library, const char *name);
void holo_library_close(HoloLibrary *library);

/*
 * Atomically replace `to` with `from` (Windows: MoveFileEx + REPLACE_EXISTING;
 * POSIX: rename). Used for unit generation switches. Returns 0 on success.
 */
int holo_file_replace(const char *from, const char *to, char *error,
                      size_t error_len);

/* 1 when the path exists (file or directory), 0 when it does not. */
int holo_path_exists(const char *path);

/*
 * Recursively delete a file or directory tree. Missing paths count as success.
 * Used to remove a partially extracted unit when unpack fails.
 */
int holo_remove_tree(const char *path, char *error, size_t error_len);

#ifdef __cplusplus
}
#endif

#endif /* HOLOTHECA_PLATFORM_H */
