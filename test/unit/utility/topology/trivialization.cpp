//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <kiwaku/utility/topology/trivialization.hpp>
#include <kumi/tuple.hpp>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace
{
  // Level 1 is the innermost block level ; past the end the whole count.
  template<std::size_t Level, kwk::concepts::shape Shp>
  constexpr std::size_t block_level(Shp const& shp) noexcept
  {
    auto const            levels = kwk::__::block_levels(shp);
    constexpr std::size_t B      = kumi::size_v<decltype(levels)>;
    if constexpr(Level <= B) return static_cast<std::size_t>(kumi::get<Level - 1>(levels));
    else return static_cast<std::size_t>(shp.size());
  }

  // The block levels of a region in the canonical row-major stride of its shape.
  template<typename Record, typename Inter, kwk::concepts::shape Shp>
  constexpr auto levels_of(Shp const& shp) noexcept
  {
    return kwk::__::make_levels<Record, Inter>(shp, kwk::to_stride(shp, kwk::order::row_major));
  }
} // namespace

//==================================================================================================
TTS_CASE("Trivialization : the block-length W table")
{
  using namespace kwk;

  // {4, 4, 4} : an entirely flat shape — every suffix product is a level.
  {
    auto shp  = kwk::shape {4_c, 4_c, 4_c};
    using Shp = std::remove_cvref_t<decltype(shp)>;
    TTS_CONSTEXPR_EQUAL((block_level<1, Shp>(Shp {})), std::size_t {4});
    TTS_CONSTEXPR_EQUAL((block_level<2, Shp>(Shp {})), std::size_t {16});
    TTS_CONSTEXPR_EQUAL((block_level<3, Shp>(Shp {})), std::size_t {64});
    TTS_CONSTEXPR_EQUAL((block_level<4, Shp>(Shp {})), std::size_t {64}); // past the end : count
  }
  {
    auto shp = kwk::shape {
        4_c, kwk::shape {4_c, 4_c}
    };
    using Shp = std::remove_cvref_t<decltype(shp)>;
    TTS_CONSTEXPR_EQUAL((block_level<1, Shp>(Shp {})), std::size_t {16});
    TTS_CONSTEXPR_EQUAL((block_level<2, Shp>(Shp {})), std::size_t {64});
  }
  {
    auto shp = kwk::shape {
        4_c, kwk::shape {kwk::shape {2_c, 2_c}, 4_c}
    };
    using Shp = std::remove_cvref_t<decltype(shp)>;
    TTS_CONSTEXPR_EQUAL((block_level<1, Shp>(Shp {})), std::size_t {4});
    TTS_CONSTEXPR_EQUAL((block_level<2, Shp>(Shp {})), std::size_t {16});
    TTS_CONSTEXPR_EQUAL((block_level<3, Shp>(Shp {})), std::size_t {64});
  }
  // The coarser group's flat-extent suffixes are block levels too.
  {
    auto shp = kwk::shape {
        kwk::shape {3_c, 2_c},
         kwk::shape {4_c, 5_c}
    };
    using Shp = std::remove_cvref_t<decltype(shp)>;
    TTS_CONSTEXPR_EQUAL((block_level<1, Shp>(Shp {})), std::size_t {20});
    TTS_CONSTEXPR_EQUAL((block_level<2, Shp>(Shp {})), std::size_t {40});
    TTS_CONSTEXPR_EQUAL((block_level<3, Shp>(Shp {})), std::size_t {120});
  }
  // The flat extent modes (2, 3) carry no level of their own.
  {
    using Shp = shape<shape(2_c, 3_c, shape(2_c, 2_c, shape(2_c, 2_c)))>;
    TTS_CONSTEXPR_EQUAL((block_level<1, Shp>(Shp {})), std::size_t {4});
    TTS_CONSTEXPR_EQUAL((block_level<2, Shp>(Shp {})), std::size_t {16});
    TTS_CONSTEXPR_EQUAL((block_level<3, Shp>(Shp {})), std::size_t {96});
    TTS_CONSTEXPR_EQUAL((block_level<6, Shp>(Shp {})), std::size_t {96}); // past the end : count
  }
};

