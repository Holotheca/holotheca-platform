const std = @import("std");

// holotheca-platform: C 动态库加载器。
// 自测：zig build test（不依赖任何其他仓库）。
pub fn build(b: *std.Build) void {
    const target = b.standardTargetOptions(.{});
    const optimize = b.standardOptimizeOption(.{});

    const lib_mod = b.createModule(.{
        .target = target,
        .optimize = optimize,
        .link_libc = true,
    });
    lib_mod.addIncludePath(b.path("include"));
    lib_mod.addCSourceFiles(.{
        .files = &.{"src/platform.c"},
        .flags = &.{ "-fno-sanitize=all", "-std=c99" },
    });

    const lib = b.addLibrary(.{
        .name = "platform",
        .linkage = .static,
        .root_module = lib_mod,
    });
    b.installArtifact(lib);

    const test_mod = b.createModule(.{
        .target = target,
        .optimize = optimize,
        .link_libc = true,
    });
    test_mod.addIncludePath(b.path("include"));
    test_mod.addCSourceFiles(.{
        .files = &.{"tests/test_platform.c"},
        .flags = &.{ "-fno-sanitize=all", "-std=c99" },
    });
    test_mod.linkLibrary(lib);

    const tests = b.addExecutable(.{
        .name = "platform-tests",
        .root_module = test_mod,
    });

    const run_tests = b.addRunArtifact(tests);
    const test_step = b.step("test", "Run platform tests");
    test_step.dependOn(&run_tests.step);
}
