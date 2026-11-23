//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/memory/allocators/heap_allocator.hpp>

TTS_CASE("Nullpotent Allocation/Deallocation through heap_allocator")
{
  kwk::heap_allocator alloc;

  auto                memory = allocate(alloc, 0);
  TTS_EQUAL(memory, nullptr);
  TTS_NO_THROW(deallocate(alloc, memory), REQUIRED);
};

TTS_CASE("Allocation/Deallocation through heap_allocator")
{
  kwk::heap_allocator alloc;
  auto                memory = allocate(alloc, 64);

  TTS_NOT_EQUAL(memory, nullptr);
  deallocate(alloc, memory);
};
