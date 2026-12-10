#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_interoperability Interoperability with other libraries

KIWAKU is header-only with no runtime dependency beyond Kumi. Interoperability means the ability
to **wrap someone else's memory as a collection** with `kwk::view`/`kwk::table` and a
`kwk::source` — no conversion, no intermediate copy, no foreign-object protocol. Anything
already contiguous in memory becomes a KIWAKU collection over that same memory.

@section kwk_interoperability_std The standard library

Every contiguous STL container is a valid `kwk::source`:

```cpp
#include <kiwaku/kiwaku.hpp>
#include <vector>
#include <array>
using namespace kwk::literals;

std::vector<float> vec = {1.f, 2.f, 3.f, 4.f};
auto v = kwk::view(kwk::source = vec, kwk::shape{4_c});   // borrows vec's storage

std::array<double, 4> arr = {10., 20., 30., 40.};
auto a = kwk::view(kwk::source = arr, kwk::shape{4_c});   // borrows arr's storage

float c_arr[4] = {0, 1, 2, 3};
auto c = kwk::view(kwk::source = c_arr, kwk::shape{4_c}); // borrows the C array
```

Writes through a `view` land in the source container. A `const` source makes the view
**read-only at compile time**. Whole-array operations work directly: `kwk::fill(v, 0.0f)`,
`kwk::copy(dst, v)`.

@section kwk_interoperability_simd SIMD types

The element **kind is a C++ type** (`kwk::as<T>()` / `->kind()`), so a SIMD register type is
a valid element kind:

```cpp
using vec_t = /* a SIMD / fixed-width register type */
;
auto simd = kwk::view(kwk::source = regs, kwk::shape {N}, kwk::as<vec_t>());
```

    The geometry(shape / stride / accessor) is decoupled from the memory scheme,
    so compound kinds also work
    : `kwk::as<kumi::tuple<T...>>()` lays out struct
    -
    of
    -
    arrays(@ref kwk_data_types)
    , pairing with per -
          component SIMD access through @ref kwk_indexing.

          @section kwk_interoperability_external Foreign container types

          The `kwk::source` contract is minimal — a
          pointer(or tuple of pointers) plus an extent — so **any foreign
          contiguous buffer **can be wrapped without the foreign type being KIWAKU
          -
          aware
    :

```cpp
    // Wrap a raw, caller-owned buffer as a borrowed 2x3 collection:
    float *foreign = /* ... */;
auto grid          = kwk::view(kwk::source = foreign, kwk::shape {2_c, 3_c});

// Wrap a non-uniform stride explicitly (e.g. interleaved/AoS buffer):
auto strided       = kwk::view(kwk::source = foreign,
                               kwk::shape {2_c, 3_c},
                               kwk::of_stride = kwk::stride {1_c, 2_c});
```

        ** Array -
    of -
    structures records from another library** map to a product kind.Given a foreign record type `K`
    :

```cpp using K                                = kumi::tuple<float, double>;

std::vector<kumi::tuple<float, double>> points = /* foreign AoS records */;
auto                  soa = kwk::table(kwk::source = points, kwk::as<K>()); // transposed to SoA

// or wrap already-separated per-field arrays (no copy):
std::array<float, 4>  xs;
std::array<double, 4> ys;
auto                  v =
    kwk::view(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {4_c}, kwk::as<K>());
```

**A buffer protocol without a protocol**: as long as data is contiguous (interleaved or strided,
records or parallel arrays), KIWAKU addresses it in place through @ref kwk_indexing and the
memory algorithms.

**/
