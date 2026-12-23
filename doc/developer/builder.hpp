//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#error This file is for documentation only - DO NOT INCLUDE

//! @page kwk_dev_builder Builder
//!
//! `kwk::builder` turns a bag of options into a collection. Options are the settings given to a
//! factory, such as `kwk::source = data`. The bag is the `kwk::options` object that contains all
//! the options of a call. The three factories each build a bag and pass it to the builder:
//!
//! | Factory | Bag given to `kwk::builder` |
//! |---------|-----------------------------|
//! | `kwk::table(opts...)` | `kwk::options {opts..., kwk::__::deduce_allocator}` |
//! | `kwk::view(source, opts...)` | `kwk::options {source, opts...}` |
//! | `kwk::generator(f, opts...)` | `kwk::options {kwk::callable = f, opts...}` |
//!
//! The builder only reads the bag, never the factory that built it. A bag that contains
//! `kwk::allocator` or `kwk::__::deduce_allocator` is an owning bag: the builder allocates a
//! region for it and then fills that region. Any other bag produces a collection that either reads
//! the source memory or computes each element with the callable.
//!
//! Four more overloads of `kwk::table` take an initializer list of one to four levels as their
//! first argument.
//!
//! With `float data[6]`, the call `kwk::table(kwk::source = data, kwk::shape {2_c, 3_c})` is
//! processed as follows:
//!
//! @htmlinclude[block] developer/builder-call.svg
//!
//! Because the builder looks up every option by identifier, the option order in a call has no
//! effect on the collection type. In terms of the
//! [mathematical foundations](@ref kwk_dev_foundations), the builder performs the gluing: it
//! assembles a single collection from options that agree.
//!
//! `kiwaku/settings/options.hpp` defines the bag, and `kiwaku/detail/settings.hpp` the type that a
//! lookup returns. Each option is declared in a header of `kiwaku/settings`, and each source type
//! in a header of `kiwaku/settings/source`. The factories are implemented in `table.hpp`,
//! `view.hpp`, and `generator.hpp` of `kiwaku/container`, and the builder in
//! `kiwaku/container/builder.hpp` and the [headers of its steps](@ref kwk_dev_builder_steps).
//!
//! @section kwk_dev_builder_options Options
//!
//! Options are implemented as `kumi::field` objects, which pair a value with an identifier. A
//! lookup in a bag selects the field by this identifier. Identifiers are empty objects whose
//! classes derive from `kumi::identifier`, such as `kwk::source` (of type `kwk::__::source_id`).
//! Their `operator=` returns the `kumi::field`, so the expression `kwk::source = data` assigns
//! nothing.
//!
//! Some values are their own `kumi::field`, and they can be passed to a factory without any
//! identifier. For example, `kwk::shape {2_c, 3_c}` is identified by `kwk::of_shape`, and
//! `kwk::of_shape = kwk::shape {2_c, 3_c}` produces the same option. The class of such a value
//! derives from `kwk::__::self_property`, which gives it the members of a `kumi::field`.
//!
//! | Option | Value after `=` | Values given without `=` | Selects | Without the option |
//! |--------|-----------------|--------------------------|---------|--------------------|
//! | `kwk::source` | a pointer, a C array, a contiguous range, a `kumi::tuple` of pointers, or a collection | | the data a view reads and a table copies | no source |
//! | `kwk::of_shape` | a product type of extents | `kwk::shape {...}` | the shape | the shape of the source, else one extent `kwk::_` |
//! | `kwk::of_stride` | a product type of steps | `kwk::stride {...}` | the stride | `kwk::to_stride(shape, order)` |
//! | `kwk::storage_order` | an order of `kwk::order`, or an empty callable | `kwk::order::row_major`, `column_major`, `soa`, `aos`, `aosoa` | the storage order | `kwk::order::row_major` |
//! | `kwk::kind` | a `kwk::as<T>()` | `kwk::as<T>()`, `kwk::real32`, `kwk::real64`, `kwk::int8` to `kwk::int64`, `kwk::uint8` to `kwk::uint64` | the kind | the kind of the source, else the result type of the callable, else `kwk::real64` |
//! | `kwk::allocator` | an object whose type models `kwk::concepts::allocator` | | an owning bag, and the type of the allocator of its storage | no allocator |
//! | `kwk::boundary` | a boundary | `kwk::clamp`, `kwk::wrap`, `kwk::mirror`, `kwk::extend<N>` | the boundary of the accessor | no boundary |
//! | `kwk::traversal` | a sink | | the sink of the accessor | `kwk::affine` |
//! | `kwk::continuous` | a quantizer, or a callable | | the continuous stage of the accessor | no continuous stage |
//! | `kwk::base_index` | a `kwk::constant` | `kwk::c_index`, `kwk::fortran_index` | the base index of the accessor | the base index 0 |
//! | `kwk::finder` | a finder | `kwk::associative(keys, fallback)` | the finder | no finder |
//! | `kwk::callable` | a callable of one `kwk::config::position_type` | | the generator | no callable |
//! | `kwk::offset` | an integer | | the first slot of a view or of a table over a collection | the slot 0 |
//!
//! In a [storage order](@ref kwk_dev_layout_order), the mapping orders the axes in memory and the
//! interleaving groups the fields of a record. `kwk::order::row_major` and `kwk::order::soa` are
//! two objects of `kwk::storage_order_option<kwk::__::row_major_mapping, kwk::soa>`, and
//! `kwk::order::column_major` and `kwk::order::aos` are two objects of
//! `kwk::storage_order_option<kwk::__::column_major_mapping, kwk::aos>`. Since
//! `kwk::order::row_major` is the default storage order, a table of records built without
//! `kwk::storage_order` is in SoA.
//!
//! The builder also reads six other options, which are optional in a call:
//!
//! | Option | Value | Written by |
//! |--------|-------|------------|
//! | `kwk::__::deduce_allocator` | itself | `kwk::table` |
//! | `kwk::__::accessor` | a whole `kwk::pipeline` | `collection::options()` and `kwk::get<I>` |
//! | `kwk::topology` | a fiber or a bundle | `kwk::get<I>`, and the builder for a view over a collection of records |
//! | `kwk::__::of_region` | a `kwk::__::region_t` | the builder for a view over a collection |
//! | `kwk::__::placed` | a `kwk::__::placement_t` | the slice of a collection with a curve, and the builder for a view over such a slice |
//! | `kwk::of_axes` | the axes | no function of the library |
//!
//! @section kwk_dev_builder_bag Bag
//!
//! The bag is a `kwk::options`, which derives from the `kumi::record` of its options and contains
//! no other data. A call with two options of the same identifier does not compile.
//! `bag.contains(id)` is `true` when the bag has the option of the identifier `id`, and `bag[id]`
//! and `kwk::get<id>(bag)` return a `kwk::__::maybe`, which contains the value of the option or
//! nothing.
//!
//! For an option with a default, the builder calls the member `value_or` or `or_else` of
//! `kwk::__::maybe`. For an optional component, it calls the member `as_tuple` of
//! `kwk::__::maybe`. `as_tuple` gives a tuple of one component or of none, and `kumi::cat` appends
//! this tuple to the component pack.
//!
//! `kwk::right_merge` and `kwk::left_merge` merge two bags, and `kwk::__::strip_fields` removes
//! from a bag the options of some identifiers.
//!
//! @section kwk_dev_builder_sources Sources
//!
//! The expression `kwk::source = x` calls `kwk::config::preprocess_source<T>::from(x)`, with `T`
//! the type that the assignment of `kwk::__::source_id` deduces from `x`. A type without a
//! specialization of `kwk::config::preprocess_source` is not a source.
//!
//! `from` returns the base bag of the source, which contains three options: the source option
//! (which stores the pointer), `kwk::kind`, and `kwk::of_shape`. The expression `kwk::source = x`
//! then evaluates to a `kumi::field` whose value is this base bag.
//!
//! | Source | Kind | Shape | Pointer |
//! |--------|------|-------|---------|
//! | a pointer `T*` | `T` | one extent `kwk::_` | the pointer |
//! | a C array, a `std::array`, a `std::span<T, N>` | its element type | one static extent per level, the outer one first | the address of its first element |
//! | a `std::vector`, a `std::span<T>` | its element type | one extent, its size at run time | its `data()` |
//! | a `kumi::tuple` of pointers `T0*`, `T1*` | the record `kumi::tuple<T0, T1>` | one extent `kwk::_` | the tuple of pointers |
//! | an initializer list given to `kwk::table` | the type of its innermost elements | its nesting, computed by the builder | none |
//! | a collection | the kind of the collection | the shape of the collection | its `storage().data()` |
//!
//! An `int[10]` produces the shape \f$(10)\f$, and a `std::vector<int>` of four elements produces
//! the shape \f$(4)\f$. The list `{1, 2, 3, 4, 5}` produces the shape \f$(5)\f$, and the list
//! `{{1, 2, 3}, {4, 5, 6}}` produces the shape \f$(2, 3)\f$. The extents of an array are constants
//! of its type, so a table built over a `float[6]` without a shape has the static shape
//! `kwk::shape {6_c}`.
//!
//! If the pointee is `const`, the kind is `const` as well and the collection is read-only.
//!
//! `preprocess_source` has no specialization for initializer lists. The four overloads of
//! `kwk::table` build the base bag of a list with `kwk::__::make_il_source`, so a view cannot be
//! built over a list.
//!
//! A collection gives a `kwk::__::collection_source_option` in place of a base bag, and the
//! builder takes the base bag from the collection.
//!
//! The builder reads four properties from a source:
//!
//! - The pointer: a pointer to the first element, or a `kumi::tuple` of one pointer per field. The
//!   `source_pointer` overload for the source option class returns it, and the builder converts
//!   it to a pointer to bytes.
//! - The number of elements: the member `size` of the source option class. Without this member,
//!   the builder checks no size.
//! - Whether the source is a temporary that owns its elements: the trait
//!   `kwk::__::expiring_source_v`. Such a source is valid only in an owning bag.
//! - `kwk::kind` and `kwk::of_shape`, taken from the base bag.
//!
//! A new type can be used as a source once `kwk::config::preprocess_source` is specialized for it
//! with a static member `from` that returns a base bag. `source_option.hpp` declares the primary
//! template. A source of the library has its header in `kiwaku/settings/source`, included by
//! `kiwaku/settings/source.hpp`, and its unit tests in `test/unit/settings/source.cpp`.
//!
//! The source option of this base bag is either an option that the library defines or an object
//! of a new class:
//!
//! - The library defines `kwk::__::pointer_option<P>` in `pointer_source.hpp`. This option stores
//!   one pointer of type `P`, has no size, and never expires.
//! - A new class is its own `kumi::field`, identified by `kwk::__::source_id`: it derives from
//!   `kwk::__::self_property<Class, kwk::__::source_id>`, or declares the five members itself. The
//!   builder passes the object itself to `source_pointer`, so a class that derives from
//!   `kumi::field<kwk::__::source_id, T*>` is not a source option. The `source_pointer` overload
//!   for the class is declared in the class's namespace. The member `size` and the specialization
//!   of `expiring_source_v` are optional.
//!
//! The class `grid` stores six `float` values. `preprocess_source` is specialized for `grid&` (the
//! type deduced for an lvalue), and the base bag it returns contains a `kwk::__::pointer_option`
//! and the shape \f$(2, 3)\f$. A view over a `grid` therefore needs no shape, whereas the shape
//! passed to the table replaces the base bag's shape.
//!
//! The view reads the cells of the `grid` and the table owns a copy of them, so writing through
//! the view modifies `cells[3]` and leaves the table unchanged.
//!
//! `preprocess_source` has no specialization for a `grid` rvalue, so `kwk::source = grid {}` fails
//! to compile.
//!
//! @include doc/developer/custom_source.cpp
//!
//! @section kwk_dev_builder_steps Builder steps
//!
//! `kwk::builder` is an instance of `kwk::__::builder_t`. The static functions of this class
//! perform the construction steps, and free functions of `kwk::__` build the components and check
//! the options. `kiwaku/container/builder.hpp` defines `builder_t`, and the
//! `kiwaku/container/builder` headers define the free functions:
//!
//! - `topology.hpp` defines `first_slot` and `rebased_product_bundle`, which give the first slot
//!   and the bundle of a view over a collection of records.
//! - `source.hpp` defines `collection_transform`, which derives the options of a view over a
//!   collection, and `populate_region`, which constructs the elements of a new table.
//! - `checks.hpp` defines the functions that check the options, such as `check_collection_init`,
//!   `check_finder`, and `parametric_check`.
//! - `storage.hpp` defines `storage_part` and `region_part`, which build the storage and the
//!   region.
//! - `accessor.hpp` defines `layout_part` and `placement_part`, which build the layout, the
//!   topology, the axes, the accessor, and the placement.
//!
//! @htmlinclude[block] developer/builder-functions.svg
//!
//! `operator()` separates the value of `kwk::source` from the other options of the call, and then
//! merges these options with the base bag by calling `kwk::right_merge`. Options written in the
//! call therefore replace those that the source provides. A bag without a source is used
//! unchanged. The next two steps only apply to a
//! [collection given as a source](@ref kwk_dev_builder_view).
//!
//! `derive_layout` computes four values of the merged bag:
//!
//! - the kind, with `fold_kind`.
//! - the shape, with `fold_shape`.
//! - the stride, with `fold_stride`.
//! - the storage order.
//!
//! Each value is the option of the bag, or a default value when the bag does not contain this
//! option.
//!
//! `make_collection` then uses these four values and the bag to build the components:
//!
//! | Component | Function | Read from the bag |
//! |-----------|----------|-------------------|
//! | accessor | `layout_part` | `kwk::__::accessor`, else `kwk::continuous`, `kwk::boundary`, `kwk::traversal`, and `kwk::base_index` |
//! | topology | `layout_part` | `kwk::topology` |
//! | axes | `layout_part` | `kwk::of_axes` |
//! | layout | `layout_part` | |
//! | storage | `storage_part` | `kwk::allocator`, `kwk::__::deduce_allocator`, `kwk::source` |
//! | region | `region_part` | `kwk::__::of_region` |
//! | placement | `placement_part` | `kwk::__::placed` |
//! | finder | `make_collection` | `kwk::finder` |
//! | callable | `generator_part` | `kwk::callable` |
//!
//! `make_view_accessor` places the stages in the pipeline type in the order continuous stage,
//! boundary, sink, and base. The [accessor](@ref kwk_dev_accessor) runs them in another
//! order, in which the base is subtracted before the boundary.
//!
//! A bag with `kwk::callable` is function-backed, except for the owning bag of a table built over
//! a generator. `kwk::table(kwk::callable = f, shape)` has a function-backed bag, so it returns an
//! object without storage, of the same type as `kwk::generator(f, shape)`. `storage_part` gives a
//! function-backed bag no storage. For any other bag, `make_storage` selects the
//! [storage backend](@ref kwk_dev_storage_selection). A table that stores six `float` values with
//! `kwk::shape {2_c, 3_c}` uses a `kwk::blob<kwk::stack_allocator<24, 4>>` as storage, whereas
//! with `kwk::shape {6}` (an extent only known at run time) it uses a
//! `kwk::blob<kwk::heap_allocator>`.
//!
//! `region_part` gives the region for a collection of records. The
//! [base space](@ref kwk_dev_base_space) defines the block levels of this region.
//!
//! @section kwk_dev_builder_pack Pack order
//!
//! `make_collection` concatenates the components with `kumi::cat` and passes them to
//! `kwk::collection`, whose deduction guide decays every argument. The pack omits any component
//! that the bag does not produce:
//!
//! | Rank | Component | Absent when |
//! |------|-----------|-------------|
//! | 1 | storage | the bag is function-backed |
//! | 2 | region | the kind is scalar and the bag contains no `kwk::__::of_region` |
//! | 3 | layout | never |
//! | 4 | topology | never |
//! | 5 | axes | never |
//! | 6 | accessor | never |
//! | 7 | placement | the bag contains no `kwk::__::placed` |
//! | 8 | finder | the bag contains no `kwk::finder` |
//! | 9 | callable | the bag is not function-backed |
//! | 10 | kind | never |
//! | 11 | storage order | never |
//!
//! For a view of scalars built over an array, the pack contains seven components. A generator's
//! pack also contains seven components, since the callable takes the place of the storage. A
//! finder adds an eighth component to either pack.
//!
//! @section kwk_dev_builder_fill Table population
//!
//! If the bag is an owning bag, `make_collection` calls the collection constructor that takes a
//! `kwk::__::populate_t`. This constructor builds the components and then calls `populate_region`
//! on the collection. `populate_region` copies the elements of a source in the order of the
//! table's canonical stride. Instead, a nested initializer list gives the element written at
//! `[i][j]` to the position \f$(i, j)\f$, whatever the storage order. An array of arrays is read
//! the same way. A list of records is read the same way when each field's list nests one level per
//! shape extent.
//!
//! Given the canonical stride \f$(c_i)\f$ of the shape and the stride \f$(s_i)\f$ of the table,
//! `populate_region` stores the element of rank \f$r\f$ in the source at the slot \f$k\f$ of the
//! position \f$(p_i)\f$:
//!
//! \f[
//!   r = \sum_i p_i\,c_i, \qquad k = \sum_i p_i\,s_i.
//! \f]
//!
//! A table of shape \f$(2, 3)\f$ built over the values 1 to 6 with
//! `kwk::of_stride = kwk::stride {4_c, 1_c}` owns a region of 7 slots. For the position
//! \f$(1, 0)\f$, the element of rank \f$1 \cdot 3 + 0 = 3\f$ (the value 4) is stored at slot
//! \f$1 \cdot 4 + 0 = 4\f$, while no position maps to slot 3.
//!
//! When a table is built over a collection with `kwk::offset = n`, the slot of each position
//! contains the element of rank \f$r + n\f$.
//!
//! `populate_region` copies all the elements with a single `std::memcpy` when three conditions
//! hold:
//!
//! - the kind is a trivially copyable scalar.
//! - the source has a single pointer.
//! - the table has a finder, or a stride that is static and canonical.
//!
//! Otherwise, `flat_fill` constructs each element in place through `kwk::__::build_cells`, which
//! [destroys the leaves](@ref kwk_dev_collection_lifetime) already constructed if a constructor
//! throws.
//!
//! @section kwk_dev_builder_checks Checks
//!
//! Conditions that only depend on types or on static values are checked by a `static_assert`, so a
//! call that violates them fails to compile. Conditions that depend on run-time values are checked
//! by a `KIWAKU_ASSUME`, which reports the failure and calls `std::abort()`, and which checks
//! nothing when `NDEBUG` is defined. Some checks exist in both forms: they use a `static_assert`
//! if the shape and the stride they read are static, and a `KIWAKU_ASSUME` otherwise.
//!
//! The cosize of a stride \f$(s_i)\f$ for a shape \f$(e_i)\f$ counts the slots between the first
//! element and the last one (both included):
//!
//! \f[
//!   C(e, s) = 1 + \sum_i (e_i - 1)\,s_i.
//! \f]
//!
//! A shape with an extent equal to 0 has no element, and its cosize is 0 whatever the stride.
//!
//! The stride \f$(5, 1)\f$ has the cosize \f$1 + 5 + 2 = 8\f$ for the shape \f$(2, 3)\f$.
//!
//! | Condition | Check | Message | Call that fails |
//! |-----------|-------|---------|-----------------|
//! | every option has its own identifier | `static_assert` | `Duplicate setting in options definition` | `kwk::table(kwk::shape {2_c}, kwk::shape {3_c})` |
//! | the source of a bag that contains `kwk::offset` is a collection | `static_assert` | `[KIWAKU] - kwk::offset needs a collection source to anchor against` | `kwk::view(kwk::source = data, kwk::offset = 1)` |
//! | a bag whose source is not a collection has no `kwk::callable` | `static_assert` | `[KIWAKU] - a collection has one value source: kwk::source and kwk::callable cannot be given together` | `kwk::table(kwk::source = data, kwk::callable = f, kwk::shape {4_c})` |
//! | the stride has one step per extent | `static_assert` | `[KIWAKU] - an explicit of_stride must carry one step per shape dimension` | `kwk::view(kwk::source = data, kwk::shape {2_c, 3_c}, kwk::of_stride = kwk::stride {1_c})` |
//! | no step is negative | both | `[KIWAKU] - an explicit of_stride step is a count of flat elements, not a negative offset` | `kwk::table(kwk::source = data, kwk::shape {2_c, 3_c}, kwk::of_stride = kwk::stride {int(-1), 3_c})` |
//! | \f$0 \le C(e, s) < 2^{63} - 1\f$, and \f$C(e, s)\f$ is a value of `kwk::config::size_type` | both | `[KIWAKU] - an explicit of_stride's cosize over the shape leaves the layout's size domain` | `kwk::table(kwk::source = data, kwk::shape {2_c, 2_c}, kwk::of_stride = kwk::stride {5000000000000000000LL, 5000000000000000000LL})` |
//! | the type of a `kwk::allocator` is an empty class | `static_assert` | `[KIWAKU] - an allocator is an empty class` | `kwk::table(kwk::shape {4_c}, kwk::as<float>(), kwk::allocator = a)` where the type of `a` has a pointer member |
//! | the type of a `kwk::allocator` is default constructible | `static_assert` | `[KIWAKU] - an allocator is default-constructible` | `kwk::table(kwk::shape {4_c}, kwk::as<float>(), kwk::allocator = a)` where the type of `a` has a constructor from `int` alone |
//! | no two positions have the same slot | `KIWAKU_ASSUME` | `[KIWAKU] - an explicit of_stride must not place two positions in one slot` | `kwk::table(kwk::source = data, kwk::shape {2_c, 5_c}, kwk::of_stride = kwk::stride {4_c, 1_c})` |
//! | a view over a source of \f$n\f$ elements has \f$C(e, s) \le n\f$ | `KIWAKU_ASSUME` | `[KIWAKU] - the stride's cosize over the shape runs past the source's region` | `kwk::view(kwk::source = data, kwk::shape {2_c, 3_c}, kwk::of_stride = kwk::stride {4_c, 1_c})` over 6 elements |
//! | a table over a source of \f$n\f$ elements has \f$\prod_i e_i \le n\f$ | `KIWAKU_ASSUME` | `[KIWAKU] - the source's region does not carry the shape's element count` | `kwk::table(kwk::source = data, kwk::shape {2_c, 4_c})` over 6 elements |
//! | the lists of an initializer list have the same length | `KIWAKU_ASSUME` | `[KIWAKU] - initializer-list source must be rectangular` | `kwk::table({{1, 2, 3}, {4, 5}})` |
//! | an initializer list has at most four levels | `static_assert` | `[KIWAKU] - an initializer list given to kwk::table has at most 4 levels` | `kwk::table` over a `std::initializer_list` of five levels |
//! | an initializer list for a record has one list per field | `KIWAKU_ASSUME` | `[KIWAKU] - initializer-list source field count must match the product kind` | `kwk::table({{1, 2}, {3, 4}, {5, 6}}, kwk::as<kumi::tuple<int, int>>())` |
//! | an initializer list has at most one level per extent | `static_assert` | `[KIWAKU] - an initializer list has at most one level per extent of the shape` | `kwk::table({{1, 2, 3}, {4, 5, 6}}, kwk::shape {6_c})` |
//! | each field of a list of records is flat or has one level per extent | `static_assert` | `[KIWAKU] - each field of a list of records is a flat list or has one level per extent of the shape` | a list of records with two levels per field and `kwk::shape {2_c, 2_c, 2_c}` |
//! | an initializer list has the shape the call gives | `KIWAKU_ASSUME` | `[KIWAKU] - initializer-list source must match the requested shape` | `kwk::table({1, 2, 3, 4, 5, 6}, kwk::shape {2_c, 3_c})` |
//! | a table of records filled from a source has no curve | `static_assert` | `[KIWAKU] - a table of records read along a curve cannot be filled from a source: the fill follows the canonical walk and the read follows the curve` | `kwk::table({{1, 2, 3, 4}, {5, 6, 7, 8}}, kwk::shape {4_c}, kwk::as<kumi::tuple<int, int>>(), kwk::traversal = kwk::morton)` |
//! | a table with a curve filled from a source has the canonical stride | `KIWAKU_ASSUME` | `[KIWAKU] - a parametric table cannot be populated over a free embedding : the fill scatters the source to the strided slots, the read is curve-ordered` | `kwk::table(kwk::source = data, kwk::shape {2_c, 2_c}, kwk::traversal = kwk::morton, kwk::of_stride = kwk::stride {4_c, 1_c})` |
//! | in a view over a tuple of pointers, pointer \f$I\f$ is the first pointer plus the origin of leaf \f$I\f$ in the bundle | `KIWAKU_ASSUME` | `[KIWAKU] - a borrowed view over a per-field pointer source requires one canonical region : every field's pointer must sit at the first field's address plus its bundle offset (separated allocations need an owning table)` | `kwk::view(kwk::source = kumi::tuple {xs, ys}, kwk::shape {4_c})` with `ys` in another buffer than `xs` |
//! | in an AoS view over a pointer to records, the size of the record is the size of its fields and of their padding | `static_assert` | `[KIWAKU] - an AoS view of an array of records requires records made of their fields and padding alone` | `kwk::view(kwk::source = &accounts[0], kwk::of_shape = kwk::shape {2_c}, kwk::storage_order = kwk::order::aos)`, where the class of `accounts` has a member that is not a field |
//! | a `kwk::associative` finder has at most as many keys as the collection has elements | both | `[KIWAKU] - a finder has more keys than its collection has elements` | `kwk::view(kwk::source = data, kwk::shape {2_c}, kwk::finder = kwk::associative(keys, 0))` with 3 keys |
//! | the fallback of a `kwk::associative` finder is the slot of an element, or the collection is empty | `KIWAKU_ASSUME` | `[KIWAKU] - the fallback of a finder is below the size of its collection` | `kwk::view(kwk::source = data, kwk::shape {2_c}, kwk::finder = kwk::associative(keys, 2))` with 2 keys |
//!
//! With the stride \f$(4, 1)\f$ and the shape \f$(2, 5)\f$, the positions \f$(1, 0)\f$ and
//! \f$(0, 4)\f$ both map to the slot 4.
//!
//! @section kwk_dev_builder_view View over a collection
//!
//! For a collection `c`, `kwk::source = c` can be used as the source of a view over `c` or of a
//! table that copies `c`. The library also builds such bags internally to implement slices,
//! indexing with fewer coordinates than axes, and `kwk::get<I>`.
//!
//! The builder merges the call's options with the base bag that `c.options()` returns, so
//! `kwk::view(kwk::source = c)` reads the elements of `c` at the same positions.
//! `collection_transform` then replaces the options that a view derives from its source.
//!
//! `check_collection_init` rejects eight forms of call, each with a `static_assert`:
//!
//! | Rejected | Message | Call that fails |
//! |---------|---------|-----------------|
//! | `kwk::boundary`, `kwk::traversal`, `kwk::continuous`, `kwk::base_index`, `kwk::callable`, or `kwk::finder` | `[KIWAKU] - a collection source has its own accessor, callable, and finder, which no option of the call can replace` | `kwk::view(kwk::source = c, kwk::mirror)` |
//! | a `kwk::kind` that is not the kind of the source | `[KIWAKU] - kwk::as given with a collection source must name the source's element type` | `kwk::view(kwk::source = c, kwk::as<double>())` over `float` |
//! | a `kwk::storage_order` whose type is not the one of the source | `[KIWAKU] - kwk::storage_order given with a collection source must name the source's storage order` | `kwk::view(kwk::source = c, kwk::storage_order = kwk::order::column_major)` over a row-major `c` |
//! | a shape of another type without a stride, over a nested shape or a curve | `[KIWAKU] - a reshape over a collection source needs a flat base (no tiles, no per-field fibers)` | `kwk::view(kwk::source = c, kwk::shape {12_c})` over the shape `kwk::shape {3_c, kwk::shape {2_c, 2_c}}` |
//! | `kwk::offset` over a source with a curve | `[KIWAKU] - kwk::offset cannot be given with a source read along a curve: the curve over a part of the region differs from the source's curve` | `kwk::view(kwk::source = c, kwk::offset = 1)` over `kwk::traversal = kwk::morton` |
//! | `kwk::offset` over a source with a finder | `[KIWAKU] - kwk::offset cannot be given with a source that has a finder: the finder maps its keys to the source's whole region` | `kwk::view(kwk::source = c, kwk::offset = 1, kwk::shape {2_c})` over a `kwk::associative` finder |
//! | a table over a source with a placement | `[KIWAKU] - a slice of a collection read along a curve cannot be a table source` | `kwk::table(kwk::source = s)` over a slice `s` of a Morton table, or over a view of `s` |
//! | `kwk::of_shape` over a source with a placement | `[KIWAKU] - a shape cannot be given with a source that is a slice of a collection read along a curve` | `kwk::view(kwk::source = s, kwk::of_shape = kwk::shape {4_c, 2_c})` over such a slice |
//!
//! If `c` has the shape \f$(2, 3)\f$, `kwk::view(kwk::source = c, kwk::shape {3_c, 2_c})` has a
//! shape of a new type and no stride, so it takes the canonical stride \f$(2, 1)\f$.
//!
//! @subsection kwk_dev_builder_view_offset Offset
//!
//! `kwk::offset = n` makes the view start at the slot \f$n\f$ of the source. Slices provide the
//! offset, the shape, and the stride together, and they compute the offset as
//! \f$\sum_i p_i\,s_i\f$ from the first position \f$(p_i)\f$ of the slice and the stride
//! \f$(s_i)\f$ of the source.
//!
//! When the bag contains an offset, `collection_transform` replaces one option of the merged bag:
//!
//! | Source | Option replaced | New value |
//! |--------|-----------------|-----------|
//! | scalar kind, with a storage | `kwk::source` | a `kwk::__::pointer_option` at \f$p + n \cdot \mathrm{sizeof}(\mathrm{kind})\f$, with \f$p\f$ the pointer of the source |
//! | scalar kind, with a callable \f$g\f$ | `kwk::callable` | a `kwk::__::offset_callable`, which returns \f$g(k + n)\f$ for the slot \f$k\f$ |
//! | record, for a view | `kwk::topology` | the bundle of the source, each origin moved to the slot \f$n\f$ |
//!
//! For a 2-by-3 view `c` that reads the values 1 to 6,
//! `kwk::view(kwk::source = c, kwk::offset = 1, kwk::shape {1_c, 3_c})` reads 2 at \f$(0, 0)\f$
//! and 4 at \f$(0, 2)\f$. Similarly, for a generator `g` of 8 elements whose callable returns the
//! slot it receives, the slice `g[kwk::slicer {2, 6, 1}]` reads 2 at the position 0.
//!
//! Views of records keep their source's pointer, and `rebased_product_bundle` moves the origins in
//! their bundle. Given the origin \f$o_I\f$ of leaf \f$I\f$ in the source and the number
//! \f$\mathrm{step}_I(k)\f$ of bytes from the start of the region to leaf \f$I\f$ of the slot
//! \f$k\f$, the builder computes the new origin as
//!
//! \f[
//!   o'_I = o_I + \mathrm{step}_I(f + n) - \mathrm{step}_I(f),
//! \f]
//!
//! where \f$f\f$ is the value that `first_slot` returns: the slot of the region at which the
//! source starts (0 for a table). If \f$\mathrm{step}_I\f$ is linear, which happens when there are
//! no block levels (SoA) or when the only level is the static level 1 (AoS), the builder directly
//! computes \f$o_I + \mathrm{step}_I(n)\f$. The source's region provides \f$\mathrm{step}_I\f$
//! through its member `step`.
//!
//! A 2-by-4 AoSoA table whose records each contain two `double` values uses block level 4. Each
//! 64-byte block stores four values of the first field followed by four values of the second one,
//! and the origins are 0 and 32. For a view of shape \f$(1, 4)\f$ built at offset 4,
//! \f$\mathrm{step}_I(4) = 64\f$ for both leaves, and the origins become 64 and 96, which
//! correspond to the second block.
//!
//! `check_window` rejects a view of records if the view leaves the source's blocks. The check
//! applies only if the source has storage and \f$\mathrm{step}_I\f$ is not linear. With
//! \f$o = f + n\f$, every block level \f$\ell\f$ must satisfy two conditions on the axes whose
//! extent is not 1:
//!
//! \f[
//!   (o \bmod \ell) + \sum_{s_i < \ell} (e_i - 1)\,s_i < \ell, \qquad
//!   \ell \mid s_i \ \text{ for each } s_i \ge \ell.
//! \f]
//!
//! With the same 2-by-4 AoSoA table and level 4, a view of shape \f$(2, 2)\f$ built at offset 1
//! takes the stride \f$(2, 1)\f$. The sum then equals \f$1 + 2 + 1 = 4\f$, which is not below 4,
//! so the view is rejected. For the view of shape \f$(1, 4)\f$ built at the offset 4, the
//! sum equals \f$0 + 3 = 3\f$ and the view is accepted.
//!
//! @subsection kwk_dev_builder_view_region Region and placement
//!
//! For a view, `carried_space` gives the source's region and placement, so the view keeps
//! the block levels and the curve extents of the table that owns the memory. Slices of a
//! collection that uses a curve provide a placement of their own, composed with their source's
//! placement, and a table slice provides the region too. Tables receive neither option,
//! because `region_part` computes their region from their own shape and stride.
//!
//! @subsection kwk_dev_builder_view_fit Fit in the source
//!
//! Given the cosize \f$F\f$ of the source layout and the offset \f$n\f$, `check_collection_init`
//! checks six conditions with a `KIWAKU_ASSUME`, in the following order:
//!
//! | Condition | Message | Call that fails |
//! |-----------|---------|-----------------|
//! | the source of a table has its canonical stride | `[KIWAKU] - a table over a collection source requires the source laid out in its canonical stride` | `kwk::table(kwk::source = c)` over a `c` built with `kwk::of_stride = kwk::stride {4_c, 1_c}` |
//! | a view without `kwk::of_stride` whose shape has a new type, or an offset other than 0 over a scalar kind, has a source with its canonical stride | `[KIWAKU] - a re-shape or an offset over a strided (non-canonical) source is refused : the canonical walk would cross the source's gaps, slice the source instead` | `kwk::view(kwk::source = c, kwk::shape {8_c})` over a `c` of shape \f$(2, 4)\f$ and stride \f$(7, 1)\f$ |
//! | \f$n \le F\f$ | `[KIWAKU] - the offset runs past the source collection's region` | `kwk::view(kwk::source = c, kwk::offset = 5)` over 4 elements |
//! | the conditions of `check_window` | `[KIWAKU] - a view over a blocked (AoSoA / tiled) source must keep the source's block structure : an axis of the view runs from one block to the next` | `kwk::view(kwk::source = c, kwk::shape {2_c, 2_c}, kwk::offset = 1)` over an AoSoA table of 2 by 4 |
//! | without an offset, a view or a table of records has the number of records of its source | `[KIWAKU] - a product view / table keeps the source collection's record count` | `kwk::view(kwk::source = c, kwk::shape {2_c})` over 4 records |
//! | \f$C(e, s) \le F - n\f$ for a view, \f$\prod_i e_i \le F - n\f$ for a table | `[KIWAKU] - the region does not fit the source collection's region` | `kwk::view(kwk::source = c, kwk::shape {8_c})` over 6 elements |
//!
//! If the source contains 12 elements, a view of shape \f$(2, 3)\f$ and stride \f$(5, 1)\f$, whose
//! cosize is 8, is accepted at the offset 2 because \f$8 \le 10\f$ and refused at the offset 5
//! because \f$8 > 7\f$.
//!
//! @subsection kwk_dev_builder_view_example Three collections over the same values
//!
//! The table `t` copies the six values of `data`, whereas the view `v` reads them in place. Both
//! collections have the shape \f$(2, 3)\f$ of the call, the canonical stride \f$(3, 1)\f$, and 6
//! elements. Since the storage of `t` owns a region located inside the object `t`, its pointer
//! differs from `data`, while the storage of `v` starts at `data`.
//!
//! The view `w` is built over `t` with the offset 3 and the shape \f$(1, 3)\f$. It is given the
//! canonical stride of this shape, \f$(3, 1)\f$, and a pointer located
//! \f$3 \cdot \mathrm{sizeof}(\mathrm{float}) = 12\f$ bytes after the pointer of `t`. Because `w`
//! reads the second row of `t`, `w[0, 2]` and `t[1, 2]` are the same element.
//!
//! Static extents are printed in quotation marks.
//!
//! @include doc/developer/builder.cpp
