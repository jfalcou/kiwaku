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
#include <array>
#include <cstddef>
#include <set>
#include <vector>

//==================================================================================================
// Reads of blocked and paced product collections : the byte address of an element comes from its
// position on each axis, through the block levels of the region.
//==================================================================================================
namespace
{
  using namespace kwk::literals;

  using pair_t   = kumi::tuple<int, long long>;
  using nested_t = kumi::tuple<kumi::tuple<char, int>, int>;

  template<typename K> std::vector<K> records(int n)
  {
    std::vector<K> src;
    for(int i = 0; i < n; ++i)
      if constexpr(std::same_as<K, pair_t>) src.push_back(pair_t {i, 1000LL * i});
      else
        src.push_back(nested_t {
            kumi::tuple {static_cast<char>(i), 100 * i},
             10000 * i
        });
    return src;
  }

  template<typename R, typename K> bool same(R const& r, K const& k)
  {
    if constexpr(std::same_as<K, pair_t>)
      return kumi::get<0>(r) == kumi::get<0>(k) && kumi::get<1>(r) == kumi::get<1>(k);
    else
      return kumi::get<0>(kumi::get<0>(r)) == kumi::get<0>(kumi::get<0>(k)) &&
             kumi::get<1>(kumi::get<0>(r)) == kumi::get<1>(kumi::get<0>(k)) &&
             kumi::get<1>(r) == kumi::get<1>(k);
  }

  // Number of elements of `t` that differ from the records, taken in row-major order.
  template<typename T, typename K> std::size_t misreads(T& t, std::vector<K> const& src)
  {
    std::size_t bad = 0, k = 0;
    kwk::__::for_each([ & ](auto... i) { bad += !same(t[ i... ], src[ k++ ]); }, t->shape());
    return bad;
  }

  // Number of distinct addresses of the records inside the region of `bytes` bytes.
  template<typename T> std::size_t addresses(T& t, std::size_t bytes)
  {
    std::set<std::byte const*> seen;
    auto const*                base = t->storage().data();
    kwk::__::for_each(
        [ & ](auto... i)
        {
          auto const  r = t[ i... ];
          auto const* p = reinterpret_cast<std::byte const*>(&kumi::get<0>(r));
          auto const* q = reinterpret_cast<std::byte const*>(&kumi::get<1>(r));
          if(p >= base && q + sizeof(long long) <= base + bytes) seen.insert(p);
        },
        t->shape());
    return seen.size();
  }

  constexpr auto blocked = kwk::storage_order = kwk::order::aosoa;
}

TTS_CASE("Blocks : a padded stride gives a block of its own length")
{
  auto const src   = records<pair_t>(8);
  auto const check = [ & ](auto shp, auto strd)
  {
    auto t = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::of_stride = strd, blocked);
    TTS_EQUAL(static_cast<std::size_t>(get<0>(t->topology().levels())), std::size_t {5});
    TTS_EQUAL(misreads(t, src), std::size_t {0});

    // Two blocks of 5 int and 5 long long.
    auto const bytes = kwk::region_bytes<pair_t, kwk::__::aosoa_order_t>(shp, strd);
    TTS_EQUAL(bytes, std::size_t {128});
    TTS_EQUAL(addresses(t, bytes), std::size_t {8});
  };
  check(kwk::shape {2_c, 4_c}, kwk::stride {5_c, 1_c});
  check(kwk::shape {2, 4}, kwk::stride {5, 1});
  check(kwk::shape {2, 4_c}, kwk::stride {5_c, 1_c});
};

TTS_CASE("Blocks : a stride without a whole block of the last axis takes the next one")
{
  auto const src = records<pair_t>(24);
  auto const shp = kwk::shape {2_c, 3_c, 4_c};

  // 6 does not divide 20 : the block contains the two last axes.
  auto       t   = kwk::table(kwk::source    = src,
                              kwk::of_shape  = shp,
                              kwk::of_stride = kwk::stride {20_c, 6_c, 1_c},
                              blocked);
  TTS_CONSTEXPR_EQUAL((get<0>(t->topology().levels())), 20);
  TTS_EQUAL(misreads(t, src), std::size_t {0});

  // The last axis runs across the rows : one block for the whole region.
  auto       p    = kwk::table(kwk::source    = records<pair_t>(8),
                               kwk::of_shape  = kwk::shape {2_c, 4_c},
                               kwk::of_stride = kwk::stride {1_c, 2_c},
                               blocked);
  auto const half = records<pair_t>(8);
  TTS_CONSTEXPR_EQUAL((get<0>(p->topology().levels())), 8);
  TTS_EQUAL(misreads(p, half), std::size_t {0});
};

