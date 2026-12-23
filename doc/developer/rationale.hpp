//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#error This file is for documentation only - DO NOT INCLUDE

//! @page kwk_dev_rationale Rationale
//!
//! Each **KIWAKU** design decision follows from a stated reason, and does not constrain code to
//! which that reason does not apply. Changing any of these decisions changes the public interface
//! and the components that depend on it.
//!
//! @section kwk_dev_rationale_class One class for every collection
//!
//! `kwk::collection<Opts...>` derives from the types of `Opts...`, and tables, views, and
//! generators are specializations of that class template that differ in their pack.
//!
//! The collection is then the only description of itself: nothing else can go out of date when
//! the code changes, and `operator->` reads every component directly.
//!
//! When all of a component's values are constants of its type, the component is an empty base
//! class and occupies no storage. A view of static shape is therefore as large as a pointer.
//!
//! Slices, field views, and views over collections all go through the
//! [builder](@ref kwk_dev_builder), which receives the collection as the bag's source.
//!
//! @section kwk_dev_rationale_order Storage order in the pack
//!
//! The pack ends with the storage order, an empty class whose axis mapping and interleaving are
//! types. `kwk::to_stride` computes the stride when the collection is built, and the
//! [layout](@ref kwk_dev_layout) stores that stride without the order.
//!
//! The order stays in the pack because the builder reads it again when a collection is used as
//! a source. `kwk::to_stride` computes the canonical stride of a view from its shape and from the
//! axis mapping, and the bundle type depends on the interleaving. Views therefore keep the
//! storage order of the collection they read, and a view that names any other order does not
//! compile.
//!
//! @section kwk_dev_rationale_domain One index domain for record fields
//!
//! All of a record's leaves share the collection's shape and stride. Both are measured in
//! elements. Byte offsets are computed separately. A [fiber](@ref kwk_dev_record_fiber) stores the
//! leaf type and the byte where the values start, and the byte step between two elements comes
//! from the [region](@ref kwk_dev_base_space).
//!
//! Since the accessor and the slicers compute on elements, they run unchanged on scalars and on
//! records. `kwk::get<I>` returns a scalar collection that keeps the shape of the record
//! collection it reads.
//!
//! @section kwk_dev_rationale_soa Structure of arrays by default
//!
//! `kwk::order::row_major` is the default storage order, and its interleaving is `kwk::soa`. The
//! values of each leaf are then contiguous in the region. The bundle stores one fiber per
//! flattened leaf, including the leaves of nested records. `kwk::order::aos` and
//! `kwk::order::aosoa` select the two other interleavings.
//!
//! Loops over a field of an SoA table then read contiguous memory, and the field views of such
//! tables keep the canonical stride. In an array of structures, records are laid out as C++
//! structures with the fields in the order of the record, padding of nested records included,
//! so that views can read existing arrays of such structures.
//!
//! @section kwk_dev_rationale_region Block levels in the region
//!
//! Block levels belong to the region of a table of records. That region is the
//! [base space](@ref kwk_dev_base_space), and each layout over it describes one way to read it.
//! Views over part of the region keep the table's block levels, whatever shape and stride they are
//! given. A view whose axis runs from one block to the next breaks a builder precondition.
//!
//! An element's memory location depends on the blocks of the table that allocated the region,
//! and slicing changes the shape and the stride without moving any byte. Curves follow the
//! same rule: an element's slot is computed from its position in the whole table. A slice of
//! such a table stores the table's extents in its region. It also stores a
//! [placement](@ref kwk_dev_base_space_placement), which maps the slice coordinates to the table
//! coordinates.
//!
//! @section kwk_dev_rationale_pipeline Accessor as a pipeline of stages
//!
//! `kwk::pipeline<Stages...>` maps positions to slots through an ordered chain of stages that
//! `operator|` composes. Each stage is a class with a call operator, and the pipeline neither
//! reads nor writes memory.
//!
//! Boundaries, quantizers, and traversals are then option values and not variants of the
//! collection class. Adding one means writing a class that follows the
//! [stage contract](@ref kwk_dev_accessor_contract).
//!
//! Reading and writing an element call the same function, so both always resolve to the same
//! slot.
//!
//! @section kwk_dev_rationale_modes Two addressing modes
//!
//! Collections are addressed by position or by key. When the pack contains a
//! [finder](@ref kwk_dev_accessor_finder), the collection is associative: `operator[]` passes
//! the key to the finder, which returns the slot, and the pipeline is not called.
//!
//! The mode is read from the pack at compile time, so `operator[]` is written once for both and
//! selects the path without any test at run time. The finder is a component beside the pipeline
//! because keys are not positions, and stages do not apply to them.
//!
//! @section kwk_dev_rationale_generator Generator without storage
//!
//! A generator's pack contains a callable and no storage. Reading an element computes
//! the slot as for any other collection, then calls the callable with it.
//!
//! The source of the values is thus independent of the accessor, and boundaries and base
//! indices apply to functions exactly as they apply to memory.
//!
//! @section kwk_dev_rationale_errors Errors
//!
//! | Condition | Check | Effect |
//! |-----------|-------|--------|
//! | known at compile time | `static_assert`, or a constraint | the call does not compile |
//! | precondition known at run time | `KIWAKU_ASSUME` | checked unless `NDEBUG` is defined, undefined behavior otherwise |
//! | result of an allocation | `KIWAKU_ASSERT` | checked in every build |
//!
//! The library never throws and never returns `std::expected`, because breaking a precondition
//! is a defect of the calling code. Reading an element requires checks that cost nothing in
//! release builds, and `KIWAKU_ASSUME` is such a check. `kiwaku/configuration.hpp` lets a program
//! define its own handler for a failed check.
//!
//! Refusals by constraint are tested with `TTS_EXPECT_NOT_COMPILES`. When the refusal is a
//! `static_assert` inside a function body, the test is a unit of `test/failure`, since an error
//! inside a function body lies outside the immediate context of a `requires` expression.
//!
//! @section kwk_dev_rationale_numeric Integer types
//!
//! | Quantity | Type | Reason |
//! |----------|------|--------|
//! | an extent, a size | `kwk::config::size_type`, `std::ptrdiff_t` by default | a size past \f$2^{31}\f$ and a signed difference of two positions have one domain |
//! | an index, a base index | `kwk::config::index_type`, `std::ptrdiff_t` by default | base indices can be negative, as with a halo |
//! | a slot, an offset | `kwk::config::position_type`, `std::size_t` by default | a sum of products of coordinates and steps wraps modulo \f$2^{64}\f$, where a signed type overflows |
//! | a start or a step of a placement | `kwk::config::index_type`, `std::ptrdiff_t` by default | a negative step keeps its sign, as a constant step does |
//! | a number of bytes | `std::size_t` | it is the type of `sizeof` and of an allocation |
//! | the result of an operation on two constants | the smallest integer type that contains it, an unsigned one unless the result is negative | two equal constants have one type |
//!
//! Extents are never negative: `static_assert` checks the static ones, and `KIWAKU_ASSUME` the
//! dynamic ones. Positions, and the first position of a `kwk::window`, can be negative: both are
//! stored in a `kumi::tuple` and never in a shape.
//!
//! @section kwk_dev_rationale_ownership Ownership and copies
//!
//! Tables own their elements: they construct them when they are built, and destroy them in the
//! destructor. Copying a table copies the elements, so that the copy never reads the original's
//! memory. Views own nothing, and copying a view gives another view of the elements.
//!
//! @section kwk_dev_rationale_numpy NumPy behavior
//!
//! Where no other decision applies, the library behaves as NumPy does, since users already know
//! it:
//!
//! - slices clamp their bounds to the extent.
//! - empty ranges give empty slices.
//! - with a negative step, the indices decrease toward the stop.
//! - slicing a slice gives a slice.
//!
//! Negative slicer bounds behave differently from NumPy. Collections with a halo store elements
//! at the position \f$-n\f$, so a negative index is a position before the first index. A negative
//! bound therefore does not count from the end, and `kwk::end - n` counts from the end instead.
//! Slicers clamp such a bound to the first index, or to the position before it when the step is
//! negative, and no slice selects a halo position.
//!
//! @section kwk_dev_rationale_traits Traits
//!
//! Traits that match a pattern are `inline constexpr` variable templates with the suffix `_v`,
//! specialized where they recurse. They are never class templates or `consteval` functions, which
//! both take longer to compile.
//!
//! Other metaprogramming code follows
//! [EVE's metaprogramming guidelines](https://jfalcou.github.io/eve/metaprog_rationale.html).
//!
//! @section kwk_dev_rationale_compilers Compiler constraints
//!
//! | Rule | Compiler behavior it avoids |
//! |------|-----------------------------|
//! | the library identifies a compiler by the macros of SPY, `SPY_COMPILER_IS_*`, and names every member of a family | clang-cl defines `__clang__` and `_MSC_VER` both, so a test on one of them misses `__declspec(empty_bases)` under the MSVC ABI |
//! | a storage order is identified by the type of its axis mapping, and two orders compare by `std::is_same_v` | GCC with `-fsanitize=null` does not compare two addresses in a constant expression |
//! | a shape is deduced from `kwk::__::shape_t` and a stride from `kwk::__::stride_t`, never through the aliases `kwk::shape` and `kwk::stride` | clang 20 crashes on the deduction through `kwk::stride` |
//! | the deduction guide of `shape_t` and of `stride_t` takes the pack alone with GCC, and one parameter before the pack elsewhere | the LLVM 19 frontends crash on a guide whose result is a pack expansion alone, and g++ 16 drops the pack after a leading parameter |
//! | a constraint of a constructor of these classes names the rank `ndim`, never `sizeof...` of the class pack | the LLVM 19 frontends crash on it during a deduction through the alias |
//! | a constant expression reads a static member through the type, never through a reference parameter | LLVM 19 does not implement P2280 |
//! | the library calls `kwk::__::forward_like`, never `std::forward_like` | the one of libstdc++ 14 deduces its return type, which clang 20 refuses inside a concept of kumi |
