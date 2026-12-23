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
#include <kiwaku/container/builder/checks.hpp>
#include <kiwaku/utility/layout.hpp>
#include <kiwaku/utility/layout/axes.hpp>
#include <kiwaku/utility/accessor.hpp>
#include <kiwaku/utility/topology.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/accessor.hpp>
#include <kiwaku/settings/base_index.hpp>

#include <cstddef>
#include <type_traits>

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Builds a collection's pipeline from the bag's addressing options

    `layout_part` calls the function for a bag without the option `kwk::__::accessor`.
    `kwk::collection::options()` adds that option, whose value is the whole
    [accessor](@ref kwk_dev_accessor) of the collection. A collection built over another
    collection therefore takes the accessor of its source.

    The pipeline has, in this order:
      - the stage of the `kwk::continuous` option, when the bag has one.
      - the stage of the `kwk::boundary` option, when the bag has one.
      - the sink of the `kwk::traversal` option, `kwk::affine` without one.
      - a base stage, when the `kwk::base_index` option is not 0.

    @param bag the options.
    @return the pipeline.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp make_view_accessor
  **/
  //====================================================================================================================
  template<typename Bag> constexpr auto make_view_accessor(Bag const& bag)
  {
    auto const base  = get<kwk::base_index>(bag)
                           .transform(
                               [ & ](auto const& b)
                               {
                                using opt_t      = std::remove_cvref_t<decltype(b)>;
                                constexpr auto n = opt_t::value;
                                if constexpr(n != 0) return kumi::tuple {kwk::__::base_t<n> {}};
                                else return kumi::tuple<> {};
                               })
                           .value_or(kumi::tuple<> {});

    auto const sink  = get<kwk::traversal>(bag).value_or(kwk::affine);

    auto const chain = kumi::cat(get<kwk::continuous>(bag).as_tuple(),
                                 get<kwk::boundary>(bag).as_tuple(),
                                 kumi::tuple {sink},
                                 base);
    return kumi::apply(
        [](auto&&... s)
        { return kwk::pipeline<std::remove_cvref_t<decltype(s)>...>(KIWAKU_FWD(s)...); },
        chain);
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Builds the layout, the topology, the axes, and the accessor of a collection

    `make_collection` calls this function before any other part. Each component comes from an
    option of the bag when present, and is derived from other options otherwise. A layout is
    always `kwk::layout {shp, stride}`. A topology is taken from `kwk::topology`, or computed by
    `kwk::make_topology` from the shape and the stride. Axes are taken from `kwk::of_axes`, or
    derived from the shape type. An accessor is taken from the option `kwk::__::accessor`, or
    built by `make_view_accessor` from the bag.

    A table whose sink follows a space-filling curve, when filled from a source or from a
    collection's callable, must have a scalar kind and a canonical stride, which the
    `static_assert` and the `KIWAKU_ASSUME` of `parametric_check` enforce.

    @tparam Element the collection kind.
    @tparam Shapetype the shape type.
    @tparam Ordert the storage order type.
    @param bag the bag.
    @param shp the shape.
    @param stride the stride.
    @param order the storage order.
    @return a `kumi::tuple` of the layout, the topology, the axes, and the accessor.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp layout_part
  **/
  //====================================================================================================================
  template<typename Element,
           typename Shapetype,
           typename Ordert,
           typename Bag,
           typename Shp,
           typename Stride,
           typename Order>
  constexpr auto
  layout_part(Bag const& bag, Shp const& shp, Stride const& stride, Order const& order)
  {
    auto const acc = get<accessor>(bag).or_else([ & ] { return make_view_accessor(bag); }).value;
    __::parametric_check<Element, Bag>(acc, shp, stride, order);

    auto bundle = get<topology>(bag)
                      .or_else([ & ] { return kwk::make_topology<Element, Ordert>(shp, stride); })
                      .value;
    auto space_axes = get<of_axes>(bag).value_or(kwk::__::as_axes_t<Shapetype> {});
    return kumi::tuple {
        kwk::layout {shp, stride},
         KIWAKU_FWD(bundle), KIWAKU_FWD(space_axes), KIWAKU_FWD(acc)
    };
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Reads the placement of a view from its options, as a tuple that is empty without
           the option

    The [placement](@ref kwk_dev_base_space_placement) is the place of a view in the table that
    a space-filling curve covers. A slice of such a table stores the slice's placement in the
    `placed` option. When a view over that slice is built without the option, `carried_space`
    adds the slice's placement to the view's options. `make_collection` calls the function and
    puts its result in the component pack, after the accessor.

    @param bag the options.
    @return a tuple of the placement, or an empty tuple.

    ## Example:
    @snippet{trimleft} doc/developer/builder_internals.cpp placement_part
  **/
  //====================================================================================================================
  template<typename Bag> constexpr auto placement_part(Bag const& bag)
  {
    if constexpr(decltype(get<__::placed>(bag))::has_value)
      return kumi::tuple {get<__::placed>(bag).value};
    else return kumi::tuple<> {};
  }
}
