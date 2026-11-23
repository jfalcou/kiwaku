#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_indexing Indexing on containers

@section kwk_indexing_basics Indexing, slicing and iterating

Positional indexing reads or writes a cell. Use **one index per dimension** to get a scalar;
outer dimension first, like NumPy:

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float   grid[12] = {0,1,2,3,4,5,6,7,8,9,10,11};
auto    a        = kwk::view(kwk::source = grid, kwk::shape{3_c, 4_c});

a[0, 0];      // reads  grid[0]  == 0
a[2, 3];      // reads  grid[11] == 11
a[1, 2] = 9;  // writes grid[6]
```

Indexing **writes through**: a `view`'s assignments update the underlying source memory.

**Partial indexing and tiles.** With a nested shape (tile layout), fewer indices than dimensions
return a **tiled sub-collection** aliasing the parent:

```cpp
auto v = kwk::view(kwk::source = grid, kwk::shape{3_c, kwk::shape{2_c, 2_c}});  // 3 tiles of 2x2

auto tile = v[1];              // inner 2x2 block of tile 1
tile[0, 1];                    // reads inside that block
```

Multiple dimensions can be indexed together:

```cpp
auto u = kwk::view(kwk::source = grid, kwk::shape{kwk::shape{2_c, 2_c}, kwk::shape{2_c, 2_c}});
auto t = u[1, 0];              // inner block at grid row 1, column 0
```

**Boundary modes** determine which positions are legal and what a read returns:

| Mode | Behaviour |
|------|-----------|
| `clamp` | past-end clamps to last cell |
| `tile` | wraps the domain (periodic) |
| `mirror` | reflects at boundaries |

```cpp
auto c = kwk::view(kwk::source = grid, kwk::shape{12_c}, kwk::clamp);
auto p = kwk::view(kwk::source = grid, kwk::shape{12_c}, kwk::tile);
auto m = kwk::view(kwk::source = grid, kwk::shape{12_c}, kwk::mirror);

c[-1] == c[0];      // clamped to the first cell
p[12] == p[0];      // periodic
m[12] == m[11];     // mirrored back
```

The `linear` interpolator blends fractional positions (@ref kwk_slicing).

Iterating means visiting every cell positionally — KIWAKU's whole-collection algorithms
(`kwk::copy`, `kwk::fill`, …) handle this (@ref kwk_universal).

@section kwk_indexing_arrays Indexing with containers of indices

KIWAKU does **not** support fancy indexing (selecting cells with a container of indices).
Build a destination and copy wanted cells with `kwk::copy`, or write the loop manually.

@section kwk_indexing_boolean Indexing with boolean containers

No boolean-mask indexing is provided. There is no faithful C++ equivalent without
run-time indirection. Iterate the condition explicitly and select with a loop.

@section kwk_indexing_mesh Building index meshes

No index-mesh builder (`np.indices`/`np.mgrid` equivalent). Generate a position grid
as a regular container or use a `kwk::generator` space that folds the flat index into
coordinates (@ref kwk_creation).

@section kwk_indexing_strings Indexing with strings

String-indexed field access is not supported — C++ kinds are statically typed.
For a product kind, address fields by position:

```cpp
using K = kumi::tuple<float, double>;

float       fs[4] = {1.f, 2.f, 3.f, 4.f};
double      ds[4] = {10., 20., 30., 40.};

auto s = kwk::table(kwk::source = kumi::tuple{fs, ds}, kwk::shape{4_c}, kwk::as<K>());

auto  x = kwk::get<0>(s);   // the float  field
auto  y = kwk::get<1>(s);   // the double field
```

Field ordering is fixed by the kind at compile time (@ref kwk_data_types).

**/
