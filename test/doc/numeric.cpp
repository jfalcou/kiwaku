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
  // fixed<N> : a compile-time constant wrapper supporting arithmetic.
  constexpr auto c = 3_c + 2_c; // a kwk::constant<5>
  std::cout << "fixed 3_c + 2_c = " << c << " value " << static_cast<int>(kwk::constant<5>::value)
            << "\n";

  // ratio : a rational, reduced-friendly, comparable and arithmetic value.
  constexpr auto half = kwk::ratio {1, 2};
  constexpr auto q    = half * kwk::ratio {3, 4}; // 3/8
  std::cout << "(1/2)*(3/4) = " << q.num() << "/" << q.denom() << "\n";
  std::cout << "1/2 vs 5/7 : " << (half < kwk::ratio {5, 7}) << "\n";

  // kwk::_ : the wildcard — an unknown (dynamic) extent marker.
  std::cout << "wildcard: " << kwk::_ << "\n";

  // extremum : an affine mapping f(n) = (n*factor + offset)/divisor, from begin/end.
  auto n     = 100;
  auto e     = kwk::end;     // f(n) = n
  auto chain = (e + 10) * 2; // f(n) = 2n + 20
  std::cout << "end(" << n << ") -> " << e(n) << "\n";
  std::cout << "(end+10)*2(" << n << ") -> " << chain(n) << "  [offset " << chain.offset()
            << ", factor " << chain.factor() << "]\n";
}
