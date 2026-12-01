//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kumi/kumi.hpp>

#include <kiwaku/detail/product_type.hpp>

#include <cstddef>
#include <cstdint>
#include <ostream>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    // The field (leaf) axis' ID : the record axis of a product kind — never in the shape or the
    // stride, its position among the axes is the storage order's choice.
    inline constexpr kumi::str field_id = kumi::str {"field"};

    // A single axis : a pure, TYPE-LEVEL descriptor of one mode of the arrangement — an indexed
    // (`along<N>`) or named (`axis<"..">`) ID, an element type, no runtime state.
    template<auto ID, typename Element = void> struct axis_
    {
      using id_type                    = decltype(ID);
      using element_type               = Element;

      // Whether the ID is an integer (an indexed axis) or a string literal (a named axis).
      static constexpr bool is_indexed = std::integral<id_type>;
      static constexpr bool is_named   = !is_indexed;

      // Whether this is the field (leaf) axis : only a named ID can be the field's — the test is
      // `if constexpr`-guarded.
      static constexpr bool is_field   = []()
      {
        if constexpr(is_named) return ID == field_id;
        else return false;
      }();

      // The axis' static byte fact : the size of the element it looks at (0 for a `void` element —
      // a guarded read : `sizeof(void)` is ill-formed).
      static constexpr std::size_t element_size = []()
      {
        if constexpr(std::is_void_v<Element>) return std::size_t {0};
        else return sizeof(Element);
      }();

      // The axis' count : its radix in the layout tree — 1 per spatial axis, the record's leaf
      // count for the field axis (the one fact that makes the walk uniform).
      static constexpr std::size_t count = []()
      {
        if constexpr(std::is_void_v<Element>) return std::size_t {0};
        else if constexpr(is_field) return leaf_count_v<Element>;
        else return std::size_t {1};
      }();

      constexpr axis_() = default;

      // Two axes are the same axis when their IDs are — the element does not change the axis'
      // identity.
      template<auto OID, typename Other>
      friend constexpr bool operator==(axis_<ID, Element> const&, axis_<OID, Other> const&) noexcept
      {
        if constexpr(std::same_as<id_type, decltype(OID)>) return (ID == OID);
        else return false;
      }
    };

    // Print an axis : its ID, then the element it looks at (when it names one).
    template<auto ID, typename Element>
    std::ostream& operator<<(std::ostream& os, axis_<ID, Element> const&)
    {
      if constexpr(std::integral<decltype(ID)>)
      {
        if constexpr(ID < 0) os << "implicit<" << (-ID - 1) << ">";
        else os << "along<" << ID << ">";
      }
      else os << ID;

      if constexpr(!std::is_void_v<Element>) os << " (" << axis_<ID, Element>::element_size << "B)";
      return os;
    }
  } // namespace __

  /*
    Pre-made axis descriptors. These are the user-facing axis specifiers : values of the
    type-level `__::axis_` types (an unnamed element, `void`), used to spell an axes' tuple and to
    name a space's axes explicitly. A space's own axes name the element when they are built.
  */

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief The `N`-th indexed axis (a non-negative, explicit spatial axis)
    @tparam N the axis index.
  **/
  //====================================================================================================================
  template<std::int32_t N> inline constexpr __::axis_<N>      along    = {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief The implicit `N`-th axis (the negative id `-N-1`)
    @tparam N the implicit axis index.
  **/
  //====================================================================================================================
  template<std::int32_t N> inline constexpr __::axis_<-N - 1> implicit = {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief A named axis, keyed by a string-literal id
    @tparam ID the string-literal axis id.
  **/
  //====================================================================================================================
  template<kumi::str ID> inline constexpr __::axis_<ID>       axis     = {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief The field (leaf) axis — the record axis of a product kind

    It never appears in the shape or the stride : its position among the axes is what the
    storage order selects.
  **/
  //====================================================================================================================
  inline constexpr __::axis_<__::field_id>                    field    = {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Predefined named axis : the height axis
  **/
  //====================================================================================================================
  inline constexpr auto                                       height   = axis<kumi::str {"height"}>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Predefined named axis : the width axis
  **/
  //====================================================================================================================
  inline constexpr auto                                       width    = axis<kumi::str {"width"}>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Predefined named axis : the depth axis
  **/
  //====================================================================================================================
  inline constexpr auto                                       depth    = axis<kumi::str {"depth"}>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Predefined named axis : the channel axis
  **/
  //====================================================================================================================
  inline constexpr auto                                       channel = axis<kumi::str {"channel"}>;
} // namespace kwk