TTS_CASE("Trivialization : the value-level reads (a dynamic extent reads its runtime size)")
{
  using namespace kwk;

  auto shp  = kwk::shape {2_c, std::size_t {5}};
  using Shp = std::remove_cvref_t<decltype(shp)>;

  TTS_CONSTEXPR_EQUAL((block_level<1, Shp>(Shp {})), std::size_t {0}); // dynamic : no static value
  TTS_EQUAL((block_level<1, Shp>(shp)), std::size_t {5});
  TTS_EQUAL((block_level<2, Shp>(shp)), std::size_t {10});

  auto const exts = kwk::__::flat_values(shp);
  TTS_EQUAL(exts[ 0 ], std::size_t {2});
  TTS_EQUAL(exts[ 1 ], std::size_t {5});
};

//==================================================================================================
TTS_CASE("Trivialization : flat SoA — each leaf paces by its own size")
{
  using namespace kwk;
  using K     = kumi::tuple<int, long long>; // leaves 4 + 8 bytes
  using Shp   = shape<shape(4_c)>;           // 1 spatial extent
  using Inter = kwk::soa;

  TTS_CONSTEXPR_EQUAL((Inter::walk<Shp>), (std::size_t {1}));
  TTS_CONSTEXPR_EQUAL((kwk::__::level_count_v<K, Inter, Shp>), std::size_t {0}); // W = count

  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(Shp {}), std::size_t {3})), std::size_t {12});
  TTS_EQUAL((kwk::__::step<K, 1>(levels_of<K, Inter>(Shp {}), std::size_t {3})), std::size_t {24});

  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 0>(
                levels_of<K, Inter>(Shp {}), static_cast<std::size_t>(Shp {}.size())))),
            std::size_t {0});
  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 1>(
                levels_of<K, Inter>(Shp {}), static_cast<std::size_t>(Shp {}.size())))),
            std::size_t {16}); // after the 4-int run (already aligned to 8)

  TTS_EQUAL((kwk::__::region_bytes<K>(levels_of<K, Inter>(Shp {}),
                                      static_cast<std::size_t>(Shp {}.size()))),
            std::size_t {48});
};

TTS_CASE("Trivialization : the flat region is the aligned footprint (no packing)")
{
  using namespace kwk;
  using K     = kumi::tuple<char, int, char>; // leaves 1 + 4 + 1 bytes
  using Shp   = shape<shape(3_c)>;
  using Inter = kwk::soa;

  TTS_EQUAL((kwk::__::aligned_prefix<K, kwk::__::leaf_count_v<K>>(std::size_t {3})),
            std::size_t {20});
  TTS_EQUAL((kwk::__::region_bytes<K>(levels_of<K, Inter>(Shp {}),
                                      static_cast<std::size_t>(Shp {}.size()))),
            std::size_t {20});
};

//==================================================================================================
TTS_CASE("Trivialization : flat AoS — every axis paces the record")
{
  using namespace kwk;
  using K     = kumi::tuple<int, long long>; // record size R = 16
  using Shp   = shape<shape(5_c)>;
  using Inter = kwk::aos;

  TTS_CONSTEXPR_EQUAL((Inter::walk<Shp>), (std::size_t {0}));
  TTS_CONSTEXPR_EQUAL((kwk::__::level_count_v<K, Inter, Shp>), std::size_t {1});

  TTS_EQUAL((kwk::__::aligned_prefix<K, kwk::__::leaf_count_v<K>>(std::size_t {1})),
            std::size_t {16});

  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(Shp {}), std::size_t {2})), std::size_t {32});
  TTS_EQUAL((kwk::__::step<K, 1>(levels_of<K, Inter>(Shp {}), std::size_t {2})), std::size_t {32});

  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 0>(
                levels_of<K, Inter>(Shp {}), static_cast<std::size_t>(Shp {}.size())))),
            std::size_t {0});
  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 1>(
                levels_of<K, Inter>(Shp {}), static_cast<std::size_t>(Shp {}.size())))),
            std::size_t {8}); // the int padded to the long long's alignment

  TTS_EQUAL((kwk::__::region_bytes<K>(levels_of<K, Inter>(Shp {}),
                                      static_cast<std::size_t>(Shp {}.size()))),
            std::size_t {80});
};

