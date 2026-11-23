//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
// The topology layout baseline net.
//
// A brute-force, independently-argued byte reference for every per-leaf address the topology
// machinery can produce, pinned BEFORE the topology redesign (per-fiber carried byte strides +
// one dot-product read + general tree generation) so each step of it can be proven byte-identical
// against numbers that do not derive from the code under test.
//
// The reference below is plain explicit arithmetic over (leaf sizes, leaf alignments, inner-block
// length, element count), written without any of the topology's geometry machinery:
//
//   flat SoA : one region per leaf, back-to-back, each leaf block aligned to its leaf
//              origin_J  = the aligned running sum of the preceding count·size blocks
//              addr_J(i) = origin_J + i · size_J
//              region    = the aligned footprint of the count-element runs (the running sum
//              rounded up to the leaves' largest alignment — over-allocated, not packed)
//   tiled SoA : one naturally-aligned inner block of W elements; each leaf sits at its ALIGNED
//               intra-block offset (the aligned prefix of a W-element group), the blocks lay
//               back-to-back at the block pitch P (the aligned footprint of a W-element group)
//              origin_J  = the aligned prefix of the preceding leaves' W·size blocks (k = W)
//              addr_J(i) = origin_J + (i / W) · P + (i % W) · size_J
//              region    = (count / W) · P
//   AoS      : count back-to-back naturally-aligned records — the same over a tiled shape, where
//              a tile is just a block of the shared index domain (record i sits at i · R)
//              origin_J  = the leaf's in-record offset (offsetof-style aligned running sum)
//              addr_J(i) = i · R + origin_J
//              region    = count · R
//
// A scalar (single-leaf) space is the degenerate case of all three : one contiguous
// count · size walk at origin 0, whatever the shape.
//
// Every case checks, over the WHOLE flat index domain [0, count) :
//   + each leaf's resolved byte address (the pointer the topology's own read returns, against the
//     blob base) vs the reference — and the VALUE stored at that byte vs the source's own value,
//     so both the read address and the population write are pinned;
//   + the stored fiber origin (`topology().offset<J>()`) vs the reference origin;
//   + `region_bytes(count)` vs the reference region span;
//   + the BUILT TOPOLOGY TYPE size — a static origin (tiled / AoS) is absorbed into the fiber
//     type (one byte per fiber), a flat-SoA origin depends on the runtime count and is stored
//     (one size_t per fiber), a bare scalar fiber EBOs to one byte.
//
// Index domain : the topology read takes the flat element index (the inner product of the
// position with the collection's element stride), so one loop over [0, count) covers every cell
// whatever the shape's dimensionality and readout (C for SoA, Fortran for AoS over the flat
// axes). Tiling only changes how that flat index decomposes — never its range.
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <kumi/tuple.hpp>
#include <array>
#include <cstddef>
#include <cstdint>
#include <utility>
#include <vector>

namespace
{
  using namespace kwk::literals;

  //==================================================================================================
  // Brute-force layout reference : explicit byte arithmetic, independent of the topology machinery.
  //==================================================================================================

  enum class mode
  {
    flat_soa,
    tiled_soa,
    aos
  };

  // Round `n` up to a multiple of `a` (division form : correct for any `a`, not only powers of
  // two — the reference argues the layout, not the implementation's trick).
  constexpr std::size_t align_up(std::size_t n, std::size_t a) noexcept
  {
    return (n + a - 1) / a * a;
  }

  // The (size, alignment) of every leaf of `Sizes`, as plain values — the reference's input.
  template<typename Sizes> constexpr auto leaf_geoms() noexcept
  {
    return []<std::size_t... J>(std::index_sequence<J...>)
    {
      return std::array<std::pair<std::size_t, std::size_t>, sizeof...(J)> {
          std::pair {sizeof(kumi::element_t<J, Sizes>), alignof(kumi::element_t<J, Sizes>)}
           ...
      };
    }(std::make_index_sequence<kumi::size_v<Sizes>> {});
  }

  // The largest leaf alignment.
  template<typename Sizes> constexpr std::size_t max_align() noexcept
  {
    std::size_t m = 1;
    for(auto const& g: leaf_geoms<Sizes>()) m = (m > g.second ? m : g.second);
    return m;
  }

  // The aligned running end after `k`-element blocks of the leaves before `J`, aligned before
  // each leaf (the record-layout running sum, offsetof-style).
  template<typename Sizes, std::size_t J> constexpr std::size_t aligned_run(std::size_t k) noexcept
  {
    auto const  geoms = leaf_geoms<Sizes>();
    std::size_t end   = 0;
    for(std::size_t j = 0; j < J; ++j)
      end = align_up(end, geoms[ j ].second) + k * geoms[ j ].first;
    return end;
  }

