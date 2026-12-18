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
//! factory, such as `kwk::source = data`, and the bag is the `kwk::options` object that gathers
//! all the options of a call. The three factories each build a bag and pass it to the builder:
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
//! the memory of the source or computes each element with the callable. Two more overloads of
//! `kwk::table` take an initializer list of one or two levels as their first argument.
//!
//! With `float data[6]`, the call `kwk::table(kwk::source = data, kwk::shape {2_c, 3_c})` is
//! processed as follows:
//!
//! ```{.unparsed}
//!  options    kwk::source = data         kwk::shape {2_c, 3_c}      kwk::__::deduce_allocator
//!             pointer data, kind float,  shape (2, 3)               added by kwk::table
//!             shape (6)
//!                   |                          |                          |
//!                   +--------------------------+--------------------------+
//!                                              v
//!  bag        kwk::options { source, shape, deduce_allocator }
//!                                              v
//!  merge      pointer data, kind float, shape (2, 3), deduce_allocator
//!                                              v
//!  derive     kind float, shape (2, 3), order row_major, stride (3, 1)
//!                                              v
//!  assemble   storage    24 bytes inside the collection
//!             layout     shape (2, 3) and stride (3, 1)
//!             topology   fiber of float at byte 0
//!             axes       one per extent
//!             accessor   kwk::pipeline<kwk::__::affine_t>
//!                                              v
//!  pack       kwk::collection<storage, layout, topology, axes, accessor, kind, order>
//!                                              v
//!  fill       24 bytes copied from data
//! ```
//!
//! Because the builder looks up every option by identifier, the order of the options in a call has
//! no effect on the type of the collection. In terms of the
//! [mathematical foundations](@ref kwk_dev_foundations), the builder performs the gluing: it
//! assembles a single collection from options that agree.
//!
//! `kiwaku/settings/options.hpp` defines the bag, and `kiwaku/detail/settings.hpp` the type that a
//! lookup returns. Each option is declared in a header of `kiwaku/settings`, and each type of
//! source in a header of `kiwaku/settings/source`. The builder is implemented in
//! `kiwaku/container/builder.hpp`, and the factories in `table.hpp`, `view.hpp`, and
//! `generator.hpp` of the same folder.
//!
//! @section kwk_dev_builder_options Options
//!
//! Options are implemented as `kumi::field` objects, which pair a value with the identifier that a
//! bag uses to find it. Identifiers are empty objects whose classes derive from
//! `kumi::identifier`, such as `kwk::source` (of type `kwk::__::source_id`). Their `operator=`
//! returns the `kumi::field`, so the expression `kwk::source = data` assigns nothing.
//!
//! Some values are their own `kumi::field`, and they can be passed to a factory without any
//! identifier. For example, `kwk::shape {2_c, 3_c}` is identified by `kwk::of_shape`, and
//! `kwk::of_shape = kwk::shape {2_c, 3_c}` produces the same option. The class of such a value
//! declares the aliases `type`, `identifier_type`, and `label_type`, a static function `label()`,
//! and an `operator()` that takes the identifier and returns the object.
//!
//! A class obtains these five members by deriving from
//! `kwk::__::self_property<Derived, Id, Element>`, which `kiwaku/detail/self_property.hpp`
//! defines. `Derived` is the class itself, `Id` is the class of its identifier, and `Element` is
//! its alias `element_type`, which defaults to `Derived`.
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
//! | `kwk::base_index` | a `kumi::index<N>` | `kwk::c_index`, `kwk::fortran_index` | the base index of the accessor | the base index 0 |
//! | `kwk::finder` | a finder | `kwk::associative(keys, fallback)` | the finder | no finder |
//! | `kwk::callable` | a callable of one `kwk::config::position_type` | | the generator | no callable |
//! | `kwk::offset` | an integer | | the first slot of a view or of a table over a collection | the slot 0 |
//!
//! `kwk::order::row_major` and `kwk::order::soa` are two objects of one type,
//! `kwk::storage_order_option<kwk::__::row_major_mapping, kwk::soa>`, so a table of records built
//! without `kwk::storage_order` is in SoA. `kwk::order::column_major` and `kwk::order::aos` are
//! two objects of `kwk::storage_order_option<kwk::__::column_major_mapping, kwk::aos>`. In a
//! [storage order](@ref kwk_dev_layout_order), the mapping orders the axes in memory and the
//! interleaving groups the fields of a record.
//!
//! The builder also reads six other options that a call does not need:
//!
//! | Option | Value | Written by |
//! |--------|-------|------------|
//! | `kwk::__::deduce_allocator` | itself | `kwk::table` |
//! | `kwk::__::pipeline` | a whole `kwk::pipeline` | `collection::options()` and `kwk::get<I>` |
//! | `kwk::topology` | a fiber or a bundle | `kwk::get<I>`, and the builder for a view over a collection of records |
//! | `kwk::__::of_region` | a `kwk::__::region_t` | the builder for a view over a collection |
//! | `kwk::__::placed` | a `kwk::__::placement_t` | the slice of a collection with a curve, and the builder for a view over such a slice |
//! | `kwk::of_axes` | the axes | no function of the library |
//!
//! @section kwk_dev_builder_bag Bag
//!
//! ```{.unparsed}
//! template<int Flags, kumi::concepts::product_type Values> struct options : Values;
//! ```
//!
//! The options are stored in the `kumi::record` named `Values`. The bag derives from this record
//! and contains no other data. `Flags` is a bitfield reserved for the options that are flags, one
//! bit per class derived from `kwk::__::enumerated`. Since the library does not define any such
//! class, `Flags` equals 0 in every bag it builds.
//!
//! The constructor only accepts `kumi::field` arguments, and the type of the bag is selected by
//! two deduction guides:
//!
//! - When all the options have different identifiers, the bag is deduced as a
//!   `kwk::options<Flags, Values>` in which `Values` contains one member per option.
//! - When two options share an identifier, the bag is deduced as a
//!   `kwk::options<-1, kumi::tuple<...>>`. This specialization contains a `static_assert` that
//!   fails with the message `Duplicate setting in options definition`.
//!
//! A bag can be read with three expressions, which all take an identifier `id`:
//!
//! | Expression | Result |
//! |------------|--------|
//! | `bag.contains(id)` | `true` when the bag has the option, as a constant expression |
//! | `bag[id]` | a `kwk::__::maybe<T>` around the value of the option, or a `kwk::__::maybe<void>` |
//! | `kwk::get<id>(bag)` | the result of `bag[id]` |
//!
//! For an option written `id = x`, the value is what the `kumi::field` stores. An option that is
//! its own `kumi::field` is returned directly as the value.
//!
//! `kwk::__::maybe<T>` stores the value in a member named `value`, and is empty when `T` is
//! `void`. The static constant `has_value` indicates whether the option is present, so the builder
//! can branch on it in an `if constexpr`:
//!
//! | Member | Option present | Option absent |
//! |--------|----------------|---------------|
//! | `has_value` | `true` | `false` |
//! | `value_or(u)` | `value` | `u` |
//! | `or_else(f)` | a `maybe` around `value` | a `maybe` around `f()` |
//! | `transform(f)` | a `maybe` around `f(value)` | a `maybe<void>` |
//! | `as_tuple()` | `kumi::tuple {value}` | `kumi::tuple<> {}` |
//!
//! `or_else` only instantiates the call to `f` when the option is absent, so a computed default is
//! neither instantiated nor evaluated for an option that is present. The builder reads the options
//! in three different forms:
//!
//! ```{.unparsed}
//! get<kwk::storage_order>(bag).value_or(kwk::order::row_major)
//! get<kwk::of_stride>(bag).or_else([&] { return kwk::to_stride(shp, order); }).value
//! get<kwk::finder>(bag).as_tuple()
//! ```
//!
//! The third form produces a tuple that contains either one component or none, which can then be
//! appended to the pack by `kumi::cat`.
//!
//! `kwk::right_merge(left, right)` returns a bag that contains the options of `left` whose
//! identifiers are absent from `right`, followed by all the options of `right`. Options of `right`
//! therefore replace those of `left` that have the same identifier. For example, if `left`
//! contains the shape \f$(2, 3)\f$, the order `column_major`, and the kind `int`, and if `right`
//! contains the shape \f$(4, 5)\f$ and the order `row_major`, then the result contains the kind
//! `int`, the shape \f$(4, 5)\f$, and the order `row_major` (in that order).
//!
//! `kwk::left_merge(left, right)` is equivalent to `kwk::right_merge(right, left)`, and
//! `kwk::__::strip_fields<Ids...>(bag)` returns the bag without the options that `Ids` identify.
//!
//! @section kwk_dev_builder_sources Sources
//!
//! The expression `kwk::source = x` calls `kwk::config::preprocess_source<T>::from(x)`, with `T`
//! deduced by the forwarding reference of `operator=` (`X&` for an lvalue, `X` for an rvalue).
//! Because the primary template does not define `from`, `operator=` is deleted for any type that
//! lacks a specialization: `kwk::source = l` fails to compile when `l` is a `std::list<int>`.
//!
//! `from` returns the base bag of the source, which contains three options: the source option
//! (which stores the pointer), `kwk::kind`, and `kwk::of_shape`. The expression `kwk::source = x`
//! then evaluates to a `kumi::field` whose value is this base bag.
//!
//! | Source | Kind | Shape | Pointer |
//! |--------|------|-------|---------|
//! | a pointer `T*` | `T` | one extent `kwk::_` | the pointer |
//! | a C array, a `std::array`, a `std::span<T, N>` | its element type | one extent, the size of its type, stored at run time | the address of its first element |
//! | a `std::vector`, a `std::span<T>` | its element type | one extent, its size at run time | its `data()` |
//! | a `kumi::tuple` of pointers `T0*`, `T1*` | the record `kumi::tuple<T0, T1>` | one extent `kwk::_` | the tuple of pointers |
//! | an initializer list given to `kwk::table` | the type of its innermost elements | its nesting, computed by the builder | none |
//! | a collection | the kind of the collection | the shape of the collection | its `storage().data()` |
//!
//! An `int[10]` produces the shape \f$(10)\f$, and a `std::vector<int>` of four elements the shape
//! \f$(4)\f$. The list `{1, 2, 3, 4, 5}` produces the shape \f$(5)\f$, and
//! `{{1, 2, 3}, {4, 5, 6}}` the shape \f$(2, 3)\f$. Although the extent of an array is a constant
//! of its type, the base bag still stores it at run time. A table built over a `float[6]` without
//! a shape therefore has a heap region, and adding `kwk::shape {6_c}` to the call gives it a
//! static shape.
//!
//! If the pointee is `const`, the kind is `const` as well and the collection is read-only.
//!
//! `preprocess_source` has no specialization for initializer lists. The two overloads of
//! `kwk::table` build the base bag of a list with `kwk::__::make_il_source`, so a view cannot be
//! built over a list.
//!
//! The specialization for collections returns a `kwk::__::collection_source_option`, which stores
//! a pointer to the collection instead of a base bag. The base bag is requested later, when the
//! builder runs and calls the member `options()` of the collection.
//!
//! The builder reads four things from a source:
//!
//! - The pointer, obtained by calling `source_pointer(option)` on the source option, which
//!   argument-dependent lookup finds in the namespace of the class of this option. The function
//!   takes the option by reference to `const`, and returns a typed pointer to the first element,
//!   or a `kumi::tuple` of such pointers, one per field. The builder converts the pointer to a
//!   pointer to bytes, and the storage is read-only when the pointee is `const`.
//! - The number of elements, read from a member function `size()` or from a static member `size`
//!   of the class of the source option. The options of ranges and of arrays define such a member.
//!   `kwk::__::pointer_option` and the option of a tuple of pointers do not, and the builder then
//!   skips the checks on the size.
//! - `kwk::__::expiring_source_v`, a variable template that is false unless it is specialized for
//!   the class of the source option. The library sets it to true for an rvalue that owns its
//!   elements (an rvalue `std::vector`, a temporary table, or a slice of a temporary table). The
//!   constraint of the builder refuses such a source unless the bag is an owning bag, so
//!   `kwk::view(kwk::source = std::move(v))` fails to compile whereas the same call to
//!   `kwk::table` compiles. An rvalue `std::span` is a borrowed range and is accepted by both
//!   factories.
//! - `kwk::kind` and `kwk::of_shape`, taken from the base bag.
//!
//! A new type can be used as a source once `kwk::config::preprocess_source` is specialized for it
//! with a static member `from` that returns a base bag. `source_option.hpp` declares the primary
//! template. A source of the library has its header in `kiwaku/settings/source`, included by
//! `kiwaku/settings/source.hpp`, and its unit tests in `test/unit/settings/source.cpp`.
//!
//! The source option of this base bag is an option of the library or a new class:
//!
//! - `kwk::__::pointer_option<P>`, defined in `pointer_source.hpp`, stores one pointer of type
//!   `P`. `kwk::__::pointer_option {p}` deduces `P` from the pointer `p`, which may point to a
//!   `const` type. This option has no size, and `expiring_source_v` is false for it.
//! - A new class is its own `kumi::field`, identified by `kwk::__::source_id`: it derives from
//!   `kwk::__::self_property<Class, kwk::__::source_id>`, or declares the five members itself. The
//!   builder passes the object itself to `source_pointer`, so a class that derives from
//!   `kumi::field<kwk::__::source_id, T*>` is not a source option. The namespace of the class
//!   contains its `source_pointer` overload. The member `size` and the specialization of
//!   `expiring_source_v` are optional.
//!
//! The class `grid` stores six `float`. `preprocess_source` is specialized for `grid&` (the type
//! deduced for an lvalue), and the base bag it returns contains a `kwk::__::pointer_option` and
//! the shape \f$(2, 3)\f$. A view over a `grid` therefore needs no shape, whereas the shape passed
//! to the table replaces the shape of the base bag. The view reads the cells of the `grid` and the
//! table owns a copy of them, so writing through the view modifies `cells[3]` and leaves the table
//! unchanged. Because the rvalue case has no specialization, `kwk::source = grid {}` fails to
//! compile.
//!
//! @include doc/developer/custom_source.cpp
//!
//! @section kwk_dev_builder_steps Steps of the builder
//!
//! `kwk::builder` is an object of the empty class `kwk::__::builder_t`, whose members are all
//! `static constexpr` functions. Two conditions constrain `operator()(bag)`: the bag must contain
//! a source or a callable or be an owning bag, and an expiring source is only accepted in an
//! owning bag. `kwk::view(kwk::of_shape = shp)` violates the first condition and therefore fails
//! to compile.
//!
//! ```{.unparsed}
//!  bag
//!   |
//!   v
//!  right_merge ............. base bag of the source, then the options of the call
//!   |
//!   v                        over a collection alone:
//!  collection_transform .... pointer or bundle at the offset, region, placement
//!  check_collection_init ... options refused, fit in the region of the source
//!   |
//!   v
//!  derive_layout ........... kind    from kwk::kind            shape   from kwk::of_shape
//!   |                        order   from kwk::storage_order   stride  from kwk::of_stride
//!   v
//!  make_collection
//!    layout_part ........... layout, topology, axes, accessor
//!    storage_part .......... storage
//!    region_part ........... region
//!    placement_part ........ placement
//!    generator_part ........ callable
//!   |
//!   v
//!  pack .................... storage, region, layout, topology, axes, accessor, placement,
//!   |                        finder, callable, kind, order
//!   v
//!  kwk::collection<Opts...>, then populate_region for an owning bag
//! ```
//!
//! `operator()` separates the value of `kwk::source` from the other options of the call, and then
//! merges these options with the base bag by calling `kwk::right_merge`. Options written in the
//! call therefore replace those that the source provides. A bag without a source is used
//! unchanged. The next two steps only apply to a
//! [collection given as a source](@ref kwk_dev_builder_view).
//!
//! `derive_layout` returns four values. Each of them is read from the corresponding option of the
//! merged bag or, when that option is absent, is set to the first default that exists:
//!
//! | Value | Function | Option | Defaults, in order |
//! |-------|----------|--------|--------------------|
//! | kind | `fold_kind` | `kwk::kind` | the result type of `kwk::callable`, then `kwk::real64` |
//! | shape | `fold_shape` | `kwk::of_shape` | the nesting of an initializer list, then one extent `kwk::_` |
//! | storage order | `derive_layout` | `kwk::storage_order` | `kwk::order::row_major` |
//! | stride | `fold_stride` | `kwk::of_stride` | the canonical stride `kwk::to_stride(shape, order)` |
//!
//! An extent `kwk::_` that never receives a value equals 0: `kwk::generator(f)` called without a
//! shape produces a collection that has one axis and no element. For a record kind, the first
//! level of an initializer list enumerates the fields, so `fold_shape` removes this level from the
//! shape.
//!
//! `make_collection` then uses these four values and the bag to build the components:
//!
//! | Component | Function | Read from the bag | Result |
//! |-----------|----------|-------------------|--------|
//! | accessor | `layout_part` | `kwk::__::pipeline`, else `kwk::continuous`, `kwk::boundary`, `kwk::traversal`, and `kwk::base_index` | the pipeline of the bag, else the one `make_view_accessor` assembles |
//! | topology | `layout_part` | `kwk::topology` | the topology of the bag, else `kwk::make_topology<Kind, Order>(shape, stride)` |
//! | axes | `layout_part` | `kwk::of_axes` | the axes of the bag, else `kwk::__::as_axes_t<Shape>` |
//! | layout | `layout_part` | | `kwk::layout {shape, stride}` |
//! | storage | `storage_part` | `kwk::allocator`, `kwk::__::deduce_allocator`, `kwk::source` | a `kwk::blob` |
//! | region | `region_part` | `kwk::__::of_region` | the region of the bag, else a `kwk::__::region_t` built from the kind, the storage order, and the sink |
//! | placement | `placement_part` | `kwk::__::placed` | the placement of the bag |
//! | finder | `make_collection` | `kwk::finder` | the finder of the bag |
//! | callable | `generator_part` | `kwk::callable` | the callable of the bag |
//!
//! `make_view_accessor` lists the stages in the type of the pipeline as the continuous stage, the
//! boundary, the sink, then the base. The [accessor](@ref kwk_dev_accessor) runs them in another
//! order, in which the base is subtracted before the boundary. `kwk::make_topology` returns a
//! fiber for scalar kinds or a [bundle](@ref kwk_dev_record) for records.
//!
//! `storage_part` leaves a function-backed bag without storage. A bag is function-backed when it
//! contains `kwk::callable`, unless it is an owning bag that also contains `kwk::__::pipeline`.
//! This exception corresponds to a table built over a generator, which copies the values the
//! callable returns. For all other bags, `make_storage` selects the
//! [backend of the storage](@ref kwk_dev_storage):
//!
//! | Bag | Storage |
//! |-----|---------|
//! | owning, with `kwk::allocator = a` | `kwk::blob<A>`, with `A` the type of `a` |
//! | owning, without `kwk::allocator`, static shape and stride, region of at most `kwk::config::stack_limit()` bytes | `kwk::blob<kwk::stack_allocator<bytes, alignment>>` |
//! | owning, any other | `kwk::blob<kwk::heap_allocator>` |
//! | not owning, pointee of `const` type | `kwk::blob<kwk::shallow_blob<false>>` at the pointer of the source |
//! | not owning, any other pointee | `kwk::blob<kwk::shallow_blob<true>>` at the pointer of the source |
//!
//! `kwk::region_bytes<Kind, Order>(shape, stride)` computes the size of an owned region. When both
//! the shape and the stride are static, this size is a constant, which is passed to
//! `kwk::stack_allocator` as the first argument. `kwk::config::stack_limit()` returns 4096 by
//! default. A table that stores 6 `float` with `kwk::shape {2_c, 3_c}` uses a
//! `kwk::blob<kwk::stack_allocator<24, 4>>` as storage, whereas with `kwk::shape {6}` (an extent
//! only known at run time) it uses a `kwk::blob<kwk::heap_allocator>`.
//!
//! If the call contains `kwk::allocator = a`, the blob receives a default-constructed allocator of
//! the same type as `a` (not a copy of `a`). If the source provides a tuple of pointers, the
//! storage starts at the first pointer.
//!
//! `region_part` only computes a region for record kinds, so a scalar kind receives none unless
//! the bag contains `kwk::__::of_region`. For records, the region stores the block levels that
//! `kwk::__::make_levels` computes from the shape and the stride. The slice of a collection read
//! along a curve gives its region in the bag, with the table shape as extents. The
//! [base space](@ref kwk_dev_base_space) defines both.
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
//! For a view of scalars built over an array, the pack contains 7 components. It also contains 7
//! components for a generator, where the callable takes the place of the storage, and a finder
//! adds an eighth one. Because `kwk::table(kwk::callable = f, shape)` is function-backed, it
//! produces the same type as `kwk::generator(f, shape)`, without any storage.
//!
//! @section kwk_dev_builder_fill Fill of a table
//!
//! If the bag is an owning bag, `make_collection` calls the constructor of the collection that
//! takes a `kwk::__::populate_t`. This constructor builds the components and then calls
//! `populate_region` on the collection, which proceeds as follows:
//!
//! - For a function-backed bag, nothing is done.
//! - For a bag that contains neither a source nor a callable, `default_construct_cells`
//!   value-initializes each leaf, unless every leaf is trivially default constructible. No
//!   constructor runs in that case, and the elements have the bytes of the region: zeros in a
//!   stack table, and the bytes that the allocator returned in a heap table.
//! - For a table built over a generator, each position stores, at its slot \f$k\f$ in the table,
//!   the value that the callable returns for \f$k\f$.
//! - For a bag that contains a source, the elements of the source are copied in the order given by
//!   the canonical stride of the table.
//!
//! Given the canonical stride \f$(c_i)\f$ of the shape and the stride \f$(s_i)\f$ of the table,
//! the position \f$(p_i)\f$ receives the element of rank \f$r\f$ in the source and stores it at
//! the slot \f$k\f$:
//!
//! \f[
//!   r = \sum_i p_i\,c_i, \qquad k = \sum_i p_i\,s_i.
//! \f]
//!
//! A table of shape \f$(2, 3)\f$ built over the values 1 to 6 with
//! `kwk::of_stride = kwk::stride {4_c, 1_c}` owns a region of 7 slots. The position \f$(1, 0)\f$
//! receives the element of rank \f$1 \cdot 3 + 0 = 3\f$ (the value 4) and stores it at the slot
//! \f$1 \cdot 4 + 0 = 4\f$, while no position maps to the slot 3. When a table is built over a
//! collection with `kwk::offset = n`, each position receives the element of rank \f$r + n\f$.
//!
//! A single `std::memcpy` copies all the elements of the table if the kind is scalar and trivially
//! copyable, the source provides one pointer, and either the stride is both static and canonical
//! or the table has a finder. Otherwise, `flat_fill`, a function of `builder.hpp`, constructs each
//! element in place through `kwk::__::build_cells`, which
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
//! The stride \f$(5, 1)\f$ has the cosize \f$1 + 5 + 2 = 8\f$ for the shape \f$(2, 3)\f$.
//! `fold_stride` performs the checks on the stride if the bag contains `kwk::of_stride`, and the
//! two checks on the size of the source whenever the source has a size.
//!
//! | Condition | Check | Message | Call that fails |
//! |-----------|-------|---------|-----------------|
//! | every option has its own identifier | `static_assert` | `Duplicate setting in options definition` | `kwk::table(kwk::shape {2_c}, kwk::shape {3_c})` |
//! | the source of a bag that contains `kwk::offset` is a collection | `static_assert` | `[KIWAKU] - kwk::offset needs a collection source to anchor against` | `kwk::view(kwk::source = data, kwk::offset = 1)` |
//! | the stride has one step per extent | `static_assert` | `[KIWAKU] - an explicit of_stride must carry one step per shape dimension` | `kwk::view(kwk::source = data, kwk::shape {2_c, 3_c}, kwk::of_stride = kwk::stride {1_c})` |
//! | no step is negative | both | `[KIWAKU] - an explicit of_stride step is a count of flat elements, not a negative offset` | `kwk::table(kwk::source = data, kwk::shape {2_c, 3_c}, kwk::of_stride = kwk::stride {int(-1), 3_c})` |
//! | \f$0 \le C(e, s) < 2^{63} - 1\f$, and \f$C(e, s)\f$ is a value of `kwk::config::size_type` | both | `[KIWAKU] - an explicit of_stride's cosize over the shape leaves the layout's size domain` | `kwk::table(kwk::source = data, kwk::shape {2_c, 2_c}, kwk::of_stride = kwk::stride {5000000000000000000LL, 5000000000000000000LL})` |
//! | no two positions have the same slot | `KIWAKU_ASSUME` | `[KIWAKU] - an explicit of_stride must not place two positions in one slot` | `kwk::table(kwk::source = data, kwk::shape {2_c, 5_c}, kwk::of_stride = kwk::stride {4_c, 1_c})` |
//! | a view over a source of \f$n\f$ elements has \f$C(e, s) \le n\f$ | `KIWAKU_ASSUME` | `[KIWAKU] - the stride's cosize over the shape runs past the source's region` | `kwk::view(kwk::source = data, kwk::shape {2_c, 3_c}, kwk::of_stride = kwk::stride {4_c, 1_c})` over 6 elements |
//! | a table over a source of \f$n\f$ elements has \f$\prod_i e_i \le n\f$ | `KIWAKU_ASSUME` | `[KIWAKU] - the source's region does not carry the shape's element count` | `kwk::table(kwk::source = data, kwk::shape {2_c, 4_c})` over 6 elements |
//! | the lists of an initializer list have the same length | `KIWAKU_ASSUME` | `[KIWAKU] - initializer-list source must be rectangular` | `kwk::table({{1, 2, 3}, {4, 5}})` |
//! | an initializer list has at most two levels | `static_assert` | `[KIWAKU] - initializer-list source is capped at 2 nesting levels (jagged / arbitrary-depth ND is deferred)` | `kwk::table` over a `std::initializer_list` of three levels |
//! | an initializer list for a record has one list per field | `KIWAKU_ASSUME` | `[KIWAKU] - initializer-list source field count must match the product kind` | `kwk::table({{1, 2}, {3, 4}, {5, 6}}, kwk::as<kumi::tuple<int, int>>())` |
//! | an initializer list has the shape the call gives | `KIWAKU_ASSUME` | `[KIWAKU] - initializer-list source must match the requested shape` | `kwk::table({1, 2, 3, 4, 5, 6}, kwk::shape {2_c, 3_c})` |
//! | a table of records filled from a source has no curve | `static_assert` | `[KIWAKU] - a parametric product table cannot be populated : the per-leaf fill is standard, the read is curve-ordered` | `kwk::table({{1, 2, 3, 4}, {5, 6, 7, 8}}, kwk::shape {4_c}, kwk::as<kumi::tuple<int, int>>(), kwk::traversal = kwk::morton)` |
//! | a table with a curve filled from a source has the canonical stride | `KIWAKU_ASSUME` | `[KIWAKU] - a parametric table cannot be populated over a free embedding : the fill scatters the source to the strided slots, the read is curve-ordered` | `kwk::table(kwk::source = data, kwk::shape {2_c, 2_c}, kwk::traversal = kwk::morton, kwk::of_stride = kwk::stride {4_c, 1_c})` |
//! | in a view over a tuple of pointers, pointer \f$I\f$ is the first pointer plus the origin of leaf \f$I\f$ in the bundle | `KIWAKU_ASSUME` | `[KIWAKU] - a borrowed view over a per-field pointer source requires one canonical region : every field's pointer must sit at the first field's address plus its bundle offset (separated allocations need an owning table)` | `kwk::view(kwk::source = kumi::tuple {xs, ys}, kwk::shape {4_c})` with `ys` in another buffer than `xs` |
//! | in an AoS view over a pointer to records, the size of the record is the size of its fields and of their padding | `static_assert` | `[KIWAKU] - an AoS view of an array of records requires records made of their fields and padding alone` | `kwk::view(kwk::source = &accounts[0], kwk::of_shape = kwk::shape {2_c}, kwk::storage_order = kwk::order::aos)`, where the class of `accounts` has a member that is not a field |
//! | a `kwk::associative` finder has at most as many keys as the collection has elements | both | `[KIWAKU] - a finder has more keys than its collection has elements` | `kwk::view(kwk::source = data, kwk::shape {2_c}, kwk::finder = kwk::associative(keys, 0))` with 3 keys |
//! | the fallback of a `kwk::associative` finder is the slot of an element, or the collection is empty | `KIWAKU_ASSUME` | `[KIWAKU] - the fallback of a finder is below the size of its collection` | `kwk::view(kwk::source = data, kwk::shape {2_c}, kwk::finder = kwk::associative(keys, 2))` with 2 keys |
//!
//! If the stride \f$(4, 1)\f$ is used for the shape \f$(2, 5)\f$, the positions \f$(1, 0)\f$ and
//! \f$(0, 4)\f$ both map to the slot 4. To detect such a pair, `fold_stride` walks through all the
//! positions and marks one byte per slot in a buffer of \f$C(e, s)\f$ bytes allocated with
//! `std::malloc`. This walk only runs when the stride differs from the canonical one. If the
//! allocation fails, a `KIWAKU_ASSERT` reports the failure, and `NDEBUG` does not remove this
//! check.
//!
//! Views of records must satisfy a second condition when their source has a size:
//! `kwk::region_bytes<Kind, Order>(shape, stride)` (the number of bytes in their region) must not
//! exceed \f$n\f$ times the size of the record.
//!
//! @section kwk_dev_builder_view View over a collection
//!
//! For a collection `c`, `kwk::source = c` can be used as the source of a view over `c` or of a
//! table that copies `c`. The library also builds such bags internally to implement slices,
//! indexing with fewer coordinates than axes, and `kwk::get<I>`.
//!
//! The base bag that `c.options()` returns contains the source option, the kind, the shape, the
//! stride, the storage order, and the whole pipeline of `c`, followed by the finder and the
//! callable of `c` when they exist. Consequently, `kwk::view(kwk::source = c)` reads the elements
//! of `c` at the same positions, and views built over a `const` collection are read-only.
//!
//! `check_collection_init` refuses eight forms of call, each of them by a `static_assert`:
//!
//! | Refused | Message | Call that fails |
//! |---------|---------|-----------------|
//! | `kwk::boundary`, `kwk::traversal`, `kwk::continuous`, `kwk::base_index`, `kwk::callable`, or `kwk::finder` | `[KIWAKU] - this option is not allowed over a collection source : the collection carries its own addressing (the whole pipeline is the unit of replacement)` | `kwk::view(kwk::source = c, kwk::mirror)` |
//! | a `kwk::kind` that is not the kind of the source | `[KIWAKU] - the collection source's kind is fixed : kwk::as<...> over a collection must name the source's element type` | `kwk::view(kwk::source = c, kwk::as<double>())` over `float` |
//! | a `kwk::storage_order` whose type is not the one of the source | `[KIWAKU] - the collection source's storage order is fixed : a view / table over a collection borrows the source's order` | `kwk::view(kwk::source = c, kwk::storage_order = kwk::order::column_major)` over a row-major `c` |
//! | a shape of another type without a stride, over a nested shape or a curve | `[KIWAKU] - a reshape over a collection source needs a flat base (no tiles, no per-field fibers)` | `kwk::view(kwk::source = c, kwk::shape {12_c})` over the shape `kwk::shape {3_c, kwk::shape {2_c, 2_c}}` |
//! | `kwk::offset` over a source with a curve | `[KIWAKU] - a parametric source cannot be re-based : the curve over a sub-region is not the source's curve restricted to the slice` | `kwk::view(kwk::source = c, kwk::offset = 1)` over `kwk::traversal = kwk::morton` |
//! | `kwk::offset` over a source with a finder | `[KIWAKU] - a key-addressed source cannot be re-based : the finder maps keys into the source's full flat space, not the re-based window` | `kwk::view(kwk::source = c, kwk::offset = 1, kwk::shape {2_c})` over a `kwk::associative` finder |
//! | a table over a source with a placement | `[KIWAKU] - a slice of a collection read along a curve is not a source of a table` | `kwk::table(kwk::source = s)` over a slice `s` of a Morton table |
//! | `kwk::of_shape` over a source with a placement | `[KIWAKU] - a view of a slice of a collection read along a curve keeps the shape of the slice` | `kwk::view(kwk::source = s, kwk::of_shape = kwk::shape {4_c, 2_c})` over such a slice |
//!
//! The shape of the call and the shape of the source are compared by their types. If these types
//! differ and the call contains no stride, `collection_transform` removes the stride of the source
//! from the bag, so the view takes the canonical stride of the new shape. If `c` has the shape
//! \f$(2, 3)\f$, `kwk::view(kwk::source = c, kwk::shape {3_c, 2_c})` is built with the stride
//! \f$(2, 1)\f$.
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
//! For a view `c` of 2 by 3 that reads the values 1 to 6,
//! `kwk::view(kwk::source = c, kwk::offset = 1, kwk::shape {1_c, 3_c})` reads 2 at \f$(0, 0)\f$
//! and 4 at \f$(0, 2)\f$. Similarly, for a generator `g` of 8 elements whose callable returns the
//! slot it receives, the slice `g[kwk::slicer {2, 6, 1}]` reads 2 at the position 0.
//!
//! Views of records keep the pointer of their source whether or not the bag contains an offset,
//! and they always receive a `kwk::topology`. Without an offset, the builder uses the bundle of
//! the source as this topology. Otherwise, it creates a `kwk::bundle` of the same kind whose
//! origins are run-time values.
//!
//! Given the origin \f$o_I\f$ of leaf \f$I\f$ in the source and the number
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
//! computes \f$o_I + \mathrm{step}_I(n)\f$. The region of the source provides
//! \f$\mathrm{step}_I\f$ through the member `step`.
//!
//! An AoSoA table of 2 by 4 records that each contain two `double` uses the block level 4. Each
//! block of 64 bytes stores four values of the first field followed by four values of the second
//! one, and the origins are 0 and 32. For a view of shape \f$(1, 4)\f$ built at the offset 4,
//! \f$\mathrm{step}_I(4) = 64\f$ for both leaves and the origins become 64 and 96, which
//! correspond to the second block.
//!
//! `check_window` refuses views of records that leave the blocks of their source. It only applies
//! if the source has a storage and \f$\mathrm{step}_I\f$ is not linear. With \f$o = f + n\f$,
//! every block level \f$\ell\f$ must satisfy two conditions on the axes whose extent is not 1:
//!
//! \f[
//!   (o \bmod \ell) + \sum_{s_i < \ell} (e_i - 1)\,s_i < \ell, \qquad
//!   \ell \mid s_i \ \text{ for each } s_i \ge \ell.
//! \f]
//!
//! With the same AoSoA table of 2 by 4 and the level 4, a view of shape \f$(2, 2)\f$ built at the
//! offset 1 takes the stride \f$(2, 1)\f$. The sum then equals \f$1 + 2 + 1 = 4\f$, which is not
//! below 4, so the view is refused. For the view of shape \f$(1, 4)\f$ built at the offset 4, the
//! sum equals \f$0 + 3 = 3\f$ and the view is accepted.
//!
//! @subsection kwk_dev_builder_view_region Region and placement
//!
//! For views, `collection_transform` also copies the region of the source into
//! `kwk::__::of_region`, so `region_part` computes none: the block levels and the extents of the
//! curve remain those of the table that owns the memory. The placement of the source is copied
//! into `kwk::__::placed` as well, provided that the source has one and the bag lacks this option.
//! Slices of a collection that uses a curve provide a placement of their own, composed with the
//! placement of their source, and the slice of a table provides the region too. Tables receive
//! neither option, because `region_part` computes their region from their own shape and stride.
//!
//! @subsection kwk_dev_builder_view_fit Fit in the source
//!
//! Given the cosize \f$F\f$ of the layout of the source and the offset \f$n\f$,
//! `check_collection_init` checks six conditions by a `KIWAKU_ASSUME`, in the following order:
//!
//! | Condition | Message | Call that fails |
//! |-----------|---------|-----------------|
//! | the source of a table has its canonical stride | `[KIWAKU] - a table over a collection source requires the source laid out in its canonical stride` | `kwk::table(kwk::source = c)` over a `c` built with `kwk::of_stride = kwk::stride {4_c, 1_c}` |
//! | a view without `kwk::of_stride` that has a new shape, or an offset other than 0 over a scalar kind, has a source with its canonical stride | `[KIWAKU] - a re-shape or an offset over a strided (non-canonical) source is refused : the canonical walk would cross the source's gaps, slice the source instead` | `kwk::view(kwk::source = c, kwk::shape {8_c})` over a `c` of shape \f$(2, 4)\f$ and stride \f$(7, 1)\f$ |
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
//! Static extents are printed between quotes.
//!
//! @include doc/developer/builder.cpp
