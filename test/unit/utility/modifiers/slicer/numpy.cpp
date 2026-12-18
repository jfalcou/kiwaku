//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <algorithm>
#include <cstdint>
#include <limits>
#include <optional>
#include <sstream>
#include <string>
#include <vector>

using kwk::_;

namespace
{
  using bound_t = std::optional<std::int64_t>;
  using list_t  = std::vector<std::int64_t>;

  list_t sliced(list_t const& x, bound_t b, bound_t e, std::int64_t s)
  {
    auto const n    = static_cast<std::int64_t>(x.size());
    auto const low  = s < 0 ? std::int64_t {-1} : std::int64_t {0};
    auto const high = s < 0 ? n - 1 : n;
    auto const at   = [ & ](std::int64_t i) { return x[ static_cast<std::size_t>(i) ]; };
    auto const from = std::clamp(b.value_or(s < 0 ? high : low), low, high);
    auto const to   = std::clamp(e.value_or(s < 0 ? low : high), low, high);

    list_t     r;
    if(s > 0)
      for(auto i = from; i < to; i += s) r.push_back(at(i));
    else
      for(auto i = from; i > to; i += s) r.push_back(at(i));
    return r;
  }

  template<typename F> void with_slicer(bound_t b, bound_t e, std::int64_t s, F f)
  {
    if(b && e) f(kwk::slicer {*b, *e, s});
    else if(b) f(kwk::slicer {*b, _, s});
    else if(e) f(kwk::slicer {_, *e, s});
    else f(kwk::slicer {_, _, s});
  }

  template<typename S> list_t selected(list_t const& x, S const& slc)
  {
    auto const n      = static_cast<std::int64_t>(x.size());
    auto const shp    = kwk::shape {n};
    auto const extent = static_cast<std::int64_t>(kwk::reshape(shp, slc).size());
    auto const first  = static_cast<std::int64_t>(kumi::get<0>(kwk::origin(shp, slc)));
    auto const step =
        static_cast<std::int64_t>(kumi::get<0>(kwk::restride(kwk::stride {std::int64_t {1}}, slc)));

    list_t r;
    for(std::int64_t i = 0; i < extent; ++i)
      r.push_back(x.at(static_cast<std::size_t>(first + i * step)));
    return r;
  }

  template<typename S> list_t read_view(list_t& x, S const& slc)
  {
    auto   v = kwk::view(kwk::source   = x.data(),
                         kwk::of_shape = kwk::shape {static_cast<std::int64_t>(x.size())});
    auto   s = v[ slc ];
    list_t r;
    for(auto i: s->indexes(0)) r.push_back(s[ i ]);
    return r;
  }

  list_t iota(std::int64_t n)
  {
    list_t x;
    for(std::int64_t i = 0; i < n; ++i) x.push_back(10 + i);
    return x;
  }
}

TTS_CASE("Slicer : a slice selects the elements NumPy selects, bounds past the extent included")
{
  int wrong = 0;
  for(std::int64_t n: {0, 1, 2, 5, 8})
  {
    auto x = iota(n);
    for(auto b: {bound_t {},
                 bound_t {-3},
                 bound_t {-1},
                 bound_t {0},
                 bound_t {1},
                 bound_t {4},
                 bound_t {9}})
      for(auto e: {bound_t {},
                   bound_t {-3},
                   bound_t {-1},
                   bound_t {0},
                   bound_t {2},
                   bound_t {5},
                   bound_t {9}})
        for(std::int64_t s: {-9, -2, -1, 1, 2, 3, 9})
          with_slicer(b,
                      e,
                      s,
                      [ & ](auto slc)
                      {
                        auto const expected  = sliced(x, b, e, s);
                        wrong               += selected(x, slc) != expected;
                        if(s > 0) wrong += read_view(x, slc) != expected;
                      });
  }
  TTS_EQUAL(wrong, 0);
};

