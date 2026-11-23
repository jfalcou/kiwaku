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

int main()
{
  // A kwk::options bag aggregates the individual settings passed to a container factory. Each
  // setting (source, kind, shape, ...) is a named field in the bag.
  int  buf[ 6 ] = {1, 2, 3, 4, 5, 6};
  auto o        = kwk::options(kwk::source = buf, kwk::as<int>(), kwk::shape {2_c, 3_c});

  // `contains` reports whether a setting is present in the bag.
  std::cout << "has source : " << std::boolalpha << o.contains(kwk::source) << "\n";
  std::cout << "has kind   : " << o.contains(kwk::kind) << "\n";
  std::cout << "has shape  : " << o.contains(kwk::of_shape) << "\n";

  // `operator[]` yields a `maybe` : engaged when the setting is present, empty otherwise.
  std::cout << "kind present : " << static_cast<bool>(o[ kwk::kind ]) << "\n";
  std::cout << "stride present : " << static_cast<bool>(o[ kwk::of_stride ]) << "\n";
}
