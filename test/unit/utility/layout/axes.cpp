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

//==================================================================================================
// Axes : one spatial axis per flat extent, in the shape's natural order.
//==================================================================================================

//==================================================================================================
//==================================================================================================
TTS_CASE("Axes : the spatial axes — one per flat extent")
{
  using namespace kwk;
  using S  = shape<4>;    // M = 1 spatial extent
  using S2 = shape<2, 3>; // M = 2 spatial extents

  TTS_TYPE_IS((__::as_axes_t<S>), (__::axes_t<__::axis_<0>>));
  TTS_TYPE_IS((__::as_axes_t<S2>), (__::axes_t<__::axis_<0>, __::axis_<1>>));

  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S3 = std::remove_cvref_t<decltype(shp)>;
  TTS_TYPE_IS((__::as_axes_t<S3>),
              (__::axes_t<__::axis_<0>, __::axis_<1>, __::axis_<2>, __::axis_<3>>));
  TTS_EQUAL((__::as_axes_t<S3>::naxes), (std::size_t {4}));

  TTS_TYPE_IS((__::as_axes_t<shape<>>), (__::axes_t<>));
  TTS_EQUAL((__::as_axes_t<shape<>>::naxes), (std::size_t {0}));
};

TTS_CASE("Axes : a dynamic shape's axes are the same type (the extents are values)")
{
  using namespace kwk;

  auto dyn = kwk::shape {4, 3};
  using S  = std::remove_cvref_t<decltype(dyn)>;
  TTS_TYPE_IS((__::as_axes_t<S>), (__::axes_t<__::axis_<0>, __::axis_<1>>));
  TTS_TYPE_IS((__::as_axes_t<S>), (__::as_axes_t<shape<2, 3>>));
};

//==================================================================================================
//==================================================================================================
TTS_CASE("Axes : the kumi product protocol — tuple_size, tuple_element, get")
{
  using namespace kwk;
  using S2   = shape<2, 3>;
  using ax_t = __::as_axes_t<S2>;

  TTS_EQUAL((std::tuple_size_v<ax_t>), (std::size_t {2}));
  TTS_TYPE_IS((std::tuple_element_t<0, ax_t>), (__::axis_<0>));
  TTS_TYPE_IS((std::tuple_element_t<1, ax_t>), (__::axis_<1>));
  TTS_EQUAL((kumi::size_v<ax_t>), (std::size_t {2}));

  using empty_t = __::axes_t<>;
  TTS_EQUAL((std::tuple_size_v<empty_t>), (std::size_t {0}));
  TTS_CONSTEXPR_EQUAL((kumi::concepts::empty_product_type<empty_t>), true);

  ax_t ax {};
  TTS_TYPE_IS((decltype(get<1>(ax))), (__::axis_<1>));
  TTS_EXPECT((get<1>(ax) == __::axis_<1> {}));

  TTS_TYPE_IS((kumi::builder_t<ax_t>), (ax_t));
  TTS_TYPE_IS((kumi::builder<ax_t>::template to<__::axis_<0>, __::axis_<1>>),
              (__::axes_t<__::axis_<0>, __::axis_<1>>));
};

TTS_CASE("Axes : the kumi algorithms manipulate the axes (for_each, apply, fold, locate)")
{
  using namespace kwk;
  using S2   = shape<2, 3>;
  using ax_t = __::as_axes_t<S2>;
  ax_t        ax {};

  std::size_t naxes = 0;
  kumi::for_each([ & ](auto const&) { ++naxes; }, ax);
  TTS_EQUAL(naxes, std::size_t {2});

  TTS_EQUAL(kumi::apply([](auto const&... a) { return std::size_t {sizeof...(a)}; }, ax),
            std::size_t {2});

  TTS_EQUAL(kumi::fold_left([](std::size_t s, auto const& a)
                            { return s + (a.is_indexed ? std::size_t {1} : std::size_t {0}); },
                            ax,
                            std::size_t {0}),
            std::size_t {2});

  constexpr auto is_axis_1 = [](auto const& a) { return a == __::axis_<1> {}; };
  TTS_EQUAL((kumi::locate(ax, is_axis_1)), (std::size_t {1}));

  auto [ a0, a1 ] = ax;
  TTS_EXPECT((a0 == __::axis_<0> {}));
  TTS_EXPECT((a1 == __::axis_<1> {}));
};

TTS_CASE("Axes : named axes are first-class elements of the product")
{
  using namespace kwk;

  using A = __::axes_t<__::axis_<kumi::str {"width"}>, __::axis_<kumi::str {"height"}>>;
  TTS_EQUAL(A::naxes, std::size_t {2});

  using S2   = shape<2, 3>;
  using so_a = __::as_axes_t<S2>;
  TTS_TYPE_IS((std::tuple_element_t<0, so_a>), (__::axis_<0>));
  TTS_TYPE_IS((std::tuple_element_t<1, so_a>), (__::axis_<1>));
  TTS_TYPE_IS((std::remove_cv_t<decltype(along<0>)>), (__::axis_<0>));
};

TTS_CASE("Axes : the self-describing option protocol (a type-level derivation)")
{
  using namespace kwk;
  using S    = shape<4>;
  using ax_t = __::as_axes_t<S>;
  ax_t ax {};

  TTS_TYPE_IS((ax_t::identifier_type), (kwk::__::axes_id));
  TTS_TYPE_IS((ax_t::element_type), (ax_t));
  TTS_EQUAL(ax_t::label(), kumi::str {"Axes"});

  TTS_TYPE_IS((std::remove_reference_t<decltype(ax(kwk::of_axes))>), (ax_t));

  TTS_TYPE_IS((decltype(kwk::of_axes = ax)), (ax_t));

  TTS_EQUAL(sizeof(ax_t), std::size_t {1});
};
