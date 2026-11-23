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
#include <kiwaku/memory/utils.hpp>
#include <kiwaku/memory/allocators.hpp>
#include <kiwaku/memory/blob/heap_blob.hpp>
#include <kiwaku/memory/blob/stack_blob.hpp>
#include <kiwaku/memory/blob/shallow_blob.hpp>
#include <kiwaku/detail/compressed_tuple.hpp>

namespace kwk
{
  namespace __
  {
    struct blob_id : kumi::identifier<blob_id>
    {
      friend constexpr auto to_str(blob_id) { return kumi::str {"Blob"}; }
    } inline constexpr blob_type {};

    // as_storage<Storage> : maps a *storage intent* to its concrete backend — stack_allocator<Sz,A>
    // -> stack_blob (owning, static); any allocator -> heap_blob (owning, dynamic); anything else
    // (borrowed intent) -> shallow_blob (mutable by default). (The generator backend owns no
    // memory and is not a blob.)
    template<typename Storage> extern kwk::shallow_blob<true> as_storage;

    template<std::size_t Sz, std::size_t Al>
    extern kwk::stack_blob<Sz, Al> as_storage<kwk::stack_allocator<Sz, Al>>;

    // A const-borrowed storage intent maps to a const backend : `shallow_blob<false>` (so that a
    // `blob<shallow_blob<false>>` reads through `std::byte const*` and cannot be written).
    template<bool Mutable> extern kwk::shallow_blob<Mutable> as_storage<kwk::shallow_blob<Mutable>>;

    template<typename Storage>
      requires kwk::concepts::allocator<Storage>
    extern kwk::heap_blob as_storage<Storage>;

    // The concrete owning/borrowing backend selected for a storage intent.
    template<typename Storage> using as_storage_t = decltype(kwk::__::as_storage<Storage>);
  }

  //====================================================================================================================
  /**
    @class blob_t
    @ingroup memory
    @brief The raw byte region backing a collection.

    A `blob` is the storage a collection reads and writes : a raw byte region that is either
    *owned* (allocated through an allocator) or *borrowed* (an externally-managed pointer). The
    concrete backend is selected by the `Storage` *intent* : any allocator (such as `kwk::heap`)
    yields an owning, dynamically allocated region, `kwk::stack_allocator<S, A>` an owning,
    statically sized one, and `kwk::shallow_blob` a borrowed region. The mutability of a borrowed
    region is part of the type : a blob built from a `const` pointer (or `kwk::shallow_blob<false>`)
    exposes `std::byte const*` from `data()` even through a non-const blob, so a read-only source
    stays non-writable.

    @tparam Storage the storage intent (an allocator, a `kwk::stack_allocator`, or a
                   `kwk::shallow_blob`) selecting the concrete backend.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  template<typename Storage>
  struct blob_t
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

      @tparam Allocator the allocator type.
      @param a the allocator.
      @param size the region size, in bytes.
    **/
    //================================================================================================================
    template<kwk::concepts::allocator Allocator>
    explicit constexpr blob_t(Allocator a, std::size_t size)
        : total_space {std::move(a), size}
    {
    }

    //================================================================================================================
    /**
      @brief Pointer to the first byte of the region.

      The pointee constness follows the backing : a const backend yields `std::byte const*` even
      through a non-const blob.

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
      @brief Identity accessor : returns the blob itself so the collection can reach storage via
             `->storage()`.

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
      @brief Property accessor : a blob is a property over itself, exposing its own value through
             `blob()`.

      The cast runs here so it can reach `blob_t` through the enclosing collection's private
      bases.

      @tparam Self the blob's own type (value, lvalue or rvalue reference).
      @param self the blob to expose.
      @return the blob itself, forwarded with the value category of `self`.
    **/
    //================================================================================================================
    template<typename Self> constexpr decltype(auto) blob(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, blob_t>;
      return std::forward_like<Self>(static_cast<self_t&>(self));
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
    @brief Alias for the blob type (the natural name of the storage property).

    @tparam Storage the storage intent.
  **/
  //====================================================================================================================
  template<typename Storage> using blob = blob_t<Storage>;

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Deduction guide: a `blob` built from an allocator + size keeps the allocator as its
           storage intent.

    @tparam Allocator the (forwarded) allocator type.
  **/
  //====================================================================================================================
  template<typename Allocator>
  explicit blob_t(Allocator&&, std::size_t) -> blob_t<std::decay_t<Allocator>>;
}