TTS_CASE("Trivialization : AoS over a nested shape — the record run ignores the nesting")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long long>; // record size R = 16
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using Shp   = std::remove_cvref_t<decltype(shp)>;
  using Inter = kwk::aos;

  TTS_CONSTEXPR_EQUAL((kwk::__::pacing_v<K, Inter, Shp>), false);

  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {3})), std::size_t {48});
  TTS_EQUAL(
      (kwk::__::region_bytes<K>(levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size()))),
      std::size_t {256});
};

TTS_CASE("Trivialization : AoS of a nested record — each record has its C++ layout")
{
  using namespace kwk;
  using kumi::tuple;

  struct inner
  {
    double x;
    char   c;
  };
  struct outer
  {
    inner i;
    char  e;
  };
  struct deep
  {
    char  a;
    outer o;
    short s;
  };

  auto const check = []<typename Record, typename Twin, typename... Offsets>(
                         std::type_identity<Record>, std::type_identity<Twin>, Offsets... offsets)
  {
    auto const aos      = levels_of<Record, kwk::aos>(kwk::shape {5_c});
    auto const one_wide = levels_of<Record, kwk::aosoa>(kwk::shape {5_c, std::size_t {1}});

    TTS_EQUAL(sizeof(Record), sizeof(Twin));
    TTS_EQUAL((kwk::__::step<Record, 0>(aos, 1)), sizeof(Twin));
    TTS_EQUAL((kwk::__::step<Record, 0>(one_wide, 1)), sizeof(Twin));
    TTS_EQUAL((kwk::__::region_bytes<Record>(aos, 5)), 5 * sizeof(Twin));
    [ & ]<std::size_t... J>(std::index_sequence<J...>)
    {
      ((TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<Record, J>(aos, 5))), offsets),
        TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<Record, J>(one_wide, 5))), offsets)),
       ...);
    }(std::index_sequence_for<Offsets...> {});
  };

  using I = tuple<double, char>;
  using O = tuple<I, char>;
  using D = tuple<char, O, short>;

  check(std::type_identity<O> {},
        std::type_identity<outer> {},
        offsetof(outer, i) + offsetof(inner, x),
        offsetof(outer, i) + offsetof(inner, c),
        offsetof(outer, e));
  check(std::type_identity<D> {},
        std::type_identity<deep> {},
        offsetof(deep, a),
        offsetof(deep, o) + offsetof(outer, i) + offsetof(inner, x),
        offsetof(deep, o) + offsetof(outer, i) + offsetof(inner, c),
        offsetof(deep, o) + offsetof(outer, e),
        offsetof(deep, s));

  struct plain
  {
    int  i;
    char c;
  };
  check(std::type_identity<tuple<tuple<>, int, char>> {},
        std::type_identity<plain> {},
        offsetof(plain, i),
        offsetof(plain, c));
  check(std::type_identity<tuple<tuple<int, tuple<>>, char>> {},
        std::type_identity<plain> {},
        offsetof(plain, i),
        offsetof(plain, c));
};

