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
#include <kiwaku/concepts/extent.hpp>
#include <kiwaku/traits/wildcard.hpp>
#include <kiwaku/utility/numeric/fixed.hpp>
#include <kiwaku/utility/numeric/wildcard.hpp>

#include <cstddef>
#include <utility>

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief Undefined variable template whose type is the storage type of a shape or stride extent

      The variable template is declared and never defined: `kwk::as_normalized_dimension_t` reads
      its type alone. A wildcard is stored as a `kwk::config::size_type`, a nested extent as
      itself, and any other value as the `kwk::constant` of that value. `as_sequence_t` gathers
      these types, one per extent, into the base class of a shape or of a stride.

      @tparam N the extent, as a template argument of a shape or of a stride.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp normalize_dimension
    **/
    //==================================================================================================================
    template<auto N> extern constant<N>                              normalize_dimension;

    template<kumi::concepts::product_type auto N> extern decltype(N) normalize_dimension<N>;

    template<auto N>
      requires(kwk::is_wildcard_v<decltype(N)>)
    extern kwk::config::size_type normalize_dimension<N>;
  }

  //====================================================================================================================
  /**
    @ingroup traits
    @brief Normalized storage form of a single dimension

    The type that a shape or a stride stores for the template argument `N` is the type of
    `kwk::__::normalize_dimension<N>`:
      - `kwk::config::size_type` for the wildcard.
      - the nested shape or stride itself for a product type.
      - `kwk::constant<N>` otherwise.
  **/
  //====================================================================================================================
  template<auto N> using as_normalized_dimension_t = decltype(__::normalize_dimension<N>);

  //====================================================================================================================
  /**
    @ingroup traits
    @brief The template argument of a shape or of a stride for a constructor argument of type `T`

    A constant, such as `3_c`, `kwk::fixed<3>`, or a `std::integral_constant`, gives its `value`
    in its `value_type`. An integer or `kwk::_` gives `kwk::_`. A shape, or another KUMI product
    type, gives a value-initialized object of its type. The shape and stride deduction guides read
    the variable.
  **/
  //====================================================================================================================
  template<typename T> extern T as_dimension_v;

  template<kwk::concepts::static_extent T>
  inline constexpr typename T::value_type as_dimension_v<T> = T::value;

  template<kwk::concepts::dynamic_extent T>
  inline constexpr kwk::wildcard_t                            as_dimension_v<T> = kwk::_;

  template<kumi::concepts::product_type T> inline constexpr T as_dimension_v<T> = T {};

  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief `compressed_tuple` type from which shapes and strides derive, with one stored form
             per extent

      Each extent of the pack is replaced by its stored form, which `kwk::as_normalized_dimension_t`
      gives. These forms are the element types of a `compressed_tuple`. A shape and a stride derive
      from the alias and name it `storage_type`, so a static extent or step takes no storage. The
      pipeline base index `base_t` and the boundary `kwk::extend_t` derive from it too.

      @tparam Extents the extents or the steps, as the template arguments of a shape or of a
                      stride.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp as_sequence_t
    **/
    //==================================================================================================================
    template<kwk::concepts::deep_extent auto... Extents>
    using as_sequence_t =
        decltype(kwk::__::compressed_tuple(std::declval<as_normalized_dimension_t<Extents>>()...));
  } // namespace __
}