TTS_CASE("Slicer : a[b] selects in a dimension what b selects in the slice of a")
{
  int wrong = 0;
  for(std::int64_t n: {0, 1, 5, 8})
  {
    auto x = iota(n);
    for(auto b: {bound_t {}, bound_t {-1}, bound_t {1}, bound_t {4}, bound_t {9}})
      for(auto e: {bound_t {}, bound_t {-1}, bound_t {2}, bound_t {9}})
        for(std::int64_t s: {-2, -1, 1, 2, 3})
          with_slicer(b,
                      e,
                      s,
                      [ & ](auto outer)
                      {
                        auto const part = sliced(x, b, e, s);
                        for(auto b2: {bound_t {}, bound_t {0}, bound_t {1}, bound_t {7}})
                          for(auto e2: {bound_t {}, bound_t {-1}, bound_t {2}, bound_t {7}})
                            for(std::int64_t s2: {-2, -1, 1, 2})
                              with_slicer(b2,
                                          e2,
                                          s2,
                                          [ & ](auto inner)
                                          {
                                            auto const expected = sliced(part, b2, e2, s2);
                                            wrong += selected(x, outer[ inner ]) != expected;
                                            if(s > 0 && s2 > 0)
                                              wrong += read_view(x, outer[ inner ]) != expected;
                                          });
                        for(std::int64_t k: {0, 1, 2, 9})
                        {
                          auto const size = static_cast<std::int64_t>(part.size());
                          wrong +=
                              selected(x, outer[ kwk::last(k) ]) != sliced(part, size - k, {}, 1);
                        }
                      });
  }
  TTS_EQUAL(wrong, 0);
};

TTS_CASE("Slicer : a slice of constants over a static extent has a static extent")
{
  using namespace kwk::literals;

  auto const shp = kwk::shape {7_c};
  TTS_TYPE_IS(decltype(kwk::reshape(shp, kwk::slicer {2_c, 9_c, 2_c})), decltype(kwk::shape {3_c}));
  TTS_TYPE_IS(decltype(kwk::reshape(shp, kwk::slicer {_, _, -2_c})), decltype(kwk::shape {4_c}));
  TTS_TYPE_IS(decltype(kwk::reshape(shp, kwk::slicer {kwk::end - 3_c, _, 1_c})),
              decltype(kwk::shape {3_c}));
  TTS_TYPE_IS(decltype(kwk::reshape(shp, kwk::slicer {1_c, _, 2_c}[ kwk::slicer {1_c, _, _} ])),
              decltype(kwk::shape {2_c}));
  TTS_TYPE_IS(decltype(kwk::reshape(shp, 2_c)), decltype(kwk::shape {1_c}));
};

TTS_CASE("Slicer : a bound from the end counts down with an unsigned operand, and rounds down")
{
  auto const shp   = kwk::shape {4000000000L};
  auto const count = [ & ](auto slc) { return kumi::get<0>(kwk::reshape(shp, slc)); };

  TTS_EQUAL(count(kwk::slicer {kwk::begin + 3000000000u, kwk::end, 1}), 1000000000L);
  TTS_EQUAL(count(kwk::slicer {0, kwk::begin + 3000000000u, 1}), 3000000000L);
  TTS_EQUAL(count(kwk::drop_last(3000000000u)), 1000000000L);
  TTS_EQUAL(count(kwk::last(3000000000u)), 3000000000L);
  TTS_EQUAL(count(kwk::last(std::numeric_limits<std::size_t>::max())), 4000000000L);

  TTS_EQUAL(kwk::reshape(kwk::shape {5}, kwk::slicer {_, kwk::end / 2 - 3, -1}), (kwk::shape {5}));
};

TTS_CASE("Slicer : a range with a bound at the limit of its type iterates from its start")
{
  auto const reads = [](auto slc, std::int64_t first, std::int64_t step)
  {
    std::int64_t k = 0;
    for(auto i: slc)
    {
      if(i != first + k * step) return false;
      if(++k == 3) break;
    }
    return k == 3;
  };
  constexpr auto top = std::numeric_limits<std::size_t>::max();
  TTS_EXPECT(reads(kwk::slicer {std::size_t {0}, top, 2}, 0, 2));
  TTS_EXPECT(reads(kwk::slicer {-1, top, 1}, -1, 1));
};

TTS_CASE("Slicer : the slice of a slice is streamed as the two slicers")
{
  std::ostringstream os;
  os << kwk::slicer {0, 8, 2}[ kwk::slicer {1, 3, 1} ];
  TTS_EQUAL(os.str(), std::string {"0:8:2[1:3:1]"});
};
