//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#error This file is for documentation only - DO NOT INCLUDE

//! @page kwk_dev_accessor Accessor
//!
//! Accessors map the position given to `operator[]` to a slot. A slot is the offset of an element
//! in memory, counted in elements from 0. Accessors are objects of type `kwk::pipeline`, whose
//! stages run from left to right.
//!
//! A position is a tuple with one coordinate per axis of the shape. Each axis of a nested extent
//! takes one coordinate, so a collection of shape \f$(2, (3, 4))\f$ takes three coordinates.
//! Callers may give real coordinates and count them from a base index other than 0, and these
//! coordinates may lie outside the extents. The stages before the last one turn such positions
//! into integral coordinates that designate an element, counted from 0. The last stage computes
//! the slot from these coordinates and is called the sink.
//!
//! @htmlinclude[block] developer/accessor-stages.svg
//!
//! Associative collections resolve keys with a finder. A finder is a separate component that
//! replaces the chain. Both paths return a slot, and no stage reads memory: the
//! [collection](@ref kwk_dev_collection) then reads the element at that slot, or calls the
//! generator with it.
//!
//! `kiwaku/utility/accessor` contains the headers:
//!
//! - `pipeline.hpp` defines the class.
//! - `quantizers.hpp` and `space.hpp` define the continuous stages.
//! - the folder `boundaries` contains the boundary rules.
//! - the folder `traversal` contains the sinks.
//! - `associative.hpp` defines the finder.
//!
//! `kiwaku/settings/accessor.hpp` and `kiwaku/settings/base_index.hpp` define the options that
//! select stages.
//!
//! @section kwk_dev_accessor_chain Chain of stages
//!
//! | Stage | Option | Objects of the library | Result |
//! |-------|--------|------------------------|--------|
//! | continuous | `kwk::continuous` | `kwk::floor`, `kwk::ceil`, `kwk::round`, `kwk::nearest`, or a callable | integral coordinates |
//! | base | `kwk::base_index` | `kwk::c_index`, `kwk::fortran_index`, an integer, a constant, or a `kumi::tuple` of them | coordinates counted from 0 |
//! | boundary | `kwk::boundary` | `kwk::clamp`, `kwk::wrap`, `kwk::mirror`, `kwk::extend`, or `kwk::halo` over a rule | coordinates of an element |
//! | sink | `kwk::traversal` | `kwk::affine`, `kwk::morton`, or `kwk::hilbert` | the slot |
//!
//! `kwk::__::make_view_accessor` assembles the chain of a collection from these options, and
//! `kwk::__::operator|` composes a chain without the [builder](@ref kwk_dev_builder). A
//! collection built over another collection takes the chain of its source through the option
//! `kwk::__::accessor`.
//!
//! Over a shape of 3 by 4 with the row-major stride \f$(4, 1)\f$, the chain
//! `kwk::floor | kwk::clamp | kwk::affine` resolves the position \f$(1.7, 9.2)\f$ in three steps.
//! `kwk::floor` gives \f$(1, 9)\f$, `kwk::clamp` gives \f$(1, 3)\f$, and the sink gives the slot
//! \f$1 \cdot 4 + 3 = 7\f$. On a table of 4 elements built with `kwk::fortran_index` and
//! `kwk::wrap`, the index 5 becomes the coordinate 4 after the base, then 0 after the boundary.
//!
//! @include doc/developer/accessor.cpp
//!
//! @section kwk_dev_accessor_members Pipeline members
//!
//! `c->accessor()` returns the pipeline of a collection `c`. The collection calls
//! `kwk::pipeline::resolve` for the slot of a position. A table that stores its records in blocks
//! and a slice read along a curve call `kwk::pipeline::locate`, which returns the coordinates of an
//! element. `c->indexes(d)` calls `kwk::pipeline::indexes`, which returns the positions along the
//! axis `d` in the window that `kwk::pipeline::domain` returns. The static members `continuous` and
//! `parametric_sink` appear in the constraints of `operator[]` and of the collection's slicing.
//!
//! @section kwk_dev_accessor_storage Stage storage
//!
//! Library stages are empty, with four exceptions. `kwk::__::base_t` and `kwk::extend_t` are not
//! empty when their value is known at run time, which their template argument `kwk::_` marks.
//! `kwk::halo` and `kwk::continuous` are not empty when their callable stores a state. A
//! `kwk::pipeline` of empty stages is an empty class.
//!
//! @section kwk_dev_accessor_contract Stage contract
//!
//! Stages before the sink are called as `stage(position, shape)` on a `const` object. They return
//! a position with integral coordinates, nested like the position they received, and library
//! stages return coordinates of type `kwk::config::index_type`. Every stage receives the shape
//! that was given to `resolve`.
//!
//! Sinks are called as `sink(coordinates, stride)` and return the slot, whereas parametric sinks
//! are called as `sink(coordinates, shape)`.
//!
//! Specializing one of the variable templates of `kiwaku/traits/stage_traits.hpp` to `true` for a
//! type gives the type its role in the pipeline. Each of these templates is `false` by default:
//!
//! | Trait | Role | Effect in the pipeline |
//! |-------|------|------------------------|
//! | `kwk::is_continuous_v` | continuous stage | must be first, and makes the chain accept a floating position |
//! | `kwk::is_restriction_v` | boundary that maps into the extents | its `domain` is the box of the chain |
//! | `kwk::is_extension_v` | boundary that widens the extents | its `domain` is the box of the chain |
//! | `kwk::is_traversal_v` | sink | must be last, and receives the stride |
//! | `kwk::is_parametric_v` | parametric sink | receives the shape in place of the stride |
//!
//! @section kwk_dev_accessor_continuous Continuous stage
//!
//! Continuous stages map each real coordinate \f$x\f$ to an integer. The four quantizers of
//! `quantizers.hpp` are empty classes. They return integral coordinates unchanged, and they use no
//! function of `<cmath>`, so they are `constexpr`:
//!
//! | Object | Result for a real \f$x\f$ | 2.5 | -2.5 |
//! |--------|---------------------------|-----|------|
//! | `kwk::floor` | \f$\lfloor x \rfloor\f$ | 2 | -3 |
//! | `kwk::ceil` | \f$\lceil x \rceil\f$ | 3 | -2 |
//! | `kwk::round` | the nearest integer, a tie away from zero | 3 | -3 |
//! | `kwk::nearest` | the nearest integer, a tie to the even one | 2 | -2 |
//!
//! `kwk::continuous` wraps any other callable in a `kwk::__::continuous_t`.
//!
//! Quantizers do not keep coordinates inside the extents. Over an extent of 4, `kwk::nearest` maps
//! the coordinate 3.5 to 4, one past the last element: continuous chains need a boundary whenever
//! real coordinates can round out of the extents.
//!
//! @section kwk_dev_accessor_base Base index
//!
//! The base index \f$b_k\f$ of an axis \f$k\f$ is the coordinate that designates its first
//! element: 0 for `kwk::c_index`, 1 for `kwk::fortran_index`. A base index is a
//! `kwk::config::index_type` and can be negative: with `kwk::base_index = -1_c`, the coordinate
//! \f$-1\f$ designates the first element.
//!
//! The option `kwk::base_index` takes one base for every axis, or a `kumi::tuple` with one base per
//! flat axis. Each base is a constant or an integer known at run time. The option value is a
//! `kwk::__::base_t`. The pipeline subtracts the base of each axis from its coordinate
//! \f$p_k\f$, \f$p_k \mapsto p_k - b_k\f$.
//!
//! When the chain only contains a base and the affine sink, with the stride \f$(s_k)\f$, the slot
//! is
//!
//! \f[
//!   \mathrm{slot} = \sum_k (p_k - b_k)\,s_k = \sum_k p_k\,s_k - \sum_k b_k\,s_k,
//! \f]
//!
//! where the last term depends on the bases and the stride alone. With the bases \f$(1, 0)\f$ and
//! the stride \f$(3, 1)\f$, the position \f$(2, 3)\f$ gives
//! \f$2 \cdot 3 + 3 \cdot 1 - (1 \cdot 3 + 0 \cdot 1) = 6\f$.
//!
//! A partial index removes the first axes of a collection, and `kwk::pipeline::inner` gives the
//! inner view the bases of the other axes.
//!
//! Slicer bounds are counted from 0 whatever the base index, whereas indices written beside
//! slicers are positions, to which the base and the boundary apply. The collection calls
//! `kwk::pipeline::locate` on these indices, with each slicer replaced by the base of the slicer's
//! axis. A `KIWAKU_ASSUME` then requires the coordinate of each index to designate an element, so a
//! slice taken with an index in the halo of `kwk::extend` beside a slicer has undefined behavior.
//!
//! @section kwk_dev_accessor_boundary Boundaries
//!
//! Boundaries map each coordinate \f$t\f$ along an axis of extent \f$n\f$ to a coordinate that
//! designates an element. Rules apply axis by axis, and return a position with the same nesting as
//! the position they receive.
//!
//! | Object | Result | Condition |
//! |--------|--------|-----------|
//! | `kwk::clamp` | \f$\min(\max(t, 0),\, n - 1)\f$ | |
//! | `kwk::wrap` | \f$t \bmod n\f$, in \f$[0, n)\f$ | |
//! | `kwk::mirror` | \f$x\f$ if \f$x < n\f$, else \f$P - x\f$, with \f$P = 2(n - 1)\f$ and \f$x = t \bmod P\f$ in \f$[0, P)\f$ | 0 when \f$n = 1\f$ |
//! | `kwk::extend<N>` | \f$\min(\max(t, -N),\, n - 1 + N)\f$ | |
//!
//! Over an extent of 4, the rules give:
//!
//! | \f$t\f$ | -3 | -2 | -1 | 0 | 1 | 2 | 3 | 4 | 5 | 6 | 7 | 8 |
//! |---------|----|----|----|---|---|---|---|---|---|---|---|---|
//! | `kwk::clamp` | 0 | 0 | 0 | 0 | 1 | 2 | 3 | 3 | 3 | 3 | 3 | 3 |
//! | `kwk::wrap` | 1 | 2 | 3 | 0 | 1 | 2 | 3 | 0 | 1 | 2 | 3 | 0 |
//! | `kwk::mirror` | 3 | 2 | 1 | 0 | 1 | 2 | 3 | 2 | 1 | 0 | 1 | 2 |
//! | `kwk::extend<1>` | -1 | -1 | -1 | 0 | 1 | 2 | 3 | 4 | 4 | 4 | 4 | 4 |
//!
//! The first three rules are restrictions: they always return an element of the shape, and a
//! `KIWAKU_ASSUME` in each of them asserts that the axis has at least one element.
//!
//! `kwk::extend<N>` is an extension: it accepts \f$N\f$ more positions on each side of an axis,
//! and the sink turns negative coordinates into slots before the first element. These positions
//! form the halo, whose memory belongs to the caller. Views with a halo are built over a pointer
//! inside a larger buffer:
//!
//! @htmlinclude[block] developer/accessor-halo.svg
//!
//! `kwk::bounds` wraps a rule class in a `kwk::__::boundary_option`. The option `kwk::boundary`
//! takes no other type. `kwk::halo` builds an extension from a function `rule(t, n)`.
//!
//! The member `domain(shape)` of a boundary returns the `kwk::window` of the positions that it
//! accepts, and `kwk::pipeline::domain` moves that window by the base index:
//!
//! | Chain over 5 elements | First position | Length |
//! |-----------------------|----------------|--------|
//! | `kwk::affine` | 0 | 5 |
//! | `kwk::extend<2>` and `kwk::affine` | -2 | 9 |
//! | `kwk::affine` and the base 1 | 1 | 5 |
//! | `kwk::extend<2>`, `kwk::affine`, and the base 1 | -1 | 9 |
//!
//! @section kwk_dev_accessor_affine Affine sink
//!
//! `kwk::affine` is the default sink and an object of `kwk::__::affine_t`. It computes the slot
//! from the coordinates and the stride, modulo \f$2^{64}\f$ with the default configuration.
//! Reading an element multiplies the slot by the element size and adds the product to the
//! pointer, modulo \f$2^{64}\f$ as well. A negative coordinate in a halo or a negative step in the
//! stride therefore gives a slot that designates an address before the pointer.
//!
//! The stride places elements in memory, and whether a position is valid depends only on the
//! stages before the sink.
//!
//! @section kwk_dev_accessor_parametric Parametric sinks
//!
//! Parametric sinks order elements along a space-filling curve. They compute the slot from the
//! coordinates and the shape, and never read the stride.
//!
//! `kwk::morton` interleaves the bits of the coordinates. Each extent is a power of two, and the
//! extents may differ: an axis of extent \f$2^w\f$ gives \f$w\f$ bits. Group \f$t\f$ of the slot
//! contains bit \f$t\f$ of every axis that has more than \f$t\f$ bits, with the last of these
//! axes at the lowest bit. The groups follow one another from bit 0 without a gap. With \f$d\f$
//! axes of the same extent, bit \f$t\f$ of the coordinate \f$p_k\f$ is therefore bit
//! \f$t\,d + (d - 1 - k)\f$ of the slot.
//!
//! In a 2-by-8 table, the position \f$(i, j)\f$ is at slot
//! \f$2\,i_0 + j_0 + 4\,j_1 + 8\,j_2\f$, where \f$j_t\f$ is bit \f$t\f$ of \f$j\f$: the position
//! \f$(1, 5)\f$ is at slot \f$2 + 1 + 8 = 11\f$.
//!
//! `kwk::hilbert` follows the Hilbert curve of a square table, whose two extents are the same
//! power of two \f$n\f$. With row 0 at the top and column 0 on the left, the curve visits the
//! four quadrants of the table in the order top left, bottom left, bottom right, top right. In a
//! bottom quadrant, it is the curve of extent \f$n / 2\f$. In the top left quadrant, it is that
//! curve with rows and columns exchanged, and in the top right quadrant, that curve reflected
//! about the other diagonal. It starts at position \f$(0, 0)\f$ and ends at position
//! \f$(0, n - 1)\f$.
//!
//! Both curves map the positions of a table of \f$N\f$ elements one to one onto the slots 0 to
//! \f$N - 1\f$. The slots of a 4-by-4 table, row by row, are:
//!
//! @htmlinclude[block] developer/accessor-curves.svg
//!
//! Curves are defined over the shape of the table they order, so slices of that table cannot
//! compute slots from their own shape. A slice therefore stores the extents of the table in its
//! [base space](@ref kwk_dev_base_space), and a placement: a first position and a step inside
//! that table. Reading an element of a slice calls `curve(place, extents)` with the position that
//! the element occupies in the table.
//!
//! Six limits apply to collections with a parametric sink, each enforced by a constraint or by a
//! `static_assert`:
//!
//! - partial indices, such as `m[1]` on a two-axis table, are refused.
//! - slices are refused when the elements are records, when a finder addresses them, and when the
//!   table is a temporary.
//! - `kwk::get<I>` is refused.
//! - views built over them with `kwk::offset`, or with another shape and no stride, are refused.
//! - a table cannot be built from a slice, and neither can a view that names a shape with
//!   `kwk::of_shape`.
//! - tables of records cannot be filled from a source.
//!
//! @section kwk_dev_accessor_finder Finder
//!
//! Finders map keys to slots in associative collections. They are components beside the pipeline,
//! selected by the option `kwk::finder`, and never stages: reading a key calls
//! `finder().resolve(key)` and does not call the pipeline.
//!
//! `kwk::associative(keys, fallback)` builds the only finder that the library defines. That finder
//! is a `kwk::__::associative_option` over a `kwk::__::lookup`, and the builder checks it against
//! the collection with `kwk::__::check_finder`.
//!
//! @section kwk_dev_accessor_read Element access
//!
//! Calling `operator[]` with as many indices as axes reads one element through one of five paths.
//! The path is selected at compile time as the first of the five paths whose condition holds for
//! the collection:
//!
//! | Collection | Slot or coordinates | Read |
//! |------------|---------------------|------|
//! | with a generator | `resolve` | the generator called with the slot |
//! | with a finder | `finder().resolve(key)` | the topology at the slot |
//! | with a placement | `locate`, then `curve` at the place of the element in its table | the topology at the slot |
//! | of records in blocks | `locate` | the topology at the coordinates, axis by axis |
//! | any other | `resolve` | the topology at the slot |
//!
//! AoSoA tables take the fourth path. In such a table, the byte step of a field is not a linear
//! function of the slot. The address of a [record](@ref kwk_dev_record_trivialization) is computed
//! from the coordinates and the stride instead, as the sum of one byte step per axis.
//!
//! @section kwk_dev_accessor_extension New stage
//!
//! New continuous stages are callables `(position, shape)` given to `kwk::continuous`.
//!
//! New boundaries are either rules `(t, n)` given to `kwk::halo`, or classes that define
//! `operator()(position, shape)` and `domain(shape)`, and that specialize
//! `kwk::__::is_restriction_leaf_v` or `kwk::__::is_extension_leaf_v`. In the library's own
//! boundary classes, `operator()` applies a rule of this form to each coordinate with
//! `kwk::__::map_zipped`. An object `rule` of a new boundary class is given as
//! `kwk::boundary = kwk::bounds(rule)`.
//!
//! New sinks are classes that define `operator()` and specialize `kwk::is_traversal_v`, given to
//! `kwk::traversal`. Sinks that compute the slot from the shape also specialize
//! `kwk::is_parametric_v`. A sink returns a distinct slot for each position of the shape, and
//! every slot is below the collection's slot count. In a table, that count is
//! `stride.cosize(shape)`.
//!
//! The sink `snake_t` orders a two-axis table row by row, reading odd rows from the last column
//! to the first. A table built over the values 0 to 5 with this sink stores them in slot order,
//! so the second row contains 5, 4, 3.
//!
//! @include doc/developer/stage.cpp
