//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/settings/source.hpp>
#include <kiwaku/concepts/range.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/concepts/pointer.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/utility/layout/shape.hpp>
#include <kumi/tuple.hpp>

namespace kwk::__
{
  //====================================================================================================================
  /*
    A source for a *product-kind* (SoA) container : a kumi tuple of per-field pointers, one over
    each `T_I`, exposed through the shared `source_pointer` / `shape_of` accessors.
  */
  //====================================================================================================================
  template<typename POINTERS> struct tuple_option;

  template<kwk::concepts::pointer... P> struct tuple_option<kumi::tuple<P...>>
  {
    using type            = kumi::tuple<P...>;
    using source_type     = kumi::tuple<P...>;
    using element_type    = kumi::tuple<std::remove_pointer_t<P>...>;
    using identifier_type = source_id;
    using label_type      = __::label_constant<kwk::str {"Source"}>;
    using pointer         = kumi::tuple<P...>;

    static constexpr auto                    label() { return label_type::value; }

    template<typename Self> constexpr auto&& operator()(this Self&& self, identifier_type const&)
    {
      using opt_t = __::copy_cvref_t<Self, tuple_option>;
      return kwk::__::forward_like<Self>(static_cast<opt_t&>(self));
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         tuple_option const&) noexcept
    {
      return os << "Source: " << kumi::typer<source_type>();
    }

    constexpr auto    data() const { return pointers_; }

    kumi::tuple<P...> pointers_;
  };

  // Tuple (struct-of-pointers) option deduction guide
  template<kwk::concepts::pointer... P>
  tuple_option(kumi::tuple<P...>) -> tuple_option<kumi::tuple<P...>>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Returns the pointers of a source with one pointer per field, as a `kumi::tuple`

    `tuple_option` is the source option of a `kumi::tuple` of pointers, one per field of a record.
    The builder calls `source_pointer` without a qualifier on the source option of a bag, and
    argument-dependent lookup selects this overload. A view's storage starts at the first pointer,
    and a table copies each field from its pointer.

    @param source the source option.
    @return the pointers, in field order.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp source_pointer_tuple
  **/
  //====================================================================================================================
  template<typename POINTERS> constexpr auto source_pointer(tuple_option<POINTERS> const& source)
  {
    return source.data();
  }
}

namespace kwk::config
{
  // The base bag : the held per-field pointers, the record kind, and the pointer's shape fact —
  // one unknown dynamic extent (a bare pointer names no extent).
  template<kwk::concepts::pointer... P> struct preprocess_source<kumi::tuple<P...>>
  {
    static constexpr auto from(kumi::tuple<P...> t) noexcept
    {
      auto opt    = __::tuple_option {kumi::map([](auto p) { return p; }, t)};
      using opt_t = std::remove_cvref_t<decltype(opt)>;
      return kwk::options {KIWAKU_FWD(opt),
                           kwk::kind     = kwk::as<typename opt_t::element_type>(),
                           kwk::of_shape = kwk::__::shape_t {kwk::_}};
    }
  };

  template<kwk::concepts::pointer... P> struct preprocess_source<kumi::tuple<P...>&>
  {
    static constexpr auto from(kumi::tuple<P...>& t) noexcept
    {
      auto opt    = __::tuple_option {kumi::map([](auto p) { return p; }, t)};
      using opt_t = std::remove_cvref_t<decltype(opt)>;
      return kwk::options {KIWAKU_FWD(opt),
                           kwk::kind     = kwk::as<typename opt_t::element_type>(),
                           kwk::of_shape = kwk::__::shape_t {kwk::_}};
    }
  };

  template<kwk::concepts::pointer... P> struct preprocess_source<kumi::tuple<P...> const&>
  {
    static constexpr auto from(kumi::tuple<P...> const& t) noexcept
    {
      auto opt    = __::tuple_option {kumi::map([](auto p) { return p; }, t)};
      using opt_t = std::remove_cvref_t<decltype(opt)>;
      return kwk::options {KIWAKU_FWD(opt),
                           kwk::kind     = kwk::as<typename opt_t::element_type>(),
                           kwk::of_shape = kwk::__::shape_t {kwk::_}};
    }
  };
}
