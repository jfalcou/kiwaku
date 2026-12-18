//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/traits/stage_traits.hpp>
#include <kiwaku/utility/accessor/recursion.hpp>
#include <kiwaku/utility/layout.hpp>

namespace kwk
{
  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief The option that gives a boundary to a collection, which `kwk::bounds` returns

      The class derives from the rule and is the boundary stage of the pipeline, with the call
      operator and the member `domain` of the rule. `kwk::is_restriction_v` and
      `kwk::is_extension_v` of the option are the traits `is_restriction_leaf_v` and
      `is_extension_leaf_v` of the rule.

      @tparam T the class of the rule.
    **/
    //==================================================================================================================
    template<typename T> struct boundary_option : T
    {
      using element_type    = T;
      using type            = boundary_option<T>;
      using identifier_type = boundary_id;
      using label_type      = __::label_constant<kwk::str {"Boundary Conditions"}>;
      using T::operator();

      template<typename Self> constexpr auto&& operator()(this Self&& self, identifier_type const&)
      {
        using boundary_t = __::copy_cvref_t<Self, boundary_option>;
        return kwk::__::forward_like<Self>(static_cast<boundary_t&>(self));
      }

      static constexpr auto label() { return label_type::value; }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           boundary_option const&) noexcept
      {
        return os << label << kumi::typer<T>();
      }
    };

    //! @ingroup kiwaku_developer_accessor
    //! @brief Whether a rule given to `kwk::bounds` maps every position into the extents, `false`
    //!        unless specialized
    template<typename T> inline constexpr bool is_restriction_leaf_v = false;
    //! @ingroup kiwaku_developer_accessor
    //! @brief Whether a rule given to `kwk::bounds` widens the extents, `false` unless specialized
    template<typename T> inline constexpr bool is_extension_leaf_v   = false;
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Builds a boundary stage from a rule strategy.

    A rule maps `(position, shape)` leaf-wise and reports its identity window via
    `domain(shape)` — static when type-only, const when stateful.

    @tparam T the rule strategy type.
    @param t the rule value to store ; default-constructed when omitted.
    @return the boundary option wrapping the rule.
  **/
  //====================================================================================================================
  template<typename T> constexpr __::boundary_option<T> bounds(T t = {})
  {
    return __::boundary_option<T> {t};
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief The identity window of a boundary condition.

    The `{ base, box }` region a rule maps to itself : base 0 (restriction) or -N (`extend<N>`),
    box the identity length E or E + 2N per axis. Inside the window needs no boundary logic.
  **/
  //====================================================================================================================
  template<kumi::concepts::product_type Base,
           kwk::concepts::shape         Shape,
           kwk::concepts::stride        Stride>
  struct window
  {
    Base                       base;
    kwk::layout<Shape, Stride> box;
  };

  template<kumi::concepts::product_type Base,
           kwk::concepts::shape         Shape,
           kwk::concepts::stride        Stride>
  window(Base, kwk::layout<Shape, Stride>) -> window<Base, Shape, Stride>;

  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief Builds the window of the positions that a boundary accepts

      The box of the window is a set of positions and describes no memory, so its stride has the
      step 1 along every axis.

      @param base the first accepted position, a coordinate per axis.
      @param lengths the number of accepted positions along each axis.
      @return a `kwk::window` of base `base`, whose box is a layout of shape `lengths`.
    **/
    //==================================================================================================================
    template<kumi::concepts::product_type Base, kumi::concepts::product_type Lengths>
    constexpr auto make_window(Base base, Lengths lengths)
    {
      auto ones = __::map_position(lengths, [](auto) { return kwk::fixed<1>; });
      return kwk::window {
          base, kwk::layout {as_shape(lengths), as_stride(ones)}
      };
    }

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief Builds the window of a boundary from the extents of a shape

      @param sh the shape.
      @param origin the function that returns the first accepted position along an axis from the
             extent of that axis.
      @param length the function that returns the number of accepted positions along an axis from
             the extent of that axis.
      @return the `kwk::window` that `make_window` builds from both results, nested as the shape.
    **/
    //==================================================================================================================
    template<kwk::concepts::shape Shape, typename OriginF, typename LengthF>
    constexpr auto identity_window(Shape const& sh, OriginF origin, LengthF length)
    {
      return __::make_window(__::map_position(sh, origin), __::map_position(sh, length));
    }
  }

  // A wrapped option's boundary role is its rule's leaf role (the false default from
  // stage_traits.hpp otherwise).
  template<typename T>
  inline constexpr bool is_restriction_v<kwk::__::boundary_option<T>> =
      kwk::__::is_restriction_leaf_v<T>;
  template<typename T>
  inline constexpr bool is_extension_v<kwk::__::boundary_option<T>> =
      kwk::__::is_extension_leaf_v<T>;
} // namespace kwk
