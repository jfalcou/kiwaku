//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#error This file is for documentation only - DO NOT INCLUDE

//! @page kwk_dev_layout Layout
//!
//! A layout pairs the [shape and the stride](@ref kwk_dev_extents) of a collection. The shape
//! defines the box of positions, and the stride maps that box linearly to slots in the region.
//! `kwk::layout<Shape, Stride>` names this type, as an alias of the class `kwk::__::layout_t`.
//!
//! In the terms of the [mathematical foundations](@ref kwk_dev_foundations), a layout corresponds
//! to a local trivialization \f$\pi^{-1}(U) \cong U \times F\f$ when its stride maps distinct
//! positions to distinct slots: the shape is the box \f$U\f$, the stride maps \f$U\f$ linearly
//! into the region, and the kind, which the layout does not store, is the fiber \f$F\f$.
//!
//! No member of a layout computes a slot. A collection passes `layout().shape()` and
//! `layout().stride()` to its [accessor](@ref kwk_dev_accessor), which computes the slot of a
//! position.
//!
//! `kiwaku/utility/layout.hpp` defines the class and the layout algebra. In the folder
//! `kiwaku/utility/layout`, `storage_order.hpp` defines the storage order, and `axes.hpp` and
//! `axis.hpp` define the axes. In the folder `kiwaku/utility/modifiers`, `slicer.hpp` defines the
//! slicer and `tiler.hpp` defines the tiler. `kiwaku/concepts/slicer.hpp` defines `kwk::to_slicer`,
//! and `kiwaku/utility/numeric/extremum.hpp` defines `kwk::end`.
//!
//! @section kwk_dev_layout_class Class of a layout
//!
//! `kwk::__::layout_t<Shape, Stride>` constrains both template parameters: `Shape` models
//! `kwk::concepts::shape`, and `Stride` models `kwk::concepts::stride`. All three bases are
//! private: `Shape`, `Stride`, and `kwk::__::self_property`, which gives the class the identifier
//! `kwk::__::layout_id` and the label `"Layout"`.
//!
//! A layout stores what `Shape` and `Stride` store, and nothing else: extents and steps known at
//! run time. It stores neither a storage order nor an offset. The class is declared with
//! `KIWAKU_STRUCT_ABI`, which expands to `__declspec(empty_bases)` with MSVC.
//!
//! The constructor takes a shape and a stride, and no default constructor is declared. No check
//! in the class compares how many extents `Shape` declares with how many steps `Stride` declares:
//! the [builder](@ref kwk_dev_builder) checks it for a collection.
//!
//! | Member | Result |
//! |--------|--------|
//! | `shape_type`, `stride_type` | `Shape` and `Stride` |
//! | `size_type` | `kwk::config::size_type` |
//! | `shape()`, `stride()` | the shape and the stride |
//! | `layout()` | the layout itself |
//! | `flat_ndim`, `ndim` | the number of extents of the flattened shape |
//! | `size()` | the number of elements |
//! | `cosize()` | the number of slots the layout spans when no step is negative |
//! | `operator[]` | a slice, a tiling, or a split of the layout |
//! | `coalesce()`, unary `operator*` | the layout with a flattened shape and a flattened stride |
//! | `operator<<` | the shape, then ` : `, then the stride |
//!
//! `ndim` counts flattened extents for a layout, whereas it counts top-level extents for a shape
//! or for a stride. For the shape \f$((2, 3), 4)\f$, `ndim` is 3 for the layout and 2 for the
//! shape.
//!
//! Collections derive their properties from their components, so `c->layout()` calls the member
//! `layout()` and returns the layout that the collection `c` contains. The trait
//! `kwk::layout_t<T>` names the type this call returns.
//!
//! `kwk::make_layout` builds a layout through two overloads. `make_layout(shape, stride)` pairs
//! both arguments. `make_layout(shape, order)` calls `kwk::to_stride`, which computes the stride
//! that a storage order gives to the shape.
//!
//! The library builds layouts in four places:
//!
//! - `layout_part`, a function in `kiwaku/container/builder.hpp`, builds the layout of every
//!   collection from a shape and from a stride, which the bag gives or which `kwk::to_stride`
//!   computes.
//! - `kwk::__::make_window` builds the member `box` of a `kwk::window` with a stride of ones.
//! - subscripts and operators of a layout return layouts.
//! - solvers of a tiler return layouts.
//!
//! A collection reads `c->layout()` in three places:
//!
//! - `c->size()` and `c->cosize()` return `layout().size()` and `layout().cosize()`.
//! - the slicing subscript calls `layout()[slicers...]`.
//! - the builder calls `layout().cosize()` on a collection source, which gives how many slots a
//!   view over that source may read.
//!
//! @section kwk_dev_layout_measures Size, cosize, and compactness
//!
//! When \f$(e_k)\f$ are the flattened extents and \f$(s_k)\f$ the flattened steps, `size()` and
//! `cosize()` return
//!
//! \f[
//!   \mathrm{size} = \prod_k e_k, \qquad
//!   \mathrm{cosize} = \begin{cases} 0 & \text{if some } e_k = 0 \\
//!                     1 + \sum_k (e_k - 1)\,s_k & \text{otherwise.} \end{cases}
//! \f]
//!
//! When no step is negative, `cosize()` counts the slots from the first element to the last,
//! both included. For the shape \f$((2, 3), (4))\f$ and the stride \f$((12, 4), (1))\f$,
//! `size()` returns \f$2 \cdot 3 \cdot 4 = 24\f$ and `cosize()` returns
//! \f$1 + 1 \cdot 12 + 2 \cdot 4 + 3 \cdot 1 = 24\f$. `cosize()` computes this sum in
//! `kwk::config::position_type`, then converts it to `size_type`.
//!
//! For a layout that has at least one position, `kwk::is_compact(layout)` returns true when
//! positions map bijectively onto the slots 0 to \f$\mathrm{size} - 1\f$.
//! `kwk::__::compact_mapping` flattens the layout, then tests two conditions on every axis
//! \f$m\f$ with \f$e_m > 1\f$:
//!
//! - \f$s_m\f$ is the product of the extents \f$e_o > 1\f$ over the axes with \f$s_o < s_m\f$.
//! - no other axis with an extent above 1 uses the step \f$s_m\f$.
//!
//! | Shape | Stride | `is_compact` | Reason |
//! |-------|--------|--------------|--------|
//! | \f$(2, 3)\f$ | \f$(3, 1)\f$ | true | row-major |
//! | \f$(2, 3)\f$ | \f$(1, 2)\f$ | true | column-major |
//! | \f$(2, 3)\f$ | \f$(1, 1)\f$ | false | 1 is the step of two axes |
//! | \f$(2, 2, 3)\f$ | \f$(3, 2, 3)\f$ | false | 3 is the step of two axes, and the cosize is the size, 12 |
//! | \f$(2, 3)\f$ | \f$(-1, 3)\f$ | false | the smallest step is -1, and the cosize is the size, 6 |
//! | \f$(1, 3)\f$ | \f$(0, 1)\f$ | true | an axis of extent 1 is not tested |
//! | \f$(2, (2, 3))\f$ | \f$(6, (3, 1))\f$ | true | the test runs on the flattened layout |
//!
//! @section kwk_dev_layout_order Storage order
//!
//! A storage order fixes how axes are ordered in memory, and how fields of a record are grouped
//! in the region, which is the interleaving. Layouts do not store it: a collection keeps it as a
//! separate component, which `c->order()` returns. `kwk::storage_order_option<O, Interleaving>` is
//! an empty class, and both parameters are types.
//!
//! `O` is the axis mapping, an empty callable type called as `O {}(p, n)`. For a shape that
//! flattens to \f$n\f$ extents, this call returns which axis occupies rank \f$p\f$ in memory:
//! the axis at rank \f$n - 1\f$ gets the step 1, and the axis at rank 0 gets the largest step
//! when no extent is 0. `kwk::to_stride` reads the type `O` and computes the
//! [stride](@ref kwk_dev_extents) for a shape: along each axis, the step is the product of the
//! extents over the axes ranked after it.
//!
//! | Mapping | `O {}(p, n)` | Stride of the shape \f$(2, 3, 5)\f$ |
//! |---------|--------------|-------------------------------------|
//! | `kwk::__::row_major_mapping` | \f$p\f$ | \f$(15, 5, 1)\f$ |
//! | `kwk::__::column_major_mapping` | \f$n - 1 - p\f$ | \f$(1, 2, 6)\f$ |
//! | a lambda without capture | \f$(p + 1) \bmod n\f$ | \f$(1, 10, 2)\f$ |
//!
//! The third mapping places the axes 1, 2, and 0 at the ranks 0, 1, and 2. Axis 1 therefore gets
//! the step \f$5 \cdot 2 = 10\f$, axis 2 gets 2, and axis 0 gets 1.
//!
//! `Interleaving` is `kwk::soa`, `kwk::aos`, or `kwk::aosoa`. Each type defines three static
//! members: `label()`, the variable template `walk<Shape>`, and a call operator that takes a
//! shape. `walk<Shape>` counts the block levels of the shape over which fields of a record are
//! grouped, and the call operator returns the length of a block. The functions in
//! `kiwaku/utility/topology/trivialization.hpp` read both members to compute the
//! [block levels](@ref kwk_dev_base_space) of a region.
//!
//! | Member of the option | Value |
//! |----------------------|-------|
//! | `desc` | a static object of type `O` |
//! | `interleaving` | the type `Interleaving` |
//! | `order()` | the option itself, which gives a collection its member `order()` |
//! | `operator==` | true when the two options have the same `O` and the same `Interleaving` |
//! | `label()` | `"Row Major"`, `"Column Major"`, or `"Custom"`, by the type `O` |
//! | `operator<<` | `Storage Order : `, the label, and the label of the interleaving |
//!
//! `kwk::order` defines five presets:
//!
//! | Preset | Axis mapping | Interleaving | Stride of the shape \f$(2, 3)\f$ |
//! |--------|--------------|--------------|----------------------------------|
//! | `kwk::order::row_major` | row-major | `kwk::soa` | \f$(3, 1)\f$ |
//! | `kwk::order::soa` | row-major | `kwk::soa` | \f$(3, 1)\f$ |
//! | `kwk::order::aosoa` | row-major | `kwk::aosoa` | \f$(3, 1)\f$ |
//! | `kwk::order::column_major` | column-major | `kwk::aos` | \f$(1, 2)\f$ |
//! | `kwk::order::aos` | column-major | `kwk::aos` | \f$(1, 2)\f$ |
//!
//! `row_major` and `soa` are the same type and compare equal, as are `column_major` and `aos`.
//! A preset therefore fixes the axis mapping together with the interleaving: building a table of
//! records with `kwk::order::column_major` gives an array of structures. No preset pairs the
//! column-major mapping with `kwk::soa` or `kwk::aosoa`, nor the row-major mapping with
//! `kwk::aos`.
//!
//! `kwk::storage_order` takes a `storage_order_option`, or an empty callable, which becomes the
//! axis mapping in an option whose interleaving is `kwk::soa`. When a bag contains no storage
//! order, the builder uses `kwk::order::row_major`. Views over a collection keep the storage order
//! that their source uses, and a `static_assert` in the builder refuses any other.
//!
//! @section kwk_dev_layout_slicer Slicers
//!
//! Slicers select indices along an axis. `kwk::slicer<Start, Stop, Step>` stores a start, a stop,
//! which is excluded, and a step. Each bound is an integral value, the wildcard `kwk::_`, or a
//! `kwk::extremum`. The step is an integral value other than 0, or `kwk::_`, which stands for 1.
//!
//! A `kwk::extremum` is a bound that depends on the extent \f$n\f$ along the axis: it stores the
//! offset and the ratio of an [affine function](@ref kwk_dev_extents_ratio), a factor over a
//! divisor. `kwk::__::bound_at` resolves it to
//! \f$\lfloor (n \cdot \mathrm{factor} + \mathrm{offset}) / \mathrm{divisor} \rfloor\f$, rounded
//! toward \f$-\infty\f$, where the `operator()` of the extremum truncates toward zero. `kwk::end`
//! stores 1 as factor, 1 as divisor, and 0 as offset, so it resolves to the extent itself.
//! `kwk::end - 2` and `kwk::end / 2` are extrema too.
//!
//! A slicer stores these three values in a `kwk::__::compressed_tuple`, where constants such as
//! `2_c`, the wildcard, and `kwk::end` take no storage. `sizeof` gives `3 * sizeof(int)` for
//! `kwk::slicer {0, 17, 1}`, `2 * sizeof(int)` for `kwk::slicer {1, 5, kwk::_}`, and 1 for
//! `kwk::slicer {0_c, 17_c, 1_c}`.
//!
//! `kwk::to_slicer` converts what a subscript receives to a slicer, and the concept
//! `kwk::concepts::slicer` is true for the types it accepts:
//!
//! | Argument | Slicer |
//! |----------|--------|
//! | a `kwk::slicer`, a `kwk::__::sub_slicer`, or a `kwk::__::index_slicer` | the argument |
//! | a type with a function `to_slicer(t)` found by argument-dependent lookup | the result of that function |
//! | `kwk::_` | `slicer {_, _, 1}`, the whole axis |
//! | an integral value `i` | `slicer {i, i + 1, 1}`, the index `i` |
//! | an extremum `e` | `slicer {e, e + 1, 1}`, the index `e` |
//!
//! Seven functions build the usual slicers:
//!
//! | Function | Slicer |
//! |----------|--------|
//! | `kwk::at(i)` | `to_slicer(i)` |
//! | `kwk::every(s)` | `slicer {_, _, s}` |
//! | `kwk::first(i)` | `slicer {0_c, i, 1_c}` |
//! | `kwk::last(i)` | `slicer {end - i, end, 1_c}` |
//! | `kwk::drop_first(i)` | `slicer {i, end, 1_c}` |
//! | `kwk::drop_last(i)` | `slicer {0_c, end - i, 1_c}` |
//! | `kwk::between(b, e)` | `slicer {b, e, 1_c}` |
//!
//! On an axis of extent \f$n\f$, `kwk::__::run_over` resolves a slicer that steps by \f$s\f$ to
//! a run: a first index, a count, and a step. It computes in `std::int64_t`, and clamps both
//! bounds to an interval \f$[\mathit{low}, \mathit{high}]\f$ that depends on whether \f$s\f$ is
//! positive or negative:
//!
//! | | \f$s > 0\f$ | \f$s < 0\f$ |
//! |-|-------------|-------------|
//! | \f$\mathit{low}\f$ | 0 | \f$-1\f$ |
//! | \f$\mathit{high}\f$ | \f$n\f$ | \f$n - 1\f$ |
//! | start written `kwk::_` | \f$\mathit{low}\f$ | \f$\mathit{high}\f$ |
//! | stop written `kwk::_` | \f$\mathit{high}\f$ | \f$\mathit{low}\f$ |
//!
//! With the clamped start \f$b\f$ and the clamped stop \f$e\f$, the count is
//!
//! \f[
//!   \mathrm{count} = \begin{cases}
//!     \lfloor (e - b - 1) / s \rfloor + 1 & \text{if } s > 0 \text{ and } b < e \\
//!     \lfloor (e - b + 1) / s \rfloor + 1 & \text{if } s < 0 \text{ and } b > e \\
//!     0 & \text{otherwise.}
//!   \end{cases}
//! \f]
//!
//! The run selects the indices \f$\mathrm{first} + k \cdot \mathrm{step}\f$ for
//! \f$0 \le k < \mathrm{count}\f$. It starts at \f$b\f$, or at 0 when the count is 0. It steps
//! by \f$s\f$, or by 1 when the count is 0 or 1.
//!
//! | Slicer | Extent | First | Count | Indices |
//! |--------|--------|-------|-------|---------|
//! | `slicer {1, 5, _}` | 6 | 1 | 4 | 1, 2, 3, 4 |
//! | `slicer {0, 17, 1}` | 7 | 0 | 7 | 0 to 6 |
//! | `to_slicer(44)` | 5 | 0 | 0 | none |
//! | `last(2)` | 7 | 5 | 2 | 5, 6 |
//! | `every(3)` | 7 | 0 | 3 | 0, 3, 6 |
//! | `slicer {6, 2, -1}` | 7 | 6 | 4 | 6, 5, 4, 3 |
//! | `slicer {2, 7, -1}` | 7 | 0 | 0 | none |
//! | `every(-3)` | 7 | 6 | 3 | 6, 3, 0 |
//!
//! A bound past the last index is clamped, as the stop 17 is. A negative bound is a position
//! before the first index and is clamped too: it does not count from the end, which
//! `kwk::end - i` does. With a negative step, the indices decrease from the start to the stop:
//! `kwk::every(-3)` starts from the last index.
//!
//! `a[b]`, with a slicer `a` and any argument `b` that `kwk::to_slicer` accepts, is a
//! `kwk::__::sub_slicer`, which stores both slicers. On an axis, it selects what `b` selects among
//! the indices that `a` selects. When `a` resolves to the run \f$(f_a, c_a, s_a)\f$ on the extent
//! \f$n\f$, and `b` resolves to \f$(f_b, c_b, s_b)\f$ on the extent \f$c_a\f$, `a[b]` resolves to
//!
//! \f[
//!   \mathrm{first} = f_a + f_b\,s_a, \qquad \mathrm{count} = c_b, \qquad
//!   \mathrm{step} = s_a\,s_b.
//! \f]
//!
//! On an extent of 8, `kwk::slicer {7, 0, -1}` resolves to \f$(7, 7, -1)\f$, and `kwk::every(2)`
//! resolves to \f$(0, 4, 2)\f$ on an extent of 7. `kwk::slicer {7, 0, -1}[kwk::every(2)]`
//! therefore resolves to \f$(7, 4, -2)\f$, which selects the indices 7, 5, 3, and 1.
//!
//! A `kwk::__::index_slicer` stores a single index and selects it. Collections build such a
//! slicer for each index written beside a slicer, from the coordinate that their accessor resolves
//! this index to. A `KIWAKU_ASSUME` in the collection checks that this coordinate is at least 0
//! and below the extent.
//!
//! Three preconditions apply to a slicer:
//!
//! - bounds and step are integral values, which a `static_assert` in the class checks.
//! - the step is not 0, which a `static_assert` checks for a constant step and a `KIWAKU_ASSUME`
//!   otherwise.
//! - a nested axis is selected whole, which a `static_assert` in `kwk::slice_extent` checks: the
//!   slicer is `kwk::_`, or it starts at `0_c` or `kwk::_`, stops at `kwk::end` or `kwk::_`, and
//!   steps by `1_c`.
//!
//! A slicer is also a range of indices: `begin()` and `end()` resolve it without an extent. A
//! `static_assert` refuses to iterate a slicer that stores an extremum. A wildcard start is read
//! as 0 and requires a positive step, and a wildcard stop is read as -1 and requires a negative
//! step.
//!
//! @section kwk_dev_layout_slice Slice of a layout
//!
//! `layout[slicers...]` takes as many arguments as the shape counts top-level extents, and at
//! least one that is not an index. It converts each argument with `kwk::to_slicer`, and returns a
//! `kumi::tuple` of two elements: the first position that the slice selects, then the layout that
//! describes the slice. Three functions compute this result from the `kumi::tuple` of these
//! slicers, and each applies another function axis by axis:
//!
//! | Function | Result on axis \f$i\f$ | Function of one axis |
//! |----------|------------------------|----------------------|
//! | `kwk::reshape(shape, slicers)` | the extent \f$e'_i = \mathrm{count}_i\f$ | `kwk::slice_extent` |
//! | `kwk::restride(stride, slicers)` | the step \f$s'_i = s_i \cdot \mathrm{step}_i\f$ | `kwk::slice_stride` |
//! | `kwk::origin(shape, slicers)` | the coordinate \f$o_i = \mathrm{first}_i\f$ | `kwk::__::axis_origin` |
//!
//! `kwk::slice_stride` multiplies by the step that the slicer stores. The subscript therefore
//! calls `kwk::__::stepped` beforehand, which replaces a step known at run time by the step that
//! the run uses: when such a slicer selects fewer than two indices along an axis, the slice keeps
//! the step \f$s_i\f$ along that axis. A constant step is multiplied as written, so
//! `kwk::slicer {0_c, 1_c, 2_c}` gives the step \f$2\,s_i\f$ to an axis of extent 1. When both the
//! slicer and the extent are constants, the sliced extent and the first coordinate are constants
//! in the type too.
//!
//! A slice and the layout it comes from describe the same memory. The slice stores no offset: it
//! starts at the slot \f$\sum_i o_i\,s_i\f$, where \f$s_i\f$ are the steps before slicing, and the
//! [collection](@ref kwk_dev_collection) computes this slot when it turns the slice into a view.
//! Position \f$(j_i)\f$ in the slice and position \f$(o_i + \mathrm{step}_i\,j_i)\f$ in the
//! sliced layout designate the same element:
//!
//! \f[
//!   \sum_i j_i\,s'_i + \sum_i o_i\,s_i = \sum_i (o_i + \mathrm{step}_i\,j_i)\,s_i.
//! \f]
//!
//! ```{.unparsed}
//!  table : shape (4, 6), stride (6, 1)      table[drop_first(1), slicer {1, 6, 2}]
//!
//!          0    1    2    3    4    5
//!    0     0    1    2    3    4    5       shape            (3, 3)
//!    1     6  [ 7]   8  [ 9]  10  [11]      stride           (6 * 1, 1 * 2) = (6, 2)
//!    2    12  [13]  14  [15]  16  [17]      first position   (1, 1)
//!    3    18  [19]  20  [21]  22  [23]      first slot       1 * 6 + 1 * 1 = 7
//!
//!  a number is the slot of an element, and [ ] marks an element of the slice
//! ```
//!
//! For this slice, `size()` returns 9 and `cosize()` returns \f$1 + 2 \cdot 6 + 2 \cdot 2 =
//! 17\f$, which counts the slots from 7 to 23. This slice is not compact.
//!
//! A negative step makes the matching step negative in the stride, and moves the first position
//! to the other end of the axis. `table[kwk::_, kwk::every(-2)]` selects the columns 5, 3, and 1 in
//! every row. It returns the first position \f$(0, 5)\f$, which is the slot 5, with a layout whose
//! shape is \f$(4, 3)\f$ and whose stride is \f$(6, -2)\f$. `cosize()` returns
//! \f$1 + 3 \cdot 6 + 2 \cdot (-2) = 15\f$ for that layout, whose elements are stored between
//! the slots 1 and 23 of the table.
//!
//! Nested axes are kept whole: a slice changes neither their extents nor their steps, and it
//! returns zeros as their first coordinates.
//!
//! `kwk::make_layout` builds the table drawn in the schematic, and two subscripts build both
//! slices. `print` writes extents, steps, or coordinates as integers. The inner product of the
//! first position with `table.stride()` gives the first slot.
//!
//! @include doc/developer/layout.cpp
//!
//! @section kwk_dev_layout_split Split of a layout by indices
//!
//! `layout[indices...]`, with integral indices alone, reads how many arguments it receives,
//! \f$N\f$, and never their values. It compares \f$N\f$ with `ndim`, which counts flattened
//! extents:
//!
//! - when \f$N\f$ equals `ndim`, it returns the layout.
//! - when \f$N\f$ is below `ndim`, it returns a `kumi::tuple` of two layouts. It splits the shape
//!   and the stride after \f$N\f$ top-level extents, or after a single top-level extent when the
//!   shape starts with a nested extent.
//! - when \f$N\f$ is above `ndim`, it returns `void`.
//!
//! For a layout `l` whose shape is \f$(3, 4)\f$ and whose stride is \f$(4, 1)\f$, `l[1]` returns
//! a layout with the shape \f$(3)\f$ and the stride \f$(4)\f$, then a layout with the shape
//! \f$(4)\f$ and the stride \f$(1)\f$, and `l[1, 2]` returns `l`. For a layout `m` whose shape is
//! \f$(2, (3, 4))\f$, `ndim` is 3 and `m[0, 0]` splits after 2 top-level extents: it returns a
//! layout with the whole shape and the whole stride, then a layout without extent.
//!
//! Collections do not call this overload. When a collection receives a partial index, such as
//! `m[1]` on a table of rank 2, it computes a shape and a stride with `kwk::__::inner_shape` and
//! `kwk::__::inner_stride`, which `kiwaku/utility/layout.hpp` defines.
//!
//! @section kwk_dev_layout_algebra Layout algebra
//!
//! Layout operators are hidden friends of the class. Each takes two layouts of any types and
//! returns a layout. A block is any top-level element in a shape or in a stride: an extent, a
//! step, or a nested shape or stride. \f$\lvert B \rvert\f$ is the product of the flattened
//! extents of `B`.
//!
//! | Expression | Shape | Stride |
//! |------------|-------|--------|
//! | `A + B`, `merge(A, B)`, `A && B` | the two shapes, as two blocks | the two strides, as two blocks, unchanged |
//! | `A - B` | the first block of the shape of `A` | the first block of the stride of `A` |
//! | `A * B` | the two shapes, as two blocks | the stride of `A` with every step multiplied by \f$\lvert B \rvert\f$, then the stride of `B` |
//! | `A / B` | the first block of the shape of `A` | the first block of the stride of `A`, with every step divided by \f$\lvert B \rvert\f$ |
//! | `A % B` | the flattened extents of `A`, each replaced by its remainder by the extent of `B` at the same rank | the flattened stride of `A` |
//! | `A.coalesce()`, `*A` | the flattened shape of `A` | the flattened stride of `A` |
//!
//! `A || B` concatenates the blocks from both shapes into a single shape, and the blocks from both
//! strides into a single stride, without a level of nesting around each operand.
//!
//! `A + B`, `merge(A, B)`, and `A && B` run the same computation: `operator&&` calls `merge`, and
//! `operator+` repeats the body of `merge`. None of them changes a step or adds an offset.
//!
//! `A * B` computes the tensor product, which is compact when both layouts are compact. `A / B`
//! divides each step by \f$\lvert B \rvert\f$ with the integer division of C++, so `(A * B) / B`
//! is `A`. `A / B` reads `B` for \f$\lvert B \rvert\f$ alone.
//!
//! `A - B` never reads `B`: it returns the first block of `A` for any `B`, so `(A + B) - B` is
//! `A`.
//!
//! `A % B` applies the `%` operator of C++ to each pair of extents. When `B` has a single extent,
//! every extent of `A` is reduced modulo that extent. Otherwise a `static_assert` requires that
//! `B` and `A` flatten to equally many extents.
//!
//! With `A` of shape \f$(2, 3)\f$ and stride \f$(3, 1)\f$, `B` of shape \f$(4, 5)\f$ and stride
//! \f$(5, 1)\f$, and \f$\lvert B \rvert = 20\f$:
//!
//! | Expression | Shape | Stride | Size | Cosize |
//! |------------|-------|--------|------|--------|
//! | `A * B` | \f$((2, 3), (4, 5))\f$ | \f$((60, 20), (5, 1))\f$ | 120 | 120 |
//! | `(A * B) / B` | \f$(2, 3)\f$ | \f$(3, 1)\f$ | 6 | 6 |
//! | `A + B` | \f$((2, 3), (4, 5))\f$ | \f$((3, 1), (5, 1))\f$ | 120 | 25 |
//! | `(A + B) - B` | \f$(2, 3)\f$ | \f$(3, 1)\f$ | 6 | 6 |
//! | `(A && B).coalesce()` | \f$(2, 3, 4, 5)\f$ | \f$(3, 1, 5, 1)\f$ | 120 | 25 |
//!
//! `A || B` gives the shape and the stride of the last row. A layout whose shape is
//! \f$(7, 8)\f$ and whose stride is \f$(8, 1)\f$, taken modulo a layout whose shape is
//! \f$(3)\f$, gives the shape \f$(1, 2)\f$ and the stride \f$(8, 1)\f$.
//!
//! `kwk::concepts::layout` is true for a type that defines `shape()`, `stride()`, and the seven
//! binary operators, when each operator returns a type that defines these two members.
//!
//! @section kwk_dev_layout_tiler Tiler
//!
//! A tiler applies a solver to a layout and to the layout that describes a tile. When a grid and
//! a tile are combined by the tensor product, `kwk::pave` applied to the result returns a layout
//! of two blocks: the grid, then the remainders of the extents of the result by the extents of
//! the tile.
//!
//! `kwk::tiler<T, Shape, Stride>` derives from the solver `T`, a callable on two layouts. `Shape`
//! and `Stride` describe the tile as type parameters alone: the constructor does not store what
//! it receives for them. `layout[tiler]` therefore calls the solver with the layout and with a
//! tile that it builds from default-constructed objects of `Shape` and `Stride`, so a tile keeps
//! the extents and the steps that are constants in these types.
//!
//! | Solver | Result for a layout `L` and a tile `T` |
//! |--------|-----------------------------------------|
//! | `kwk::pave` | `(L / T) && (L % T)` |
//! | `kwk::overlap` | `(L - T) && (L % T)` |
//!
//! `kwk::tiles` and `kwk::windows` are objects of `kwk::tiles_t`, a factory of tilers: `kwk::tiles`
//! builds tilers that solve with `kwk::pave`, and `kwk::windows` tilers that solve with
//! `kwk::overlap`. A factory is used in three ways:
//!
//! - `kwk::tiles(shape)` gives the tile the row-major stride that `kwk::to_stride` computes.
//! - `kwk::tiles(shape, stride)` takes the stride that the tile uses.
//! - `kwk::tiles[solver]` returns a factory with another solver.
//!
//! When a grid has the shape \f$(10)\f$ and a tile the shape \f$(3)\f$, both row-major,
//! `tiled = grid * tile` flattens to the extents \f$(10, 3)\f$ and to the steps \f$(3, 1)\f$, and
//! `tiled.size()` returns 30.
//!
//! | Expression | Shape | Stride |
//! |------------|-------|--------|
//! | `tiled / tile` | \f$(10)\f$ | \f$(1)\f$ |
//! | `tiled - tile` | \f$(10)\f$ | \f$(3)\f$ |
//! | `tiled % tile` | \f$(10 \bmod 3,\, 3 \bmod 3) = (1, 0)\f$ | \f$(3, 1)\f$ |
//! | `tiled[kwk::tiles(kwk::shape {3_c})]` | \f$((10), (1, 0))\f$ | \f$((1), (3, 1))\f$ |
//! | `tiled[kwk::windows(kwk::shape {3_c})]` | \f$((10), (1, 0))\f$ | \f$((3), (3, 1))\f$ |
//!
//! `%` takes the remainder on every extent in the tiled layout, including the extent that comes
//! from the tile, whose remainder by itself is 0. A grid whose shape is \f$(12)\f$ gives the shape
//! \f$((12), (0, 0))\f$.
//!
//! Only `layout[tiler]` reads a tiler. Collections define no subscript that accepts a tiler.
//!
//! @section kwk_dev_layout_axes Axes
//!
//! Axes are a list of types, one per axis, which a collection keeps as a component beside the
//! layout. `kwk::__::axis_<ID>` is an empty class that describes a single axis. `ID` identifies
//! it: an integer makes an indexed axis, and a `kumi::str` makes a named axis.
//!
//! | Constant | Type |
//! |----------|------|
//! | `kwk::along<N>` | `kwk::__::axis_<N>` |
//! | `kwk::implicit<N>` | `kwk::__::axis_<-N - 1>` |
//! | `kwk::axis<"name">` | `kwk::__::axis_<"name">` |
//! | `kwk::height`, `kwk::width`, `kwk::depth`, `kwk::channel` | the named axis of that name |
//!
//! An axis defines `id_type`, `is_indexed`, and `is_named`. Two axes compare equal when their
//! identifiers match in type and in value, so an indexed axis never equals a named axis.
//! `operator<<` prints `along<2>` for the identifier 2, `implicit<0>` for the identifier -1, and
//! `'height'` for `kwk::height`.
//!
//! `kwk::__::axes_t<Axes...>`, aliased as `kwk::axes`, is the list. This empty class is a product
//! type for `kumi`. It defines `axes_list`, `naxes`, and `axes()`, which returns the object itself
//! and gives collections their member `axes()`.
//!
//! Only `layout_part`, in the builder, builds axes for a collection. It takes what the option
//! `kwk::of_axes` gives when the bag contains that option, and `kwk::__::as_axes_t<Shape>`
//! otherwise: an indexed axis for each flattened extent, identified from 0 to `flat_ndim - 1`.
//!
//! | Shape | `kwk::__::as_axes_t` |
//! |-------|----------------------|
//! | \f$(4)\f$ | `axes_t<axis_<0>>` |
//! | \f$(2, 3)\f$ | `axes_t<axis_<0>, axis_<1>>` |
//! | \f$(2, 2, (2, 2))\f$ | `axes_t<axis_<0>, axis_<1>, axis_<2>, axis_<3>>` |
//! | no extent | `axes_t<>` |
//!
//! This type depends only on how many extents the shape flattens to. A shape with extents known
//! at run time gives the same axes as a static shape with equally many extents, and every storage
//! order gives the same axes.
//!
//! The library reads axes as a type: `c->axes()`, the trait `kwk::axes_t<T>`, and the member
//! `axes_t` that `kwk::__::source_components` defines. No header reads `ID` from an axis, nor
//! `is_indexed`, `is_named`, `naxes`, or `axes_list`, and no header gives a value to
//! `kwk::of_axes`. A named axis therefore selects nothing: no subscript and no algorithm in the
//! library takes a named axis.
//!
//! @section kwk_dev_layout_extension Extension points
//!
//! A new axis mapping is an empty callable type, such as a lambda without capture, whose call
//! `(p, n)` maps the ranks 0 to \f$n - 1\f$ onto the axes 0 to \f$n - 1\f$. It is given to
//! `kwk::storage_order`, or as the first parameter of `kwk::storage_order_option`, and
//! `kwk::to_stride` then computes strides from it with no other change.
//!
//! A type from another library becomes a slicer when a function `to_slicer(t)` in its namespace
//! returns a `kwk::slicer`. Layouts and collections then accept it in a subscript, since every
//! subscript converts what it receives with `kwk::to_slicer`.
//!
//! A new slicer class, beside `kwk::__::sub_slicer` and `kwk::__::index_slicer`, is declared in
//! `kiwaku/utility/modifiers/slicer.hpp` with a specialization of `kwk::__::is_slicer_v`, an
//! overload of `kwk::__::run_over` that returns its run on an extent, and an overload of
//! `kwk::slice_stride` that returns the step of the sliced axis. The overload of `run_over` comes
//! before `kwk::slice_extent`, which calls it by its qualified name.
//!
//! A new tiling scheme is a function object called with a layout and a tile, given to
//! `kwk::tiles[solver]`. `kwk::pave` and `kwk::overlap` are two such objects, and each evaluates
//! a single expression written with the layout algebra.
//!
//! A new operator for the algebra is a hidden friend of `kwk::__::layout_t` that returns a
//! layout. `kwk::__::scale_stride` and `kwk::__::unscale_stride` multiply and divide every step in
//! a stride and keep its nesting, and `kwk::as_shape` and `kwk::as_stride` build a shape or a
//! stride from a tuple.
