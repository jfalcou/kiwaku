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
  auto fixed   = kwk::shape {2_c, 3_c, 4_c};
  auto rows    = kwk::to_stride(fixed, kwk::order::row_major);
  auto columns = kwk::to_stride(fixed, kwk::order::column_major);

  std::cout << "shape        " << fixed << " size " << fixed.size() << "\n";
  std::cout << "row-major    " << rows << " cosize " << rows.cosize(fixed) << "\n";
  std::cout << "column-major " << columns << " cosize " << columns.cosize(fixed) << "\n";

  auto mixed = kwk::shape {2, 3_c, 4_c};

  std::cout << "mixed        " << kwk::to_stride(mixed, kwk::order::row_major) << " "
            << kwk::to_stride(mixed, kwk::order::column_major) << "\n";

  auto nested = kwk::shape {
      2_c, kwk::shape {3_c, 4_c}
  };

  std::cout << "nested       " << kwk::to_stride(nested, kwk::order::row_major) << "\n";
  std::cout << "wide         " << kwk::stride {24, 8, 2}.cosize(fixed) << "\n";
}
