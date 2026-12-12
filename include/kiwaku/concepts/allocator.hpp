//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

namespace kwk::concepts
{
  //====================================================================================================================
  /**
    @ingroup concepts
    @brief Concept specifying a type can be used as a KIWAKU allocator.

    A type whose instances can be passed to `deallocate(Allocator&, void*)` and to
    `allocate(Allocator&, std::size_t size, std::size_t alignment)`, which returns a region of
    `size` bytes aligned on `alignment`.

    @see @ref memory
  **/
  //====================================================================================================================
  template<typename Allocator>
  concept allocator = requires(Allocator& alloc, void* ptr, std::size_t size) {
    { allocate(alloc, size, size) };
    { deallocate(alloc, ptr) };
  };
}
