//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>

namespace my
{
  struct every_third
  {
    std::size_t from;
  };

  auto to_slicer(every_third e) { return kwk::slicer {e.from, kwk::end, 3}; }
}

int main()
{
  int  data[ 8 ] = {0, 10, 20, 30, 40, 50, 60, 70};
  auto v         = kwk::view(kwk::source = data, kwk::shape {8});

  auto show      = [ & ](auto const& subscript)
  {
    auto const s = v[ kwk::to_slicer(subscript) ];
    for(auto i: s->indexes(0)) std::cout << s[ i ] << " ";
    std::cout << "\n";
  };

  show(2);                   // the index 2
  show(kwk::end - 1);        // the last index
  show(kwk::_);              // the whole dimension
  show(my::every_third {1}); // a type of another library
}
