//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <cstddef>
#include <iostream>

using namespace kwk::literals;

struct tracer
{
  friend void* allocate(tracer&, std::size_t size, std::size_t alignment)
  {
    std::cout << "tracer allocates " << size << " bytes aligned on " << alignment << "\n";
    return allocate(kwk::heap, size, alignment);
  }

  friend void deallocate(tracer&, void* ptr)
  {
    std::cout << "tracer frees a region\n";
    deallocate(kwk::heap, ptr);
  }
};

int main()
{
  int  data[ 6 ] = {1, 2, 3, 4, 5, 6};

  auto t = kwk::table(kwk::source = data, kwk::shape {2_c, 3_c}, kwk::allocator = tracer {});
  auto g = kwk::table(kwk::source = data,
                      kwk::shape {2_c, 3_c},
                      kwk::of_stride = kwk::stride {4_c, 1_c},
                      kwk::allocator = tracer {});
  auto c = t;

  std::cout << "copy " << c[ 1, 2 ] << " gapped " << g[ 1, 2 ] << "\n";
}
