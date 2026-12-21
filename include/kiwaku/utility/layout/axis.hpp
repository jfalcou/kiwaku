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

#include <concepts>
#include <cstdint>
#include <ostream>

namespace kwk
{
  namespace __
  {
    /*
      A single axis : a pure, TYPE-LEVEL descriptor of one SPATIAL mode of a space's arrangement.

      An axis is named by an ID — either an integer (an *indexed* axis, `along<N>` / the implicit
      `implicit<N>`) or a string literal (a *named* axis, `axis<"height">`). It holds no runtime
      state and no element.

      The axes are the space's SPATIAL identity (one per shape extent) : the element a space
      looks at and its byte structure are the topology's business (the bundle's kind, the fiber's
      element, the trivialization's steps), never the axes'.
    */
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief Axis of a collection, described by an identifier

      The class is empty. An integral identifier gives an indexed axis, for which `is_indexed` is
      true. Any other identifier, such as a string literal, gives a named axis, for which
      `is_named` is true. Two axes are equal if their identifiers have the same type and value, so
      an indexed axis never equals a named axis. `operator<<` writes `along<2>` for the identifier
      2, `implicit<0>` for -1, and `'height'` for `kwk::height`.

      `kwk::along`, `kwk::implicit`, and `kwk::axis` are objects of the class. The
      [axes](@ref kwk_dev_layout_axes) of a collection list one axis type per flat axis.

      @tparam ID the axis identifier.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp axis_
    **/
    //==================================================================================================================
    template<auto ID> struct axis_
    {
      using id_type                    = decltype(ID);

      // Whether the ID is an integer (an indexed axis) or a string literal (a named axis).
      static constexpr bool is_indexed = std::integral<id_type>;
      static constexpr bool is_named   = !is_indexed;

      constexpr axis_()                = default;

      // Two axes are the same axis when their IDs are.
      template<auto OID>
      friend constexpr bool operator==(axis_<ID> const&, axis_<OID> const&) noexcept
      {
        if constexpr(std::same_as<id_type, decltype(OID)>) return (ID == OID);
        else return false;
      }
    };

    // Print an axis : its ID.
    template<auto ID> std::ostream& operator<<(std::ostream& os, axis_<ID> const&)
    {
      if constexpr(std::integral<decltype(ID)>)
      {
        if constexpr(ID < 0) os << "implicit<" << (-ID - 1) << ">";
        else os << "along<" << ID << ">";
      }
      else os << ID;

      return os;
    }
  } // namespace __

  /*
    Pre-made axis descriptors. These are the user-facing axis specifiers : values of the
    type-level `__::axis_` types, used to spell an axes' tuple and to name a space's axes
    explicitly.
  */

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief The `N`-th indexed axis (a non-negative, explicit spatial axis)

    A pre-made axis descriptor naming the explicit spatial axis `N` of a space's arrangement.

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

    A pre-made axis descriptor keyed by the string-literal id `ID`.

    @tparam ID the string-literal axis id.
  **/
  //====================================================================================================================
  template<kumi::str ID> inline constexpr __::axis_<ID>       axis     = {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Predefined named axis : the height axis
  **/
  //====================================================================================================================
  inline constexpr auto                                       height   = axis<kwk::str {"height"}>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Predefined named axis : the width axis
  **/
  //====================================================================================================================
  inline constexpr auto                                       width    = axis<kwk::str {"width"}>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Predefined named axis : the depth axis
  **/
  //====================================================================================================================
  inline constexpr auto                                       depth    = axis<kwk::str {"depth"}>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Predefined named axis : the channel axis
  **/
  //====================================================================================================================
  inline constexpr auto                                       channel  = axis<kwk::str {"channel"}>;
} // namespace kwk
