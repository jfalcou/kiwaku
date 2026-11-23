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
// The fiber is the topology of a scalar (single-leaf) space, in the same NTTP-dimension form as
// shape/stride. The KIND (Element) leads — a fiber always names its flattened scalar element, which
// can never be `void` — followed by the single offset dimension. The offset carries its own value
// at compile time (absorbed, zero-storage, EBO-friendly) or is marked dynamic by the wildcard
// `kwk::_` (a runtime value stored in the fiber, a `size_type` like a shape's dynamic
// extent). The leaf's byte size is NOT a dimension : it is `sizeof(Element)`, a pure type-level
// fact (`byte_stride()`). The name is NOT a dimension either : it is implicit in the space's kind
// (a record kind's field labels, positional for a tuple, "0" for a scalar), read from the kind
// where the labels are needed — the fiber carries no label.
//==================================================================================================

TTS_CASE("Fiber : the offset comes in static (EBO) and dynamic (stored) forms")
{
  using namespace kwk;

  // Fully static fiber : compile-time offset → absorbed, sizeof == 1.
  using fully_static = fiber<float, 24u>;
  TTS_CONSTEXPR_EQUAL(fully_static {}.offset(), std::size_t {24});
  TTS_CONSTEXPR_EQUAL(fully_static {}.byte_stride(), sizeof(float));
  TTS_EQUAL(sizeof(fully_static), std::size_t {1});

  // The element (kind) and the option identifier are read straight off the type. A bare fiber is
  // the topology of a scalar space, so it identifies through the shared topology identifier.
  TTS_TYPE_IS((fully_static::element_type), (float));
  TTS_TYPE_IS((fully_static::identifier_type), (kwk::__::topology_id));

  // Dynamic offset : stored → sizeof(size_type).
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

  // A static offset accepts a matching compile-time constant or a wildcard (defers to the static
  // extent)...
  TTS_EXPECT_COMPILES(c24, ({ (fiber<float, 24u> {float {}, c24}); }));
  TTS_EXPECT_COMPILES(w, ({ (fiber<float, 24u> {float {}, w}); }));

  // ... but not a mismatched runtime value.
  TTS_EXPECT_NOT_COMPILES(five, ({ (fiber<float, 24u> {float {}, five}); }));

  // A dynamic offset accepts any convertible value.
  TTS_EXPECT_COMPILES(c24, ({ (fiber<float, _> {float {}, c24}); }));
  TTS_EXPECT_COMPILES(five, ({ (fiber<float, _> {float {}, five}); }));
};

TTS_CASE("Fiber : CTAD — the kind leads, the value maps to the offset dimension")
{
  using namespace kwk;
  using namespace kwk::literals;

  // A runtime value becomes a wildcard (stored).
  TTS_TYPE_IS((std::remove_cvref_t<decltype(fiber_t {0.f, 24})>), (fiber<float, _>));

  // A compile-time constant keeps its value (absorbed, zero storage) — the absorbed offset
  // contributes nothing to the size.
  constexpr auto c = fiber_t {0.f, 24_c};
  TTS_TYPE_IS((std::remove_cvref_t<decltype(c)>), (fiber<float, constant<24>::value>));
  TTS_CONSTEXPR_EQUAL(c.offset(), std::size_t {24});
  TTS_CONSTEXPR_EQUAL(c.byte_stride(), sizeof(float));
  TTS_EQUAL(sizeof(c), std::size_t {1});
};

TTS_CASE("Fiber : the fiber alias (kind leads)")
{
  using namespace kwk;

  // fiber<Element, Offset> : the kind leads, the offset keeps its default (the wildcard).
  TTS_TYPE_IS((fiber<float>), (fiber_t<float, _>));
  TTS_TYPE_IS((fiber<float, 5u>), (fiber_t<float, 5u>));
};

TTS_CASE("Fiber : a bare fiber is its own topology (a single-leaf space)")
{
  using namespace kwk;

  // Static offset : a runtime value is rejected, the wildcard defers to the static extent.
  fiber<float, 8u> f {};
  TTS_CONSTEXPR_EQUAL((kumi::concepts::product_type<fiber<float, 8u>::element_type>), false);
  TTS_CONSTEXPR_EQUAL((kwk::__::leaf_count_v<fiber<float, 8u>::element_type>), std::size_t {1});
  TTS_EQUAL(f.offset(), std::size_t {8});

  // topology() re-exposes the fiber as its own topology (the shared read surface).
  TTS_EQUAL(f.topology().offset(), f.offset());

  // The "field over itself" identity : the fiber answers for the shared topology identifier.
  TTS_TYPE_IS((std::remove_cvref_t<decltype((f)(kwk::__::topology_id {}))>), (fiber<float, 8u>));
};

