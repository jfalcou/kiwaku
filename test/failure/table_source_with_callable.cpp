//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
// build error: [KIWAKU] - a collection has one value source

#include <kiwaku/kiwaku.hpp>

using namespace kwk::literals;

int main()
{
  float data[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  auto  t         = kwk::table(
      kwk::source   = data,
      kwk::callable = [](kwk::config::position_type k) { return float(k); },
      kwk::shape {4_c});
}
