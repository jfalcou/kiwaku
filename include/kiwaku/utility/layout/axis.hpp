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
    /*
      The field (leaf) axis' ID : the record axis of a product kind. The axes of a product space
      are the space's spatial axes plus this one extra axis, which carries the record. It never
      appears in the shape or the stride — it lives in the axes alone, and its position among the
      axes (first / penultimate / last) is what the storage order selects.
    */
    inline constexpr kumi::str field_id = kumi::str {"field"};

    /*
      A single axis : a pure, TYPE-LEVEL descriptor of one mode of a space's arrangement.

      An axis is named by an ID — either an integer (an *indexed* axis, `along<N>` / the implicit
      `implicit<N>`) or a string literal (a *named* axis, `axis<"height">`). It carries the element
      type it looks at (`Element`) as its static byte fact (`sizeof`), so the axes, living
      alongside the shape, are the home of the static layout information a space needs.

      An axis is a type : it holds no runtime state. `Element = void` marks a descriptor that does
      not yet name its element (the pre-made `along` / `axis` / `field` constants); a space's axes
      name it when they are built from the space's element kind.

      The field axis is recognised by its ID (`field_id`), not by its position : `is_field` is a
      fact of the axis' own identity, so the axes' tuple can find it wherever the storage order
      has placed it.
    */
    template<auto ID, typename Element = void> struct axis_
    {
      using id_type                    = decltype(ID);
      using element_type               = Element;

      // Whether the ID is an integer (an indexed axis) or a string literal (a named axis).
      static constexpr bool is_indexed = std::integral<id_type>;
      static constexpr bool is_named   = !is_indexed;

      // Whether this is the field (leaf) axis — the record axis of a product kind. Only a named
      // ID can be the field's : the comparison is `if constexpr`-guarded so an indexed axis never
      // forms the (ill-formed) integer-vs-string comparison.
      static constexpr bool is_field   = []()
      {
        if constexpr(is_named) return ID == field_id;
        else return false;
      }();

      // The axis' static byte fact : the size of the element it looks at. A void element (an
      // unnamed descriptor) reports size 0 — read through `if constexpr` : `sizeof(void)` is
      // ill-formed even in a discarded ternary branch.
      static constexpr std::size_t element_size = []()
      {
        if constexpr(std::is_void_v<Element>) return std::size_t {0};
        else return sizeof(Element);
      }();

      // The axis' COUNT : its radix in the space's layout tree — how many record elements one
      // step of this axis groups. A spatial axis groups ONE record element (1) ; the field axis
      // groups the WHOLE record (the leaf count of the record it names : 4 for an RGBA pixel).
      // The flat axes list is the layout tree unrolled, and the byte readout walks it using these
      // counts — so the count is what makes the walk uniform. Derived, never stored : the field
      // count IS the record's leaf count (a kumi fact of the element it names), a void element
      // reports 0.
      static constexpr std::size_t count = []()
      {
        if constexpr(std::is_void_v<Element>) return std::size_t {0};
        else if constexpr(is_field) return leaf_count_v<Element>;
        else return std::size_t {1};
      }();

      constexpr axis_() = default;

      // Two axes are the same axis when their IDs are (the element they look at does not change
      // the axis' identity).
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

    A pre-made axis descriptor (an unnamed element, `void`) naming the explicit spatial axis
    `N` of a space's arrangement.

    @tparam N the axis index.
  **/
  //====================================================================================================================
  template<std::int32_t N> inline constexpr __::axis_<N>      along    = {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief The implicit `N`-th axis (the negative id `-N-1`)

    A pre-made axis descriptor naming the `N`-th axis from the innermost end of a space's
    arrangement (its id is the negative value `-N - 1`).

    @tparam N the implicit axis index.
  **/
  //====================================================================================================================
  template<std::int32_t N> inline constexpr __::axis_<-N - 1> implicit = {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief A named axis, keyed by a string-literal id

    A pre-made axis descriptor (an unnamed element, `void`) keyed by the string-literal id `ID`.

    @tparam ID the string-literal axis id.
  **/
  //====================================================================================================================
  template<kumi::str ID> inline constexpr __::axis_<ID>       axis     = {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief The field (leaf) axis — the record axis of a product kind

    The pre-made descriptor of the axis that carries the record of a product kind. It never
    appears in the shape or the stride : its position among the axes is what the storage order
    selects.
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
