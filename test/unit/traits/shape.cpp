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
// The nested-product traits (`kiwaku/traits/product_type.hpp`) : the leaf count of a (possibly
// nested) product and the nested/flat classification of a (possibly nested) product. The
// shape-specific traits (`kiwaku/traits/shape.hpp`) build on them : the static-nested predicate
// (the valid nested readings) and the block-length hierarchy. Every trait is total : a `void`,
// a scalar, or a bare (non-shape) product never engages the shape storage read.
//==================================================================================================
TTS_CASE("traits : nested_size_v counts the leaves of a (possibly nested) product")
{
  TTS_CONSTEXPR_EQUAL((kwk::nested_size_v<kumi::tuple<int, int, int>>), (3u));
  TTS_CONSTEXPR_EQUAL((kwk::nested_size_v<kumi::tuple<int, kumi::tuple<int, int>>>), (3u));
  TTS_CONSTEXPR_EQUAL(
      (kwk::nested_size_v<kumi::tuple<int, kumi::tuple<double, kumi::tuple<float>>>>), (3u));
  TTS_CONSTEXPR_EQUAL(kwk::nested_size_v<kumi::tuple<>>, 0u);
};

//==================================================================================================
// A nested product is one carrying at least one element that is itself a product — an inner
// group — at any position. A plain multidimensional product whose elements are all scalars is
// flat.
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

//==================================================================================================
// A static nested shape is a nested shape whose inner group has all-static extents — the only
// well-formed nested reading. A nested shape with a dynamic (wildcard) inner group addresses as a
// flat space and is never static nested; neither are flat shapes (static or dynamic).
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
// `kwk::__::innermost_extent` : the block length the blocked readings (the field-penultimate
// arrangement, the tiled SoA) pace in units of — the inner group's element count for a statically
// nested shape, the last axis' extent for a static flat one, 0 otherwise (a dynamic inner group or
// a 0-D shape). It is a fact of the SHAPE, read off the same traits it is built from.
//==================================================================================================
TTS_CASE("traits : innermost_extent reads the shape's flat inner-block length")
{
  using namespace kwk::literals;

  // Statically nested : the inner group's element count (the product of its flattened extents).
  auto nested = kwk::shape {
      2_c, kwk::shape {3_c, 4_c}
  };
  using nested_t = std::remove_cvref_t<decltype(nested)>;
  TTS_CONSTEXPR_EQUAL((kwk::__::innermost_extent<nested_t>()), std::size_t {12});

  // Flat static : the last axis' extent.
  using flat_t = kwk::shape<2, 4>;
  TTS_CONSTEXPR_EQUAL((kwk::__::innermost_extent<flat_t>()), std::size_t {4});

  // Flat dynamic : no static extent — 0 (the blocked reading never engages).
  using flat_dyn_t = std::remove_cvref_t<decltype(kwk::shape {2_c, 3})>;
  TTS_CONSTEXPR_EQUAL((kwk::__::innermost_extent<flat_dyn_t>()), std::size_t {0});

  // Nested with a dynamic inner group : not a static nested reading — 0.
  auto nested_dyn = kwk::shape {
      2_c, kwk::shape {3_c, kwk::_}
  };
  using nested_dyn_t = std::remove_cvref_t<decltype(nested_dyn)>;
  TTS_CONSTEXPR_EQUAL((kwk::__::innermost_extent<nested_dyn_t>()), std::size_t {0});

  // 0-D : no extent at all — 0.
  TTS_CONSTEXPR_EQUAL((kwk::__::innermost_extent<kwk::shape<>>()), std::size_t {0});
};

//==================================================================================================
// `kwk::__::block_count` / `kwk::__::block_extent` : the block-length hierarchy of a (possibly
// nested) shape — one block level per nested inner group, read innermost-outward. The fact a
// multi-level (nested) interleaving paces its per-level block lengths off.
//==================================================================================================
TTS_CASE("traits : block_count / block_extent read the shape's block-length hierarchy")
{
  using namespace kwk::literals;

  // Flat : no inner group — zero block levels.
  using flat_t = kwk::shape<2, 4>;
  TTS_CONSTEXPR_EQUAL((kwk::__::block_count<flat_t>()), std::size_t {0});

  // One inner group {3,4} : one block level, extent 12 (the inner group's element count).
  auto nested = kwk::shape {
      2_c, kwk::shape {3_c, 4_c}
  };
  using nested_t = std::remove_cvref_t<decltype(nested)>;
  TTS_CONSTEXPR_EQUAL((kwk::__::block_count<nested_t>()), std::size_t {1});
  TTS_CONSTEXPR_EQUAL((kwk::__::block_extent<0, nested_t>()), std::size_t {12});

  // Two nested inner groups : a shape whose ONLY extent is the shape {2, {2}} — the block levels
  // are the nested inner groups read innermost-outward : level 0 = 2 (the innermost {2}), level
  // 1 = 4 (the whole inner group {2, {2}}). A shape argument cannot be DEDUCED into a shape
  // (deduction reproduces the argument — a shape is already a shape), so the wrapping is
  // spelled explicitly.
  using twice_t = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>;
  TTS_CONSTEXPR_EQUAL((kumi::size_v<twice_t>), std::size_t {1});
  TTS_CONSTEXPR_EQUAL((kwk::__::block_count<twice_t>()), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((kwk::__::block_extent<0, twice_t>()), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((kwk::__::block_extent<1, twice_t>()), std::size_t {4});

  // Tiled : the product extent is NOT the last (the tile group leads). The product
  // classification (`is_nested_product_type_v`) sees an inner group, but the block machinery
  // reads the inner group from the LAST extent — a scalar here — so the shape is a flat reading :
  // zero block levels, one inner element. This is the reading the builder's rebase (the
  // `rebase_nothrow` spec) instantiates for every collection.
  auto tiled = kwk::shape {
      kwk::shape {2_c, 2_c},
       3_c
  };
  using tiled_t = std::remove_cvref_t<decltype(tiled)>;
  TTS_CONSTEXPR_EQUAL(kwk::is_nested_product_type_v<tiled_t>, true);
  TTS_CONSTEXPR_EQUAL((kwk::__::block_count<tiled_t>()), std::size_t {0});
  TTS_CONSTEXPR_EQUAL((kwk::__::inner_elems<tiled_t>()), std::size_t {1});
};
