//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/concepts/range.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/source/source_option.hpp>
#include <kiwaku/utility/range.hpp>

#include <ranges>

namespace kwk::__
{
  template<kwk::concepts::contiguous_static_range R>
  struct array_option : source_option<container_base_t<R>>
  {
    using type        = R;
    using source_type = std::remove_cvref_t<R>;
    using base        = source_option<container_base_t<R>>;
    using value_type  = std::remove_cvref_t<container_member_t<R>>;

    constexpr array_option()
        : base {nullptr}
    {
    }

    constexpr array_option(source_type& r)
        : base {container_base_address(r)}
    {
    }

    constexpr array_option(source_type const& r)
        : base {container_base_address(r)}
    {
    }

    constexpr array_option(source_type&& r)
        : base {container_base_address(r)}
    {
    }

    static constexpr auto size = static_cast<std::size_t>(container_shape_v<R>.size());

    template<typename Self>
    constexpr auto&& operator()(this Self&& self, base::identifier_type const&)
    {
      using array_t = __::copy_cvref_t<Self, array_option>;
      return kwk::__::forward_like<Self>(static_cast<array_t&>(self));
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         array_option const&) noexcept
    {
      return os << "Source: " << kumi::typer<source_type>();
    }
  };

  // Array option deduction guide
  template<kwk::concepts::contiguous_static_range R> array_option(R&& r) -> array_option<R>;

  template<kwk::concepts::contiguous_static_range R>
  inline constexpr bool expiring_source_v<array_option<R>> = !std::ranges::borrowed_range<R>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief True for the source option of an array of arrays, and false for any other type

    @tparam S the source option type.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp nested_array_source_v
  **/
  //====================================================================================================================
  template<typename S> inline constexpr bool nested_array_source_v = false;
  template<kwk::concepts::contiguous_static_range R>
  inline constexpr bool nested_array_source_v<array_option<R>> =
      std::remove_cvref_t<decltype(container_shape_v<R>)>::ndim > 1;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Returns the pointer to the first element of an array source

    `array_option` is the source option of a C array, a `std::array`, or a `std::span<T, N>`. The
    builder calls `source_pointer` without a qualifier on the source option of a bag, and
    argument-dependent lookup selects this overload. The storage of a view starts at the pointer,
    and a table copies its elements from it.

    @param source the source option.
    @return the pointer to the first element.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp source_pointer_array
  **/
  //====================================================================================================================
  template<typename T> constexpr auto source_pointer(array_option<T> const& source)
  {
    return source.data();
  }
}

namespace kwk::config
{
  template<kwk::concepts::contiguous_static_range R> struct preprocess_source<R>
  {
    // The base bag : the held array, its element kind, and its static shape (the container's).
    static constexpr auto from(R&& r) noexcept
    {
      auto opt    = __::array_option {KIWAKU_FWD(r)};
      using opt_t = std::remove_cvref_t<decltype(opt)>;
      return kwk::options {KIWAKU_FWD(opt),
                           kwk::kind     = kwk::as<typename opt_t::element_type>(),
                           kwk::of_shape = container_shape_v<typename opt_t::type>};
    }
  };
}
