// SPDX-License-Identifier: Apache-2.0
// Tiny dynamic library used by tests/test_platform.c to prove that a plugin
// given as a RELATIVE path loads. It exports one symbol whose presence the test
// checks, so a successful load is not inferred from a NULL error alone.
export fn holo_platform_rel_probe() callconv(.c) c_int {
    return 42;
}
