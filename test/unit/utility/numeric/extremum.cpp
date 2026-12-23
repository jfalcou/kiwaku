//==================================================================================================
/**
  KIWAKU - Shape Up Your Data - Copyright: KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <sstream>
#include <string>

TTS_CASE("extremum : arithmetic with values")
{
  using namespace kwk::literals;

  TTS_WHEN("Initializing extrema")
  {
    auto b = kwk::begin; // (n*0 + 0)/1
    auto e = kwk::end;   // (n*1 + 0)/1

    TTS_AND_THEN("Evaluation")
    {
      int  n = 100;
      int  m = 200;
      auto g = 10_c;
      // Traditionnal math on the result
      TTS_EQUAL(e(n), 100);
      TTS_EQUAL(e(m), 200);
      TTS_EQUAL(e(g), 10_c);

      TTS_EQUAL(b(n), 0);
      TTS_EQUAL(b(m), 0);
      TTS_EQUAL(b(g), 0);
    }

    TTS_AND_THEN("Multiplication")
    {
      // f(n) = n * 2
      auto e2 = e * 2;
      TTS_EQUAL(e2(10), 20);
      TTS_EQUAL(e2(50), 100);

      auto e2c = e * 2_c;
      TTS_EQUAL(e2c(10_c), 20_c);
      TTS_EQUAL(e2c(50_c), 100_c);

      // f(n) = n * 0
      auto e0 = e * 0;
      TTS_EQUAL(e0(100), 0);

      auto e0c = e * 0_c;
      TTS_EQUAL(e0c(100_c), 0_c);
    }

    TTS_AND_THEN("Addition")
    {
      // f(n) = n + 5
      auto e_plus_5 = e + 5;
      TTS_EQUAL(e_plus_5(10), 15);
      TTS_EQUAL(e_plus_5(0), 5);

      auto e_plus_5c = e + 5_c;
      TTS_EQUAL(e_plus_5c(10_c), 15_c);
      TTS_EQUAL(e_plus_5c(0_c), 5_c);

      // f(n) = 0 + 10
      auto b_plus_10 = b + 10;
      TTS_EQUAL(b_plus_10(100), 10);

      // f(n) = 0 + 10
      auto b_plus_10c = b + 10_c;
      TTS_EQUAL(b_plus_10c(100_c), 10_c);
    }

    TTS_AND_THEN("Chains")
    {
      // f(n) = (n + 10) * 2 = 2n + 20
      auto chain = (e + 10) * 2;
      TTS_EQUAL(chain(10), 40);
      TTS_EQUAL(chain.offset(), 20);
      TTS_EQUAL(chain.factor(), 2);

      // f(n) = (n + 10) * 2 = 2n + 20
      auto chainc = (e + 10_c) * 2_c;
      TTS_EQUAL(chainc(10_c), 40_c);
      TTS_EQUAL(chainc.offset(), 20_c);
      TTS_EQUAL(chainc.factor(), 2_c);
    }
  }
};

TTS_CASE("extremum : mixed signed/unsigned comparisons do not sign-wrap")
{
  using namespace kwk::literals;

  TTS_WHEN("Comparing an unsigned-offset extremum with its signed spelling")
  {
    auto const u7 = kwk::extremum {
        std::size_t {7},
         kwk::ratio {kwk::fixed<0>, kwk::fixed<1>}
    };
    auto const i7 = kwk::extremum {
        7, kwk::ratio {kwk::fixed<0>, kwk::fixed<1>}
    };

    TTS_EXPECT(u7 == i7);
    TTS_EXPECT(i7 == u7);
    TTS_EXPECT(u7 <= i7);
    TTS_EXPECT(!(u7 < i7));
    TTS_EXPECT(u7 == 7);
    TTS_EXPECT(7 == u7);
  }

  TTS_WHEN("'i before the end' spelled with an unsigned arithmetic")
  {
    auto const drop_u = kwk::end - std::size_t {3};
    auto const drop_s = kwk::end - 3;

    TTS_EXPECT(drop_u == drop_s);
    TTS_EXPECT(drop_s == drop_u);

    auto const drop2_u = kwk::end - std::size_t {2};
    TTS_EXPECT(drop_u < drop2_u);
    TTS_EXPECT(drop2_u > drop_u);
    TTS_EXPECT(drop_s < drop2_u);
  }
};

TTS_CASE("The unary minus of kwk::extremum negates the offset and the factor")
{
  TTS_EQUAL((-(kwk::end - 2))(10), -8);
  TTS_EQUAL((-(kwk::end + 3))(10), -13);
  TTS_EQUAL((-kwk::end)(10), -10);
  TTS_EQUAL((-(kwk::end * 2U))(10), -20);
};

TTS_CASE("kwk::extremum writes the formula it computes")
{
  auto text = [](auto e)
  {
    std::ostringstream os;
    os << e;
    return os.str();
  };

  TTS_EQUAL(text(kwk::end), std::string {"end"});
  TTS_EQUAL(text(kwk::end - 2), std::string {"end - 2"});
  TTS_EQUAL(text(kwk::end + 1), std::string {"end + 1"});
  TTS_EQUAL(text(kwk::end / 2 - 1), std::string {"(end - 2) / 2"});
  TTS_EQUAL(text(kwk::end / 3), std::string {"end / 3"});
  TTS_EQUAL(text(2 * kwk::end), std::string {"2 * end"});
  TTS_EQUAL(text(-(kwk::end - 2)), std::string {"-1 * end + 2"});
  TTS_EQUAL(text(kwk::begin), std::string {"0"});
};

TTS_CASE("kwk::extremum orders affine bounds whatever the signs of their divisors")
{
  auto const below = (kwk::end + 1) / -2;
  auto const above = (-kwk::end) / 2;

  TTS_EXPECT(below < above);
  TTS_EXPECT(above > below);
  TTS_EXPECT(kwk::end / -2 < kwk::begin);
};
