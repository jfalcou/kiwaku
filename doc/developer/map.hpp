//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#error This file is for documentation only - DO NOT INCLUDE

//! @page kwk_dev_map Map of a collection
//!
//! A **KIWAKU** collection is an object of one class, `kwk::collection<Opts...>`, whose template
//! parameters are its component types. A component is a small class that stores one fact about the
//! elements, such as their location in memory or their number along each axis.
//! A table, a view, and a generator differ only in their components.
//!
//! A component is built once, by the [builder](@ref kwk_dev_builder), from the options of the
//! call that creates the collection. After that, `operator[]` reads an element of a table or of
//! a view by a chain of three components. The accessor maps the position to a slot, the rank of
//! the element in memory. The topology maps the slot to the byte of each field, which is
//! `slot * sizeof(T)` for a scalar kind `T`. The storage gives the pointer these bytes are
//! counted from.
//!
//! Four kinds of collection read an element by another [path](@ref kwk_dev_collection_read):
//!
//! - a generator, whose callable computes the element from the slot.
//! - a collection with a finder, which maps a key to the slot.
//! - the slice of a curve, whose placement gives the position of the element in the curve's table.
//! - a collection of records in blocks, whose topology takes the coordinates and the stride in
//!   place of a slot.
//!
//! The table `t` is built by
//! `kwk::table(kwk::shape {2_c, 4_c}, kwk::as<kumi::tuple<float, double>>())`: its kind is the
//! record of a `float` and a `double`, over the shape \f$(2, 4)\f$. Its stride is
//! \f$(4, 1)\f$. Without the option `kwk::storage_order`, its storage order is
//! `kwk::order::row_major`, whose type is also the type of `kwk::order::soa`: the 96 bytes of `t`
//! contain the eight `float` values, then the eight `double` values.
//!
//! The accessor of `t` has one stage, the affine sink `kwk::__::affine_t`, which computes the
//! slot \f$\sum_k p_k\,s_k\f$ from the position \f$(p_k)\f$ and the stride \f$(s_k)\f$.
//!
//! A fiber pairs a field's type with the byte offset at which the field's values start. The
//! topology of `t` is a bundle, which has one fiber per field.
//!
//! @htmlinclude[block] developer/read-path.svg
//!
//! @section kwk_dev_map_components Components
//!
//! A collection's pack contains the components that the options of its call select, in the
//! [order that the builder sets](@ref kwk_dev_builder_pack):
//!
//! | Component | Fact it stores | Class | Page |
//! |-----------|----------------|-------|------|
//! | storage | the bytes of the elements, owned by a table and borrowed by a view | `kwk::__::blob_t` | [Storage](@ref kwk_dev_storage) |
//! | region | the block levels of a record, or the extents of the table a slice of a curve comes from | `kwk::__::region_t` | [Base space](@ref kwk_dev_base_space) |
//! | layout | the shape and the stride | `kwk::__::layout_t` | [Shape and stride](@ref kwk_dev_extents), [Layout](@ref kwk_dev_layout) |
//! | topology | the type and the first byte of each field | `kwk::__::fiber_t`, `kwk::__::bundle_t` | [Record](@ref kwk_dev_record) |
//! | axes | the identifier of each axis | `kwk::__::axes_t` | [Layout](@ref kwk_dev_layout_axes) |
//! | accessor | the stages that map a position to a slot | `kwk::pipeline` | [Accessor](@ref kwk_dev_accessor) |
//! | placement | the first position and the step of a slice in the table of a curve | `kwk::__::placement_t` | [Base space](@ref kwk_dev_base_space_placement) |
//! | finder | the keys of an associative collection | `kwk::__::associative_option` | [Accessor](@ref kwk_dev_accessor_finder) |
//! | callable | the function that computes the elements of a generator | `kwk::__::callable_option` | [Collection](@ref kwk_dev_collection_read), [Builder](@ref kwk_dev_builder_steps) |
//! | kind | the type of an element | `kwk::__::kind_option` | [Record](@ref kwk_dev_record_kind) |
//! | order | the storage order | `kwk::storage_order_option` | [Layout](@ref kwk_dev_layout_order) |
//!
//! A component whose values are constants of its type is an empty class, and occupies no storage
//! in the collection. In the pack of `t`, the storage takes 96 bytes inside the table. The bundle
//! stores the start offset of each of its two fibers, and these two offsets take 16 bytes. Every
//! other component is empty, and the size of `t` is 112 bytes.
//!
//! ```{.unparsed}
//!  kwk::collection< blob_t<stack_allocator<96, 8>>                         storage
//!                 , region_t<>                                             region
//!                 , layout_t< shape_t<std::uint8_t {2}, std::uint8_t {4}>  layout
//!                           , stride_t<std::uint8_t {4}, std::uint8_t {1}>>
//!                 , bundle_t<kumi::tuple<float, double>, soa, ...>         topology
//!                 , axes_t<axis_<0>, axis_<1>>                             axes
//!                 , pipeline<affine_t>                                     accessor
//!                 , kind_option<kumi::tuple<float, double>>                kind
//!                 , storage_order_option<>                                 order
//!                 >
//! ```
//!
//! `2_c` and `4_c` are constants of type `std::uint8_t`. The shape and stride types keep them as
//! template arguments of this type.
//!
//! `storage_order_option<>` has its default arguments, `kwk::__::row_major_mapping` and
//! `kwk::soa`.
//!
//! @section kwk_dev_map_headers Headers
//!
//! Every header is under `include/kiwaku`, and `kiwaku/kiwaku.hpp` includes them all. Each
//! folder in the table but `kiwaku/detail` has, beside it, a header with the same name that
//! includes the folder's headers: `kiwaku/memory.hpp` for `kiwaku/memory`. The folders
//! `kiwaku/memory/allocators` and `kiwaku/memory/algorithms` have one too, and a new header needs
//! an include line in its folder's header.
//!
//! | Folder | Content |
//! |--------|---------|
//! | `kiwaku/container` | the class `kwk::collection`, the builder, the factories `kwk::table`, `kwk::view`, and `kwk::generator`, the lifetime of the elements of a table |
//! | `kiwaku/settings` | the options and the bag, `kwk::options` |
//! | `kiwaku/settings/source` | `source_option.hpp`, which declares `kwk::config::preprocess_source`, and one header per origin of the elements: a value of `kwk::source` (pointer, array, range, tuple of pointers, collection), the initializer list of `kwk::table`, and the callable of `kwk::callable` |
//! | `kiwaku/memory` | the blob with its three backends, the allocators, `kwk::copy`, and `kwk::fill` |
//! | `kiwaku/utility/layout` | the shape and the stride, with the storage order and the axes |
//! | `kiwaku/utility/modifiers` | the slicer and the tiler |
//! | `kiwaku/utility/numeric` | the integers of a shape and of a slicer: `kwk::fixed`, `kwk::_`, `kwk::end`, and `kwk::ratio` |
//! | `kiwaku/utility/topology` | the fiber, the bundle, the region, the placement, and `trivialization.hpp`, whose functions compute the bytes of a record |
//! | `kiwaku/utility/accessor` | the pipeline, its stages, and the finder |
//! | `kiwaku/concepts`, `kiwaku/traits` | the concepts and the traits of the public interface |
//! | `kiwaku/detail` | the code no other folder owns: the compressed tuple, the identifiers of the options, the flattening of a record |
//!
//! The header comments make up the reference of the user documentation: an entry names its group
//! with the Doxygen command `ingroup`, and `doc/reference.hpp` lists the groups.
//!
//! The namespace `kwk::__` contains the implementation. Its names appear in user code only in
//! library extensions, for example `kwk::__::pointer_option` in a new
//! [source](@ref kwk_dev_builder_sources). Every component class is in this namespace, except
//! `kwk::pipeline` and `kwk::storage_order_option`. A component class that users name in their
//! code has a public alias: `kwk::shape` is `kwk::__::shape_t`. The public interface is in the
//! namespace `kwk`.
//!
//! @section kwk_dev_map_tests Tests
//!
//! The folder `test` contains the tests and the examples:
//!
//! - `test/unit` contains the unit tests, in folders named after the header folders.
//! - `test/unit/collection` contains the tests of whole collections.
//! - `test/failure` contains one file per call that must not compile.
//! - `test/doc/developer` contains the developer page examples.
//!
//! @section kwk_dev_map_order Reading order
//!
//! The reading order starts at the bytes of a collection and ends at the class a user names:
//!
//! | Page | Subject |
//! |------|---------|
//! | [Storage](@ref kwk_dev_storage) | the blob, its backends, and the allocators |
//! | [Shape and stride](@ref kwk_dev_extents) | the extents, the steps, and the integers that are constants of a type |
//! | [Layout](@ref kwk_dev_layout) | the pair of a shape and a stride, its slices, and the storage order |
//! | [Base space](@ref kwk_dev_base_space) | the region of a table of records, and the placement of a view in the table of a curve |
//! | [Record](@ref kwk_dev_record) | the kind, the fiber, the bundle, and the byte of a field |
//! | [Accessor](@ref kwk_dev_accessor) | the pipeline, its stages, and the finder |
//! | [Builder](@ref kwk_dev_builder) | the options, the bag, and the computation of every component |
//! | [Collection](@ref kwk_dev_collection) | the class, its subscripts, its views, and the lifetime of its elements |
//! | [Mathematical foundations](@ref kwk_dev_foundations) | the theory the vocabulary comes from |
//! | [Rationale](@ref kwk_dev_rationale) | the design decisions and their reasons |