//==================================================================================================
TTS_CASE("Trivialization : flat AoSoA — the field run is grouped into blocks over the last axis")
{
  using namespace kwk;
  using K     = kumi::tuple<int, long long>; // record size R = 16

  auto shp    = kwk::shape {2_c, 4_c};
  using Shp   = std::remove_cvref_t<decltype(shp)>;
  using Inter = kwk::aosoa;

  TTS_CONSTEXPR_EQUAL((Inter::walk<Shp>), (std::size_t {1}));
  TTS_CONSTEXPR_EQUAL((kwk::__::level_count_v<K, Inter, Shp>), std::size_t {1});
  TTS_CONSTEXPR_EQUAL((block_level<1, Shp>(Shp {})), std::size_t {4});

  TTS_EQUAL((kwk::__::aligned_prefix<K, kwk::__::leaf_count_v<K>>(std::size_t {4})),
            std::size_t {48});

  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {1})), std::size_t {4});
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {3})), std::size_t {12});
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {4})), std::size_t {48});
  TTS_EQUAL((kwk::__::step<K, 1>(levels_of<K, Inter>(shp), std::size_t {1})), std::size_t {8});
  TTS_EQUAL((kwk::__::step<K, 1>(levels_of<K, Inter>(shp), std::size_t {3})), std::size_t {24});
  TTS_EQUAL((kwk::__::step<K, 1>(levels_of<K, Inter>(shp), std::size_t {4})), std::size_t {48});

  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 0>(levels_of<K, Inter>(shp),
                                                            static_cast<std::size_t>(shp.size())))),
            std::size_t {0});
  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 1>(levels_of<K, Inter>(shp),
                                                            static_cast<std::size_t>(shp.size())))),
            std::size_t {16});

  TTS_EQUAL(
      (kwk::__::region_bytes<K>(levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size()))),
      std::size_t {96});
};

TTS_CASE(
    "Trivialization : single-tile AoSoA — SoA within the one tile, blocked over the whole tile")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long long>; // record size R = 16

  // W = 8 : the whole single tile.
  auto shp = kwk::shape {
      2_c, kwk::shape {2_c, 4_c}
  };
  using Shp   = std::remove_cvref_t<decltype(shp)>;
  using Inter = kwk::aosoa;

  TTS_CONSTEXPR_EQUAL((kwk::__::level_count_v<K, Inter, Shp>), std::size_t {1});
  TTS_CONSTEXPR_EQUAL((block_level<1, Shp>(Shp {})), std::size_t {8}); // the whole tile

  TTS_EQUAL((kwk::__::aligned_prefix<K, kwk::__::leaf_count_v<K>>(std::size_t {8})),
            std::size_t {96});
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {1})), std::size_t {4});
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {4})), std::size_t {16});
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {5})),
            std::size_t {20}); // crosses a block

  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 0>(levels_of<K, Inter>(shp),
                                                            static_cast<std::size_t>(shp.size())))),
            std::size_t {0});
  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 1>(levels_of<K, Inter>(shp),
                                                            static_cast<std::size_t>(shp.size())))),
            std::size_t {32}); // after the 8-int run (already aligned to 8)

  TTS_EQUAL(
      (kwk::__::region_bytes<K>(levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size()))),
      std::size_t {192});
};

//==================================================================================================
TTS_CASE(
    "Trivialization : a one-axis AoSoA reads as the flat SoA (no coarser axis to block against)")
{
  using namespace kwk;
  using K     = kumi::tuple<int, long long>;
  using Shp   = shape<shape(4_c)>; // a single axis : a block needs a coarser axis
  using Inter = kwk::aosoa;

  TTS_CONSTEXPR_EQUAL((kwk::__::level_count_v<K, Inter, Shp>), std::size_t {0}); // W = count
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(Shp {}), std::size_t {3})), std::size_t {12});
  TTS_EQUAL((kwk::__::step<K, 1>(levels_of<K, Inter>(Shp {}), std::size_t {3})), std::size_t {24});
  TTS_EQUAL((kwk::__::region_bytes<K>(levels_of<K, Inter>(Shp {}),
                                      static_cast<std::size_t>(Shp {}.size()))),
            std::size_t {48});
};

