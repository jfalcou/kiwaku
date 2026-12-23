//==================================================================================================
/**
  KIWAKU - Shape Up Your Data - Copyright: KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <kumi/tuple.hpp>
#include <cstddef>

using namespace kwk::literals;

//==================================================================================================
// Pinned public shape utilities : equivalent, squeeze, N_D.
//==================================================================================================

TTS_CASE("Shape : squeeze removes trivial dimensions")
{
  using kwk::shape;

  TTS_EQUAL(shape {3}, kwk::squeeze(shape {1_c, 3}));
  TTS_EQUAL(shape {3}, kwk::squeeze(shape {3, 1_c}));
  TTS_EQUAL((shape {3, 4}), kwk::squeeze(shape {1_c, 3, 1_c, 4}));
  TTS_EQUAL((shape {3, 4}), kwk::squeeze(shape {3, 1_c, 4}));
  TTS_EQUAL(shape {}, kwk::squeeze(shape {1_c}));              // all-trivial collapses to empty
  TTS_EQUAL((shape {3, 5, 7}), kwk::squeeze(shape {3, 5, 7})); // no trivial dims : unchanged
};

TTS_CASE("Shape : equivalent detects the same data space across trivial dimensions")
{
  using kwk::shape;

  TTS_EXPECT(kwk::equivalent(shape {3}, shape {1_c, 3}));
  TTS_EXPECT(kwk::equivalent(shape {3}, shape {1_c, 1_c, 3}));
  TTS_EXPECT(kwk::equivalent(shape {3, 4}, shape {1_c, 3, 4}));
  TTS_EXPECT(kwk::equivalent(shape {3, 4}, shape {3, 1_c, 4}));
  TTS_EXPECT(kwk::equivalent(shape {3, 1_c, 4}, shape {3, 4}));

  TTS_EXPECT_NOT(kwk::equivalent(shape {3, 5}, shape {5, 3}));

  TTS_EXPECT_NOT(kwk::equivalent(shape {2, 6}, shape {3, 4}));
  TTS_EXPECT_NOT(kwk::equivalent(shape {15}, shape {3, 5}));

  TTS_EXPECT(kwk::equivalent(shape {1_c}, shape {}));
};

TTS_CASE("Shape : N_D builds the n-dimensional wildcard shape")
{
  TTS_EQUAL(decltype(0_D)::ndim, 0);
  TTS_EQUAL(decltype(1_D)::ndim, 1);
  TTS_EQUAL(decltype(2_D)::ndim, 2);
  TTS_EQUAL(decltype(4_D)::ndim, 4);
  TTS_EQUAL(decltype(12_D)::ndim, 12);

  TTS_EQUAL(decltype(2_D)::ndim, decltype(kwk::shape {kwk::_, kwk::_})::ndim);

  TTS_EQUAL((4_D).size(), 0);

  TTS_EXPECT(kwk::equivalent(4_D, 4_D));
  TTS_EXPECT(kwk::equivalent(1_D, 1_D));
};

TTS_CASE("Shape : the sizes past 2^31 are exact")
{
  using namespace kwk::literals;

  TTS_CONSTEXPR_EQUAL(kwk::shape {3000000000_c}.size(), 3000000000LL);

  // Each extent fits 32 bits, and the product is 2^33.
  constexpr kwk::shape fixed {4194304_c, 2048_c};
  TTS_CONSTEXPR_EQUAL(fixed.size(), 8589934592LL);
  TTS_CONSTEXPR_EQUAL(kwk::to_stride(fixed, kwk::order::row_major).cosize(fixed), 8589934592LL);

  kwk::shape const dynamic {4194304, 2048};
  TTS_EQUAL(dynamic.size(), 8589934592LL);
  TTS_EQUAL(kwk::to_stride(dynamic, kwk::order::row_major).cosize(dynamic), 8589934592LL);
};

TTS_CASE("Shape : the static strides past 2^32 are exact")
{
  constexpr kwk::shape wide {2_c, 65536_c, 65536_c};
  constexpr auto       strides = kwk::to_stride(wide, kwk::order::row_major);
  TTS_CONSTEXPR_EQUAL(get<0>(strides), 4294967296LL);
  TTS_CONSTEXPR_EQUAL(get<1>(strides), 65536LL);
  TTS_CONSTEXPR_EQUAL(strides.cosize(wide), 8589934592LL);
};

TTS_CASE("Shape : a dynamic extent is non-negative and fits the size type")
{
  TTS_NO_THROW((kwk::shape {0, 3}));
  TTS_EQUAL((kwk::shape<kwk::_, kwk::_> {std::true_type {}, 3}).size(), 3);
  TTS_THROW((kwk::shape {-1}), char const*);
  TTS_THROW((kwk::shape {3_c, -2}), char const*);
  TTS_THROW((kwk::shape {
                kwk::shape {2_c, -1},
                 3
  }),
            char const*);
  TTS_THROW((kwk::shape {~std::size_t {0}}), char const*);
  TTS_THROW((kwk::shape<kwk::_, kwk::_> {-4}), char const*);
};

TTS_CASE("kwk::squeeze returns a shape without entries unchanged")
{
  constexpr auto s = kwk::squeeze(kwk::shape {});

  TTS_CONSTEXPR_EQUAL(s.size(), 1);
  TTS_EQUAL(s, kwk::shape {});
};
