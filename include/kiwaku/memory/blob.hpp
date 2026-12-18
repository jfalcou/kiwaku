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
    //! @ingroup kiwaku_developer_storage
    //! @brief Identifier of the storage of a collection
    struct blob_id : kumi::identifier<blob_id>
    {
      friend constexpr auto to_str(blob_id) { return kwk::str {"Blob"}; }
    } inline constexpr blob_type {};

    //====================================================================================================================
    /**
      @ingroup kiwaku_developer_storage
      @brief The declaration whose type is the backend of a blob

      The variable template is declared and never defined: `as_storage_t` reads its type alone. The
      type is:
        - `kwk::stack_blob<Size, Alignment>` for a `kwk::stack_allocator<Size, Alignment>`.
        - `kwk::heap_blob` for a model of `kwk::concepts::allocator`.
        - `kwk::shallow_blob<Mutable>` for `kwk::shallow_blob<Mutable>` itself.
        - `kwk::shallow_blob<true>` for any other type.

      @tparam Storage the template argument of the blob.
    **/
    //====================================================================================================================
    template<typename Storage> extern kwk::shallow_blob<true> as_storage;

    template<std::size_t Sz, std::size_t Al>
    extern kwk::stack_blob<Sz, Al> as_storage<kwk::stack_allocator<Sz, Al>>;

    template<bool Mutable> extern kwk::shallow_blob<Mutable> as_storage<kwk::shallow_blob<Mutable>>;

    template<typename Storage>
      requires kwk::concepts::allocator<Storage>
    extern kwk::heap_blob as_storage<Storage>;

    //! @ingroup kiwaku_developer_storage
    //! @brief The backend of a blob whose template argument is `Storage`
    template<typename Storage> using as_storage_t = decltype(kwk::__::as_storage<Storage>);
  }

  namespace __
  {
    //====================================================================================================================
    /**
      @class blob_t
      @ingroup memory
      @brief The raw byte region backing a collection.

      Owned via an allocator or borrowed from an external pointer; writability is part of its type.

      @tparam Storage the storage intent (allocator, `kwk::stack_allocator`, or
    `kwk::shallow_blob`).

      ## Example:
      @include doc/memory.cpp
    **/
    //====================================================================================================================
    template<typename Storage>
    struct KIWAKU_STRUCT_ABI blob_t
        : private kwk::__::as_storage_t<Storage>
        , private kwk::__::self_property<blob_t<Storage>, __::blob_id, Storage>
    {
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

        Pointee constness follows the backing : a const backend yields `std::byte const*` through a
        non-const blob.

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
      **/
      //================================================================================================================
      static constexpr bool owning = !std::is_same_v<total_space, kwk::shallow_blob<true>> &&
                                     !std::is_same_v<total_space, kwk::shallow_blob<false>>;

      //================================================================================================================
      /**
        @brief Return a copy of the allocator of the region.

        @return the allocator the region was allocated through.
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
    //====================================================================================================================
    /**
      @ingroup memory
      @brief Deduction guide: a `blob` built from an allocator + size keeps the allocator as its
             storage intent.

      @tparam Allocator the (forwarded) allocator type.
    **/
    //====================================================================================================================
    template<typename Allocator>
    explicit blob_t(Allocator&&, std::size_t, std::size_t) -> blob_t<std::decay_t<Allocator>>;

    //! @ingroup kiwaku_developer_storage
    //! @brief Whether a type is a blob that owns its region, `false` for a type that is not a blob
    template<typename T> inline constexpr bool owning_blob_v            = false;
    template<typename S> inline constexpr bool owning_blob_v<blob_t<S>> = blob_t<S>::owning;

    //! @ingroup kiwaku_developer_storage
    //! @brief Whether a backend stores its region inside the object
    template<typename T> inline constexpr bool stack_region_v           = false;
    template<std::ptrdiff_t Size, std::size_t Alignment>
    inline constexpr bool stack_region_v<kwk::stack_blob<Size, Alignment>> = true;

    //! @ingroup kiwaku_developer_storage
    //! @brief Whether a type is a blob whose region is inside the object
    template<typename T> inline constexpr bool stack_blob_v                = false;
    template<typename S>
    inline constexpr bool stack_blob_v<blob_t<S>> = stack_region_v<typename blob_t<S>::total_space>;
  } // namespace __

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Alias for the blob type (the natural name of the storage property).

    @tparam Storage the storage intent.
  **/
  //====================================================================================================================
  template<typename Storage> using blob = __::blob_t<Storage>;

}
