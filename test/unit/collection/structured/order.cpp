//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <kumi/tuple.hpp>
#include "../../types.hpp"
#include <vector>

//==================================================================================================
// Column-major (Fortran) storage order on a product kind transposes the [leaf x element] array :
// the leaf axis becomes the fast one, so the fields are interleaved record-by-record (AoS). This
//==================================================================================================
TTS_CASE("Storage order : column-major on a product kind produces an interleaved AoS layout")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<kumi::tuple<float, double>, int>; // leaves : float, double, int

  std::vector<K> aos = {
      kumi::tuple {kumi::tuple {1.f, 10.}, 100},
      kumi::tuple {kumi::tuple {2.f, 20.}, 200},
      kumi::tuple {kumi::tuple {3.f, 30.}, 300}
  };

  // AoS-record source + column-major order => interleaved storage; kind still inferred.
  auto v = kwk::table(kwk::source = aos, kwk::storage_order = kwk::order::column_major);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));
  TTS_EQUAL(v->size(), 3);

  // Every leaf reads back at every index (row-major would give contiguous per-leaf fibers; this
  // proves the field axis flipped to fast and each fiber steps by the record size).
  TTS_EQUAL(kwk::get<0>(v)[ 0 ], 1.f);
  TTS_EQUAL(kwk::get<0>(v)[ 1 ], 2.f);
  TTS_EQUAL(kwk::get<0>(v)[ 2 ], 3.f);
  TTS_EQUAL(kwk::get<1>(v)[ 1 ], 20.);
  TTS_EQUAL(kwk::get<1>(v)[ 2 ], 30.);
  TTS_EQUAL(kwk::get<2>(v)[ 0 ], 100);
  TTS_EQUAL(kwk::get<2>(v)[ 2 ], 300);

  // Proxy write-through lands in the interleaved memory.
  auto p                        = v[ 1 ];
  kumi::get<1>(kumi::get<0>(p)) = 22.;
  kwk::get<2>(v)[ 1 ]           = 999;
  TTS_EQUAL(kwk::get<1>(v)[ 1 ], 22.);
  TTS_EQUAL(kwk::get<2>(v)[ 1 ], 999);
};

TTS_CASE("Storage order : column-major physically interleaves the records")
{
  using P = kumi::tuple<int, long long>; // packed : int@0, long long@8 (aligned), record size R=16

  std::vector<P> pp = {
      kumi::tuple {1, 100LL},
       kumi::tuple {2, 200LL},
       kumi::tuple {3, 300LL}
  };
  auto        w    = kwk::table(kwk::source = pp, kwk::storage_order = kwk::order::column_major);

  auto*       data = w->storage().data();
  auto const* b    = reinterpret_cast<unsigned char const*>(data);
  // Record k : int at byte k*16, long long at byte k*16+8. Assert true interleaving.
  for(unsigned k = 0; k < 3; ++k)
  {
    TTS_EQUAL(*reinterpret_cast<int const*>(b + k * 16), int(1 + k));
    TTS_EQUAL(*reinterpret_cast<long long const*>(b + k * 16 + 8),
              static_cast<long long>(100 + 100 * k));
  }
};

TTS_CASE("kwk::copy : transposes between AoS and SoA product kinds")
{
  using K            = kumi::tuple<kumi::tuple<float, double>, int>;

  std::vector<K> aos = {
      kumi::tuple {kumi::tuple {1.f, 10.}, 100},
      kumi::tuple {kumi::tuple {2.f, 20.}, 200},
      kumi::tuple {kumi::tuple {3.f, 30.}, 300}
  };

  // SoA (default) destination <- interleaved AoS source.
  auto soa = kwk::table(kwk::as<K>(), kwk::shape {3u});
  kwk::copy(soa, kwk::table(kwk::source = aos, kwk::storage_order = kwk::order::column_major));
  TTS_EQUAL(kwk::get<0>(soa)[ 1 ], 2.f);
  TTS_EQUAL(kwk::get<1>(soa)[ 2 ], 30.);
  TTS_EQUAL(kwk::get<2>(soa)[ 0 ], 100);

  // AoS (column-major) destination <- SoA source.
  auto aos_dst = kwk::table(kwk::source = aos, kwk::storage_order = kwk::order::column_major);
  kwk::copy(aos_dst, kwk::table(kwk::source = aos));
  TTS_EQUAL(kwk::get<1>(aos_dst)[ 1 ], 20.);
  TTS_EQUAL(kwk::get<2>(aos_dst)[ 2 ], 300);
};

TTS_CASE_TPL("kwk::copy : works on product kinds for every destination storage order",
             kwk::test::product_orders)
<typename O>(tts::type<O>)
{
  using K            = kumi::tuple<kumi::tuple<float, double>, int>; // leaves : float, double, int

  std::vector<K> src = {
      kumi::tuple {kumi::tuple {1.f, 10.}, 100},
      kumi::tuple {kumi::tuple {2.f, 20.}, 200},
      kumi::tuple {kumi::tuple {3.f, 30.}, 300}
  };

  // The destination takes the TPL order; every source order must fill it coordinate-wise.
  auto check_src = [ & ](auto src_coll)
  {
    auto d = kwk::table(kwk::as<K>(), kwk::shape {3u}, kwk::storage_order = O {});
    kwk::copy(d, src_coll);
    TTS_EQUAL(kwk::get<0>(d)[ 1 ], 2.f, REQUIRED);
    TTS_EQUAL(kwk::get<1>(d)[ 2 ], 30., REQUIRED);
    TTS_EQUAL(kwk::get<2>(d)[ 0 ], 100, REQUIRED);
  };

  check_src(kwk::table(kwk::source = src));
  check_src(kwk::table(kwk::source = src, kwk::storage_order = kwk::order::aos));
  check_src(kwk::table(kwk::source = src, kwk::storage_order = kwk::order::aosoa));
};

TTS_CASE("Product kind : initializer-list source fills interleaved (AoS) memory layout-aware")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, int>; // homogeneous leaves, so the rank-2 IL form applies

  // SoA default : each inner list fills its own contiguous fiber (g0 = 1..4, g1 = 5..8).
  auto soa = kwk::table(
      {
          {1, 2, 3, 4},
          {5, 6, 7, 8}
  },
      kwk::as<K>());
  TTS_EQUAL(kwk::get<0>(soa)[ 2 ], 3);
  TTS_EQUAL(kwk::get<1>(soa)[ 3 ], 8);

  // Column-major (AoS): the same IL must fill each fiber at the interleaved record stride, not the
  // SoA-contiguous stride.
  auto aos = kwk::table(
      {
          {1, 2, 3, 4},
          {5, 6, 7, 8}
  },
      kwk::as<K>(),
      kwk::storage_order = kwk::order::column_major);
  TTS_EQUAL(kwk::get<0>(aos)[ 0 ], 1);
  TTS_EQUAL(kwk::get<0>(aos)[ 2 ], 3);
  TTS_EQUAL(kwk::get<1>(aos)[ 0 ], 5);
  TTS_EQUAL(kwk::get<1>(aos)[ 3 ], 8);

  // The AoS records are physically interleaved : record k holds {g0[k], g1[k]} at k*8..k*8+7.
  auto const* b = reinterpret_cast<unsigned char const*>(aos->storage().data());
  for(unsigned k = 0; k < 4; ++k)
  {
    TTS_EQUAL(*reinterpret_cast<int const*>(b + k * sizeof(K)), int(1 + k));
    TTS_EQUAL(*reinterpret_cast<int const*>(b + k * sizeof(K) + sizeof(int)), int(5 + k));
  }
};
