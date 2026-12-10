#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_for_matlab KIWAKU for MATLAB users

If you come from MATLAB, every operation you expect is either a small spelling change
(`()` → `[]`) or an explicit ownership choice (borrow vs own). This page maps the MATLAB
mental model onto the exact KIWAKU spelling. See @ref kwk_for_numpy for the NumPy perspective.

@section kwk_for_matlab_vocabulary Vocabulary

| MATLAB       | KIWAKU | Meaning |
|--------------|--------|---------|
| matrix / array | `kwk::table` / `kwk::view` | n-dimensional array; `table` owns, `view` borrows |
| `size(A)`    | `->shape()` / `->size()` / `.ndim` | extents / count / dimensionality |
| `class(A)` / numeric type | `kwk::as<T>()` / `->kind()` | element type |
| `A(i,j)`     | `A[i, j]` | scalar positional read/write |
| `A(:,1:2)`   | `A[_, kwk::slicer{0,2,1}]` | slicing a range along an axis |
| `A(1)` vs `A(i,j)` | `A[i]` vs `A[i, j]` | 1-D scalar read equally by position |
| struct array | `kwk::as<kumi::tuple<...>>` product kind | SoA table, fields via `kwk::get<I>` |
| `reshape(A, m, n)` | second `view` over the same buffer | re-view same memory under new extents |
| `end`        | `kwk::end` | last index sentinel in a slicer |

@section kwk_for_matlab_equivalences Rough equivalences

**Indexing and base index.** MATLAB is 1-based; KIWAKU is 0-based (`kwk::c_index`), but
1-based with `kwk::fortran_index`:

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float data[4] = {10, 20, 30, 40};

auto v = kwk::view(kwk::source = data, kwk::shape{4_c});          // 0-based: v[0]==10
auto w = kwk::view(kwk::source = data, kwk::shape{4_c}, kwk::fortran_index);  // 1-based: w[1]==10
```

Comma indexing mirrors MATLAB's `A(i,j)`:

```cpp
auto m = kwk::view(kwk::source = data9, kwk::shape{3_c, 3_c});    // 3x3
float x = m[1, 2];        // element, row 1 column 2 (0-based by default)
```

**Slicing.** `A(i:j)` / `A(i:j:k)` become `kwk::slicer` (start inclusive, stop exclusive, step):

```cpp
using kwk::_;
auto rows = m[_ , kwk::slicer{0, 2, 1}];       // all rows, columns 0..1
auto tail = v[kwk::slicer{2, kwk::end, 1}];    // from index 2 to the end
auto step = v[kwk::slicer{0, 4, 2}];           // every other element
```

MATLAB `end` is `kwk::end`; `A(:, 1:end-1)` maps to `A[_ , kwk::slicer{0, kwk::end - 1, 1}]`.
Slices are borrowed views that alias the parent.

**Column-major layout.** Request the same storage order with `kwk::order::column_major`:

```cpp
auto c = kwk::view(kwk::source = buf, kwk::shape{2_c, 3_c}, kwk::order::column_major);
```

**Struct arrays (records).** A MATLAB struct array maps to a product kind; an array-of-structs
source is transposed to SoA on ownership:

```cpp
using K = kumi::tuple<float, double>;
std::vector<kumi::tuple<float, double>> pts;          // array of records
auto soa = kwk::table(kwk::source = pts, kwk::as<K>()); // transposed to parallel fields
kwk::get<0>(soa)[2] = 1.5f;                            // write field 0 of record 2
```

**reshape.** KIWAKU has no mutating `reshape`; read the same buffer under different extents
by building a second `view` (both borrow and alias the same bytes).

**Whole-array ops.** `kwk::fill(A, v)`, `kwk::copy(B, A)`, and generator spaces
(`kwk::generator(f, kwk::shape{...})`) replace MATLAB equivalents.

@section kwk_for_matlab_pitfalls Pitfalls

- **Mind the base index.** Digits are 0-based by default; a slice's stop is *exclusive*.
  Porting a MATLAB slice verbatim tends to be off by one.
- **`view` borrows; `table` owns.** Borrow with `view`, own with `table`, remember sub-views alias.
- **Slices and tiles alias.** `A[_ , sl]` is a view into `A`; modifying it modifies `A`.
- **Partial indexing returns a collection, not a scalar.** `A[1]` on a matrix is a row/tile
  sub-collection; scalar-read only with the full coordinate list.
- **No element-wise operator algebra.** No `A .* B` / `A + B` expression layer; element-wise
  work is an explicit loop.

**/
