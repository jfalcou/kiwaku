//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/type_traits.hpp>

#include <type_traits>

namespace kwk
{
  //====================================================================================================================
  /**
    @class shallow_blob
    @ingroup memory
    @brief Backend of a blob that borrows its region

    The class is an aggregate with one data member, and declares neither a constructor nor a
    destructor: it allocates and frees nothing. Its data member `base_` is the pointer to the first
    byte of the region. `base_` is a `std::byte*` when `Mutable` is `true`, and a
    `std::byte const*` otherwise. A
    copy, a move, and `swap` act on the pointer alone. The builder gives this backend to a view.

    @tparam Mutable whether the borrowed region is writable, `true` by default.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp shallow_blob
  **/
  //====================================================================================================================
  template<bool Mutable = true> struct shallow_blob
  {
    using byte_pointer          = __::conditional_t<Mutable, std::byte*, std::byte const*>;

    byte_pointer          base_ = nullptr;

    byte_pointer          get() noexcept { return base_; }
    std::byte const*      get() const noexcept { return base_; }

    constexpr void        swap(shallow_blob& other) noexcept { std::swap(base_, other.base_); }

    constexpr friend void swap(shallow_blob& self, shallow_blob& other) noexcept
    {
      self.swap(other);
    }
  };
}
