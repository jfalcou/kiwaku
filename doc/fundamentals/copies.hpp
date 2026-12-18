#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_copies Copies and views

KIWAKU makes the same borrow-vs-own distinction as NumPy at the type level: a collection either
**borrows** caller-provided memory (`view`) or **owns** fresh storage (`table`). Every slice or
tile of either is itself a *borrowing view* that aliases the parent.

@section kwk_copies_none No copy at all

**A `view` never copies and never allocates.** It wraps a caller-provided source (C array,
`std::array`, contiguous range, or raw pointer) and adds shape, stride and accessor — its size
is a couple of pointers, independent of the data:

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float buffer[6] = {0, 1, 2, 3, 4, 5};
auto  v        = kwk::view(kwk::source = buffer, kwk::shape{6_c});
```

Reading and writing go straight to `buffer`.

- Every indexed sub-view (slice, tile, per-field fibre) is also **no-copy**.
- Slices and tiles alias the parent — modifying one is visible in all aliases.
- There is no way to slice and get a copy unless you explicitly ask for an owning result.

@section kwk_copies_shallow View or shallow copy

Copying the **value** of a view is shallow — both objects share the same descriptor:

```cpp
auto v  = kwk::view(kwk::source = buffer, kwk::shape{6_c});
auto w  = v;            // shallow copy: same memory, same extents
w[0] = 42;              // visible through v (and buffer)
```

There is **no copy-on-write** ownership. Ownership is an either/or:
- `view` borrows
- `table` owns

An owning `table` is **move-only** — copying the value does not compile:

```cpp
auto t = kwk::table(kwk::source = buffer, kwk::shape{n});
// auto u = t;   // does NOT compile: owning handle is move-only
```

Use a borrowed view to share owned data through a shareable handle.

@section kwk_copies_deep Deep copy

Two paths to an independent owning copy:

**At construction** — `kwk::table` with a source allocates and copies:

```cpp
float  buffer[4] = {1, 2, 3, 4};
auto   t         = kwk::table(kwk::source = buffer, kwk::shape{4_c});

t[0] = 99;        // buffer[0] is untouched (still 1)
```

A table built without an allocator stores its elements inline when its shape and its strides are
static and its region spans at most `kwk::config::stack_limit()` bytes, and on the heap otherwise.
A table built with `kwk::allocator = kwk::heap` stores its elements on the heap and keeps its
static shape. Each storage is a fresh, independent copy.

**After construction** — `kwk::copy` copies every cell element-wise:

```cpp
auto src = kwk::view(kwk::source = buffer, kwk::shape{4_c});
auto dst = kwk::table(kwk::shape{4_c});
kwk::copy(dst, src);                      // dst[i] = src[i] for every i
```

`kwk::copy` works on sub-views and mismatched-but-compatible layouts.

@section kwk_copies_overview Functions and methods overview

| NumPy             | KIWAKU spelling                      | Semantics                        |
|-------------------|--------------------------------------|----------------------------------|
| `np.asarray(buf)` | `kwk::view(kwk::source = buf, ...)`  | borrow; **no copy**, no allocation |
| slice / tile      | `v[sl]` / `v[i,...]`                 | borrow; aliasing sub-view, **no copy**
| | value copy of a view | `auto w = v;`                     | shallow copy of the descriptor; both
alias | | value copy of an owning table | *(not allowed)*        | owning handle is move-only | |
`a.copy()`        | `kwk::table(kwk::source = a, ...)`   | owns a fresh, independent copy  | | `b[:]
= a[:]`     | `kwk::copy(dst, src)`                | element-wise deep copy          | | const
source      | `kwk::source = cref`                 | borrowed but compile-time read-only |

Rule of thumb: **construct with `view` to borrow, `table` to own, slice to borrow a region**.
Deep copies happen only at `table` construction or through `kwk::copy` — never implicitly behind
indexing.

**/
