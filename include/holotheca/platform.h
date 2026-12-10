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

#ifdef __cplusplus
}
#endif

#endif /* HOLOTHECA_PLATFORM_H */
