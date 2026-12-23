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
#include <kiwaku/concepts/layout.hpp>
#include <kiwaku/detail/abi.hpp>
#include <kiwaku/detail/self_property.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/utility/layout/axis.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <tuple>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    // Identifier of the AXES option : self-contained (stateless) value object, passed through
    // verbatim by `operator=` (the `topology_id` pattern).
    struct axes_id : kumi::identifier<axes_id>
    {
      template<typename T> constexpr auto operator=(T&& t) const noexcept { return KIWAKU_FWD(t); }

      friend constexpr auto               to_str(axes_id) { return kwk::str {"Axes"}; }
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief Axes of a collection

      Every collection has [axes](@ref kwk_dev_layout_axes) in addition to its layout. The
      [builder](@ref kwk_dev_builder) takes them from the option `kwk::of_axes`, or uses the type
      `as_axes_t` of the shape. For a collection `c` of type `C`, `c->axes()` returns its axes, of
      type `kwk::axes_of_t<C>`.

      The class lists one axis type per flat axis. It is empty and is a product type for `kumi`.
      `get<I>` returns a default-constructed axis of the type at `I`, and `axes()` returns the
      object itself. The static member `naxes` is the number of axes, and the type `axes_list` is
      a `kumi::tuple` of their types.
      `kwk::axes` is the public alias of the class.

      @tparam Axes the type of each axis.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp axes_t
    **/
    //==================================================================================================================
    template<typename... Axes> struct axes_t : self_property<axes_t<Axes...>, axes_id>
    {
      using type                         = axes_t;

      // The axis list as a type-level tuple : the kumi product the protocol runs over.
      using axes_list                    = kumi::tuple<Axes...>;

      static constexpr std::size_t naxes = sizeof...(Axes);

      constexpr axes_t()                 = default;

      //================================================================================================================
      // The I-th axis, as its (empty) value : found by ADL, the product's element access.
      //================================================================================================================
      template<std::size_t I> KIWAKU_ABI friend constexpr auto get(axes_t const&) noexcept
      {
        return kumi::element_t<I, axes_t> {};
      }

      //================================================================================================================
      /*
        Exposes the axes as their own property.

        The self-describing option : `axes()` exposes its own value, so a collection reads the
        axes uniformly through `axes()`.
      */
      //================================================================================================================
      template<typename Self>
      [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) axes(this Self&& self) noexcept
      {
        using self_t = std::
            conditional_t<std::is_const_v<std::remove_reference_t<Self>>, axes_t const, axes_t>;
        return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
      }
    };

    // Lift the slot pack to the `axes_t` that carries it : one indexed axis per flat extent,
    // the `std::int32_t` NTTP the `along<N>` pre-mades use, so inference yields exactly the
    // hand-written axis type.
    template<typename Seq> struct as_axes_of;
    template<std::size_t... I> struct as_axes_of<std::index_sequence<I...>>
    {
      using type = axes_t<axis_<static_cast<std::int32_t>(I)>...>;
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief Axes of a shape: one indexed axis per flat extent, numbered from 0

      The alias is `axes_t<axis_<0>, ..., axis_<n - 1>>` for a shape of `n` flat extents, with
      identifiers of type `std::int32_t`. This type is the identifier type of `kwk::along`. The
      alias depends on the number of flat extents alone, so a static and a run-time extent give
      the same axes. A collection built without the option `kwk::of_axes` receives these axes from
      the [builder](@ref kwk_dev_builder).

      @tparam Shp the type of the shape.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp as_axes_t
    **/
    //==================================================================================================================
    template<concepts::shape Shp>
    using as_axes_t = typename as_axes_of<std::make_index_sequence<Shp::flat_ndim>>::type;

  } // namespace __

  //================================================================================================================
  /**
    @ingroup settings-shape
    @brief Setting for the axes of a KIWAKU container

    The space's spatial axes, carried when a field view cannot re-derive the parent's geometry.

    ## Example:
    @include doc/layout.cpp
  **/
  //================================================================================================================
  inline constexpr __::axes_id of_axes {};
} // namespace kwk

//====================================================================================================================
// The kumi product protocol over the axes : `kwk::__::axes_t` as a kumi product of axis types,
// so the kumi algorithms manipulate them.
//====================================================================================================================
#if !defined(KIWAKU_DOXYGEN_INVOKED)
template<typename... Axes>
struct std::tuple_size<kwk::__::axes_t<Axes...>>
    : std::integral_constant<std::size_t, sizeof...(Axes)>
{
};

template<std::size_t I, typename... Axes> struct std::tuple_element<I, kwk::__::axes_t<Axes...>>
{
  using type = std::tuple_element_t<I, std::tuple<Axes...>>;
};

template<typename... Axes> struct kumi::builder<kwk::__::axes_t<Axes...>>
{
  using type                        = kwk::__::axes_t<Axes...>;

  // The axes product rebuilt from its element types.
  template<typename... As> using to = kwk::__::axes_t<std::remove_cvref_t<As>...>;

  // The product holds no state : every construction is the same empty value.
  template<typename... Args> [[nodiscard]] KUMI_ABI static constexpr auto make(Args&&...)
  {
    return type {};
  }

  template<typename... Args> [[nodiscard]] KUMI_ABI static constexpr auto build(Args&&...)
  {
    return type {};
  }
};
#endif

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Alias for the axes type (natural name of the property)

    One axis per flat extent of the shape (slowest to fastest).

    @tparam Axes the axis types making up the arrangement (the pre-made descriptors are
    `kwk::along`, `kwk::implicit` and `kwk::axis`).
  **/
  //====================================================================================================================
  template<typename... Axes> using axes = __::axes_t<Axes...>;
} // namespace kwk