TTS_CASE("Blocks : the block of a dynamic shape is static when its last axis is")
{
  auto const src = records<pair_t>(8);
  auto       t   = kwk::table(kwk::source = src, kwk::of_shape = kwk::shape {2, 4_c}, blocked);
  TTS_TYPE_IS((typename std::remove_cvref_t<decltype(t->topology())>::levels_type),
              (kwk::__::compressed_tuple<kwk::constant<std::size_t {4}>>));
  TTS_EQUAL(misreads(t, src), std::size_t {0});

  auto d = kwk::table(kwk::source = src, kwk::of_shape = kwk::shape {2, 4}, blocked);
  TTS_TYPE_IS((typename std::remove_cvref_t<decltype(d->topology())>::levels_type),
              (kwk::__::compressed_tuple<kwk::config::size_type>));
  TTS_EQUAL(misreads(d, src), std::size_t {0});
};

TTS_CASE("Blocks : a slice keeps the blocks of its source")
{
  auto const src   = records<pair_t>(24);
  auto const check = [ & ](auto shp)
  {
    auto t = kwk::table(kwk::source = src, kwk::of_shape = shp, blocked);

    // Rows 1 and 3, from the middle of each block.
    auto s = t[ kwk::slicer {1, 4, 2}, kwk::slicer {1, 6, 2} ];
    for(int i = 0; i < 2; ++i)
      for(int j = 0; j < 3; ++j)
        TTS_EXPECT(same(s[ i, j ], src[ static_cast<std::size_t>((1 + 2 * i) * 6 + 1 + 2 * j) ]));

    // A slice of the slice.
    auto ss = s[ kwk::slicer {1, 2, 1}, kwk::slicer {1, 3, 1} ];
    for(int j = 0; j < 2; ++j)
      TTS_EXPECT(same(ss[ 0, j ], src[ static_cast<std::size_t>(3 * 6 + 3 + 2 * j) ]));

    // One column, then one row.
    auto c = t[ kwk::slicer {0, 4, 1}, kwk::slicer {4, 5, 1} ];
    for(int i = 0; i < 4; ++i)
      TTS_EXPECT(same(c[ i, 0 ], src[ static_cast<std::size_t>(i * 6 + 4) ]));
    auto r = t[ 2 ];
    for(int j = 0; j < 6; ++j) TTS_EXPECT(same(r[ j ], src[ static_cast<std::size_t>(12 + j) ]));

    // The field views of the slice.
    auto f0 = kwk::get<0>(s);
    auto f1 = kwk::get<1>(s);
    for(int i = 0; i < 2; ++i)
      for(int j = 0; j < 3; ++j)
      {
        auto const k = (1 + 2 * i) * 6 + 1 + 2 * j;
        TTS_EQUAL((f0[ i, j ]), k);
        TTS_EQUAL((f1[ i, j ]), 1000LL * k);
      }

    // A write through the slice reaches the source.
    kumi::get<1>(s[ 1, 2 ]) = -1;
    TTS_EQUAL((kumi::get<1>(t[ 3, 5 ])), -1);
  };
  check(kwk::shape {4_c, 6_c});
  check(kwk::shape {4, 6_c});
  check(kwk::shape {4, 6});
};

TTS_CASE("Blocks : a slice of a padded product collection fits its region")
{
  auto const src = records<pair_t>(8);
  auto const at  = [ & ](auto order)
  {
    auto t = kwk::table(kwk::source        = src,
                        kwk::of_shape      = kwk::shape {2_c, 4_c},
                        kwk::of_stride     = kwk::stride {7_c, 1_c},
                        kwk::storage_order = order);
    auto r = t[ 1 ];
    for(int j = 0; j < 4; ++j) TTS_EXPECT(same(r[ j ], src[ static_cast<std::size_t>(4 + j) ]));
  };
  at(kwk::order::aosoa);
  at(kwk::order::soa);
};

TTS_CASE("Blocks : a view with another shape keeps the region of its source")
{
  auto const src = records<pair_t>(8);

  auto       t   = kwk::table(kwk::source = src, kwk::of_shape = kwk::shape {2_c, 4_c}, blocked);
  auto       v   = kwk::view(kwk::source = t, kwk::of_shape = kwk::shape {2_c, 2_c, 2_c});
  TTS_EQUAL(misreads(v, src), std::size_t {0});

  // The axes of these windows run from one block to the next.
  TTS_THROW((kwk::view(kwk::source = t, kwk::of_shape = kwk::shape {8_c})), char const*);
  TTS_THROW((kwk::view(kwk::source = t, kwk::of_shape = kwk::shape {4_c, 2_c})), char const*);
  TTS_THROW((kwk::view(kwk::source = t, kwk::of_shape = kwk::shape {1_c, 4_c}, kwk::offset = 1)),
            char const*);

  auto d = kwk::table(kwk::source = src, kwk::of_shape = kwk::shape {2, 4}, blocked);
  TTS_THROW((kwk::view(kwk::source = d, kwk::of_shape = kwk::shape {4_c, 2_c})), char const*);
};

