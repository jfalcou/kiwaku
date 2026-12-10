#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_for_numpy KIWAKU for NumPy users

KIWAKU is "NumPy that never allocates a view until you ask it to own something." Its unifying
abstraction is a **collection**: an n-dimensional space over which you read and write through a
uniform, NumPy-like position syntax. This page maps NumPy mental model to the exact KIWAKU spelling.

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
| fancy indexing | partial indexing | fewer indices than ndim yield a sub-collection |
| broadcasting | function-defined spaces | evaluated on demand by a `kwk::generator` |
| `np.copy` / `np.fill` | `kwk::copy` / `kwk::fill` | element-wise algorithms |

@section kwk_for_numpy_creation Creating arrays

Extent constants use the ``_c`` suffix from `kwk::literals` (compile-time); plain integers are
runtime ("dynamic") extents.

**Borrowed view** (like `np.asarray` on a buffer):

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float        ref[4]  = {1, 2, 3, 4};
float const  cref[4] = {1, 2, 3, 4};

auto v = kwk::view(kwk::source = ref,  kwk::shape{4_c});   // mutable, borrowed
auto r = kwk::view(kwk::source = cref, kwk::shape{4_c});   // const source => read-only
```

**Owning table** (fresh region allocated and source copied in, like `np.array`):

```cpp
auto t = kwk::table(kwk::source = ref, kwk::shape{4_c});
```

**Without a source**, the shape alone gives an uninitialized owner; combine with `kwk::fill`
or a generator:

```cpp
auto m = kwk::table(kwk::shape{2_c, 3_c});   // 2 x 3 matrix, uninitialized, then fill
```

**Function-defined (no memory at all)** — closest to a lazy/broadcast expression:

```cpp
// The callable receives the flat index (i * 4 + j over shape{3_c, 4_c}); fold it against the
// shape to recover the coordinates.
constexpr auto sum_of = [](auto n) { return (n / 4) + (n % 4); };
auto t = kwk::generator(sum_of, kwk::shape{3_c, 4_c});  // t[i,j] == i + j
```

@section kwk_for_numpy_indexing Indexing and slicing

**Scalar indexing** — `t[i]` for 1D, `t[i, j]` for 2D:

```cpp
v[0]        // first element
m[1, 2]     // row 1, column 2
```

Partial (fewer indices than `ndim`) indexing yields a **tiled sub-collection**:

```cpp
auto v = kwk::view(kwk::source = ref, kwk::shape{3, kwk::shape{2, 2}}); // 3 tiles of 2x2
v[1]           // the second 2x2 tile (a collection, not a number)
v[1][0, 1]     // then an element inside it
```

**Slicing** mirrors `a[start:stop:step]` via `kwk::slicer`:

```cpp
kwk::slicer{2, 6, 2};   // a[2:6:2]
kwk::end / 2;           // a[:len/2]
v[kwk::slicer{2, 4, 1}] // a[2:4]
```

A slice returns a **borrowed sub-view** aliasing the parent — writing through it is visible in the
parent.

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

auto v = kwk::table(kwk::source = kumi::tuple{xs.data(), ys.data()}
                  , kwk::shape{4_c}
                  , kwk::as<K>());        // SoA: two parallel fibres

kwk::get<0>(v)[1] = 111.f;                // write through field 0
auto fx = kwk::get<0>(v);                 // a scalar (float) 1D collection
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
- **Product-kind fields are parallel fibres.** `kwk::get<I>(a)` returns a collection over one field.
- **Partial indexing yields a collection, not a number.** `v[1]` on a 3×2×2 space is a 2×2
sub-collection.

**/
