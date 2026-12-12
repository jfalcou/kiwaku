//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

namespace kwk
{
  // Owning, statically-sized backend : the region is an inline array of `Size` bytes, one byte
  // when `Size` is zero.
  template<std::ptrdiff_t Size, std::size_t Alignment = alignof(std::max_align_t)> struct stack_blob
  {
    alignas(Alignment) std::byte data_[ Size > 0 ? Size : 1 ];

    std::byte*       get() noexcept { return &data_[ 0 ]; }
    std::byte const* get() const noexcept { return &data_[ 0 ]; }

    constexpr void   swap(stack_blob& other) noexcept
    {
      for(std::ptrdiff_t i = 0; i < Size; ++i) std::swap(data_[ i ], other.data_[ i ]);
    }

    constexpr friend void swap(stack_blob& a, stack_blob& b) noexcept { a.swap(b); }
  };
}
