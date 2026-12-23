//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <initializer_list>
#include <iterator>
#include <cstddef>
#include <utility>
#include <kiwaku/configuration.hpp>
#include <kiwaku/detail/abi.hpp>
#include <kiwaku/settings/kind.hpp>
#include <kiwaku/settings/options.hpp>
#include <kiwaku/utility/layout/shape.hpp>
#include <kiwaku/settings/source/source_option.hpp>

namespace kwk::__
{
  //====================================================================================================================
  // Traits over (possibly deeply nested) std::initializer_list types.
  //====================================================================================================================
  // Whether `T` is some std::initializer_list<E>.
  template<typename T> inline constexpr bool is_initializer_list_v = false;
  template<typename E> inline constexpr bool is_initializer_list_v<std::initializer_list<E>> = true;

  // The element type carried by an initializer_list (recursively peeled to the innermost leaf).
  template<typename T> struct il_element
  {
    using type = T;
  };
  template<typename E> struct il_element<std::initializer_list<E>>
  {
    using type = typename il_element<E>::type;
  };

  //`il_element_t<T>` : innermost (non-initializer_list) element type.
  template<typename T> using il_element_t = typename il_element<std::remove_cvref_t<T>>::type;

  // Nesting depth of an initializer_list type (0 for a leaf) : counts levels, unlike
  // `il_element_t`.
  template<typename T> inline constexpr std::size_t il_rank_v = 0;
  template<typename E>
  inline constexpr std::size_t              il_rank_v<std::initializer_list<E>> = 1 + il_rank_v<E>;

  //====================================================================================================================
  // Recursive shape derivation + rectangularity validation.
  //====================================================================================================================
  // All-zero dynamic shape for an empty list : its extent is unreadable, its rank fixed by the
  // type.
  template<std::size_t Rank> constexpr auto il_zero_shape()
  {
    return []<std::size_t... I>(std::index_sequence<I...>)
    {
      return kwk::shape<((void)I, kwk::_)...> {((void)I, std::size_t {0})...};
    }(std::make_index_sequence<Rank> {});
  }

  // Prefix a runtime extent onto an existing shape (a nested list's outer layer).
  template<typename S> constexpr auto il_grow_shape(std::size_t n, S const& inner)
  {
    return kumi::apply([ & ](auto&&... dims) { return kwk::__::shape_t {n, KIWAKU_FWD(dims)...}; },
                       inner);
  }

  // Recursively derives the N-D shape : every sibling must share the inner shape (rectangularity) ;
  // rank `il_rank_v<E>`, extents dynamic.
  template<typename E>
  auto il_shape(std::initializer_list<E> const& il) -> decltype(il_zero_shape<1 + il_rank_v<E>>())
  {
    std::size_t const n = il.size();

    if constexpr(is_initializer_list_v<E>)
    {
      if(n == 0) return il_zero_shape<1 + il_rank_v<E>>();

      auto base = il_shape(*il.begin());
      for(auto it = std::next(il.begin()); it != il.end(); ++it)
        KIWAKU_ASSUME(il_shape(*it) == base,
                      "[KIWAKU] - initializer-list source must be rectangular");

      return il_grow_shape(n, base);
    }
    else return kwk::__::shape_t {n};
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Returns the element of a nested initializer list at a position, one index per level,
           whatever the table's storage order

    @tparam I the level at which the walk starts, 0 by default.
    @param il the list.
    @param pos the position, a `kumi::tuple` with one index per level.
    @return a reference to the element.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp il_at
  **/
  //====================================================================================================================
  template<std::size_t I = 0, typename E, typename Pos>
  constexpr auto const& il_at(std::initializer_list<E> const& il, Pos const& pos)
  {
    auto const& element = il.begin()[ static_cast<std::size_t>(kumi::get<I>(pos)) ];
    if constexpr(is_initializer_list_v<E>) return il_at<I + 1>(element, pos);
    else return element;
  }

  //====================================================================================================================
  // il_option : the source option behind the braced initializer-list construction.
  //====================================================================================================================
  // Borrows the (rvalue-only) braced list : no materialized buffer, no `preprocess_source` —
  // `kwk::source = <il>` is a compile error, no view can form over it. Holds no derived state :
  // the as-written shape is derived on demand by `shape_of` (which runs the rectangularity
  // check) whenever the builder asks for it.
  template<typename E> struct il_option : source_option<il_element_t<E>>
  {
    using type        = E;
    using source_type = std::initializer_list<E>;
    using base        = source_option<il_element_t<E>>;
    using value_type  = il_element_t<E>;

    constexpr il_option()
        : base {nullptr}
    {
    }

    constexpr il_option(std::initializer_list<E> il)
        : base {nullptr}
        , list_(il)
    {
    }

    template<typename Self>
    constexpr auto&& operator()(this Self&& self, base::identifier_type const&)
    {
      using self_t = __::copy_cvref_t<Self, il_option>;
      return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         il_option const&) noexcept
    {
      return os << "Source: " << kumi::typer<source_type>();
    }

    // Exposed via the shared ADL `shape_of` (below) ; `drop_field_axis` recovers the record shape
    // for a product kind.

    std::initializer_list<E> list_;
  };

  // Whether `T` is an initializer-list source option (a borrowed, non-materialized one)
  template<typename T> inline constexpr bool is_initializer_list_source_v               = false;
  template<typename E> inline constexpr bool is_initializer_list_source_v<il_option<E>> = true;

  // Helper to retrieve the as-written shape of an il_option (derived on demand, which also runs
  // the rectangularity check)
  template<typename E> constexpr auto        shape_of(il_option<E> const& source)
  {
    return il_shape(source.list_);
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_builder
    @brief Builds the base bag of an initializer list given as a source

    The function takes an rvalue alone: the elements are copied while the list is alive, and no
    view borrows a list. The bag has no shape option, since the builder reads the list's shape with
    `shape_of`. That function checks that the list is rectangular, and returns a shape whose
    extents are the list sizes at each nesting level. The builder then removes the axis that
    counts a record's fields. A `static_assert` makes the compilation fail for a list with more
    than four levels of nesting.

    The four overloads of `kwk::table` that take an initializer list call it, and give the bag to
    the builder as the value of `kwk::source`.

    @tparam E the element type of the list, a list itself for a nested list.
    @param il the initializer list.
    @return a bag with the list as its source and the type of its innermost elements as its kind.

    ## Example:
    @snippet{trimleft} doc/developer/options_internals.cpp make_il_source
  **/
  //====================================================================================================================
  template<typename E> auto make_il_source(std::initializer_list<E>&& il)
  {
    static_assert(il_rank_v<std::initializer_list<E>> <= 4,
                  "[KIWAKU] - an initializer list given to kwk::table has at most 4 levels");
    return kwk::options {il_option<E> {il}, kwk::kind = kwk::as<il_element_t<E>>()};
  }
}
