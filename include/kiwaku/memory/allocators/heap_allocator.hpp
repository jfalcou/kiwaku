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
  struct heap_allocator
  {
  };

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Malloc based allocator

    Allocates and deallocates memory using `malloc` and `free`. `heap` models the
    kwk::concepts::allocator concept.
  **/
  //====================================================================================================================
  inline constexpr heap_allocator heap = {};

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Allocates data on the heap

    @param n the number of bytes to allocate.
    @return a pointer to the newly allocated memory (`nullptr` for a zero-byte request).
  **/
  //====================================================================================================================
  [[nodiscard]] inline void*      allocate(heap_allocator const&, std::size_t n) noexcept
  {
    return (n != 0) ? malloc(n) : nullptr;
  }

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Deallocates data on the heap

    Freeing a pointer not allocated by `kwk::heap_allocator` is undefined behavior.

    @param ptr the pointer to the memory to deallocate.
  **/
  //====================================================================================================================
  inline void deallocate(heap_allocator const&, void* ptr) noexcept
  {
    if(ptr) free(ptr);
  }
}
