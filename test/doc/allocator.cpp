//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>

using namespace kwk::literals;

// Any type with free allocate(alloc, size, alignment) / deallocate(alloc, ptr) functions is a kwk
// allocator. The static counter: the builder may work through a copy of the stored allocator.
struct counting_allocator
{
  static inline std::size_t live = 0;

  friend void*              allocate(counting_allocator&, std::size_t size, std::size_t alignment)
  {
    ++live;
    return allocate(kwk::heap, size, alignment);
  }
  friend void deallocate(counting_allocator&, void* ptr)
  {
    --live;
    deallocate(kwk::heap, ptr);
  }
};

int main()
{
  // Hand the allocator to a table via `kwk::allocator = ...`; the builder allocates the storage.
  {
    auto t = kwk::table(kwk::shape {4_c}, kwk::allocator = counting_allocator {});
    for(std::ptrdiff_t i = 0; i < 4; ++i) t[ i ] = static_cast<int>(i) * 10;
    std::cout << "t[2] = " << t[ 2 ] << "  live allocations = " << counting_allocator::live << "\n";
  }
  std::cout << "after table scope, live allocations = " << counting_allocator::live << "\n";
}
