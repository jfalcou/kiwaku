//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <kumi/tuple.hpp>

//==================================================================================================
// The nested-product and shape traits : every trait is total (a `void`, a scalar, or a bare
// non-shape product never engages the shape storage read).
//==================================================================================================
TTS_CASE("traits : nested_size_v counts the leaves of a (possibly nested) product")
{
  TTS_CONSTEXPR_EQUAL((kwk::nested_size_v<kumi::tuple<int, int, int>>), (3u));
  TTS_CONSTEXPR_EQUAL((kwk::nested_size_v<kumi::tuple<int, kumi::tuple<int, int>>>), (3u));
  TTS_CONSTEXPR_EQUAL(
      (kwk::nested_size_v<kumi::tuple<int, kumi::tuple<double, kumi::tuple<float>>>>), (3u));
  TTS_CONSTEXPR_EQUAL(kwk::nested_size_v<kumi::tuple<>>, 0u);

  // One definition of the leaf count : the public readout agrees with the canonical trait.
  using K = kumi::tuple<int, kumi::tuple<double, kumi::tuple<float>>>;
  TTS_CONSTEXPR_EQUAL((kwk::nested_size_v<K>), (kwk::__::leaf_count_v<K>));
};

//==================================================================================================
// Nested : at least one element is itself a product (an inner group), at any position.
//==================================================================================================
TTS_CASE("traits : is_nested_product_type_v classifies nested (inner-grouped) vs flat products")
{
  using namespace kwk::literals;

  auto flat   = kwk::shape {2_c, 3_c};
  auto nested = kwk::shape {
      2_c, kwk::shape {3_c, 4_c}
  };
  auto deep = kwk::shape {
      2_c, 3_c, kwk::shape {2_c, 2_c, kwk::shape {3_c, 2_c}}
  };
  using flat_t   = std::remove_cvref_t<decltype(flat)>;
  using nested_t = std::remove_cvref_t<decltype(nested)>;
  using deep_t   = std::remove_cvref_t<decltype(deep)>;

  TTS_CONSTEXPR_EQUAL(kwk::is_nested_product_type_v<flat_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_nested_product_type_v<nested_t>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_nested_product_type_v<deep_t>, true);

  // Total trait : `void` and scalars are never nested ; a bare product is nested when one of
  // its elements is itself a product.
  TTS_CONSTEXPR_EQUAL(kwk::is_nested_product_type_v<void>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_nested_product_type_v<int>, false);
  TTS_CONSTEXPR_EQUAL((kwk::is_nested_product_type_v<kumi::tuple<int, kumi::tuple<int, int>>>),
                      (true));
};

TTS_CASE("traits : is_nested_product_type_v detects a record field whose value is a product")
{
  using nested_t = kumi::record<kumi::field<kumi::name<"p">, kumi::tuple<float, float>>,
                                kumi::field<kumi::name<"m">, float>>;
  using flat_t =
      kumi::record<kumi::field<kumi::name<"x">, float>, kumi::field<kumi::name<"m">, float>>;

  TTS_CONSTEXPR_EQUAL(kwk::is_nested_product_type_v<nested_t>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_nested_product_type_v<flat_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::__::has_nested_element_v<nested_t>, true);
};

//==================================================================================================
// A static nested shape has an all-static inner group — the only well-formed nested reading.
//==================================================================================================
TTS_CASE("traits : is_static_nested_v marks the valid nested readings")
{
  using namespace kwk::literals;

  auto nested_static = kwk::shape {
      2_c, kwk::shape {3_c, 4_c}
  };
  auto nested_dynamic = kwk::shape {
      2_c, kwk::shape {3_c, kwk::_}
  };
  auto flat_static       = kwk::shape {2_c, 3_c};
  auto flat_dynamic      = kwk::shape {2_c, 3};
  using nested_static_t  = std::remove_cvref_t<decltype(nested_static)>;
  using nested_dynamic_t = std::remove_cvref_t<decltype(nested_dynamic)>;
  using flat_static_t    = std::remove_cvref_t<decltype(flat_static)>;
  using flat_dynamic_t   = std::remove_cvref_t<decltype(flat_dynamic)>;

  TTS_CONSTEXPR_EQUAL(kwk::is_static_nested_v<nested_static_t>, true);
  TTS_CONSTEXPR_EQUAL(kwk::is_static_nested_v<nested_dynamic_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_static_nested_v<flat_static_t>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_static_nested_v<flat_dynamic_t>, false);

  // Total trait : `void` and scalars are false.
  TTS_CONSTEXPR_EQUAL(kwk::is_static_nested_v<void>, false);
  TTS_CONSTEXPR_EQUAL(kwk::is_static_nested_v<int>, false);
};

