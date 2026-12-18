#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_slicing Slicing mechanism

Slicing selects ranges of indices along the dimensions of a container, as `a[start:stop:step]` does
in NumPy. The result is a view of the selected elements in the memory of the parent: no element is
copied, and the slice is valid as long as the parent is. The
[scalar and tile subscripts](@ref kwk_indexing) select single elements and the tiles of a nested
shape.

@section kwk_slicing_index Slicing indexes along a dimension

`kwk::slicer` describes the indices to select along a dimension:

```cpp
#include <kiwaku/kiwaku.hpp>
using namespace kwk::literals;

float  buf[7] = {1, 2, 3, 4, 5, 6, 7};
auto   v      = kwk::view(kwk::source = buf, kwk::shape{7_c});

v[kwk::slicer{2, 6, 2}];   // indices 2, 4      (start included, stop excluded, step 2)
v[kwk::slicer{0, 7, 1}];   // all 7 indices
```

The fields have the same meaning as in NumPy, and the three of them are always given:

| `kwk::slicer{start, stop, step}` | `a[start:stop:step]` |
|----------------------------------|----------------------|
| start                            | start index, included |
| stop                             | end index, excluded   |
| step                             | stride / increment    |

The wildcard `kwk::_` stands for a field that NumPy code leaves out:

```cpp
using kwk::_;
v[kwk::slicer{_, 6, 2}];   // a[:6:2]   -> indices 0, 2, 4
v[kwk::slicer{2, _, 1}];   // a[2:]     -> indices 2..6
v[kwk::slicer{2, 6, _}];   // a[2:6]    -> indices 2, 3, 4, 5
v[_];                      // a[:]      -> the whole dimension
```

The bounds are resolved against the extent of the dimension:

- A bound outside the dimension is clamped to it: `v[kwk::slicer{4, 20, 1}]` has the indices 4
  to 6, and `v[kwk::slicer{-2, 3, 1}]` the indices 0 to 2.
- A negative bound is a position before the first index, where NumPy counts it from the end.
- If no index is in the range, the slice is empty.
- If the step is negative, the indices go down from `start` to `stop`, which is excluded. With
  wildcards, they go from the last index to the first.
- The step is not zero. A constant zero step does not compile, and the behavior is undefined for a
  zero step known at run time.

`kwk::end` is the extent of the dimension, so `kwk::end - i` is the position that NumPy writes `-i`,
and `kwk::end / 2` is the middle:

```cpp
v[kwk::slicer{kwk::end - 3, _, 1}];       // a[-3:]          -> indices 4, 5, 6
v[kwk::slicer{_, kwk::end / 2, 1}];       // a[:len(a) // 2] -> indices 0, 1, 2
```

The strides of a view are positive, so a slicer with a negative step does not slice a view: a
constant negative step does not compile, and the behavior is undefined for a negative step known at
run time. Such a slicer applies to `v->indexes(d)`, the range of the indices of the dimension `d`:

```cpp
for(auto i : v->indexes(0)[kwk::slicer{_, _, -1}]) std::cout << v[i] << ' ';   // 7 6 5 4 3 2 1
```

A slicer whose bounds do not depend on the extent of a dimension is also a range over its indices:

```cpp
for(auto i : kwk::slicer{0, 6, 2}) std::cout << v[i] << ' ';                   // 1 3 5
```

A slicer subscripted by a slicer keeps, among its indices, those the second slicer selects: for two
slicers `p` and `q`, `v[p[q]]` has the elements of `v[p][q]`. `kwk::last(i)` selects the last `i`
indices:

```cpp
v[kwk::slicer{1, _, 2}[kwk::last(2)]];    // a[1::2][-2:]    -> indices 3, 5
```

`kwk::to_slicer` converts subscripts to slicers:

```cpp
auto all = kwk::to_slicer(_);             // the whole dimension
auto two = kwk::to_slicer(2);             // the index 2 alone
auto top = kwk::to_slicer(kwk::end - 1);  // the last index alone
```

@section kwk_slicing_views Slicing entire views

Multi-dimensional containers are sliced with a slicer or an index for each dimension, or with `_`
for the dimensions to keep whole. The dimension of an index remains in the slice with the extent 1,
while NumPy removes it. Indices count from the base index of the container, which is 0 unless
`kwk::base_index` sets another one, while the bounds of a slicer always count from 0:

```cpp
float   grid[12] = {0,1,2,3,4,5,6,7,8,9,10,11};
auto    a        = kwk::view(kwk::source = grid, kwk::shape{3_c, 4_c});

using kwk::_;
a[_ , kwk::slicer{0, 2, 1}];   // columns 0..1 of every row   (a 3x2 view)
a[_ , kwk::slicer{0, 4, 2}];   // columns 0 and 2             (a 3x2 view)
a[1 , _];                      // only row 1                  (a 1x4 view)
a[_ , 1];                      // only column 1               (a 3x1 view)
a[kwk::slicer{1, 3, 1}, kwk::slicer{1, 3, 1}];   // rows 1..2 and columns 1..2 (a 2x2 view)
```

A subscript made of indices alone selects no range. With one index per dimension, it is an element.
With fewer indices, it is the view of what those indices select, without their dimensions:

```cpp
a[1, 2];                       // the element of row 1 and column 2 (a float&)
a[1];                          // row 1                       (a view of 4 elements)
```

Values written through the slice are visible in the parent:

```cpp
auto cols = a[_ , kwk::slicer{0, 2, 1}];
cols[0, 0] = 99;               // == a[0, 0]  (same cell via alias)
```

When the elements are records (SoA), the slice selects the same indices in each field:

```cpp
using K = kumi::tuple<float, double>;

float       fs[4] = {1.f, 2.f, 3.f, 4.f};
double      ds[4] = {10., 20., 30., 40.};

auto s      = kwk::table(kwk::source = kumi::tuple{fs, ds}, kwk::shape{4_c}, kwk::as<K>());
auto sl     = s[kwk::slicer{2, 4, 1}];     // records 2..3
kwk::get<0>(sl)[0];                        // == 3.f (slice of the float  fiber)
kwk::get<1>(sl)[0];                        // == 30. (slice of the double fiber)
```

Slices of an owning `table` are also views, over the memory of the table.

@section kwk_slicing_custom Custom slicer definition

User-defined types can be used as slicers. They model `kwk::concepts::slicer` if their namespace has
a function `to_slicer(t)` that returns a `kwk::slicer`:

```cpp
namespace my
{
  struct every_third { std::size_t from; };

  auto to_slicer(every_third e) { return kwk::slicer{e.from, kwk::end, 3}; }
}

v[my::every_third{1}];   // indices 1, 4
```

**/