TTS_CASE("Blocks : a window of a window starts at its slot of the region")
{
  auto const src   = records<pair_t>(16);
  auto const check = [ & ](auto shp)
  {
    // The right half of two blocks of 8.
    auto t = kwk::table(kwk::source = src, kwk::of_shape = shp, blocked);
    auto a = t[ kwk::slicer {0, 2, 1}, kwk::slicer {4, 8, 1} ];

    // Its slot 4 is the first one of the second block.
    auto w = kwk::view(kwk::source    = a,
                       kwk::of_shape  = kwk::shape {4_c},
                       kwk::of_stride = kwk::stride {1_c},
                       kwk::offset    = 4);
    for(std::size_t i = 0; i < 4; ++i) TTS_EXPECT(same(w[ i ], src[ 8 + i ]));

    auto c = kwk::table(kwk::source = w);
    for(std::size_t i = 0; i < 4; ++i) TTS_EXPECT(same(c[ i ], src[ 8 + i ]));

    // These axes start in the middle of a block and end in the next one.
    TTS_THROW((kwk::view(kwk::source    = a,
                         kwk::of_shape  = kwk::shape {8_c},
                         kwk::of_stride = kwk::stride {1_c})),
              char const*);
    TTS_THROW((kwk::view(kwk::source    = a,
                         kwk::of_shape  = kwk::shape {2_c, 2_c},
                         kwk::of_stride = kwk::stride {6_c, 1_c},
                         kwk::offset    = 0)),
              char const*);
  };
  check(kwk::shape {2_c, 8_c});
  check(kwk::shape {2, 8});
};

TTS_CASE("Blocks : the whole blocks of a borrowed view fit its source")
{
  using wide_t     = kumi::tuple<long long, long long>;
  auto const shp   = kwk::shape {2, 2};
  auto const pad   = kwk::stride {8, 1};

  // The cosize is 10, and the two blocks of 8 records take 256 bytes.
  auto       ten   = std::vector<wide_t>(10);
  auto       whole = std::vector<wide_t>(16);
  TTS_THROW((kwk::view(kwk::source = ten, kwk::of_shape = shp, kwk::of_stride = pad, blocked)),
            char const*);

  auto v = kwk::view(kwk::source = whole, kwk::of_shape = shp, kwk::of_stride = pad, blocked);
  kumi::get<1>(v[ 1, 1 ]) = 7;
  TTS_EQUAL(kumi::get<1>(whole[ 12 ]), 7);
};

TTS_CASE("Blocks : a field view along an axis of extent 1")
{
  struct point
  {
    float x, y, z;
  };

  // A block of 8 takes 104 bytes, which 12 does not divide.
  using kind_t     = kumi::tuple<point, char>;
  auto const check = [](auto t)
  {
    kumi::get<0>(t[ 0, 7 ]).z = 3.f;
    auto f                    = kwk::get<0>(t);
    TTS_EQUAL((f[ 0, 7 ].z), 3.f);
  };
  check(kwk::table(kwk::of_shape = kwk::shape {1_c, 8_c}, kwk::as<kind_t>(), blocked));
  check(kwk::table(kwk::of_shape = kwk::shape {1, 8}, kwk::as<kind_t>(), blocked));

  auto t = kwk::table(kwk::of_shape = kwk::shape {4, 8}, kwk::as<kind_t>(), blocked);
  TTS_THROW((static_cast<void>(kwk::get<0>(t))), char const*);
  kumi::get<0>(t[ 1, 7 ]).z = 5.f;
  auto f                    = kwk::get<0>(t[ kwk::slicer {1, 2, 1}, kwk::slicer {0, 8, 1} ]);
  TTS_EQUAL((f[ 0, 7 ].z), 5.f);
};

TTS_CASE("Blocks : a full index of a static paced record does not throw")
{
  auto const tiles = kwk::shape {
      2_c, kwk::shape {2_c, kwk::shape {4_c}}
  };
  auto t = kwk::table(kwk::of_shape = tiles, kwk::as<nested_t>());
  TTS_EXPECT(noexcept(t[ 0, 0, 0 ]));
  TTS_EXPECT_NOT(noexcept(t[ 0 ]));
};

