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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Checks whether a type is a `kumi::tuple` of pointers

    The trait is `true` for a `kumi::tuple` whose every element models `kwk::concepts::pointer`,
    and `false` for any other type. `kwk::config::preprocess_source` tests it on the type without
    its reference and its qualifiers, so `kwk::source` takes such a tuple as an lvalue, as a
    `const` lvalue, or as an rvalue.

    @tparam T the type.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp is_pointer_tuple_v
  **/
  //====================================================================================================================
  template<typename T> inline constexpr bool is_pointer_tuple_v = false;

  template<typename... P>
  inline constexpr bool is_pointer_tuple_v<kumi::tuple<P...>> = (kwk::concepts::pointer<P> && ...);
}

namespace kwk::config
{
  //====================================================================================================================
  /**
    @brief The conversion of a `kumi::tuple` of pointers given to `kwk::source`

    Its `from` returns a base bag of three options:
      - a `tuple_option` over the pointers.
      - the record kind of the pointees.
      - a shape of one extent `kwk::_`, since a pointer names no extent.
  **/
  //====================================================================================================================
  template<typename T>
    requires(kwk::__::is_pointer_tuple_v<std::remove_cvref_t<T>>)
  struct preprocess_source<T>
  {
    template<typename Tuple> static constexpr auto from(Tuple&& t) noexcept
    {
      auto opt    = __::tuple_option {kumi::map([](auto p) { return p; }, t)};
      using opt_t = std::remove_cvref_t<decltype(opt)>;
      return kwk::options {KIWAKU_FWD(opt),
                           kwk::kind     = kwk::as<typename opt_t::element_type>(),
                           kwk::of_shape = kwk::__::shape_t {kwk::_}};
    }
  };
}
