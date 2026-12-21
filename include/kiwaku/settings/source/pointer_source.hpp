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
#include <kiwaku/concepts/pointer.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/settings/source/source_option.hpp>
#include <kiwaku/utility/layout/shape.hpp>

namespace kwk::__
{
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief The source option that stores a pointer

    The member `data()` returns the pointer, and `value_type` is the type it points to.
    In `pointer_option {p}`, the compiler deduces `P` from the pointer `p`, which may point to a
    `const` type. The [base bag](@ref kwk_dev_builder_sources) of a pointer contains the option,
    the pointee as the kind, and a shape whose extent is `kwk::_`. The builder creates such an
    option for a view at an offset in a collection with a scalar kind, and the base bag of a new
    source type can contain it. Since the option has no size, the builder checks no shape against
    it.

    @tparam P the pointer type.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp pointer_option
  **/
  //====================================================================================================================
  template<kwk::concepts::pointer P> struct pointer_option : source_option<std::remove_pointer_t<P>>
  {
    using type        = P;
    using source_type = std::remove_cvref_t<P>;
    using base        = source_option<std::remove_pointer_t<P>>;
    using value_type  = std::remove_pointer_t<source_type>;

    template<typename Self>
    constexpr auto&& operator()(this Self&& self, base::identifier_type const&)
    {
      using pointer_t = __::copy_cvref_t<Self, pointer_option>;
      return kwk::__::forward_like<Self>(static_cast<pointer_t&>(self));
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         pointer_option const&) noexcept
    {
      return os << "Source: " << kumi::typer<source_type>();
    }
  };

  // Pointer option deduction guide
  template<kwk::concepts::pointer P> pointer_option(P p) -> pointer_option<P>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Returns the pointer that a pointer source stores

    `pointer_option` is the source option of a pointer. The builder calls `source_pointer`
    without a qualifier on the source option of a bag, and argument-dependent lookup selects this
    overload. The storage of a view starts at the pointer, and a table copies its elements from
    it.

    @param source the source option.
    @return the pointer.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp source_pointer_pointer
  **/
  //====================================================================================================================
  template<typename P> constexpr auto source_pointer(pointer_option<P> const& source)
  {
    return source.data();
  }

}

namespace kwk::config
{
  template<kwk::concepts::pointer P> struct preprocess_source<P>
  {
    // The base bag : the held pointer, the pointee's kind, and the pointer's shape fact — one
    // unknown dynamic extent (a bare pointer names no extent).
    static constexpr auto from(P p) noexcept
    {
      // `P` may carry a reference (an lvalue pointer binds `T = int*&`) : the held pointer and
      // its pointee kind are the cv-ref-stripped value, the `pointer_option`'s deduction guide
      // does the same on the by-value copy.
      using ptr_t = std::remove_cvref_t<P>;
      using T     = std::remove_pointer_t<ptr_t>;
      return kwk::options {kwk::__::pointer_option {p},
                           kwk::kind     = kwk::as<T>(),
                           kwk::of_shape = kwk::__::shape_t {kwk::_}};
    }
  };
}
