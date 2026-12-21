//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/memory/allocators.hpp>
#include <kiwaku/memory/blob/heap_blob.hpp>
#include <kiwaku/memory/blob/stack_blob.hpp>
#include <kiwaku/memory/blob/shallow_blob.hpp>
#include <kiwaku/detail/compressed_tuple.hpp>

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_storage
      @brief Blob identifier class

      `blob_type` is the object of the class, and `to_str` returns its label, `"Blob"`. A
      `kwk::blob<Storage>` derives from `self_property<blob_t<Storage>, blob_id, Storage>`, the base
      class of a value that is [its own option](@ref kwk_dev_builder_options). The base is private,
      so a blob does not model `kumi::concepts::field` and no bag contains it. The builder places
      the blob in the collection's pack, and no library function reads `blob_id` or `blob_type`.

      ## Example:
      @snippet{trimleft} doc/developer/storage_internals.cpp blob_id
    **/
    //==================================================================================================================
    struct blob_id : kumi::identifier<blob_id>
    {
      friend constexpr auto to_str(blob_id) { return kwk::str {"Blob"}; }
    } inline constexpr blob_type {};

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_storage
      @brief Declaration whose type is a blob's backend

      The variable template is declared and never defined, and `as_storage_t` uses only its type.
      The type is:
        - `kwk::stack_blob<Size, Alignment>` for a `kwk::stack_allocator<Size, Alignment>`.
        - `kwk::heap_blob` for a model of `kwk::concepts::allocator`.
        - `kwk::shallow_blob<Mutable>` for `kwk::shallow_blob<Mutable>` itself.
        - `kwk::shallow_blob<true>` for any other type.

      @tparam Storage the template argument of the blob.

      ## Example:
      @snippet{trimleft} doc/developer/storage_internals.cpp as_storage
    **/
    //==================================================================================================================
    template<typename Storage> extern kwk::shallow_blob<true> as_storage;

    template<std::size_t Sz, std::size_t Al>
    extern kwk::stack_blob<Sz, Al> as_storage<kwk::stack_allocator<Sz, Al>>;

    template<bool Mutable> extern kwk::shallow_blob<Mutable> as_storage<kwk::shallow_blob<Mutable>>;

    template<typename Storage>
      requires kwk::concepts::allocator<Storage>
    extern kwk::heap_blob as_storage<Storage>;

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_storage
      @brief Backend of a blob whose template argument is `Storage`

      The backend is a private base class of `blob_t<Storage>`, with the pointer to the
      [region](@ref kwk_dev_storage) or the region itself. The builder derives `Storage` from the
      [call options](@ref kwk_dev_storage_selection).

      @tparam Storage the template argument of the blob.

      ## Example:
      @snippet{trimleft} doc/developer/storage_internals.cpp as_storage_t
    **/
    //==================================================================================================================
    template<typename Storage> using as_storage_t = decltype(as_storage<Storage>);
  }

  namespace __
  {
    //==================================================================================================================
    /**
      @class blob_t
      @ingroup memory
      @brief Collection storage that gives a pointer to the first byte of its region

      A blob addresses the [region](@ref kwk_dev_storage) of a collection, and stores neither its
      size nor its alignment. `Storage` selects the backend `kwk::__::as_storage_t<Storage>`, which
      owns the region or borrows it. The blob declares no data member and derives from two private
      bases: the backend and `kwk::__::self_property<blob_t<Storage>, kwk::__::blob_id, Storage>`.
      A blob copies and moves as its backend does. The second base is an empty class, so the empty
      base optimization makes a blob as large as its backend. With MSVC and clang-cl, this
      [optimization](https://learn.microsoft.com/en-us/cpp/cpp/empty-bases?view=msvc-170) applies
      to several bases only with the attribute `__declspec(empty_bases)`. The blob is declared
      with `KIWAKU_STRUCT_ABI`, which expands to this attribute with these two compilers.

      The three constructors with arguments are `explicit`. No constraint ties them to a backend, so
      each constructor compiles only for the backend that accepts its arguments. A
      `kwk::shallow_blob` takes a pointer, and a `kwk::heap_blob` takes an allocator followed by two
      sizes.

      @tparam Storage an allocator, a `kwk::stack_allocator`, or a `kwk::shallow_blob`.

      ## Example:
      @snippet{trimleft} doc/developer/storage_internals.cpp blob_t
    **/
    //==================================================================================================================
    template<typename Storage>
    struct KIWAKU_STRUCT_ABI blob_t
        : private kwk::__::as_storage_t<Storage>
        , private kwk::__::self_property<blob_t<Storage>, __::blob_id, Storage>
    {
      //================================================================================================================
      /**
        @brief Backend type, `kwk::__::as_storage_t<Storage>`
      **/
      //================================================================================================================
      using total_space  = kwk::__::as_storage_t<Storage>;

      constexpr blob_t() = default;

      //================================================================================================================
      /**
        @brief Borrow an externally-owned region of memory.

        @param addr the base of the borrowed region.
      **/
      //================================================================================================================
      explicit constexpr blob_t(std::byte* addr)
          : total_space {addr}
      {
      }

      //================================================================================================================
      /**
        @brief Borrow an externally-owned *const* region of memory (read-only backing).

        @param addr the base of the borrowed (read-only) region.
      **/
      //================================================================================================================
      explicit constexpr blob_t(std::byte const* addr)
          : total_space {addr}
      {
      }

      //================================================================================================================
      /**
        @brief Allocate a (owning) region of `size` bytes through an allocator.

        A non-empty request for which the allocator returns no region fails a `KIWAKU_ASSERT`.

        @tparam Allocator the allocator type.
        @param a the allocator.
        @param size the region size, in bytes.
        @param alignment the region alignment, a power of two.
      **/
      //================================================================================================================
      template<kwk::concepts::allocator Allocator>
      explicit constexpr blob_t(Allocator a, std::size_t size, std::size_t alignment)
          : total_space {std::move(a), size, alignment}
      {
      }

      //================================================================================================================
      /**
        @brief Pointer to the first byte of the region.

        The pointer is a `std::byte const*` for a `kwk::shallow_blob<false>` backend, and a
        `std::byte*` for any other backend.

        @return a pointer to the first byte of the region.
      **/
      //================================================================================================================
      constexpr auto             data() noexcept { return total_space::get(); }

      //================================================================================================================
      /**
        @brief Pointer to the first byte of the region (const).

        @return a const pointer to the first byte of the region.
      **/
      //================================================================================================================
      constexpr std::byte const* data() const noexcept { return total_space::get(); }

      //================================================================================================================
      /**
        @brief Identity accessor : the blob is its own storage, reachable via `->storage()`.

        @return a reference to this blob.
      **/
      //================================================================================================================
      constexpr blob_t&          storage() noexcept { return *this; }

      //================================================================================================================
      /**
        @brief Identity accessor (const).

        @return a const reference to this blob.
      **/
      //================================================================================================================
      constexpr blob_t const&    storage() const noexcept { return *this; }

      //================================================================================================================
      /**
        @brief Property accessor : the blob is a property over itself, exposing its own value.

        @tparam Self the blob's own type (value, lvalue or rvalue reference).
        @param self the blob to expose.
        @return the blob itself, forwarded with the value category of `self`.
      **/
      //================================================================================================================
      template<typename Self> constexpr decltype(auto) blob(this Self&& self) noexcept
      {
        using self_t = __::copy_cvref_t<Self, blob_t>;
        return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
      }

      //================================================================================================================
      /**
        @brief Exchange the region with another blob.

        @param rhs the blob to exchange with.
      **/
      //================================================================================================================
      constexpr void swap(blob_t& rhs) noexcept
      {
        if(this != &rhs)
        {
          total_space::swap(rhs);
        }
      }

      constexpr friend void swap(blob_t& self, blob_t& rhs) noexcept { return self.swap(rhs); }

      //================================================================================================================
      /**
        @brief Indicates whether the blob owns its region, as a heap or a stack backend does.

        The member is `true` for every backend except `kwk::shallow_blob`.
      **/
      //================================================================================================================
      static constexpr bool owning = !std::is_same_v<total_space, kwk::shallow_blob<true>> &&
                                     !std::is_same_v<total_space, kwk::shallow_blob<false>>;

      //================================================================================================================
      /**
        @brief Return a copy of the allocator of the region.

        The member exists for a `kwk::heap_blob` backend alone.

        @return a `kwk::any_allocator` copied from the region's allocator.
      **/
      //================================================================================================================
      any_allocator         get_allocator() const
        requires(std::is_same_v<total_space, kwk::heap_blob>)
      {
        return total_space::allocator;
      }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           blob_t const&) noexcept
      {
        return os << "Blob type";
      }
    };
    //==================================================================================================================
    /**
      @ingroup memory
      @brief Deduction guide of `blob_t<A>` from an allocator of type `A` followed by two sizes

      @tparam Allocator the allocator type, whose decay is `A`.
    **/
    //==================================================================================================================
    template<typename Allocator>
    explicit blob_t(Allocator&&, std::size_t, std::size_t) -> blob_t<std::decay_t<Allocator>>;

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_storage
      @brief Whether a type is a blob that owns its region, `false` for a type that is not a blob

      The trait is the blob's member `owning`. A blob owns its [region](@ref kwk_dev_storage) when
      its backend is a heap or a stack backend, and borrows it when the backend is a
      `kwk::shallow_blob`. `cell_lifetime` evaluates the trait over the components of a collection
      to select how the collection copies, moves, and destroys its elements.

      @tparam T the type to test.

      ## Example:
      @snippet{trimleft} doc/developer/storage_internals.cpp owning_blob_v
    **/
    //==================================================================================================================
    template<typename T> inline constexpr bool owning_blob_v            = false;
    template<typename S> inline constexpr bool owning_blob_v<blob_t<S>> = blob_t<S>::owning;

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_storage
      @brief Whether a backend stores its region inside the object

      The trait is true for a `kwk::stack_blob<Size, Alignment>`, whose bytes are a member of the
      object, and false for every other type. `stack_blob_v` applies it to a blob's backend.

      @tparam T the type to test.

      ## Example:
      @snippet{trimleft} doc/developer/storage_internals.cpp stack_region_v
    **/
    //==================================================================================================================
    template<typename T> inline constexpr bool stack_region_v           = false;
    template<std::ptrdiff_t Size, std::size_t Alignment>
    inline constexpr bool stack_region_v<kwk::stack_blob<Size, Alignment>> = true;

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_storage
      @brief Whether a type is a blob whose region is inside the object

      The builder gives such a blob to a table of static shape and stride whose bytes fit under
      `kwk::config::stack_limit()`, so the elements are inside the table. `cell_lifetime` evaluates
      this trait and `owning_blob_v` over the components of a collection.

      @tparam T the type to test.

      ## Example:
      @snippet{trimleft} doc/developer/storage_internals.cpp stack_blob_v
    **/
    //==================================================================================================================
    template<typename T> inline constexpr bool stack_blob_v                = false;
    template<typename S>
    inline constexpr bool stack_blob_v<blob_t<S>> = stack_region_v<typename blob_t<S>::total_space>;
  } // namespace __

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Alias of `kwk::__::blob_t<Storage>`, the storage of a collection

    @tparam Storage an allocator, a `kwk::stack_allocator`, or a `kwk::shallow_blob`.
  **/
  //====================================================================================================================
  template<typename Storage> using blob = __::blob_t<Storage>;

}
