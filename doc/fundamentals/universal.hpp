#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_universal Universal functions

**KIWAKU has no universal-function layer and no reductions.** There is no element-wise
operator algebra, no `sum`/`mean`/`product`, and no "apply a functor to every element"
mechanism beyond four explicit whole-collection algorithms.

@section kwk_universal_elementwise Element-wise application

Four whole-collection algorithms iterate the n-dimensional shape:

| Name | Invocation | Effect |
|------|-----------|--------|
| `kwk::copy`   | `kwk::copy(out, in)`        | `out[i..] = in[i..]` for every position |
| `kwk::fill`   | `kwk::fill(c, value)`       | `c[i..] = value` for every position |
| `kwk::initialize` | `kwk::initialize(c)`    | start object lifetime of every element |
| `kwk::destroy` | `kwk::destroy(c)`          | end object lifetime of every element |

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float data[6] = {1, 2, 3, 4, 5, 6};
auto  v      = kwk::view(kwk::source = data, kwk::shape{2_c, 3_c});

kwk::fill(v, 0.0f);              // v[:] = 0  (in place)

float out[6] = {};
auto  d      = kwk::view(kwk::source = out, kwk::shape{2_c, 3_c});
kwk::copy(d, v);                 // d[i..] = v[i..]
```

**No element-wise arithmetic** (`v + w`, `v * 2`, `kwk::sin(v)` do not exist).
Element-wise application is an explicit position loop:

```cpp
#include <cmath>
for (std::size_t i = 0; i < v->size(); ++i)
  v[i] = std::sin(v[i]);
```

Multi-dimensional spaces: nest over the axes via `->indexes(dim)`, the enumerable range of each
dimension:

```cpp
for (std::size_t i : v->indexes(0))
  for (std::size_t j : v->indexes(1))
    v[i, j] = ...;                 // visit order chosen by the nesting, not the storage order
```

`indexes(dim)` also composes with slicers (e.g. `kwk::between`, `kwk::at` or a raw
`kwk::slicer {b, e, s}` with explicit bounds) to iterate a strided or bounded sub-domain.

@section kwk_universal_reductions Reductions

No reduction primitives — no `sum`, `mean`, `prod`, `min`/`max`, no `axis=` partial reduction.
Pattern is an explicit accumulator fold:

```cpp
double acc = 0.0;
for (std::size_t i = 0; i < v->size(); ++i) acc += v[i];
double mean = acc / v->size();
```

@section kwk_universal_custom Bringing your own

The seam for **your own whole-collection algorithm** is the internal Cartesian walk:

```cpp
namespace my
{
  template<kwk::concepts::collection C, typename F>
  constexpr void for_each(C& c, F f)
  {
    for (std::size_t i = 0; i < c->size(); ++i)
      f(c[i]);
  }
}

my::for_each(v, [](float& x) { x = x * x + 1; });
```

For product (SoA) kinds, read/write each field through `kwk::get<I>`:

```cpp
my::for_each(kwk::get<0>(rec), [](float& x){ x *= 2; });
```

Takeaway: **element-wise maths and reductions use explicit loops and accumulators**;
`kwk::copy`/`kwk::fill`/`kwk::initialize`/`kwk::destroy` are the only built-in algorithms.

**/