TTS_CASE("Blocks : the region of a padded paced record contains every element")
{
  // A tile of 2 takes 12 bytes of (char, int), and a block of 4 takes 24 bytes of them and 16 of
  // the outer int.
  auto const src = records<nested_t>(12);
  auto const shp = kwk::shape {
      3_c, kwk::shape {2_c, kwk::shape {2_c}}
  };
  auto t =
      kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::allocator = kwk::heap_allocator {});
  TTS_EQUAL(misreads(t, src), std::size_t {0});
  TTS_EQUAL((kwk::region_bytes<nested_t, kwk::__::soa_order_t>(t->shape(), t->stride())),
            std::size_t {120});
};

TTS_CASE("Blocks : tiles whose groups are not the last axes of their mode")
{
  auto const src   = records<pair_t>(32);
  auto const inner = kwk::shape {
      2_c, kwk::shape {kwk::shape {2_c, 2_c}, 4_c}
  };
  auto t = kwk::table(kwk::source = src, kwk::of_shape = inner, blocked);
  TTS_EQUAL(misreads(t, src), std::size_t {0});

  // The second group is smaller than the first : the levels stay in increasing order.
  auto const nested = records<nested_t>(32);
  auto const groups = kwk::shape {
      2_c, kwk::shape {kwk::shape {2_c, 4_c}, kwk::shape {2_c}}
  };
  auto g = kwk::table(
      kwk::source = nested, kwk::of_shape = groups, kwk::allocator = kwk::heap_allocator {});
  TTS_EQUAL(misreads(g, nested), std::size_t {0});
};

TTS_CASE("Blocks : the stages before the sink apply to each axis")
{
  auto const src = records<pair_t>(8);
  auto const shp = kwk::shape {2_c, 4_c};
  auto const pad = kwk::stride {5_c, 1_c};

  auto       b   = kwk::table(kwk::source     = src,
                              kwk::of_shape   = shp,
                              kwk::of_stride  = pad,
                              kwk::base_index = kumi::index<1>,
                              blocked);
  for(int i = 0; i < 2; ++i)
    for(int j = 0; j < 4; ++j)
      TTS_EXPECT(same(b[ i + 1, j + 1 ], src[ static_cast<std::size_t>(4 * i + j) ]));

  auto c =
      kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::of_stride = pad, kwk::clamp, blocked);
  TTS_EXPECT(same(c[ -3, 9 ], src[ 3 ]));
  TTS_EXPECT(same(c[ 7, -1 ], src[ 4 ]));

  auto f = kwk::table(kwk::source     = src,
                      kwk::of_shape   = shp,
                      kwk::of_stride  = pad,
                      kwk::continuous = kwk::floor,
                      blocked);
  TTS_EXPECT(same(f[ 1.75, 2.5 ], src[ 6 ]));
};

TTS_CASE("Blocks : a finder reads the flat slot of a key through the blocks")
{
  auto const         src  = records<pair_t>(8);
  std::array<int, 8> keys = {10, 11, 12, 13, 14, 15, 16, 17};
  auto               t    = kwk::table(kwk::source    = src,
                                       kwk::of_shape  = kwk::shape {2_c, 4_c},
                                       kwk::of_stride = kwk::stride {5_c, 1_c},
                                       kwk::finder    = kwk::associative(keys, 0),
                                       blocked);
  for(std::size_t k = 0; k < 8; ++k) TTS_EXPECT(same(t[ keys[ k ], 0 ], src[ k ]));
};

TTS_CASE("Blocks : every leaf of a paced record is aligned")
{
  using kind_t     = kumi::tuple<kumi::tuple<char, short>, double>;
  auto const tiles = kwk::shape {
      2, kwk::shape {3, kwk::shape {1}}
  };
  auto        t    = kwk::table(kwk::of_shape = tiles, kwk::as<kind_t>());

  // The three pairs of a tile take 12 bytes, and the doubles start at the next multiple of 8.
  auto const& topo = t->topology();
  std::size_t tail = 0;
  kwk::__::for_each(
      [ & ](auto... i)
      {
        auto const at = topo.template offset<2>() +
                        kwk::__::step<kind_t, 2>(topo.levels(), kumi::tuple {i...}, t->stride());
        TTS_EQUAL(at % alignof(double), std::size_t {0});
        tail = at;
      },
      t->shape());
  TTS_EQUAL(tail, std::size_t {72});
};
