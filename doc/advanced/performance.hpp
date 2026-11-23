#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_performance Writing performant code

NumPy performance advice — *vectorize, avoid per-element loops, avoid copies* — maps onto three
type-level properties of KIWAKU: element access is a direct `operator[]` over memory, ownership
is an either/or (`view` vs `table`), and sub-views are borrows that never copy.

@section kwk_performance_access Access patterns

Element access is a plain C++ `operator[]` — no virtual call, no interpreter. The accessor,
boundary and interpolator are resolved at compile time into inline code:

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

auto v = kwk::view(kwk::source = buf, kwk::shape{2_c, 3_c});
float x = v[1, 2];        // direct indexed read; stages are inline
```

For tight element-wise passes, iterate the flat space (as the whole-collection algorithms do):

```cpp
for (std::size_t i = 0; i < v->size(); ++i) v[i] = std::sqrt(v[i]);
```

**Compile-time extents** (the ``_c`` literal) keep stride arithmetic fully static, enabling
unrolling and register keep-alive:

```cpp
auto fast = kwk::view(kwk::source = buf, kwk::shape{4_c});   // static strides
auto dyn  = kwk::view(kwk::source = buf, kwk::shape{n});    // runtime address arithmetic
```

Boundary (`clamp`/`tile`/`mirror`) and interpolator (`linear`/`nearest`/`floor`/`ceil`/`round`)
strategies are selected at type time — absent stages carry no state and cost no branch.

@section kwk_performance_copies Avoiding needless copies

**Borrow by default.** A `view` allocates nothing, footprint ≈ pointer + shape descriptor:

```cpp
auto v = kwk::view(kwk::source = buf, kwk::shape{4_c});   // no allocation, sizeof = void*
```

**Own only where you must.** A `table` copies its source:

| Spelling | Storage |
|----------|---------|
| `kwk::table(..., kwk::shape{4_c})` | inline stack storage |
| `kwk::table(..., kwk::shape{n})` | one heap allocation |

**Sub-views never copy.** Slicing and tile indexing produce borrowed collections. To get an
independent copy, ask explicitly (`kwk::table(kwk::source = ...)` or `kwk::copy(dst, src)`).

**Generator-defined spaces allocate nothing.** A `kwk::generator` space stores the callable and
no memory (the whole object can collapse to a single byte) and evaluates every read on demand.
It re-evaluates per read: it's an expression, not a cache.

@section kwk_performance_measuring Measuring what you wrote

No benchmark harness shipped — use structural comparisons:

- **Time a whole pass**: build each variant, run over `->size()` reads, measure with `std::chrono`
  (compile in `-O2`/`-O3`)
- **Watch `sizeof(collection)`**: tells you whether storage is inline, borrowed, or heap-owned
- **Compare borrow vs own**: same computation with `view` over caller buffer vs `table` copies
- **Check the assembly** (`-S` or godbolt): straight loads/stores, not calls, for element-wise loops

Vectorizing is a matter of choosing compile-time geometry and borrow semantics.

**/
