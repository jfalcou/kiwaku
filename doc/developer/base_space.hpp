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
//! A collection reads a region of memory, which extends from the first byte it reads to the
//! last. The base space is this region together with two descriptions of its structure: the
//! block levels, which group record fields in memory, and the extents of the table that a curve
//! orders. Its name comes from the base space \f$B\f$ of a
//! [fiber bundle](@ref kwk_dev_foundations_components). The points of \f$B\f$ are the positions
//! of a collection. In the library, the name designates the memory of a table, into which every
//! layout of that table maps positions.
//!
//! A pointer and a [layout](@ref kwk_dev_layout) describe regions of scalars read by the
//! [affine sink](@ref kwk_dev_accessor_affine): the element at slot \f$k\f$ is \f$k\f$ elements
//! after the pointer. They do not describe the region for two kinds of collections:
//!
//! - collections of records, where the byte that stores a field depends on block levels, which
//!   count the elements after which fields alternate.
//! - collections read along the curve of a parametric sink such as `kwk::morton`, where slots
//!   depend on the extents of the table that this curve orders.
//!
//! Views come with their own shape and stride, which give neither the block levels nor the
//! extents of the table they read. Collections of records therefore contain a
//! `kwk::__::region_t` beside the storage and the layout. This region describes the base space.
//! Tables compute it once, and all their views copy it. Slices of a collection read along a
//! curve contain a region with the extents of their table, and a `kwk::__::placement_t`, which
//! locates the slice inside that table by a position and a step.
//!
//! `kiwaku/utility/topology/region.hpp` defines both classes, and
//! `kiwaku/utility/topology/trivialization.hpp` defines the functions that compute block levels.
//!
//! @section kwk_dev_base_space_bytes Region of a record table
//!
//! Storage orders fix how axes are ordered in memory and how fields of records are grouped. The
//! three presets of `kwk::order` give three regions to a table of 2 by 4 records
//! `{float f, double d}`. A `float` takes 4 bytes, and a `double` takes 8 bytes aligned on 8. In
//! each map, `fk` and `dk` are the fields of element \f$k\f$, and a gray cell is
//! padding.
//!
//! @htmlinclude[block] developer/base-space-orders.svg
//!
//! Counted from the start of the region, the fields of the element in position \f$(i, j)\f$ lie
//! in these bytes:
//!
//! | Preset | Slot of \f$(i, j)\f$ | Byte of `f` | Byte of `d` | Size of the region |
//! |--------|----------------------|-------------|-------------|--------------------|
//! | `kwk::order::soa` | \f$4i + j\f$ | \f$4\,(4i + j)\f$ | \f$32 + 8\,(4i + j)\f$ | 96 |
//! | `kwk::order::aos` | \f$i + 2j\f$ | \f$16\,(i + 2j)\f$ | \f$8 + 16\,(i + 2j)\f$ | 128 |
//! | `kwk::order::aosoa` | \f$4i + j\f$ | \f$48i + 4j\f$ | \f$16 + 48i + 8j\f$ | 96 |
//!
//! The field `d` of element \f$(1, 2)\f$ is at byte \f$32 + 8 \cdot 6 = 80\f$ with
//! `kwk::order::soa`, at byte \f$8 + 16 \cdot 5 = 88\f$ with `kwk::order::aos`, and at byte
//! \f$16 + 48 + 16 = 80\f$ with `kwk::order::aosoa`.
//!
//! - `kwk::order::soa` is row-major. The values of a field for all elements form one contiguous
//!   run. The run of `d` starts where the run of `f` ends, rounded up to the alignment of a
//!   `double`.
//! - `kwk::order::aos` is column-major. Each record is laid out as a C++ structure with the same
//!   fields in the same order: `f`, 4 bytes of padding, then `d`.
//! - `kwk::order::aosoa` is row-major. A block is 4 values of `f` followed by 4 values of `d`, and
//!   each row of the table is a block.
//!
//! Each byte offset in this table is the field's origin plus the
//! [byte step](@ref kwk_dev_record_trivialization) from the field's first value to the element's
//! value. The origin of a field is the byte where its values start in the region, and the origin
//! of `f` is 0 under the three presets. The field origins are stored in the
//! [bundle](@ref kwk_dev_record_bundle), which describes the record fields. The byte steps are
//! computed by the region.
//!
//! With `kwk::order::soa` and `kwk::order::aos`, the byte step is a linear function of the slot.
//! With `kwk::order::aosoa`, the field `f` of slot \f$k\f$ is at byte
//! \f$48 \lfloor k / 4 \rfloor + 4\,(k \bmod 4)\f$, which is not linear.
//!
//! `kwk::region_bytes` computes the size of a region in bytes.
//!
//! @section kwk_dev_base_space_levels Block levels
//!
//! A block level \f$\ell\f$ counts the elements after which the fields of a record alternate in
//! the region. A block of level \f$\ell\f$ contains \f$\ell\f$ values of a field, then
//! \f$\ell\f$ values of the next field, and so on for each field.
//!
//! `kwk::__::make_levels` computes the levels of a region, innermost first, from four inputs:
//!
//! - the record.
//! - the member type `interleaving` of the storage order.
//! - the shape.
//! - the stride.
//!
//! The levels depend on the interleaving:
//!
//! | Interleaving | Levels |
//! |--------------|--------|
//! | `kwk::aos` | one level of 1: the fields alternate at each element |
//! | `kwk::soa` | none: each field is one run over the region |
//! | `kwk::aosoa` | one level equal to a step of the stride, none over a shape of one block level |
//!
//! The block levels of a shape differ from the levels of a region. `kwk::__::block_levels` returns
//! the element counts \f$\lambda_0, \lambda_1, \ldots\f$ of the shape's nested blocks, innermost
//! first. The block levels of a shape without nesting are the products of its last extents,
//! \f$(4, 8)\f$ for \f$(2, 4)\f$, so \f$\lambda_0\f$ is the last extent. Under `kwk::aosoa`,
//! \f$\lambda_0\f$ is the minimum number of positions in a block.
//!
//! Under `kwk::aosoa`, `kwk::__::make_level` selects the level among the steps of the stride with
//! `kwk::__::block_boundary`. The level \f$\ell\f$ is the number of slots in a block, and the
//! product of the axis extents inside a block is at least \f$\lambda_0\f$. When no step
//! qualifies, the whole region is one block.
//!
//! The canonical stride of a shape is the
//! [stride of the storage order](@ref kwk_dev_extents_order), which
//! `kwk::to_stride(shape, order)` returns.
//!
//! | Shape | Stride | Level of `kwk::aosoa` |
//! |-------|--------|-----------------------|
//! | \f$(2, 4)\f$ | \f$(4, 1)\f$, the canonical one | 4: one block per row |
//! | \f$(2, 4)\f$ | \f$(5, 1)\f$ | 5: a row and one slot of padding |
//! | \f$(2, 3, 4)\f$ | \f$(20, 6, 1)\f$ | 20: 6 does not divide 20, so a block contains the two last axes |
//! | \f$(2, 4)\f$ | \f$(1, 2)\f$ | 8: no step satisfies the conditions, and the region is one block |
//!
//! Records that contain a record get the same levels, computed over their leaves, unless the
//! region is paced. A region is paced when `kwk::__::pacing_v` is true for it. A paced region has
//! one level per block level of the shape. The fields of the record alternate on the outermost
//! level of a paced region. The fields of a nested record alternate on the level below.
//!
//! The record `{{int a0, a1}, {int b0, b1}}` has the type
//! `kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>`. It is paced under `kwk::soa` over
//! the shape \f$((2, (2)))\f$ of 4 elements, whose single extent is the nested shape
//! \f$(2, (2))\f$.
//!
//! The static form of this shape is `kwk::shape<kwk::shape(2_c, kwk::shape(2_c))>`, which is a
//! [shape type](@ref kwk_dev_extents_construction) built from a shape value. The shape has the
//! block levels 2 and 4. Its single extent is the nested shape \f$(2, (2))\f$ of 4 elements,
//! which contains the shape \f$(2)\f$ of 2 elements.
//!
//! The region has the levels \f$(2, 4)\f$. The 64 bytes of the region are a block of level 4: 4
//! values of `{a0, a1}`, then 4 values of `{b0, b1}`. A nested record is stored as two blocks of
//! level 2.
//!
//! @htmlinclude[block] developer/base-space-levels.svg
//!
//! @section kwk_dev_base_space_region Description of a region
//!
//! `kwk::__::region_t` describes the base space of a collection. It has two components: the block
//! levels of the collection's records, and the extents of the table that a curve orders. A region
//! without a stored level and without a run-time extent is an empty class.
//!
//! The builder gives a region to a collection with `kwk::__::builder_t::region_part`. A view over
//! a collection copies the region of its source, and `kwk::__::carried_space` passes that region
//! to the builder. A table computes its own region, even over the elements of another collection.
//!
//! @section kwk_dev_base_space_views Levels of a view
//!
//! Levels are stored in the region and not in the layout, since the shape and the stride of a
//! view do not determine how the memory it reads is divided into blocks.
//!
//! In the 2-by-4 AoSoA table of records, the view of columns 1 and 2 has the shape \f$(2, 2)\f$
//! and the stride \f$(4, 1)\f$. The fields of view element \f$(i, j)\f$ are in
//! blocks of 4: `f` is byte \f$4 + 48i + 4j\f$ of the region, and `d` is byte
//! \f$24 + 48i + 8j\f$. Called on the view alone, with the shape \f$(2, 2)\f$ and the
//! canonical stride \f$(2, 1)\f$, `make_levels` returns level 2 instead of 4. A block of 2 then
//! takes 24 bytes, while a block of the table takes 48.
//!
//! The stride of a view does not give the level either. The view of columns 1 and 2 of row 0 has
//! the shape \f$(1, 2)\f$ and the stride \f$(4, 1)\f$. Its axis of extent 1 takes no part in
//! `block_boundary`. The step 1 of the other axis would give blocks of one position, fewer than
//! \f$\lambda_0 = 2\f$. No step qualifies, so `make_levels` returns the whole view as one block,
//! of level 2 again.
//!
//! A layout therefore maps the positions of a view into a region whose blocks it does not define.
//! Several views read the same region through separate layouts, and all of them use the table
//! levels.
//!
//! Views read a region with blocks axis by axis. Each axis of such a view must stay inside one
//! block or step by whole blocks, at every level. When this condition does not hold for a view
//! over a collection whose region is not linear, the `KIWAKU_ASSUME` of the builder function
//! `kwk::__::check_window` fails. `kwk::__::keeps_levels` tests the condition from the slot
//! \f$k_0\f$ where the view starts, which is the slot where the source starts plus the view
//! offset. Over the 2-by-4 AoSoA table of records, whose level is 4, `keeps_levels` is true only
//! when the sum \f$(k_0 \bmod 4) + \sum (e_i - 1)\,s_i\f$ over the axes of extent \f$e_i\f$ and
//! step \f$s_i < 4\f$ is less than 4:
//!
//! | View | Stride | \f$k_0\f$ | Sum | Result |
//! |------|--------|-----------|-----|--------|
//! | shape \f$(2, 2, 2)\f$ | \f$(4, 2, 1)\f$ | 0 | \f$0 + 2 + 1 = 3\f$ | accepted |
//! | shape \f$(8)\f$ | \f$(1)\f$ | 0 | \f$0 + 7 = 7\f$ | refused |
//! | shape \f$(4, 2)\f$ | \f$(2, 1)\f$ | 0 | \f$0 + 6 + 1 = 7\f$ | refused |
//! | shape \f$(1, 4)\f$ and `kwk::offset = 1` | \f$(4, 1)\f$ | 1 | \f$1 + 3 = 4\f$ | refused |
//!
//! @section kwk_dev_base_space_curve Global space of a curve
//!
//! [Parametric sinks](@ref kwk_dev_accessor_parametric) such as `kwk::morton` and `kwk::hilbert`
//! compute slots from the coordinates of an element and from the extents of the table that the
//! sink orders. The global space of a curve is the box that contains the positions of that table. A
//! 4-by-4 Morton table assigns these slots:
//!
//! @htmlinclude[block] developer/base-space-morton.svg
//!
//! Columns 1 to 3 of row 0 are in slots 1, 4, and 5. Slices read the curve of their table with
//! the table extents, because no offset and no stride give these slots.
//!
//! Tables read the curve over their own shape and store no extents in addition to that shape. The
//! region of a slice has the table shape as extents, for scalar kinds too. Slices of that slice,
//! and views built over it, copy this region.
//!
//! Views built over a table with `kwk::of_shape` are not slices: they read the curve of the shape
//! they name.
//!
//! @section kwk_dev_base_space_placement Placement of a view
//!
//! A `kwk::__::placement_t` locates a view in the table that the curve covers: along each axis, the
//! first position of the view and the step between two neighbors. The member `global` maps the
//! coordinates of a view element to its table coordinates. The member `then` composes the view's
//! placement with the placement of a slice taken from the view.
//!
//! In the Morton table, the slice of rows 2 to 3 and columns 1 to 2 starts at \f$(2, 1)\f$ with
//! the steps \f$(1, 1)\f$. Its four elements are in positions \f$(2, 1)\f$, \f$(2, 2)\f$,
//! \f$(3, 1)\f$, and \f$(3, 2)\f$ of the table, so in slots 9, 12, 11, and 14. The slice by
//! `kwk::slicer {3, 0, -1}` and `kwk::slicer {0, 4, 1}` starts at \f$(3, 0)\f$ with the steps
//! \f$(-1, 1)\f$, and its element \f$(2, 3)\f$ is table element \f$(1, 3)\f$.
//!
//! In the Morton table, the view of columns 1 to 3 starts at \f$(0, 1)\f$ with the steps
//! \f$(1, 1)\f$. A slice of that view by `kwk::slicer {1, 4, 2}` and `kwk::slicer {1, 3, 1}`
//! starts at \f$(1, 1)\f$ in the view, with the steps \f$(2, 1)\f$. The composed placement
//! starts at \f$(0 + 1 \cdot 1,\, 1 + 1 \cdot 1) = (1, 2)\f$ with the steps \f$(2, 1)\f$: the
//! slice reads rows 1 and 3 and columns 2 and 3 in the table.
//!
//! A slice of a curve gives the placement to the builder under the option `kwk::__::placed`, and
//! views built over the slice keep it, so `kwk::view(kwk::source = slice)` reads the elements of
//! the slice. Tables contain no placement. The slicing operator does not compile for some
//! [collections read along a curve](@ref kwk_dev_collection_slice).
//!
//! @section kwk_dev_base_space_read Element access
//!
//! The private members defined in `kiwaku/container/collection.hpp` read the region and the
//! placement on all accesses. `resolve` reads an element, and `resolve_index` computes the slot.
//! Collections with a [generator](@ref kwk_dev_rationale_generator) compute each element without
//! a topology. The slot of a collection with a [finder](@ref kwk_dev_accessor_finder) is the slot
//! that the finder returns. The other collections follow one of these paths:
//!
//! | Collection | Slot or coordinates | Read |
//! |------------|---------------------|------|
//! | of a scalar kind, without a placement | `accessor().resolve(position, shape(), stride())` | `topology()(data, slot)` |
//! | of records, with a linear region, a finder, or a parametric sink | the same slot | `topology()(data, region(), slot)` |
//! | of records, with any other region | `accessor().locate(position, shape())` | `topology()(data, region(), coordinates, stride())` |
//! | with a placement | `accessor().curve(place, region().extents())` | `topology()(data, slot)` |
//!
//! The topology of a scalar kind is a single [fiber](@ref kwk_dev_record_fiber), which reads the
//! element `slot * sizeof(Kind)` bytes after its origin in `data`. For records, the
//! [bundle](@ref kwk_dev_record_bundle) adds the origin of each field to the byte step that
//! `region().step` returns.
//!
//! With a parametric sink, `resolve` runs the curve on `shape()`. In a slice of a curve,
//! `placement().global` returns `place` for the coordinates that `locate` computes. The accessor
//! stages thus run on the slice shape, and the curve runs on the table extents.
//!
//! Records with any other region use the position form, which passes the coordinates that the
//! [accessor sink](@ref kwk_dev_accessor_read) receives, counted from 0, and computes no slot.
//!
//! The slicing `operator[]` builds two kinds of views. Without a parametric sink, the view
//! receives the stride of the sliced layout under `kwk::of_stride`, and the slot where the slice
//! starts under `kwk::offset`. The builder moves the pointer of a scalar source by that many
//! elements, and adds the byte step that reaches that slot to the origins of a record source. The
//! [checks](@ref kwk_dev_builder_checks) of `kwk::of_stride` fail on a negative step. With a
//! parametric sink, the member `placed_view` builds the view in four steps:
//!
//! - the sliced layout gives the position where the slice starts, and its shape.
//! - `kwk::slice_stride`, called with the stride 1, gives the step of each slicer in positions of
//!   the sliced collection, and each axis of a [nested extent](@ref kwk_dev_extents_nested) gets
//!   the step 1.
//! - `make_placement` builds the slice placement, which `then` composes with the placement of the
//!   sliced collection when there is one.
//! - the builder receives these values, and no `kwk::offset`:
//!   - the collection, as `kwk::source`.
//!   - the slice shape with its canonical stride.
//!   - the placement, as `kwk::__::placed`.
//!   - for a table slice, a region whose extents are the table shape, as `kwk::__::of_region`.
//!
//! Such views read from the source pointer, and no read uses their stride.
//!
//! Builder functions also read a region, as do `kwk::get<I>` and the function `cell_refs` of
//! `kiwaku/container/cells.hpp`:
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
//! The table `t` is the 2-by-4 AoSoA table of records, and `v` views columns 1 and 2 of `t`.
//! Both collections read at level 4, since `v` copies the region of `t`. `byte_of` returns how
//! many bytes separate a field from the start of the region that `t` reads. `v` reads the bytes
//! that columns 1 and 2 occupy in `t`, as given by the [byte map](@ref kwk_dev_base_space_bytes)
//! formulas for `kwk::order::aosoa`.
//!
//! `m` is a 4-by-4 Morton table, and `s` slices rows 2 to 3 and columns 1 to 2 of `m`. Through
//! its [placement](@ref kwk_dev_base_space_placement), `s` has the element slots 9, 12, 11, and
//! 14, counted in elements from the element that `m` stores at slot 0. The placement of `s`
//! stores four values. The slice `c` is the same slice written with constants, and its placement
//! is empty.
//!
//! @include doc/developer/base_space.cpp
