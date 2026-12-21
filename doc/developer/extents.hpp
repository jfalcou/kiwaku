//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#error This file is for documentation only - DO NOT INCLUDE

//! @page kwk_dev_extents Shape and stride
//!
//! A shape gives each axis of a collection an extent, which counts the positions along that axis.
//! A stride gives each axis a step. Along an axis, the slots of two neighboring elements differ by
//! the step of that axis. Slots locate the elements in memory. Each slot is an offset, counted in
//! elements, from the first element, whose coordinates are all 0.
//!
//! Once its [nested entries](@ref kwk_dev_extents_nested) are flattened, a shape of \f$n\f$ axes
//! has the extents \f$(e_0, \dots, e_{n-1})\f$. These extents define the box
//! \f$\{0, \dots, e_0 - 1\} \times \dots \times \{0, \dots, e_{n-1} - 1\}\f$ over which the
//! [positions](@ref kwk_dev_foundations_containers) range. A stride \f$(s_0, \dots, s_{n-1})\f$
//! maps the coordinates \f$(x_k)\f$ that locate each element to a slot through the linear form
//!
//! \f[
//!   \mathrm{slot} = \sum_k x_k\,s_k,
//! \f]
//!
//! which the [affine sink](@ref kwk_dev_accessor_affine) computes inside the accessor. Whether a
//! position is valid depends on the accessor stages that run before the sink, and never on the
//! stride.
//!
//! Shapes and strides together form [layouts](@ref kwk_dev_layout).
//!
//! `kiwaku/utility/layout/shape.hpp` and `stride.hpp` define the classes `kwk::__::shape_t` and
//! `kwk::__::stride_t` with their deduction guides. The two headers also define the functions on
//! shapes and on strides. The aliases `kwk::shape` and `kwk::stride` name the two classes.
//! `kiwaku/utility/numeric` defines the numeric types that extents use,
//! `kiwaku/traits/dimension.hpp` the rules that select how each extent is stored, and
//! `kiwaku/detail/compressed_tuple.hpp` the storage.
//!
//! @section kwk_dev_extents_static Static and run-time extents
//!
//! Static extents are known at compile time and written in the shape type, whereas run-time
//! extents are stored in each object as `kwk::config::size_type`, which defaults to
//! `std::ptrdiff_t`. A run-time extent is called dynamic in the library concept names.
//! `kwk::concepts::static_extent` is satisfied by the type of a static extent, and
//! `kwk::concepts::dynamic_extent` by the type of a run-time extent. Strides apply these same
//! rules to their steps.
//!
//! @anchor kwk_dev_extents_constant
//! A static extent is stored as a `kwk::constant`. This empty class has its value in its type.
//! The literal `3_c` and the variable `kwk::fixed<3>` build a constant of value 3. The wildcard
//! `kwk::_`, of type `kwk::wildcard_t`, marks a run-time extent.
//!
//! `kwk::shape<3, 4, kwk::_>` names a shape type through explicit arguments, whereas
//! `kwk::shape {2_c, 3, 4_c}` builds a shape from values. `kwk::as_normalized_dimension_t` gives
//! the stored type of a template argument, and the deduction guide of `kwk::__::shape_t` maps each
//! constructor argument to a template argument by `kwk::as_dimension_v`.
//!
//! @anchor kwk_dev_extents_construction
//! A shape is built from one argument per entry or from fewer, and every run-time extent without
//! an argument is 0. Its constructors check the extents they receive.
//!
//! @section kwk_dev_extents_storage Extent storage
//!
//! A shape derives from a `kwk::__::compressed_tuple` whose element types are its entries' stored
//! types. `kwk::__::as_sequence_t` computes this tuple type. The tuple stores the entries of
//! non-empty type alone, so a static extent takes no storage. `kwk::shape {4, 3_c, 5}` stores two
//! `size_type` values, which take 16 bytes with the default configuration on a 64-bit platform:
//!
//! @htmlinclude[block] developer/extents-storage.svg
//!
//! Shapes and strides also derive from the empty class `kwk::__::self_property`. Both are declared
//! with `KIWAKU_STRUCT_ABI`, which expands to `__declspec(empty_bases)` under MSVC and clang-cl,
//! where two empty base classes otherwise take storage.
//!
//! Fully static shapes contain only static extents at every nesting depth, and fully dynamic
//! shapes contain only run-time extents. `kwk::concepts::fully_static<T>` and
//! `kwk::concepts::fully_dynamic<T>` are true for such shape types, and both are true when the
//! shape has no entries.
//!
//! @section kwk_dev_extents_nested Nested and flat shapes
//!
//! Shapes accept other shapes as entries. Replacing each nested shape by the entries it contains,
//! recursively and in order, yields the flat extents, which `kumi::flatten_all` computes. Each
//! flat extent corresponds to one axis in the collection, and flat shapes are those without
//! nested entries.
//!
//! @htmlinclude[block] developer/extents-nested.svg
//!
//! A shape's member `ndim` counts its entries, and its member `flat_ndim` counts its flat extents.
//! Nesting changes neither how many axes nor how many positions a shape describes. It groups axes,
//! and `kwk::__::block_levels` returns how many elements each group contains. From these counts and
//! from the stride, the [base space](@ref kwk_dev_base_space) computes the block levels of a
//! region when collections contain records.
//!
//! @section kwk_dev_extents_compare Comparison and assignment
//!
//! `==` compares two shapes entry by entry, and two strides by their flat steps:
//!
//! | Comparison | Result |
//! |------------|--------|
//! | `kwk::shape {3_c, 5} == kwk::shape {3, 5_c}` | true: a static and a run-time extent of the same value are equal |
//! | `kwk::shape {3, 5} == kwk::shape {5, 3}` | false |
//! | `kwk::shape {3, 5} == kwk::shape {15}` | false |
//! | `kwk::shape {3} == kwk::shape {1, 3}` | false |
//! | `kwk::shape {2_c, kwk::shape {3_c, 4_c}} == kwk::shape {2_c, 3_c, 4_c}` | false: two entries against three |
//! | `kwk::stride {12_c, kwk::stride {4_c, 1_c}} == kwk::stride {12, 4, 1}` | true: the same flat steps |
//!
//! Strides are compared by their flat steps because nested and flat strides with equal steps map
//! identical coordinates to identical slots.
//!
//! @section kwk_dev_extents_stride Stride and cosize
//!
//! Each step of a stride is static or run-time, as an extent is, and a stride can contain nested
//! strides.
//!
//! A stride's member `cosize` takes a shape and returns one plus the slot of the shape's last
//! element. The cosize is therefore \f$1 + \sum_k (e_k - 1)\,s_k\f$. Each term of the sum is the
//! difference between the slots of the last element and of the first one along axis \f$k\f$:
//!
//! | Shape | Stride | Cosize | Size |
//! |-------|--------|--------|------|
//! | \f$(2, 3)\f$ | \f$(3, 1)\f$ | \f$1 + 1 \cdot 3 + 2 \cdot 1 = 6\f$ | 6 |
//! | \f$(2, 3, 4)\f$ | \f$(24, 8, 2)\f$ | \f$1 + 24 + 16 + 6 = 47\f$ | 24 |
//! | \f$(2, 3, 4, 5)\f$ | \f$(3, 1, 5, 1)\f$ | \f$1 + 3 + 2 + 15 + 4 = 25\f$ | 120 |
//! | \f$(2, 3)\f$ | \f$(-1, 3)\f$ | \f$1 - 1 + 6 = 6\f$ | 6 |
//!
//! In the second row, the stride leaves some slots without elements, which makes the cosize exceed
//! the size. In the third row, several elements share one slot, which makes the cosize smaller
//! than the size.
//!
//! When no step is negative, the elements occupy slots between 0 and
//! \f$\mathrm{cosize} - 1\f$. A negative step in `kwk::of_stride` fails a check of the
//! [builder](@ref kwk_dev_builder).
//!
//! @section kwk_dev_extents_order Stride of a storage order
//!
//! `kwk::to_stride(shape, order)` returns the stride that assigns consecutive slots to every
//! element, with axes ordered according to a [storage order](@ref kwk_dev_layout_order). The axis
//! at rank 0 in memory is the slowest, and the axis at rank \f$n - 1\f$ is the fastest axis, whose
//! step equals 1:
//!
//! | Shape | Mapping | Stride |
//! |-------|---------|--------|
//! | \f$(9, 7, 3)\f$ | row-major | \f$(7 \cdot 3,\, 3,\, 1) = (21, 3, 1)\f$ |
//! | \f$(9, 7, 3)\f$ | column-major | \f$(1,\, 9,\, 9 \cdot 7) = (1, 9, 63)\f$ |
//! | \f$(2, 3, 5)\f$ | \f$g(p, n) = (p + 1) \bmod n\f$ | \f$(1, 10, 2)\f$ |
//!
//! In the last row, the mapping \f$g\f$ orders the axes as 1, 2, and 0 from slowest to fastest:
//! \f$s_1 = e_2\,e_0 = 10\f$, \f$s_2 = e_0 = 2\f$, and \f$s_0 = 1\f$.
//!
//! For the shape \f$(2, 3)\f$, the row-major and column-major mappings place each element
//! \f$(i, j)\f$ as follows:
//!
//! @htmlinclude[block] developer/extents-orders.svg
//!
//! For the 2-by-3-by-4 shape, `to_stride` returns \f$(12, 4, 1)\f$ in row-major order and
//! \f$(1, 2, 6)\f$ in column-major order, and both strides have a cosize of 24. `mixed` stores a
//! run-time first extent, and no row-major step has this extent as a factor. `to_stride` therefore
//! returns a fully static row-major stride, whereas the column-major stride contains two run-time
//! steps. In the output, these two steps have no quotes, whereas each static step is between
//! single quotes. For `nested`, `to_stride` returns a stride with the same nesting as the shape.
//!
//! Over the same 2-by-3-by-4 shape, the stride \f$(24, 8, 2)\f$ gives a cosize of 47.
//!
//! @include doc/developer/extents.cpp
//!
//! @section kwk_dev_extents_operations Operations on a shape
//!
//! | Function | Result |
//! |----------|--------|
//! | `kwk::as_shape(t)` | the shape of the values of a KUMI product type `t`, each nested product type as a nested shape |
//! | `kwk::as_stride(t)` | the stride of the values of `t`, by the same rule |
//! | `kwk::squeeze(s)` | `s` without its static extents equal to 1 |
//! | `kwk::equivalent(a, b)` | `kwk::squeeze(a) == kwk::squeeze(b)` |
//! | `kwk::add_rank(s, n)` | `s` followed by the extent `n` |
//! | `kwk::empty_domain(s)` | true when a flat extent of `s` is 0 |
//! | `kwk::reshape(s, slicers...)` | the shape of a [slice](@ref kwk_dev_layout_slice) of `s`, one slicer per entry, given as arguments or as a single `kumi::tuple` |
//! | `kwk::restride(st, slicers...)` | the stride of that slice, each step multiplied by the step of its slicer, given in either form too |
//! | `4_D` | a shape of 4 run-time extents, each 0 |
//!
//! @section kwk_dev_extents_ratio Ratio and extremum
//!
//! `kwk::extremum` applies an affine function to an extent. A `kwk::ratio` is a fraction whose
//! numerator is the function's factor and whose denominator is the function's divisor, each an
//! integer or a constant. `kwk::end` is the extremum of the identity. Extrema are
//! [slicer](@ref kwk_dev_layout_slicer) bounds, and `kwk::__::bound_at` resolves such a bound with
//! the extent of the sliced axis.
//!
//! @section kwk_dev_extents_users Shape builders and readers
//!
//! A shape passed to a factory serves directly as the shape option. `kwk::shape {2_c, 3_c}` and
//! `kwk::of_shape = kumi::tuple {2_c, 3_c}` put identical shapes in the bag, where the
//! [builder](@ref kwk_dev_builder) reads them. When `kwk::of_stride` is absent, the builder calls
//! `to_stride` with that shape and the storage order found in the bag.
//!
//! [Layouts](@ref kwk_dev_layout) derive from both classes, and `kwk::__::layout_t` reads its
//! number of flat axes and its cosize from them.
//!
//! The builder reads three properties from shapes and strides:
//!
//! - the cosize, from which `kwk::region_bytes` computes how many bytes a region takes:
//!   `cosize * sizeof(Kind)` when the kind is not a record.
//! - `kwk::concepts::fully_static` for both. Fully static shapes and strides are stateless, so
//!   the region size is computed at compile time from value-initialized objects, and
//!   `make_storage` then selects the [storage](@ref kwk_dev_storage) for tables by comparing that
//!   size to `kwk::config::stack_limit()`.
//! - `kwk::empty_domain(shape)`, which returns true for collections with no positions.
//!
//! @section kwk_dev_extents_extension New operation on a shape
//!
//! Shapes and strides model KUMI product types: each provides `get<I>`, specializes
//! `std::tuple_size` with `ndim`, and specializes `std::tuple_element` and `kumi::builder`. KUMI
//! algorithms applied to shapes therefore return shapes:
//! `kumi::flatten_all(kwk::shape {2_c, kwk::shape {3_c, 4_c}})` returns
//! `kwk::shape {2_c, 3_c, 4_c}`.
//!
//! New operations either compute extents with KUMI algorithms or build results with
//! `kwk::__::shape_t {...}`, as `squeeze` and `add_rank` do. The deduction guide then deduces
//! which extents are static and which are run-time. A result that is a shape models
//! `kwk::concepts::shape`, and a result that is a stride models `kwk::concepts::stride`.