  // Byte offset of leaf `J` inside a naturally-aligned record holding `k` elements of every leaf.
  // With `J == N` the run covers every leaf and the result is the record size `R` (rounded to the
  // leaves' largest alignment).
  template<typename Sizes, std::size_t J>
  constexpr std::size_t aligned_prefix(std::size_t k) noexcept
  {
    constexpr std::size_t N   = kumi::size_v<Sizes>;
    std::size_t const     end = aligned_run<Sizes, J>(k);
    if constexpr(J < N) return align_up(end, alignof(kumi::element_t<J, Sizes>));
    else return align_up(end, max_align<Sizes>());
  }

  //---- flat SoA : per-leaf aligned blocks
  //----------------------------------------------------------
  template<typename Sizes, std::size_t J>
  constexpr std::size_t flat_origin(std::size_t count) noexcept
  {
    return aligned_prefix<Sizes, J>(count);
  }

  template<typename Sizes, std::size_t J>
  constexpr std::size_t flat_address(std::size_t count, std::size_t i) noexcept
  {
    return flat_origin<Sizes, J>(count) + i * sizeof(kumi::element_t<J, Sizes>);
  }

  template<typename Sizes> constexpr std::size_t flat_region(std::size_t count) noexcept
  {
    return aligned_prefix<Sizes, kumi::size_v<Sizes>>(count);
  }

  //---- tiled SoA : one naturally-aligned inner block of W elements, blocks back-to-back
  //----------------------------------------------------------
  // The leaf's ALIGNED intra-block origin (the aligned prefix of a W-element group), the block
  // pitch P (the aligned footprint of a W-element group), and the address / region that follow.
  template<std::size_t W, typename Sizes, std::size_t J>
  constexpr std::size_t tiled_origin() noexcept
  {
    return aligned_prefix<Sizes, J>(W);
  }

  template<std::size_t W, typename Sizes, std::size_t J>
  constexpr std::size_t tiled_address(std::size_t i) noexcept
  {
    constexpr std::size_t N = kumi::size_v<Sizes>;
    return tiled_origin<W, Sizes, J>() + (i / W) * aligned_prefix<Sizes, N>(W) +
           (i % W) * sizeof(kumi::element_t<J, Sizes>);
  }

  template<std::size_t W, typename Sizes>
  constexpr std::size_t tiled_region(std::size_t count) noexcept
  {
    constexpr std::size_t N = kumi::size_v<Sizes>;
    return (count / W) * aligned_prefix<Sizes, N>(W);
  }

  //---- AoS : back-to-back naturally-aligned records
  //--------------------------------------------------
  template<typename Sizes, std::size_t J> constexpr std::size_t aos_origin() noexcept
  {
    return aligned_prefix<Sizes, J>(1);
  }

  template<typename Sizes, std::size_t J> constexpr std::size_t aos_address(std::size_t i) noexcept
  {
    constexpr std::size_t N = kumi::size_v<Sizes>;
    return i * aligned_prefix<Sizes, N>(1) + aos_origin<Sizes, J>();
  }

  template<typename Sizes> constexpr std::size_t aos_region(std::size_t count) noexcept
  {
    return count * aligned_prefix<Sizes, kumi::size_v<Sizes>>(1);
  }

  //==================================================================================================
  // The harness : one table in, every per-leaf byte out, checked against the reference over the
  // whole flat index domain. The table exists only to carry a BUILT topology over its own storage.
  //
  // Every TTS macro argument carrying a template argument list is fully parenthesized : the
  // preprocessor does not see `<,>` as grouping, so an unparenthesized one splits the arguments.
  //==================================================================================================

  // The source record of flat element `i` : leaf `J` holds `i · (J + 1)` — distinct per leaf, so
  // a swapped leaf or a mis-aimed write shows up in the value check at the reference address.
  template<typename K> K make_record(std::size_t i) noexcept
  {
    return [ & ]<std::size_t... J>(std::index_sequence<J...>)
    {
      return kumi::tuple {static_cast<kumi::element_t<J, K>>(i * (J + 1))...};
    }(std::make_index_sequence<kumi::size_v<K>> {});
  }

