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

struct grid
{
  float cells[ 6 ];
};

template<> struct kwk::config::preprocess_source<grid&>
{
  static constexpr auto from(grid& g) noexcept
  {
    return kwk::options {
        kwk::__::pointer_option {g.cells},
        kwk::kind     = kwk::as<float>(),
        kwk::of_shape = kwk::shape {2_c, 3_c}
    };
  }
};

int main()
{
  grid g {
      {1.f, 2.f, 3.f, 4.f, 5.f, 6.f}
  };

  auto v = kwk::view(kwk::source = g);
  auto t = kwk::table(kwk::source = g, kwk::shape {3_c, 2_c});

  std::cout << "view  shape " << v->shape() << " v[1, 0] = " << v[ 1, 0 ] << "\n";
  std::cout << "table shape " << t->shape() << " t[1, 0] = " << t[ 1, 0 ] << "\n";

  v[ 1, 0 ] = 40.f;
  std::cout << "cells[3] = " << g.cells[ 3 ] << " t[1, 1] = " << t[ 1, 1 ] << "\n";
}