//==================================================================================================
// The aosoa block level : 0 on a dynamic (or zero) extent, the whole count for a 0-D shape.
//==================================================================================================
TTS_CASE("traits : aosoa() reads the shape's innermost block level")
{
  using namespace kwk::literals;

  // Statically nested : the block level of the last top-level mode {3,4} — the whole group (12),
  // NOT the last flat axis (4).
  auto nested = kwk::shape {
      2_c, kwk::shape {3_c, 4_c}
  };
  using nested_t = std::remove_cvref_t<decltype(nested)>;
  TTS_CONSTEXPR_EQUAL((kwk::aosoa {}(nested_t {})), std::size_t {12});

  // Flat : the last extent (a flat mode's block level is the extent itself).
  using flat_t = kwk::shape<2, 4>;
  TTS_CONSTEXPR_EQUAL((kwk::aosoa {}(flat_t {})), std::size_t {4});

  // Flat dynamic : no static extent — 0 (the blocked reading never engages).
  using flat_dyn_t = std::remove_cvref_t<decltype(kwk::shape {2_c, 3})>;
  TTS_CONSTEXPR_EQUAL((kwk::aosoa {}(flat_dyn_t {})), std::size_t {0});

  // Nested with a dynamic last extent : 0.
  auto nested_dyn = kwk::shape {
      2_c, kwk::shape {3_c, kwk::_}
  };
  using nested_dyn_t = std::remove_cvref_t<decltype(nested_dyn)>;
  TTS_CONSTEXPR_EQUAL((kwk::aosoa {}(nested_dyn_t {})), std::size_t {0});

  // 0-D : no block levels — past the end reads the whole count (1).
  TTS_CONSTEXPR_EQUAL((kwk::aosoa {}(kwk::shape<> {})), std::size_t {1});
};

//==================================================================================================
// `kwk::__::block_levels` : the last top-level mode's block levels (its nested-subgroup products,
// a flat mode its own product), then the flat-extent suffix levels of the coarser group modes,
// then the whole count when the outermost mode is flat.
//==================================================================================================
TTS_CASE("traits : block_levels reads the shape's block-level sequence")
{
  using namespace kwk::literals;

  // Flat : the flat-extent suffix products, finest to slowest (4, then 2 * 4).
  using flat_t           = kwk::shape<2, 4>;
  constexpr auto flat_lv = kwk::__::block_levels(flat_t {});
  TTS_EQUAL(kumi::get<0>(flat_lv), std::size_t {4});
  TTS_EQUAL(kumi::get<1>(flat_lv), std::size_t {8});

  // One inner group {3,4} : the group's product (12), then the whole count (the outermost mode
  // is flat : 2 * 12).
  auto nested = kwk::shape {
      2_c, kwk::shape {3_c, 4_c}
  };
  using nested_t           = std::remove_cvref_t<decltype(nested)>;
  constexpr auto nested_lv = kwk::__::block_levels(nested_t {});
  TTS_EQUAL(kumi::get<0>(nested_lv), std::size_t {12});
  TTS_EQUAL(kumi::get<1>(nested_lv), std::size_t {24});

  // A shape argument cannot be DEDUCED into a shape, so the wrapping is spelled explicitly.
  using twice_t = kwk::shape<kwk::shape(2_c, kwk::shape(2_c))>;
  TTS_CONSTEXPR_EQUAL((kumi::size_v<twice_t>), std::size_t {1});
  constexpr auto twice_lv = kwk::__::block_levels(twice_t {});
  TTS_EQUAL(kumi::get<0>(twice_lv), std::size_t {2});
  TTS_EQUAL(kumi::get<1>(twice_lv), std::size_t {4});

  // Tiled : the block level is read from the LAST top-level mode (the scalar extent 3 is its own
  // product), then the leading group's suffix levels scaled by 3.
  auto tiled = kwk::shape {
      kwk::shape {2_c, 2_c},
       3_c
  };
  using tiled_t = std::remove_cvref_t<decltype(tiled)>;
  TTS_CONSTEXPR_EQUAL(kwk::is_nested_product_type_v<tiled_t>, true);
  constexpr auto tiled_lv = kwk::__::block_levels(tiled_t {});
  TTS_EQUAL(kumi::get<0>(tiled_lv), std::size_t {3});
  TTS_EQUAL(kumi::get<1>(tiled_lv), std::size_t {6});
  TTS_EQUAL(kumi::get<2>(tiled_lv), std::size_t {12});
};
