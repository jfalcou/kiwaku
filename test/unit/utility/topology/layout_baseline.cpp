//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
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

  // With `J == N` the run covers every leaf : the record size `R`.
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
  // TTS macro args with template argument lists are fully parenthesized.
  //==================================================================================================

  template<typename K> K make_record(std::size_t i) noexcept
  {
    return [ & ]<std::size_t... J>(std::index_sequence<J...>)
    {
      return kumi::tuple {static_cast<kumi::element_t<J, K>>(i * (J + 1))...};
    }(std::make_index_sequence<kumi::size_v<K>> {});
  }

  template<typename Sizes, mode M, std::size_t Count, bool IsBundle> void check(auto& v)
  {
    using topot             = std::remove_cvref_t<decltype(v->topology())>;
    constexpr std::size_t N = kumi::size_v<Sizes>;

    TTS_EQUAL(v->size(), static_cast<kwk::config::size_type>(Count));

    auto const*          base = v->storage().data();
    std::uintptr_t const b    = reinterpret_cast<std::uintptr_t>(base);
    auto const&          topo = v->topology();

    if constexpr(IsBundle)
    {
      if constexpr(M == mode::flat_soa)
        TTS_EQUAL(sizeof(topot), (std::size_t)sizeof(kwk::config::size_type) * N);
      else TTS_EQUAL(sizeof(topot), std::size_t {1});
    }
    else TTS_EQUAL(sizeof(topot), std::size_t {1});

    if constexpr(IsBundle)
    {
      (
          [ & ]<std::size_t... J>(std::index_sequence<J...>)
          {
            if constexpr(M == mode::flat_soa)
              ((TTS_EQUAL((topo.template offset<J>()),
                          ((std::size_t)flat_origin<Sizes, J>(Count)))),
               ...);
            else
              ((TTS_EQUAL((topo.template offset<J>()), ((std::size_t)aos_origin<Sizes, J>()))),
               ...);
          }(std::make_index_sequence<N> {}));
    }
    else
    {
      TTS_EQUAL(topo.offset(), std::size_t {0});
    }

    {
      using shp_t = std::remove_cvref_t<decltype(v->shape())>;
      if constexpr(M == mode::flat_soa)
      {
        TTS_EQUAL((kwk::__::region_bytes<Sizes, kwk::soa, shp_t>(
                      v->shape(), static_cast<std::size_t>(v->shape().size()))),
                  (std::size_t)flat_region<Sizes>(Count));
      }
      else
      {
        TTS_EQUAL((kwk::__::region_bytes<Sizes, kwk::aos, shp_t>(
                      v->shape(), static_cast<std::size_t>(v->shape().size()))),
                  (std::size_t)aos_region<Sizes>(Count));
      }
    }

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
  check<K, mode::flat_soa, 5, true>(v);
};

TTS_CASE("Baseline : flat SoA (char,double) 1D pins the aligned origin of a padded block")
{
  using K = kumi::tuple<char, double>;

  std::vector<K> src;
  for(std::size_t i = 0; i < 3; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::shape {3_c});

  // origins 0 / align_up(3·1, 8) = 8 ; region align_up(3,8) + 3·8 = 32
  check<K, mode::flat_soa, 3, true>(v);
};

TTS_CASE("Baseline : flat SoA (int,long,double) 2D is readout-driven, byte-identical to 1D")
{
  using K = kumi::tuple<int, long, double>;

  std::vector<K> src;
  for(std::size_t i = 0; i < 6; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::shape {2_c, 3_c});

  // origins 0 / 24 / 72 ; region 24 + 48 + 48 = 120 ; stored origins → 3·sizeof(size_type)
  check<K, mode::flat_soa, 6, true>(v);
};

//==================================================================================================
//==================================================================================================

TTS_CASE("Baseline : SoA (int,long) 2x2 grid of 2x2 tiles reads flat SoA over the whole domain")
{
  using K  = kumi::tuple<int, long>;

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 16; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origins 0 / 16·4 = 64 ; region align_up(64, 8) + 16·8 = 192 ; stored origins
  check<K, mode::flat_soa, 16, true>(v);
};

TTS_CASE("Baseline : SoA (float,double) 2x2x2x2 reads flat SoA over the whole domain")
{
  using K  = kumi::tuple<float, double>;

  auto shp = kwk::shape {
      2_c, kwk::shape {2_c, 2_c, 2_c}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 16; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origins 0 / 16·4 = 64 ; region align_up(64, 8) + 16·8 = 192
  check<K, mode::flat_soa, 16, true>(v);
};

TTS_CASE("Baseline : SoA (int,long,double) 2x3 grid of 2x3 tiles reads flat SoA over the domain")
{
  using K  = kumi::tuple<int, long, double>;

  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 3_c}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 36; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origins 0 / 36·4 = 144 / 144 + 36·8 = 432 ; region 432 + 36·8 = 720
  check<K, mode::flat_soa, 36, true>(v);
};

