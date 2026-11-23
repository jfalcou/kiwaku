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

    A **KIWAKU** allocator is a type whose instances can be passed to the following free
    functions:

      + `allocate(Allocator& alloc, std::size_t size)`
      + `deallocate(Allocator& alloc, void* ptr)`

    @see @ref memory
  **/
  //====================================================================================================================
  template<typename Allocator>
  concept allocator = requires(Allocator& alloc, void* ptr, std::size_t size) {
    { allocate(alloc, size) };
    { deallocate(alloc, ptr) };
  };
}
