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
// Collection indexes parity : a single generic scan — nest `->indexes(d)` for d = 0..ndim-1 —
// must reach every leaf of every collection structure exactly once. Cells hold their own flat
// index, so full coverage reads the sequence [0, size) back. The six arrangements (flat / tiled,
// scalar / SoA / AoS / AoSoA / SoAoS) are the precomputed `kwk::test::parity_collections` list,
// driven through this one TPL case.
//==================================================================================================

namespace
{
  // Nest the public `->indexes(d)` ranges for d = 0 .. flattened-ndim-1 and call `f` with the
  // full multi-index at each leaf. The axis count is read off the collection's own flattened
  // shape, so the same recursion drives every structure below.
  template<typename Collection, typename Func, typename... Idx>
  void scan_axes(Collection const& c, Func f, Idx... idx)
  {
    using flat_t = std::remove_cvref_t<decltype(kumi::flatten_all(c->shape()))>;
    if constexpr(sizeof...(Idx) == kumi::size_v<flat_t>)
    {
      f(idx...);
    }
    else
    {
      constexpr std::size_t dim = sizeof...(Idx);
      for(auto i: c->indexes(dim)) scan_axes(c, f, idx..., i);
    }
  }

  // Generic full-coverage check : every leaf is visited exactly once, and the leaf value (the
  // flat index each cell holds) marks its own slot in the [0, size) range.
  template<typename Collection, typename Get> void check_indexes_cover(Collection const& c, Get get)
  {
    std::vector<char> visited(static_cast<std::size_t>(c->size()), 0);
    std::size_t       count = 0;
    scan_axes(c,
              [ & ](auto... idx)
              {
                auto const flat = static_cast<std::size_t>(get(c, idx...));
                TTS_EXPECT(flat < visited.size());
                visited[ flat ] = 1;
                ++count;
              });
    TTS_EQUAL(count, static_cast<std::size_t>(c->size()));
    for(char b: visited) TTS_EQUAL(b == 1, true);
  }
}

TTS_CASE_TPL("Indexes parity : every arrangement scans to full coverage",
             kwk::test::parity_collections)
<typename C>(tts::type<C>)
{
  using namespace kwk::literals;
  using E = typename C::elem_t;

  // Cells hold their own flat index so the full-coverage readout is the sequence [0, size).
  std::vector<E> src;
  for(int i = 0; i < C::size; ++i)
  {
    if constexpr(C::product)
    {
      src.emplace_back(E {i, i * 100L});
    }
    else
    {
      src.push_back(static_cast<E>(i));
    }
  }

  auto t = kwk::table(
      kwk::source = src, kwk::of_shape = C::shp, kwk::storage_order = typename C::order {});

  if constexpr(C::product)
  {
    // Field view scan : the leaf value is the flat index (cells hold their own).
    auto f = kwk::get<0>(t);
    check_indexes_cover(
        f, [](auto const& c, auto... i) { return static_cast<std::size_t>(c[ i... ]); });

    // Parent scan pulling leaf 0 out of each record covers the same domain.
    check_indexes_cover(t,
                        [](auto const& c, auto... i)
                        { return static_cast<std::size_t>(kumi::get<0>(c[ i... ])); });
  }
  else
  {
    check_indexes_cover(
        t, [](auto const& c, auto... i) { return static_cast<std::size_t>(c[ i... ]); });
  }
};
