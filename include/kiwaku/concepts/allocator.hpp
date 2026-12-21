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
    @brief Concept of a **KIWAKU** allocator

    The concept requires the unqualified calls `allocate(a, size, alignment)` and
    `deallocate(a, ptr)` to compile for a non-`const` lvalue `a` of the type, and constrains no
    return type. Argument-dependent lookup finds both functions. `kwk::any_allocator` converts the
    result of `allocate` to `void*`. `kwk::heap_blob` stores that pointer as the start address of
    a region of `size` bytes, aligned on `alignment`.

    ## Example:
    @snippet{trimleft} doc/developer/storage_internals.cpp allocator_concept

    @see @ref memory
  **/
  //====================================================================================================================
  template<typename Allocator>
  concept allocator = requires(Allocator& alloc, void* ptr, std::size_t size) {
    { allocate(alloc, size, size) };
    { deallocate(alloc, ptr) };
  };
}
