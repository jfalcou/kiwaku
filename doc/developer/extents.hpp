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
//! A shape gives each axis of a collection an extent, which counts the positions along that axis,
//! and a stride gives each axis a step, which is the difference between the slots of two neighbors
//! along that axis. Slots locate the elements in memory, counted in elements from the element
//! whose coordinates are all 0.
//!
//! A shape whose \f$d\f$ axes have the extents \f$(n_0, \dots, n_{d-1})\f$, counted once
//! [nested entries](@ref kwk_dev_extents_nested) are flattened, defines the box
//! \f$\{0, \dots, n_0 - 1\} \times \dots \times \{0, \dots, n_{d-1} - 1\}\f$ where the
//! [positions](@ref kwk_dev_foundations_containers) range, while a stride
//! \f$(s_0, \dots, s_{d-1})\f$ maps the coordinates \f$(p_k)\f$ that locate each element to a slot
//! through the linear form
//!
//! \f[
//!   \mathrm{slot} = \sum_k p_k\,s_k,
//! \f]
//!
//! which the [affine sink](@ref kwk_dev_accessor_affine) computes inside the accessor. Whether a
//! position is valid depends on the accessor stages that run before the sink, and never on the
//! stride. Shapes and strides together form [layouts](@ref kwk_dev_layout).
//!
//! `kiwaku/utility/layout/shape.hpp` and `stride.hpp` define the classes `kwk::__::shape_t` and
//! `kwk::__::stride_t`, which the aliases `kwk::shape` and `kwk::stride` name, together with their
//! deduction guides and their functions. `kiwaku/utility/numeric` defines the numeric types that
//! extents use, `kiwaku/traits/dimension.hpp` the rules that select how each extent is stored, and
//! `kiwaku/detail/compressed_tuple.hpp` the storage.
//!
//! @section kwk_dev_extents_static Static and run-time extents
//!
//! Static extents are known at compile time and written in the shape type, whereas run-time
//! extents are stored in each object as `kwk::config::size_type`, which defaults to
//! `std::ptrdiff_t`. The library concepts call run-time extents dynamic, hence
//! `kwk::concepts::static_extent` and `kwk::concepts::dynamic_extent`. Strides apply these same
//! rules to their steps.
//!
//! `shape_t<Dims...>` takes one value per entry, constrained by `kwk::concepts::deep_extent`,
//! where each entry denotes either an extent or a nested shape:
//!
//! | Template argument | Entry | Stored type |
//! |-------------------|-------|-------------|
//! | an integer, such as `3` | a static extent | `kwk::constant<3>`, an empty class |
//! | `kwk::_` | a run-time extent | `kwk::config::size_type` |
//! | a shape value, such as `kwk::shape {3_c, 4_c}` | a nested shape | the type of that value |
//!
//! `kwk::as_normalized_dimension_t<N>` computes the stored type from the argument `N` as
//! `decltype(kwk::__::normalize_dimension<N>)`, where `normalize_dimension` names a variable
//! template that is declared and never defined.
//!
//! `kwk::shape<3, 4, kwk::_>` names a shape type through explicit arguments, whereas
//! `kwk::shape {2_c, 3, 4_c}` builds a shape from values. A deduction guide then maps each
//! constructor argument, whose type is `T`, to the template argument `kwk::as_dimension_v<T>`:
//!
//! | Constructor argument | Template argument |
//! |----------------------|-------------------|
//! | a constant: `3_c`, `kwk::fixed<3>`, or a `std::integral_constant` | its `value`, in its `value_type` |
//! | an integer or `kwk::_` | `kwk::_` |
//! | a shape, or another KUMI product type | a value-initialized object of its type |
//!
//! `kwk::shape {2_c, 3}` therefore deduces `kwk::shape<std::uint8_t {2}, kwk::_>`, which writes
//! 2 in the type and stores 3 in the object. `kwk::shape<2, kwk::_>` takes an `int` as first
//! argument, which makes it a distinct type with that same static extent. Because the guide always
//! deduces `value_type` for constants, two shapes deduced from constants with equal values share
//! one type.
//!
//! Both classes declare their guide in two forms, selected by the compiler: under GCC and MinGW
//! the guide takes a pack of arguments, and under other compilers a first argument followed by a
//! pack.
//!
//! @section kwk_dev_extents_constant Constants and wildcard
//!
//! The empty class `kwk::constant<N>` converts `N` to the smallest integer type that contains it,
//! an unsigned one unless `N` is negative. It stores the result in the static member `value`, and
//! names that type `value_type`. `kwk::fixed<N>` names an object whose type is
//! `kwk::constant<N>`, and the literal `3_c` returns `kwk::fixed<N>` where `N` is the
//! `std::uint64_t` computed from the decimal digits.
//!
//! | Value | Type of `value` |
//! |-------|-----------------|
//! | 0 to 255 | `std::uint8_t` |
//! | 256 to 65535 | `std::uint16_t` |
//! | 65536 to \f$2^{32} - 1\f$ | `std::uint32_t` |
//! | above | `std::uint64_t` |
//! | -128 to -1 | `std::int8_t` |
//! | -32768 to -129 | `std::int16_t` |
//! | \f$-2^{31}\f$ to -32769 | `std::int32_t` |
//! | below | `std::int64_t` |
//!
//! Constants convert implicitly to `value_type`, `operator()` returns that same value, and
//! `operator<<` prints it between single quotes, as in `'5'`.
//!
//! Between two constants, the operators `+`, `-`, `*`, `/`, and `%` convert each operand to
//! `std::ptrdiff_t`, compute in that type, and return the constant that matches the result, whose
//! type therefore depends on the value alone:
//!
//! | Expression | Value | Type of `value` |
//! |------------|-------|-----------------|
//! | `10_c + 20_c` | 30 | `std::uint8_t` |
//! | `200_c + 100_c` | 300 | `std::uint16_t` |
//! | `10_c - 20_c` | -10 | `std::int8_t` |
//! | `1000_c * 1000_c` | 1000000 | `std::uint32_t` |
//!
//! Unary `-` computes in `std::ptrdiff_t` too: `-1_c` applies it to `1_c` and returns the
//! constant -1, whose `value` is a `std::int8_t`.
//!
//! A `static_assert` refuses operands outside the `std::ptrdiff_t` range, such as the first
//! operand in `18446744073709551615_c + 1_c`. `==` and `<=>` compare two constants through
//! `std::cmp_equal`, `std::cmp_less`, and `std::cmp_greater`, so `-1_c` compares less than every
//! unsigned constant.
//!
//! Operators never mix constants with integers: `2_c * n` converts the constant to `value_type`
//! and returns a run-time integer.
//!
//! `kwk::_` names the object that the library declares with the empty class `kwk::wildcard_t` as
//! type. It stands for a run-time extent when used as template argument, and leaves an extent at
//! the default value when used as constructor argument, but shapes never store it. Wildcards
//! compare equal to each other and different from any other value.
//!
//! @section kwk_dev_extents_storage Storage of the extents
//!
//! Shapes derive from `kwk::__::compressed_tuple<Ts...>`, where `Ts...` lists the stored types
//! computed for their entries. `kwk::__::as_sequence_t<Dims...>` computes this base class, which
//! each shape names `storage_type` and returns from `self()`.
//!
//! `compressed_tuple<Ts...>` declares one entry per type in `Ts...` and stores only those entries
//! whose type is non-empty. It derives from `parent`, a `kumi::tuple` that keeps the non-empty
//! types from `Ts...` in order, or the empty class `kwk::__::empty_product<Ts...>` when every type
//! is empty. The static member `mapping` records one integer per entry: either the index where
//! `parent` stores that entry, or -1 when the entry type is empty.
//!
//! `kwk::shape {4, 3_c, 5}` stores two `size_type` values, which take 16 bytes with the default
//! configuration on a 64-bit platform:
//!
//! ```{.unparsed}
//!  kwk::shape {4, 3_c, 5}       of type  kwk::shape<kwk::_, std::uint8_t {3}, kwk::_>
//!
//!  entry                  0            1                                  2
//!
//!  in the type    Ts      size_type    kwk::constant<std::uint8_t {3}>    size_type
//!                 mapping 0            -1                                 1
//!                         |                                               |
//!  in the object  parent  [ 4 ]                                           [ 5 ]
//!                         kumi::tuple<size_type, size_type>, 16 bytes
//! ```
//!
//! Applied to a `compressed_tuple`, `get<I>` returns a reference into `parent` for stored entries
//! and a value-initialized object otherwise, whose type is the entry type. Applied to a shape,
//! `get<I>` returns:
//!
//! - a `kwk::constant` by value for a static extent.
//! - a reference to the `size_type` for a run-time extent.
//! - the nested shape for a nested entry.
//! - `kwk::fixed<1>` when `I >= ndim`, where strides return `kwk::fixed<0>`.
//!
//! `sizeof` applied to a shape returns how many bytes the run-time extents occupy, or 1 when
//! every extent is static. With an 8-byte `size_type`:
//!
//! | Shape | Run-time extents | `sizeof` |
//! |-------|------------------|----------|
//! | `kwk::shape<7, 5, 3>` | 0 | 1 |
//! | `kwk::shape<kwk::_, 7>` | 1 | 8 |
//! | `kwk::shape<7, kwk::_, 5>` | 1 | 8 |
//! | `kwk::shape<kwk::_, kwk::_, kwk::_, kwk::_>` | 4 | 32 |
//! | `kwk::shape {2_c, kwk::shape {3, 4_c}}` | 1 | 8 |
//!
//! Shapes and strides also derive from the empty class `kwk::__::self_property`. Both are declared
//! with `KIWAKU_STRUCT_ABI`, which expands to `__declspec(empty_bases)` under MSVC and clang-cl,
//! where two empty base classes otherwise take storage.
//!
//! Fully static shapes contain only static extents at every nesting depth, and fully dynamic
//! shapes contain only run-time extents. `kwk::concepts::fully_static<T>` and
//! `kwk::concepts::fully_dynamic<T>` are true for such shape types, and both are true when the
//! shape is without entry.
//!
//! @section kwk_dev_extents_construction Construction of a shape
//!
//! | Constructor | Arguments | Result |
//! |-------------|-----------|--------|
//! | default | none | every run-time extent is 0 |
//! | full | one per entry | each entry receives its argument |
//! | partial | fewer than the entries | the first entries receive the arguments, and every run-time extent after them is 0 |
//!
//! The full constructor is constrained by `storage_type::follow_mapping`, which accepts or refuses
//! each argument depending on which entry receives it:
//!
//! | Entry | Accepted argument | Value of the entry |
//! |-------|-------------------|--------------------|
//! | static extent | `kwk::_` | the extent of the type |
//! | static extent | a constant of the same value | the extent of the type |
//! | static extent | a fully static shape | the extent of the type, without a comparison |
//! | run-time extent | an integer or a constant | the argument, converted to `size_type` |
//! | run-time extent | `kwk::_` | 0 |
//! | fully static nested shape | `kwk::_` or a fully static shape | the extents of the type |
//! | nested shape with a run-time extent | a shape of the same type | the argument |
//!
//! `kwk::shape<kwk::_, 7> {67, kwk::_}` therefore builds the extents 67 and 7, whereas
//! `kwk::shape<3> {4}` and `kwk::shape<3> {5_c}` do not compile.
//! `kwk::shape<3> {kwk::shape<5> {}}` compiles and keeps 3 as extent.
//!
//! The partial constructor is not constrained this way: `kwk::shape<kwk::_, 7> {67}` builds the
//! extents 67 and 7, and `kwk::shape<kwk::_, kwk::_> {5}` builds 5 and 0.
//!
//! Three checks apply to extent values:
//!
//! - a `static_assert` inside the class refuses static extents that are negative or outside the
//!   `size_type` range, so `kwk::shape {4_c, -1_c}` does not compile.
//! - a `KIWAKU_ASSUME` inside `compressed_tuple` checks that integers given to run-time extents
//!   fit in `size_type`.
//! - when `size_type` is signed, a `KIWAKU_ASSUME` inside both constructors checks that every
//!   run-time extent is non-negative, and nested shapes run this check when they are constructed.
//!
//! `KIWAKU_ASSUME` evaluates nothing when `NDEBUG` is defined. Extents equal to 0 are valid:
//! `kwk::shape {0, 3}` builds a shape without position.
//!
//! Strides provide only the default and the full constructor, and they never check whether steps
//! are negative: `kwk::stride {-1_c, 3_c}` is valid.
//!
//! @section kwk_dev_extents_nested Nested and flat shapes
//!
//! Shapes accept other shapes as entries. Replacing each nested shape by the entries it contains,
//! recursively and in order, yields the flat extents, which `kumi::flatten_all` computes. Each
//! flat extent corresponds to one axis in the collection, and flat shapes are those without
//! nested entries.
//!
//! ```{.unparsed}
//!  kwk::shape {2_c, kwk::shape {3_c, 4_c}}
//!
//!  entries         2    ( 3    4 )        ndim      = 2
//!  flat extents    2      3    4          flat_ndim = 3
//!                                         size()    = 2 * 3 * 4 = 24
//! ```
//!
//! | Member | Value |
//! |--------|-------|
//! | `ndim` | the number of entries |
//! | `flat_ndim` | the number of flat extents |
//! | `size()` | the number of positions, 1 for a shape without entry |
//!
//! When \f$e_0, \dots, e_{M-1}\f$ denote the flat extents,
//!
//! \f[
//!   \mathrm{size} = \prod_{i=0}^{M-1} e_i.
//! \f]
//!
//! `kwk::shape<kwk::_, 7> {67, kwk::_}.size()` returns \f$67 \cdot 7 = 469\f$, and a shape that
//! nests \f$(2, 3)\f$ and \f$(4, 5)\f$ returns \f$2 \cdot 3 \cdot 4 \cdot 5 = 120\f$. Because
//! `size()` multiplies in `size_type`, `kwk::shape {4194304_c, 2048_c}.size()` returns
//! \f$2^{22} \cdot 2^{11} = 8589934592\f$.
//!
//! `kwk::empty_domain(s)` returns true when `s` contains a flat extent equal to 0. It tests
//! extents one by one, since the product that `size()` computes can overflow even when every
//! extent differs from 0.
//!
//! Nesting changes neither how many axes nor how many positions a shape describes. It groups
//! axes, and `kwk::__::block_levels` returns how many elements each group contains. From these
//! counts and from the stride, the [base space](@ref kwk_dev_base_space) computes the block levels
//! of a region when collections contain records.
//!
//! @section kwk_dev_extents_compare Comparison and assignment
//!
//! `==` between two shapes returns false when `ndim` differs. Otherwise it compares entries rank
//! by rank: extents by value, nested shapes through that same operator. Between two strides, `==`
//! compares flat steps, and returns false when the two strides contain different numbers of them.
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
//! Strides compare flat because nested and flat strides with equal steps map identical coordinates
//! to identical slots.
//!
//! Copy assignment assigns a shape from another shape whose type is identical.
//!
//! @section kwk_dev_extents_stride Stride and cosize
//!
//! `stride_t<D...>` follows `shape_t` for template parameters, storage, and deduction: static
//! steps become `kwk::constant` types, run-time steps are stored as `size_type`, and entries can
//! be nested strides. Strides declare `ndim` but neither `flat_ndim` nor `size()`.
//!
//! `stride.cosize(shape)` returns one plus the slot where the last element is stored. When
//! \f$e_i\f$ denote the flat extents and \f$s_i\f$ the flat steps,
//!
//! \f[
//!   \mathrm{cosize} = 1 + \sum_i (e_i - 1)\,s_i,
//! \f]
//!
//! and `cosize` returns 0 when any extent is 0. Each term \f$(e_i - 1)\,s_i\f$ is the difference
//! between the slots of the last element and of the first one along axis \f$i\f$.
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
//! \f$\mathrm{cosize} - 1\f$. The [builder](@ref kwk_dev_builder) refuses a negative step in
//! `kwk::of_stride`.
//!
//! `cosize` converts both factors in each term to `kwk::config::position_type`, which defaults to
//! `std::size_t`, then converts the sum to `size_type`. The unsigned sum equals the signed one
//! modulo \f$2^{64}\f$ with the default configuration, so negative steps produce the value of the
//! formula whenever it fits in `size_type`.
//!
//! @section kwk_dev_extents_order Stride of a storage order
//!
//! `kwk::to_stride(shape, order)` returns the stride that assigns consecutive slots to every
//! element, with axes ordered according to a [storage order](@ref kwk_dev_layout). From `order`,
//! this function reads only the type of `desc`, the dimension mapping: an empty callable
//! \f$g(p, N)\f$ that returns which axis ranks \f$p\f$ among \f$N\f$ axes. Rank 0 designates the
//! slowest axis and rank \f$N - 1\f$ the fastest one, whose step equals 1.
//!
//! When \f$e_0, \dots, e_{N-1}\f$ denote the flat extents, `to_stride` computes these steps:
//!
//! | Mapping | \f$g(p, N)\f$ | Step |
//! |---------|---------------|------|
//! | row-major | \f$p\f$ | \f$s_i = \prod_{j > i} e_j\f$ |
//! | column-major | \f$N - 1 - p\f$ | \f$s_i = \prod_{j < i} e_j\f$ |
//! | another permutation | \f$g(p, N)\f$ | \f$s_{g(p)} = \prod_{q > p} e_{g(q)}\f$ |
//!
//! | Shape | Mapping | Stride |
//! |-------|---------|--------|
//! | \f$(9, 7, 3)\f$ | row-major | \f$(7 \cdot 3,\, 3,\, 1) = (21, 3, 1)\f$ |
//! | \f$(9, 7, 3)\f$ | column-major | \f$(1,\, 9,\, 9 \cdot 7) = (1, 9, 63)\f$ |
//! | \f$(2, 3, 5)\f$ | \f$g(p, N) = (p + 1) \bmod N\f$ | \f$(1, 10, 2)\f$ |
//!
//! In the last row, the mapping orders the axes as 1, 2, and 0 from slowest to fastest:
//! \f$s_1 = e_2\,e_0 = 10\f$, \f$s_2 = e_0 = 2\f$, and \f$s_0 = 1\f$.
//!
//! For the shape \f$(2, 3)\f$, the row-major and column-major mappings place each element
//! \f$(i, j)\f$ as follows:
//!
//! ```{.unparsed}
//!  row-major        stride (3, 1)        slot = 3 i + j
//!
//!    slot        0       1       2       3       4       5
//!    element   (0,0)   (0,1)   (0,2)   (1,0)   (1,1)   (1,2)
//!
//!  column-major     stride (1, 2)        slot = i + 2 j
//!
//!    slot        0       1       2       3       4       5
//!    element   (0,0)   (1,0)   (0,1)   (1,1)   (0,2)   (1,2)
//! ```
//!
//! `to_stride` computes row-major steps with `kumi::exclusive_scan_right`, which multiplies flat
//! extents starting from `kwk::fixed<1>`, and column-major steps with `kumi::exclusive_scan_left`
//! from that same value. For any other mapping, it reorders flat extents by \f$g\f$, scans them
//! from the right, then reorders the resulting steps by the inverse permutation, which
//! `kwk::__::slot_of` computes. Mappings that are not permutations fail a `static_assert` inside
//! `kumi::reorder`.
//!
//! Every product follows the arithmetic defined for constants: steps are static when they multiply
//! only static extents, and run-time integers otherwise. The fastest axis always receives the
//! static step 1.
//!
//! After computing flat steps, `to_stride` nests them like the shape through
//! `kwk::__::layout_cast<Target>(t)`. This function builds the type that arranges the entries from
//! `t` with the nesting found in `Target`, checks through a `static_assert` that this type and `t`
//! have equal sizes, and returns `t` converted to it by `std::bit_cast`.
//!
//! For the 2 by 3 by 4 shape, `to_stride` returns \f$(12, 4, 1)\f$ in row-major order and
//! \f$(1, 2, 6)\f$ in column-major order, and both strides yield 24 as cosize. `mixed` stores a
//! run-time first extent, which row-major steps never multiply: `to_stride` therefore returns a
//! fully static row-major stride, whereas the column-major stride contains two run-time steps,
//! printed without quotes. `nested` receives a stride nested like itself. Over the first shape,
//! the stride \f$(24, 8, 2)\f$ yields 47 as cosize.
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
//! | `kwk::reshape(s, slicers...)` | the shape of a [slice](@ref kwk_dev_layout) of `s`, one slicer per entry, given as arguments or as a single `kumi::tuple` |
//! | `kwk::restride(st, slicers...)` | the stride of that slice, each step multiplied by the step of its slicer, given in either form too |
//! | `4_D` | a shape of 4 run-time extents, each 0 |
//!
//! `squeeze` selects which entries to remove from template arguments alone, so run-time extents
//! equal to 1 remain: `kwk::squeeze(kwk::shape {3, 1_c, 3})` equals `kwk::shape {3, 3}`, whereas
//! `kwk::squeeze(kwk::shape {3, 1, 3})` does not.
//! `kwk::equivalent(kwk::shape {3, 4}, kwk::shape {3, 1_c, 4})` returns true. `squeeze` and
//! `equivalent` accept only flat shapes.
//!
//! `as_shape` rebuilds its argument entry by entry, and returns unchanged a shape whose last entry
//! is a nested shape that itself ends with a nested shape. Because the options
//! `kwk::of_shape = t` and `kwk::of_stride = t` call `as_shape` and `as_stride`, they accept any
//! KUMI product type made from extents.
//!
//! @section kwk_dev_extents_ratio Ratio and extremum
//!
//! `kwk::ratio<N, D>` represents rational numbers whose numerator and denominator are integers or
//! constants, both stored in a `kwk::__::compressed_tuple<N, D>`: `sizeof(kwk::ratio {1, 2})`
//! equals `2 * sizeof(int)`, whereas `kwk::ratio {1_c, 2_c}` is an empty object. When
//! \f$r = n_1 / d_1\f$, \f$o = n_2 / d_2\f$, and \f$v\f$ denotes an integer:
//!
//! | Expression | Result |
//! |------------|--------|
//! | `r + o` | \f$(n_1 d_2 + n_2 d_1) / (d_1 d_2)\f$ |
//! | `r - o` | \f$(n_1 d_2 - n_2 d_1) / (d_1 d_2)\f$ |
//! | `r * o` | \f$(n_1 n_2) / (d_1 d_2)\f$ |
//! | `r / o` | \f$(n_1 d_2) / (d_1 n_2)\f$ |
//! | `r + v`, `r - v` | \f$(n_1 \pm v\,d_1) / d_1\f$ |
//! | `v - r` | \f$(v\,d_1 - n_1) / d_1\f$ |
//! | `r * v`, `r / v` | \f$(n_1 v) / d_1\f$, \f$n_1 / (d_1 v)\f$ |
//! | `r == o` | \f$n_1 d_2 = d_1 n_2\f$ |
//! | `r <=> o` | the order of \f$n_1 d_2\f$ and \f$d_1 n_2\f$ |
//!
//! Results are never reduced: `kwk::ratio {1, 2} - kwk::ratio {1, 4}` returns 2 as numerator and 8
//! as denominator, which compares equal to `kwk::ratio {1, 4}`. `==` compares two ratios as
//! rational numbers when no denominator is 0, and `<=>` orders them when both denominators are
//! positive. Explicit conversions to integer types return the quotient of the integer division
//! of C++, which truncates toward zero, whereas conversions to floating types divide both values
//! after converting them.
//!
//! `kwk::extremum<Offset, Ratio>` applies an affine function to an extent \f$n\f$,
//!
//! \f[
//!   f(n) = \frac{n \cdot \mathrm{factor} + \mathrm{offset}}{\mathrm{divisor}},
//! \f]
//!
//! where a `kwk::ratio` provides the factor as numerator and the divisor as denominator.
//! `operator()` evaluates this quotient with a single integer division of C++, which truncates
//! toward zero. Extrema store both offset and ratio in a `compressed_tuple`. `kwk::end` computes
//! \f$f(n) = n\f$ and `kwk::begin` computes \f$f(n) = 0\f$ from constants only, so both are empty
//! objects.
//!
//! | Expression | Offset | Ratio |
//! |------------|--------|-------|
//! | `e + v` | \f$\mathrm{offset} + v \cdot \mathrm{divisor}\f$ | unchanged |
//! | `e - v` | \f$\mathrm{offset} - v \cdot \mathrm{divisor}\f$ | unchanged |
//! | `v - e` | \f$v \cdot \mathrm{divisor} - \mathrm{offset}\f$ | negated |
//! | `e * v` | \f$\mathrm{offset} \cdot v\f$ | multiplied by \f$v\f$ |
//! | `e / v` | unchanged | divided by \f$v\f$ |
//!
//! `(kwk::end - 1)(5)` returns 4, `(kwk::end / 2)(5)` returns 2, and `((kwk::end + 10) * 2)(10)`
//! returns 40, with 20 as offset and 2 as factor. `+` and `-` first convert unsigned operands to
//! signed integers, so `(kwk::end - 3u).offset()` returns -3.
//!
//! These operators change the offset and the ratio, and none of them divides. With 2 as factor
//! and 2 as divisor, `((kwk::end / 2) * 2)(5)` therefore returns 5, whereas dividing 5 by 2
//! before multiplying by 2 gives 4.
//!
//! Extrema can be bounds for [slicers](@ref kwk_dev_layout): `kwk::__::bound_at` resolves such a
//! bound with the extent found along the sliced axis, and rounds the quotient toward
//! \f$-\infty\f$ where `operator()` truncates it.
//!
//! @section kwk_dev_extents_users Builders and readers of a shape
//!
//! Shapes passed to factories are their own option: `kwk::shape {2_c, 3_c}` and
//! `kwk::of_shape = kumi::tuple {2_c, 3_c}` put identical shapes in the bag, where the
//! [builder](@ref kwk_dev_builder) reads them. When `kwk::of_stride` is absent, the builder calls
//! `to_stride` with that shape and the storage order found in the bag.
//!
//! [Layouts](@ref kwk_dev_layout) derive from both classes: their `ndim` equals the `flat_ndim`
//! that the shape declares, and their `cosize()` returns `stride().cosize(shape())`.
//!
//! The builder reads three properties from shapes and strides:
//!
//! - the cosize, from which `kwk::region_bytes` computes how many bytes a region takes:
//!   `cosize * sizeof(Kind)` when the kind is not a record.
//! - `kwk::concepts::fully_static` for both. Fully static shapes and strides are stateless, so
//!   the region size is computed at compile time from value-initialized objects, and
//!   `make_storage` then selects the [storage](@ref kwk_dev_storage) for tables by comparing that
//!   size to `kwk::config::stack_limit()`.
//! - `kwk::empty_domain(shape)`, which returns true for collections without position.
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
//! which extents are static and which are run-time.
//!
//! `kwk::concepts::shape` accepts product types that declare `ndim` and `size()` without `cosize`,
//! whereas `kwk::concepts::stride` accepts product types that declare `ndim` and `cosize`.