TTS_CASE("Trivialization : a zero-extent last axis has a block level of 1 and no region")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long long>;

  auto shp = kwk::shape {
      2_c, kwk::shape {4_c, 0_c}
  };
  using Shp   = std::remove_cvref_t<decltype(shp)>;
  using Inter = kwk::aosoa;

  TTS_CONSTEXPR_EQUAL((block_level<1, Shp>(Shp {})), std::size_t {0});
  TTS_CONSTEXPR_EQUAL((get<0>(levels_of<K, Inter>(Shp {}))), 1);
  TTS_EQUAL(
      (kwk::__::region_bytes<K>(levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size()))),
      std::size_t {0});
};

TTS_CASE("Trivialization : a one-element last axis is a W=1 block (collapses to the record run)")
{
  using namespace kwk;
  using K     = kumi::tuple<int, long long>; // record size R = 16

  auto shp    = kwk::shape {3_c, 1_c};
  using Shp   = std::remove_cvref_t<decltype(shp)>;
  using Inter = kwk::aosoa;

  TTS_CONSTEXPR_EQUAL((kwk::__::level_count_v<K, Inter, Shp>), std::size_t {1});
  TTS_CONSTEXPR_EQUAL((block_level<1, Shp>(Shp {})), std::size_t {1});
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {1})), std::size_t {16});
  TTS_EQUAL((kwk::__::step<K, 1>(levels_of<K, Inter>(shp), std::size_t {1})), std::size_t {16});
  TTS_EQUAL(
      (kwk::__::region_bytes<K>(levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size()))),
      std::size_t {48});
};

TTS_CASE("Trivialization : a scalar kind is the contiguous walk")
{
  using namespace kwk;
  using Shp   = shape<shape(7_c)>;
  using Inter = kwk::soa;

  TTS_CONSTEXPR_EQUAL((kwk::__::level_count_v<double, Inter, Shp>), std::size_t {0});
  TTS_EQUAL((kwk::__::step<double, 0>(levels_of<double, Inter>(Shp {}), std::size_t {3})),
            std::size_t {24});
  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<double, 0>(
                levels_of<double, Inter>(Shp {}), static_cast<std::size_t>(Shp {}.size())))),
            std::size_t {0});
  TTS_EQUAL((kwk::__::region_bytes<double>(levels_of<double, Inter>(Shp {}),
                                           static_cast<std::size_t>(Shp {}.size()))),
            std::size_t {56});
};

//==================================================================================================
//==================================================================================================
TTS_CASE("Trivialization : the pacing readout — a nested kind over a doubly-nested shape")
{
  using namespace kwk;
  using K     = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
  using S     = shape<shape(2_c, shape(2_c))>;
  using Inter = kwk::soa;

  TTS_CONSTEXPR_EQUAL((block_level<1, S>(S {})), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((block_level<2, S>(S {})), std::size_t {4});

  TTS_CONSTEXPR_EQUAL((kwk::__::pacing_v<K, Inter, S>), true);
  using U = kumi::tuple<kumi::tuple<int, int>, int>;
  TTS_CONSTEXPR_EQUAL((kwk::__::pacing_v<U, Inter, S>), true);
  // ... but a nested kind over a FLAT shape (no tile levels) keeps the single-`W` readout.
  using flat_s = shape<2, 2>;
  TTS_CONSTEXPR_EQUAL((kwk::__::pacing_v<K, Inter, flat_s>), false);

  TTS_EQUAL(
      (kwk::__::region_bytes<K>(levels_of<K, Inter>(S {}), static_cast<std::size_t>(S {}.size()))),
      std::size_t {64});

  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 0>(
                levels_of<K, Inter>(S {}), static_cast<std::size_t>(S {}.size())))),
            std::size_t {0});
  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 1>(
                levels_of<K, Inter>(S {}), static_cast<std::size_t>(S {}.size())))),
            std::size_t {8});
  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 2>(
                levels_of<K, Inter>(S {}), static_cast<std::size_t>(S {}.size())))),
            std::size_t {32});
  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 3>(
                levels_of<K, Inter>(S {}), static_cast<std::size_t>(S {}.size())))),
            std::size_t {40});

  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(S {}), std::size_t {0})), std::size_t {0});
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(S {}), std::size_t {1})), std::size_t {4});
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(S {}), std::size_t {2})), std::size_t {16});
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(S {}), std::size_t {3})), std::size_t {20});
  TTS_EQUAL((kwk::__::step<K, 3>(levels_of<K, Inter>(S {}), std::size_t {3})),
            std::size_t {20}); // leaf d, element 3
  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 3>(
                 levels_of<K, Inter>(S {}), static_cast<std::size_t>(S {}.size()))) +
             kwk::__::step<K, 3>(levels_of<K, Inter>(S {}), std::size_t {3})),
            std::size_t {60});
};

