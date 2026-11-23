//======================================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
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

  // The three-type configuration trio describes the three numeric domains of the library :
  //   - size_type     : the width of every runtime extent and stride, and of size()/cosize();
  //   - index_type    : the signed per-axis coordinate domain `indexes()` enumerates and every
  //                     slicer iterates over;
  //   - position_type : a flat element offset, the operand of the byte step `index * byte_stride`.
  static_assert(std::is_same_v<kwk::config::size_type, int>);
  static_assert(std::is_same_v<kwk::config::index_type, int>);
  static_assert(std::is_same_v<kwk::config::position_type, std::size_t>);

  // A shape reports its size in the size type.
  auto shp = kwk::shape {3_c, 4_c};
  static_assert(std::is_same_v<decltype(shp.size()), kwk::config::size_type>);
  std::cout << "shape 3 x 4, size " << shp.size() << " (" << sizeof(kwk::config::size_type)
            << "-byte size type)\n";
}
