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
//! Accessors map the position given to `operator[]` to a slot, which ranks an element in memory,
//! counted in elements from 0. They are objects of type `kwk::pipeline<Stages...>`, where stages
//! run from left to right.
//!
//! Positions are tuples of coordinates, one per axis of the shape, where each axis of a nested
//! extent counts: three coordinates index a collection of shape \f$(2, (3, 4))\f$. Callers may
//! give real coordinates and count them from a base index other than 0, and these coordinates may
//! lie outside the extents. The stages before the last one turn such positions into integral
//! coordinates that designate an element, counted from 0. The last stage, called the sink,
//! computes the slot from these coordinates.
//!
//! ```{.unparsed}
//!              continuous        base         boundary           sink
//!  position    real to integer   p - b        into the extents   coordinates to slot
//!  ----------> [ quantizer ] --> [ shift ] -> [ rule ] --------> [ affine or curve ] --> slot
//!
//!  key ------> [ finder ] -------------------------------------------------------------> slot
//! ```
//!
//! Associative collections resolve keys with a finder, a separate component that replaces the
//! chain. Both paths return a slot, and no stage reads memory: the
//! [collection](@ref kwk_dev_collection) then reads the element at that slot, or calls the
//! generator with it.
//!
//! `kiwaku/utility/accessor` contains the headers: `pipeline.hpp` defines the class,
//! `quantizers.hpp` and `space.hpp` define the continuous stages, the folder `boundaries` contains
//! the boundary rules and the folder `traversal` the sinks, and `associative.hpp` defines the
//! finder. `kiwaku/settings/accessor.hpp` and `kiwaku/settings/base_index.hpp` define the options
//! that select stages.
//!
//! @section kwk_dev_accessor_chain Chain of stages
//!
//! | Stage | Option | Objects of the library | Result |
//! |-------|--------|------------------------|--------|
//! | continuous | `kwk::continuous` | `kwk::floor`, `kwk::ceil`, `kwk::round`, `kwk::nearest`, or a callable | integral coordinates |
//! | base | `kwk::base_index` | `kwk::c_index`, `kwk::fortran_index`, or a `kumi::index` | coordinates counted from 0 |
//! | boundary | `kwk::boundary` | `kwk::clamp`, `kwk::wrap`, `kwk::mirror`, `kwk::extend`, or `kwk::halo` over a rule | coordinates of an element |
//! | sink | `kwk::traversal` | `kwk::affine`, `kwk::morton`, or `kwk::hilbert` | the slot |
//!
//! The builder assembles chains from options, in the function `make_view_accessor` of
//! `kiwaku/container/builder.hpp`. Chain types list the continuous stage, the boundary, the sink,
//! then the base, and only the sink is required:
//!
//! ```{.unparsed}
//! kwk::pipeline< [continuous], [boundary], sink, [kwk::__::base_t<n>] >
//! ```
//!
//! Collections built without any of these options use the chain
//! `kwk::pipeline<kwk::__::affine_t>`. Base indices equal to 0 add no `base_t`, so `kwk::c_index`
//! gives the default chain type.
//!
//! Although the base comes last in the type, the pipeline subtracts it earlier: after the
//! continuous stage and before the boundary. Boundaries therefore receive coordinates counted
//! from 0, whatever base index the collection uses.
//!
//! A `static_assert` inside the class refuses three chains:
//!
//! - two continuous stages, or a continuous stage that is not the first one.
//! - two sinks, or a stage after the sink.
//! - two bases, or a base that is not the last element of the type.
//!
//! `operator|` composes two operands, each a stage or a pipeline, into a pipeline without the
//! builder, which unit tests use. It is a function template of `kwk::__` without a constraint,
//! exported to `kwk`, so argument-dependent lookup finds it when one operand is a type of the
//! library. The result keeps the base of the left operand and drops the base of the right one.
//!
//! Views built over a collection reuse the pipeline of that source: over a collection source, the
//! builder refuses the four options of the table above and `kwk::finder`.
//!
//! Over a shape of 3 by 4 with the row-major stride \f$(4, 1)\f$, the chain
//! `kwk::floor | kwk::clamp | kwk::affine` resolves the position \f$(1.7, 9.2)\f$ in three steps.
//! `kwk::floor` gives \f$(1, 9)\f$, `kwk::clamp` gives \f$(1, 3)\f$, and the sink gives the slot
//! \f$1 \cdot 4 + 3 = 7\f$. On a table of 4 elements built with `kwk::fortran_index` and
//! `kwk::wrap`, the index 5 becomes the coordinate 4 after the base, then 0 after the boundary.
//!
//! @include doc/developer/accessor.cpp
//!
//! @section kwk_dev_accessor_members Members of a pipeline
//!
//! | Member | Result |
//! |--------|--------|
//! | `resolve(position, shape, stride)` | the slot of a position |
//! | `locate(position, shape)` | the coordinates the sink receives, after every other stage and the base |
//! | `curve(place, extents)` | the slot of coordinates along the curve of a parametric sink that covers `extents` |
//! | `domain(shape)` | a `kwk::window`, the box of the positions the chain accepts |
//! | `indexes(dim, shape)` | a `kwk::slicer` over the positions of one axis of that box |
//! | `stages()` | the tuple of the stages, the base included |
//! | `base()` | the base of the chain, an empty `kwk::__::base_t<>` when it has none |
//! | `base_origin()` | the base index as an integer, 0 without a base |
//!
//! Four static members describe the chain to the collection:
//!
//! - `continuous` is true when the chain contains a continuous stage. The collection then accepts
//!   floating indices.
//! - `parametric_sink` is true when the sink is a curve, which receives the shape in place of the
//!   stride.
//! - `has_base` is true when the chain contains a base.
//! - `base_foldable` is true when the chain only contains a base and the affine sink.
//!
//! `resolve` and `locate` only accept floating positions on continuous chains. A `static_assert`
//! refuses stages before the sink that return floating coordinates.
//!
//! @section kwk_dev_accessor_storage Storage of the stages
//!
//! Pipelines whose stages are all empty and default constructible are empty classes, which keep
//! the tuple of stages as a `static constexpr` member. As soon as one stage stores a state, the
//! whole tuple becomes a data member.
//!
//! Library stages are empty, with four exceptions: `kwk::__::base_t` and `kwk::extend_t` when
//! their value is known at run time, written `kwk::_`, and `kwk::halo` and `kwk::continuous` when
//! their callable stores a state. `sizeof` returns 1 for a pipeline made of the affine sink and
//! `base_t<1>`, and `sizeof(kwk::config::size_type)` when `base_t<kwk::_>` replaces that base.
//!
//! @section kwk_dev_accessor_contract Contract of a stage
//!
//! Stages before the sink are called as `stage(position, shape)` on a `const` object. They return
//! a position with integral coordinates, nested like the position they received, and the stages
//! of the library return coordinates of type `kwk::config::index_type`. Every stage receives the
//! shape that was given to `resolve`.
//!
//! Sinks are called as `sink(coordinates, stride)` and return the slot, whereas parametric sinks
//! are called as `sink(coordinates, shape)`.
//!
//! Types declare their role by specializing variable templates defined in
//! `kiwaku/traits/stage_traits.hpp`, which are all `false` by default:
//!
//! | Trait | Role | Effect in the pipeline |
//! |-------|------|------------------------|
//! | `kwk::is_continuous_v` | continuous stage | must be first, and makes the chain accept a floating position |
//! | `kwk::is_restriction_v` | boundary that maps into the extents | its `domain` is the box of the chain |
//! | `kwk::is_extension_v` | boundary that widens the extents | its `domain` is the box of the chain |
//! | `kwk::is_traversal_v` | sink | must be last, and receives the stride |
//! | `kwk::is_parametric_v` | parametric sink | receives the shape in place of the stride |
//!
//! `kwk::is_boundary_v` is true for restrictions and extensions. Stages without a role are
//! accepted before the sink: they run where the chain places them, and `domain` skips them. The
//! builder creates no such chain, since `make_view_accessor` reads the four options of the
//! [chain](@ref kwk_dev_accessor_chain) and no other.
//!
//! @section kwk_dev_accessor_continuous Continuous stage
//!
//! Continuous stages map each real coordinate \f$x\f$ to an integer. `quantizers.hpp` defines
//! four quantizers as empty classes. They return integral coordinates unchanged, and compute
//! without calling `<cmath>`, so they are `constexpr`.
//!
//! | Object | Result for a real \f$x\f$ | 2.5 | -2.5 |
//! |--------|---------------------------|-----|------|
//! | `kwk::floor` | \f$\lfloor x \rfloor\f$ | 2 | -3 |
//! | `kwk::ceil` | \f$\lceil x \rceil\f$ | 3 | -2 |
//! | `kwk::round` | the nearest integer, a tie away from zero | 3 | -3 |
//! | `kwk::nearest` | the nearest integer, a tie to the even one | 2 | -2 |
//!
//! `kwk::continuous = f` accepts any callable `f(position, shape)` that returns integral
//! coordinates, and wraps it in a `kwk::__::continuous_t`, for which `kwk::is_continuous_v` is
//! true.
//!
//! Quantizers bound nothing. Over an extent of 4, `kwk::nearest` maps the coordinate 3.5 to 4,
//! one past the last element: continuous chains need a boundary whenever real coordinates can
//! round out of the extents.
//!
//! @section kwk_dev_accessor_base Base index
//!
//! The base index \f$b\f$ is the coordinate that designates the first element along every axis:
//! 0 for `kwk::c_index`, 1 for `kwk::fortran_index`. The pipeline subtracts it from each
//! coordinate, \f$p_k \mapsto p_k - b\f$.
//!
//! Because `kwk::base_index` takes a `kumi::index`, collections store their base as a constant in
//! the pipeline type, which takes no storage. The class `kwk::__::base_t` also accepts a run-time
//! value and one value per axis, which no option produces. Functions that read a base only read
//! the first value and apply it to every axis.
//!
//! When the chain only contains a base and the affine sink, `resolve` runs no stage. With the
//! stride \f$(s_k)\f$, it computes
//!
//! \f[
//!   \mathrm{slot} = \sum_k (p_k - b)\,s_k = \sum_k p_k\,s_k - b \sum_k s_k,
//! \f]
//!
//! where the last term depends on the stride alone. With the base 1 and the stride \f$(3, 1)\f$,
//! the position \f$(2, 3)\f$ gives \f$2 \cdot 3 + 3 \cdot 1 - 1 \cdot (3 + 1) = 5\f$. With any
//! other stage in the chain, the base is subtracted from each coordinate before the boundary.
//!
//! Slicers count their bounds from 0 whatever the base index, whereas indices written beside
//! slicers are positions, to which the base and the boundary apply.
//!
//! @section kwk_dev_accessor_boundary Boundaries
//!
//! Boundaries map each coordinate \f$t\f$ along an axis of extent \f$n\f$ to a coordinate that
//! designates an element. Rules apply axis by axis, and keep positions nested as they were.
//!
//! | Object | Result | Condition |
//! |--------|--------|-----------|
//! | `kwk::clamp` | \f$\min(\max(t, 0),\, n - 1)\f$ | |
//! | `kwk::wrap` | \f$t \bmod n\f$, in \f$[0, n)\f$ | 0 when \f$n = 0\f$ |
//! | `kwk::mirror` | \f$x\f$ if \f$x < n\f$, else \f$P - x\f$, with \f$P = 2(n - 1)\f$ and \f$x = t \bmod P\f$ in \f$[0, P)\f$ | 0 when \f$n \le 1\f$ |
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
//! `kwk::mirror` reflects about the first and the last element without repeating them.
//!
//! The first three rules are restrictions: they always return an element of the shape.
//! `kwk::extend<N>` is an extension: it accepts \f$N\f$ more positions on each side of an axis,
//! and the sink turns negative coordinates into slots before the first element. These positions
//! form the halo, whose memory belongs to the caller. Views with a halo are built over a pointer
//! inside a larger buffer:
//!
//! ```{.unparsed}
//!  buffer         [ h h | e e e e | h h ]        h : halo, e : element
//!  position        -2 -1  0 1 2 3   4 5          kwk::extend<2> over 4 elements
//!                         ^
//!                         pointer given to kwk::source
//! ```
//!
//! `kwk::extend` takes one width for every axis, or one width per axis. `kwk::halo(rule)` builds an
//! extension from a callable `rule(t, n)` that returns the coordinate.
//!
//! The option `kwk::boundary` accepts an object of type `kwk::__::boundary_option<Rule>` and no
//! other. `kwk::bounds(rule)` wraps an object of a rule class in that type, and `kwk::clamp` is
//! `kwk::bounds<kwk::__::clamp_t>()`. `boundaries/window.hpp` defines the wrapper and two traits
//! of a rule class, `kwk::__::is_restriction_leaf_v` and `kwk::__::is_extension_leaf_v`.
//! `kwk::is_restriction_v` and `kwk::is_extension_v` of the wrapper equal the traits of its rule.
//!
//! Boundaries define a member `domain(shape)`, which returns the box of accepted positions as a
//! `kwk::window`: a first position and a length per axis. Restrictions return the box of the
//! shape, and `kwk::extend<N>` returns the box that starts at \f$-N\f$ and spans
//! \f$n + 2N\f$ positions.
//!
//! A `kwk::window` is an aggregate of two members: the tuple `base` is the first position, and
//! the shape of the layout `box` contains the lengths.
//! `kwk::__::identity_window(shape, origin, length)`, defined in `boundaries/window.hpp`, builds
//! one from two callables, which return the first position and the length along an axis from the
//! extent of that axis.
//!
//! Pipelines return the `domain` of their boundary, moved by the base index. `indexes(dim, shape)`
//! returns the range that this box covers along one axis, which `c->indexes(dim)` returns for a
//! collection `c`.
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
//! `kwk::affine` is the default sink. With the coordinates \f$(p_k)\f$ and the stride
//! \f$(s_k)\f$ of the layout, both flattened, it returns
//!
//! \f[
//!   \mathrm{slot} = \sum_k p_k\,s_k.
//! \f]
//!
//! Each factor is converted to `kwk::config::position_type`, the
//! [type of a slot](@ref kwk_dev_rationale_numeric), before the product, so the sum is computed
//! modulo \f$2^{64}\f$ with the default configuration. Negative coordinates inside a halo and
//! negative steps therefore give the slot of the signed computation modulo \f$2^{64}\f$: the slot
//! \f$-k\f$ is the value \f$2^{64} - k\f$, and the read multiplies it by the size of an element
//! and adds it to the pointer modulo \f$2^{64}\f$ as well.
//!
//! The sink reads the stride and never the shape. The stride places elements in memory, and
//! whether a position is valid depends only on the stages before the sink.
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
//! \f$t\,d + (d - 1 - k)\f$ of the slot. In a table of 2 by 8, the position \f$(i, j)\f$ is at
//! slot \f$2\,i_0 + j_0 + 4\,j_1 + 8\,j_2\f$, where \f$j_t\f$ is bit \f$t\f$ of \f$j\f$: the
//! position \f$(1, 5)\f$ is at slot \f$2 + 1 + 8 = 11\f$.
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
//! \f$N - 1\f$. The slots of a table of 4 by 4, row by row, are:
//!
//! ```{.unparsed}
//!   kwk::affine, row-major      kwk::morton                 kwk::hilbert
//!
//!     0   1   2   3               0   1   4   5               0   1  14  15
//!     4   5   6   7               2   3   6   7               3   2  13  12
//!     8   9  10  11               8   9  12  13               4   7   8  11
//!    12  13  14  15              10  11  14  15               5   6   9  10
//! ```
//!
//! Both sinks check the condition on extents with a `KIWAKU_ASSUME`, and check that the largest
//! slot fits in a `std::size_t`. A `static_assert` in `kwk::hilbert` refuses shapes that do not
//! contain exactly two extents. Neither sink checks that coordinates are below the extents.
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
//! - partial indices, such as `m[1]` on a table of rank 2, are refused.
//! - slices are refused when the elements are records, when a finder addresses them, and on a
//!   temporary table.
//! - `kwk::get<I>` is refused.
//! - views built over them with `kwk::offset`, or with another shape and no stride, are refused.
//! - a slice is the source of neither a table nor a view that names a shape with `kwk::of_shape`.
//! - tables of records cannot be filled from a source.
//!
//! @section kwk_dev_accessor_finder Finder
//!
//! Finders map keys to slots in associative collections. They are components beside the pipeline,
//! selected by the option `kwk::finder`, and never stages: reading a key calls
//! `finder().resolve(key)` and does not call the pipeline.
//!
//! `kwk::associative(keys, fallback)` builds the only finder that the library defines, a
//! `kwk::__::lookup<Key, N>`, which stores an array of \f$N\f$ keys and the fallback slot.
//! `resolve` compares the key to each stored key in turn with `==`, and returns the rank of the
//! first equal one, or the fallback when none is equal. Key \f$i\f$ therefore designates the
//! element at slot \f$i\f$. The key is the first index given to `operator[]`, which may be a
//! floating value.
//!
//! The builder checks each `lookup` against the collection: there are at most as many keys as
//! elements, which a `static_assert` checks for static shapes and a `KIWAKU_ASSUME` otherwise, and
//! the fallback is the slot of an element. Views over associative collections keep the finder of
//! their source, and cannot take `kwk::offset`.
//!
//! @section kwk_dev_accessor_read Read of an element
//!
//! Calling `operator[]` with as many indices as axes reads one element, through one of five
//! paths selected at compile time, the first row that applies:
//!
//! | Collection | Slot or coordinates | Read |
//! |------------|---------------------|------|
//! | with a generator | `resolve` | the generator called with the slot |
//! | with a finder | `finder().resolve(key)` | the topology at the slot |
//! | with a placement | `locate`, then `curve` at the place of the element in its table | the topology at the slot |
//! | of records in blocks | `locate` | the topology at the coordinates, axis by axis |
//! | any other | `resolve` | the topology at the slot |
//!
//! AoSoA tables take the fourth path. The byte step of a field is not a linear function of the
//! slot there, and the [record](@ref kwk_dev_record_trivialization) is read from the coordinates
//! and the stride, as the sum of one byte step per axis.
//!
//! @section kwk_dev_accessor_extension New stage
//!
//! New continuous stages are callables `(position, shape)` given to `kwk::continuous`. New
//! boundaries are either rules `(t, n)` given to `kwk::halo`, or classes that define
//! `operator()(position, shape)` and `domain(shape)`, and that specialize
//! `kwk::__::is_restriction_leaf_v` or `kwk::__::is_extension_leaf_v`. An object `rule` of such
//! a class is given as `kwk::boundary = kwk::bounds(rule)`. The rules of the library apply a
//! function `(t, n)` to each coordinate with `kwk::__::map_zipped(position, shape, f)`, defined
//! in `recursion.hpp`, which keeps the nesting of the position.
//!
//! New sinks are classes that define `operator()` and specialize `kwk::is_traversal_v`, given to
//! `kwk::traversal`. Sinks that compute the slot from the shape also specialize
//! `kwk::is_parametric_v`. A sink returns a distinct slot for each position of the shape, below
//! the number of slots of the collection, which is `stride.cosize(shape)` in a table.
//!
//! The sink `snake_t` orders a table of rank 2 row by row, reading odd rows from the last column
//! to the first. A table built over the values 0 to 5 with this sink stores them in slot order,
//! so the second row reads 5, 4, 3.
//!
//! @include doc/developer/stage.cpp
