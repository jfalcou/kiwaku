//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <cstddef>
#include <cstdlib>
#include <limits>
#if defined(_WIN32)
#include <malloc.h>
#endif

namespace kwk
{
  struct heap_allocator
  {
  };

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Aligned heap allocator

    Allocates and deallocates aligned memory, through `std::aligned_alloc` and `std::free`, or
    `_aligned_malloc` and `_aligned_free` on Windows. `heap` models the
    `kwk::concepts::allocator` concept.
  **/
  //====================================================================================================================
  inline constexpr heap_allocator heap = {};

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Allocates data on the heap

    An alignment below the one of `std::max_align_t` is raised to it.

    @param n the number of bytes to allocate.
    @param alignment the alignment of the region, a power of two.
    @return a pointer to the newly allocated memory (`nullptr` for a zero-byte request or on
    failure).
  **/
  //====================================================================================================================
  [[nodiscard]] inline void*
  allocate(heap_allocator const&, std::size_t n, std::size_t alignment) noexcept
  {
    if(n == 0) return nullptr;
    auto const a = alignment < alignof(std::max_align_t) ? alignof(std::max_align_t) : alignment;
#if defined(_WIN32)
    return _aligned_malloc(n, a);
#else
    if(n > std::numeric_limits<std::size_t>::max() - (a - 1)) return nullptr;
    return std::aligned_alloc(a, (n + a - 1) / a * a);
#endif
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
#if defined(_WIN32)
    _aligned_free(ptr);
#else
    std::free(ptr);
#endif
  }
}
