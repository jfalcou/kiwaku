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

int main()
{
  float data[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};

  auto  t         = kwk::table(kwk::source = data, kwk::shape {2_c, 3_c});
  auto  v         = kwk::view(kwk::source = data, kwk::shape {2_c, 3_c});
  auto  w         = kwk::view(kwk::source = t, kwk::shape {1_c, 3_c}, kwk::offset = 3);

  auto  report    = [ & ](char const* name, auto const& c)
  {
    std::cout << name << " size " << c->size() << " shape " << c->shape() << " stride "
              << c->stride() << " owns " << c->storage().owning << " aliases data "
              << (static_cast<void const*>(c->storage().data()) == data) << "\n";
  };

  std::cout << std::boolalpha;
  report("table", t);
  report("view ", v);
  report("window", w);

  std::cout << "window starts " << (w->storage().data() - t->storage().data())
            << " bytes after the table\n";
  std::cout << "window[0, 2] = " << w[ 0, 2 ] << " table[1, 2] = " << t[ 1, 2 ] << "\n";
}