  template<typename Sizes, mode M, std::size_t W, std::size_t Count, bool IsBundle>
  void check(auto& v)
  {
    using topot             = std::remove_cvref_t<decltype(v->topology())>;
    constexpr std::size_t N = kumi::size_v<Sizes>;

    TTS_EQUAL(v->size(), Count);

    auto const*          base = v->storage().data();
    std::uintptr_t const b    = reinterpret_cast<std::uintptr_t>(base);
    auto const&          topo = v->topology();

    // Built topology size : the bundle itself stores nothing — one EBO fiber base per leaf — so a
    // static-origin bundle (tiled / AoS, origins absorbed into the fiber types) and a bare scalar
    // fiber are one byte, and a flat-SoA bundle (its origins stored at runtime) is exactly one
    // size_type per fiber. These pins keep the redesign from ever adding stored state.
    if constexpr(IsBundle)
    {
      if constexpr(M == mode::flat_soa)
        TTS_EQUAL(sizeof(topot), (std::size_t)sizeof(kwk::config::size_type) * N);
      else TTS_EQUAL(sizeof(topot), std::size_t {1});
    }
    else TTS_EQUAL(sizeof(topot), std::size_t {1});

    // The stored fiber origin (element 0 IS the origin, so the address loop pins it too — this
    // pins the fiber's own stored form directly).
    if constexpr(IsBundle)
    {
      (
          [ & ]<std::size_t... J>(std::index_sequence<J...>)
          {
            if constexpr(M == mode::flat_soa)
              ((TTS_EQUAL((topo.template offset<J>()),
                          ((std::size_t)flat_origin<Sizes, J>(Count)))),
               ...);
            else if constexpr(M == mode::tiled_soa)
              ((TTS_EQUAL((topo.template offset<J>()), ((std::size_t)tiled_origin<W, Sizes, J>()))),
               ...);
            else
              ((TTS_EQUAL((topo.template offset<J>()), ((std::size_t)aos_origin<Sizes, J>()))),
               ...);
          }(std::make_index_sequence<N> {}));
    }
    else
    {
      TTS_EQUAL(topo.offset(), std::size_t {0});
      TTS_EQUAL(topo.byte_stride(), ((std::size_t)sizeof(kumi::element_t<0, Sizes>)));
    }

    // The region span : the space's `region_bytes` sizing fact, over its axes and its shape —
    // the aligned field blocks for a flat SoA region, the record / block walk for everything else,
    // the plain contiguous walk for a single-leaf kind.
    {
      using axt   = std::remove_cvref_t<decltype(v->axes())>;
      using shp_t = std::remove_cvref_t<decltype(v->shape())>;
      if constexpr(M == mode::flat_soa)
        TTS_EQUAL((axt::template region_bytes<shp_t>(Count)),
                  (std::size_t)flat_region<Sizes>(Count));
      else if constexpr(M == mode::tiled_soa)
        TTS_EQUAL((axt::template region_bytes<shp_t>(Count)),
                  ((std::size_t)tiled_region<W, Sizes>(Count)));
      else
        TTS_EQUAL((axt::template region_bytes<shp_t>(Count)),
                  (std::size_t)aos_region<Sizes>(Count));
    }

    // Every flat index, every leaf : the resolved byte address AND the value stored at it.
    for(std::size_t i = 0; i < Count; ++i)
    {
      auto const& r = topo(base, i, v->axes(), v->shape());
      if constexpr(IsBundle)
      {
        (
            [ & ]<std::size_t... J>(std::index_sequence<J...>)
            {
              if constexpr(M == mode::flat_soa)
                ((TTS_EQUAL(((std::size_t)(reinterpret_cast<std::uintptr_t>(&kumi::get<J>(r)) - b)),
                            ((std::size_t)flat_address<Sizes, J>(Count, i)))),
                 ...);
              else if constexpr(M == mode::tiled_soa)
                ((TTS_EQUAL(((std::size_t)(reinterpret_cast<std::uintptr_t>(&kumi::get<J>(r)) - b)),
                            ((std::size_t)tiled_address<W, Sizes, J>(i)))),
                 ...);
              else
                ((TTS_EQUAL(((std::size_t)(reinterpret_cast<std::uintptr_t>(&kumi::get<J>(r)) - b)),
                            ((std::size_t)aos_address<Sizes, J>(i)))),
                 ...);
              ((TTS_EQUAL((kumi::get<J>(r)), ((kumi::element_t<J, Sizes>)(i * (J + 1))))), ...);
            }(std::make_index_sequence<N> {}));
      }
      else
      {
        if constexpr(M == mode::flat_soa)
          TTS_EQUAL(((std::size_t)(reinterpret_cast<std::uintptr_t>(&r) - b)),
                    ((std::size_t)flat_address<Sizes, 0>(Count, i)));
        else if constexpr(M == mode::tiled_soa)
          TTS_EQUAL(((std::size_t)(reinterpret_cast<std::uintptr_t>(&r) - b)),
                    ((std::size_t)tiled_address<W, Sizes, 0>(i)));
        else
          TTS_EQUAL(((std::size_t)(reinterpret_cast<std::uintptr_t>(&r) - b)),
                    ((std::size_t)aos_address<Sizes, 0>(i)));
        TTS_EQUAL((r), ((kumi::element_t<0, Sizes>)(i)));
      }
    }
  }
} // namespace

