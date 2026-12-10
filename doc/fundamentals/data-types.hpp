#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_data_types Data types

Every collection element has a **kind** — its C++ type. Where NumPy has a `dtype` vocabulary
(`np.float64`, `np.int32`, …), KIWAKU's kind is the concrete element type, stated with
`kwk::as<T>()` at construction and queryable through `->kind()`. Any C++ type is valid,
including compound and user-defined types; a *product kind* (`kwk::as<kumi::tuple<...>>`)
gives the structured-array analogue.

@section kwk_data_types_supported Supported element types

Common scalars have ready-made constants that read like NumPy dtype names:

| NumPy dtype | KIWAKU kind constant | `kwk::as<T>()` spelling |
|-------------|----------------------|--------------------------|
| `np.float32` | `kwk::real32` | `kwk::as<float>()` |
| `np.float64` | `kwk::real64` | `kwk::as<double>()` |
| `np.int8/16/32/64` | `kwk::int8` … `kwk::int64` | `kwk::as<std::int8_t>()` … |
| `np.uint8/16/32/64` | `kwk::uint8` … `kwk::uint64` | `kwk::as<std::uint8_t>()` … |

Kind is set as an option on `view`/`table`; if omitted it is deduced from the source (or defaults
to `kwk::real64`):

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float          buf[4]   = {0, 1, 2, 3};
auto           v        = kwk::view(kwk::source = buf, kwk::shape{4_c});   // kind deduced: float
auto           ti       = kwk::table(kwk::source = buf, kwk::shape{4_c}, kwk::as<std::int16_t>());
```

**Introspection.** `->kind()` returns the kind option; `->kind()->element_type` (or the collection's
`value_type`) names the C++ type; `->kind()->itemsize` gives the byte size:

```cpp
auto k  = v->kind();                   // the kind option (kwk::as<float>())
using T = typename decltype(v)::value_type;   // float
auto sz = v->kind()->itemsize;                // sizeof(float)
```

Because kind is a *type* rather than a tag enum, **any C++ type works** — not just arithmetic.
SIMD register types, structs, and user-defined records are all valid element kinds.
Interoperating with such types is covered on @ref kwk_interoperability.

**Structured arrays (product kinds).** A NumPy structured array maps to a **product kind**:
`kwk::as<kumi::tuple<T0, T1, ...>>()`. Stored *struct-of-arrays*: each field occupies its own
contiguous fibre; per-field views come from `kwk::get<I>`:

```cpp
using K = kumi::tuple<float, double>;

std::array<float, 4>  xs = {1.f, 2.f, 3.f, 4.f};
std::array<double, 4> ys = {10., 20., 30., 40.};

auto rec = kwk::table(kwk::source = kumi::tuple{xs.data(), ys.data()}
                    , kwk::shape{4_c}
                    , kwk::as<K>());        // SoA: a float fibre + a double fibre

auto fx = kwk::get<0>(rec);                 // scalar (float) collection over field 0
auto fy = kwk::get<1>(rec);                 // scalar (double) collection over field 1
kwk::get<0>(rec)[1] = 111.f;                // write through field 0, visible in parent
```

An array-of-structures range (e.g. `std::vector<kumi::tuple<...>>`) is transposed to SoA on the
owning `table` automatically. See @ref kwk_creation for SoA construction details.

@section kwk_data_types_conversions Conversions

**No `astype`.** A collection's kind is fixed at construction because the storage layout (cell
size, per-field fibres for product kinds) depends on it.

To change the element kind, build a destination collection and copy element-wise with explicit
conversion:

```cpp
double         in[4] = {1.0, 2.0, 3.0, 4.0};
auto           a     = kwk::view(kwk::source = in, kwk::shape{4_c});   // kind double

auto           b     = kwk::table(kwk::shape{4_c}, kwk::real32);       // owning destination
// element-wise narrowing conversion (double -> float):
for (std::size_t i = 0; i < 4; ++i) b[i] = static_cast<float>(a[i]);
```

The `static_cast` makes precision changes explicit — no silent dtype conversion. For a record
conversion (uniform kind ↔ product kind), construct the target `table` with
`kwk::as<kumi::tuple<...>>()` and fill each field from the source.

**/
