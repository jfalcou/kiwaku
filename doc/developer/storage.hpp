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
//! Collections store the bytes of their elements in their storage, an object of type
//! `kwk::blob<Storage>` that comes first among the components of their pack.
//!
//! Blobs give the address where a region starts, a region being the part of memory that a
//! collection reads, and they store neither how many bytes this region spans nor how these bytes
//! are aligned. Element types belong to the topology of the [collection](@ref kwk_dev_collection):
//! reading an element passes `data()` and a slot to the topology, which computes where the element
//! starts. In the [mathematical foundations](@ref kwk_dev_foundations), the storage corresponds to
//! the memory of the base space: bytes without any structure.
//!
//! Each blob derives from one of three backends, the classes that contain either the region or a
//! pointer to it, and that free the regions they own.
//!
//! ```{.unparsed}
//!  kwk::stack_blob<Size, Alignment>    kwk::heap_blob               kwk::shallow_blob<Mutable>
//!
//!  collection object                   collection object            collection object
//!  +-------------------------+         +-----------+-------+        +-------+
//!  | b b b b b b b b b ... b |         | allocator | base_ |        | base_ |
//!  +-------------------------+         +-----------+---|---+        +---|---+
//!    Size bytes, in the object                         |                |
//!                                                      v                v
//!                                      [ b b b b b b ... b ]        [ b b b b b b ... b ]
//!                                      allocated and freed          memory of the source,
//!                                      by the blob                  freed by its owner
//! ```
//!
//! | Backend | Region | Collection |
//! |---------|--------|------------|
//! | `kwk::stack_blob<Size, Alignment>` | an array of bytes inside the collection object | a table |
//! | `kwk::heap_blob` | memory obtained from an allocator | a table |
//! | `kwk::shallow_blob<Mutable>` | the memory of the source | a view |
//!
//! Tables own their region, in which they build their elements and which they free, whereas views
//! borrow the region of their source. Collections whose elements are computed by a callable
//! contain no storage component.
//!
//! `kiwaku/memory/blob.hpp` defines the class `kwk::__::blob_t` and the alias `kwk::blob`, while
//! the folder `kiwaku/memory/blob` contains the three backends and the folder
//! `kiwaku/memory/allocators` contains the allocators. `kiwaku/concepts/allocator.hpp` defines the
//! concept of an allocator, `kiwaku/settings/allocator.hpp` defines the option `kwk::allocator`,
//! and the function `make_storage` in `kiwaku/container/builder.hpp` selects the backend.
//!
//! @section kwk_dev_storage_blob Blob
//!
//! `kwk::blob<Storage>` aliases `kwk::__::blob_t<Storage>`, whose parameter `Storage` selects the
//! backend through the variable template `kwk::__::as_storage`. This template is declared `extern`
//! and never defined: the alias `kwk::__::as_storage_t<Storage>` reads only its type, through
//! `decltype`. The primary template has the type `kwk::shallow_blob<true>`, and each other backend
//! has a partial specialization, declared like that of the heap backend:
//!
//! ```{.unparsed}
//!  template<typename Storage>
//!    requires kwk::concepts::allocator<Storage>
//!  extern kwk::heap_blob as_storage<Storage>;
//! ```
//!
//! | `Storage` | Backend, `kwk::__::as_storage_t<Storage>` |
//! |-----------|-------------------------------------------|
//! | a model of `kwk::concepts::allocator` | `kwk::heap_blob` |
//! | `kwk::stack_allocator<Size, Alignment>` | `kwk::stack_blob<Size, Alignment>` |
//! | `kwk::shallow_blob<Mutable>` | `kwk::shallow_blob<Mutable>` |
//! | any other type | `kwk::shallow_blob<true>` |
//!
//! `blob_t` declares no data member and derives from two private bases: the backend, and
//! `kwk::__::self_property<blob_t<Storage>, kwk::__::blob_id, Storage>`, an empty class whose
//! members `blob_t` does not make public. Its three parameters are those of an
//! [option that is its own field](@ref kwk_dev_builder_options): the class, the class of its
//! identifier, and its `element_type`. Blobs are exactly as large as their backend.
//! `KIWAKU_STRUCT_ABI` qualifies the class and expands to `__declspec(empty_bases)` with MSVC and
//! clang-cl, because these compilers apply the empty base optimization to several bases with this
//! attribute alone.
//!
//! Blobs are not product types: reading the fields of a [record](@ref kwk_dev_record) goes through
//! the bundle of the collection, which adds the offset of each field to `data()`.
//!
//! | Member | Result |
//! |--------|--------|
//! | `blob_t()` | a default-constructed backend |
//! | `blob_t(std::byte* addr)` | a borrowed region at `addr` |
//! | `blob_t(std::byte const* addr)` | a borrowed region at `addr`, read-only |
//! | `blob_t(Allocator a, std::size_t size, std::size_t alignment)` | a region of `size` bytes aligned on `alignment`, allocated by `a` |
//! | `data()` | the address of the first byte of the region |
//! | `storage()` | the blob itself, which `c->storage()` returns for a collection `c` |
//! | `blob()` | the blob itself, with the value category of the object |
//! | `swap(rhs)` | the exchange of two regions, by the `swap` of the backend |
//! | `get_allocator()` | a `kwk::any_allocator` copied from the allocator of the region, which `blob_t` declares for a heap backend alone |
//! | `owning` | a static member, true for a stack or a heap backend |
//! | `total_space` | the type of the backend |
//!
//! The three constructors that take arguments are `explicit` and unconstrained, so each compiles
//! only for the backend that accepts these arguments: `kwk::shallow_blob` accepts a pointer,
//! whereas `kwk::heap_blob` accepts an allocator followed by two sizes. A deduction guide deduces
//! `blob_t<A>` from an allocator of type `A` followed by two sizes.
//!
//! `data()` returns `std::byte*`, except on `const` blobs and on blobs deriving from
//! `kwk::shallow_blob<false>`, where it returns `std::byte const*`.
//!
//! Blobs copy and move exactly as their backend does.
//!
//! @section kwk_dev_storage_backends Backends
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
//! `kwk::stack_blob<Size, Alignment>` is an aggregate whose parameter `Size` is a `std::ptrdiff_t`
//! and whose parameter `Alignment` defaults to `alignof(std::max_align_t)`. Because `data_`
//! contains \f$\max(\mathrm{Size}, 1)\f$ bytes and is declared `alignas(Alignment)`, `sizeof`
//! returns this length rounded up to a multiple of `Alignment`.
//!
//! | Class | `sizeof` | `alignof` |
//! |-------|----------|-----------|
//! | `kwk::stack_blob<16>` | 16 | `alignof(std::max_align_t)` |
//! | `kwk::stack_blob<16, 64>` | 64 | 64 |
//! | `kwk::stack_blob<0, 1>` | 1 | 1 |
//!
//! The builder creates a stack blob as `kwk::blob<A> {}`. This value-initialization sets every
//! byte of `data_` to 0, whereas a heap region has the bytes that the allocator returned.
//!
//! `kwk::heap_blob` never stores how many bytes were allocated and therefore cannot copy its
//! region, so collections perform this copy themselves. The constructor
//! `heap_blob(A a, std::size_t size, std::size_t alignment)` stores `a` in `allocator`, then calls
//! `allocate(allocator, size, alignment)`, and a `KIWAKU_ASSERT` refuses a null result unless
//! `size` equals 0. When `allocate` throws, the exception leaves this constructor before any region
//! exists, and the destructor of the member `allocator` deletes the erased allocator.
//!
//! The member `release()` calls `deallocate(allocator, base_)` unless `base_` is null, then resets
//! `base_` to null. Both the destructor and the move assignment call `release()`, the latter
//! before taking the region of its argument.
//!
//! `kwk::shallow_blob<Mutable>` is an aggregate that declares neither a constructor nor a
//! destructor, and thus allocates nothing and frees nothing. `Mutable` defaults to `true`, which
//! declares `base_` as `std::byte*`, whereas `false` declares it as `std::byte const*`.
//!
//! @section kwk_dev_storage_allocators Allocators
//!
//! Allocators are types that model `kwk::concepts::allocator`, which requires both unqualified
//! calls `allocate(a, size, alignment)` and `deallocate(a, ptr)` to compile for a non-`const`
//! lvalue `a` of the type. This concept constrains no return type, although `kwk::any_allocator`
//! returns the result of `allocate` as `void*`.
//!
//! | Type | Object | Header | Models the concept | Use |
//! |------|--------|--------|--------------------|-----|
//! | `kwk::heap_allocator` | `kwk::heap` | `heap_allocator.hpp` | yes | aligned allocation on the heap |
//! | `kwk::any_allocator` | | `any_allocator.hpp` | yes | type erasure of an allocator |
//! | `kwk::stack_allocator<Size, Alignment>` | `kwk::stack<Size, Alignment>` | `stack_allocator.hpp` | no | the `Storage` of a blob with the stack backend |
//! | `kwk::__::default_allocator` | `kwk::__::deduce_allocator` | `allocator.hpp` | yes | the option `kwk::table` appends to its bag |
//!
//! `kiwaku/memory/allocators.hpp` includes these four headers of the folder
//! `kiwaku/memory/allocators`.
//!
//! Both `kwk::heap_allocator` and `kwk::stack_allocator` are empty classes. No `allocate` function
//! exists for `kwk::stack_allocator`: `as_storage` only forwards its two parameters to the
//! `kwk::stack_blob` it selects. The two functions of `kwk::__::default_allocator` are declared but
//! never defined.
//!
//! `allocate(kwk::heap, n, alignment)` returns a null pointer for \f$n = 0\f$. Otherwise this
//! function raises the alignment to \f$a\f$, the larger of `alignment` and
//! `alignof(std::max_align_t)`, and requests
//!
//! \f[
//!   \left\lceil \frac{n}{a} \right\rceil a
//! \f]
//!
//! bytes from `std::aligned_alloc`, but returns a null pointer whenever \f$n + a - 1\f$ exceeds the
//! largest `std::size_t`. Requesting 100 bytes aligned on 256 thus allocates 256 bytes at an
//! address divisible by 256. On Windows, this function calls `_aligned_malloc(n, a)` without the
//! rounding. `deallocate` calls `std::free`, or `_aligned_free` on Windows. Alignments are powers
//! of two, which no code checks.
//!
//! `kwk::any_allocator` stores one pointer to an object of type `model_t<A>`, a private class
//! template instantiated with the type `A` of the erased allocator. `model_t<A>` stores a copy of
//! this allocator and implements the three virtual functions that the private interface `api_t`
//! declares. Constructing `kwk::any_allocator` from an allocator creates this object with `new`,
//! and destroying `kwk::any_allocator` deletes it.
//!
//! ```{.unparsed}
//!  kwk::heap_blob
//!  +-----------+-------+
//!  | allocator | base_ ------> region
//!  +-----|-----+-------+
//!        v
//!  model_t<A> : api_t         do_allocate(n, a)    calls  allocate(object, n, a)
//!  +----------+               do_deallocate(ptr)   calls  deallocate(object, ptr)
//!  | A object |               clone()              returns  new model_t(object)
//!  +----------+
//! ```
//!
//! Copying `kwk::any_allocator` calls `clone()`, whereas moving only transfers the pointer.
//! `get_allocator()` returns such a copy, and `kwk::heap_blob` moves the allocator that it
//! receives into its member, so each blob owns its own `model_t<A>`.
//!
//! The free functions `allocate(any_allocator&, n, alignment)` and
//! `deallocate(any_allocator&, ptr)` call the virtual functions, so `kwk::any_allocator` itself
//! models the concept. Both functions call through the stored pointer, which is null after a
//! default construction, so their argument is a `kwk::any_allocator` built from an allocator.
//!
//! The option `kwk::allocator = a` only accepts models of the concept, because its `operator=` is
//! deleted for any other type, so `kwk::allocator = kwk::stack<16, 4>` does not compile. Allocators
//! are stateless: the builder only reads the type `A` of the option, then builds the allocator of
//! the region as `A {}`. `A` is therefore a type whose default-constructed object allocates, which
//! excludes `kwk::any_allocator`.
//!
//! @section kwk_dev_storage_selection Selection of a backend
//!
//! The [builder](@ref kwk_dev_builder) creates the storage inside `builder_t::storage_part`, which
//! calls `make_storage<E, Shp, Stride, Order, Bag>(bag, byte_size)`. `E` is the type of an element,
//! `Shp` and `Stride` the types of the shape and of the stride, `Order` the type of the storage
//! order, and `Bag` the type of the bag. Because every test is an `if constexpr`, backends depend
//! on these types and never on values.
//!
//! Bags own a region if they contain either `kwk::allocator` or `kwk::__::deduce_allocator`, which
//! makes the trait `kwk::__::owns_region_of<Bag>` true. `kwk::table` appends `deduce_allocator` to
//! the bag of each call, whereas `kwk::view` passes its bag unchanged.
//!
//! ```{.unparsed}
//!  option in the bag                 storage type                                     backend
//!
//!  kwk::callable ------------------> none
//!
//!  kwk::allocator = a, of type A --> kwk::blob<A>                                     heap
//!
//!  deduce_allocator
//!    static shape and stride,
//!    bytes <= stack_limit() -------> kwk::blob<kwk::stack_allocator<bytes, align>>    stack
//!    otherwise --------------------> kwk::blob<kwk::heap_allocator>                   heap
//!
//!  kwk::source alone
//!    pointer to const -------------> kwk::blob<kwk::shallow_blob<false>>              borrowed
//!    otherwise --------------------> kwk::blob<kwk::shallow_blob<true>>               borrowed
//! ```
//!
//! The tests run from top to bottom. Bags containing `kwk::callable` produce no storage, with one
//! exception: tables whose source is a collection with a generator do allocate a region, which they
//! fill from that generator.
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
//! Because `kwk::allocator` is tested before the size of the region, tables that combine a static
//! shape with `kwk::allocator = kwk::heap` allocate on the heap yet keep their static shape. Only
//! `deduce_allocator` reaches the stack backend.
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
//! Given a tuple of pointers, `check_pointer_source` verifies through a `KIWAKU_ASSUME` that each
//! pointer equals the first one plus the offset that the bundle stores for its field: the fields
//! then belong to one region, laid out as the [base space](@ref kwk_dev_base_space) defines.
//!
//! Pointers to `const` select the backend `kwk::shallow_blob<false>`, which includes views over
//! `const` collections, since `data()` returns `std::byte const*` on `const` blobs.
//!
//! Views built with `kwk::offset` over a collection whose kind `T` is scalar store the `data()` of
//! that collection plus \f$\mathrm{offset} \cdot \mathrm{sizeof}(T)\f$ bytes. Slices are such
//! views: slicing a table of `float` from slot 3 stores the `data()` of the table plus 12 bytes.
//!
//! @section kwk_dev_storage_region Bytes and alignment of a region
//!
//! The builder computes how many bytes an owned region spans with
//! `kwk::region_bytes<Kind, Order>(shape, stride)`, defined in `kiwaku/utility/topology.hpp`. For
//! a scalar kind `T`, given the extents \f$(e_k)\f$ of the shape and the steps \f$(s_k)\f$ of the
//! [stride](@ref kwk_dev_extents),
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
//! `kiwaku/settings/kind.hpp`, which equals `alignof(T)` for a scalar kind `T` and, for a record,
//! the largest `alignof` among its fields.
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
//! The builder never sizes borrowed regions. For sources that report how many elements they
//! contain, a `KIWAKU_ASSUME` verifies that the cosize of the view does not exceed this number:
//! viewing 6 elements with the shape \f$(2, 3)\f$ and the stride \f$(4, 1)\f$ is refused, because
//! the cosize equals 7.
//!
//! Bags containing `deduce_allocator` place the region inside the collection object if
//! `kwk::__::inline_region_v` is true, which requires fully static types for both the shape and the
//! stride, and no more bytes than `kwk::config::stack_limit()` returns. This function returns 4096,
//! unless a header `kwk_config.hpp` found on the include path defines a static function
//! `stack_limit()` in `kwk::config::overrides`, whose result then replaces 4096.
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
//! storage and the extents that a dynamic [shape](@ref kwk_dev_extents) stores. Over
//! `float data[7]`, on platforms where pointers and extents occupy 8 bytes each:
//!
//! | Collection | Storage | Extents | `sizeof` of the collection |
//! |------------|---------|---------|----------------------------|
//! | view, `kwk::shape {7_c}` | one pointer | none | 8 |
//! | view, `kwk::shape {7}` | one pointer | one | 16 |
//! | table, `kwk::shape {7_c}` | 28 bytes | none | 28 |
//! | table, `kwk::shape {7}` | two pointers | one | 24 |
//! | generator of a callable without state, `kwk::shape {7_c}` | none | none | 1 |
//!
//! `kiwaku/memory/blob.hpp` defines two traits that describe the blob of a collection:
//! `kwk::__::owning_blob_v` equals its member `owning`, and `kwk::__::stack_blob_v` is true for
//! the stack backend. From these two traits and from the leaves of the kind,
//! `kwk::__::cell_lifetime`, defined in `kiwaku/container/cells.hpp`, selects how collections copy
//! and move.
//!
//! | Storage | Copy of the collection | Move of the collection |
//! |---------|------------------------|------------------------|
//! | borrowed | the pointer: both collections read one region | the pointer |
//! | stack, every leaf trivially copyable | the bytes | the bytes |
//! | stack, any other kind | each element, copy-constructed in the new object | each element, move-constructed in the new object |
//! | heap | a new region from a copy of the allocator of the source, then each element, copy-constructed | the pointer, which becomes null in the source |
//!
//! Copying a heap table allocates as many bytes as `region_bytes` returns for the shape and the
//! stride of the source, aligned as the kind requires. Destroying a table destroys its elements
//! unless every leaf is trivially destructible, and skips a null region. The destructor of
//! `kwk::heap_blob` then frees the region.
//!
//! `kwk::__::owning_collection_v`, defined in `kiwaku/concepts/collection.hpp`, also reads the
//! member `owning`. Owning collections that are rvalues, such as temporary tables, do not model the
//! concept `kwk::__::borrowable`: `kwk::view` refuses them as sources, and slicing them returns a
//! `kwk::__::expiring_view`.
//!
//! `kwk::storage_t<C>` names the type of the blob that collections of type `C` contain, and does
//! not exist for collections without storage. The concept `kwk::concepts::writable_storage` is
//! satisfied if `c->storage().data()` returns `std::byte*`. Views over a `const` array select the
//! backend `kwk::shallow_blob<false>` and therefore fail this concept, so assigning to their
//! elements does not compile.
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
//! The folder `kiwaku/memory/algorithms` defines `kwk::copy(out, in)` and `kwk::fill(c, value)`.
//! Neither reads `data()`: both visit the positions of the shape through `operator[]`, and
//! consequently support any stride and any storage order. Both index each collection from its own
//! base index, and `kwk::copy` assigns records leaf by leaf.
//!
//! `kwk::__::writable_cells` constrains the collection that these algorithms write. `kwk::copy`
//! additionally requires two equal shapes, enforced through a `static_assert` if both shapes are
//! static and through a `KIWAKU_ASSUME` otherwise. `kiwaku/memory/utils.hpp` defines the traits
//! that both functions use:
//!
//! | Trait | True when |
//! |-------|-----------|
//! | `writable_cells<C>` | `C` models `kwk::concepts::writable_storage` and no leaf of its kind is `const` |
//! | `static_shape_v<C>` | the type of the shape of `C` is fully static |
//! | `nothrow_cell_write_v<C, V>` | the assignment of a `V` to an element of `C` is `noexcept` |
//! | `nothrow_cell_copy_v<Out, In>` | the read of an element of each collection and the assignment of one to the other are `noexcept` |
//!
//! `kwk::fill` is `noexcept` if `nothrow_cell_write_v` is true, whereas `kwk::copy` is `noexcept`
//! if both shapes are static and `nothrow_cell_copy_v` is true.
//!
//! The builder fills new tables from their source with one `std::memcpy` to `data()` under three
//! conditions:
//!
//! - the kind `T` is scalar and trivially copyable.
//! - the source is one pointer.
//! - the stride is the static stride of the storage order, or the table has a finder.
//!
//! This call copies \f$\mathrm{size} \cdot \mathrm{sizeof}(T)\f$ bytes, 28 for a table of 7
//! `float`. Otherwise the builder constructs the elements one by one.
//!
//! @section kwk_dev_storage_extension New backend and new allocator
//!
//! New backends are classes that provide the members `get()` and `swap`, and they require changes
//! in four places:
//!
//! - `kwk::__::as_storage` needs another partial specialization, for the type `Storage` that
//!   selects the backend.
//! - `blob_t` needs another constructor if the backend takes arguments that the existing ones do
//!   not accept.
//! - `make_storage` needs another branch.
//! - `collection::uninitialized_option`, which builds storage for copies, default-constructs
//!   stack blobs and calls `get_allocator()` on every other owning blob. `blob_t` declares this
//!   member for the backend `kwk::heap_blob` alone, so another owning backend needs its own branch
//!   in that function.
//!
//! `blob_t::owning` is true for every backend except `kwk::shallow_blob`.
//!
//! New allocators are types accompanied by two free functions, `allocate` and `deallocate`, that
//! argument-dependent lookup finds. An allocator of the library has its header in
//! `kiwaku/memory/allocators`, with an include line in `kiwaku/memory/allocators.hpp`. Tables
//! receive them through `kwk::allocator`, and the code that uses them imposes four conditions:
//!
//! - `allocate(a, size, alignment)` returns a `void*` to `size` bytes aligned on `alignment`. A
//!   failure is either an exception or a null pointer, which `kwk::heap_blob` refuses unless
//!   `size` equals 0.
//! - `deallocate(a, ptr)` receives the pointer without its size.
//! - both functions take the allocator as `A&` or as `A const&`, since the library calls them on
//!   the copy that `model_t<A>` stores. The functions of `kwk::heap_allocator` take `A const&`,
//!   which also accepts the `constexpr` object `kwk::heap`.
//! - the types are default constructible, because the builder builds the allocator as `A {}`, and
//!   copy constructible, because `kwk::any_allocator` copies it.
//!
//! The allocator `tracer` below prints each request before passing it to `kwk::heap`. Tables of
//! \f$2 \times 3\f$ `int` request 24 bytes aligned on 4, the same tables built with the stride
//! \f$(4, 1)\f$ request 28 bytes, and copying the first table requests 24 bytes from a copy of its
//! allocator.
//!
//! @include doc/developer/allocation.cpp
