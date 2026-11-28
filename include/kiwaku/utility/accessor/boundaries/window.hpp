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
      using label_type      = kumi::str;
      using T::operator();

      template<typename Self> constexpr auto&& operator()(this Self&& self, identifier_type const&)
      {
        using boundary_t = __::copy_cvref_t<Self, boundary_option>;
        return std::forward_like<Self>(static_cast<boundary_t&>(self));
      }

      static constexpr label_type label() { return kumi::str {"Boundary Conditions"}; }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           boundary_option const&) noexcept
      {
        return os << label << kumi::_::typer<T>();
      }
    };

    // Leaf-role opt-in keys. A boundary option is a restriction or an extension according to the
    // strategy it wraps : `is_restriction_leaf_v` is specialized true by the projection rules
    // (clamp / wrap / mirror) in restrictions.hpp, `is_extension_leaf_v` by the domain-widening
    // rules (extend / halo) in extensions.hpp. Both default to false here, next to the option
    // wrapper they classify.
    template<typename T> inline constexpr bool is_restriction_leaf_v = false;
    template<typename T> inline constexpr bool is_extension_leaf_v   = false;
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Builds a boundary stage from a rule strategy.

    A rule is a type with `operator()(position, shape)` mapping every index leaf onto a physical
    one, plus a `domain(shape)` reporting the identity window (the region where the rule is the
    identity) — a static member when the window is type-only, a const member when it depends on
    the rule's own values (a dynamic ghost width). `bounds` wraps it into the boundary option the
    view and the settings consume.

    @tparam T the rule strategy type.
    @param t the rule value to store (a stateful rule carries it, e.g. a dynamic ghost width) ;
            default-constructed when omitted.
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

    The translated `{ base, box }` over which a boundary condition maps every index to itself.
    `base` is the per-leaf origin (0 for a restriction, -N for `extend<N>`) and `box` is the
    unit-strided layout whose shape is the identity length along each axis (the extent E for a
    restriction, E + 2N for `extend<N>`). Algorithms query `domain(extent) -> window` to decide on
    the boundaries : any index inside the window needs no boundary logic, any index outside it must
    be run through the rule's `operator()`.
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
    // Assemble a window from an already-computed base and per-leaf lengths. The unit stride
    // keeps the box an *index* domain (each close point is enumerated per axis and then addressed
    // through the real stride by the accessor), not a physical memory layout.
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

  // The boundary role of a wrapped option is the leaf role of the strategy it carries : a
  // `boundary_option` is a restriction when its rule opts into `is_restriction_leaf_v`, an
  // extension when its rule opts into `is_extension_leaf_v` — both specified by the rule's home
  // header. An unrelated type keeps the false default from stage_traits.hpp.
  template<typename T>
  inline constexpr bool is_restriction_v<kwk::__::boundary_option<T>> =
      kwk::__::is_restriction_leaf_v<T>;
  template<typename T>
  inline constexpr bool is_extension_v<kwk::__::boundary_option<T>> =
      kwk::__::is_extension_leaf_v<T>;
} // namespace kwk