TTS_CASE("Fiber : the read path — index * byte_stride over the blob base")
{
  using namespace kwk;

  // Lay four floats at byte offset 8 (after a two-float header).
  std::array<std::byte, 64> blob {};
  auto*                     floats = std::launder(reinterpret_cast<float*>(blob.data() + 8));
  floats[ 0 ]                      = 1.f;
  floats[ 1 ]                      = 2.f;
  floats[ 2 ]                      = 3.f;
  floats[ 3 ]                      = 4.f;

  fiber<float, 8u> f {};
  auto const       shp = kwk::shape {4u};
  // The space's axes : a scalar kind is the contiguous `index · sizeof(float)` walk.
  using shp_t          = std::remove_cvref_t<decltype(shp)>;
  auto ax              = __::axes_of<float, shp_t, __::soa_order_t> {};

  // data() is the region's base : the blob base plus the (possibly runtime) origin.
  TTS_EQUAL(static_cast<void const*>(f.data(blob.data())),
            static_cast<void const*>(blob.data() + 8));

  // A single-leaf region is contiguous : index * byte_stride, whatever the axes' shape.
  TTS_EQUAL(f(blob.data(), 0u, ax, shp), 1.f);
  TTS_EQUAL(f(blob.data(), 3u, ax, shp), 4.f);

  // A nested shape reads the same contiguous region (a one-leaf space has no outer/inner
  // distinction).
  auto const nested  = kwk::shape {2u, 2u};
  using nested_shp_t = std::remove_cvref_t<decltype(nested)>;
  auto nested_ax     = __::axes_of<float, nested_shp_t, __::soa_order_t> {};
  TTS_EQUAL(f(blob.data(), 2u, nested_ax, nested), 3.f);

  // The axes' step : the index-dependent byte offset inside the region.
  TTS_EQUAL((std::remove_cvref_t<decltype(ax)>::step<std::remove_cvref_t<decltype(shp)>>(
                std::size_t {3}, sizeof(float))),
            std::size_t {3} * sizeof(float));
};

//==================================================================================================
// The bundle-of-fibers. A bundle is a kumi product of its per-field fibers (a product kind's
// topology), product-only — a one-fiber space (a uniform kind, a field view) is the bare fiber
// itself, never a bundle. `offset<I>()` pulls the leaf's origin from its fiber.
//==================================================================================================

TTS_CASE("Bundle : one fiber per flattened leaf of a plain tuple kind")
{
  using namespace kwk;
  using K  = kumi::tuple<int, double>;

  auto s   = kwk::make_bundle<K, kwk::__::soa_order_t, kwk::shape_t<4u>>(4);
  using st = std::remove_cvref_t<decltype(s)>;
  // The product/scalar discriminator is the kind's own product-ness, and the tuple rank is the
  // fiber count : one fiber per flattened leaf.
  TTS_CONSTEXPR_EQUAL((kumi::concepts::product_type<st::kind_type>), true);
  TTS_CONSTEXPR_EQUAL(kumi::size_v<st>, 2u);

  // Each fiber carries its own runtime byte offset (SoA layout, field alignment respected).
  TTS_EQUAL(s.offset<0>(), 0u);
  TTS_EXPECT(s.offset<1>() >= sizeof(int));

  // kwk::get<I> hands back the I-th fiber; `.offset()` is the product-carried element.
  TTS_EQUAL(kwk::get<0>(s).offset(), 0u);
  TTS_EQUAL(kwk::get<1>(s).offset(), s.offset<1>());
};

TTS_CASE("Bundle : a record kind yields a record bundle (the record-vs-tuple nature falls out of "
         "the kind's labeling)")
{
  using namespace kwk;
  using K  = kumi::record<kumi::field<kumi::name<"amplitude">, float>,
                          kumi::field<kumi::name<"phase">, double>>;

  auto s   = kwk::make_bundle<K, kwk::__::soa_order_t, kwk::shape_t<3u>>(3);
  using st = std::remove_cvref_t<decltype(s)>;

  // The bundle of a record is itself a record : the record-vs-tuple nature falls out of the
  // kind's own labeling.
  TTS_CONSTEXPR_EQUAL(kumi::is_record_type_v<st>, true);
};

TTS_CASE("Bundle : a uniform kind is a bare fiber, never a one-fiber bundle")
{
  using namespace kwk;
  using K  = float;

  // A uniform (scalar) kind's topology is the single bare fiber at origin 0, not a bundle —
  // `as_fiber_t` is the dispatch `as_topology_t` routes scalars to (product-only for the bundle).
  auto s   = kwk::as_fiber_t<K> {};
  using st = std::remove_cvref_t<decltype(s)>;
  TTS_CONSTEXPR_EQUAL((kumi::concepts::product_type<st::element_type>), false);
  TTS_CONSTEXPR_EQUAL(kwk::__::leaf_count_v<st::element_type>, std::size_t {1});
  // A uniform kind is ONE leaf : its topology is the bare fiber itself — not a kumi product
  // (the bundle, a product of its per-field fibers, is the product form).
  TTS_CONSTEXPR_EQUAL(kumi::concepts::product_type<st>, false);

  // The single fiber is the plain MD array itself : origin 0.
  TTS_EQUAL(s.offset(), std::size_t {0});

  // The region's byte size is the space's axes' `region_bytes` sizing fact : count * sizeof(Kind)
  // for a uniform kind, whatever the shape.
  using shp_t = kwk::shape_t<7u>;
  using ax_t  = kwk::__::axes_of<K, shp_t, kwk::__::soa_order_t>;
  TTS_EQUAL((ax_t::region_bytes<shp_t>(std::size_t {7})), std::size_t {7} * sizeof(float));
};

TTS_CASE("Topology : as_topology_t is the product/scalar entry point, nameable for every kind")
{
  using namespace kwk;
  using K = kumi::tuple<int, double>;

  // The product branch resolves to the bundle : exactly the type `make_bundle` builds (the
  // single TYPE computation behind the factory).
  TTS_TYPE_IS((as_topology_t<K, kwk::__::soa_order_t, kwk::shape_t<4u>>),
              (decltype(kwk::make_bundle<K, kwk::__::soa_order_t, kwk::shape_t<4u>>(4))));

  // The scalar branch resolves to the bare fiber at origin 0. Naming this kind used to FAIL to
  // compile under the alias-argument dispatch : the non-selected `as_bundle_t` branch expanded
  // and fired the bundle's product-only static_assert.
  TTS_TYPE_IS((as_topology_t<double, kwk::__::soa_order_t, kwk::shape_t<4u>>),
              (fiber_t<double, 0>));
};
