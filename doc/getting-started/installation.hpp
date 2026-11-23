#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_installation Installation

KIWAKU is a **header-only library** with **no required runtime dependency**. Installing means making
the headers reachable from your compiler; there is nothing to build or link. The only dependency is
the header-only companion library **Kumi**.

@section kwk_installation_requirements Requirements

- **C++23-compatible compiler** (or C++20 feature-complete — the installed package uses
`cxx_std_20`)
- **CMake 3.24 or newer** — for CPM, installed package consumption, or building from sources

@section kwk_installation_cpm With CPM

The simplest approach — add to your top-level `CMakeLists.txt`:

```cmake
CPMAddPackage(NAME KIWAKU GIT_REPOSITORY https://github.com/jfalcou/kiwaku GIT_TAG main)
```

Then link against the package target:

```cmake
target_link_libraries(my_app PRIVATE kiwaku::kiwaku)
```

Include with:

```cpp
#include <kiwaku/kiwaku.hpp>
```

@section kwk_installation_cmake With an installed package

Install KIWAKU to a prefix:

```sh
cmake -S . -B build -DKIWAKU_BUILD_TEST=OFF
cmake --install build --prefix /path/to/kiwaku-prefix
```

Then consume from another project:

```cmake
find_package(kiwaku REQUIRED)
target_link_libraries(my_app PRIVATE kiwaku::kiwaku)
```

@section kwk_installation_standalone From the sources

To build tests and/or documentation:

```sh
cmake -S . -B build -DKIWAKU_BUILD_TEST=ON -DKIWAKU_BUILD_DOCUMENTATION=ON
cmake --build build
```

Useful options:

| Option | Default | Description |
|--------|---------|-------------|
| `KIWAKU_BUILD_TEST` | `ON` | Build the unit-test suite |
| `KIWAKU_BUILD_DOCUMENTATION` | `OFF` | Generate Doxygen site into `build/doc` |
| `KIWAKU_ENABLE_SANITIZERS` | `OFF` | ASan + UBSan on tests |
| `KIWAKU_ENABLE_COVERAGE` | `OFF` | Code-coverage instrumentation |
| `KIWAKU_QUIET` | — | Silence configure-time option summary |

The public umbrella header is `include/kiwaku/kiwaku.hpp`.

**/
