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

    `heap` is the object of `kwk::heap_allocator`, an empty class that models
    `kwk::concepts::allocator`. Its functions `allocate` and `deallocate` take the allocator as
    `heap_allocator const&`, which accepts the `constexpr` object `heap`. They allocate and free
    aligned memory through `std::aligned_alloc` and `std::free`, or `_aligned_malloc` and
    `_aligned_free` on Windows.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp heap
  **/
  //====================================================================================================================
  inline constexpr heap_allocator heap = {};

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Allocates data on the heap

    A zero-byte request returns a null pointer. For any other request, the function raises the
    alignment to the larger of `alignment` and `alignof(std::max_align_t)`, then rounds the size up
    to a multiple of that alignment for `std::aligned_alloc`. A size whose rounding overflows a
    `std::size_t` gives a null pointer. The Windows version passes the size and the raised
    alignment to `_aligned_malloc` without the rounding. No code checks that `alignment` is a power
    of two.

    @param n the number of bytes to allocate.
    @param alignment the alignment of the region, a power of two.
    @return a pointer to the newly allocated memory, or a null pointer for a zero-byte request or
            on failure.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp heap_allocate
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
