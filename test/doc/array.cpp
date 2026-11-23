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
  // An *array* is a fixed-size, fully-static collection : every extent is a compile-time constant,
  // so its shape carries no runtime geometry at all.
  float data[ 4 ] = {1.f, 2.f, 3.f, 4.f};

  // A borrow (view) over the C array, with a fully-static shape {4}.
  auto  v         = kwk::view(kwk::source = data, kwk::shape {4_c});
  std::cout << "view ndim " << v.ndim << " size " << v->size() << " : " << v[ 2 ] << "\n";

  // An owning table copies the source into a region it owns : value semantics.
  auto t = kwk::table(kwk::source = data, kwk::shape {4_c});
  t[ 3 ] = 40.f;
  std::cout << "table shape " << t->shape() << " : " << t[ 3 ] << " (source unchanged " << data[ 3 ]
            << ")\n";
}
