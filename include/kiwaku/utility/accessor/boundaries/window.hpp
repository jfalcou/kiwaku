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

    // Leaf-role keys : false by default, specialized by the projection rules (restrictions.hpp) and
    // the widening rules (extensions.hpp).
    template<typename T> inline constexpr bool is_restriction_leaf_v = false;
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
    // Assemble a window from a base and per-leaf lengths : the unit stride keeps the box an *index*
    // domain, not a physical memory layout.
    template<kumi::concepts::product_type Base, kumi::concepts::product_type Lengths>
    constexpr auto make_window(Base base, Lengths lengths)
    {
      auto ones = __::map_position(lengths, [](auto) { return kwk::fixed<1>; });
      return kwk::window {
          base, kwk::layout {as_shape(lengths), as_stride(ones)}
      };
    }

    // Assemble the identity window from per-leaf origin/length transforms : `origin` and
    // `length` are leaf maps over the (possibly nested) shape.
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
