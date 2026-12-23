//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/configuration.hpp>
#include <kiwaku/utility/topology.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/container/collection.hpp>
#include <kiwaku/settings/source/collection_source.hpp>

#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Computes the flat slot of the region at which a collection of records starts

    A table starts at [slot](@ref kwk_dev_collection_members) 0 of its region. A view over a
    collection of records has the region of its source. The view starts at the slot that
    `slot_at` computes from the origin of its first leaf. `rebased_product_bundle` and
    `check_window` add the offset of a new view to this slot.

    @param col the collection of records.
    @return the slot.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp first_slot
  **/
  //====================================================================================================================
  template<collection_like Col> constexpr std::size_t first_slot(Col const& col)
  {
    return kwk::__::slot_at<typename source_components<Col>::element_type>(
        col->region().levels(), col->topology().template offset<0>());
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Derives the bundle option of a view over a collection of records

    A view over a collection of records keeps the pointer of its source, and its bundle gives the
    byte at which each leaf of its first element starts. `collection_transform` calls the
    function, and the bundle it returns is the `kwk::topology` option of the view.

    Without an offset, the bundle is the source's bundle. With an offset, the bundle keeps the
    kind of the source's bundle and has run-time origins. Each origin moves by the byte distance
    between its leaf at the source's first slot and its leaf at the slot `off` after the first.
    The result is empty for a table, and when the source is scalar or function-backed.

    @tparam Rebase whether the options name an offset.
    @tparam OwnsRegion whether the built collection owns its region.
    @param col the source collection.
    @param off the offset, in slots after the first slot of the source.
    @return a tuple of the option, or an empty tuple.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp rebased_product_bundle
  **/
  //====================================================================================================================
  template<bool Rebase, bool OwnsRegion, typename ColRef>
    requires kwk::__::collection_like<std::remove_cvref_t<ColRef>>
  [[nodiscard]] constexpr auto rebased_product_bundle(ColRef&& col, kwk::config::position_type off)
  {
    using Col           = std::remove_cvref_t<ColRef>;
    using element_type  = source_components<Col>::element_type;
    using topology_type = source_components<Col>::topology_type;

    if constexpr(!kumi::concepts::product_type<element_type> || OwnsRegion ||
                 kwk::__::collection_function_backed_v<Col>)
      return kumi::tuple<> {};
    else if constexpr(!Rebase) return kumi::tuple {topology = col->topology()};
    else
    {
      auto const& topo  = col->topology();
      auto const  shift = [ & ]<std::size_t I>(kumi::index_t<I>)
      {
        auto const to = [ & ](std::size_t slot)
        { return col->region().template step<element_type, I>(slot); };
        if constexpr(kwk::__::linear_region_v<Col>) return to(off);
        else return to(first_slot(col) + off) - to(first_slot(col));
      };
      return [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        using view_t = kwk::bundle<element_type,
                                   kwk::interleaving_t<topology_type>,
                                   __::fiber_t<kumi::element_t<I, kwk::leaves_t<element_type>>>...>;
        return kumi::tuple {topology =
                                view_t {(topo.template offset<I>() + shift(kumi::index<I>))...}};
      }(std::make_index_sequence<kwk::__::leaf_count_v<element_type>> {});
    }
  }
}
