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

    The storage intent for a `blob` that borrows an externally-managed region : no allocation, no
    free. `Mutable` bakes the writability of the borrowed region into the *type* : `shallow_blob`
    (the default) addresses mutable bytes, while `shallow_blob<false>` addresses read-only
    (const-borrowed) bytes. Carrying the mutability in the type — rather than in the constness of
    the object reaching it — is what lets a read-only source stay non-writable even when reached
    through a non-const collection, view or slice.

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
