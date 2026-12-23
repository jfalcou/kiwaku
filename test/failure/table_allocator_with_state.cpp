//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - an allocator is an empty class

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

struct arena_allocator
{
  std::byte*   arena;

  friend void* allocate(arena_allocator& a, std::size_t, std::size_t) { return a.arena; }
  friend void  deallocate(arena_allocator&, void*) {}
};

int main()
{
  std::byte arena[ 64 ];
  auto t = kwk::table(kwk::shape {4_c}, kwk::as<float>(), kwk::allocator = arena_allocator {arena});
}
