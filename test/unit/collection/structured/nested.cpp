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
#include <vector>
#include <array>

namespace
{
  struct alignas(16) point
  {
    float x, y, z;
  };

  template<std::size_t I> constexpr auto& get(point& p) noexcept
  {
    if constexpr(I == 0) return p.x;
    else if constexpr(I == 1) return p.y;
    else return p.z;
  }

  template<std::size_t I> constexpr auto const& get(point const& p) noexcept
  {
    if constexpr(I == 0) return p.x;
    else if constexpr(I == 1) return p.y;
    else return p.z;
  }
}

template<> struct std::tuple_size<point> : std::integral_constant<std::size_t, 3>
{
};

template<std::size_t I> struct std::tuple_element<I, point>
{
  using type = float;
};

//==================================================================================================
// A nested product kind is *flattened* to its scalar leaves : the owning region holds one SoA fiber
// per leaf, and accessing an element returns a proxy that mirrors the kind's nesting. These tests
//==================================================================================================
TTS_CASE("Nested tuple kind : flattened SoA, one fiber per leaf")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<kumi::tuple<float, double>, int>; // leaves : float, double, int

  std::vector<K> aos = {
      kumi::tuple {kumi::tuple {1.f, 10.}, 100},
      kumi::tuple {kumi::tuple {2.f, 20.}, 200},
      kumi::tuple {kumi::tuple {3.f, 30.}, 300},
      kumi::tuple {kumi::tuple {4.f, 40.}, 400}
  };

  // AoS -> SoA. The transpose runs over flattened leaves: the owning region has 3 fibers.
  auto v = kwk::table(kwk::source = aos, kwk::as<K>());

  TTS_EQUAL(v->size(), 4);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));

  // Per-leaf fiber views : get<I> indexes the flattened leaf space.
  auto fx = kwk::get<0>(v); // float leaf
  auto fy = kwk::get<1>(v); // double leaf
  auto fi = kwk::get<2>(v); // int leaf
  TTS_EQUAL(fx->kind(), (kwk::as<float>()));
  TTS_EQUAL(fy->kind(), (kwk::as<double>()));
  TTS_EQUAL(fi->kind(), (kwk::as<int>()));

  for(std::size_t k = 0; k < aos.size(); ++k)
  {
    TTS_EQUAL(fx[ k ], kumi::get<0>(kumi::get<0>(aos[ k ])));
    TTS_EQUAL(fy[ k ], kumi::get<1>(kumi::get<0>(aos[ k ])));
    TTS_EQUAL(fi[ k ], kumi::get<1>(aos[ k ]));
  }
};

TTS_CASE("Nested tuple kind : proxy mirrors the nesting, is unpackable and writable-through")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<kumi::tuple<float, double>, int>;

  std::vector<K> aos = {
      kumi::tuple {kumi::tuple {1.f, 10.}, 100},
      kumi::tuple {kumi::tuple {2.f, 20.}, 200},
      kumi::tuple {kumi::tuple {3.f, 30.}, 300},
      kumi::tuple {kumi::tuple {4.f, 40.}, 400}
  };

  auto v   = kwk::table(kwk::source = aos, kwk::as<K>());

  // The returned proxy is a tuple nested to mirror the kind : tuple< tuple<float&,double&>, int& >.
  auto rec = v[ 1 ];
  TTS_TYPE_IS(std::remove_cvref_t<decltype(rec)>,
              (kumi::tuple<kumi::tuple<float&, double&>, int&>));
  TTS_EQUAL(kumi::get<0>(kumi::get<0>(rec)), 2.f);
  TTS_EQUAL(kumi::get<1>(kumi::get<0>(rec)), 20.);
  TTS_EQUAL(kumi::get<1>(rec), 200);

  // Structured binding drills through the nesting : top level then the inner group.
  auto [ group, iv ] = v[ 0 ];
  auto [ x, y ]      = group;
  TTS_EQUAL(x, 1.f);
  TTS_EQUAL(y, 10.);
  TTS_EQUAL(iv, 100);

  // Write-through through the nested proxy reaches the blob.
  x  = 55.f;
  y  = 66.;
  iv = 77;
  TTS_EQUAL(kwk::get<0>(v)[ 0 ], 55.f);
  TTS_EQUAL(kwk::get<1>(v)[ 0 ], 66.);
  TTS_EQUAL(kwk::get<2>(v)[ 0 ], 77);

  // Direct nested write on a fresh element.
  auto p                        = v[ 2 ];
  kumi::get<1>(kumi::get<0>(p)) = 99.f;
  TTS_EQUAL(kwk::get<1>(v)[ 2 ], 99.f);
};

