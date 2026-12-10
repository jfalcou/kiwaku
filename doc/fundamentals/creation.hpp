#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_creation Container creation

Three space factories differ only in the **value backend** of the collection they build:

- **`kwk::table`** — owns its memory (allocation).
- **`kwk::view`** — borrows an existing region (non-owning, zero-copy).
- **`kwk::generator`** — computes every value from a callable (function-backed, no storage at
  all).

@section kwk_creation_literals From values

KIWAKU has **no literal array constructor** — you cannot brace-construct from a list of values.
Wrap values held in a C array, `std::array`, or contiguous range instead:

```cpp
float data[3] = {1.f, 2.f, 3.f};
auto  a      = kwk::table(kwk::source = data, kwk::shape{3_c});   // owns a copy
auto  v      = kwk::view (kwk::source = data, kwk::shape{3_c});   // borrows
```

A literal-value constructor is a candidate future feature — part of the
deferred feature set.

@section kwk_creation_shapes From a shape

Every container takes a @ref kwk_shape; shapes may combine runtime and compile-time extents:

```cpp
using namespace kwk::literals;

float src[12] = {0,1,2,3,4,5,6,7,8,9,10,11};

auto  a = kwk::table(kwk::source = src, kwk::shape{3_c, 4_c});  // static 3x4
auto  b = kwk::table(kwk::source = src, kwk::shape{3,  4  });   // dynamic 3x4
auto  c = kwk::table(kwk::source = src, kwk::shape{3_c, 4 });   // mixed
auto  d = kwk::view (kwk::source = src, kwk::shape{12_c});      // flat 1D view
```

Omit the memory source and derive the shape from `kwk::of_shape`:

```cpp
auto  e = kwk::table(kwk::source = src, kwk::of_shape = kwk::shape{2_c, 6_c});
```

@section kwk_creation_external From existing memory

The memory-backed factories differ only in **ownership**:

- **`kwk::view`** — borrows the source. No allocation, no free, size ≈ pointers + dynamic extents.
- **`kwk::table`** — owns a fresh region. Copies the source; no longer aliases it.

Any of these sources is accepted:

```cpp
float           carr[4] = {1.f, 2.f, 3.f, 4.f};
std::array<float, 4> sarr = {1.f, 2.f, 3.f, 4.f};
std::vector<float>   vec  = {1.f, 2.f, 3.f, 4.f};
float const *        cptr = carr;

auto  v1 = kwk::view(kwk::source = carr, kwk::shape{4_c});  // C array
auto  v2 = kwk::view(kwk::source = sarr, kwk::shape{4_c});  // std::array
auto  v3 = kwk::view(kwk::source = vec , kwk::shape{4_c});  // contiguous range
auto  v4 = kwk::view(kwk::source = cptr, kwk::shape{4_c});  // raw pointer
```

A **const source** makes the container read-only at compile time:

```cpp
float const cref[4] = {1.f, 2.f, 3.f, 4.f};
auto  c = kwk::view(kwk::source = cref, kwk::shape{4_c});
// c[0] = 9.f;   // does not compile: const source is read-only
```

Force a different element kind with `kwk::as<T>()`:

```cpp
std::vector<double> dv = {1.0, 2.0, 3.0};
auto  i = kwk::table(kwk::source = dv, kwk::shape{3_c}, kwk::as<std::int16_t>());
```

**Struct-of-arrays (product kinds).** Pass `kwk::as<K>()` for `K = kumi::tuple<..>` with one pointer
per field:

```cpp
using K = kumi::tuple<float, double>;

std::array<float, 4>  xs = {1.f, 2.f, 3.f, 4.f};
std::array<double, 4> ys = {10., 20., 30., 40.};

auto  v = kwk::table(kwk::source = kumi::tuple{xs.data(), ys.data()}
                   , kwk::shape{4_c}
                   , kwk::as<K>());
```

Each field is a SoA *fibre* accessible via `kwk::get<I>`:

```cpp
auto  fx = kwk::get<0>(v);   // view over the float  fibre
auto  fy = kwk::get<1>(v);   // view over the double fibre
```

The NumPy equivalents are `copy`/`asarray` (the owning `kwk::table(kwk::source = ..)` forms) and
`kwk::copy` for copying between existing containers (@ref kwk_copies).

@section kwk_creation_generators From a function

The **`kwk::generator`** factory defines a space by a function — no allocation, every cell
evaluated on demand. Under the default affine traversal the callable receives the position's
**flat element index** (the dot product of the grid coordinates with the strides) — not the
coordinate pair:

```cpp
using namespace kwk::literals;

// Over shape{3_c, 4_c} the strides are {4, 1} : the callable receives i * 4 + j.
// Coordinates are recovered by folding the flat index against the shape.
constexpr auto rowsum = [](auto n) { return (n / 4) + (n % 4); };

auto  g = kwk::generator(rowsum, kwk::shape{3_c, 4_c});

g[0, 0] == 0;  // coordinates (0,0) : flat 0
g[2, 3] == 5;  // coordinates (2,3) : flat 11 = 2 * 4 + 3
```

Without an explicit shape the extent stays the `kwk::_` wildcard until one is provided.
Generators compose with boundaries (`kwk::wrap`, ...) and the real-coordinate quantizer
(`kwk::continuous`) like memory-backed containers. The `kwk::callable` option is the same
setting spelled on `kwk::table` (`kwk::table(kwk::callable = f, ...)`); the factory is the
canonical spelling.

This is KIWAKU's counterpart to NumPy's `np.fromfunction`. There is no `arange`/`linspace` helper;
generate the sequence and wrap it, or write a constant-plus-flat-index callable.

**/
