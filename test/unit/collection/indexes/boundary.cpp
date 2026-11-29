//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <cstddef>
#include <vector>

//==================================================================================================
// Collection indexes over boundary-piped collections : the enumerable range is the *identity
// window* of the boundary stage — the plain extent E for clamp / tile / mirror, the widened
// halo E + 2N for extend<N> (whose base -N is ignored). Reads inside the identity window are
// exact, beyond it they fold or clamp per the rule. A nonzero `base_index` is the starting point
// of the enumeration : the range walks the logical domain [base, base + E) and reads map position
// p to physical p - base (kept in-domain by a boundary like clamp).
//==================================================================================================

TTS_CASE("Indexes : clamp / tile / mirror keep the plain extent as the identity window")
{
  using namespace kwk::literals;

  float ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};

  // Each projection is the identity on [0, E) : the enumerated length is the extent and every
  // read lands on the exact underlying cell.
  auto  scan     = [ & ](auto boundary)
  {
    auto        v     = kwk::view(kwk::source = ref, kwk::shape {5_c}, boundary);

    std::size_t count = 0;
    for(auto i: v->indexes(0))
    {
      TTS_EQUAL(v[ i ], ref[ i ]);
      ++count;
    }
    TTS_EQUAL(count, 5u);
  };

  scan(kwk::clamp);
  scan(kwk::wrap);
  scan(kwk::mirror);
};

TTS_CASE("Indexes : extend<N> widens the range to E + 2N enumerating the halo")
{
  using namespace kwk::literals;

  // shape 5 but a 9-element buffer : extend<2> admits indices -2..6 (E + 2N = 9 positions).
  // The base -N shift is a windowing detail, not part of the enumerated domain.
  float       halo[ 9 ] = {0.f, 1.f, 2.f, 3.f, 4.f, 5.f, 6.f, 7.f, 8.f};
  auto        v         = kwk::view(kwk::source = halo, kwk::shape {5_c}, kwk::extend<2>);

  // positions 0..6 read the underlying element (5, 6 are the ghost cells), 7..8 clamp onto the
  // nearest halo cell at sp - 1 + N = 6.
  std::size_t count     = 0;
  for(auto i: v->indexes(0))
  {
    float const expected = (static_cast<std::ptrdiff_t>(i) < 7) ? halo[ i ] : halo[ 6 ];
    TTS_EQUAL(v[ i ], expected);
    ++count;
  }
  TTS_EQUAL(count, 9u);
};

TTS_CASE("Indexes : a 2D boundary keeps the per-dimension identity extents")
{
  using namespace kwk::literals;

  float       ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto        v        = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c}, kwk::clamp);

  // Each dimension enumerates its own extent : the full 2D domain is covered exactly once.
  std::size_t count    = 0;
  for(auto i: v->indexes(0))
    for(auto j: v->indexes(1))
    {
      TTS_EQUAL((v[ i, j ]), (ref[ i * 3 + j ]));
      ++count;
    }
  TTS_EQUAL(count, 6u);

  // And clamping enumerates the plain extents per dimension : 2 and 3.
  std::size_t ni = 0;
  for(auto i: v->indexes(0))
  {
    static_cast<void>(i);
    ++ni;
  }
  std::size_t nj = 0;
  for(auto j: v->indexes(1))
  {
    static_cast<void>(j);
    ++nj;
  }
  TTS_EQUAL(ni, 2u);
  TTS_EQUAL(nj, 3u);
};

TTS_CASE("Indexes : a nonzero base_index is the starting point of the enumeration")
{
  using namespace kwk::literals;

  float ref[ 5 ] = {10.f, 20.f, 30.f, 40.f, 50.f};

  // fortran_index (base 1) : the range walks the logical domain [1, 6); position p reads
  // physical p - 1, so every enumerated read lands on the exact underlying cell.
  auto  vf       = kwk::view(kwk::source = ref, kwk::shape {5_c}, kwk::fortran_index, kwk::clamp);
  TTS_EQUAL(vf[ 1 ], 10.f);

  std::size_t count = 0;
  for(auto p: vf->indexes(0))
  {
    TTS_EQUAL(static_cast<std::ptrdiff_t>(p), static_cast<std::ptrdiff_t>(count) + 1);
    TTS_EQUAL(vf[ p ], ref[ p - 1 ]);
    ++count;
  }
  TTS_EQUAL(count, 5u);

  // The base is the starting point, not the read's domain : positions outside the enumeration
  // still resolve, and clamp keeps the below-base reads inside the buffer.
  TTS_EQUAL(vf[ 0 ], 10.f); // physical -1 -> clamp -> 0
  TTS_EQUAL(vf[ 6 ], 50.f); // physical 5 -> clamp -> 4

  // base_index = kumi::index<2> : the range walks [2, 7), position p reads physical p - 2.
  auto v2 =
      kwk::view(kwk::source = ref, kwk::shape {5_c}, kwk::base_index = kumi::index<2>, kwk::clamp);

  count = 0;
  for(auto p: v2->indexes(0))
  {
    TTS_EQUAL(static_cast<std::ptrdiff_t>(p), static_cast<std::ptrdiff_t>(count) + 2);
    TTS_EQUAL(v2[ p ], ref[ p - 2 ]);
    ++count;
  }
  TTS_EQUAL(count, 5u);
};

TTS_CASE("Indexes : mirror folds a large extent in the widened signed period")
{
  using namespace kwk::literals;

  // An extent of 2^30 + 1 gives a mirror period of 2^31 : `2 * (sp - 1)` overflows the narrow
  // index domain, so the period and the folded residue run in the widened signed type and the
  // final fold lands back inside [0, sp). A position one below the period buckles onto 1 ; a
  // negative residue folds up into the last cell (2^30 - 1).
  constexpr auto p   = kwk::__::mirror_t {};
  constexpr auto big = kwk::shape {1073741825_c};
  constexpr auto r1  = p(kumi::tuple {2147483647}, big);
  constexpr auto r2  = p(kumi::tuple {-1073741825}, big);
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(r1)), std::ptrdiff_t {1});
  TTS_CONSTEXPR_EQUAL(static_cast<std::ptrdiff_t>(kumi::get<0>(r2)), std::ptrdiff_t {1073741823});
};