TTS_CASE("Trivialization : the pacing readout over a 3-deep block hierarchy")
{
  using namespace kwk;
  using V   = kumi::tuple<float, double>;
  using K   = kumi::record<kumi::field<kumi::name<"vec">, V>, kumi::field<kumi::name<"tag">, int>>;
  using Shp = shape<shape(2_c, 3_c, shape(2_c, 2_c, shape(2_c, 2_c)))>;
  using Inter                 = kwk::soa;
  constexpr std::size_t count = 96; // 2 x 3 x 2 x 2 x 2 x 2

  TTS_CONSTEXPR_EQUAL((block_level<1, Shp>(Shp {})), std::size_t {4});
  TTS_CONSTEXPR_EQUAL((block_level<2, Shp>(Shp {})), std::size_t {16});
  TTS_CONSTEXPR_EQUAL((block_level<3, Shp>(Shp {})), std::size_t {96});

  TTS_CONSTEXPR_EQUAL((kwk::__::pacing_v<K, Inter, Shp>), true);

  TTS_EQUAL((kwk::__::aligned_prefix<K, 2>(std::size_t {16})), std::size_t {192});
  TTS_EQUAL((kwk::__::aligned_prefix<K, kwk::__::leaf_count_v<K>>(std::size_t {16})),
            std::size_t {256});
  TTS_EQUAL((kwk::__::aligned_prefix<K, kwk::__::leaf_count_v<K>>(count)), std::size_t {1536});

  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 0>(
                levels_of<K, Inter>(Shp {}), static_cast<std::size_t>(Shp {}.size())))),
            std::size_t {0});
  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 1>(
                levels_of<K, Inter>(Shp {}), static_cast<std::size_t>(Shp {}.size())))),
            std::size_t {64});
  TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 2>(
                levels_of<K, Inter>(Shp {}), static_cast<std::size_t>(Shp {}.size())))),
            std::size_t {1152});

  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(Shp {}), std::size_t {1})), std::size_t {4});
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(Shp {}), std::size_t {15})), std::size_t {60});
  TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(Shp {}), std::size_t {16})),
            std::size_t {192});
  TTS_EQUAL((kwk::__::step<K, 1>(levels_of<K, Inter>(Shp {}), std::size_t {1})), std::size_t {8});
  TTS_EQUAL((kwk::__::step<K, 1>(levels_of<K, Inter>(Shp {}), std::size_t {16})),
            std::size_t {192});
  TTS_EQUAL((kwk::__::step<K, 2>(levels_of<K, Inter>(Shp {}), std::size_t {1})), std::size_t {4});
  TTS_EQUAL((kwk::__::step<K, 2>(levels_of<K, Inter>(Shp {}), std::size_t {16})), std::size_t {64});

  TTS_EQUAL((kwk::__::region_bytes<K>(levels_of<K, Inter>(Shp {}),
                                      static_cast<std::size_t>(Shp {}.size()))),
            std::size_t {1536});
};

