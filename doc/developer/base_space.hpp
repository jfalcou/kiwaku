//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#error This file is for documentation only - DO NOT INCLUDE

//! @page kwk_dev_base_space Base space
//!
//! Collections read a region, the part of memory that extends from the first byte they read to
//! the last. The base space is this region together with what structures it: how fields of
//! records are grouped in memory, and which table a curve orders. Its name comes from the base
//! space \f$B\f$ of a [fiber bundle](@ref kwk_dev_foundations_components), whose points are the
//! positions of a collection: the library gives the name to the memory that every layout of a
//! table reads.
//!
//! A pointer and a [layout](@ref kwk_dev_layout) describe regions of scalars read by the affine
//! sink: the element at slot \f$k\f$ is \f$k\f$ elements after the pointer. They do not describe
//! the region for two kinds of collections:
//!
//! - collections of records, where the byte that stores a field depends on block levels, which
//!   count the elements after which fields alternate.
//! - collections read along a curve, the order that parametric sinks such as `kwk::morton` define,
//!   where slots depend on the extents of the table that the curve orders.
//!
//! Views come with their own shape and stride, which give neither the block levels nor the
//! extents of the table they read. Collections of records therefore contain a
//! `kwk::__::region_t`, which describes the base space, beside the storage and the layout: tables
//! compute this region once, and all their views copy it. Slices of a collection read along a
//! curve contain a region with the extents of their table, and a `kwk::__::placement_t`, which
//! locates the slice inside that table by a position and a step.
//!
//! `kiwaku/utility/topology/region.hpp` defines both classes, and
//! `kiwaku/utility/topology/trivialization.hpp` defines the functions that compute block levels.
//!
//! @section kwk_dev_base_space_bytes Region of a table of records
//!
//! Storage orders fix how axes are ordered in memory and how fields of records are grouped. The
//! three presets of `kwk::order` give three regions to a table of 2 by 4 records
//! `{float f, double d}`. A `float` takes 4 bytes, and a `double` takes 8 bytes aligned on 8. In
//! each map, `fk` and `dk` are the fields of the element at slot \f$k\f$, and `--` is padding.
//!
//! ```{.unparsed}
//!  kwk::order::soa, 96 bytes
//!
//!  byte 0    4    8    12   16   20   24   28   32    40    48    56    64    72    80    88    96
//!       | f0 | f1 | f2 | f3 | f4 | f5 | f6 | f7 | d0  | d1  | d2  | d3  | d4  | d5  | d6  | d7  |
//!
//!  kwk::order::aos, 128 bytes
//!
//!  byte 0    4    8     16   20   24    32   36   40    48    112  116  120   128
//!       | f0 | -- | d0  | f1 | -- | d1  | f2 | -- | d2  | ... | f7 | -- | d7  |
//!
//!  kwk::order::aosoa, 96 bytes
//!
//!  byte 0    4    8    12   16    24    32    40    48   52   56   60   64    72    80    88    96
//!       | f0 | f1 | f2 | f3 | d0  | d1  | d2  | d3  | f4 | f5 | f6 | f7 | d4  | d5  | d6  | d7  |
//!       |<------- block 0, row 0, 48 bytes -------->|<------- block 1, row 1, 48 bytes -------->|
//! ```
//!
//! Counted from the start of the region, the fields of the element at position \f$(i, j)\f$ are
//! at these bytes:
//!
//! | Preset | Slot of \f$(i, j)\f$ | Byte of `f` | Byte of `d` | Size of the region |
//! |--------|----------------------|-------------|-------------|--------------------|
//! | `kwk::order::soa` | \f$4i + j\f$ | \f$4\,(4i + j)\f$ | \f$32 + 8\,(4i + j)\f$ | 96 |
//! | `kwk::order::aos` | \f$i + 2j\f$ | \f$16\,(i + 2j)\f$ | \f$8 + 16\,(i + 2j)\f$ | 128 |
//! | `kwk::order::aosoa` | \f$4i + j\f$ | \f$48i + 4j\f$ | \f$16 + 48i + 8j\f$ | 96 |
//!
//! The field `d` of the element at position \f$(1, 2)\f$ is at byte \f$32 + 8 \cdot 6 = 80\f$ with
//! `kwk::order::soa`, at byte \f$8 + 16 \cdot 5 = 88\f$ with `kwk::order::aos`, and at byte
//! \f$16 + 48 + 16 = 80\f$ with `kwk::order::aosoa`.
//!
//! - `kwk::order::soa` is row-major. Each field is a single run over the whole region. The run of
//!   `d` starts where the run of `f` ends, rounded up to the alignment of a `double`.
//! - `kwk::order::aos` is column-major. Each record is laid out as a C++ structure with the same
//!   fields in the same order: `f`, 4 bytes of padding, then `d`.
//! - `kwk::order::aosoa` is row-major. A block is 4 values of `f` followed by 4 values of `d`, and
//!   each row of the table is a block.
//!
//! Each formula adds two terms. The origin of a field is the byte where its values start in the
//! region, and the [byte step](@ref kwk_dev_record_trivialization) is the number of bytes from the
//! first value of the field to the value of the element. The origins are stored in the
//! [bundle](@ref kwk_dev_record_bundle), which describes each field of a record, and the region
//! computes the byte steps. With `kwk::order::soa` and `kwk::order::aos`, the byte step is a
//! linear function of the slot. With `kwk::order::aosoa`, the field `f` of slot \f$k\f$ is at
//! byte \f$48 \lfloor k / 4 \rfloor + 4\,(k \bmod 4)\f$, which is not linear.
//!
//! `kwk::region_bytes<Kind, Order>(shape, stride)` returns how many bytes a region spans, which
//! tables allocate.
//!
//! @section kwk_dev_base_space_levels Block levels
//!
//! A block level \f$\ell\f$ counts the elements after which the fields of a record alternate in
//! the region. A block of level \f$\ell\f$ contains \f$\ell\f$ values of a field, then
//! \f$\ell\f$ values of the next field, and so on for each field.
//!
//! `make_levels<Record, Interleaving>(shape, stride)` computes the levels as a
//! `kwk::__::compressed_tuple`, innermost level before outermost. `Interleaving` is the member
//! type `interleaving` that the storage order defines: `kwk::aos`, `kwk::soa`, or `kwk::aosoa`.
//!
//! | Interleaving | Levels | Type of the levels |
//! |--------------|--------|--------------------|
//! | `kwk::aos` | one level of 1: the fields alternate at each element | `compressed_tuple<kwk::constant<std::size_t {1}>>` |
//! | `kwk::soa` | none: each field is one run over the region | `compressed_tuple<>` |
//! | `kwk::aosoa` | one level, the length of the innermost block, or none over a shape with a single block level | `compressed_tuple` of one `kwk::constant` or of one `kwk::config::size_type` |
//!
//! `block_levels(shape)`, defined in `kiwaku/traits/shape.hpp`, returns the block levels of a
//! shape, which are other numbers than the levels of a region: how many elements each nested
//! block of the shape contains, innermost before outermost. They enter the levels of a region in
//! two places: the smallest number of positions of a block of `kwk::aosoa`, and the levels of a
//! paced region. Shapes without nesting give the products of their last extents: \f$(4, 8)\f$ for
//! the shape \f$(2, 4)\f$. Shapes with nesting give, in this order:
//!
//! - for the last entry, the size of each shape nested in it, each after the shapes that it
//!   contains, then the size of the entry itself.
//! - for each entry before it that is a shape, from the last to the first, the products of its
//!   last extents, each multiplied by the size of the entries after it.
//! - the size of the whole shape, when the first entry is an extent.
//!
//! `kwk::shape {kwk::shape {2_c, 2_c}, 3_c}` has the block levels \f$(3, 6, 12)\f$, and
//! `kwk::shape {2_c, kwk::shape {3_c, 4_c}}` has the block levels \f$(12, 24)\f$.
//!
//! Under `kwk::aosoa`, a shape with a single block level, such as a shape with one axis, gives no
//! level, and the region is laid out as under `kwk::soa`. Any other shape gives one level, which
//! `block_boundary` selects among the steps of the table. Blocks contain at least \f$c\f$
//! positions, where \f$c\f$ is the innermost block level of the shape: the last extent of a shape
//! without nesting, whatever the stride. With the extents \f$(e_i)\f$ and the steps \f$(s_i)\f$,
//! both flattened, and when no step is negative, the level is the smallest step \f$s_b\f$ that
//! satisfies three conditions:
//!
//! - axes with a smaller step stay inside one block:
//!   \f$\sum_{s_i < s_b} (e_i - 1)\,s_i < s_b\f$.
//! - these axes count at least \f$c\f$ positions together: \f$\prod_{s_i < s_b} e_i \ge c\f$.
//! - \f$s_b\f$ divides every step that is not smaller.
//!
//! Axes whose extent is 1 take no part in these conditions. When no step satisfies them, the
//! whole region is a block, whose level is `stride.cosize(shape)`. Empty shapes give the level 1.
//!
//! The canonical stride of a shape is the
//! [stride of its storage order](@ref kwk_dev_extents_order), which `kwk::to_stride(shape, order)`
//! returns.
//!
//! | Shape | Stride | Level of `kwk::aosoa` |
//! |-------|--------|-----------------------|
//! | \f$(2, 4)\f$ | \f$(4, 1)\f$, the canonical one | 4: one block per row |
//! | \f$(2, 4)\f$ | \f$(5, 1)\f$ | 5: a row and one slot of padding |
//! | \f$(2, 3, 4)\f$ | \f$(20, 6, 1)\f$ | 20: 6 does not divide 20, so a block contains the two last axes |
//! | \f$(2, 4)\f$ | \f$(1, 2)\f$ | 8: no step satisfies the conditions, and the region is one block |
//!
//! Levels are either `kwk::constant` objects, which take no storage, or values of
//! `kwk::config::size_type` stored in the region. `make_level` selects the form:
//!
//! - strides that contain a run-time step give a stored level.
//! - static strides and static shapes give a constant.
//! - static strides and shapes that contain a run-time extent give a constant when
//!   `block_boundary` finds the level from static extents alone, which happens when every axis
//!   inside the block has a static extent. They give a stored level otherwise.
//!
//! Under `kwk::order::aosoa`, `kwk::shape {2, 4_c}` gives the constant level 4, and
//! `kwk::shape {2, 4}` gives a stored level. Under `kwk::aos`, the level is always a constant.
//!
//! Records that contain a record get the same levels, computed over their leaves, the fields that
//! are not records themselves, unless the region is paced. In a paced region, the fields of the
//! record alternate on the outermost level, and the fields of a nested record alternate on the
//! level below. `pacing_v<Record, Interleaving, Shape>` is true under three conditions:
//!
//! - the record contains a record.
//! - the interleaving is not `kwk::aos`.
//! - the last extent of the shape is a shape that also ends on a shape.
//!
//! Paced regions count a single level under `kwk::aosoa`. Under `kwk::soa`, they count as many
//! levels as the shape has block levels, without the outermost when the shape starts on an extent
//! that is not a shape: that block level equals the size of the whole shape. Level \f$L\f$ is
//! computed as the level of `kwk::aosoa`, for a block of no less than the largest block level
//! among levels 0 to \f$L\f$ of the shape.
//!
//! The record `{{int a0, a1}, {int b0, b1}}`, of type
//! `kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>`, is paced under `kwk::soa` over the
//! shape \f$((2, (2)))\f$ of 4 elements, of type `kwk::shape<kwk::shape(2_c, kwk::shape(2_c))>`.
//! This shape has the block levels 2 and 4: its single entry contains the shape \f$(2)\f$, of 2
//! elements, and has 4 elements itself. The region has the levels \f$(2, 4)\f$. The 64 bytes of
//! the region are a block of level 4: 4 values of `{a0, a1}`, then 4 values of `{b0, b1}`. A
//! nested record is stored as two blocks of level 2.
//!
//! ```{.unparsed}
//!  byte 0       8       16      24      32      40      48      56      64
//!       | a0 a0 | a1 a1 | a0 a0 | a1 a1 | b0 b0 | b1 b1 | b0 b0 | b1 b1 |
//!  slot   0  1    0  1    2  3    2  3    0  1    0  1    2  3    2  3
//!       |<-- level 2 -->|<-- level 2 -->|<-- level 2 -->|<-- level 2 -->|
//!       |<---------- {a0, a1} --------->|<---------- {b0, b1} --------->|
//! ```
//!
//! @section kwk_dev_base_space_region Description of a region
//!
//! `kwk::__::region_t<Levels, Extents>` describes the base space of a collection.
//!
//! - `Levels` is the type of the block levels, `compressed_tuple<>` by default.
//! - `Extents` is the shape type of the table that a slice of a curve comes from. It is
//!   `kumi::tuple<>` by default and in every other collection.
//!
//! The class derives from `level_storage<Levels>` and from `extent_storage<Extents>`. Each base
//! contains a data member when its parameter is not an empty type, and no member otherwise.
//! Regions without a stored level and without a run-time extent are empty classes. The AoSoA
//! table above contains an empty region with `kwk::shape {2_c, 4_c}`, and a region that stores a
//! `kwk::config::size_type` with `kwk::shape {2, 4}`.
//!
//! | Member | Result |
//! |--------|--------|
//! | `levels()` | the block levels, innermost level before outermost |
//! | `extents()` | the shape of the table that a slice of a curve comes from, or an empty `kumi::tuple<>` |
//! | `step<Record, J>(slot)` | the [byte step](@ref kwk_dev_record_trivialization) of the leaf `J` from the start of the region to `slot` |
//! | `step<Record, J>(coordinates, stride)` | the byte step of the leaf `J` to the coordinates \f$(p_i)\f$ under the stride \f$(s_i)\f$, the sum of \f$p_i\f$ times the byte step of the slot \f$s_i\f$ over the axes |
//! | `region()` | the region itself, which `c->region()` returns for a collection `c` |
//! | `levels_type`, `extents_type` | the two template parameters |
//!
//! Both forms of `step` call the functions `kwk::__::step` defined in `trivialization.hpp` with
//! the region levels. Default-constructed regions set each stored level to 1.
//!
//! The function `region_part`, in `kiwaku/container/builder.hpp`, computes the region, which
//! follows the storage in the pack. The topmost row that applies gives the region:
//!
//! | Collection | Region |
//! |------------|--------|
//! | a view of a collection with a region | a copy of the source region |
//! | a slice of a collection read along a curve | the shape of that collection as extents, without levels |
//! | of a scalar kind | none: the pack contains no region |
//! | of records | the levels that `make_levels` computes from its shape and stride, without extents |
//!
//! The builder therefore computes the region for tables, and for views built over a pointer or a
//! range. Views built over a collection receive the region of that collection from the function
//! `carried_space`, which adds the option `kwk::__::of_region = source->region()` to the bag.
//! Tables built over a collection own their memory: they receive no such option and compute a
//! new region.
//!
//! `kwk::__::linear_v<Region>` is true when the byte step of every field is a linear function of
//! the slot: the region contains no level, or a single constant level equal to 1. It is false in
//! three cases:
//!
//! - a constant level other than 1.
//! - a stored level, whatever the value.
//! - two levels or more.
//!
//! `linear_v` is true for every type that is not a region, so collections evaluate it over every
//! component in the pack. `kwk::__::linear_region_v<Col>` equals `linear_v` for the region type
//! of the collection `Col`, and is true for collections without a region.
//!
//! @section kwk_dev_base_space_views Levels of a view
//!
//! Levels are stored in the region and not in the layout, since the shape and the stride of a
//! view do not tell how the memory it reads is divided into blocks.
//!
//! In the AoSoA table of 2 by 4 records, the view of columns 1 and 2 has the shape \f$(2, 2)\f$
//! and the stride \f$(4, 1)\f$. The fields of the element \f$(i, j)\f$ of the view are in
//! blocks of 4: `f` is byte \f$4 + 48i + 4j\f$ of the region, and `d` is byte
//! \f$24 + 48i + 8j\f$. `make_levels` over the shape \f$(2, 2)\f$ and the canonical stride
//! \f$(2, 1)\f$ returns the level 2, and a block of 2 takes 24 bytes where a block of the table
//! takes 48.
//!
//! The stride of a view does not give the level either. The view of columns 1 and 2 of row 0 has
//! the shape \f$(1, 2)\f$ and the stride \f$(4, 1)\f$. An axis of extent 1 takes no part in
//! `block_boundary`, which finds no block of 2 positions: `make_levels` returns the level 2 there
//! too.
//!
//! Layouts are therefore readings of a region, and several views read the same region: each view
//! comes with a layout of its own, and all of them read with the table levels.
//!
//! Views over a region with blocks read it axis by axis, so each axis stays on a single side of
//! all levels: axes shorter than a block stay in the block where the view starts, and the other
//! axes step by whole blocks. For a view without a negative step, with \f$o\f$ the region slot
//! where the view starts, `keeps_levels` is true when, for all levels \f$\ell\f$ and over the axes
//! whose extent is not 1,
//!
//! \f[
//!   (o \bmod \ell) + \sum_{s_i < \ell} (e_i - 1)\,s_i < \ell
//!   \quad\text{and}\quad \ell \mid s_i \text{ for every } s_i \ge \ell.
//! \f]
//!
//! The builder function `check_window` checks it with a `KIWAKU_ASSUME` for views over a
//! collection whose region is not linear. The slot \f$o\f$ is the slot where the source starts
//! plus the view offset. Over the AoSoA table of 2 by 4 records, whose level is 4:
//!
//! | View | Stride | Start | Sum | Result |
//! |------|--------|-------|-----|--------|
//! | shape \f$(2, 2, 2)\f$ | \f$(4, 2, 1)\f$ | 0 | \f$0 + 2 + 1 = 3\f$ | accepted |
//! | shape \f$(8)\f$ | \f$(1)\f$ | 0 | \f$0 + 7 = 7\f$ | refused |
//! | shape \f$(4, 2)\f$ | \f$(2, 1)\f$ | 0 | \f$0 + 6 + 1 = 7\f$ | refused |
//! | shape \f$(1, 4)\f$ and `kwk::offset = 1` | \f$(4, 1)\f$ | 1 | \f$1 + 3 = 4\f$ | refused |
//!
//! @section kwk_dev_base_space_curve Global space of a curve
//!
//! [Parametric sinks](@ref kwk_dev_accessor_parametric), `kwk::morton` and `kwk::hilbert`,
//! compute slots from the coordinates of an element and from the extents of the table that the
//! sink orders. The global space of a curve is the box where the positions of that table range. A
//! Morton table of 4 by 4 assigns these slots:
//!
//! ```{.unparsed}
//!            column 0   1   2   3
//!
//!   row 0           0   1   4   5
//!   row 1           2   3   6   7
//!   row 2           8   9  12  13
//!   row 3          10  11  14  15
//! ```
//!
//! Columns 1 to 3 of row 0 are at slots 1, 4, and 5. No offset and no stride give these slots:
//! slices read the curve of their table, with the extents of that table.
//!
//! Tables read the curve over their own shape, and store no extents beside it. The region of a
//! slice has the table shape as extents, for scalar kinds too. They take no storage when that
//! shape is static, and the region stores them otherwise. Slices of that slice, and views built
//! over it, copy this region.
//!
//! Views built over a table with `kwk::of_shape` are not slices: they read the curve of the shape
//! they name.
//!
//! @section kwk_dev_base_space_placement Placement of a view
//!
//! Placements locate a view in the table that the curve covers: along each axis, the position
//! where the view starts and the step between two neighbors. `kwk::__::placement_t<Coords...>`
//! derives from a `compressed_tuple` that lists a start per axis, then a step per axis: four
//! coordinates for a view with two axes. Coordinates known at compile time are `kwk::constant`
//! objects and take no storage, and the others are stored as `kwk::config::position_type`, the
//! [type of a slot](@ref kwk_dev_rationale_numeric).
//!
//! | Member | Result |
//! |--------|--------|
//! | `start<I>()` | the coordinate, in the table, where the view starts along the axis `I` |
//! | `step<I>()` | the number of positions of the table between two neighbors of the view along the axis `I` |
//! | `global(at)` | the coordinates, in the table, of the element at the coordinates `at` of the view |
//! | `then(slice)` | the placement of a slice of the view, from the placement of the slice in the view |
//! | `placement()` | the placement itself, which `c->placement()` returns for a collection `c` |
//! | `coordinate_count` | the number of axes |
//!
//! `global` computes, for each axis \f$k\f$,
//!
//! \f[
//!   g_k = \mathrm{start}_k + \mathrm{at}_k \cdot \mathrm{step}_k
//! \f]
//!
//! in `kwk::config::position_type`, so modulo \f$2^{64}\f$ with the default configuration: a
//! negative step gives the coordinate of the signed computation, which is a coordinate of the
//! table and is therefore not negative. In the Morton table, the slice of rows 2 to 3 and columns
//! 1 to 2 starts at \f$(2, 1)\f$ with the steps \f$(1, 1)\f$. Its four elements are at positions
//! \f$(2, 1)\f$, \f$(2, 2)\f$, \f$(3, 1)\f$, and \f$(3, 2)\f$ of the table, so at slots 9, 12,
//! 11, and 14. The slice by `kwk::slicer {3, 0, -1}` and `kwk::slicer {0, 4, 1}` starts at
//! \f$(3, 0)\f$ with the steps \f$(-1, 1)\f$, and its element \f$(2, 3)\f$ is the element
//! \f$(1, 3)\f$ of the table.
//!
//! `then` composes two placements: it scales the slice start by the view step, adds the view
//! start, and multiplies both steps:
//!
//! \f[
//!   \mathrm{start}'_k = \mathrm{start}_k + \mathrm{slice.start}_k \cdot \mathrm{step}_k,
//!   \qquad
//!   \mathrm{step}'_k = \mathrm{step}_k \cdot \mathrm{slice.step}_k.
//! \f]
//!
//! In the Morton table, the view of columns 1 to 3 starts at \f$(0, 1)\f$ with the steps
//! \f$(1, 1)\f$. A slice of that view by `kwk::slicer {1, 4, 2}` and `kwk::slicer {1, 3, 1}`
//! starts at \f$(1, 1)\f$ in the view, with the steps \f$(2, 1)\f$. The composed placement
//! starts at \f$(0 + 1 \cdot 1,\, 1 + 1 \cdot 1) = (1, 2)\f$ with the steps \f$(2, 1)\f$: the
//! slice reads rows 1 and 3 and columns 2 and 3 of the table.
//!
//! `make_placement(starts, steps)` builds a placement from a tuple of starts and a tuple of steps.
//! It keeps constants as `kwk::constant` objects, and converts other values to
//! `kwk::config::position_type`. Coordinates that `then` computes are constants when every
//! coordinate in their formula is a constant. For three slices of the Morton table:
//!
//! | Slice | Coordinates | Storage of the placement |
//! |-------|-------------|--------------------------|
//! | `kwk::slicer {2_c, 4_c, 1_c}`, `kwk::slicer {1_c, 3_c, 1_c}` | four constants | none: an empty class |
//! | `kwk::slicer {2_c, 4_c, 1_c}`, `kwk::slicer {1, 3, 1}` | two constants and two values | 2 values of `kwk::config::position_type` |
//! | `kwk::slicer {2, 4, 1}`, `kwk::slicer {1, 3, 1}` | four values | 4 values of `kwk::config::position_type` |
//!
//! The option `kwk::__::placed = placement` gives a placement to the builder, whose function
//! `placement_part` adds it to the pack after the accessor. Collections built without this option
//! contain no placement, which includes every table. `carried_space` passes the placement of a
//! slice to views built over that slice without the option, so `kwk::view(kwk::source = slice)`
//! reads the elements of the slice.
//!
//! The constraint on the slicing `operator[]` refuses three collections read along a curve: those
//! whose elements are records, those with a finder, and temporaries that own their elements.
//! Inside the builder, a `static_assert` of `check_collection_init` refuses tables built over a
//! slice of a curve, and views of such a slice that name a shape with `kwk::of_shape`.
//!
//! @section kwk_dev_base_space_read Read of an element
//!
//! The private members defined in `kiwaku/container/collection.hpp` read the region and the
//! placement on all accesses. `resolve` reads an element, and `resolve_index` computes the slot.
//! Collections with a generator or a finder follow the paths of the
//! [accessor](@ref kwk_dev_accessor_read), and collections read from memory by position follow one
//! of these paths:
//!
//! | Collection | Slot or coordinates | Read |
//! |------------|---------------------|------|
//! | of a scalar kind, without a placement | `accessor().resolve(position, shape(), stride())` | `topology()(data, slot)` |
//! | of records, with a linear region or a parametric sink | the same slot | `topology()(data, region(), slot)` |
//! | of records, with any other region | `accessor().locate(position, shape())` | `topology()(data, region(), coordinates, stride())` |
//! | with a placement | `accessor().curve(place, region().extents())` | `topology()(data, slot)` |
//!
//! The topology of a scalar kind is a single [fiber](@ref kwk_dev_record_fiber), which reads the
//! element `slot * sizeof(Kind)` bytes after its origin in `data`. For records, the
//! [bundle](@ref kwk_dev_record) adds the origin of each field to the byte step that
//! `region().step` returns. With a parametric sink, `resolve` runs the curve on `shape()`.
//! In a slice of a curve, `place` is what `placement().global` returns for the coordinates that
//! `locate` computes: the accessor stages run on the shape of the slice, and the curve runs on
//! the extents of the table.
//!
//! The slicing `operator[]` builds two kinds of views. Without a parametric sink, the view
//! receives the stride of the sliced layout and the option `kwk::offset`, the slot where the slice
//! starts: the builder moves the pointer of a scalar source by that many elements, and adds the
//! byte step that reaches that slot to the origins of a source of records. With a parametric
//! sink, the member `placed_view` builds the view in four steps:
//!
//! - the sliced layout gives the position where the slice starts, and its shape.
//! - `kwk::slice_stride`, called with the stride 1, gives the step of each slicer in positions of
//!   the sliced collection, and each axis of a nested extent gets the step 1.
//! - `make_placement` builds the slice placement, which `then` composes with the placement of the
//!   sliced collection when there is one.
//! - the builder receives the collection as `kwk::source`, the slice shape with its canonical
//!   stride, and the placement as `kwk::__::placed`, without `kwk::offset`. A slice of a table
//!   also gives a region whose extents are the table shape, as `kwk::__::of_region`.
//!
//! Such views read from the pointer of the source, and no read uses their stride.
//!
//! The builder, `kwk::get<I>`, and `kiwaku/container/cells.hpp` contain the other functions that
//! read a region:
//!
//! | Function | Member read | Use |
//! |----------|-------------|-----|
//! | `first_slot` | `region().levels()` | the region slot where a collection of records starts, from the origin of field 0 |
//! | `rebased_product_bundle` | `region().step` | the byte step from a source to the start of a view with `kwk::offset`, added to the origins |
//! | `check_window` | `region().levels()` | the refusal of a view with an axis that runs from one block to the next |
//! | the fill of a table from a collection of records | `region()` | the read of a source record by slot |
//! | `kwk::get<I>` | `region().levels()` | the stride of a field view |
//! | `cell_refs` | `region()` | the references to the leaves of an element, by slot |
//!
//! The table `t` is the AoSoA table of 2 by 4 records, and `v` views columns 1 and 2 of `t`.
//! `byte_of` returns how many bytes separate the start of the region of `t` from a field. Both
//! collections read with the level 4, and `v` reads the bytes that columns 1 and 2 occupy in `t`.
//!
//! `m` is a Morton table of 4 by 4, and `s` slices rows 2 to 3 and columns 1 to 2 of `m`. The
//! slot of an element of `s` is counted in elements from the element that `m` stores at slot 0.
//! The placement of `s` stores four values, whereas `c`, the same slice written with constants,
//! contains an empty placement.
//!
//! @include doc/developer/base_space.cpp