TTS_CASE("Nested tuple kind : per-leaf write-through is isolated across fibers")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<kumi::tuple<float, double>, int>;

  std::vector<K> aos = {
      kumi::tuple {kumi::tuple {1.f, 10.}, 100},
      kumi::tuple {kumi::tuple {2.f, 20.}, 200},
      kumi::tuple {kumi::tuple {3.f, 30.}, 300}
  };
  auto v              = kwk::table(kwk::source = aos, kwk::as<K>());

  kwk::get<1>(v)[ 2 ] = 999.; // double leaf only
  kwk::get<2>(v)[ 1 ] = 888;  // int leaf only
  TTS_EQUAL(kwk::get<0>(v)[ 2 ], 3.f);
  TTS_EQUAL(kwk::get<1>(v)[ 2 ], 999.);
  TTS_EQUAL(kwk::get<2>(v)[ 1 ], 888);
  TTS_EQUAL(kwk::get<2>(v)[ 0 ], 100);
};

TTS_CASE("Nested tuple kind : const storage is read-only through the proxy")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<kumi::tuple<float, double>, int>;

  std::vector<K> aos = {
      kumi::tuple {kumi::tuple {1.f, 10.}, 100},
       kumi::tuple {kumi::tuple {2.f, 20.}, 200}
  };
  auto        v  = kwk::table(kwk::source = aos, kwk::as<K>());

  auto const& cv = v;
  auto        cr = cv[ 1 ];
  TTS_EQUAL(kumi::get<0>(kumi::get<0>(cr)), 2.f);
  TTS_EQUAL(kumi::get<1>(cr), 200);
  TTS_TYPE_IS(std::remove_cvref_t<decltype(cr)>,
              (kumi::tuple<kumi::tuple<float const&, double const&>, int const&>));
};

TTS_CASE("Nested tuple kind : slicing re-bases every leaf fiber")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<kumi::tuple<float, double>, int>;

  std::vector<K> aos = {
      kumi::tuple {kumi::tuple {1.f, 10.}, 100},
      kumi::tuple {kumi::tuple {2.f, 20.}, 200},
      kumi::tuple {kumi::tuple {3.f, 30.}, 300},
      kumi::tuple {kumi::tuple {4.f, 40.}, 400}
  };
  auto v = kwk::table(kwk::source = aos, kwk::as<K>());

  auto s = v[ kwk::slicer {2, 4, 1} ];
  TTS_EQUAL(s->size(), 2);
  TTS_EQUAL(kwk::get<0>(s)[ 0 ], 3.f);
  TTS_EQUAL(kwk::get<1>(s)[ 1 ], 40.);
  TTS_EQUAL(kwk::get<2>(s)[ 1 ], 400);
};

TTS_CASE("Nested product kind : kind is inferred from the source (no as<K> tag required)")
{
  using K            = kumi::tuple<kumi::tuple<float, double>, int>; // leaves : float, double, int

  // AoS source : the record type is the vector's element type — read off the source, no `as<K>`.
  std::vector<K> aos = {
      kumi::tuple {kumi::tuple {1.f, 10.}, 100},
       kumi::tuple {kumi::tuple {2.f, 20.}, 200}
  };
  auto v = kwk::table(kwk::source = aos);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));
  TTS_EQUAL(v->size(), 2);
  TTS_EQUAL(kwk::get<0>(v)[ 1 ], 2.f);
  TTS_EQUAL(kwk::get<1>(v)[ 1 ], 20.);
  TTS_EQUAL(kwk::get<2>(v)[ 1 ], 200);

  // SoA source : a tuple of per-leaf pointers. Its element type (the product kind) is inspected
  // directly, so again no `as<K>` is required. Three pointers infer the flat 3-leaf kind.
  using KS                 = kumi::tuple<float, double, int>;
  std::array<float, 2>  af = {3.f, 4.f};
  std::array<double, 2> ad = {30., 40.};
  std::array<int, 2>    ai = {300, 400};
  auto w = kwk::table(kwk::source = kumi::tuple {af.data(), ad.data(), ai.data()}, kwk::shape {2u});
  TTS_EQUAL(w->kind(), (kwk::as<KS>()));
  TTS_EQUAL(kwk::get<0>(w)[ 0 ], 3.f);
  TTS_EQUAL(kwk::get<1>(w)[ 1 ], 40.);
  TTS_EQUAL(kwk::get<2>(w)[ 0 ], 300);
};

