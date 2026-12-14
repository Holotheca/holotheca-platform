/* SPDX-License-Identifier: Apache-2.0 */
/* platform 自测：不依赖其他仓库，只测加载器边界。 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef _WIN32
#include <direct.h>
#include <process.h>
#define get_process_id() _getpid()
#define make_dir(path) _mkdir(path)
#else
#include <sys/stat.h>
#include <unistd.h>
#define get_process_id() getpid()
#define make_dir(path) mkdir(path, 0700)
#endif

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

int main(int argc, char **argv) {
    char error[512];

    /*
     * A plugin named by a RELATIVE path must load. LoadLibraryExW resolves a
     * relative path through the DLL search order, which depends on the host's
     * process-wide directory configuration, so the same argument loaded on one
     * machine and failed on another. The loader now resolves a path-like
     * argument against the working directory first.
     */
    if (argc > 1) {
        memset(error, 0, sizeof(error));
        HoloLibrary *relative = holo_library_open(argv[1], error, sizeof(error));
        check("relative plugin path loads", relative != NULL);
        if (relative != NULL) {
            check("relative plugin exports its symbol",
                  holo_library_symbol(relative, "holo_platform_rel_probe") != NULL);
            /* Call it: a non-NULL export is not the same as the right code. */
            int (*probe)(void) =
                (int (*)(void))holo_library_symbol(relative,
                                                  "holo_platform_rel_probe");
            check("relative plugin symbol returns its value",
                  probe != NULL && probe() == 42);
            holo_library_close(relative);
        }
        else if (error[0] != '\0') {
            printf("  relative error: %s\n", error);
        }
        /* A path with a "./" prefix is the same file and must also load. */
        memset(error, 0, sizeof(error));
        HoloLibrary *dotted = holo_library_open("./zig-out/bin/platform-rel-lib.dll",
                                                error, sizeof(error));
        check("dot-prefixed relative plugin path loads", dotted != NULL);
        if (dotted != NULL) {
            holo_library_close(dotted);
        }
    }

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

    /* Atomic file replace (used by unit generation switches). */
    {
        const char *temp = getenv("TEMP");
        if (temp == NULL) {
            temp = ".";
        }
        char path_a[512];
        char path_b[512];
        snprintf(path_a, sizeof(path_a), "%s/holo-replace-a.txt", temp);
        snprintf(path_b, sizeof(path_b), "%s/holo-replace-b.txt", temp);

        FILE *file = fopen(path_a, "wb");
        check("create source file", file != NULL);
        if (file != NULL) {
            fputs("new", file);
            fclose(file);
        }
        file = fopen(path_b, "wb");
        check("create target file", file != NULL);
        if (file != NULL) {
            fputs("old", file);
            fclose(file);
        }

        memset(error, 0, sizeof(error));
        check("replace succeeds",
              holo_file_replace(path_a, path_b, error, sizeof(error)) == 0);
        check("replace leaves no error", error[0] == '\0');

        char content[8];
        memset(content, 0, sizeof(content));
        file = fopen(path_b, "rb");
        size_t read_bytes = 0;
        if (file != NULL) {
            read_bytes = fread(content, 1, sizeof(content) - 1, file);
            fclose(file);
        }
        check("target holds the new content",
              read_bytes == 3 && strcmp(content, "new") == 0);
        check("source is gone", fopen(path_a, "rb") == NULL);
        remove(path_b);
    }

    {
        const char *temp = getenv("TEMP");
        if (temp == NULL) {
            temp = ".";
        }
        check("existing path is reported", holo_path_exists(temp) == 1);
        check("missing path is not reported",
              holo_path_exists("holotheca-no-such-path-12345") == 0);
    }

    {
        /* A failed unpack must be able to delete its own partial directory. */
        const char *temp = getenv("TEMP");
        if (temp == NULL) {
            temp = ".";
        }
        char root[512];
        char first[512];
        char nested[512];
        char leaf[512];
        snprintf(root, sizeof(root), "%s/holo-tree-%d", temp, (int)get_process_id());
        snprintf(nested, sizeof(nested), "%s/a/b", root);
        snprintf(leaf, sizeof(leaf), "%s/a/b/c.txt", root);
        holo_remove_tree(root, NULL, 0);
        snprintf(first, sizeof(first), "%s/a", root);
        make_dir(root);
        make_dir(first);
        make_dir(nested);
        FILE *file = fopen(leaf, "wb");
        if (file != NULL) {
            fwrite("x", 1, 1, file);
            fclose(file);
        }
        check("nested tree exists before removal", holo_path_exists(leaf) == 1);
        check("remove_tree succeeds", holo_remove_tree(root, NULL, 0) == 0);
        check("remove_tree removes the whole tree", holo_path_exists(root) == 0);
        check("remove_tree on a missing path is a no-op",
              holo_remove_tree(root, NULL, 0) == 0);
    }

    if (failures != 0) {
        printf("platform tests: %d failure(s)\n", failures);
        return 1;
    }
    printf("platform tests: ok\n");
    return 0;
}
