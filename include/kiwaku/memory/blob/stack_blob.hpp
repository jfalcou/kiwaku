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
  // Owning, statically-sized backend : the region is an inline array, sized in bytes.
  template<std::ptrdiff_t Size, std::size_t Alignment = alignof(std::max_align_t)> struct stack_blob
  {
    alignas(Alignment) std::byte data_[ Size ];

    std::byte*       get() noexcept { return &data_[ 0 ]; }
    std::byte const* get() const noexcept { return &data_[ 0 ]; }

    constexpr void   swap(stack_blob& other) noexcept
    {
      // Byte-domain walk : the blob is a raw byte array sized in bytes (`Size` is a byte count),
      // so the pointer loop keeps the native `ptrdiff_t` step type.
      for(std::ptrdiff_t i = 0; i < Size; ++i) std::swap(data_[ i ], other.data_[ i ]);
    }

    constexpr friend void swap(stack_blob& a, stack_blob& b) noexcept { a.swap(b); }
  };
}
