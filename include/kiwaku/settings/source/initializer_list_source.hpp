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
#include <kiwaku/concepts/layout.hpp>
#include <kiwaku/detail/abi.hpp>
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

  // Compile-time nesting depth of an initializer_list type (0 for a leaf). Unlike `il_element_t`
  // (which peels all the way to the leaf), this counts each level of nesting.
  template<typename T> inline constexpr std::size_t il_rank_v = 0;
  template<typename E>
  inline constexpr std::size_t              il_rank_v<std::initializer_list<E>> = 1 + il_rank_v<E>;

  //====================================================================================================================
  // Recursive shape derivation + rectangularity validation.
  //====================================================================================================================
  // Build an all-zero, fully-dynamic shape of the given (compile-time) rank — the shape reported by
  // an empty initializer_list, whose extent cannot be read (there is no first element to look at)
  // but whose rank is fixed by the list's type.
  template<std::size_t Rank> constexpr auto il_zero_shape()
  {
    return []<std::size_t... I>(std::index_sequence<I...>)
    {
      return kwk::shape<((void)I, kwk::_)...> {((void)I, std::size_t {0})...};
    }(std::make_index_sequence<Rank> {});
  }

  // Prefix a runtime extent `n` onto an existing shape value (the outer layer of a nested list).
  // Shapes adapt natively to kumi algorithms, so `kumi::apply` runs straight over the shape.
  template<typename S> constexpr auto il_grow_shape(std::size_t n, S const& inner)
  {
    return kumi::apply([ & ](auto&&... dims) { return kwk::shape_t {n, KWK_FWD(dims)...}; }, inner);
  }

  // Recursively derive the N-D shape of a (flat or nested) initializer list. Every sibling
  // sub-list at every level must describe exactly the same inner shape — this is the runtime
  // rectangularity check. The returned shape's rank is `il_rank_v<E>` and every extent is dynamic.
  template<typename E>
  auto il_shape(std::initializer_list<E> const& il) -> decltype(il_zero_shape<1 + il_rank_v<E>>())
  {
    std::size_t const n = il.size();

    if constexpr(is_initializer_list_v<E>)
    {
      if(n == 0) return il_zero_shape<1 + il_rank_v<E>>();

      auto base = il_shape(*il.begin());
      for(auto it = std::next(il.begin()); it != il.end(); ++it)
        if(il_shape(*it) != base) KWK_ERROR("[KWK] - initializer-list source must be rectangular");

      return il_grow_shape(n, base);
    }
    else return kwk::shape {n};
  }

  // Flatten a (nested) initializer list into `out` in row-major order. Rectangularity has already
  // been validated by `il_shape`, so `out` is exactly `il_shape(...).size()` elements long.
  template<typename E>
  void il_fill(il_element_t<E>* out, std::size_t& pos, std::initializer_list<E> const& il)
  {
    if constexpr(is_initializer_list_v<E>)
      for(auto const& sub: il) il_fill(out, pos, sub);
    else
      for(auto const& v: il) out[ pos++ ] = v;
  }

  // Fill a *flat* sub-list into the owning region layout-agnostically : each element is routed
  // through the bundle's single `get<I>` address formula (the space's axes, read with the
  // shape), so flat SoA, interleaved AoS, and tiled/nested destinations all populate
  // identically. The layout is a property of the space, never of the fill.
  template<typename E,
           std::size_t I,
           typename ByteBase,
           typename Bundle,
           typename Axes,
           concepts::shape Shp>
  void il_fill_leaf(ByteBase*                       base,
                    Bundle&                         bundle,
                    Axes const&                     ax,
                    Shp const&                      shp,
                    std::size_t&                    pos,
                    std::initializer_list<E> const& il)
  {
    for(auto const& v: il)
    {
      bundle.template get<I>(base, pos, ax, shp) = v;
      ++pos;
    }
  }

  //====================================================================================================================
  // il_option : the source option behind the braced initializer-list construction.
  //====================================================================================================================
  // Unlike every other source option, an il_option does NOT own a materialized buffer. It only
  // borrows the (always-rvalue) braced list long enough for the builder to fill the table's fresh
  // owning region straight from the nested list. It stores the recursively derived *as-written*
  // shape together with the borrowed list and exposes the fill routines the builder calls.
  //
  // The list is only ever reachable as an rvalue (through `make_il_source`), so there is no
  // `preprocess_source` registration : `kwk::source = <il>` is always a compile error and a
  // `kwk::view` can never be formed over it. A `table` always owns the destination region, so the
  // borrowed list never outlives the construction call that fills it.
  template<typename E> struct il_option : source_option<il_element_t<E>>
  {
    using type        = E;
    using source_type = std::initializer_list<E>;
    using base        = source_option<il_element_t<E>>;
    using value_type  = il_element_t<E>;
    using shape_type  = decltype(il_shape(std::declval<std::initializer_list<E> const&>()));

    constexpr il_option()
        : base {nullptr}
    {
    }

    il_option(shape_type const& shape, std::initializer_list<E> il)
        : base {nullptr}
        , shape_(shape)
        , list_(il)
    {
    }

    template<typename Self>
    constexpr auto&& operator()(this Self&& self, base::identifier_type const&)
    {
      using self_t = __::copy_cvref_t<Self, il_option>;
      return std::forward_like<Self>(static_cast<self_t&>(self));
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         il_option const&) noexcept
    {
      return os << "Source: " << kumi::_::typer<source_type>();
    }

    // The source's as-written (kind-agnostic, full-rank) shape is exposed through the ADL
    // `shape_of` accessor shared by every source option (below). The builder's `drop_field_axis`
    // recovers the collection (record) shape for a *product* kind by dropping the leading field
    // axis.

    // Fill a *uniform* region row-major straight from the (possibly nested) borrowed list.
    void fill_uniform(value_type* out) const
    {
      std::size_t pos = 0;
      il_fill(out, pos, list_);
    }

    // Fill field `I`'s fiber from the I-th inner sub-list of the borrowed list. Each sample is
    // written through the bundle's per-leaf address formula (the space's axes, read with the
    // shape), so the destination layout — flat SoA, interleaved AoS, or tiled — is irrelevant to
    // the fill.
    template<std::size_t I, typename Bundle, typename Axes, concepts::shape Shp>
    void fill_field(std::byte* out, Bundle& bundle, Axes const& ax, Shp const& shp) const
    {
      std::size_t pos = 0;
      il_fill_leaf<il_element_t<E>, I>(out, bundle, ax, shp, pos, list_.begin()[ I ]);
    }

    shape_type               shape_;
    std::initializer_list<E> list_;
  };

  // Whether `T` is an initializer-list source option (a borrowed, non-materialized one)
  template<typename T> inline constexpr bool is_initializer_list_source_v               = false;
  template<typename E> inline constexpr bool is_initializer_list_source_v<il_option<E>> = true;

  // Helper to retrieve the as-written shape of an il_option
  template<typename E> constexpr auto shape_of(il_option<E> const& source) { return source.shape_; }

  //====================================================================================================================
  // make_il_source : the rvalue-only producer of an il_option.
  //====================================================================================================================
  // Takes the initializer_list ONLY as an rvalue reference so a named (lvalue) list — the form a
  // borrowed `kwk::view` would rely on — is rejected by construction. No buffer is materialized :
  // only the list (borrowed) and its recursively derived shape are stored, and the builder fills
  // the table's fresh owning region straight from `list_` during the construction call, when the
  // temporary backing array is still alive.
  template<typename E> auto           make_il_source(std::initializer_list<E>&& il)
  {
    // Single authority for the rank ceiling : at most two nesting levels (rank 1 flat, rank 2 for
    // a 2-D table or a product-SoA per-field list). Arbitrary-depth / jagged ND is deferred.
    static_assert(il_rank_v<std::initializer_list<E>> <= 2,
                  "[KWK] - initializer-list source is capped at 2 nesting levels (jagged / "
                  "arbitrary-depth ND is deferred)");
    auto shp = il_shape(il); // validates rectangularity
    return il_option<E>(shp, il);
  }
}
