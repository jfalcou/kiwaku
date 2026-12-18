#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_for_numpy KIWAKU for NumPy users

Memory is allocated only when a `kwk::table` is built, and a `kwk::view` never owns its elements.
The unifying abstraction of **KIWAKU** is a **collection**: an n-dimensional space read and written
through a uniform, NumPy-like position syntax.

@section kwk_for_numpy_vocabulary Vocabulary

| NumPy | KIWAKU | Meaning |
|-------|--------|---------|
| `ndarray` | `kwk::table` / `kwk::view` | n-dimensional array: `table` owns, `view` borrows |
| `shape` | `kwk::shape{...}` / `->shape()` | per-axis extents |
| `ndim` / `size` | `.ndim` (compile-time) / `->size()` | dimension count / total element count |
| `strides` | `->stride()` / the layout | element distances between cells |
| `dtype` | `kwk::as<T>()` / `->kind()` | element kind: a scalar or a product type |
| `lvalue`/`rvalue` base | `kwk::source = ptr` (const ⇒ read-only) | owned vs borrowed source |
| array of structs | `kwk::as<K>` product kind | struct-of-arrays table, fields via `kwk::get<I>` |
| `a[i]` on an n-d array | partial indexing | fewer indices than ndim yield a sub-collection |
| broadcasting | function-defined spaces | evaluated on demand by a `kwk::generator` |
| `np.copyto` / `ndarray.fill` | `kwk::copy` / `kwk::fill` | element-wise algorithms |

@section kwk_for_numpy_creation Creating arrays

Extent constants use the ``_c`` suffix from `kwk::literals` (compile-time), and plain integers are
runtime ("dynamic") extents.

A **borrowed view** is the equivalent of `np.asarray` on a buffer:

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float        ref[4]  = {1, 2, 3, 4};
float const  cref[4] = {1, 2, 3, 4};

auto v = kwk::view(kwk::source = ref,  kwk::shape{4_c});   // mutable, borrowed
auto r = kwk::view(kwk::source = cref, kwk::shape{4_c});   // const source => read-only
```

An **owning table** copies its source, like `np.array`:

```cpp
auto t = kwk::table(kwk::source = ref, kwk::shape{4_c});
```

A table built **without a source** is an uninitialized owner, to combine with `kwk::fill` or a
generator. Its elements are `double` unless `kwk::as` names another kind:

```cpp
auto m = kwk::table(kwk::shape{2_c, 3_c}, kwk::as<float>());   // 2 x 3 floats, uninitialized
```

A **function-defined** collection has no memory at all, the closest to a lazy/broadcast expression:

```cpp
// The callable receives the flat index (i * 4 + j over shape{3_c, 4_c}); fold it against the
// shape to recover the coordinates.
constexpr auto sum_of = [](auto n) { return (n / 4) + (n % 4); };
auto g = kwk::generator(sum_of, kwk::shape{3_c, 4_c});  // g[i,j] == i + j
```

@section kwk_for_numpy_indexing Indexing and slicing

An element is read by **scalar indexing**, `t[i]` for 1D and `t[i, j]` for 2D:

```cpp
v[0]        // first element
m[1, 2]     // row 1, column 2
```

Partial indexing, with fewer indices than `ndim`, yields a sub-collection without the dimensions
of its indices: a row of a 2D table as in NumPy, and a tile of a nested shape.

```cpp
m[1]           // row 1, a 1D collection of 3 elements

float tiled[12] = {};
auto  w = kwk::view(kwk::source = tiled, kwk::shape{3, kwk::shape{2, 2}}); // 3 tiles of 2x2
w[1]           // the second 2x2 tile (a collection, not a number)
w[1][0, 1]     // then an element inside it
```

[Slicing](@ref kwk_slicing) mirrors `a[start:stop:step]` via `kwk::slicer`:

```cpp
using kwk::_;
v[kwk::slicer{0, 4, 2}];            // a[0:4:2]
v[kwk::slicer{_, kwk::end / 2, 1}]; // a[:len(a) // 2]
v[kwk::slicer{kwk::end - 3, _, 1}]; // a[-3:]
```

A bound outside the dimension is clamped to it. A negative bound is a position before the first
index, where NumPy counts it from the end: `kwk::end - 3` is the `-3` of NumPy. An index beside a
slicer or `_`, `m[_, 1]`, keeps its dimension with the extent 1.

A slice returns a **borrowed sub-view** aliasing the parent. A value written through it is visible
in the parent.

@section kwk_for_numpy_boundary Boundary conditions and real coordinates

Attach a boundary condition for out-of-range positions, and a quantizer for fractional
coordinates:

```cpp
auto v_c = kwk::view(kwk::source = ref, kwk::shape{4_c}, kwk::clamp);  // out-of-range clamps
auto v_t = kwk::view(kwk::source = ref, kwk::shape{4_c}, kwk::wrap);   // periodic wrap
auto v_m = kwk::view(kwk::source = ref, kwk::shape{4_c}, kwk::mirror); // reflect/symmetric
auto v_q = kwk::view(kwk::source = ref, kwk::shape{4_c}, kwk::continuous = kwk::round);
v_q[2.5]     // rounds to 3, then reads
```

Quantizers: `kwk::continuous = kwk::floor`, `round`, `nearest`.
Boundary conditions: `kwk::clamp`, `kwk::wrap`, `kwk::mirror`, `kwk::extend<N>`.

@section kwk_for_numpy_soa Structured arrays

A **product kind** is the KIWAKU analogue of a NumPy structured array:

```cpp
using K = kumi::tuple<float, double>;

std::array<float, 4>  xs = {1.f, 2.f, 3.f, 4.f};
std::array<double, 4> ys = {10., 20., 30., 40.};

auto s = kwk::table(kwk::source = kumi::tuple{xs.data(), ys.data()}
                  , kwk::shape{4_c}
                  , kwk::as<K>());        // SoA: two parallel fibers

kwk::get<0>(s)[1] = 111.f;                // write through field 0
auto fx = kwk::get<0>(s);                 // a scalar (float) 1D collection
```

A range of records (`std::vector<kumi::tuple<...>>`, array-of-structs) is transposed into SoA
when an owning table is built from it.

@section kwk_for_numpy_algorithms Whole-array operations

| NumPy | KIWAKU |
|-------|--------|
| `b[:] = a[:]` | `kwk::copy(out, in)` |
| `a[:] = v`    | `kwk::fill(a, v)` |
| `np.fromfunction` / broadcast | `kwk::generator(f, kwk::shape{...})` |
| struct field access | `kwk::get<I>(a)` |

```cpp
kwk::fill(m, 0.0f);            // like a[:] = 0 on the owning table
kwk::copy(out, in);            // element-wise out[i..] = in[i..]
```

@section kwk_for_numpy_pitfalls Pitfalls

- **`view` borrows, `table` owns.** A `view` never allocates and never outlives its source.
- **Const source ⇒ read-only at compile time.** Wrapping a `const` array makes writes a compile
error.
- **Slices and tiles alias.** Modifying a sub-view modifies the parent.
- **A generator space re-evaluates every read.** It never allocates but is not cached.
- **Product-kind fields are parallel fibers.** `kwk::get<I>(a)` returns a collection over one field.
- **Partial indexing yields a collection, not a number.** `w[1]` on a 3×2×2 space is a 2×2
sub-collection.

**/
