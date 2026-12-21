//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#error This file is for documentation only - DO NOT INCLUDE

//! @page kwk_dev_collection Collection
//!
//! Collections are containers in the sense of the
//! [mathematical foundations](@ref kwk_dev_foundations): they pair a shape with one value per
//! position. The kind of a collection is the type that these values share. In that vocabulary:
//!
//! - collections are sections.
//! - views restrict sections.
//! - `kwk::get<I>` projects onto the fiber of a field.
//!
//! **KIWAKU** implements every collection with one class, `kwk::collection<Opts...>`, whose
//! template parameters are its component types. These types form the pack, and the whole
//! interface derives from them. Tables, views, and generators are specializations of this class
//! that differ in their pack:
//!
//! - tables own their elements and store them in a memory region that they allocate.
//! - views borrow their elements and store a pointer into their source's region.
//! - generators compute their elements with a callable, and their pack contains no storage.
//!
//! Three factories build collections: `kwk::table`, `kwk::view`, and `kwk::generator`. Each factory
//! gathers the options it receives in a bag and gives this bag to the
//! [builder](@ref kwk_dev_builder), which computes the components and constructs the collection.
//! The bag is a `kwk::options` object built from the call arguments. `operator[]` and
//! `kwk::get<I>` build views the same way, from a bag that names the collection as source.
//!
//! @htmlinclude[block] developer/collection-build.svg
//!
//! `kiwaku/container` contains the collection headers:
//!
//! - `collection.hpp` defines the class, `kwk::get`, and the tuple protocol.
//! - `cells.hpp` defines the functions that construct, assign, and destroy the elements of a table.
//! - `builder.hpp` defines the builder.
//! - `table.hpp`, `view.hpp`, and `generator.hpp` define the factories.
//! - `traits.hpp` defines the aliases that name the type of each component, such as `kwk::shape_t`.
//!
//! `kiwaku/concepts/collection.hpp` defines the concepts, and `kiwaku/memory/algorithms` contains
//! `kwk::copy` and `kwk::fill`.
//!
//! @section kwk_dev_collection_pack Component pack
//!
//! The pack contains the components of the [map](@ref kwk_dev_map_components), in the
//! [order that the builder sets](@ref kwk_dev_builder_pack). `kwk::collection` stores these
//! components in a data member whose class derives from every component. `operator->` returns this
//! data member, so `c->layout()` returns the layout of a collection `c`.
//!
//! Records are kinds that are product types: their topology is a bundle, whereas scalar kinds use a
//! fiber.
//!
//! The accessor ends with a stage called the sink. Curves are the orders that parametric sinks
//! define (`kwk::morton` or `kwk::hilbert`).
//!
//! Components take storage in a collection only for their run-time state, so these components are
//! empty classes:
//!
//! - layouts whose extents and stride are constants.
//! - fibers whose offset is a constant.
//! - pipelines whose stages are empty.
//! - the kind and the default order.
//!
//! The data member's class is declared with `KIWAKU_STRUCT_ABI`, which expands to
//! `__declspec(empty_bases)` with MSVC and clang-cl, so empty bases occupy no storage.
//!
//! Over an array `data` of six `int` values, the table `t` is
//! `kwk::table(kwk::source = data, kwk::shape {2_c, 3_c})`, and `v` is
//! `kwk::view(kwk::source = t)`. Both contain seven components, and only one of them is not empty:
//!
//! @htmlinclude[block] developer/collection-view.svg
//!
//! The six other components are empty, and each has the same type in `t` and in `v`:
//!
//! | Component | Type |
//! |-----------|------|
//! | layout | `layout_t<shape_t<uint8_t {2}, uint8_t {3}>, stride_t<uint8_t {3}, uint8_t {1}>>` |
//! | topology | `fiber_t<int, 0>` |
//! | axes | `axes_t<axis_<0>, axis_<1>>` |
//! | accessor | `pipeline<affine_t>` |
//! | kind | `kind_option<int>` |
//! | order | `storage_order_option<...>` |
//!
//! The pack determines what `sizeof` returns for a collection. With 8-byte pointers:
//!
//! | Collection | Size in bytes | Stored |
//! |------------|---------------|--------|
//! | table of 7 `float`, shape `{7_c}` | 28 | the elements |
//! | view of 7 `float`, shape `{7_c}` | 8 | a pointer |
//! | table of 7 `float`, shape `{7}` | 24 | the pointer and the allocator of a heap region, and the extent |
//! | view of 7 `float`, shape `{7}` | 16 | a pointer and the extent |
//! | `kwk::generator(f, kwk::shape {4_c})` with an empty callable `f` | 1 | nothing |
//!
//! @section kwk_dev_collection_members Members
//!
//! A slot is the rank of an element in a collection's memory, counted in elements from 0.
//! The accessor maps a position to a slot, and the topology maps a slot to bytes.
//!
//! `operator->` gives access to the members of the components, and `kwk::collection` defines three
//! functions of its own: `size()`, `cosize()`, and `indexes(d)`. Its member `options()` returns
//! the bag that the builder reads from a source collection. With this bag, a
//! [view over a collection](@ref kwk_dev_builder_view) and the collection give the same element at
//! each position.
//!
//! @section kwk_dev_collection_concepts Concepts
//!
//! Each property is detected from the pack, through the members accessible with `operator->`. No
//! member stores the properties.
//!
//! | Concept or trait | True when |
//! |------------------|-----------|
//! | `kwk::concepts::collection<T>` | `T` has `value_type`, `source_type`, and `ndim`, and `t->kind()` and `t->shape()` compile for a `const` object `t` |
//! | `kwk::concepts::associative_collection<T>` | `T` is a collection and `t.operator->()->finder()` compiles |
//! | `kwk::concepts::indexable_collection<T>` | `T` is a collection and is not associative |
//! | `kwk::concepts::relational_collection<T>` | `T` is a collection |
//! | `kwk::concepts::writable_storage<T>` | `t->storage().data()` has the type `std::byte*` |
//! | `kwk::__::collection_function_backed_v<T>` | `t.operator->()->generator()` compiles |
//! | `kwk::__::owning_collection_v<T>` | `t->storage()` compiles and the member `owning` of its type is true |
//! | `kwk::__::borrowable<T>` | `T` is an lvalue reference, or `owning_collection_v` is false for it |
//!
//! The elements of an associative collection are accessed by key, and its finder maps each key to a
//! slot. The elements of an indexable collection are accessed by position. Each collection belongs
//! to exactly one of these two groups. A collection is function-backed when its pack contains a
//! callable, whether it is associative or not: a view built with `kwk::finder` and `kwk::callable`
//! is both associative and function-backed. A read from such a view gives the key to the finder and
//! then gives the callable the slot that the finder returns.
//!
//! `kwk::concepts::collection` also takes a pack of template parameters after `T`, which
//! constrains nothing.
//!
//! @section kwk_dev_collection_factories Factories
//!
//! `kwk::table`, `kwk::view`, and `kwk::generator` give the builder the
//! [bags](@ref kwk_dev_builder) that they build from their arguments. The result depends on the
//! bag alone, never on the factory that made it. A call to `kwk::view` with `kwk::allocator`
//! therefore returns a table. Likewise, `kwk::table(kwk::callable = f, kwk::shape {4_c})` returns
//! an object of the same type as `kwk::generator(f, kwk::shape {4_c})`.
//!
//! The builder [selects the backend](@ref kwk_dev_storage_selection) of a table's region. A
//! stack table stores its region inside the collection, and a heap table stores a pointer to a
//! region that an allocator returned. A 2-by-3 table of `int` with a constant shape is a 24-byte
//! stack table, and the shape `{7}` gives a heap table.
//!
//! @section kwk_dev_collection_lifetime Lifetime of table elements
//!
//! Tables construct their elements as objects inside their region, and destroy them before they
//! release that region. Views and generators neither construct nor destroy elements. The functions
//! defined in `cells.hpp` construct and destroy table elements leaf by leaf. Leaves are the fields
//! that are not records themselves, and a scalar element is its own leaf.
//!
//! `kwk::__::cell_lifetime` reads the pack's blob and the kind's leaves, and selects which special
//! members of `kwk::collection` are defaulted. A table thus copies and moves its elements by the
//! rules of its [backend](@ref kwk_dev_storage_ownership). The special members that are not
//! defaulted call these functions of `cells.hpp`:
//!
//! - `kwk::__::construct_cells` constructs the elements of a table built by a copy or a move.
//! - `kwk::__::assign_cells` assigns the elements of a stack table.
//! - `kwk::__::destroy_cells` destroys the elements of a table.
//!
//! The builder [fills a new table](@ref kwk_dev_builder_fill) inside the constructor that takes
//! `kwk::__::populate_t`, through `kwk::__::default_construct_cells` without a source and
//! `flat_fill` with one. Each of these walks goes through three functions:
//!
//! - `kwk::__::for_each_cell` visits the elements.
//! - `kwk::__::cell_refs` returns references to the leaves of an element.
//! - `kwk::__::build_cells` constructs these leaves. When a constructor throws, it destroys the
//!   leaves already constructed.
//!
//! @section kwk_dev_collection_subscript operator[] overloads
//!
//! The class defines three `operator[]` overloads. They all take the collection as an explicit
//! object parameter (`this Self&& self`), so that one template serves mutable, `const`, and
//! temporary collections.
//!
//! | Overload | Arguments | Result |
//! |----------|-----------|--------|
//! | position | one `kwk::concepts::position` | the call with the top-level members of the position |
//! | indices | one or more arithmetic values, none a wildcard or a type with `kwk::to_slicer` | the element with `ndim` indices or more, the inner view with fewer |
//! | slicers | one argument per top-level extent of the shape, not all of them indices | a view of the slice |
//!
//! A full index reads one element, a partial index returns the inner view, and slicers return a
//! slice. `operator[]` compares no index to the extents, so the boundary of the
//! [accessor](@ref kwk_dev_accessor) alone determines which full and partial indices designate an
//! element.
//!
//! @section kwk_dev_collection_read Element access by full index
//!
//! A full index consists of `ndim` or more arithmetic values given to `operator[]`. With a full
//! index, `operator[]` reads one element through two private members: `resolve_index` returns the
//! slot that a position designates, and `resolve` reads the value stored there. Both select their
//! branch at compile time, from the pack. In these calls, `base` stands for `storage().data()`,
//! which points to the first byte of the storage:
//!
//! | Path | Collection | Slot or coordinates | Value |
//! |------|------------|---------------------|-------|
//! | generator | with a callable | the slot `resolve_index` returns | `generator()(slot)` |
//! | finder | associative | `finder().resolve(key)` | the topology at the slot |
//! | placed | with a placement | `accessor().locate`, `placement().global`, then `accessor().curve` | the topology at the slot |
//! | by position and stride | of records whose region is not linear | `accessor().locate(position, shape())` | `topology()(base, region(), coordinates, stride())` |
//! | by slot | any other | `accessor().resolve(position, shape(), stride())` | `topology()(base, slot)` for a scalar, `topology()(base, region(), slot)` for a record |
//!
//! The [accessor](@ref kwk_dev_accessor) computes slots or coordinates without reading memory, and
//! the topology then computes the address of the element from the slot. For a scalar kind `T`, the
//! fiber adds its offset and `slot * sizeof(T)` to `base`. For records, the
//! [bundle](@ref kwk_dev_record) reads the member `step` of the
//! [region](@ref kwk_dev_base_space), which gives the byte where each leaf starts. For a table of
//! shape `{2_c, 3_c, 4_c}` built over the values 0 to 23, the row-major stride is
//! \f$(12, 4, 1)\f$, and `t[1, 2, 3]` reads the slot \f$12 + 8 + 3 = 23\f$.
//!
//! A region is [linear](@ref kwk_dev_record_read) when the byte where each leaf starts is an
//! affine function of the slot. AoSoA tables use regions with blocks. Such regions are not linear,
//! so the bundle of an AoSoA table reads the coordinates and the stride, and a read from such a
//! table never calls the sink.
//!
//! Along the placed path, `locate` returns the coordinates of the element inside the slice. The
//! placement's member `global` maps these coordinates to coordinates in the table that the curve
//! covers. `accessor().curve` then computes the slot from these coordinates and from
//! `region().extents()`, which is the shape of this table. Collections with a curve and no
//! placement follow the path by slot, where `resolve` runs the curve on `shape()`.
//!
//! @section kwk_dev_collection_partial Partial index
//!
//! Calling `operator[]` with \f$K\f$ indices, where \f$K\f$ is below `ndim`, returns the inner
//! view, which contains the elements whose first \f$K\f$ coordinates equal these indices. The
//! private member `inner_view` builds it in four steps:
//!
//! 1. `accessor().locate` receives the indices, completed with the base index along the other axes,
//!    and returns the coordinates \f$(a_k)\f$.
//! 2. The view starts at an offset that equals \f$\sum_{k < K} a_k\,s_k\f$ slots, computed over the
//!    first \f$K\f$ steps of the flattened stride \f$(s_k)\f$.
//! 3. The view takes the shape and the stride of the collection, after their first \f$K\f$ members
//!    are removed.
//! 4. The builder receives a bag made of `kwk::source = self`, `kwk::of_shape`, `kwk::of_stride`,
//!    and `kwk::offset`, which it [applies to the source](@ref kwk_dev_builder_view_offset).
//!
//! For a 2-by-3 table built over the values 0 to 5, with the stride \f$(3, 1)\f$, `t[1]` gets
//! the offset \f$1 \cdot 3 = 3\f$, the shape \f$(3)\f$, and the stride \f$(1)\f$. `t[1][0]` then
//! reads the element \f$(1, 0)\f$ of the table, which equals 3.
//!
//! Because these indices go through the stages of the accessor, the base index and the boundary
//! apply to them. The view then reuses the accessor of the source.
//!
//! @section kwk_dev_collection_slice Slice
//!
//! The third overload first converts each subscript to a slicer, inside the private member
//! `slicers`. `kwk::to_slicer` converts all subscripts that are not indices. Each index beside a
//! slicer goes through `accessor().locate` as in a partial index, then becomes a slicer over the
//! single coordinate that `locate` returns.
//!
//! Without a curve, slicing returns a re-based view:
//!
//! 1. `layout()[slicers...]` returns the first position that the slice contains, together with the
//!    layout of the slice (a shape and a stride).
//! 2. The offset equals \f$\sum_k p_k\,s_k\f$ for this first position \f$(p_k)\f$ and for the
//!    stride \f$(s_k)\f$ of the collection, and 0 when the slice is empty.
//! 3. The builder receives the same bag as for a partial index.
//!
//! With the 2-by-3 table, `t[_, 1]` starts at the position \f$(0, 1)\f$, which gives an offset
//! equal to 1, the shape \f$(2, 1)\f$, and the stride \f$(3, 1)\f$. With a 3-by-4 table `m`,
//! `m[2, kwk::slicer {1, 4, 2}]` starts at \f$(2, 1)\f$, which gives the offset
//! \f$2 \cdot 4 + 1 = 9\f$ and the shape \f$(1, 2)\f$.
//!
//! Curves compute slots from the coordinates that elements occupy in the table they cover, so
//! slices of such tables cannot be re-based. The private member `placed_view` builds a placed view
//! instead. It keeps the source pointer and gives the builder a bag made of these options:
//!
//! - `kwk::source = self`.
//! - the shape of the slice.
//! - the canonical stride for that shape.
//! - a [placement](@ref kwk_dev_base_space_placement) under `kwk::__::placed`.
//!
//! The placement depends on the source of the slice:
//!
//! - a table slice stores the first position and the step of each slicer. It also adds a region
//!   whose extents are the table shape, under `kwk::__::of_region`.
//! - a slice of a placed view stores the placement that `placement().then` composes.
//!
//! A re-based slice gives its stride to the builder under `kwk::of_stride`, whose
//! [checks](@ref kwk_dev_builder_checks) reject a negative step. A slicer with a negative step
//! therefore does not slice such a collection: a `static_assert` rejects a constant step, and a
//! `KIWAKU_ASSUME` rejects a step known at run time.
//!
//! A placed view gives the builder the canonical stride of its shape and stores the step in its
//! placement, so a slice of a collection with a curve can have a negative step: over a 4-by-4
//! Morton table, `t[_, kwk::slicer {_, _, -1_c}]` reads each row from its last element to its
//! first.
//!
//! The slicing `operator[]` does not compile on a record collection with a curve. This restriction
//! is one of the six [limits](@ref kwk_dev_accessor_parametric) that apply to collections with a
//! curve.
//!
//! @section kwk_dev_collection_fields Field views
//!
//! `kwk::get<I>(c)` returns the [field view](@ref kwk_dev_record_field) over the leaf `I` of a
//! record collection `c`: a scalar collection that the builder builds over the bytes of `c`,
//! with the stride of `c` counted in elements of the leaf. The tuple protocol makes these views
//! the elements of a structured binding of `c`.
//!
//! @section kwk_dev_collection_ownership Ownership of the results
//!
//! | Expression | Result | Elements |
//! |------------|--------|----------|
//! | `t[i, j]` | a reference | an element of `t` |
//! | `t[i]`, `t[_, j]`, `kwk::get<I>(t)`, `kwk::view(kwk::source = t)` | a view | the elements of `t` |
//! | the same on a `const` table | a view over a `kwk::shallow_blob<false>` | the elements of `t`, read-only |
//! | the same on a temporary table, `kwk::view` aside | a `kwk::__::expiring_view` | the elements of the temporary |
//! | `auto u = t`, `kwk::table(kwk::source = t)` | a table | copies of the elements of `t` |
//!
//! Views over temporary tables would outlive the elements they read. Each function that returns a
//! view therefore tests `kwk::__::borrowable<Self>` and wraps a view of a temporary table in a
//! `kwk::__::expiring_view`, whose only use is as the source of a table:
//!
//! - `kwk::table(kwk::source = std::move(t)[1])` compiles, and copies the row.
//! - `std::move(t)[1][0]` does not compile.
//! - `kwk::view(kwk::source = std::move(t)[1])` does not compile.
//! - `std::move(v)[1][0]` compiles for a view `v`.
//!
//! Tables built over a view copy the elements into a new region. A `KIWAKU_ASSUME` in the builder
//! checks that such views use the canonical stride for their shape: the row `t[1]` of a row-major
//! table satisfies this condition, and the column `t[_, 1]` does not.
//!
//! The 2-by-3 table `t` below copies six `int` values from the array `data`. `column` and `row`
//! are views over `t` that store one pointer each, while `clone` copies `t` and takes 24 bytes as
//! `t` does.
//! Writing through `column` changes `t[0, 1]`, writing through `row` changes `t[1, 2]`, and writing
//! to `clone` changes neither `t` nor `data`.
//!
//! @include doc/developer/collection.cpp
//!
//! @section kwk_dev_collection_noexcept Exception specifications
//!
//! Each `operator[]` overload is `noexcept` under a condition on the components that its path
//! reads (see `kwk::collection`).
//!
//! @section kwk_dev_collection_algorithms Iteration and algorithms
//!
//! Collections are iterated by position, through the `kwk::slicer` that `c->indexes(d)` returns
//! for the flattened axis `d`. They are visited through `kwk::__::for_each`, which calls a function
//! with the coordinates of every element in a shape.
//!
//! `kwk::fill` and `kwk::copy` write through `operator[]`, so each collection applies its own
//! accessor: copying from a row-major table to a table built with `kwk::morton` copies each element
//! to the slot that the curve assigns to its position. With associative collections, `operator[]`
//! reads the first coordinate as a key. `kwk::copy` assigns a record leaf by leaf.
//!
//! @section kwk_dev_collection_extension New component
//!
//! A new component is a class with a member function that returns the component sub-object of a
//! collection, as `region()` does in `kwk::__::region_t`. Four places in the code depend on such a
//! class:
//!
//! - `make_collection`, in the builder, concatenates the parts that form the pack. Each part is a
//!   tuple with one component, or an empty tuple when the collection lacks that component.
//! - `options()` passes the component from a source to the views that keep it. The builder function
//!   `carried_space` does the same for the region and the placement.
//! - a table's user-provided copy constructor copies each component that is not a blob, so new
//!   components must be copy constructible.
//! - a trait such as `kwk::__::collection_function_backed_v` detects a component by a `requires`
//!   expression on its member function.
//!
//! A new read path is a branch inside `resolve` or `resolve_index`, selected by such a trait. The
//! private constant `path_nothrow` is the `noexcept` condition of `resolve` and `resolve_index`. A
//! new path adds to it the condition under which this path throws no exception.
