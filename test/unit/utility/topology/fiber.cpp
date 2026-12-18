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
#include <kumi/product_types/record.hpp>

//==================================================================================================
// The fiber : topology of a scalar space, kind + offset dimension.
//==================================================================================================

TTS_CASE("Fiber : the offset comes in static (EBO) and dynamic (stored) forms")
{
  using namespace kwk;

  using fully_static = fiber<float, 24u>;
  TTS_CONSTEXPR_EQUAL(fully_static {}.offset(), std::size_t {24});
  TTS_EQUAL(sizeof(fully_static), std::size_t {1});

  TTS_TYPE_IS((fully_static::element_type), (float));
  TTS_TYPE_IS((fully_static::identifier_type), (kwk::__::topology_id));

  using dyn_off = fiber<float, _>;
  dyn_off sf {float {}, 24};
  TTS_EQUAL(sf.offset(), std::size_t {24});
  TTS_EQUAL(sizeof(dyn_off), sizeof(config::size_type));
};

TTS_CASE("Fiber : construction follows its static/dynamic mapping (soundness)")
{
  using namespace kwk;

  kwk::constant<24> c24 {};
  kwk::wildcard_t   w {};
  unsigned          five = 5;

  // extent)...
  TTS_EXPECT_COMPILES(c24, ({ (fiber<float, 24u> {float {}, c24}); }));
  TTS_EXPECT_COMPILES(w, ({ (fiber<float, 24u> {float {}, w}); }));

  TTS_EXPECT_NOT_COMPILES(five, ({ (fiber<float, 24u> {float {}, five}); }));

  TTS_EXPECT_COMPILES(c24, ({ (fiber<float, _> {float {}, c24}); }));
  TTS_EXPECT_COMPILES(five, ({ (fiber<float, _> {float {}, five}); }));
};

TTS_CASE("Fiber : CTAD — the kind leads, the value maps to the offset dimension")
{
  using namespace kwk;
  using namespace kwk::literals;

  TTS_TYPE_IS((std::remove_cvref_t<decltype(fiber {0.f, 24})>), (fiber<float, _>));

  constexpr auto c = fiber {0.f, 24_c};
  TTS_TYPE_IS((std::remove_cvref_t<decltype(c)>), (fiber<float, constant<24>::value>));
  TTS_CONSTEXPR_EQUAL(c.offset(), std::size_t {24});
  TTS_EQUAL(sizeof(c), std::size_t {1});
};

TTS_CASE("Fiber : the fiber alias (kind leads)")
{
  using namespace kwk;

  TTS_TYPE_IS((fiber<float>), (fiber<float, _>));
  TTS_TYPE_IS((fiber<float, 5u>), (fiber<float, 5u>));
};

TTS_CASE("Fiber : a bare fiber is its own topology (a single-leaf space)")
{
  using namespace kwk;

  fiber<float, 8u> f {};
  TTS_CONSTEXPR_EQUAL((kumi::concepts::product_type<fiber<float, 8u>::element_type>), false);
  TTS_CONSTEXPR_EQUAL((kwk::__::leaf_count_v<fiber<float, 8u>::element_type>), std::size_t {1});
  TTS_EQUAL(f.offset(), std::size_t {8});

  TTS_EQUAL(f.topology().offset(), f.offset());

  TTS_TYPE_IS((std::remove_cvref_t<decltype((f)(kwk::__::topology_id {}))>), (fiber<float, 8u>));
};

TTS_CASE("Fiber : the bare fiber's record and interleaving traits (the leaf-only defaults)")
{
  using namespace kwk;

  // A bare fiber paces its own single-leaf record : the record extraction is the element itself,
  // and the pacing interleaving is the SoA default (a bare fiber carries no interleaving member —
  // the parent's readout lives in the field view's projected stride, not in the topology).
  TTS_TYPE_IS((kwk::topology_record_t<fiber<double, 4u>>), (double));
  TTS_TYPE_IS((kwk::interleaving_t<fiber<double, 4u>>), (kwk::soa));
};

TTS_CASE("Fiber : the read path — index * element size over the blob base")
{
  using namespace kwk;

  std::array<std::byte, 64> blob {};
  auto*                     floats = std::launder(reinterpret_cast<float*>(blob.data() + 8));
  floats[ 0 ]                      = 1.f;
  floats[ 1 ]                      = 2.f;
  floats[ 2 ]                      = 3.f;
  floats[ 3 ]                      = 4.f;

  fiber<float, 8u> f {};

  TTS_EQUAL(static_cast<void const*>(f.data(blob.data())),
            static_cast<void const*>(blob.data() + 8));

  TTS_EQUAL(f(blob.data(), 0u), 1.f);
  TTS_EQUAL(f(blob.data(), 2u), 3.f);
  TTS_EQUAL(f(blob.data(), 3u), 4.f);
};

//==================================================================================================
//==================================================================================================