TTS_CASE("Baseline : SoA (int,long) nested single-element inner group reads flat SoA")
{
  using K            = kumi::tuple<int, long>;

  auto           shp = kwk::shape {3_c, kwk::shape {1_c}};
  std::vector<K> src;
  for(std::size_t i = 0; i < 3; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origins 0 / 3·4 = 16 ; region align_up(16, 8) + 3·8 = 48
  check<K, mode::flat_soa, 3, true>(v);
};

TTS_CASE("Baseline : SoA (char,double) 2x2 grid of 2x2 tiles reads flat SoA over the domain")
{
  using K  = kumi::tuple<char, double>;

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 16; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origins 0 / 16·1 = 16 ; region align_up(16, 8) + 16·8 = 144
  check<K, mode::flat_soa, 16, true>(v);
};

TTS_CASE("Baseline : SoA (char,int) 2x3 grid of 3-element tiles reads flat SoA over the domain")
{
  using K            = kumi::tuple<char, int>;

  auto           shp = kwk::shape {2_c, 3_c, kwk::shape {3_c}};
  std::vector<K> src;
  for(std::size_t i = 0; i < 18; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origins 0 / 18·1 = 18 → align_up(18, 4) = 20 ; region align_up(20, 4) + 18·4 = 96
  check<K, mode::flat_soa, 18, true>(v);
};

TTS_CASE("Baseline : SoA (char,double,char) 2x2 grid of 2-element tiles reads flat SoA")
{
  using K            = kumi::tuple<char, double, char>;

  auto           shp = kwk::shape {2_c, 2_c, kwk::shape {2_c}};
  std::vector<K> src;
  for(std::size_t i = 0; i < 8; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origins 0 / 8·1 = 8 / 8 + 8·8 = 72 ; region 72 + 8·1 = 80
  check<K, mode::flat_soa, 8, true>(v);
};

TTS_CASE("Baseline : SoA (int,long) 3-deep nested shape reads flat SoA over the whole domain")
{
  using K  = kumi::tuple<int, long>;

  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 2_c, kwk::shape {3_c, 2_c}}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 144; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp);

  // origins 0 / 144·4 = 576 ; region 576 + 144·8 = 1728
  check<K, mode::flat_soa, 144, true>(v);
};

//==================================================================================================
//==================================================================================================

TTS_CASE("Baseline : AoS (int,long,double) 2D pins the in-record prefixes and record pitch")
{
  using K = kumi::tuple<int, long, double>;

  std::vector<K> src;
  for(std::size_t i = 0; i < 6; ++i) src.push_back(make_record<K>(i));
  auto v =
      kwk::table(kwk::source = src, kwk::shape {2_c, 3_c}, kwk::storage_order = kwk::order::aos);

  // R = 24, origins 0 / 8 / 16 ; region 6 · 24 = 144 ; static → 1
  check<K, mode::aos, 6, true>(v);
};

TTS_CASE("Baseline : AoS (char,double,int16_t) 1D pins a padded record")
{
  using K = kumi::tuple<char, double, std::int16_t>;

  std::vector<K> src;
  for(std::size_t i = 0; i < 3; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::shape {3_c}, kwk::storage_order = kwk::order::aos);

  // R = align_up(18, 8) = 24, origins 0 / 8 / 16 ; region 3 · 24 = 72
  check<K, mode::aos, 3, true>(v);
};

TTS_CASE("Baseline : AoS (int,long,double) over a tiled shape keeps the flat record layout")
{
  using K  = kumi::tuple<int, long, double>;

  auto shp = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 3_c}
  };
  std::vector<K> src;
  for(std::size_t i = 0; i < 36; ++i) src.push_back(make_record<K>(i));
  auto v = kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::order::aos);

  // unscaled in-record origins 0 / 8 / 16 ; region 36 · 24 = 864
  check<K, mode::aos, 36, true>(v);
};

//==================================================================================================
//==================================================================================================

TTS_CASE("Baseline : scalar table (double) flat 1D is a contiguous walk at origin 0")
{
  std::vector<double> src;
  for(std::size_t i = 0; i < 5; ++i) src.push_back((double)i);
  auto v = kwk::table(kwk::source = src, kwk::shape {5_c});

  // region 5 · 8 = 40 ; bare fiber → 1
  check<kumi::tuple<double>, mode::flat_soa, 5, false>(v);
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
  check<kumi::tuple<double>, mode::flat_soa, 8, false>(v);
};
