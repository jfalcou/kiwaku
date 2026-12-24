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
      @brief Option that gives a boundary to a collection and that `kwk::bounds` returns

      The class is the boundary stage of the pipeline. It derives from the rule and inherits the
      rule's call operator and member `domain`. For the option, `kwk::is_restriction_v` equals
      `is_restriction_leaf_v` for the rule, and `kwk::is_extension_v` equals `is_extension_leaf_v`
      for the rule.

      An object of the class is its own [option](@ref kwk_dev_builder_options), so a collection
      built with `kwk::clamp` alone has the boundary of `kwk::boundary = kwk::clamp`. The
      identifier `kwk::boundary` accepts an object of this class and no other, and the
      [builder](@ref kwk_dev_builder) places it before the sink of the pipeline.

      @tparam T the rule class.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp boundary_option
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
        return os << label() << ": " << kumi::typer<T>();
      }
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief Whether a rule given to `kwk::bounds` maps every position into the extents, `false`
             unless specialized

      For a `boundary_option`, `kwk::is_restriction_v` has the value of this trait for the option's
      rule. This trait is true for `clamp_t`, `wrap_t`, and `mirror_t`. The member `domain` of a
      pipeline reads the `domain` of a boundary only when this trait or `is_extension_leaf_v` is
      true for its rule.

      @tparam T the rule class.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp is_restriction_leaf_v
    **/
    //==================================================================================================================
    template<typename T> inline constexpr bool is_restriction_leaf_v = false;
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_accessor
      @brief Whether a rule given to `kwk::bounds` widens the extents, `false` unless specialized

      For a `boundary_option`, `kwk::is_extension_v` has the value of this trait for the option's
      rule. This trait is true for `kwk::extend_t` and for `halo_t`, which is the rule class of
      `kwk::halo`. The member `domain` of a pipeline reads the `domain` of a boundary only when this
      trait or `is_restriction_leaf_v` is true for its rule.

      @tparam T the rule class.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp is_extension_leaf_v
    **/
    //==================================================================================================================
    template<typename T> inline constexpr bool is_extension_leaf_v   = false;
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Returns the boundary stage of a rule, the value that the option `kwk::boundary` takes

    The rule class defines a call operator, which maps a position and a shape to coordinates axis
    by axis. It also defines a `static` or `const` member `domain(shape)`, which returns the
    `kwk::window` of the positions that the rule maps to themselves. `kwk::clamp`, `kwk::wrap`, and
    `kwk::mirror` are the results of `bounds` for the library rules.

    @tparam T the rule class.
    @param t the rule, a default-constructed `T` when omitted.
    @return the `kwk::__::boundary_option` of the rule.

    ## Example:
    @snippet{trimleft} doc/developer/accessor_internals.cpp boundary_option
  **/
  //====================================================================================================================
  template<typename T> constexpr __::boundary_option<T> bounds(T t = {})
  {
    return __::boundary_option<T> {t};
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief The box of the positions that a boundary or a pipeline accepts

    The aggregate has two members: the tuple `base` is the first position, and the shape of the
    layout `box` gives the number of positions along each axis. For a boundary and for a
    `kwk::pipeline`, the member `domain` returns a window, which `kwk::__::make_window` and
    `kwk::__::identity_window` build. A boundary maps each position of this window to itself.

    @tparam Base the type of the first position.
    @tparam Shape the shape of the box.
    @tparam Stride the stride of the box.

    ## Example:
    @snippet{trimleft} doc/developer/accessor_internals.cpp make_window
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
      @brief Builds the `kwk::window` of the positions that a boundary accepts

      The box of the window is a set of positions and describes no memory, so its stride is 1
      along every axis. `identity_window` calls it with the results of its two functions,
      and `kwk::extend_t` calls it for a halo that has one width per axis.

      @param base the first accepted position, a coordinate per axis.
      @param lengths the number of accepted positions along each axis.
      @return a `kwk::window` of base `base`, whose box is a layout of shape `lengths`.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp make_window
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
      @brief Builds the `kwk::window` of a boundary from the extents of a shape

      The `domain` of a restriction calls it with the first position 0 and the extent as the
      length, and a pipeline without a boundary does the same for the window of the shape. The
      `domain` of `kwk::extend_t` with a single width calls it with the opposite of the width as
      the first position, and the extent plus twice the width as the length.

      @param sh the shape.
      @param origin the function that returns the first accepted position along an axis from the
             extent of that axis.
      @param length the function that returns the number of accepted positions along an axis from
             the extent of that axis.
      @return the `kwk::window` that `make_window` builds from both results, nested like the shape.

      ## Example:
      @snippet{trimleft} doc/developer/accessor_internals.cpp identity_window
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
