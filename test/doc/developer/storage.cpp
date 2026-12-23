//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <cstddef>
#include <functional>
#include <iostream>

using namespace kwk::literals;

template<typename C> void report(char const* name, C& c)
{
  auto const* object = reinterpret_cast<std::byte const*>(&c);
  auto const* bytes  = static_cast<std::byte const*>(c->storage().data());
  bool const  inside = !std::less<> {}(bytes, object) && std::less<> {}(bytes, object + sizeof(C));

  std::cout << name << " sizeof " << sizeof(C) << " owning " << kwk::storage_of_t<C>::owning
            << " inside " << inside << "\n";
}

int main()
{
  float data[ 7 ] = {1, 2, 3, 4, 5, 6, 7};

  auto  v         = kwk::view(kwk::source = data, kwk::shape {7_c});
  auto  t         = kwk::table(kwk::source = data, kwk::shape {7_c});
  auto  h         = kwk::table(kwk::source = data, kwk::shape {7_c}, kwk::allocator = kwk::heap);
  auto  d         = kwk::table(kwk::source = data, kwk::shape {7});
  auto  l         = kwk::table(kwk::shape {512_c}, kwk::as<double>());
  auto  p         = kwk::table(kwk::shape {513_c}, kwk::as<double>());

  std::cout << "stack limit " << kwk::config::stack_limit() << "\n";
  report("view              ", v);
  report("table             ", t);
  report("table, kwk::heap  ", h);
  report("table, shape {7}  ", d);
  report("table, 512 double ", l);
  report("table, 513 double ", p);

  v[ 1 ] = 8.f;
  t[ 0 ] = 9.f;
  std::cout << "data  " << data[ 0 ] << " " << data[ 1 ] << "\n";
  std::cout << "table " << t[ 0 ] << " " << t[ 1 ] << "\n";
}
