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
#include <kiwaku/detail/dependencies.hpp>

#include <array>
#include <cstddef>
#include <type_traits>

namespace kwk::__
{
  //==================================================================================================================
  // Generic tuple / leaf toolkit : labeling, flattened-leaf model, flat leaf extraction (shared by
  // bundle, builder, collection, memory-copy).
  //==================================================================================================================
  //================================================================================================================
  // Field-fiber labeling : positional for a plain tuple, `kumi::label_of` for a labeled record.
  //================================================================================================================
  constexpr kumi::str positional_label(std::size_t i) noexcept
  {
    char        buf[ 32 ] = {};
    std::size_t n = 0, x = i;
    do
    {
      buf[ n++ ]  = static_cast<char>('0' + (x % 10));
      x          /= 10;
    } while(x);
    kumi::str out;
    for(std::size_t k = 0; k < n; ++k) out.data_[ k ] = buf[ n - 1 - k ];
    out.size_ = static_cast<kumi::str::size_type>(n);
    return out;
  }

  template<typename Kind, std::size_t I> consteval kumi::str field_label()
  {
    if constexpr(kumi::concepts::record_type<Kind>)
      return kumi::label_of<kumi::element_t<I, Kind>>();
    else return positional_label(I);
  }

  // Value type of element `I` of a kind : a record's `field<Id,T>` unwrapped to its stored `T`.
  template<typename Parent, std::size_t I>
  using element_value_t =
      std::remove_cvref_t<kumi::result::field_value_of_t<kumi::element_t<I, Parent>>>;

  //================================================================================================================
  // Flattened-leaf model : a product flattens to scalar leaves, one fiber per leaf ; own recursion,
  // not `kumi::result::flatten_all_t`.
  //================================================================================================================
  // Leaf scalar types of `T` as a flat depth-first `kumi::tuple<T0, T1, ...>` (scalar : a
  // single-leaf tuple ; children concatenated).
  template<typename T> struct leaf_types_of
  {
    using type = kumi::tuple<T>;
  };
  template<typename T> using leaf_types_of_t = typename leaf_types_of<T>::type;
  template<kumi::concepts::product_type T> struct leaf_types_of<T>
  {
    template<std::size_t... I> static auto impl(std::index_sequence<I...>)
    {
      return kumi::cat(leaf_types_of_t<element_value_t<T, I>> {}...);
    }
    using type = decltype(impl(std::make_index_sequence<kumi::size_v<T>> {}));
  };

  // Number of flattened scalar leaves of a kind : 1 for a uniform/non-product kind.
  template<typename T, bool = kumi::concepts::product_type<T>>
  struct leaf_count_of : std::integral_constant<std::size_t, 1>
  {
  };
  template<typename T>
  struct leaf_count_of<T, true>
      : std::integral_constant<std::size_t, kumi::size_v<typename leaf_types_of<T>::type>>
  {
  };
  template<typename T> inline constexpr std::size_t leaf_count_v = leaf_count_of<T>::value;

  // The flat tuple of leaf types of `T` (identity for a scalar).
  template<typename T> using leaves_t                            = typename leaf_types_of<T>::type;

  //================================================================================================================
  // Nested-kind descent : whether a product element exists, and re-basing a flattened leaf index
  // into its top-level element.
  //================================================================================================================
  // Product with a product element : flat and non-product kinds are false.
  template<typename R>
  inline constexpr bool has_nested_element_v = []()
  {
    if constexpr(kumi::concepts::product_type<R>)
    {
      constexpr auto any_nested = []<std::size_t... I>(std::index_sequence<I...>)
      { return (kumi::concepts::product_type<element_value_t<R, I>> || ...); };
      return any_nested(std::make_index_sequence<kumi::size_v<R>> {});
    }
    else return false;
  }();

  // Flattened leaf count per top-level element of `R` : a compile-time constant, runtime-indexable.
  template<typename R> consteval auto element_leaf_counts()
  {
    return []<std::size_t... I>(std::index_sequence<I...>)
    {
      return std::array {leaf_count_v<element_value_t<R, I>>...};
    }(std::make_index_sequence<kumi::size_v<R>> {});
  }

  // Index of the top-level element of `R` whose leaf span holds flattened leaf `J` (depth-first) ;
  // precondition : `J < leaf_count_v<R>`.
  template<typename R, std::size_t J> consteval std::size_t top_element_of() noexcept
  {
    constexpr auto counts = element_leaf_counts<R>();
    std::size_t    acc    = 0;
    for(std::size_t g = 0; g < counts.size(); ++g)
    {
      if(J < acc + counts[ g ]) return g;
      acc += counts[ g ];
    }
    return counts.size() - 1;
  }

  // Flattened leaf `J` re-based into its top-level element : minus the preceding elements' leaf
  // counts.
  template<typename R, std::size_t J> consteval std::size_t local_leaf_of() noexcept
  {
    constexpr auto        counts = element_leaf_counts<R>();
    constexpr std::size_t g      = top_element_of<R, J>();
    std::size_t           acc    = 0;
    for(std::size_t i = 0; i < g; ++i) acc += counts[ i ];
    return J - acc;
  }

  //================================================================================================================
  // Flat leaf extraction from a *value* : `leafs_of(v)` / `leaf_refs_of(v)` give the flat
  // depth-first scalar leaves (values / references).
  //================================================================================================================
  template<typename Parent> constexpr auto leafs_of(auto const& v);
  template<typename Parent> constexpr auto leaf_refs_of(auto const& v);

  template<bool Ref, typename Parent, std::size_t I>
  static constexpr auto element_leafs_of(auto const& v)
  {
    using E = element_value_t<Parent, I>;
    if constexpr(kumi::concepts::product_type<E>)
    {
      if constexpr(Ref) return leaf_refs_of<E>(kumi::field_value_of(kumi::get<I>(v)));
      else return leafs_of<E>(kumi::field_value_of(kumi::get<I>(v)));
    }
    else
    {
      if constexpr(Ref)
      {
        using R = decltype(kumi::field_value_of(kumi::get<I>(v)));
        return kumi::tuple<R> {kumi::field_value_of(kumi::get<I>(v))};
      }
      else return kumi::tuple {kumi::field_value_of(kumi::get<I>(v))};
    }
  }

  template<typename Parent> constexpr auto leafs_of(auto const& v)
  {
    return [ & ]<std::size_t... I>(std::index_sequence<I...>)
    {
      return kumi::cat(element_leafs_of<false, Parent, I>(v)...);
    }(std::make_index_sequence<kumi::size_v<Parent>> {});
  }

  template<typename Parent> constexpr auto leaf_refs_of(auto const& v)
  {
    return [ & ]<std::size_t... I>(std::index_sequence<I...>)
    {
      return kumi::cat(element_leafs_of<true, Parent, I>(v)...);
    }(std::make_index_sequence<kumi::size_v<Parent>> {});
  }

  //==================================================================================================================
  // Flat domain inner product of a position with its stride : integral leaves widen to the unsigned
  // element-count type before the fold.
  //==================================================================================================================
  template<typename Position, typename Stride>
  constexpr auto positioned_dot(Position&& position, Stride&& stride)
  {
    auto const widen = [](auto v)
    {
      using V = std::remove_cvref_t<decltype(v)>;
      if constexpr(std::floating_point<V>) return v;
      else return static_cast<kwk::config::position_type>(v);
    };
    return kumi::inner_product(kumi::map(widen, kumi::flatten_all(KWK_FWD(position))),
                               kumi::map(widen, kumi::flatten_all(KWK_FWD(stride))),
                               kwk::config::position_type {0});
  }

}
