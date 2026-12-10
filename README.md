# holotheca-platform

Minimal C dynamic-library loader used by the kernel and test harnesses.

- Windows: `LoadLibraryExW` / `GetProcAddress` / `FreeLibrary`
- POSIX: `dlopen` / `dlsym` / `dlclose`
- Errors are returned as human-readable strings (UTF-8 paths on Windows are
  converted with `MultiByteToWideChar`).

## Build

The dev workspace builds it with `zig cc` into `libplatform.a`.

## License

Apache-2.0.
