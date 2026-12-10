//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <kumi/tuple.hpp>
#include <vector>

//==================================================================================================
// Presets are storage_order_option values : a dimension descriptor + an interleaving.
//==================================================================================================

TTS_CASE("Storage-order presets : the option values and their descriptors")
{
  using namespace kwk;

  TTS_EQUAL(order::row_major, order::soa);
  TTS_EQUAL(order::row_major.desc, order::soa.desc);
  TTS_TYPE_IS((std::remove_cv_t<decltype(order::soa)>), (__::soa_order_t));

  TTS_EQUAL(order::column_major, order::aos);
  TTS_EQUAL(order::column_major.desc, order::aos.desc);
  TTS_TYPE_IS((std::remove_cv_t<decltype(order::aos)>), (__::aos_order_t));

  TTS_EQUAL(order::aosoa.desc, order::soa.desc);
  TTS_TYPE_IS((std::remove_cv_t<decltype(order::aosoa)>), (__::aosoa_order_t));
  TTS_CONSTEXPR_EQUAL((std::is_same_v<std::remove_cv_t<decltype(order::aosoa)>,
                                      std::remove_cv_t<decltype(order::soa)>>),
                      false);
  TTS_TYPE_IS((__::soa_order_t), (storage_order_option<__::row_major_mapping, soa>));
  TTS_TYPE_IS((__::aos_order_t), (storage_order_option<__::column_major_mapping, aos>));
  TTS_TYPE_IS((__::aosoa_order_t), (storage_order_option<__::row_major_mapping, aosoa>));

  TTS_EQUAL(order::row_major.desc(2, 3), 2);
  TTS_EQUAL(order::column_major.desc(0, 3), 2);
  TTS_EQUAL(order::column_major.desc(2, 3), 0);
  TTS_EQUAL(order::aosoa.desc(1, 4), 1); // the identity spatial permutation
};

TTS_CASE("Storage-order presets on a structure : each preset fixes the interleaving the bundle "
         "paces under")
{
  using namespace kwk::literals;
  using K = kumi::tuple<int, long long>; // leaves 4 + 8 bytes, record size R = 16

  std::vector<K> src;
  for(int i = 0; i < 6; ++i) src.push_back(kumi::tuple {i, i * 1000LL});

  auto shp = kwk::shape {2_c, 3_c};

  {
    auto v =
        kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::order::soa);
    TTS_TYPE_IS((std::remove_cvref_t<decltype(v->axes())>),
                (kwk::__::axes_t<kwk::__::axis_<0>, kwk::__::axis_<1>>));
    TTS_EQUAL((kwk::get<0>(v)[ 0, 0 ]), (0));
    TTS_EQUAL((kwk::get<1>(v)[ 1, 2 ]), (5000LL)); // flat index 1 * 3 + 2 = 5
  }
  {
    auto v = kwk::table(
        kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::order::row_major);
    TTS_TYPE_IS((std::remove_cvref_t<decltype(v->axes())>),
                (std::remove_cvref_t<decltype(kwk::table(kwk::source        = src,
                                                         kwk::of_shape      = shp,
                                                         kwk::storage_order = kwk::order::soa)
                                                  ->axes())>));
  }

  {
    auto v =
        kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::order::aos);
    TTS_TYPE_IS((std::remove_cvref_t<decltype(v->axes())>),
                (kwk::__::axes_t<kwk::__::axis_<0>, kwk::__::axis_<1>>));
    TTS_EQUAL((kwk::get<0>(v)[ 1, 1 ]), (3));      // AoS strides {1, 2} : flat 1 + 2 * 1 = 3
    TTS_EQUAL((kwk::get<1>(v)[ 0, 2 ]), (4000LL)); // flat 0 + 2 * 2 = 4
  }
  {
    auto v = kwk::table(
        kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::order::column_major);
    TTS_TYPE_IS((std::remove_cvref_t<decltype(v->axes())>),
                (std::remove_cvref_t<decltype(kwk::table(kwk::source        = src,
                                                         kwk::of_shape      = shp,
                                                         kwk::storage_order = kwk::order::aos)
                                                  ->axes())>));
  }

  {
    auto v =
        kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::order::aosoa);
    TTS_TYPE_IS((std::remove_cvref_t<decltype(v->axes())>),
                (kwk::__::axes_t<kwk::__::axis_<0>, kwk::__::axis_<1>>));
    TTS_EQUAL((kwk::get<0>(v)[ 0, 1 ]), (1));
    TTS_EQUAL((kwk::get<1>(v)[ 0, 2 ]), (2000LL));
  }
};

