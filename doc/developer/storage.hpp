//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#error This file is for documentation only - DO NOT INCLUDE

//! @page kwk_dev_storage Storage
//!
//! Collections store their elements' bytes in their storage. The storage is an object of type
//! `kwk::blob<Storage>` and is the first component of the collection's pack.
//!
//! A region is the part of memory that a collection reads. The blob gives the address where the
//! region starts, and the topology of the [collection](@ref kwk_dev_collection) receives `data()`
//! and a slot, and computes where the element starts. Element types therefore belong to the
//! topology.
//!
//! The [base space](@ref kwk_dev_base_space) is this region together with the structure of its
//! block levels. The component `kwk::__::region_t` describes this structure. In the
//! [mathematical foundations](@ref kwk_dev_foundations), the storage corresponds to the memory of
//! the base space: bytes without any structure.
//!
//! Each blob derives from one of three backends. A backend is a class that contains either the
//! region or a pointer to it, and that frees the region if it owns it.
//!
//! @htmlinclude[block] developer/storage-backends.svg
//!
//! | Backend | Region | Collection |
//! |---------|--------|------------|
//! | `kwk::stack_blob<Size, Alignment>` | an array of bytes inside the collection object | a table |
//! | `kwk::heap_blob` | memory obtained from an allocator | a table |
//! | `kwk::shallow_blob<Mutable>` | the memory of the source | a view |
//!
//! Tables own their region, in which they build their elements and which they free, whereas views
//! borrow their source's region. Collections whose elements are computed by a callable
//! contain no storage component.
//!
//! `kiwaku/memory/blob.hpp` defines the class `kwk::__::blob_t` and the alias `kwk::blob`, while
//! the folder `kiwaku/memory/blob` contains the three backends and the folder
//! `kiwaku/memory/allocators` contains the allocators. `kiwaku/concepts/allocator.hpp` defines the
//! concept `kwk::concepts::allocator`, `kiwaku/settings/allocator.hpp` defines the option
//! `kwk::allocator`, and the function `kwk::__::make_storage` in
//! `kiwaku/container/builder/storage.hpp` selects the backend.
//!
//! @section kwk_dev_storage_blob Blob
//!
//! `kwk::blob<Storage>` aliases `kwk::__::blob_t<Storage>`, whose parameter `Storage` selects the
//! backend through `kwk::__::as_storage_t`. The builder
//! [selects `Storage`](@ref kwk_dev_storage_selection) from the call options.
//!
//! Reads of [record](@ref kwk_dev_record) fields go through the collection's bundle, which adds
//! each field's offset to `data()`. A blob gives the region's address, and is not a product type
//! with one member per field.
//!
//! @section kwk_dev_storage_backends Backends
//!
//! `blob_t` calls its backend's members `get()` and `swap`. `kwk::stack_blob`, `kwk::heap_blob`,
//! and `kwk::shallow_blob` provide both members, and differ in what they store and how they copy:
//!
//! | | `kwk::stack_blob<Size, Alignment>` | `kwk::heap_blob` | `kwk::shallow_blob<Mutable>` |
//! |-|------------------------------------|------------------|------------------------------|
//! | Data members | `data_`, an array of bytes | `allocator`, a `kwk::any_allocator`, and `base_`, a `std::byte*` | `base_`, a pointer |
//! | Size | the size of the array | two pointers | one pointer |
//! | Copy | the bytes | deleted | the pointer |
//! | Move | the bytes | the allocator and the pointer, which becomes null in the source | the pointer |
//! | Destructor | none | frees the region | none |
//! | `get()` | the address of `data_`, which is the address of the object | `base_` | `base_` |
//! | `swap` | byte by byte | the allocators and the pointers | the pointers |
//!
//! The builder value-initializes a stack table's blob, so each byte of its region is initially 0,
//! whereas a heap region initially contains the bytes that the allocator returned.
//!
//! @section kwk_dev_storage_allocators Allocators
//!
//! `kiwaku/memory/allocators.hpp` includes the four headers of the folder
//! `kiwaku/memory/allocators`, and two of their types model `kwk::concepts::allocator`:
//!
//! | Type | Object | Header | Models the concept | Use |
//! |------|--------|--------|--------------------|-----|
//! | `kwk::heap_allocator` | `kwk::heap` | `heap_allocator.hpp` | yes | aligned allocation on the heap |
//! | `kwk::any_allocator` | | `any_allocator.hpp` | yes | type erasure of an allocator |
//! | `kwk::stack_allocator<Size, Alignment>` | `kwk::stack<Size, Alignment>` | `stack_allocator.hpp` | no | the `Storage` of a blob with the stack backend |
//! | `kwk::__::default_allocator` | `kwk::__::deduce_allocator` | `allocator.hpp` | no | the option `kwk::table` appends to its bag |
//!
//! `kwk::heap_blob` stores its allocator as a `kwk::any_allocator`, which owns a copy of the
//! erased allocator inside a `model_t<A>`.
//!
//! @htmlinclude[block] developer/storage-any-allocator.svg
//!
//! `kwk::heap_blob` moves the allocator that it receives into its member `allocator`.
//! `get_allocator()` returns a copy of that member, and copying a `kwk::any_allocator` clones its
//! `model_t<A>`. Each blob therefore owns its own `model_t<A>`.
//!
//! The constructor and the assignment of a `kwk::any_allocator` from another type require a model
//! of the concept.
//!
//! `allocate` or `deallocate` fails a `KIWAKU_ASSERT` on a `kwk::any_allocator` that erases no
//! allocator, as a default-constructed or moved-from one does.
//!
//! The option `kwk::allocator = a` only accepts models of the concept, because its `operator=` is
//! deleted for any other type, so `kwk::allocator = kwk::stack<16, 4>` does not compile. The
//! builder gives the option's object `a` to the blob, so the region's allocator is a copy of `a`
//! with its state.
//!
//! @section kwk_dev_storage_selection Backend selection
//!
//! The [builder](@ref kwk_dev_builder) creates the storage inside `kwk::__::storage_part`, which
//! calls `kwk::__::make_storage`. The backend depends on this function's template arguments, which
//! are types, and never on values.
//!
//! `kwk::table` appends `kwk::__::deduce_allocator` to each call's bag, whereas `kwk::view` passes
//! its bag unchanged. `make_storage` tests the bag's options from top to bottom:
//!
//! | Option in the bag | Storage type | Backend |
//! |-------------------|--------------|---------|
//! | `kwk::callable` | none | |
//! | `kwk::allocator = a`, of type `A` | `kwk::blob<A>` | heap |
//! | `deduce_allocator`, with a static shape and stride and `bytes <= stack_limit()` | `kwk::blob<kwk::stack_allocator<bytes, align>>` | stack |
//! | `deduce_allocator` otherwise | `kwk::blob<kwk::heap_allocator>` | heap |
//! | `kwk::source` alone, a pointer to const | `kwk::blob<kwk::shallow_blob<false>>` | borrowed |
//! | `kwk::source` alone otherwise | `kwk::blob<kwk::shallow_blob<true>>` | borrowed |
//!
//! Bags containing `kwk::callable` produce no storage, except in tables whose source is a
//! collection with a generator. Such tables allocate a region and fill it from that generator.
//!
//! Given `float data[7]`, a `float const` array `cdata`, an allocator `a` of type `A`, and a
//! callable `f`, these calls produce the following storage types:
//!
//! | Call | Storage type |
//! |------|--------------|
//! | `kwk::view(kwk::source = data, kwk::shape {7_c})` | `kwk::blob<kwk::shallow_blob<true>>` |
//! | `kwk::view(kwk::source = cdata, kwk::shape {7_c})` | `kwk::blob<kwk::shallow_blob<false>>` |
//! | `kwk::table(kwk::source = data, kwk::shape {7_c})` | `kwk::blob<kwk::stack_allocator<28, alignof(float)>>` |
//! | `kwk::table(kwk::source = data, kwk::shape {7})` | `kwk::blob<kwk::heap_allocator>` |
//! | `kwk::table(kwk::source = data, kwk::shape {7_c}, kwk::allocator = kwk::heap)` | `kwk::blob<kwk::heap_allocator>` |
//! | `kwk::table(kwk::shape {4_c}, kwk::allocator = a)` | `kwk::blob<A>` |
//! | `kwk::table(kwk::shape {512_c}, kwk::as<double>())` | `kwk::blob<kwk::stack_allocator<4096, alignof(double)>>` |
//! | `kwk::table(kwk::shape {513_c}, kwk::as<double>())` | `kwk::blob<kwk::heap_allocator>` |
//! | `kwk::generator(f, kwk::shape {4_c})` | none |
//!
//! Because `kwk::allocator` is tested before the region size, tables that combine a static shape
//! with `kwk::allocator = kwk::heap` allocate on the heap yet keep their static shape. Only
//! `deduce_allocator` selects the stack backend.
//!
//! `make_storage` reads the bag and never the factory: `kwk::view` accepts `kwk::allocator`, and
//! such calls return collections that own a new region.
//!
//! Borrowed regions start at the pointer that the function `source_pointer` returns for the source:
//!
//! | Source | Pointer |
//! |--------|---------|
//! | a pointer, an array, or a contiguous range | the `data()` of the source |
//! | a tuple of pointers, one per field | the first pointer of the tuple |
//! | a collection | the `storage().data()` of the collection |
//!
//! `kwk::__::check_pointer_source` checks that a tuple's pointers belong to one region laid out as
//! the [base space](@ref kwk_dev_base_space) defines, and its assertion fails when they do not.
//!
//! Pointers to `const` select the backend `kwk::shallow_blob<false>`. Views over `const`
//! collections also take this backend, since `data()` returns `std::byte const*` on `const` blobs.
//!
//! Views at an [offset](@ref kwk_dev_builder_view_offset), slices included, borrow their source's
//! pointer moved by the offset. `kwk::__::rebased_value_source` computes this moved pointer.
//!
//! @section kwk_dev_storage_region Bytes and alignment of a region
//!
//! To compute how many bytes an owned region spans, the builder calls
//! `kwk::region_bytes<Kind, Order>(shape, stride)`, defined in `kiwaku/utility/topology.hpp`. For
//! a scalar kind `T`, given the shape's extents \f$(e_k)\f$ and the
//! [stride's](@ref kwk_dev_extents) steps \f$(s_k)\f$,
//!
//! \f[
//!   \mathrm{bytes} = \mathrm{cosize} \cdot \mathrm{sizeof}(T),
//!   \qquad \mathrm{cosize} = 1 + \sum_k (e_k - 1)\,s_k,
//! \f]
//!
//! except that an extent equal to 0 makes the cosize 0. The cosize counts the slots from the first
//! element to the last one, and therefore exceeds the number of elements whenever the stride leaves
//! gaps.
//!
//! | Kind | Shape | Stride | Cosize | Bytes |
//! |------|-------|--------|--------|-------|
//! | `float` | \f$(2, 3)\f$ | \f$(3, 1)\f$ | \f$1 + 1 \cdot 3 + 2 \cdot 1 = 6\f$ | 24 |
//! | `int` | \f$(2, 3)\f$ | \f$(4, 1)\f$ | \f$1 + 1 \cdot 4 + 2 \cdot 1 = 7\f$ | 28 |
//!
//! For records, this number depends on the storage order and on the block levels of the
//! [base space](@ref kwk_dev_base_space).
//!
//! Owned regions are aligned on `kwk::__::kind_alignment_v<Kind>`, defined in
//! `kiwaku/settings/kind.hpp`.
//!
//! | Backend | Bytes | Alignment |
//! |---------|-------|-----------|
//! | stack | the argument `Size`: `region_bytes` over a default-constructed shape and stride, at compile time | the argument `Alignment` |
//! | heap | `region_bytes` over the shape and the stride of the call, at run time | passed to `allocate`, and raised by `kwk::heap` to `alignof(std::max_align_t)` at least |
//! | borrowed | none | none: the pointer is stored as the source gives it |
//!
//! Tables of shape `kwk::shape {3}` whose kind is a type declared `alignas(4096)` therefore
//! allocate their heap region at a multiple of 4096, and so do their copies.
//!
//! The builder never sizes borrowed regions, and a view whose cosize exceeds its source's element
//! count breaks a [builder precondition](@ref kwk_dev_builder_checks).
//!
//! Bags containing `deduce_allocator` place the region inside the collection object if
//! `kwk::__::inline_region_v` is true. This trait is true when both the shape and the stride have
//! fully static types and the region spans no more bytes than `kwk::config::stack_limit()` returns:
//!
//! | `stack_limit()` | Table of `double` | Bytes | Backend |
//! |-----------------|-------------------|-------|---------|
//! | 4096 | `kwk::shape {512_c}` | 4096 | stack |
//! | 4096 | `kwk::shape {513_c}` | 4104 | heap |
//! | 64 | `kwk::shape {2_c, 4_c}` | 64 | stack |
//! | 64 | `kwk::shape {3_c, 3_c}` | 72 | heap |
//!
//! @section kwk_dev_storage_ownership Table and view
//!
//! Scalar collections built from a source and a shape alone contain no data members besides the
//! storage and the extents that a dynamic [shape](@ref kwk_dev_extents) stores. On platforms where
//! pointers and extents occupy 8 bytes each, collections over `float data[7]` have these sizes:
//!
//! | Collection | Storage | Extents | `sizeof` of the collection |
//! |------------|---------|---------|----------------------------|
//! | view, `kwk::shape {7_c}` | one pointer | none | 8 |
//! | view, `kwk::shape {7}` | one pointer | one | 16 |
//! | table, `kwk::shape {7_c}` | 28 bytes | none | 28 |
//! | table, `kwk::shape {7}` | two pointers | one | 24 |
//! | generator of a callable without state, `kwk::shape {7_c}` | none | none | 1 |
//!
//! `kwk::__::cell_lifetime` selects how a table
//! [copies, moves, and destroys](@ref kwk_dev_collection_lifetime) its elements. It evaluates
//! `kwk::__::owning_blob_v` and `kwk::__::stack_blob_v` over the table's components, and tests
//! whether the leaves of the table's kind are trivially copyable and trivially destructible.
//!
//! `kwk::__::owning_collection_v` reads the member `owning` of the storage. Owning collections that
//! are rvalues, such as temporary tables, do not model `kwk::__::borrowable`, and a `kwk::view`
//! over such a source does not compile.
//!
//! `kwk::storage_of_t<C>` names the type of the blob that collections of type `C` contain, and
//! does not exist for collections without storage.
//!
//! The function `report` below prints the size of a collection, then the member `owning` of its
//! storage type, then 1 if `data()` points inside the collection object. Assigning through the view
//! `v` afterwards changes the array `data`, whereas assigning to the table `t` only changes the
//! bytes of the table.
//!
//! @include doc/developer/storage.cpp
//!
//! @section kwk_dev_storage_algorithms Memory algorithms
//!
//! The folder `kiwaku/memory/algorithms` defines `kwk::copy(out, in)` and `kwk::fill(c, value)`,
//! which visit the shape's positions through `operator[]`. Both functions use a concept and three
//! traits that `kiwaku/memory/utils.hpp` defines. The concept `kwk::__::writable_cells` constrains
//! the collection that these functions write. The traits `kwk::__::static_shape_v`,
//! `kwk::__::nothrow_cell_write_v`, and `kwk::__::nothrow_cell_copy_v` determine these functions'
//! exception specifications.
//!
//! The builder fills a new table from its source with one `std::memcpy` to `data()` when three
//! conditions hold:
//!
//! - the kind `T` is scalar and trivially copyable.
//! - the source is one pointer.
//! - the stride is the static stride of the storage order, or the table has a finder.
//!
//! The `std::memcpy` copies \f$\mathrm{size} \cdot \mathrm{sizeof}(T)\f$ bytes, so it copies 28
//! bytes for a table of seven `float` values. When a condition fails, the builder constructs the
//! elements one by one instead.
//!
//! @section kwk_dev_storage_extension New backend and new allocator
//!
//! A new backend is a class that provides the members `get()` and `swap`. Adding one requires
//! changes in four places:
//!
//! - `kwk::__::as_storage` needs another partial specialization, for the type `Storage` that
//!   selects the backend.
//! - `blob_t` needs another constructor if the backend takes arguments that the existing ones do
//!   not accept.
//! - `make_storage` needs another branch.
//! - `collection::uninitialized_option` builds storage for copies. It default-constructs stack
//!   blobs and calls `get_allocator()` on every other owning blob. `blob_t` declares this
//!   member for the backend `kwk::heap_blob` alone, so another owning backend needs its own branch
//!   in that function.
//!
//! New allocators are types accompanied by two free functions, `allocate` and `deallocate`, that
//! argument-dependent lookup finds. Tables receive a new allocator through `kwk::allocator`. The
//! library code that uses an allocator imposes four conditions on it:
//!
//! - `allocate(a, size, alignment)` returns a `void*` to `size` bytes aligned on `alignment`. A
//!   failure is either an exception or a null pointer. A null pointer fails an assertion in
//!   `kwk::heap_blob` unless `size` equals 0.
//! - `deallocate(a, ptr)` receives the pointer without its size.
//! - both functions take the allocator as `A&` or as `A const&`, since the library calls them on
//!   the copy that `model_t<A>` stores. The functions of `kwk::heap_allocator` take `A const&`,
//!   which also accepts the `constexpr` object `kwk::heap`.
//! - the types are copy constructible and copy assignable, because `kwk::any_allocator` copies the
//!   allocator with its state, and `kwk::options` assigns its options. A reference or a `const`
//!   member makes the type not copy assignable, whereas a pointer to an arena leaves it copy
//!   assignable.
//!
//! Each **KIWAKU** allocator has its header in `kiwaku/memory/allocators`, with an include line in
//! `kiwaku/memory/allocators.hpp`.
//!
//! The allocator `tracer` below prints each request before passing it to `kwk::heap`:
//!
//! - a table of \f$2 \times 3\f$ `int` values requests 24 bytes aligned on 4.
//! - the same table built with the stride \f$(4, 1)\f$ requests 28 bytes.
//! - copying the first table requests 24 bytes from a copy of its allocator.
//!
//! @include doc/developer/allocation.cpp
