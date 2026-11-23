//======================================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>

using namespace kwk::literals;

// A custom allocator is any type satisfying kwk::concepts::allocator : it must provide free
// `allocate(alloc, size)` and `deallocate(alloc, ptr)` functions. This counting allocator wraps
// malloc/free and tallies live allocations (a static counter, since the builder may work through a
// copy of the option's stored allocator).
struct counting_allocator
{
  static inline std::size_t live = 0;

  friend void*              allocate(counting_allocator&, std::size_t size)
  {
    ++live;
    return std::malloc(size);
  }
  friend void deallocate(counting_allocator&, void* ptr)
  {
    --live;
    std::free(ptr);
  }
};

int main()
{
  // Hand the allocator to a *table* via `kwk::allocator = ...`; the builder uses it to allocate
  // the owning storage region (any type satisfying the concept is accepted).
  {
    auto t = kwk::table(kwk::shape {4_c}, kwk::allocator = counting_allocator {});
    for(std::ptrdiff_t i = 0; i < 4; ++i) t[ i ] = static_cast<int>(i) * 10;
    std::cout << "t[2] = " << t[ 2 ] << "  live allocations = " << counting_allocator::live << "\n";
  }
  std::cout << "after table scope, live allocations = " << counting_allocator::live << "\n";
}
