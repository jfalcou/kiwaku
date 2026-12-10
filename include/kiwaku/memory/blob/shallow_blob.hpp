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
    @brief A borrowed (non-owning) storage region.

    No allocation, no free : `Mutable` bakes the region's writability into the type.

    @tparam Mutable whether the borrowed region is writable.

    ## Example:
    @include doc/memory.cpp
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
