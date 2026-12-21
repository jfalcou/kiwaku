#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_copies Copies and views

At the type level, **KIWAKU** makes the same distinction as NumPy between borrowing and owning:
a collection either **borrows** caller-provided memory (`view`) or **owns** fresh storage
(`table`). Every slice or tile of either is itself a *borrowing view* that aliases the parent.

@section kwk_copies_none No copy at all

A `view` never copies and never allocates. It wraps a caller-provided source (C array,
`std::array`, contiguous range, or raw pointer) and adds shape, stride and accessor. Its size is
a few machine words, independent of the data:

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float buffer[6] = {0, 1, 2, 3, 4, 5};
auto  v        = kwk::view(kwk::source = buffer, kwk::shape{6_c});
```

Reading and writing go straight to `buffer`.

- Every indexed sub-view (slice, tile, per-field fiber) is also a view, which copies nothing.
- Slices and tiles alias the parent: a change made through one is visible through all aliases.
- There is no way to slice and get a copy unless you explicitly ask for an owning result.

@section kwk_copies_shallow View or shallow copy

Copying the **value** of a view is shallow, and the copy has the same descriptor as the original:

```cpp
auto v  = kwk::view(kwk::source = buffer, kwk::shape{6_c});
auto w  = v;            // shallow copy: same memory, same extents
w[0] = 42;              // visible through v (and buffer)
```

There is **no copy-on-write** ownership. Ownership is an either/or:
- `view` borrows
- `table` owns

Copying a `table` copies its elements. The copy has a storage of its own and never aliases its
source:

```cpp
auto t = kwk::table(kwk::source = buffer, kwk::shape{6_c});
auto u = t;             // deep copy: u owns six elements of its own
u[0] = 42;              // t[0] and buffer[0] keep their value
```

A view over a table shares its elements, where a copy of the table duplicates them.

@section kwk_copies_deep Deep copy

Three operations produce an independent owning copy.

The copy constructor and the copy assignment of a table copy every element.

A table allocates and copies **at its construction** from a source:

```cpp
float  buffer[4] = {1, 2, 3, 4};
auto   t         = kwk::table(kwk::source = buffer, kwk::shape{4_c});

t[0] = 99;        // buffer[0] is untouched (still 1)
```

A table built without an allocator stores its elements inline when its shape and its strides are
static and its region spans at most `kwk::config::stack_limit()` bytes, and on the heap otherwise.
A table built with `kwk::allocator = kwk::heap` stores its elements on the heap and keeps its
static shape. Each storage is a fresh, independent copy.

`kwk::copy` copies every element **after construction**:

```cpp
auto src = kwk::view(kwk::source = buffer, kwk::shape{4_c});
auto dst = kwk::table(kwk::shape{4_c});
kwk::copy(dst, src);                      // dst[i] = src[i] for every i
```

`kwk::copy` works on sub-views and mismatched-but-compatible layouts.

@section kwk_copies_overview Functions and methods overview

| NumPy             | KIWAKU spelling                      | Semantics                        |
|-------------------|--------------------------------------|----------------------------------|
| `np.asarray(buf)` | `kwk::view(kwk::source = buf, ...)`  | borrows, without a copy or an allocation |
| slice or tile     | `v[sl]` or `v[i,...]`                | borrows, the sub-view aliases its parent |
| `w = v.view()`    | `auto w = v;` on a view              | shallow copy of the descriptor, `w` aliases `v` |
| `u = t.copy()`    | `auto u = t;` on a table             | deep copy, `u` owns its elements |
| `a.copy()`        | `kwk::table(kwk::source = a, ...)`   | owns a fresh, independent copy |
| `b[:] = a[:]`     | `kwk::copy(dst, src)`                | element-wise deep copy |
| const source      | `kwk::source = cref`                 | borrowed and read-only at compile time |

A `view` borrows the memory of its source, and a `table` owns its elements. A slice borrows a
region of either. A deep copy happens in three cases, and never through an index or a slice:

- a table is built from a source.
- a table is copied.
- `kwk::copy` is called.

**/
