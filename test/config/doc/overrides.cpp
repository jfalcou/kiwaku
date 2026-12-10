//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <cstdint>
#include <iostream>
#include <stdexcept>
#include <type_traits>

using namespace kwk::literals;

int main()
{
  auto shp = kwk::shape {3_c, 4_c};
  static_assert(std::is_same_v<decltype(shp.size()), std::int64_t>);

  // The handler of kwk_config.hpp throws in place of the report on std::cerr.
  try
  {
    KIWAKU_ASSERT(shp.size() == 10, "3 x 4 elements");
  }
  catch(std::logic_error const& e)
  {
    std::cout << "assertion failed: " << e.what() << "\n";
  }
}
