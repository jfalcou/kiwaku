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
  //====================================================================================================================
  /**
    @ingroup memory
    @brief Backend of a blob whose region is an array of bytes inside the object

    The class is an aggregate. Its data member `data_` contains \f$\max(\mathrm{Size}, 1)\f$
    bytes and is declared `alignas(Alignment)`, and `sizeof` returns this count rounded up to a
    multiple of `Alignment`. `get()` returns the address of `data_`, which is also the address of
    the object. A copy and a move copy the bytes, and `swap` exchanges the two arrays byte by byte.
    The builder creates a stack table's blob as `kwk::blob<A> {}`. This value-initialization sets
    each byte to 0.

    @tparam Size the region size in bytes.
    @tparam Alignment the region alignment, `alignof(std::max_align_t)` by default.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp stack_blob
  **/
  //====================================================================================================================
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
