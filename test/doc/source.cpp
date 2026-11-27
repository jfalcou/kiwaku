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

using namespace kwk::literals;

int main()
{
  // A source feeds data into a collection. KIWAKU recognizes several kinds of source, all set
  // through the `kwk::source = ...` option; the builder derives the element type and shape from
  // whatever source you hand it. A collection is a source too : a view over one borrows its
  // region and derives its whole traversal from the collection's own components (see (5)).

  // (1) A raw pointer : the classic borrowed C-array / malloc region.
  float raw[ 4 ] = {1.f, 2.f, 3.f, 4.f};
  auto  p        = kwk::view(kwk::source = raw, kwk::shape {4_c});
  std::cout << "pointer source : " << p[ 0 ] << " " << p[ 2 ] << "\n";

  // (2) A contiguous range (std::vector, std::array, ...) : shape is deduced from its size.
  std::vector<float> vec = {10.f, 20.f, 30.f};
  auto               r   = kwk::view(kwk::source = vec);
  std::cout << "range source  : shape " << r->shape() << " -> " << r[ 1 ] << "\n";

  // (3) A braced initializer list : a borrowed-free, owning table built straight from the list.
  auto l = kwk::table({
      {1, 2, 3},
      {4, 5, 6}
  });
  std::cout << "il source     : shape " << l->shape() << " -> " << l[ 1, 2 ] << "\n";

  // (4) A tuple of per-field pointers : a struct-of-arrays source (see the SoA example).
  std::array<float, 3>  xs = {1.f, 2.f, 3.f};
  std::array<double, 3> ys = {10., 20., 30.};
  using K                  = kumi::tuple<float, double>;
  auto s =
      kwk::table(kwk::source = kumi::tuple {xs.data(), ys.data()}, kwk::shape {3_c}, kwk::as<K>());
  std::cout << "tuple source  : kind " << s->kind() << "  x[1] " << kwk::get<0>(s)[ 1 ] << "\n";

  // (5) A collection : set with `kwk::source = ...` like any other source. The view derives its
  // whole traversal — kind, storage order, shape, addressing — from the collection's own
  // components and borrows the collection's region, so the two share the same bytes.
  auto m = kwk::view(kwk::source = r);
  m[ 1 ] = 21.f;
  std::cout << "source option : r[1] " << r[ 1 ] << "  m[1] " << m[ 1 ] << "\n";
}
