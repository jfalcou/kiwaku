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
//! A collection of **KIWAKU** is an object of one class, `kwk::collection<Opts...>`, whose
//! template parameters are the types of its components. A component is a small class that stores
//! one fact about the elements, such as the place of their bytes or their number along each axis.
//! A table, a view, and a generator differ by their components alone.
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
//! - the slice of a curve, whose placement gives the place of the element in the table of the
//!   curve.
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
//! slot \f$\sum_k p_k\,s_k\f$ from the position \f$(p_k)\f$ and the stride \f$(s_k)\f$. A fiber
//! is the type of one field with the byte where its values start, and the topology of `t` is a
//! bundle, which has one fiber per field.
//!
//! ```{.unparsed}
//!  t[1, 2]
//!     |
//!     |  position (1, 2)
//!     v
//!  +----------+   kwk::pipeline<affine_t>
//!  | accessor |   slot = 1 * 4 + 2 * 1 = 6
//!  +----------+   with the shape (2, 4) and the stride (4, 1) of the layout
//!     |
//!     |  slot 6
//!     v
//!  +----------+   bundle of two fibers, the float from byte 0 and the double from byte 32
//!  | topology |   byte of the float  =  0 + 6 * 4 = 24
//!  +----------+   byte of the double = 32 + 6 * 8 = 80
//!     |
//!     |  bytes 24 and 80
//!     v
//!  +----------+   0      4        24     28     32     40        80     88     96
//!  | storage  |   +------+-- // --+------+------+------+-- // --+------+------+
//!  +----------+   |  f   |        |  f   |  f   |  d   |        |  d   |  d   |
//!     |           +------+-- // --+------+------+------+-- // --+------+------+
//!     v                            slot 6                        slot 6
//!  kumi::tuple<float&, double&>
//! ```
//!
//! @section kwk_dev_map_components Components
//!
//! The components of a collection are its pack, in the order of this table:
//!
//! | Component | Fact it stores | Present | Described in |
//! |-----------|----------------|---------|--------------|
//! | storage | the bytes of the elements, owned by a table and borrowed by a view | unless the elements are computed | [Storage](@ref kwk_dev_storage) |
//! | region | the block levels of a record, or the extents of the table a slice of a curve comes from | for a record, and in a slice of a curve | [Base space](@ref kwk_dev_base_space) |
//! | layout | the shape and the stride | always | [Shape and stride](@ref kwk_dev_extents), [Layout](@ref kwk_dev_layout) |
//! | topology | the type and the first byte of each field | always | [Record](@ref kwk_dev_record) |
//! | axes | the identifier of each axis | always | [Layout](@ref kwk_dev_layout_axes) |
//! | accessor | the stages that map a position to a slot | always | [Accessor](@ref kwk_dev_accessor) |
//! | placement | the first position and the step of a slice in the table of a curve | in such a slice | [Base space](@ref kwk_dev_base_space_placement) |
//! | finder | the keys of an associative collection | with `kwk::finder` | [Accessor](@ref kwk_dev_accessor_finder) |
//! | callable | the function that computes the elements of a generator | with `kwk::callable` | [Collection](@ref kwk_dev_collection_read), [Builder](@ref kwk_dev_builder_steps) |
//! | kind | the type of an element | always | [Record](@ref kwk_dev_record_kind) |
//! | order | the storage order | always | [Layout](@ref kwk_dev_layout_order) |
//!
//! A component whose values are constants of its type is an empty class, and takes no byte in
//! the collection. In the pack of `t`, the storage is 96 bytes inside the table, and the bundle
//! stores the first byte of each of its two fibers, 16 bytes. Every other component is empty,
//! and the size of `t` is 112 bytes.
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
//! `2_c` and `4_c` are constants of type `std::uint8_t`, which the types of the shape and of the
//! stride keep. `storage_order_option<>` has its default arguments, `kwk::__::row_major_mapping`
//! and `kwk::soa`.
//!
//! The [Collection](@ref kwk_dev_collection_pack) page has the class of each component and the
//! member that returns it.
//!
//! @section kwk_dev_map_headers Headers
//!
//! Every header is under `include/kiwaku`, and `kiwaku/kiwaku.hpp` includes them all. Each
//! folder of the table but `kiwaku/detail` has a header of its own name beside it,
//! `kiwaku/memory.hpp` for `kiwaku/memory`, which includes the headers of the folder. The
//! folders `kiwaku/memory/allocators` and `kiwaku/memory/algorithms` have one too, and a new
//! header takes an include line in the header of its folder.
//!
//! | Folder | Content |
//! |--------|---------|
//! | `kiwaku/container` | the class `kwk::collection`, the builder, the factories `kwk::table`, `kwk::view`, and `kwk::generator`, the lifetime of the elements of a table |
//! | `kiwaku/settings` | the options and the bag, `kwk::options` |
//! | `kiwaku/settings/source` | `source_option.hpp`, which declares `kwk::config::preprocess_source`, and one header per origin of the elements: a value of `kwk::source` (pointer, array, range, tuple of pointers, collection), the initializer list of `kwk::table`, and the callable of `kwk::callable` |
//! | `kiwaku/memory` | the blob with its three backends, the allocators, `kwk::copy`, and `kwk::fill` |
//! | `kiwaku/utility/layout` | the shape, the stride, the storage order, and the axes |
//! | `kiwaku/utility/modifiers` | the slicer and the tiler |
//! | `kiwaku/utility/numeric` | the integers of a shape and of a slicer: `kwk::fixed`, `kwk::_`, `kwk::end`, and `kwk::ratio` |
//! | `kiwaku/utility/topology` | the fiber, the bundle, the region, the placement, and `trivialization.hpp`, whose functions compute the bytes of a record |
//! | `kiwaku/utility/accessor` | the pipeline, the quantizers, the boundaries, the sinks, and the finder |
//! | `kiwaku/concepts`, `kiwaku/traits` | the concepts and the traits of the public interface |
//! | `kiwaku/detail` | the code no other folder owns: the compressed tuple, the identifiers of the options, the flattening of a record |
//!
//! The unit tests are under `test/unit`, in folders named after those of the headers, beside
//! `test/unit/collection`, which tests whole collections. `test/failure` has one file per call
//! that must not compile, and `test/doc/developer` has the examples of the developer pages. The
//! reference of the user documentation is the comments of the headers: an entry names its group
//! with the doxygen command `ingroup`, and `doc/reference.hpp` lists the groups.
//!
//! The namespace `kwk::__` contains the implementation, which the code of a user names only to
//! extend the library, as a new [source](@ref kwk_dev_builder_sources) names
//! `kwk::__::pointer_option`. The class of each component is in it, `kwk::pipeline` and
//! `kwk::storage_order_option` aside, behind a public alias when a user writes its type:
//! `kwk::shape` is `kwk::__::shape_t`. The public interface is in the namespace `kwk`.
//!
//! @section kwk_dev_map_order Reading order
//!
//! The pages are ordered from the bytes of a collection to the class a user names:
//!
//! | Page | Subject |
//! |------|---------|
//! | [Storage](@ref kwk_dev_storage) | the blob, its backends, and the allocators |
//! | [Shape and stride](@ref kwk_dev_extents) | the extents, the steps, and the integers that are constants of a type |
//! | [Layout](@ref kwk_dev_layout) | the pair of a shape and a stride, its slices, and the storage order |
//! | [Base space](@ref kwk_dev_base_space) | the region of a table of records, the table of a curve, and the placement of a view in it |
//! | [Record](@ref kwk_dev_record) | the kind, the fiber, the bundle, and the byte of a field |
//! | [Accessor](@ref kwk_dev_accessor) | the pipeline, its stages, and the finder |
//! | [Builder](@ref kwk_dev_builder) | the options, the bag, and the computation of every component |
//! | [Collection](@ref kwk_dev_collection) | the class, its subscripts, its views, and the lifetime of its elements |
//! | [Mathematical foundations](@ref kwk_dev_foundations) | the theory the vocabulary comes from |
//! | [Rationale](@ref kwk_dev_rationale) | the design decisions and their reasons |
