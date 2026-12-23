//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - an allocator is default-constructible

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

struct tagged_allocator
{
  explicit tagged_allocator(int) {}

  friend void* allocate(tagged_allocator&, std::size_t size, std::size_t alignment)
  {
    return allocate(kwk::heap, size, alignment);
  }
  friend void deallocate(tagged_allocator&, void* ptr) { deallocate(kwk::heap, ptr); }
};

int main()
{
  auto t = kwk::table(kwk::shape {4_c}, kwk::as<float>(), kwk::allocator = tagged_allocator {1});
}
