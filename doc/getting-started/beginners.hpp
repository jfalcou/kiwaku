#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_beginners Absolute basics for beginners

@section kwk_beginners_container What a container holds

A KIWAKU **collection** (`kwk::table` or `kwk::view`) describes:

- **Element kind** — the type of each cell (`float`, `unsigned`, tuple of fields)
- **Shape** — how many cells and in how many dimensions (possibly nested)
- **Stride / layout** — where cells live in memory
- **Accessor** — how logical positions map to cells (coordinates, tiling, boundaries, interpolation)

One uniform positional syntax handles all reading and writing:

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float  grid[12] = {0,1,2,3,4,5,6,7,8,9,10,11};
auto   a       = kwk::view(kwk::source = grid, kwk::shape{3_c, 4_c});   // 3x4 collection
```

Inspection:

```cpp
a->kind();       // kwk::as<float>()  - element kind
a.ndim;          // 2               - compile-time dimension count
a->shape();      // {3, 4}          - per-axis extents
a->size();       // 12              - total cell count
```

@section kwk_beginners_shape Shapes and extents

Shape is a collection of extents. Plain integers are dynamic; the ``_c`` suffix is compile-time:

```cpp
kwk::shape{3, 4};            // 3x4, both dynamic
kwk::shape{3_c, 4_c};        // 3x4, both compile-time
kwk::shape{3_c, 4};          // mixed: rows static, columns dynamic
```

Dimensionality is encoded in the type. Shapes may be **nested** for tile layouts:

```cpp
kwk::shape{3_c, kwk::shape{2_c, 2_c}}   // 3 tiles of 2x2
```

Nested shapes change partial-indexing behaviour (@ref kwk_indexing).

@section kwk_beginners_access Reading and writing elements

One index per dimension → scalar. Fewer indices → sub-collection:

```cpp
a[0, 0];             // read row 0, column 0
a[2, 3];             // read row 2, column 3  (== 11)
a[1, 2] = 42.f;      // write through the view into underlying memory
grid[6];             // now == 42.f (the view aliases the array)
```

Partial indexing returns a borrowed sub-view (not a scalar):

```cpp
auto first_row = a[0];          // borrowed 1x4 sub-view over row 0
first_row[0, 3] == grid[3];     // reads through into the parent
```

Slicing returns aliasing sub-views:

```cpp
using kwk::_;
auto cols01 = a[_ , kwk::slicer{0, 2, 1}];   // columns 0..1 of every row
auto step  = a[_ , kwk::slicer{0, 4, 2}];    // columns 0 and 2
```

Every sub-view shares the parent's memory — writes through it are visible in the parent.

@section kwk_beginners_ownership Owning and borrowing data

**Who owns the memory** is the key distinction:

- **`kwk::view`** borrows memory you own. No allocation, no free.

  ```cpp
  float  buf[8] = {0,1,2,3,4,5,6,7};
  auto   v     = kwk::view(kwk::source = buf, kwk::shape{8_c});
  ```

- **`kwk::table`** owns a fresh region. Data is copied into newly owned storage:

  ```cpp
  auto  t = kwk::table(kwk::source = buf, kwk::shape{8_c});   // owns its own copy
  ```

A `const` source makes a view read-only at compile time — writes through it are a compile error.

Slicing and partial indexing always return borrowed sub-views that alias their parent. This is
NumPy-view semantics made explicit in the type.

A collection can also hold **no memory**: a generator-backed `table` evaluates cells on demand
(@ref kwk_creation).

**/
