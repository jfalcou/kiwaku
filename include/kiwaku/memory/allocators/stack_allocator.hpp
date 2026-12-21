//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <cstdlib>

namespace kwk
{
  template<std::size_t Size, std::size_t Alignment = alignof(std::max_align_t)>
  struct stack_allocator
  {
  };

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Storage argument of a blob whose region is inside the object

    `stack` is the object of `kwk::stack_allocator<Size, Alignment>`, an empty class. No function
    `allocate` exists for the class, so it does not model `kwk::concepts::allocator`, and
    `kwk::allocator = kwk::stack<16, 4>` does not compile. `kwk::__::as_storage` forwards its two
    arguments to the backend `kwk::stack_blob<Size, Alignment>`.

    @tparam Size the region size in bytes.
    @tparam Alignment the region alignment, `alignof(std::max_align_t)` by default.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp stack
  **/
  //====================================================================================================================
  template<std::size_t Size, std::size_t Alignment>
  inline constexpr stack_allocator<Size, Alignment> stack = {};
}