//==================================================================================================
// Flat SoA : one aligned region per leaf, back-to-back.
//==================================================================================================

TTS_CASE("Baseline : flat SoA (float,double) 1D pins aligned origins, addresses, region, sizeof")
{
  using K = kumi::tuple<float, double>;

  std::vector<K> src;
  for(std::size_t i = 0; i < 5; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::shape {5_c});

  // origins 0 / align_up(5·4, 8) = 24 ; region align_up(20,8) + 5·8 = 64 ; stored origins
  check<K, mode::flat_soa, 0, 5, true>(v);
};

TTS_CASE("Baseline : flat SoA (char,double) 1D pins the aligned origin of a padded block")
{
  using K = kumi::tuple<char, double>;

  std::vector<K> src;
  for(std::size_t i = 0; i < 3; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::shape {3_c});

  // origins 0 / align_up(3·1, 8) = 8 ; region align_up(3,8) + 3·8 = 32
  check<K, mode::flat_soa, 0, 3, true>(v);
};

TTS_CASE("Baseline : flat SoA (int,long,double) 2D is readout-driven, byte-identical to 1D")
{
  using K = kumi::tuple<int, long, double>;

  std::vector<K> src;
  for(std::size_t i = 0; i < 6; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c});

  // origins 0 / 24 / 72 ; region 24 + 48 + 48 = 120 ; stored origins → 3·sizeof(size_type)
  check<K, mode::flat_soa, 0, 6, true>(v);
};

//==================================================================================================
// Tiled SoA : one naturally-aligned inner block of W elements per leaf group, blocks back-to-back
// at the aligned block pitch. Aligned kinds (leaf sizes dividing the max alignment) keep the
// packed numbers (P == W·Σ); unaligned mixes pin the aligned intra-block origins and pitch.
// (The multi-group → multi-level generalization lands in a later feature with new baseline
// numbers.)
//==================================================================================================

TTS_CASE("Baseline : tiled SoA (int,long) 2x2 grid of 2x2 tiles (W=4)")
{
  using K  = kumi::tuple<int, long>;

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 16; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origin_1 = 4 · sizeof(int) = 16 ; tile 4 · 12 = 48 ; region 16 · 12 = 192 ; static → 1
  check<K, mode::tiled_soa, 4, 16, true>(v);
};

TTS_CASE("Baseline : tiled SoA (float,double) 2x2x2x2 (W=8)")
{
  using K  = kumi::tuple<float, double>;

  auto shp = kwk::shape {
      2_c, kwk::shape {2_c, 2_c, 2_c}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 16; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origin_1 = 8 · 4 = 32 ; tile 8 · 12 = 96 ; region 16 · 12 = 192
  check<K, mode::tiled_soa, 8, 16, true>(v);
};

TTS_CASE("Baseline : tiled SoA (int,long,double) 2x3 grid of 2x3 tiles (W=6)")
{
  using K  = kumi::tuple<int, long, double>;

  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 3_c}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 36; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origins 0 / 24 / 72 ; tile 6 · 20 = 120 ; region 36 · 20 = 720
  check<K, mode::tiled_soa, 6, 36, true>(v);
};

