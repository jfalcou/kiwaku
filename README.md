# KIWAKU - Shape Up Your Data

[![Release](https://img.shields.io/github/v/release/jfalcou/kiwaku?style=plastic&label=release)](https://github.com/jfalcou/kiwaku/releases/latest)
[![License](https://img.shields.io/badge/license-BSL-green?style=plastic)](./LICENSE.md)
[![Discord](https://img.shields.io/discord/692734675726237696?style=plastic)](https://discord.com/channels/692734675726237696/692735300522344468)
[![Integration](https://github.com/jfalcou/kiwaku/actions/workflows/integration.yml/badge.svg)](https://github.com/jfalcou/kiwaku/actions/workflows/integration.yml)
[![Coverage](https://img.shields.io/endpoint?url=https://jfalcou.github.io/kiwaku/coverage/badge.json&style=plastic&cacheSeconds=1800)](https://jfalcou.github.io/kiwaku/coverage/)
[![CI](https://github.com/jfalcou/kiwaku/actions/workflows/ci.yml/badge.svg?event=schedule)](https://github.com/jfalcou/kiwaku/actions/workflows/ci.yml?query=event%3Aschedule)

## Summary

**KIWAKU** is a C++23 collection of high performance data containers and related tools. A
collection is described declaratively from typed settings, and the concrete type is derived from
that description. Three factories differ only in the value backend:

- `kwk::view`: borrows an existing region (non-owning, zero-copy)
- `kwk::table`: owns a fresh region (allocation)
- `kwk::generator`: computes every value from a callable (function-backed, no storage)

with runtime and compile-time shapes, sliced sub-views, boundary conditions, and whole-array
algorithms.

## Examples

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float data[6] = {1, 2, 3, 4, 5, 6};
auto  v = kwk::view(kwk::source = data, kwk::shape{6_c});   // borrows `data`
auto  t = kwk::table(kwk::source = data, kwk::shape{6_c});  // owns a copy

v[4];                   // == 5.f
v[kwk::slicer{1, 5, 1}]; // a slice: a borrowed sub-view
```

## Getting Started

```cmake
CPMAddPackage(NAME KIWAKU GIT_REPOSITORY https://github.com/jfalcou/kiwaku GIT_TAG main)
target_link_libraries(mine PRIVATE kiwaku::kiwaku)
```

Or point CMake at an installed copy:

```cmake
find_package(kiwaku REQUIRED)
target_link_libraries(mine PRIVATE kiwaku::kiwaku)
```

## Building

```bash
cmake -S . -B build -G Ninja
cmake --build build --target kiwaku-test
ctest --test-dir build
```

`KIWAKU_BUILD_DOCUMENTATION=ON` adds the `kiwaku-doxygen` target, `KIWAKU_ENABLE_SANITIZERS=ON`
builds the tests under ASan and UBSan, and `KIWAKU_ENABLE_COVERAGE=ON` adds `kiwaku-coverage-report`.

## Licence

[BSL-1.0](./LICENSE.md)
