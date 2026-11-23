//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#pragma once

#include <kiwaku/kiwaku.hpp>
#include <kumi/tuple.hpp>
#include <tts/tts.hpp>

namespace kwk::test
{
  //==================================================================================================
  // Precomputed type lists shared by the TTS_CASE_TPL sites. Each list is named once here and
  // referenced from the cases : nothing recomputes or inlines a list at the call site. The lists
  // stay small on purpose — a TPL case body is instantiated once per type in the list, so the
  // list size is the compile-time cost.
  //==================================================================================================

  // Owning vs. borrowed collection factories, as types : the scalar build-matrix cases run once
  // per factory and read the factory's own `owning` fact for the sizeof expectations.
  struct table_factory
  {
    template<typename... Opts> constexpr auto operator()(Opts&&... opts) const
    {
      return kwk::table(std::forward<Opts>(opts)...);
    }
    static constexpr bool owning = true;
  };

  struct view_factory
  {
    template<typename... Opts> constexpr auto operator()(Opts&&... opts) const
    {
      return kwk::view(std::forward<Opts>(opts)...);
    }
    static constexpr bool owning = false;
  };

  using collection_factories = tts::types<table_factory, view_factory>;

  // The product storage-order option types (soa / aos / aosoa) : the concrete types behind the
  // public kwk::soa_order / kwk::aos_order / kwk::aosoa_order values.
  using product_orders =
      tts::types<kwk::__::soa_order_t, kwk::__::aos_order_t, kwk::__::aosoa_order_t>;

  // The index-parity arrangements : one struct per (kind x shape x order) so the parity scan can
  // be a single TPL case. `shape_t` is derived from the value spelling the rest of the suite
  // uses, `product` tells the case body which readout to drive (direct element proxy vs the
  // leaf-0 field view plus the parent tuple read), and `elem_t` the product element type.
  struct parity_flat_scalar
  {
    static constexpr auto shp     = kwk::shape {2_c, 3_c};
    using shape_t                 = decltype(shp);
    using elem_t                  = float;
    static constexpr int  size    = 6;
    static constexpr bool product = false;
    using order                   = kwk::__::soa_order_t;
  };

  struct parity_tiled_scalar
  {
    static constexpr auto shp = kwk::shape {
        3_c,
        kwk::shape {2_c, 2_c}
    };
    using shape_t                 = decltype(shp);
    using elem_t                  = float;
    static constexpr int  size    = 12;
    static constexpr bool product = false;
    using order                   = kwk::__::soa_order_t;
  };

  struct parity_flat_soa
  {
    static constexpr auto shp     = kwk::shape {2_c, 4_c};
    using shape_t                 = decltype(shp);
    using elem_t                  = kumi::tuple<int, long>;
    static constexpr int  size    = 8;
    static constexpr bool product = true;
    using order                   = kwk::__::soa_order_t;
  };

  struct parity_flat_aos
  {
    static constexpr auto shp     = kwk::shape {2_c, 4_c};
    using shape_t                 = decltype(shp);
    using elem_t                  = kumi::tuple<int, long>;
    static constexpr int  size    = 8;
    static constexpr bool product = true;
    using order                   = kwk::__::aos_order_t;
  };

  struct parity_tiled_aosoa
  {
    static constexpr auto shp = kwk::shape {
        2_c,
        2_c,
        kwk::shape {2_c, 2_c}
    };
    using shape_t                 = decltype(shp);
    using elem_t                  = kumi::tuple<int, long>;
    static constexpr int  size    = 16;
    static constexpr bool product = true;
    using order                   = kwk::__::aosoa_order_t;
  };

  struct parity_tiled_soaos
  {
    static constexpr auto shp = kwk::shape {
        2_c,
        2_c,
        kwk::shape {2_c, 2_c}
    };
    using shape_t                 = decltype(shp);
    using elem_t                  = kumi::tuple<int, long>;
    static constexpr int  size    = 16;
    static constexpr bool product = true;
    using order                   = kwk::__::soa_order_t;
  };

  using parity_collections = tts::types<parity_flat_scalar,
                                        parity_tiled_scalar,
                                        parity_flat_soa,
                                        parity_flat_aos,
                                        parity_tiled_aosoa,
                                        parity_tiled_soaos>;
}
