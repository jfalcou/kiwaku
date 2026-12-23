//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <vector>

using kwk::_;

namespace user
{
  struct odd
  {
  };

  auto to_slicer(odd const&) noexcept { return kwk::slicer {1, _, 2}; }
}

TTS_CASE("Subscript : an index beside a slicer selects one index of its dimension")
{
  using namespace kwk::literals;

  int ref[ 12 ];
  for(int k = 0; k < 12; ++k) ref[ k ] = k;

  auto check = [ & ](auto m)
  {
    auto col = m[ _, 1 ];
    TTS_EQUAL(col->shape(), (kwk::shape {3, 1}));
    for(int i = 0; i < 3; ++i) TTS_EQUAL((col[ i, 0 ]), (m[ i, 1 ]));

    auto row = m[ 2, kwk::slicer {1, 4, 2} ];
    TTS_EQUAL(row->shape(), (kwk::shape {1, 2}));
    TTS_EQUAL((row[ 0, 0 ]), (m[ 2, 1 ]));
    TTS_EQUAL((row[ 0, 1 ]), (m[ 2, 3 ]));

    auto constant = m[ kwk::slicer {1, _, 1}, 3_c ];
    TTS_EQUAL(constant->shape(), (kwk::shape {2, 1}));
    TTS_EQUAL((constant[ 1, 0 ]), (m[ 2, 3 ]));

    auto last = m[ kwk::end - 1, _ ];
    TTS_EQUAL(last->shape(), (kwk::shape {1, 4}));
    TTS_EQUAL((last[ 0, 0 ]), (m[ 2, 0 ]));

    auto odd = m[ 0, user::odd {} ];
    TTS_EQUAL(odd->shape(), (kwk::shape {1, 2}));
    TTS_EQUAL((odd[ 0, 1 ]), (m[ 0, 3 ]));

    col[ 1, 0 ] = 99;
    TTS_EQUAL((m[ 1, 1 ]), 99);
    TTS_TYPE_IS(std::remove_cvref_t<decltype(m[ 1, 1 ])>, int);
  };

  check(kwk::table(kwk::source = ref, kwk::shape {3_c, 4_c}));
  check(kwk::table(kwk::source = ref, kwk::shape {3, 4}));
  check(kwk::table(
      kwk::source = ref, kwk::shape {3_c, 4_c}, kwk::storage_order = kwk::order::column_major));
  check(kwk::view(kwk::source = ref, kwk::shape {3_c, 4_c}));

  auto t = kwk::table(kwk::source = ref, kwk::shape {3_c, 4_c});
  TTS_TYPE_IS(std::remove_cvref_t<decltype(t[ _, 1 ]->shape())>, decltype(kwk::shape {3_c, 1_c}));
  TTS_EXPECT_NOT_COMPILES(t, { (t[ _, 1.5 ]); });
  TTS_EXPECT_NOT_COMPILES(t, { t[ _ ]; });
};

TTS_CASE("Subscript : an index beside a slicer goes through the base index and the boundary")
{
  using namespace kwk::literals;

  int ref[ 12 ];
  for(int k = 0; k < 12; ++k) ref[ k ] = k;

  auto f  = kwk::view(kwk::source = ref, kwk::shape {3_c, 4_c}, kwk::fortran_index);
  auto f1 = f[ _, 1 ];
  TTS_EQUAL((f1[ 1, 1 ]), (f[ 1, 1 ]));
  TTS_EQUAL((f1[ 3, 1 ]), (f[ 3, 1 ]));

  auto c = kwk::view(kwk::source = ref, kwk::shape {3_c, 4_c}, kwk::clamp);
  TTS_EQUAL((c[ _, 9 ][ 1, 0 ]), 7);
  TTS_EQUAL((c[ -5, _ ][ 0, 2 ]), 2);

  auto q = kwk::view(kwk::source = ref, kwk::shape {3_c, 4_c}, kwk::continuous = kwk::floor);
  TTS_EQUAL((q[ _, 1.7 ][ 2, 0 ]), 9);
};

TTS_CASE("Subscript : an index beside the wildcard selects a tile of a blocked shape")
{
  using namespace kwk::literals;

  std::vector<int> src(16);
  for(std::size_t k = 0; k < src.size(); ++k) src[ k ] = static_cast<int>(k);
  auto t    = kwk::table(kwk::source   = src,
                         kwk::of_shape = kwk::shape {
                             2_c, 2_c, kwk::shape {2_c, 2_c}
  });

  auto tile = t[ 1, 0, _ ];
  TTS_EQUAL(tile->size(), kwk::config::size_type {4});
  TTS_EQUAL((tile[ 0, 0, 1, 1 ]), (t[ 1, 0, 1, 1 ]));

  auto column = t[ _, 1, _ ];
  TTS_EQUAL(column->size(), kwk::config::size_type {8});
  TTS_EQUAL((column[ 1, 0, 0, 1 ]), (t[ 1, 1, 0, 1 ]));
};

