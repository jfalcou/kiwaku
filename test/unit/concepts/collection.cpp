//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <array>

//==================================================================================================
// indexable_collection vs associative_collection are classified by the collection's *addressing
// resolver*, never by the (generic) addressability expression : a pack with the view geometry
// (position addressing) makes the space indexable, a pack with a finder option makes it
// associative (key addressing). The two are therefore mutually exclusive, and both are full
// collections.
//==================================================================================================
TTS_CASE("concepts : a positional view is indexable_collection, never associative_collection")
{
  using namespace kwk::literals;

  float ref[ 4 ] = {0.f, 1.f, 2.f, 3.f};
  auto  v        = kwk::view(kwk::source = ref, kwk::shape {4_c});

  TTS_EXPECT(kwk::concepts::indexable_collection<decltype(v)>);
  TTS_EXPECT(!kwk::concepts::associative_collection<decltype(v)>);
  TTS_EXPECT(kwk::concepts::collection<decltype(v)>);
  TTS_EXPECT(kwk::concepts::relational_collection<decltype(v)>);
};

//==================================================================================================
// A finder-backed table addresses by key : its pack carries the finder option (no view geometry),
// so it is the associative side of the split and never indexable.
//==================================================================================================
TTS_CASE("concepts : a finder-backed table is associative_collection, never indexable_collection")
{
  using namespace kwk::literals;

  std::array<float, 4> ref  = {0.f, 1.f, 2.f, 3.f};
  std::array<int, 4>   keys = {10, 20, 30, 40};

  auto                 a    = kwk::table(
      kwk::source = ref, kwk::of_shape = kwk::shape {4_c}, kwk::finder = kwk::associative(keys, 0));

  TTS_EXPECT(kwk::concepts::associative_collection<decltype(a)>);
  TTS_EXPECT(!kwk::concepts::indexable_collection<decltype(a)>);
  TTS_EXPECT(kwk::concepts::collection<decltype(a)>);
  TTS_EXPECT(kwk::concepts::relational_collection<decltype(a)>);
};

//==================================================================================================
// Exclusivity : no concrete collection satisfies both sides at once — a space is addressed either
// by position or by key, exactly one.
//==================================================================================================
TTS_CASE("concepts : indexable and associative collections are mutually exclusive")
{
  using namespace kwk::literals;

  float                ref[ 2 ] = {1.f, 2.f};
  std::array<float, 2> abuf     = {1.f, 2.f};
  std::array<char, 2>  keys     = {'x', 'y'};

  auto                 v        = kwk::view(kwk::source = ref, kwk::shape {2_c});
  auto                 a        = kwk::table(kwk::source   = abuf,
                                             kwk::of_shape = kwk::shape {2_c},
                                             kwk::finder   = kwk::associative(keys, 0));

  TTS_EXPECT(kwk::concepts::indexable_collection<decltype(v)>);
  TTS_EXPECT(!kwk::concepts::associative_collection<decltype(v)>);
  TTS_EXPECT(kwk::concepts::associative_collection<decltype(a)>);
  TTS_EXPECT(!kwk::concepts::indexable_collection<decltype(a)>);

  // The exclusivity is by required interface (the addressing stage), not by absence : both are
  // full collections, and no object is both at once.
  TTS_EXPECT(kwk::concepts::collection<decltype(v)> && kwk::concepts::collection<decltype(a)>);
};
