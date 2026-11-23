//======================================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>
#include <vector>

int main()
{
  // A *vector* is a dynamically-sized collection : its extent is a runtime value, so the shape uses
  // the runtime wildcard `kwk::_`. For a range source the extent is deduced from the source itself.
  std::vector<float> xs = {1.f, 2.f, 3.f, 4.f, 5.f};

  // A borrow over the vector's data : extent deduced, no shape needed.
  auto               v  = kwk::view(kwk::source = xs);
  std::cout << "view ndim " << v.ndim << " shape " << v->shape() << " : " << v[ 4 ] << "\n";

  // An owning table of the same runtime extent : copy value semantics.
  auto t = kwk::table(kwk::source = xs);
  std::cout << "table shape " << t->shape() << " size " << t->size() << "\n";

  // Growth is the caller's job : resize the source, then build a view over the whole buffer.
  xs.push_back(6.f);
  auto grown = kwk::view(kwk::source = xs);
  std::cout << "grown size " << grown->size() << " : " << grown[ 5 ] << "\n";
}