TTS_CASE("Subscript : a slice of an empty region is empty")
{
  using namespace kwk::literals;

  int        ref[ 12 ] = {};
  auto const columns   = kwk::slicer {2, _, 1};
  auto const check     = [ & ](auto const& m, auto const& expected)
  {
    TTS_EQUAL((m[ _, columns ]->shape()), expected);
    TTS_EQUAL((m[ _, 1 ]->shape()), (kwk::shape {0, 1}));
  };

  check(kwk::view(kwk::source = ref, kwk::shape {0, 4}), kwk::shape {0, 2});
  check(kwk::view(kwk::source = ref, kwk::shape {0_c, 4_c}), kwk::shape {0, 2});

  auto m = kwk::view(kwk::source = ref, kwk::shape {3, 4});
  check(m[ kwk::slicer {3, _, 1}, _ ], kwk::shape {0, 2});

  auto const cyclic = [](auto i, auto n) { return i % static_cast<std::ptrdiff_t>(n); };
  check(kwk::view(kwk::source = ref, kwk::shape {0, 4}, kwk::halo(cyclic)), kwk::shape {0, 2});
};

TTS_CASE("Subscript : an index beside a slicer selects an element of the collection")
{
  int  ref[ 30 ] = {};
  auto h         = kwk::view(kwk::source    = ref + 7,
                             kwk::of_shape  = kwk::shape {3, 4},
                             kwk::of_stride = kwk::stride {6, 1},
                             kwk::extend<1>);
  TTS_EQUAL((h[ _, 3 ]->shape()), (kwk::shape {3, 1}));
  TTS_THROW((h[ _, -1 ]), char const*);
  TTS_THROW((h[ _, 4 ]), char const*);
  TTS_THROW((h[ 3, _ ]), char const*);
};

TTS_CASE("Subscript : a slice of at most one index has the stride of its dimension")
{
  int ref[ 12 ];
  for(int k = 0; k < 12; ++k) ref[ k ] = k;
  auto m     = kwk::view(kwk::source = ref, kwk::shape {3, 4});

  auto first = m[ kwk::every(std::int64_t {1} << 62), _ ];
  TTS_EQUAL(first->shape(), (kwk::shape {1, 4}));
  TTS_EQUAL((first[ 0, 3 ]), 3);

  auto down = m[ kwk::slicer {2, 1, -1}, _ ];
  TTS_EQUAL(down->shape(), (kwk::shape {1, 4}));
  TTS_EQUAL((down[ 0, 1 ]), 9);

  TTS_EQUAL((m[ kwk::slicer {0, 2, -1}, _ ]->shape()), (kwk::shape {0, 4}));
};

TTS_CASE("Subscript : a tuple of indices and wildcards is nothrow when its subscripts are")
{
  using namespace kwk::literals;
  using K = kumi::tuple<kumi::tuple<float, double>, int>;
  auto a  = kwk::table(kwk::as<K>(),
                       kwk::of_shape      = kwk::shape {2_c, 3_c, 4_c},
                       kwk::storage_order = kwk::order::aosoa);

  TTS_EXPECT_NOT(noexcept(a[ _, 1, _ ]));
  TTS_EXPECT_NOT(noexcept(a[ kumi::tuple {_, 1, _} ]));
  TTS_EXPECT(noexcept(a[ kumi::tuple {1, 1, 1} ]));
};

TTS_CASE("kwk::_ alone slices a one-dimensional collection whole")
{
  int  ref[ 5 ] = {0, 1, 2, 3, 4};
  auto v        = kwk::view(kwk::source = ref, kwk::shape {5});
  auto all      = v[ _ ];

  TTS_EQUAL(all->shape(), (kwk::shape {5}));
  for(int i = 0; i < 5; ++i) TTS_EQUAL(all[ i ], v[ i ]);
};

TTS_CASE("kwk::_ converts to no integer and models no constant concept")
{
  TTS_EXPECT_NOT((std::convertible_to<kwk::wildcard_t, std::size_t>));
  TTS_EXPECT_NOT((std::convertible_to<kwk::wildcard_t, int>));
  TTS_EXPECT_NOT(kwk::concepts::static_constant<kwk::wildcard_t>);
  TTS_EXPECT_NOT(kwk::concepts::integral_arithmetic_value<kwk::wildcard_t>);
  TTS_EXPECT_NOT((kwk::concepts::position<kumi::tuple<kwk::wildcard_t, int>>));
};