//==================================================================================================
TTS_CASE("Trivialization : a dynamic tile extent paces identically to its static twin "
         "(value-driven walk)")
{
  using namespace kwk;
  using K     = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>; // nested kind, depth 1
  using Inter = kwk::soa;

  {
    auto shp = kwk::shape {
        3_c, kwk::shape {2_c, kwk::shape {2_c}}
    };
    using Shp = std::remove_cvref_t<decltype(shp)>;
    TTS_CONSTEXPR_EQUAL((kwk::__::pacing_v<K, Inter, Shp>), true);
    TTS_CONSTEXPR_EQUAL((kwk::concepts::fully_static<Shp>), true);
    TTS_EQUAL(
        (kwk::__::region_bytes<K>(levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size()))),
        std::size_t {192});
    TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 2>(
                  levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size())))),
              std::size_t {32});
    TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {4})), std::size_t {64});
  }

  {
    auto shp = kwk::shape {
        3_c, kwk::shape {std::size_t {2}, kwk::shape {2_c}}
    };
    using Shp = std::remove_cvref_t<decltype(shp)>;

    TTS_CONSTEXPR_EQUAL((kwk::__::pacing_v<K, Inter, Shp>), true);
    TTS_CONSTEXPR_EQUAL((kwk::concepts::fully_static<Shp>), false);

    auto const lv = kwk::__::block_levels(shp);
    TTS_EQUAL((static_cast<std::size_t>(kumi::get<0>(lv))), std::size_t {2});
    TTS_EQUAL((static_cast<std::size_t>(kumi::get<1>(lv))), std::size_t {4});
    TTS_EQUAL((static_cast<std::size_t>(kumi::get<2>(lv))), std::size_t {12});

    TTS_EQUAL(
        (kwk::__::region_bytes<K>(levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size()))),
        std::size_t {192});
    TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 0>(
                  levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size())))),
              std::size_t {0});
    TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 1>(
                  levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size())))),
              std::size_t {8});
    TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 2>(
                  levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size())))),
              std::size_t {32});
    TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 3>(
                  levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size())))),
              std::size_t {40});
    TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {1})), std::size_t {4});
    TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {3})), std::size_t {20});
    TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {4})), std::size_t {64});
    TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {8})), std::size_t {128});
  }

  {
    auto shp = kwk::shape {
        3_c, kwk::shape {std::size_t {3}, kwk::shape {2_c}}
    };

    auto const lv = kwk::__::block_levels(shp);
    TTS_EQUAL((static_cast<std::size_t>(kumi::get<1>(lv))), std::size_t {6});
    TTS_EQUAL((static_cast<std::size_t>(kumi::get<2>(lv))), std::size_t {18});

    TTS_EQUAL(
        (kwk::__::region_bytes<K>(levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size()))),
        std::size_t {288});
    TTS_EQUAL((static_cast<std::size_t>(kwk::__::origin<K, 2>(
                  levels_of<K, Inter>(shp), static_cast<std::size_t>(shp.size())))),
              std::size_t {48});
    TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {4})), std::size_t {32});
    TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {6})), std::size_t {96});
    TTS_EQUAL((kwk::__::step<K, 0>(levels_of<K, Inter>(shp), std::size_t {7})), std::size_t {100});
  }
};

TTS_CASE("Trivialization : the projected stride over an empty fully-static nested domain")
{
  using namespace kwk;

  // A fully-static EMPTY NESTED parent, paced readout (group-of-groups record, group-of-groups
  // shape, the innermost extent 0) : the readout's byte strides divide by the zero block level,
  // so the projection must be DISCARDED, not skipped — the empty domain carries the shape's
  // canonical stride.
  {
    using K             = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
    using Inter         = kwk::soa;
    auto       shp      = shape<shape(2_c, shape(0_c))> {};
    auto       par_strd = to_stride(shp, kwk::order::soa);
    auto const proj =
        kwk::__::projected_stride<K, 0>(levels_of<K, Inter>(shp), shp, par_strd, kwk::order::soa);
    TTS_EQUAL((proj), (kwk::to_stride(shp, kwk::order::soa)));
  }
};