TTS_CASE("Baseline : tiled SoA (int,long) degenerate W=1 block is a naturally-aligned record")
{
  using K            = kumi::tuple<int, long>;

  auto           shp = kwk::shape {3_c, kwk::shape {1_c}};
  std::vector<K> src;
  for(std::size_t i = 0; i < 3; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origin_1 = align_up(1·4, 8) = 8 ; pitch align_up(8 + 1·8, 8) = 16 ; region 3 · 16 = 48
  check<K, mode::tiled_soa, 1, 3, true>(v);
};

TTS_CASE(
    "Baseline : tiled SoA (char,double) 2x2 grid of 2x2 tiles pins the aligned intra-block rule")
{
  using K  = kumi::tuple<char, double>;

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 16; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origin_1 = align_up(4·1, 8) = 8 ; pitch align_up(8 + 4·8, 8) = 40 ; region (16/4) · 40 = 160
  check<K, mode::tiled_soa, 4, 16, true>(v);
};

TTS_CASE("Baseline : tiled SoA (char,int) 2x3 grid of 3-element tiles pins a mid-block alignment")
{
  using K            = kumi::tuple<char, int>;

  auto           shp = kwk::shape {2_c, 3_c, kwk::shape {3_c}};
  std::vector<K> src;
  for(std::size_t i = 0; i < 18; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origin_1 = align_up(3·1, 4) = 4 ; pitch align_up(4 + 3·4, 4) = 16 ; region (18/3) · 16 = 96
  check<K, mode::tiled_soa, 3, 18, true>(v);
};

TTS_CASE("Baseline : tiled SoA (char,double,char) 2x2 grid of 2-element tiles pins a 3-leaf block")
{
  using K            = kumi::tuple<char, double, char>;

  auto           shp = kwk::shape {2_c, 2_c, kwk::shape {2_c}};
  std::vector<K> src;
  for(std::size_t i = 0; i < 8; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origins 0 / 8 / 24 ; pitch align_up(24 + 2·1, 8) = 32 ; region (8/2) · 32 = 128
  check<K, mode::tiled_soa, 2, 8, true>(v);
};

TTS_CASE("Baseline : tiled SoA (int,long) 3-deep shape is ONE 24-element inner block (W=24)")
{
  using K  = kumi::tuple<int, long>;

  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 2_c, kwk::shape {3_c, 2_c}}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 144; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origin_1 = 24 · sizeof(int) = 96 ; tile 24 · 12 = 288 ; region 144 · 12 = 1728
  check<K, mode::tiled_soa, 24, 144, true>(v);
};

//==================================================================================================
// AoS : back-to-back interleaved records — flat and over a tiled shape (identical bytes, the
// tile is a block of the shared Fortran readout).
//==================================================================================================

TTS_CASE("Baseline : AoS (int,long,double) 2D pins the in-record prefixes and record pitch")
{
  using K = kumi::tuple<int, long, double>;

  std::vector<K> src;
  for(std::size_t i = 0; i < 6; ++i) src.push_back(make_record<K>(i));
  auto v =
      kwk::table(kwk::source = src, kwk::shape {2_c, 3_c}, kwk::storage_order = kwk::aos_order);

  // R = 24, origins 0 / 8 / 16 ; region 6 · 24 = 144 ; static → 1
  check<K, mode::aos, 0, 6, true>(v);
};

TTS_CASE("Baseline : AoS (char,double,int16_t) 1D pins a padded record")
{
  using K = kumi::tuple<char, double, std::int16_t>;

  std::vector<K> src;
  for(std::size_t i = 0; i < 3; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::shape {3_c}, kwk::storage_order = kwk::aos_order);

  // R = align_up(18, 8) = 24, origins 0 / 8 / 16 ; region 3 · 24 = 72
  check<K, mode::aos, 0, 3, true>(v);
};

TTS_CASE("Baseline : AoS (int,long,double) over a tiled shape keeps the flat record layout")
{
  using K  = kumi::tuple<int, long, double>;

  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 3_c}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 36; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);

  // unscaled in-record origins 0 / 8 / 16 ; region 36 · 24 = 864
  check<K, mode::aos, 0, 36, true>(v);
};

//==================================================================================================
// Scalar : one contiguous count·size walk at origin 0 — flat and tiled shapes alike.
//==================================================================================================

TTS_CASE("Baseline : scalar table (double) flat 1D is a contiguous walk at origin 0")
{
  std::vector<double> src;
  for(std::size_t i = 0; i < 5; ++i) src.push_back((double)i);
  auto v = kwk::table(kwk::source = src, kwk::shape {5_c});

  // region 5 · 8 = 40 ; bare fiber → 1
  check<kumi::tuple<double>, mode::flat_soa, 0, 5, false>(v);
};

TTS_CASE("Baseline : scalar table (double) tiled shape stays a contiguous walk")
{
  std::vector<double> src;
  for(std::size_t i = 0; i < 8; ++i) src.push_back((double)i);
  auto v = kwk::table(kwk::source = src,
                      kwk::shape {
                          2_c, kwk::shape {2_c, 2_c}
  });

  // region 8 · 8 = 64
  check<kumi::tuple<double>, mode::tiled_soa, 4, 8, false>(v);
};
