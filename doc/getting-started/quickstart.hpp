#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_quickstart Quickstart

@section kwk_quickstart_first A first container

Include KIWAKU and its compile-time extent literals:

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;
```

A *view* borrows memory you own; a *table* owns a fresh region:

```cpp
float  data[6] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
auto   a      = kwk::view(kwk::source = data, kwk::shape{2_c, 3_c});   // 2x3 view over `data`
```

Inspection:

```cpp
a.ndim;          // 2, compile-time constant
a->shape();      // {2, 3}
a->size();       // 6 (total element count)
```

Reading uses one index per dimension for a scalar; fewer indices yield a sub-view:

```cpp
a[0, 0]      == 1.f;    // row 0, column 0
a[1, 2]      == 6.f;    // row 1, column 2
a[0]         ;          // partial index -> borrowed 1x3 sub-view (tile)
a[0][0, 2]   == 3.f;    // index into the tile
```

Writing updates the underlying memory:

```cpp
a[0, 0] = 9.f;          // writes through the view into `data`
data[0]  ;              // now == 9.f
```

@section kwk_quickstart_operations Operating on it

Slicing returns a borrowed sub-view (aliasing, not a copy):

```cpp
using kwk::_;
auto row = a[1];                        // second row, aliasing `data`
auto mid = a[kwk::slicer{0, 2, 1}];     // first two columns, still aliasing `data`
```

Boundary conditions for out-of-domain reads, and a quantizer for fractional positions:

```cpp
auto v = kwk::view(kwk::source = data, kwk::shape{6_c});
auto t = kwk::view(kwk::source = data, kwk::shape{6_c}, kwk::wrap);                   // periodic
auto l = kwk::view(kwk::source = data, kwk::shape{6_c}, kwk::continuous = kwk::round);
l[2.5];     // rounds to 3, then reads
```

Whole-collection algorithms iterate the shape:

```cpp
kwk::fill(a, 0.0f);        // every cell of `a` becomes 0
kwk::copy( dst, src );     // dst[i..] = src[i..] element-wise
```

Generator-defined spaces evaluate on demand and never allocate. The callable receives the
position's **flat index** (the dot product of the coordinates with the strides), not the
coordinate pair:

```cpp
// Over shape{3_c, 4_c} the strides are {4, 1} : the callable receives i * 4 + j.
constexpr auto rowsum = [](auto n) { return (n / 4) + (n % 4); };
auto g = kwk::generator(rowsum, kwk::shape{3_c, 4_c});
g[1, 2];     // == 3 (coordinates 1 + 2, recovered from flat 6)
```

For struct-of-arrays containers, see `kwk::as<K>` in the fundamentals pages.

@section kwk_quickstart_next Where to go next

- @ref kwk_beginners — absolute basics: containers, shapes, ownership
- @ref kwk_creation — all ways to build a container
- @ref kwk_indexing and @ref kwk_slicing — reading and re-shaping data
- @ref kwk_copies — when copying happens and when it does not
- @ref kwk_fundamentals — the full topic list

**/