TTS_CASE("Storage-order presets on a structure : the physical byte layout of each")
{
  using namespace kwk::literals;
  using K = kumi::tuple<int, long long>; // record size R = 16, in-record prefixes 0 / 8

  std::vector<K> src;
  for(int i = 0; i < 8; ++i) src.push_back(kumi::tuple {i, i * 1000LL});

  {
    auto        v = kwk::table(kwk::source = src, kwk::storage_order = kwk::order::soa);
    auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
    for(unsigned k = 0; k < 8; ++k)
    {
      TTS_EQUAL(*reinterpret_cast<int const*>(b + k * 4), int(k));
      TTS_EQUAL(*reinterpret_cast<long long const*>(b + 8 * 4 + k * 8),
                static_cast<long long>(k * 1000LL));
    }
  }

  // AoS / fortran-order : record k at byte k * 16 (8 * 16 = 128).
  {
    auto        v = kwk::table(kwk::source = src, kwk::storage_order = kwk::order::aos);
    auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
    for(unsigned k = 0; k < 8; ++k)
    {
      TTS_EQUAL(*reinterpret_cast<int const*>(b + k * 16), int(k));
      TTS_EQUAL(*reinterpret_cast<long long const*>(b + k * 16 + 8),
                static_cast<long long>(k * 1000LL));
    }
  }

  auto shp = kwk::shape {2_c, 4_c};
  {
    auto v =
        kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::order::aosoa);
    auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
    for(unsigned k = 0; k < 8; ++k)
    {
      unsigned const ib = (k / 4) * 48 + (k % 4) * 4;
      unsigned const lb = (k / 4) * 48 + 16 + (k % 4) * 8;
      TTS_EQUAL(*reinterpret_cast<int const*>(b + ib), int(k));
      TTS_EQUAL(*reinterpret_cast<long long const*>(b + lb), static_cast<long long>(k * 1000LL));
    }
  }
};

TTS_CASE("Storage-order preset : order::aosoa from an initializer-list source, with field views")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, int>;
  auto shp = kwk::shape {2_c, 4_c}; // flat index k = i0 * 4 + i1, innermost extent 4

  auto v   = kwk::table(
      {
          { 0,  1,  2,  3,  4,  5,  6,  7},
          {10, 11, 12, 13, 14, 15, 16, 17}
  },
      kwk::as<K>(),
      kwk::of_shape      = shp,
      kwk::storage_order = kwk::order::aosoa);

  TTS_EQUAL((kwk::get<0>(v)[ 1, 2 ]), (6));  // flat 1 * 4 + 2 = 6
  TTS_EQUAL((kwk::get<1>(v)[ 1, 2 ]), (16)); // flat 6 -> 10 + 6
  auto r = v[ 0, 3 ];
  TTS_EQUAL(kumi::get<0>(r), 3);
  TTS_EQUAL(kumi::get<1>(r), 13);

  auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
  for(unsigned k = 0; k < 8; ++k)
  {
    unsigned const off = (k / 4) * 32 + (k % 4) * 4;
    TTS_EQUAL(*reinterpret_cast<int const*>(b + off), int(k));
    TTS_EQUAL(*reinterpret_cast<int const*>(b + off + 16), int(10 + k));
  }

  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  TTS_TYPE_IS((std::remove_cvref_t<decltype(f0->axes())>),
              (std::remove_cvref_t<decltype(v->axes())>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(f0->topology())>), (kwk::__::fiber_t<int, 0>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(f1->topology())>), (kwk::__::fiber_t<int, 0>));
  using f0sht = std::remove_cvref_t<decltype(f0->shape())>;
  TTS_CONSTEXPR_EQUAL((kwk::__::blocked_v<kwk::aosoa, f0sht>), true);
  TTS_EQUAL((kwk::aosoa {}(f0sht {})), std::size_t {4});
  TTS_EQUAL((kwk::__::aligned_prefix<K, kwk::__::leaf_count_v<K>>(std::size_t {4})),
            std::size_t {32});
  TTS_EQUAL((f0[ 0, 1 ]), (1));
  TTS_EQUAL((f1[ 1, 2 ]), (16));
};

