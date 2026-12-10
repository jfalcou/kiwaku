#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_for_fortran KIWAKU for Fortran users

If you come from Fortran, KIWAKU shares your two most important habits — arrays are
**contiguous, column-major memory**, and the natural mental model is `a(i, j)` positional
indexing — while changing indexing from **1-based to 0-based** unless you ask for 1-based.
See @ref kwk_for_numpy for the NumPy perspective.

@section kwk_for_fortran_vocabulary Vocabulary

| Fortran          | KIWAKU | Meaning |
|------------------|--------|---------|
| array `real, dimension(..)` | `kwk::table` / `kwk::view` / `kwk::collection` | n-dimensional
array; `table` owns, `view` borrows | | `size(A)` / `shape(A)` | `->size()` / `->shape()` / `.ndim`
| element count / extents / dimensionality | | element type (kind) | `kwk::as<T>()` / `->kind()` |
element type | | `A(i,j)` / `A(i)` | `A[i, j]` / `A[i]` | scalar positional read/write | | `A(i:j)`
/ `A(i:j:k)` | `kwk::slicer{..}` | slicing a range (0-based, stop exclusive) | | `A(:,1:2)` | `A[_ ,
kwk::slicer{0,2,1}]` | slicing a whole axis with the `_` wildcard | | `A(i:j)` whole, `end` |
`kwk::end` | last-index sentinel in a slicer | | derived type / structure |
`kwk::as<kumi::tuple<...>>` product kind | SoA table, fields via `kwk::get<I>` | | `reshape(A, ...)`
| second `view` over the same buffer | re-view same memory under new extents | | `real(kind=8)` |
`kwk::real64` / `kwk::as<double>()` | element type constant |

@section kwk_for_fortran_equivalences Rough equivalences

**Indexing and base index.** Fortran is 1-based; KIWAKU is 0-based by default
(`kwk::c_index`), but 1-based with `kwk::fortran_index` for direct porting:

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float data[4] = {10, 20, 30, 40};

auto v = kwk::view(kwk::source = data, kwk::shape{4_c});          // 0-based: v[0]==10
auto w = kwk::view(kwk::source = data, kwk::shape{4_c}, kwk::fortran_index);  // 1-based: w[1]==10
```

Comma indexing mirrors Fortran's `A(i,j)`:

```cpp
auto m = kwk::view(kwk::source = data9, kwk::shape{3_c, 3_c});    // 3x3
float x = m[1, 2];        // element, row 1 column 2 (0-based by default)
```

**Column-major layout.** Fortran stores column-major; request the same order:

```cpp
auto c = kwk::view(kwk::source = buf, kwk::shape{2_c, 3_c}, kwk::order::column_major);
```

**Slicing.** `A(i:j)` / `A(i:j:k)` become `kwk::slicer` (start inclusive, stop exclusive):

```cpp
using kwk::_;
auto rows = m[_ , kwk::slicer{0, 2, 1}];       // all rows, columns 0..1
auto tail = v[kwk::slicer{2, kwk::end, 1}];    // from index 2 to the end
auto step = v[kwk::slicer{0, 4, 2}];           // every other element
```

A slice returns a **borrowed view that aliases the parent** — writing through it edits the parent.

**Derived types (records).** A Fortran derived type maps to a product kind; fields are
read/written as per-field fibres via `kwk::get<I>`:

```cpp
using K = kumi::tuple<float, double>;
std::vector<kumi::tuple<float, double>> pts;          // array of records
auto soa = kwk::table(kwk::source = pts, kwk::as<K>()); // transposed to parallel fields
kwk::get<0>(soa)[2] = 1.5f;                            // write field 0 of record 2
```

**reshape.** No mutating `reshape`; read the same buffer under different extents with a
second `view` (both borrow and alias the same bytes).

**Whole-array ops.** `kwk::fill(A, v)`, `kwk::copy(B, A)`, and generator tables replace
Fortran equivalents.

@section kwk_for_fortran_pitfalls Pitfalls

- **Mind the base index.** You are 0-based by default; opt into 1-based with
  `kwk::fortran_index`. A slice's stop is *exclusive* — porting a Fortran slice
  verbatim tends to be off by one.
- **`view` borrows; `table` owns.** Borrow with `view`, own with `table`, remember
  sub-views alias.
- **Slices and tiles alias.** `A[_ , sl]` is a view into `A`; modifying it modifies `A`.
- **Partial indexing returns a collection, not a scalar.** `A[1]` on a matrix is a
  row/tile sub-collection; scalar-read only with the full coordinate list.
- **No `where` / masked / elemental transform.** No element-wise operator algebra
  or `where`-style assignment; element-wise work is an explicit loop.

**/
