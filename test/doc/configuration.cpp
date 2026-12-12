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
#include <type_traits>

using namespace kwk::literals;

int main()
{
  // The build version is exposed at the root namespace.
  std::cout << "KIWAKU version " << kwk::version << "\n";

  // kwk::config's three types are the library's numeric domains : size (width of extents, strides,
  // size()/cosize()), index (signed per-axis coordinate domain), position (flat element offset).
  static_assert(std::is_same_v<kwk::config::size_type, std::ptrdiff_t>);
  static_assert(std::is_same_v<kwk::config::index_type, std::ptrdiff_t>);
  static_assert(std::is_same_v<kwk::config::position_type, std::size_t>);

  // A static table of at most stack_limit() bytes stores its elements inline.
  static_assert(kwk::config::stack_limit() == 4096);

  // A shape reports its size in the size type.
  auto shp = kwk::shape {3_c, 4_c};
  static_assert(std::is_same_v<decltype(shp.size()), kwk::config::size_type>);
  std::cout << "shape 3 x 4, size " << shp.size() << " (" << sizeof(kwk::config::size_type)
            << "-byte size type)\n";
}
