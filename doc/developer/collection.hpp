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
//! position, and the type that these values share is their kind. In that vocabulary, collections
//! are sections, views restrict sections, and `kwk::get<I>` projects onto the fiber of a field.
//!
//! **KIWAKU** implements every collection with one class, `kwk::collection<Opts...>`, whose
//! template parameters are the types of its components. These types form the pack, and the whole
//! interface derives from them. Tables, views, and generators are three packs of the same class:
//!
//! - tables own their elements, and store them in a region of memory that they allocate.
//! - views borrow their elements, and store a pointer into the region of their source.
//! - generators compute their elements, from a pack that contains a callable and no storage.
//!
//! Three factories build collections: `kwk::table`, `kwk::view`, and `kwk::generator`. Each gathers
//! the options it receives in a bag, which is the `kwk::options` object of the call, then gives
//! this bag to the [builder](@ref kwk_dev_builder), which computes the components and constructs
//! the collection. `operator[]` and `kwk::get<I>` build views the same way, from a bag that names
//! the collection as source.
//!
//! ```{.unparsed}
//!  kwk::table(options...) --------+
//!  kwk::view(source, options...) -+--> bag --> kwk::builder --> kwk::collection<Opts...>
//!  kwk::generator(f, options...) -+     ^                                |
//!                                       |                                |
//!                                       +--- c[1], c[_, 1], kwk::get<I>(c)
//! ```
//!
//! `kiwaku/container` contains the headers: `collection.hpp` defines the class, `kwk::get`, and the
//! tuple protocol, `cells.hpp` implements the lifetime of the elements, `table.hpp`, `view.hpp`,
//! and `generator.hpp` define the factories, and `traits.hpp` defines the aliases that read a pack.
//! `kiwaku/concepts/collection.hpp` defines the concepts, and `kiwaku/memory/algorithms` contains
//! `kwk::copy` and `kwk::fill`.
//!
//! @section kwk_dev_collection_pack Pack of components
//!
//! The class stores one data member, `properties`, whose private type `properties_t` derives
//! publicly from every type in the pack, so that each component becomes a base class. Each
//! component defines a member function that returns it, and `operator->` returns a pointer to
//! `properties`: `c->layout()` therefore returns the layout of a collection `c`. Calling such a
//! member for a component that the pack lacks does not compile.
//!
//! The builder always assembles packs in this order, inside the function `make_collection` of
//! `kiwaku/container/builder.hpp`:
//!
//! | Component | Class | Member | Present in the pack |
//! |-----------|-------|--------|---------------------|
//! | [storage](@ref kwk_dev_storage) | `kwk::__::blob_t<Backend>` | `storage()` | unless a callable computes the elements |
//! | [region](@ref kwk_dev_base_space) | `kwk::__::region_t<Levels, Extents>` | `region()` | when the kind is a record, and in a slice of a collection with a curve |
//! | [layout](@ref kwk_dev_layout) | `kwk::__::layout_t<Shape, Stride>` | `layout()`, `shape()`, `stride()` | always |
//! | [topology](@ref kwk_dev_record) | `kwk::__::fiber_t<Element, Offset>` or `kwk::__::bundle_t<Kind, Interleaving, Fibers...>` | `topology()` | always |
//! | axes | `kwk::__::axes_t<Axes...>` | `axes()` | always |
//! | [accessor](@ref kwk_dev_accessor) | `kwk::pipeline<Stages...>` | `accessor()` | always |
//! | [placement](@ref kwk_dev_base_space) | `kwk::__::placement_t<Coords...>` | `placement()` | in a slice of a collection with a curve |
//! | [finder](@ref kwk_dev_accessor_finder) | `kwk::__::associative_option<Finder>` | `finder()` | when a key selects an element |
//! | callable | `kwk::__::callable_option<F>` | `generator()` | when a callable computes the elements |
//! | kind | `kwk::__::kind_option<T>` | `kind()` | always |
//! | order | `kwk::storage_order_option<O, Interleaving>` | `order()` | always |
//!
//! Records are kinds that are product types: their topology is a bundle, whereas scalar kinds use a
//! fiber. The accessor ends with a stage called the sink, and curves are the orders that parametric
//! sinks define (`kwk::morton` or `kwk::hilbert`).
//!
//! Components take storage in a collection only for their run-time state, so these components are
//! empty classes:
//!
//! - layouts whose extents and stride are constants.
//! - fibers whose offset is a constant.
//! - pipelines whose stages are empty.
//! - the kind, and the default order.
//!
//! `properties_t` is declared with `KIWAKU_STRUCT_ABI`, which expands to `__declspec(empty_bases)`
//! with MSVC and clang-cl, so empty bases take no byte. Over an array `data` of six `int`, the
//! table `t` is `kwk::table(kwk::source = data, kwk::shape {2_c, 3_c})`, and `v` is
//! `kwk::view(kwk::source = t)`. Both contain seven components, and only one of them is not empty:
//!
//! ```{.unparsed}
//!              t, 24 bytes                                   v, 8 bytes
//!
//!  storage     blob_t<stack_allocator<24, 4>>                blob_t<shallow_blob<true>>
//!              [ 0 | 1 | 2 | 3 | 4 | 5 ]  <----------------  one pointer
//!
//!  layout      layout_t<shape_t<uint8_t {2}, uint8_t {3}>,   the type of t, empty
//!                       stride_t<uint8_t {3}, uint8_t {1}>>
//!  topology    fiber_t<int, 0>                 empty         the type of t, empty
//!  axes        axes_t<axis_<0>, axis_<1>>      empty         the type of t, empty
//!  accessor    pipeline<affine_t>              empty         the type of t, empty
//!  kind        kind_option<int>                empty         the type of t, empty
//!  order       storage_order_option<...>       empty         the type of t, empty
//! ```
//!
//! The pack determines what `sizeof` returns for a collection. With pointers of 8 bytes:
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
//! `operator->` returns a pointer to `const` for a `const` collection. `properties_t` defines three
//! functions beside the members that it inherits from the components:
//!
//! | Call | Result |
//! |------|--------|
//! | `c->size()` | the number of elements, the product of the extents |
//! | `c->cosize()` | the number of slots the layout spans, \f$1 + \sum_k (n_k - 1)\,s_k\f$ for the extents \f$(n_k)\f$ and the stride \f$(s_k)\f$ |
//! | `c->indexes(d)` | `accessor().indexes(d, shape())`, the positions of the axis `d` |
//!
//! A slot is the rank of an element in the memory of a collection, counted in elements from 0. For
//! a table of shape `{2_c, 3_c, 4_c}`, `size()` returns \f$2 \cdot 3 \cdot 4 = 24\f$. Slicing one
//! column of a table of 2 by 3 gives the shape \f$(2, 1)\f$ and the stride \f$(3, 1)\f$: `size()`
//! then returns 2 and `cosize()` returns \f$1 + 1 \cdot 3 + 0 \cdot 1 = 4\f$.
//!
//! The class also declares four type aliases and two static members:
//!
//! | Member | Value |
//! |--------|-------|
//! | `impl_type` | `properties_t` |
//! | `value_type` | the kind |
//! | `size_type` | `kwk::config::size_type` |
//! | `source_type` | `void` |
//! | `ndim` | the number of extents of the flattened shape |
//! | `itemsize` | `sizeof(value_type)` |
//!
//! `ndim` counts extents once nested shapes are flattened, which gives 3 for
//! `{3_c, kwk::shape {2_c, 2_c}}`. Shapes without extent give 0, and their collection then contains
//! one element. Generators built without `kwk::kind` take whatever type their callable returns as
//! kind. Nothing reads `source_type` except the concept `kwk::concepts::collection`.
//!
//! `traits.hpp` defines aliases that read the type of a component through `operator->`.
//! `kwk::shape_t<C>` is `decltype(c->shape())` without reference or qualifier, and `kwk::stride_t`,
//! `kwk::layout_t`, `kwk::storage_t`, `kwk::accessor_t`, `kwk::axes_t`, `kwk::topology_t`, and
//! `kwk::kind_t` follow the same form. Each alias is constrained on the member it reads, so
//! `kwk::storage_t` does not compile for generators. `kwk::value_type<C>` names the kind of `C`.
//! Shapes themselves are objects whose class shares this name in another namespace,
//! `kwk::__::shape_t<D...>`.
//!
//! `kwk::table_t<Opts...>`, `kwk::view_t<Source, Opts...>`, and `kwk::generator_t<F, Opts...>`
//! compute what the factories return for arguments of these types.
//!
//! Beside copying and moving, the class provides two constructors, which both take one argument per
//! component. The first initializes `properties`. The second takes the tag `kwk::__::populate_t`
//! and a callable before the components. It initializes `properties` in its own initializer list,
//! without delegating to the first, then calls that callable with the collection in its body. Only
//! the builder calls them. A deduction guide decays the argument types.
//!
//! `options()` returns the bag that describes the collection as a source. It stores a pointer to
//! the collection under `kwk::source`, then `kwk::kind`, `kwk::of_shape`, `kwk::of_stride`,
//! `kwk::storage_order`, and the pipeline, followed by `kwk::finder` and `kwk::callable` if the
//! pack contains them. The builder calls it whenever a bag names a collection as source, and merges
//! the options of the call over the result, so views over a collection receive the kind, the
//! storage order, and the accessor of their source.
//!
//! @section kwk_dev_collection_concepts Concepts
//!
//! Properties are detected from the pack, through the members that `operator->` reaches, and no
//! member stores them.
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
//! Associative collections read elements by key, and their finder maps each key to a slot, whereas
//! indexable collections read elements by position. Each collection belongs to exactly one of these
//! two groups. Function-backed collections are those whose pack contains a callable, independently
//! of the previous property: a view built with `kwk::finder` and `kwk::callable` is both
//! associative and function-backed. Reading it gives the key to the finder, then gives the callable
//! whatever slot the finder returns.
//!
//! `kwk::concepts::collection` also takes a pack of template parameters after `T`, which
//! constrains nothing.
//!
//! @section kwk_dev_collection_factories Factories
//!
//! | Factory | Bag given to the builder | Storage of the result | Elements |
//! |---------|--------------------------|-----------------------|----------|
//! | `kwk::table(options...)` | the options and the mark `kwk::__::deduce_allocator` | a region the table owns | constructed in that region |
//! | `kwk::view(source, options...)` | the options | a pointer to the first byte of the source | the elements of the source |
//! | `kwk::generator(f, options...)` | `kwk::callable = f` and the options | none | the values `f` returns |
//!
//! `kwk::table` provides three overloads. The first takes options alone. The two others take a
//! `std::initializer_list` before the options and forward it to the first as source. Lists are flat
//! or nested once, and a `static_assert` refuses lists nested twice.
//!
//! The builder selects which backend allocates the region of a table. With `kwk::allocator = a`, an
//! allocator of the type of `a` provides the region. Without that option, the collection stores the
//! region when both shape and stride are constants and the region spans at most
//! `kwk::config::stack_limit()` bytes (4096 by default), and the heap provides it otherwise. The
//! first case gives a stack table and the second a heap table: 2 by 3 `int` with a constant shape
//! make a stack table of 24 bytes, while the shape `{7}` makes a heap table.
//!
//! The builder builds a table from any bag that contains the mark of `kwk::table` or the option
//! `kwk::allocator`, whatever factory made it, so `kwk::view` with `kwk::allocator` returns a
//! table. Bags with `kwk::callable` and no source give collections without storage, so
//! `kwk::table(kwk::callable = f, kwk::shape {4_c})` and `kwk::generator(f, kwk::shape {4_c})`
//! return the same type.
//!
//! Two conditions constrain `kwk::view`: the bag must contain `kwk::source` or `kwk::callable`, and
//! the source can be neither an [expiring view](@ref kwk_dev_collection_ownership) nor a temporary
//! that owns elements. `kwk::view(kwk::source = std::move(v), kwk::shape {6})` therefore does not
//! compile for a `std::vector` `v`, while the same call to `kwk::table` compiles. Views over a
//! pointer to `const` store a `kwk::shallow_blob<false>`, whose `data()` returns a
//! `std::byte const*`, so each read returns a reference to `const`.
//!
//! `kwk::generator` requires a callable `f` that accepts a `kwk::config::position_type`. This
//! callable receives slots and never positions: over the shape `{3_c, 4_c}`, reading the position
//! \f$(2, 3)\f$ calls `f(11)`. Generators built without a shape get one axis and no element.
//!
//! @section kwk_dev_collection_lifetime Lifetime of the elements of a table
//!
//! Tables construct their elements as objects inside their region, and destroy them before they
//! release that region. The functions of `cells.hpp` proceed leaf by leaf (leaves are the fields
//! that are not records themselves, and scalar elements are their own leaf). Views and generators
//! neither construct nor destroy elements.
//!
//! The struct `kwk::__::cell_lifetime<T, Opts...>` computes, from the kind `T` and the pack, which
//! special members are defaulted. Properties of leaves are tested on each leaf type after `const`
//! is removed.
//!
//! | Constant | Value |
//! |----------|-------|
//! | `owning` | a component of the pack is a blob that owns its region |
//! | `stack` | a component of the pack is the blob of a stack table |
//! | `trivial` | every leaf is trivially copyable |
//! | `destroy` | `owning`, and a leaf is not trivially destructible |
//! | `default_copy` | not `owning`, or `stack` and `trivial` |
//! | `default_move` | not `owning`, or not `stack`, or `trivial` |
//! | `default_move_assign` | `default_copy`, or not `stack` and not `destroy` |
//!
//! The class declares each special member twice, and a `requires` clause on one of these constants
//! selects the declaration: defaulted when the constant is true, and written out when it is false.
//!
//! | Member | Defaulted when | Body otherwise |
//! |--------|----------------|----------------|
//! | destructor | not `destroy` | `destroy_cells(*this)` |
//! | copy constructor | `default_copy` | a new storage, a copy of every other component, then `construct_cells(*this, o)` |
//! | move constructor | `default_move` | the same, then `construct_cells(*this, std::move(o))` |
//! | copy assignment | `default_copy` | `assign_cells(*this, o)` when `stack`, `*this = collection(o)` otherwise |
//! | move assignment | `default_move_assign` | `assign_cells(*this, std::move(o))` when `stack`, otherwise `destroy_cells(*this)` and the move of `properties` |
//!
//! Copying a stack table value-initializes the new blob. Copying a heap table allocates a region
//! as large as the region of the source, through a copy of the allocator of that source. Blobs of
//! heap tables cannot be copied, and moving one sets the pointer inside the moved-from blob to
//! null.
//!
//! | Collection | Copy | Move | Destruction |
//! |------------|------|------|-------------|
//! | view or generator | of the components, the elements are shared | of the components | of the components |
//! | stack table, trivially copyable leaves | of the bytes | of the bytes | none |
//! | stack table, other leaves | leaf by leaf | leaf by leaf, each leaf moved | leaf by leaf, unless every leaf is trivially destructible |
//! | heap table | a new region, then leaf by leaf | of the pointer, no element is touched | leaf by leaf, unless every leaf is trivially destructible, then the region is released |
//!
//! After a move, stack tables keep their elements in a moved-from state until their own destructor
//! runs. Moved-from heap tables store a null pointer, and `destroy_cells` skips collections whose
//! `storage().data()` is null.
//!
//! The builder constructs the elements of new tables inside the constructor of the collection,
//! which it selects with the tag `kwk::__::populate_t`:
//!
//! - without a source, `default_construct_cells` value-initializes each leaf, unless every leaf is
//!   trivially default constructible. No constructor runs in that case, and the elements have the
//!   bytes of the region: zeros in a stack table, whose blob the builder value-initializes, and
//!   the bytes that the allocator returned in a heap table.
//! - with a source, `flat_fill`, a function of the builder, constructs each leaf from the leaf
//!   that the source stores at the same position, through `build_cells`.
//! - with a source that is a single pointer, one `std::memcpy` copies the region instead, when the
//!   kind is a trivially copyable scalar, and either the stride is canonical for the shape and
//!   known at compile time or the table has a finder.
//!
//! `cells.hpp` defines these functions in `kwk::__`:
//!
//! | Function | Effect |
//! |----------|--------|
//! | `for_each_cell(c, stride, f)` | calls `f(slot, i...)` for the coordinates \f$(i_k)\f$ of each element, the last axis fastest, with the slot \f$\sum_k i_k\,s_k\f$ |
//! | `cell_stride(c)` | the stride of the walk: the canonical stride of the shape for an associative collection, `c->stride()` otherwise |
//! | `cell_refs(c, slot)` | a tuple of references to the leaves of the element at a slot |
//! | `build_cells(c, stride, build)` | the walk that constructs, with the count of the leaves it has constructed |
//! | `default_construct_cells(c)` | constructs each leaf without argument |
//! | `construct_cells(out, in)` | constructs each leaf of `out` from the leaf of `in` at the same slot, by copy or by move as `in` is an lvalue or an rvalue |
//! | `assign_cells(out, in)` | assigns each leaf of `out` from the leaf of `in` at the same slot |
//! | `destroy_cells(c)` | destroys each leaf, unless every leaf is trivially destructible or the pointer of the storage is null |
//!
//! These walks address the region by slot through the topology, and never call the accessor.
//!
//! When constructing a leaf throws, `build_cells` destroys the leaves that it already constructed,
//! in the order in which they were constructed, then throws the exception again. Since the
//! exception leaves the constructor of the collection, no destructor runs for the collection
//! itself, and destroying `properties` releases a heap region. This handler is only compiled when
//! exceptions are enabled, the macro `KIWAKU_DEVICE_PASS` is not defined, and some leaf is not
//! trivially destructible.
//!
//! | Operation that throws | State after the exception |
//! |-----------------------|---------------------------|
//! | construction of a table, copy, or move leaf by leaf | no element of the new table is alive, and its heap region is released |
//! | copy assignment of a heap table | the target is unchanged: the copy is constructed before the target is touched |
//! | copy assignment of a stack table | the leaves assigned before the exception have their new value, and every element is alive |
//!
//! The unit test `test/unit/container/table/lifetime.cpp` counts how many objects of a type
//! `counted` are alive. Starting from a source of 4 elements, building a heap table from it raises
//! this count to 8. Copying that table raises it to 12, whereas moving that table instead leaves it
//! at 8. Once the tables go out of scope, the count returns to 4. In the same file, a type
//! `fragile` throws after a set number of constructions and assignments. Its cases build a table,
//! copy one, and assign one while an element throws.
//!
//! @section kwk_dev_collection_subscript Overloads of operator[]
//!
//! The class defines three overloads of `operator[]`. They all take the collection as an explicit
//! object parameter (`this Self&& self`), so that one template serves mutable, `const`, and
//! temporary collections.
//!
//! | Overload | Arguments | Constraint | Result |
//! |----------|-----------|------------|--------|
//! | position | one `kwk::concepts::position`, a product type whose leaves are all integral or all floating | the type is not a slicer | `self[i...]` for the top-level members `i...` of the position |
//! | indices | one or more arithmetic values, none a wildcard or a type with `to_slicer` | with a curve, at least `ndim` indices | the element with `ndim` indices or more, the inner view with fewer |
//! | slicers | one argument per top-level extent of the shape, not all of them indices | each argument is a `kwk::concepts::slicer`, and a collection with a curve has a scalar kind, no finder, and is not a temporary | a view of the slice |
//!
//! The first two overloads share a condition on the types of the indices, which is true in three
//! cases:
//!
//! - every index is integral.
//! - the accessor contains a continuous stage, which accepts floating indices.
//! - the collection is associative and receives at least `ndim` indices, the first of which is the
//!   key.
//!
//! With a continuous stage, the third overload also accepts floating indices beside slicers, so
//! `t[_, 1.5]` does not compile when the table was built without `kwk::continuous`.
//!
//! Wildcards declare an integral `value_type`, so `kumi::tuple {_, 1, _}` is a position: the first
//! overload spreads it, and the call then reaches the third one. Nested positions are spread one
//! level per call.
//!
//! The third overload counts top-level extents, whereas `ndim` counts flattened ones. With the
//! shape `{2_c, 2_c, kwk::shape {2_c, 2_c}}`, `t[1, 0, _]` takes three subscripts (one per
//! top-level extent), although `ndim` equals 4. With a table of 2 by 3, `t[_]` does not compile.
//!
//! Nothing bounds from above how many indices the second overload receives. Associative collections
//! read the first index and ignore the others. With indexable collections, calls with more than
//! `ndim` indices satisfy the constraint, then fail to compile inside the body.
//!
//! No overload checks indices against extents: whether a position is valid depends only on the
//! boundary of the [accessor](@ref kwk_dev_accessor).
//!
//! @section kwk_dev_collection_read Read of a full index
//!
//! A full index provides at least `ndim` indices and reads one element, through two private
//! members: `resolve_index` returns the slot that a position designates, and `resolve` reads the
//! value stored there. Both select their branch at compile time, from the pack. In these calls,
//! `base` stands for `storage().data()`, which points to the first byte of the storage:
//!
//! | Path | Collection | Slot or coordinates | Value |
//! |------|------------|---------------------|-------|
//! | generator | with a callable | the slot `resolve_index` returns | `generator()(slot)` |
//! | finder | associative | `finder().resolve(key)` | the topology at the slot |
//! | placed | with a placement | `accessor().locate`, `placement().global`, then `accessor().curve` | the topology at the slot |
//! | by position and stride | of records whose region is not linear | `accessor().locate(position, shape())` | `topology()(base, region(), coordinates, stride())` |
//! | by slot | any other | `accessor().resolve(position, shape(), stride())` | `topology()(base, slot)` for a scalar, `topology()(base, region(), slot)` for a record |
//!
//! The [accessor](@ref kwk_dev_accessor) computes slots or coordinates without reading memory, then
//! the topology computes the address of the element from the slot. For a scalar kind `T`, the fiber
//! adds its offset and `slot * sizeof(T)` to `base`. For records, the
//! [bundle](@ref kwk_dev_record) obtains the byte where each leaf starts from the member `step` of
//! the [region](@ref kwk_dev_base_space). For a table of shape `{2_c, 3_c, 4_c}` built over the
//! values 0 to 23, the row-major stride is \f$(12, 4, 1)\f$, and `t[1, 2, 3]` reads the slot
//! \f$12 + 8 + 3 = 23\f$.
//!
//! Regions are linear when they contain no block level, or a single block level that is the
//! constant 1, in which case the byte where each leaf starts is an affine function of the slot.
//! AoSoA tables use regions with blocks, so their bundle needs both coordinates and stride, and
//! reading them never calls the sink.
//!
//! Along the placed path, `locate` returns the coordinates of the element inside the slice. The
//! member `global` of the placement maps these coordinates to coordinates in the table that the
//! curve covers, and `curve` computes the slot from them and from `region().extents()`, which is
//! the shape of this table. Collections with a curve and no placement follow the path by slot,
//! where `resolve` runs the curve on `shape()`.
//!
//! The generator path calls a copy of the callable, because `generator()` returns it by value.
//!
//! | Collection | Type of a full index |
//! |------------|----------------------|
//! | scalar kind `T` | `T&`, or `T const&` when `storage().data()` returns a `std::byte const*` |
//! | record | a `kumi::tuple` or a record of references to the leaves, nested as the kind: `kumi::tuple<int&, double&>` for the kind `kumi::tuple<int, double>` |
//! | function-backed | the type the callable returns |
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
//!    first \f$K\f$ steps of the flattened stride.
//! 3. The view takes the shape and the stride of the collection, after their first \f$K\f$ members
//!    are removed.
//! 4. The builder receives a bag made of `kwk::source = self`, `kwk::of_shape`, `kwk::of_stride`,
//!    and `kwk::offset`.
//!
//! For a table of 2 by 3 built over the values 0 to 5, with the stride \f$(3, 1)\f$, `t[1]` gets
//! the offset \f$1 \cdot 3 = 3\f$, the shape \f$(3)\f$, and the stride \f$(1)\f$. `t[1][0]` then
//! reads the element \f$(1, 0)\f$ of the table, which equals 3.
//!
//! Because these indices go through the stages of the accessor, the base index and the boundary
//! apply to them. The view then reuses the accessor of the source.
//!
//! How the [builder](@ref kwk_dev_builder) applies `kwk::offset` depends on the source:
//!
//! - for a scalar kind `T`, it moves the pointer of the source by `offset * sizeof(T)`, and gives
//!   the result to the view.
//! - for records, it gives the view both the pointer and the region of the source, and moves the
//!   offset of each fiber in the bundle.
//! - for function-backed sources, the view calls a callable that adds the offset to each slot it
//!   receives.
//!
//! Three restrictions apply to partial indices:
//!
//! - with parametric sinks, the constraint on `operator[]` refuses them.
//! - with associative collections, a `static_assert` inside the builder refuses `kwk::offset`.
//! - with records in blocks, a `KIWAKU_ASSUME` inside the builder checks that no axis runs from one
//!   block to the next in the view.
//!
//! @section kwk_dev_collection_slice Slice
//!
//! The third overload first converts each subscript to a slicer, inside the private member
//! `slicers`. `kwk::to_slicer` converts all subscripts that are not indices. Indices beside slicers
//! go through `accessor().locate`, like those of a partial index. A `KIWAKU_ASSUME` then checks
//! that the coordinate designates an element along that axis, and the index becomes a slicer over
//! this single coordinate, which gives the axis an extent equal to 1 in the slice. Slicers count
//! their bounds from 0, whatever the base index.
//!
//! Without a curve, slicing returns a re-based view:
//!
//! 1. `layout()[slicers...]` returns the first position that the slice contains, together with the
//!    layout of the slice (a shape and a stride).
//! 2. The offset equals \f$\sum_k p_k\,s_k\f$ for this first position \f$(p_k)\f$ and for the
//!    stride \f$(s_k)\f$ of the collection, and 0 when the slice is empty.
//! 3. The builder receives the same bag as for a partial index.
//!
//! With the table of 2 by 3, `t[_, 1]` starts at the position \f$(0, 1)\f$, which gives an offset
//! equal to 1, the shape \f$(2, 1)\f$, and the stride \f$(3, 1)\f$. With a table `m` of 3 by 4,
//! `m[2, kwk::slicer {1, 4, 2}]` starts at \f$(2, 1)\f$, which gives the offset
//! \f$2 \cdot 4 + 1 = 9\f$ and the shape \f$(1, 2)\f$.
//!
//! Curves compute slots from the coordinates that elements occupy in the table they cover, so
//! slices of such tables cannot be re-based. The private member `placed_view` builds a placed view
//! instead: it keeps the pointer of the source, and adds a
//! [placement](@ref kwk_dev_base_space), which combines a first position \f$(a_k)\f$ and a step
//! \f$(t_k)\f$ in the table. Coordinates \f$(p_k)\f$ in the view then designate the element
//! \f$(a_k + p_k\,t_k)\f$ in the table.
//!
//! - slicing stores, as placement, the first position and the step of each slicer.
//! - slicing a placed view \f$(a_k, t_k)\f$ by \f$(a'_k, t'_k)\f$ gives the placement
//!   \f$(a_k + a'_k\,t_k,\ t_k\,t'_k)\f$, which `placement().then` computes.
//! - the builder receives a bag made of `kwk::source = self`, the shape of the slice, the canonical
//!   stride for that shape, and the placement under `kwk::__::placed`. The slice of a table adds
//!   a region whose extents are the shape of the table, under `kwk::__::of_region`.
//!
//! With a table of 4 by 4 built with `kwk::morton`,
//! `t[kwk::slicer {0, 1, 1}, kwk::slicer {1, 4, 1}]` gets the placement \f$a = (0, 1)\f$,
//! \f$t = (1, 1)\f$. Its three elements are the elements \f$(0, 1)\f$, \f$(0, 2)\f$, and
//! \f$(0, 3)\f$ of the table, at the slots 1, 4, and 5 of the curve. When a view `outer` is placed
//! at \f$a = (0, 1)\f$, \f$t = (1, 1)\f$, slicing it as
//! `outer[kwk::slicer {1, 4, 2}, kwk::slicer {1, 3, 1}]` gives the placement \f$a = (1, 2)\f$,
//! \f$t = (2, 1)\f$.
//!
//! Coordinates that are constants inside a placement, as in `kwk::slicer {2_c, 4_c, 1_c}`, take no
//! storage. When run-time values slice a table with two axes, the placement stores four
//! `kwk::config::position_type`.
//!
//! The constraint on this overload refuses slicing a curve of records, a curve with a finder, and
//! a temporary table with a curve. A `static_assert` inside the builder refuses tables built over
//! a placed view, views that give a placed view another shape, and slices of associative
//! collections.
//!
//! A re-based slice gives its stride to the builder under `kwk::of_stride`, whose
//! [checks](@ref kwk_dev_builder_checks) refuse a negative step. A slicer with a negative step
//! therefore does not slice such a collection: a `static_assert` refuses a constant step, and a
//! `KIWAKU_ASSUME` a step known at run time. A placed view gives the builder the canonical stride
//! of its shape and stores the step in its placement, so the slice of a curve accepts a negative
//! step: over the Morton table of 4 by 4, `t[_, kwk::slicer {_, _, -1_c}]` reads each row from its
//! last element to its first.
//!
//! @section kwk_dev_collection_fields Field views
//!
//! `kwk::get<I>(c)` returns a view over the leaf `I` of a collection `c` of records: this view is a
//! scalar collection whose kind is the type of this leaf, and it reads the bytes of `c`. `I` counts
//! leaves in the flattened kind. The function gives the builder a bag with seven options:
//!
//! | Option | Value |
//! |--------|-------|
//! | `kwk::source` | `c->storage().data()` moved by the offset of the fiber `I` |
//! | `kwk::of_shape` | the shape of `c` |
//! | `kwk::of_stride` | `kwk::__::projected_stride`, the stride of `c` counted in elements of the leaf |
//! | `kwk::kind` | the type of the leaf |
//! | `kwk::storage_order` | the storage order of `c` |
//! | the topology | `kwk::__::fiber_t<Field, 0>` |
//! | the pipeline | the accessor of `c` |
//!
//! `projected_stride` reads the block levels from `c->region()` and divides how many bytes separate
//! two neighbors along each axis by the size of the leaf. An AoS table of 4
//! `kumi::tuple<int, double>` stores records of 16 bytes, where the fibers start at the bytes 0 and
//! 8. `kwk::get<0>` then returns a view of `int` with the stride \f$16 / 4 = 4\f$, and
//! `kwk::get<1>` a view of `double` with the stride \f$16 / 8 = 2\f$, which points 8 bytes after
//! the table does. With the SoA storage order, both views get the stride 1.
//!
//! Three limits apply to this function:
//!
//! - a `static_assert` refuses collections with a parametric sink.
//! - `projected_stride` checks that the size of the leaf divides how many bytes separate two
//!   neighbors along each axis whose extent is above 1, by a `static_assert` when the shape, the
//!   stride, and the block levels are constants, and by a `KIWAKU_ASSUME` otherwise.
//! - `kwk::concepts::collection` is the only constraint. Calls on scalar collections or on
//!   generators fail to compile inside the body, which needs a bundle, a region, and a storage.
//!
//! `std::tuple_size` and `std::tuple_element` are specialized for collections of records:
//! `std::tuple_size` equals that of the kind, the number of its fields, and the element `I` is the
//! type that `kwk::get<I>` returns for an lvalue, the view over leaf `I`. For a flat record, whose
//! fields are its leaves, `auto& [x, y] = c` therefore binds `x` and `y` to the field views of
//! `c`. Binding by value (`auto [x, y] = t`) does not compile for a table `t`.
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
//! view therefore tests `kwk::__::borrowable<Self>`: views over lvalues, or over collections that
//! do not own elements, are returned unchanged. Any other view is wrapped in a
//! `kwk::__::expiring_view<V>`, a class that provides neither copy, nor `operator->`, nor
//! `operator[]`. Such objects only serve as source for a table, while they are temporaries:
//!
//! - `kwk::table(kwk::source = std::move(t)[1])` compiles, and copies the row.
//! - `std::move(t)[1][0]` does not compile.
//! - `kwk::view(kwk::source = std::move(t)[1])` does not compile.
//! - `std::move(v)[1][0]` compiles for a view `v`.
//!
//! Tables built over a view copy the elements into a new region. The builder requires, by a
//! `KIWAKU_ASSUME`, that such views use the canonical stride for their shape: the row `t[1]` of a
//! row-major table satisfies this condition, and the column `t[_, 1]` does not.
//!
//! The table `t` below copies 2 by 3 `int` from the array `data`. `column` and `row` are views over
//! `t` that store one pointer each, while `clone` copies `t` and takes 24 bytes as `t` does.
//! Writing through `column` changes `t[0, 1]`, writing through `row` changes `t[1, 2]`, and writing
//! to `clone` changes neither `t` nor `data`.
//!
//! @include doc/developer/collection.cpp
//!
//! @section kwk_dev_collection_noexcept Exception specifications
//!
//! Two private constants determine `noexcept` for the three overloads. `path_nothrow` is true when
//! all these conditions are true:
//!
//! - the sink is not parametric.
//! - the shape and the stride are constants.
//! - the stages before the sink are `noexcept` (the static member `stages_nothrow` of the pipeline
//!   is true). Associative collections call no stage.
//! - for function-backed collections, the callable is nothrow copy constructible, and calling it
//!   with a `kwk::config::position_type` is `noexcept`.
//! - for associative collections, the finder declares `resolve` as `noexcept`.
//!
//! `rebase_nothrow` is true when `path_nothrow` is true and the region is linear, in which case
//! checking blocks cannot fail.
//!
//! | Call | `noexcept` when |
//! |------|-----------------|
//! | a full index, by indices or by a position of indices | `path_nothrow` |
//! | a partial index | `rebase_nothrow` |
//! | slicers | `rebase_nothrow`, and `kwk::to_slicer` is `noexcept` for every subscript that is not an index |
//!
//! For an AoSoA table whose shape is constant, `a[kumi::tuple {1, 1, 1}]` is `noexcept` whereas
//! `a[_, 1, _]` is not. Reading a table built with the shape `{4}`, a table built with
//! `kwk::morton`, or a generator over a lambda declared without `noexcept` is not `noexcept`
//! either.
//!
//! @section kwk_dev_collection_algorithms Iteration and algorithms
//!
//! Collections provide neither `begin()` nor `end()`. Instead, `c->indexes(d)` returns a
//! `kwk::slicer` over the positions along the flattened axis `d`, which range-based `for` loops
//! iterate. This range comes from the domain of the [accessor](@ref kwk_dev_accessor): it starts at
//! the base index, or `N` positions before it under `kwk::extend<N>`, and covers the halo on both
//! sides.
//!
//! `kwk::__::for_each(f, shape)`, defined in `kiwaku/detail/algorithm/for_each.hpp`, calls
//! `f(i...)` with the coordinates of each element in a shape. It runs one loop per flattened
//! extent, with the first axis outermost and indices that start at 0 and use the type
//! `kwk::config::index_type`. Shapes without extent call `f()` once. Calls are ordered by the shape
//! alone, independently of stride and storage order.
//!
//! | Algorithm | Effect | Constraint |
//! |-----------|--------|------------|
//! | `kwk::fill(c, value)` | `c[b + i...] = value` for the coordinates `i...` of each element of `c` | the elements of `c` are writable |
//! | `kwk::copy(out, in)` | `out[b + i...] = in[b' + i...]` for the coordinates `i...` of each element of `in` | the elements of `out` are writable |
//!
//! \f$b\f$ and \f$b'\f$ denote the base indices of the two collections, so each is addressed from
//! its own base. Elements are writable when the storage satisfies `kwk::concepts::writable_storage`
//! and neither the kind nor any leaf type is `const`. `kwk::copy` assigns records leaf by leaf.
//!
//! `kwk::copy` requires two equal shapes, which a `static_assert` compares when both are constants,
//! and a `KIWAKU_ASSUME` otherwise.
//!
//! Both algorithms write through `operator[]`, so each collection applies its own accessor: copying
//! from a row-major table to a table built with `kwk::morton` copies each element to the slot that
//! the curve assigns to that position. With associative collections, `operator[]` reads the first
//! coordinate as a key.
//!
//! `kwk::fill` is `noexcept` when writing an element is. `kwk::copy` is `noexcept` when both shapes
//! are constants and both reading and assigning an element are `noexcept`.
//!
//! @section kwk_dev_collection_extension New component
//!
//! New components are classes with a member function that returns the component, like `region()`
//! in `kwk::__::region_t`. Four places in the code depend on such a class:
//!
//! - `make_collection`, in the builder, concatenates the parts that form the pack. Each part is a
//!   tuple with one component, or an empty tuple when the collection lacks that component.
//! - `options()`, or `carried_space` in the builder, passes the component from a source to views
//!   that keep it.
//! - the copy constructor written out for tables copies each component that is not a blob, so new
//!   components must be copy constructible.
//! - traits detect components by a `requires` expression on the member, like
//!   `kwk::__::collection_function_backed_v`.
//!
//! New read paths are branches inside `resolve` or `resolve_index`, which such a trait selects, and
//! their condition belongs in `path_nothrow`.