TTS_CASE("Nested product kind : per-leaf fiber-bundle source populates the fresh region")
{
  using namespace kwk::literals;
  using K                  = kumi::tuple<kumi::tuple<float, double>, int>; // 3 leaves, 2 top fields

  // A per-LEAF pointer product : one pointer per flattened leaf, not per top-level field — a
  // nested kind has more leaves than fields, so the bundle fetches three, not two.
  std::array<float, 4>  af = {1.f, 2.f, 3.f, 4.f};
  std::array<double, 4> ad = {10., 20., 30., 40.};
  std::array<int, 4>    ai = {100, 200, 300, 400};

  auto                  m  = kwk::table(kwk::source = kumi::tuple {af.data(), ad.data(), ai.data()},
                                        kwk::shape {2_c, 2_c},
                                        kwk::as<K>());
  TTS_EQUAL(m->size(), 4);
  TTS_EQUAL((kwk::get<0>(m)[ 1, 1 ]), 4.f);
  TTS_EQUAL((kwk::get<1>(m)[ 0, 1 ]), 20.);
  TTS_EQUAL((kwk::get<2>(m)[ 1, 0 ]), 300);

  // A gapped free embedding scatters the canonical walk to the strided slots (record 2 lands at
  // slot 3, record 3 at slot 4) through the initialize+copy arm, not the memcpy.
  auto g = kwk::table(kwk::source = kumi::tuple {af.data(), ad.data(), ai.data()},
                      kwk::shape {2_c, 2_c},
                      kwk::as<K>(),
                      kwk::of_stride = kwk::stride {3_c, 1_c});
  TTS_EQUAL((kwk::get<0>(g)[ 1, 0 ]), 3.f);
  TTS_EQUAL((kwk::get<1>(g)[ 1, 0 ]), 30.);
  TTS_EQUAL((kwk::get<1>(g)[ 0, 1 ]), 20.);
  TTS_EQUAL((kwk::get<2>(g)[ 1, 1 ]), 400);
};

TTS_CASE("Nested product kind : an AoS view over an array of records reads and writes its fields")
{
  using namespace kwk::literals;
  using K              = kumi::tuple<kumi::tuple<double, char>, char>;

  std::array<K, 3> aos = {
      kumi::tuple { kumi::tuple {0., 'a'}, 'p'},
      kumi::tuple {kumi::tuple {1.5, 'b'}, 'q'},
      kumi::tuple { kumi::tuple {3., 'c'}, 'r'}
  };

  auto v = kwk::view(kwk::source        = aos.data(),
                     kwk::of_shape      = kwk::shape {3_c},
                     kwk::storage_order = kwk::order::aos);
  for(int i = 0; i < 3; ++i)
  {
    auto const [ in, e ] = v[ i ];
    TTS_EQUAL(kumi::get<0>(in), i * 1.5);
    TTS_EQUAL(kumi::get<1>(in), static_cast<char>('a' + i));
    TTS_EQUAL(e, static_cast<char>('p' + i));
    TTS_EQUAL((kwk::get<2>(v)[ i ]), static_cast<char>('p' + i));
  }

  kumi::get<1>(v[ 1 ]) = 'z';
  TTS_EQUAL(kumi::get<1>(aos[ 1 ]), 'z');
  TTS_EQUAL(kumi::get<0>(kumi::get<0>(aos[ 1 ])), 1.5);
};

TTS_CASE("Nested product kind : an AoS view steps over the padding of an over-aligned structure")
{
  using namespace kwk::literals;
  std::array<point, 2> points {
      point {1.f, 2.f, 3.f},
       point {4.f, 5.f, 6.f}
  };
  auto v                 = kwk::view(kwk::source        = points.data(),
                                     kwk::of_shape      = kwk::shape {2_c},
                                     kwk::storage_order = kwk::order::aos);

  auto const [ x, y, z ] = v[ 1 ];
  TTS_EQUAL(x, 4.f);
  TTS_EQUAL(y, 5.f);
  TTS_EQUAL(z, 6.f);
};

TTS_CASE("Nested product kind : an AoS view over records with an empty member")
{
  using namespace kwk::literals;
  using K              = kumi::tuple<kumi::tuple<>, int, char>;

  std::array<K, 2> aos = {
      kumi::tuple {kumi::tuple {}, 10, 'a'},
       kumi::tuple {kumi::tuple {}, 20, 'b'}
  };
  auto v = kwk::view(kwk::source        = aos.data(),
                     kwk::of_shape      = kwk::shape {2_c},
                     kwk::storage_order = kwk::order::aos);

  TTS_EQUAL(kumi::get<1>(v[ 1 ]), 20);
  TTS_EQUAL(kumi::get<2>(v[ 1 ]), 'b');
};
