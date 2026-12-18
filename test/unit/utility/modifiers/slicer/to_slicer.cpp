//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <cstdint>
#include <limits>
#include <stdexcept>
#include <type_traits>

using kwk::_;

namespace user
{
  struct every_third
  {
    std::size_t offset;
  };

  auto to_slicer(every_third const& e) noexcept { return kwk::slicer {e.offset, kwk::end, 3}; }

  struct throwing
  {
  };

  auto to_slicer(throwing const&)
  {
    throw std::runtime_error("no slicer");
    return kwk::slicer {0, 1, 1};
  }

  struct not_a_slicer
  {
  };

  auto to_slicer(not_a_slicer const&) noexcept { return 3; }

  struct middle
  {
    constexpr auto offset() const noexcept { return 0; }
    constexpr auto ratio() const noexcept { return kwk::ratio {1, 2}; }
  };
}

TTS_CASE("to_slicer : the concept and the conversion accept the same types")
{
  using namespace kwk::literals;

  TTS_CONSTEXPR_EXPECT(kwk::concepts::slicer<int>);
  TTS_CONSTEXPR_EXPECT(kwk::concepts::slicer<kwk::constant<1>>);
  TTS_CONSTEXPR_EXPECT(kwk::concepts::slicer<kwk::wildcard_t>);
  TTS_CONSTEXPR_EXPECT(kwk::concepts::slicer<decltype(kwk::end - 1)>);
  TTS_CONSTEXPR_EXPECT(kwk::concepts::slicer<decltype(kwk::every(2))>);
  TTS_CONSTEXPR_EXPECT(kwk::concepts::slicer<decltype(kwk::every(2)[ kwk::last(1) ])>);
  TTS_CONSTEXPR_EXPECT(kwk::concepts::slicer<user::every_third>);
  TTS_CONSTEXPR_EXPECT_NOT(kwk::concepts::slicer<double>);
  TTS_CONSTEXPR_EXPECT_NOT(kwk::concepts::slicer<decltype([](auto n) { return n; })>);
  TTS_CONSTEXPR_EXPECT_NOT(kwk::concepts::slicer<user::not_a_slicer>);
  TTS_CONSTEXPR_EXPECT(kwk::concepts::extremum<user::middle>);
  TTS_CONSTEXPR_EXPECT_NOT(kwk::concepts::slicer<user::middle>);

  auto const shp = kwk::shape {10};
  TTS_EQUAL(kwk::reshape(shp, 2), (kwk::shape {1}));
  TTS_EQUAL(kwk::origin(shp, 2), (kumi::tuple {2}));
  TTS_EQUAL(kwk::reshape(shp, _), (kwk::shape {10}));
  TTS_EQUAL(kwk::reshape(shp, user::every_third {1}), (kwk::shape {3}));
};

TTS_CASE("to_slicer : an extremum is the one index it maps the extent to")
{
  auto const shp = kwk::shape {10};
  TTS_EQUAL(kwk::reshape(shp, kwk::end - 1), (kwk::shape {1}));
  TTS_EQUAL(kwk::origin(shp, kwk::end - 1), (kumi::tuple {9}));
  TTS_EQUAL(kwk::origin(shp, kwk::end / 2), (kumi::tuple {5}));
  TTS_EQUAL(kwk::reshape(shp, kwk::end), (kwk::shape {0}));
};

TTS_CASE("to_slicer : an exception of a conversion reaches the caller of the slice")
{
  float ref[ 4 ] = {1, 2, 3, 4};
  auto  v        = kwk::view(kwk::source = ref, kwk::shape {4});

  TTS_EXPECT(noexcept(kwk::to_slicer(user::every_third {1})));
  TTS_EXPECT_NOT(noexcept(kwk::to_slicer(user::throwing {})));
  TTS_THROW(v[ user::throwing {} ], std::runtime_error);
  TTS_THROW(kwk::every(1)[ user::throwing {} ], std::runtime_error);
};

TTS_CASE("to_slicer : the largest index of a type is one index, and a constant stays a constant")
{
  auto const shp   = kwk::shape {5000000000L};
  auto const check = [ & ](auto top)
  {
    TTS_EQUAL(kwk::reshape(shp, top), (kwk::shape {1}));
    TTS_EQUAL(kumi::get<0>(kwk::origin(shp, top)), static_cast<std::int64_t>(top));
  };
  check(std::numeric_limits<int>::max());
  check(std::numeric_limits<unsigned int>::max());

  using namespace kwk::literals;
  TTS_TYPE_IS(decltype(kwk::reshape(kwk::shape {7_c}, std::integral_constant<int, 2> {})),
              decltype(kwk::shape {1_c}));
};

TTS_CASE("to_slicer : constants that span a nested axis select it whole")
{
  using namespace kwk::literals;
  auto const shp = kwk::shape {
      4_c, kwk::shape {2_c, 2_c}
  };
  TTS_TYPE_IS(decltype(kwk::reshape(shp, _, kwk::slicer {0_c, kwk::end, 1_c})),
              std::remove_const_t<decltype(shp)>);
};
