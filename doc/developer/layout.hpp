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
//! `kwk::__::layout_t` is the layout class.
//!
//! With the notation of the [mathematical foundations](@ref kwk_dev_foundations), a layout
//! corresponds to a local trivialization \f$\pi^{-1}(U) \cong U \times F\f$ when its stride maps
//! distinct positions to distinct slots. The shape is then the box \f$U\f$, and the stride maps
//! \f$U\f$ linearly into the region. The kind is the fiber \f$F\f$, which the layout does not
//! store.
//!
//! No member of a layout computes a slot. A collection passes `layout().shape()` and
//! `layout().stride()` to its [accessor](@ref kwk_dev_accessor), which computes the slot of a
//! position.
//!
//! `kiwaku/utility/layout.hpp` defines the class and the layout algebra. In the folder
//! `kiwaku/utility/layout`, `storage_order.hpp` defines the storage order, and `axes.hpp` and
//! `axis.hpp` define the axes. In the folder `kiwaku/utility/modifiers`, `slicer.hpp` defines the
//! slicer, `tiler.hpp` defines the tiler, and `to_slicer.hpp` defines `kwk::to_slicer`.
//! `kiwaku/utility/numeric/extremum.hpp` defines `kwk::end`.
//!
//! @section kwk_dev_layout_class Layout class
//!
//! @anchor kwk_dev_layout_measures
//! `kwk::make_layout` builds a `kwk::__::layout_t` from a shape and a stride, or from a shape and a
//! storage order. A layout has the size of its shape. Its cosize is the cosize of its stride over
//! that shape. `kwk::is_compact` tests whether the positions of a layout map one to one onto the
//! slots 0 to \f$\mathrm{size} - 1\f$.
//!
//! The library builds layouts in four places:
//!
//! - `layout_part` is a function in `kiwaku/container/builder/accessor.hpp`. It builds the layout
//!   of every collection from a shape and a stride, taken from the
//!   [bag](@ref kwk_dev_builder_bag) or computed by `kwk::to_stride`.
//! - `kwk::__::make_window` builds the member `box` of a `kwk::window` with a stride of ones.
//! - subscripts and operators of a layout return layouts.
//! - solvers of a tiler return layouts.
//!
//! A collection reads `c->layout()` in three places:
//!
//! - `c->size()` and `c->cosize()` return `layout().size()` and `layout().cosize()`.
//! - the slicing subscript calls `layout()[slicers...]`.
//! - the builder calls `layout().cosize()` on a collection source, which gives the number of slots
//!   that a view over that source may read.
//!
//! @section kwk_dev_layout_order Storage order
//!
//! A storage order fixes how axes are ordered in memory. It also fixes the interleaving, which is
//! how the fields of a record are grouped in the region. Layouts do not store the storage order: a
//! collection keeps it as a separate component, which `c->order()` returns.
//! `kwk::storage_order_option<O, Interleaving>` is the storage order class.
//!
//! In the storage order class, `O` is the axis mapping, which is an empty callable type. A call
//! goes through an object of `O`, as in `O {}(p, n)`. For a shape that flattens to \f$n\f$
//! extents, this call returns the axis at rank \f$p\f$ in memory. An axis's rank in memory is its
//! place in the order that runs from the slowest axis, at rank 0, to the fastest one.
//! `kwk::to_stride` gives each axis a step, which is the product of the extents along the axes at
//! a higher rank:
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
//! shape. A record's fields are grouped over some of the shape's block levels, and `walk<Shape>`
//! is the number of these levels. The call operator returns the length of a block.
//! The functions in `kiwaku/utility/topology/trivialization.hpp` read both members to compute the
//! [block levels](@ref kwk_dev_base_space) of a region.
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
//! axis mapping in an option whose interleaving is `kwk::soa`. When a
//! [bag](@ref kwk_dev_builder_bag) contains no storage order, the builder uses
//! `kwk::order::row_major`. Views over a collection keep the storage order that their source uses.
//! A view with any other storage order fails a `static_assert` in the builder.
//!
//! @section kwk_dev_layout_slicer Slicers
//!
//! Slicers select indices along an axis. `kwk::slicer` selects them from a start to a stop by a
//! step. Each of its bounds is an integral value, the wildcard `kwk::_`, or a `kwk::extremum`. An
//! extremum is a bound computed from the extent of the axis. `kwk::__::sub_slicer` selects among
//! the indices of a slicer, and `kwk::__::index_slicer` selects a single index. `kwk::to_slicer`
//! converts what a subscript receives to one of these classes, and `kwk::concepts::slicer` is true
//! for the types it accepts.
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
//! On an axis, `kwk::__::run_over` resolves a `kwk::slicer` or a `kwk::__::sub_slicer` to a
//! `kwk::__::run`. A run has a first index, a count, and a step. `kwk::__::run_alone` resolves the
//! same slicers without an extent. The run selects the indices
//! \f$\mathrm{first} + k \cdot \mathrm{step}\f$ for \f$0 \le k < \mathrm{count}\f$:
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
//! @section kwk_dev_layout_slice Slice of a layout
//!
//! `layout[slicers...]` returns the first position of a slice and the layout of the slice. Three
//! functions compute this result from the `kumi::tuple` of the slicers, and each applies another
//! function axis by axis:
//!
//! | Function | Result on axis \f$i\f$ | Function of one axis |
//! |----------|------------------------|----------------------|
//! | `kwk::reshape(shape, slicers)` | the extent \f$e'_i = \mathrm{count}_i\f$ | `kwk::slice_extent` |
//! | `kwk::restride(stride, slicers)` | the step \f$s'_i = s_i \cdot \mathrm{step}_i\f$ | `kwk::slice_stride` |
//! | `kwk::origin(shape, slicers)` | the coordinate \f$o_i = \mathrm{first}_i\f$ | `kwk::__::axis_origin` |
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
//! @htmlinclude[block] developer/layout-slice.svg
//!
//! For this slice, `size()` returns 9 and `cosize()` returns \f$1 + 2 \cdot 6 + 2 \cdot 2 =
//! 17\f$, which counts the slots from 7 to 23. This slice is not compact.
//!
//! A negative step makes the matching step negative in the stride, and moves the first position
//! to the other end of the axis. `table[kwk::_, kwk::every(-2)]` selects columns 5, 3, and 1 in
//! every row. It returns the first position \f$(0, 5)\f$, which is slot 5, with a layout whose
//! shape is \f$(4, 3)\f$ and whose stride is \f$(6, -2)\f$. `cosize()` returns
//! \f$1 + 3 \cdot 6 + 2 \cdot (-2) = 15\f$ for that layout, whose elements are stored between
//! slots 1 and 23 of the table.
//!
//! `kwk::make_layout` builds the table drawn in the schematic, and two subscripts build both
//! slices. `print` writes extents, steps, or coordinates as integers. The inner product of the
//! first position with `table.stride()` gives the first slot.
//!
//! @include doc/developer/layout.cpp
//!
//! @section kwk_dev_layout_split Split of a layout by indices
//!
//! `layout[indices...]`, with integral indices alone, splits a layout. The result depends on the
//! number of indices and never on their values. Collections do not call this
//! overload. When a collection receives a partial index, such as `m[1]` on a two-axis table, it
//! computes the shape and the stride of the view with `kwk::__::inner_shape` and
//! `kwk::__::inner_stride`.
//!
//! @section kwk_dev_layout_algebra Layout algebra
//!
//! Layout operators are hidden friends of `kwk::__::layout_t`. Each takes two layouts of any types
//! and returns a layout.
//!
//! A block is any top-level element in a shape or in a stride: an extent, a step, or a nested
//! shape or stride. \f$\lvert B \rvert\f$ is the product of `B`'s flat extents.
//!
//! | Expression | Shape | Stride |
//! |------------|-------|--------|
//! | `A + B`, `merge(A, B)`, `A && B` | the two shapes, as two blocks | the two strides, as two blocks, unchanged |
//! | `A - B` | the first block of the shape of `A` | the first block of the stride of `A` |
//! | `A * B` | the two shapes, as two blocks | the stride of `A` with every step multiplied by \f$\lvert B \rvert\f$, then the stride of `B` |
//! | `A / B` | the first block of the shape of `A` | the first block of the stride of `A`, with every step divided by \f$\lvert B \rvert\f$ |
//! | `A % B` | the flat extents of `A`, each replaced by its remainder by the extent of `B` at the same place | the flat stride of `A` |
//! | `A.coalesce()`, `*A` | the flat shape of `A` | the flat stride of `A` |
//!
//! `A || B` concatenates the blocks of both shapes into a single shape, and the blocks of both
//! strides into a single stride, without a level of nesting around each operand.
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
//! `A || B` gives the shape \f$(2, 3, 4, 5)\f$ and the stride \f$(3, 1, 5, 1)\f$, as
//! `(A && B).coalesce()` does.
//!
//! The operator `%`, with a layout of shape \f$(7, 8)\f$ and stride \f$(8, 1)\f$ as its left
//! operand and a layout of shape \f$(3)\f$ as its right operand, returns a layout of shape
//! \f$(1, 2)\f$ and stride \f$(8, 1)\f$.
//!
//! `kwk::concepts::layout` is the concept of a type that has this algebra.
//!
//! @section kwk_dev_layout_tiler Tiler
//!
//! A tiler applies a solver to a layout and to the layout that describes a tile. When a grid and
//! a tile are combined by the tensor product, `kwk::pave` applied to the result returns a layout
//! of two blocks. The first block is the grid. The second block contains the result's extents
//! modulo the tile's extents.
//!
//! `kwk::tiler` pairs a solver with the shape and stride types of a tile, and `layout[tiler]` calls
//! the solver. `kwk::tiles` and `kwk::windows` are tiler factories. Both are objects of
//! `kwk::tiles_t`. Each factory builds tilers with one solver:
//!
//! | Factory | Solver | Result for a layout `L` and a tile `T` |
//! |---------|--------|-----------------------------------------|
//! | `kwk::tiles` | `kwk::pave` | `(L / T) && (L % T)` |
//! | `kwk::windows` | `kwk::overlap` | `(L - T) && (L % T)` |
//!
//! For a row-major grid of shape \f$(10)\f$ and a row-major tile of shape \f$(3)\f$, the product
//! `tiled = grid * tile` is a layout with the flat extents \f$(10, 3)\f$ and the flat steps
//! \f$(3, 1)\f$. `tiled.size()` returns 30.
//!
//! | Expression | Shape | Stride |
//! |------------|-------|--------|
//! | `tiled / tile` | \f$(10)\f$ | \f$(1)\f$ |
//! | `tiled - tile` | \f$(10)\f$ | \f$(3)\f$ |
//! | `tiled % tile` | \f$(10 \bmod 3,\, 3 \bmod 3) = (1, 0)\f$ | \f$(3, 1)\f$ |
//! | `tiled[kwk::tiles(kwk::shape {3_c})]` | \f$((10), (1, 0))\f$ | \f$((1), (3, 1))\f$ |
//! | `tiled[kwk::windows(kwk::shape {3_c})]` | \f$((10), (1, 0))\f$ | \f$((3), (3, 1))\f$ |
//!
//! `tiled % tile` reduces every extent in the tiled layout modulo the tile extent. The extent that
//! comes from the tile is reduced too, and becomes \f$3 \bmod 3 = 0\f$. A grid whose shape is
//! \f$(12)\f$ gives the shape \f$((12), (0, 0))\f$.
//!
//! @section kwk_dev_layout_axes Axes
//!
//! Axes are a list of types, one per axis, which a collection keeps as a component beside the
//! layout. `kwk::__::axis_` is the axis class. An integer identifies an indexed axis, and a
//! `kumi::str` identifies a named axis. `kwk::__::axes_t` is the axis list class.
//!
//! | Constant | Type |
//! |----------|------|
//! | `kwk::along<N>` | `kwk::__::axis_<N>` |
//! | `kwk::implicit<N>` | `kwk::__::axis_<-N - 1>` |
//! | `kwk::axis<"name">` | `kwk::__::axis_<"name">` |
//! | `kwk::height`, `kwk::width`, `kwk::depth`, `kwk::channel` | the named axis of that name |
//!
//! Only `layout_part`, in the builder, builds axes for a collection. It takes the value of the
//! option `kwk::of_axes` when the bag contains that option. Otherwise it takes a
//! `kwk::__::as_axes_t<Shape>`, which has an indexed axis for each flat extent:
//!
//! | Shape | `kwk::__::as_axes_t` |
//! |-------|----------------------|
//! | \f$(4)\f$ | `axes_t<axis_<0>>` |
//! | \f$(2, 3)\f$ | `axes_t<axis_<0>, axis_<1>>` |
//! | \f$(2, 2, (2, 2))\f$ | `axes_t<axis_<0>, axis_<1>, axis_<2>, axis_<3>>` |
//! | no extent | `axes_t<>` |
//!
//! Every storage order therefore gives the same axes.
//!
//! The library uses axes only as a type, in three places:
//!
//! - `c->axes()`.
//! - the trait `kwk::axes_of_t<T>`.
//! - the member `axes_type` that `kwk::__::source_components` defines.
//!
//! No code in the library uses these names:
//!
//! - an axis's identifier `ID`, and its members `is_indexed` and `is_named`.
//! - an axis list's members `naxes` and `axes_list`.
//!
//! No code gives a value to `kwk::of_axes`. A named axis therefore selects nothing: no subscript
//! and no algorithm in the library takes a named axis.
//!
//! @section kwk_dev_layout_extension Extension points
//!
//! A new axis mapping is an empty callable type, such as a lambda without capture, whose call
//! `(p, n)` maps the ranks 0 to \f$n - 1\f$ onto the axes 0 to \f$n - 1\f$. `kwk::storage_order`
//! takes such a type as its argument, and `kwk::storage_order_option` takes it as its first
//! template argument. `kwk::to_stride` then computes strides from it, and no other part of the
//! library needs a change.
//!
//! A type from another library becomes a slicer when a function `to_slicer(t)` in its namespace
//! returns a `kwk::slicer`, a `kwk::__::sub_slicer`, or a `kwk::__::index_slicer`. Layouts and
//! collections then accept it in a subscript, since every subscript converts what it receives with
//! `kwk::to_slicer`.
//!
//! A new slicer class gets a specialization of `kwk::__::is_slicer_v`, in
//! `kiwaku/utility/modifiers/to_slicer.hpp`, and overloads in
//! `kiwaku/utility/modifiers/slicer.hpp`:
//!
//! - for a class resolved to a run, as `kwk::__::sub_slicer` is, an overload of
//!   `kwk::__::run_over` and one of `kwk::slice_stride`. The `run_over` overload must be declared
//!   before `kwk::slice_extent`, since `slice_extent` calls `run_over` by its qualified name.
//! - for a class that selects without a run, as `kwk::__::index_slicer` does, overloads of
//!   `kwk::slice_extent`, `kwk::slice_stride`, and `kwk::__::axis_origin`.
//!
//! A new tiling scheme is a function object called with a layout and a tile, given to
//! `kwk::tiles[solver]`. `kwk::pave` and `kwk::overlap` are two such objects, and each evaluates
//! a single expression written with the layout algebra.
//!
//! A new operator for the algebra is a hidden friend of `kwk::__::layout_t` that returns a
//! layout. Four helpers build that layout's shape and stride:
//!
//! - `kwk::__::scale_stride(s, f)` multiplies every step in the stride `s` by `f`, and keeps the
//!   nesting of `s`.
//! - `kwk::__::unscale_stride(s, f)` divides every step in the stride `s` by `f`, and keeps the
//!   nesting of `s`.
//! - `kwk::as_shape` builds a shape from a tuple.
//! - `kwk::as_stride` builds a stride from a tuple.