TTS_CASE("Storage-order preset : order::aosoa over a balanced nested kind (the interleaving "
         "selects the 2-element tile)")
{
  using namespace kwk::literals;
  using K = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
  using S = kwk::shape<kwk::shape(2_c, kwk::shape(2_c))>; // the only extent is the group {2, {2}}
  auto           shp = S {};

  std::vector<K> src;
  for(int i = 0; i < 4; ++i)
    src.push_back(kumi::tuple {
        kumi::tuple {100 + i, 200 + i},
         kumi::tuple {300 + i, 400 + i}
    });
  auto v =
      kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::order::aosoa);
  TTS_EQUAL(v->size(), kwk::config::size_type {4});
  TTS_EQUAL(v->kind(), (kwk::as<K>()));
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 8u);
  TTS_EQUAL(v->topology().offset<2>(), 16u);
  TTS_EQUAL(v->topology().offset<3>(), 24u);

  auto const*       b           = reinterpret_cast<unsigned char const*>(v->storage().data());
  std::size_t const origin[ 4 ] = {0, 8, 16, 24};
  for(int e = 0; e < 4; ++e)
    for(int j = 0; j < 4; ++j)
    {
      std::size_t const off = origin[ j ] + (std::size_t(e) / 2) * 32 + (std::size_t(e) % 2) * 4;
      TTS_EQUAL(*reinterpret_cast<int const*>(b + off), 100 * (j + 1) + e);
    }

  auto field_view_J = [ & ]<std::size_t J>()
  {
    auto fv = kwk::get<J>(v);
    TTS_EQUAL(fv->kind(), (kwk::as<int>()));
    TTS_TYPE_IS((std::remove_cvref_t<decltype(fv->topology())>), (kwk::__::fiber_t<int, 0>));
    TTS_TYPE_IS((std::remove_cvref_t<decltype(fv->axes())>),
                (std::remove_cvref_t<decltype(v->axes())>));
    for(int i0 = 0; i0 < 2; ++i0)
      for(int i1 = 0; i1 < 2; ++i1)
      {
        int const e = i0 * 2 + i1;
        TTS_EQUAL((fv[ i0, i1 ]), 100 * int(J + 1) + e);
      }
    auto ft = fv[ 1 ];
    TTS_EQUAL(ft->size(), kwk::config::size_type {2});
    TTS_EQUAL((ft[ 1 ]), 100 * int(J + 1) + 3);
    TTS_EQUAL(reinterpret_cast<std::uintptr_t>(&ft[ 1 ]) - reinterpret_cast<std::uintptr_t>(b),
              origin[ J ] + 36);
  };
  field_view_J.template operator()<0>();
  field_view_J.template operator()<3>();
};

TTS_CASE("Storage-order presets : to_stride over a 0-D shape yields the empty stride (both orders)")
{
  auto shp  = kwk::shape {};
  auto strd = kwk::to_stride(shp, kwk::order::row_major);
  TTS_TYPE_IS((std::remove_cvref_t<decltype(strd)>), (decltype(kwk::stride {})));
  TTS_EQUAL(strd, (kwk::stride {}));

  auto cstrd = kwk::to_stride(shp, kwk::order::column_major);
  TTS_TYPE_IS((std::remove_cvref_t<decltype(cstrd)>), (decltype(kwk::stride {})));
  TTS_EQUAL(cstrd, (kwk::stride {}));
};

TTS_CASE("Storage-order mapping : a non-self-inverse (3-cycle) permutation of the flat axes")
{
  using namespace kwk::literals;
  auto cyc  = [](int i, int n) { return (i + 1) % n; };

  auto shp  = kwk::shape {2_c, 3_c, 5_c};
  auto strd = kwk::to_stride(shp, kwk::storage_order_option<decltype(cyc)> {});
  TTS_TYPE_IS((std::remove_cvref_t<decltype(strd)>), (decltype(kwk::stride {1_c, 10_c, 2_c})));
  TTS_EQUAL(strd, (kwk::stride {1_c, 10_c, 2_c}));

  auto nshp = kwk::shape {
      2_c, kwk::shape {3_c, 5_c}
  };
  auto nstrd = kwk::to_stride(nshp, kwk::storage_order_option<decltype(cyc)> {});
  TTS_TYPE_IS((std::remove_cvref_t<decltype(nstrd)>),
              (decltype(kwk::stride {
                  1_c, kwk::stride {10_c, 2_c}
  })));
  TTS_EQUAL(nstrd,
            (kwk::stride {
                1_c, kwk::stride {10_c, 2_c}
  }));
};
