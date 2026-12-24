//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <array>

using namespace kwk::literals;

TTS_CASE("Merge : a right merge carries every setting of both bags on disjoint identifiers")
{
  std::array<int, 10> a {};

  auto                left   = kwk::options(kwk::source = a, kwk::kind = kwk::as<int>());
  auto                right  = kwk::options(kwk::of_shape      = kwk::shape {5_c, 2_c},
                                            kwk::storage_order = kwk::order::row_major);

  auto                merged = kwk::right_merge(left, right);

  // All four settings are present, each with its own bag's value.
  TTS_EXPECT_COMPILES(merged, { merged[ kwk::source ]; });
  TTS_EXPECT_COMPILES(merged, { merged[ kwk::kind ]; });
  TTS_EXPECT_COMPILES(merged, { merged[ kwk::of_shape ]; });
  TTS_EXPECT_COMPILES(merged, { merged[ kwk::storage_order ]; });
  TTS_EQUAL(kwk::get<kwk::of_shape>(merged[ kwk::source ].value).value, kwk::shape {10_c});
  auto const shp = kwk::shape {5_c, 2_c};
  TTS_EQUAL(merged[ kwk::of_shape ].value, shp);
  TTS_EQUAL(merged[ kwk::storage_order ].value, kwk::order::row_major);

  // Field order : the left bag's fields in their order, then the right bag's.
  auto expected = kwk::options(kwk::source        = a,
                               kwk::kind          = kwk::as<int>(),
                               kwk::of_shape      = kwk::shape {5_c, 2_c},
                               kwk::storage_order = kwk::order::row_major);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(merged)>, std::remove_cvref_t<decltype(expected)>);
};

TTS_CASE("Merge : a right merge keeps the right bag's value on a conflict")
{
  auto       left   = kwk::options(kwk::of_shape      = kwk::shape {2_c, 3_c},
                                   kwk::storage_order = kwk::order::column_major,
                                   kwk::kind          = kwk::as<int>());
  auto       right  = kwk::options(kwk::of_shape      = kwk::shape {4_c, 5_c},
                                   kwk::storage_order = kwk::order::row_major);

  auto       merged = kwk::right_merge(left, right);

  // The conflicting settings take the right values; the non-conflicting one survives.
  auto const shp    = kwk::shape {4_c, 5_c};
  TTS_EQUAL(merged[ kwk::of_shape ].value, shp);
  TTS_EQUAL(merged[ kwk::storage_order ].value, kwk::order::row_major);
  TTS_EXPECT_COMPILES(merged, { merged[ kwk::kind ]; });

  // The conflict leaves one field per identifier : the winner's, in the winner's position.
  auto expected = kwk::options(kwk::kind          = kwk::as<int>(),
                               kwk::of_shape      = kwk::shape {4_c, 5_c},
                               kwk::storage_order = kwk::order::row_major);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(merged)>, std::remove_cvref_t<decltype(expected)>);
};

TTS_CASE("Merge : a left merge keeps the left bag's value on a conflict")
{
  auto       left   = kwk::options(kwk::of_shape      = kwk::shape {2_c, 3_c},
                                   kwk::storage_order = kwk::order::column_major,
                                   kwk::kind          = kwk::as<int>());
  auto       right  = kwk::options(kwk::of_shape      = kwk::shape {4_c, 5_c},
                                   kwk::storage_order = kwk::order::row_major);

  auto       merged = kwk::left_merge(left, right);

  auto const shp    = kwk::shape {2_c, 3_c};
  TTS_EQUAL(merged[ kwk::of_shape ].value, shp);
  TTS_EQUAL(merged[ kwk::storage_order ].value, kwk::order::column_major);
  TTS_EXPECT_COMPILES(merged, { merged[ kwk::kind ]; });

  // The loser's copies of the conflicting identifiers are dropped entirely.
  auto expected = kwk::options(kwk::of_shape      = kwk::shape {2_c, 3_c},
                               kwk::storage_order = kwk::order::column_major,
                               kwk::kind          = kwk::as<int>());
  TTS_TYPE_IS(std::remove_cvref_t<decltype(merged)>, std::remove_cvref_t<decltype(expected)>);
};

TTS_CASE("Merge : merging with an empty bag leaves the other bag intact")
{
  std::array<int, 10> a {};

  auto                base     = kwk::options(kwk::source = a, kwk::kind = kwk::as<int>());

  auto                merged_l = kwk::right_merge(kwk::options(), base);
  auto                merged_r = kwk::right_merge(base, kwk::options());

  TTS_TYPE_IS(std::remove_cvref_t<decltype(merged_l)>, std::remove_cvref_t<decltype(base)>);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(merged_r)>, std::remove_cvref_t<decltype(base)>);
  TTS_EQUAL(kwk::get<kwk::of_shape>(merged_l[ kwk::source ].value).value, kwk::shape {10_c});
  TTS_EQUAL(kwk::get<kwk::of_shape>(merged_r[ kwk::source ].value).value, kwk::shape {10_c});
};

TTS_CASE("Merge : a base_index conflict resolves on the winner's value")
{
  auto left   = kwk::options(kwk::base_index = 1_c);
  auto right  = kwk::options(kwk::base_index = 0_c);

  auto merged = kwk::right_merge(left, right);
  TTS_EQUAL(merged[ kwk::base_index ].value.origins<1>(),
            kumi::tuple {kwk::config::index_type {0}});

  auto kept = kwk::left_merge(left, right);
  TTS_EQUAL(kept[ kwk::base_index ].value.origins<1>(), kumi::tuple {kwk::config::index_type {1}});
};
