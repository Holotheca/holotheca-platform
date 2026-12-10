/* SPDX-License-Identifier: Apache-2.0 */
/* platform 自测：不依赖其他仓库，只测加载器边界。 */
#include <stdio.h>
#include <string.h>

#include "holotheca/platform.h"

static int failures = 0;

static void check(const char *name, int condition) {
    if (condition) {
        printf("PASS %s\n", name);
    } else {
        printf("FAIL %s\n", name);
        failures++;
    }
}

int main(void) {
    char error[512];

    memset(error, 0, sizeof(error));
    HoloLibrary *missing =
        holo_library_open("holotheca-no-such-library-12345.dll", error,
                          sizeof(error));
    check("missing library returns NULL", missing == NULL);
    check("missing library writes an error message", error[0] != '\0');
    if (error[0] != '\0') {
        printf("  error: %s\n", error);
    }

#ifdef _WIN32
    const char *system_library = "kernel32.dll";
    const char *system_symbol = "GetLastError";
#else
    const char *system_library = "libc.so.6";
    const char *system_symbol = "malloc";
#endif

    HoloLibrary *library = holo_library_open(system_library, error,
                                             sizeof(error));
    check("loads a system library", library != NULL);
    if (library != NULL) {
        check("resolves a known symbol",
              holo_library_symbol(library, system_symbol) != NULL);
        check("unknown symbol returns NULL",
              holo_library_symbol(library, "holotheca_no_such_symbol_xyz") ==
                  NULL);
        holo_library_close(library);
    }

    check("symbol from NULL library is NULL",
          holo_library_symbol(NULL, "anything") == NULL);
    holo_library_close(NULL);
    check("closing NULL is safe", 1);

    if (failures != 0) {
        printf("platform tests: %d failure(s)\n", failures);
        return 1;
    }
    printf("platform tests: ok\n");
    return 0;
}
