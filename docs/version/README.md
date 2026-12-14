# `version` — the version of C++ LEVER

Level L0 (outside the strata), domain infrastructure. Header `<lever/version>`, CMake target
`lever::version`. Example: [`examples/version/which.cpp`](../../examples/version/which.cpp).

As `<version>` is to the standard library: what a program may ask before it includes anything else.

| Name | What it is |
|---|---|
| `LEVER_VERSION_MAJOR`, `LEVER_VERSION_MINOR`, `LEVER_VERSION_PATCH` | integers, for the preprocessor |
| `LEVER_VERSION_STRING` | `"major.minor.patch"` |
| `lever::version` | a constant with `.major`, `.minor`, `.patch`, readable at compile time and at run time |

```cpp
#if __has_include(<lever/version>)
#    include <lever/version>
#    if LEVER_VERSION_MAJOR >= 1
//       … the stable interface
#    endif
#endif
```

- **It includes nothing and refuses nothing.** [`<lever/core>`](../core/README.md) refuses the
  compiler options that break a guarantee (`-ffast-math`…); `<lever/version>` holds macros and one
  constant, and compiles under any options and from C++17. A program, or another library, can learn
  the version whatever its own options.
- **It is a file of the repository**, not a file a build generates: with a bare include path
  (`-I include`), without CMake, every header of LEVER is there. The release step writes it from the
  file `VERSION`, and the CI checks that the two agree.
- Before 1.0.0, every minor version may change the interface.

## Design

[`design/decisions.md`](../../design/decisions.md): S62 (a library of its own, outside `core`; written
at release).