TTS_CASE("Bundle : one fiber per flattened leaf of a plain tuple kind")
{
  using namespace kwk;
  using K  = kumi::tuple<int, double>;

  auto s   = kwk::make_bundle<K, kwk::__::soa_order_t>(kwk::shape<4u> {}, kwk::stride<1u> {});
  using st = std::remove_cvref_t<decltype(s)>;
  TTS_CONSTEXPR_EQUAL((kumi::concepts::product_type<st::kind_type>), true);
  TTS_CONSTEXPR_EQUAL(kumi::size_v<st>, 2u);

  TTS_EQUAL(s.offset<0>(), 0u);
  TTS_EXPECT(s.offset<1>() >= sizeof(int));

  TTS_EQUAL(kwk::get<0>(s).offset(), 0u);
  TTS_EQUAL(kwk::get<1>(s).offset(), s.offset<1>());
};

TTS_CASE("Bundle : the origins and the byte steps past 2^31 are exact")
{
  using kind_t     = kumi::tuple<float, float>;
  auto const check = [](auto order, auto shp, std::size_t origin, std::size_t last)
  {
    using order_t   = decltype(order);
    auto const strd = kwk::to_stride(shp, order);
    auto const b    = kwk::make_topology<kind_t, order_t>(shp, strd);
    TTS_EQUAL(b.template offset<1>(), origin);
    TTS_EQUAL((kwk::region_bytes<kind_t, order_t>(shp, strd)), std::size_t {4'800'000'000});
    kwk::__::region_t const r {
        kwk::__::make_levels<kind_t, typename order_t::interleaving>(shp, strd), kumi::tuple<> {}};
    TTS_EQUAL((r.template step<kind_t, 1>(kumi::tuple {1, 299'999'999}, strd)), last);
  };
  auto const shp = kwk::shape {2, 300'000'000};
  check(kwk::order::soa, shp, 2'400'000'000, 2'399'999'996);
  check(kwk::order::aosoa, shp, 1'200'000'000, 3'599'999'996);
};

TTS_CASE("Fiber : a run-time origin is a number of bytes, whatever the size type")
{
  TTS_TYPE_IS((typename kwk::fiber<float, kwk::_>::storage_type),
              (kwk::__::compressed_tuple<std::size_t>));
};

TTS_CASE("Region : the levels of a default region are those of an empty one")
{
  constexpr kwk::__::region_t<kwk::__::compressed_tuple<kwk::config::size_type>> r {};
  TTS_CONSTEXPR_EQUAL(get<0>(r.levels()), 1);
};

TTS_CASE("Bundle : a bundle of one fiber is copied from an lvalue")
{
  using record_t = kumi::tuple<int>;
  record_t         recs[ 4 ] {};
  auto             v      = kwk::view(kwk::source = recs, kwk::of_shape = kwk::shape {4});
  auto             bundle = v->topology();
  decltype(bundle) copy(bundle);
  TTS_EQUAL(copy.template offset<0>(), bundle.template offset<0>());
};

TTS_CASE("Bundle : a record kind yields a record bundle (the record-vs-tuple nature falls out of "
         "the kind's labeling)")
{
  using namespace kwk;
  using K  = kumi::record<kumi::field<kumi::name<"amplitude">, float>,
                          kumi::field<kumi::name<"phase">, double>>;

  auto s   = kwk::make_bundle<K, kwk::__::soa_order_t>(kwk::shape<3u> {}, kwk::stride<1u> {});
  using st = std::remove_cvref_t<decltype(s)>;

  TTS_CONSTEXPR_EQUAL(kumi::is_record_type_v<st>, true);
};

TTS_CASE("Bundle : a uniform kind is a bare fiber, never a one-fiber bundle")
{
  using namespace kwk;
  using K  = float;

  auto s   = kwk::as_fiber_t<K> {};
  using st = std::remove_cvref_t<decltype(s)>;
  TTS_CONSTEXPR_EQUAL((kumi::concepts::product_type<st::element_type>), false);
  TTS_CONSTEXPR_EQUAL(kwk::__::leaf_count_v<st::element_type>, std::size_t {1});
  TTS_CONSTEXPR_EQUAL(kumi::concepts::product_type<st>, false);

  TTS_EQUAL(s.offset(), std::size_t {0});

  TTS_EQUAL((kwk::region_bytes<K, kwk::__::soa_order_t>(kwk::shape<7u> {}, kwk::stride<1u> {})),
            std::size_t {7} * sizeof(float));
};

TTS_CASE("Topology : as_topology_t is the product/scalar entry point, nameable for every kind")
{
  using namespace kwk;
  using K = kumi::tuple<int, double>;

  TTS_TYPE_IS((as_topology_t<K, kwk::__::soa_order_t, kwk::shape<4u>>),
              (decltype(kwk::make_bundle<K, kwk::__::soa_order_t>(
                  kwk::shape<4u> {}, kwk::to_stride(kwk::shape<4u> {}, kwk::order::soa)))));

  // The bundle names its interleaving once : its fibers are bare (element, origin) and carry no
  // arrangement fact. The flat SoA origins are runtime values (wildcard), stored per fiber.
  TTS_TYPE_IS((as_topology_t<K, kwk::__::soa_order_t, kwk::shape<4u>>),
              (bundle<K, kwk::soa, fiber<int, kwk::_>, fiber<double, kwk::_>>));

  TTS_TYPE_IS((as_topology_t<double, kwk::__::soa_order_t, kwk::shape<4u>>), (fiber<double, 0>));
};
