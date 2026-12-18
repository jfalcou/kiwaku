//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>

void print(char const* name, auto const& values)
{
  std::cout << name;
  kumi::for_each([](auto v) { std::cout << " " << static_cast<long long>(v); },
                 kumi::flatten_all(values));
  std::cout << "\n";
}

void describe(auto const& layout)
{
  print("  shape   ", layout.shape());
  print("  stride  ", layout.stride());
  std::cout << "  size    " << layout.size() << "\n";
  std::cout << "  cosize  " << layout.cosize() << "\n";
  std::cout << "  compact " << kwk::is_compact(layout) << "\n";
}

int main()
{
  std::cout << std::boolalpha;

  auto table = kwk::make_layout(kwk::shape {4, 6}, kwk::order::row_major);
  std::cout << "table\n";
  describe(table);

  auto [ position, slice ] = table[ kwk::drop_first(1), kwk::slicer {1, 6, 2} ];
  std::cout << "table[drop_first(1), slicer {1, 6, 2}]\n";
  describe(slice);
  print("  position", position);
  std::cout << "  slot     " << kumi::inner_product(position, kumi::flatten_all(table.stride()), 0)
            << "\n";

  auto [ last, reversed ] = table[ kwk::_, kwk::every(-2) ];
  std::cout << "table[_, every(-2)]\n";
  describe(reversed);
  print("  position", last);
  std::cout << "  slot     " << kumi::inner_product(last, kumi::flatten_all(table.stride()), 0)
            << "\n";
}
