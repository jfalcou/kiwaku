//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/memory/allocators/heap_allocator.hpp>
#include <cstdint>
#include <limits>

TTS_CASE("Heap allocator : a zero-size allocation yields a null pointer")
{
  kwk::heap_allocator alloc;

  auto                memory = allocate(alloc, 0, 16);
  TTS_EQUAL(memory, nullptr);
  TTS_NO_THROW(deallocate(alloc, memory), REQUIRED);
};

TTS_CASE("Heap allocator : allocation and deallocation round-trip")
{
  kwk::heap_allocator alloc;
  auto                memory = allocate(alloc, 64, 16);

  TTS_NOT_EQUAL(memory, nullptr);
  deallocate(alloc, memory);
};

TTS_CASE("Heap allocator : an over-aligned request is honored")
{
  kwk::heap_allocator alloc;
  auto                memory = allocate(alloc, 100, 256);

  TTS_NOT_EQUAL(memory, nullptr);
  TTS_EQUAL(reinterpret_cast<std::uintptr_t>(memory) % 256, std::uintptr_t {0});
  deallocate(alloc, memory);
};

TTS_CASE("Heap allocator : a request whose rounding overflows yields a null pointer")
{
  kwk::heap_allocator alloc;
  auto                memory = allocate(alloc, std::numeric_limits<std::size_t>::max(), 64);

  TTS_EQUAL(memory, nullptr);
};
