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
#include <cstdint>
#include <memory>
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
  template<std::size_t I> consteval auto positional_label() noexcept
  {
    constexpr std::size_t n = []
    {
      std::size_t d = 1;
      for(std::size_t x = I; x >= 10; x /= 10) ++d;
      return d;
    }();
    kumi::str<n> out;
    std::size_t  x = I;
    for(std::size_t k = n; k-- > 0; x /= 10) out.data_[ k ] = static_cast<char>('0' + (x % 10));
    return out;
  }

  //! @ingroup kiwaku_developer_layout
  //! @brief Returns the name of the field `I` of a labeled record, the digits of `I` for any other
  //!        kind
  template<typename Kind, std::size_t I> consteval auto field_label()
  {
    if constexpr(kumi::concepts::record_type<Kind>)
      return kumi::label_of<kumi::element_t<I, Kind>>();
    else return positional_label<I>();
  }

  //! @ingroup kiwaku_developer_layout
  //! @brief The type of the field `I` of a record, without the `kumi::field` of a labeled record
  template<typename Parent, std::size_t I>
  using element_value_t =
      std::remove_cvref_t<kumi::result::field_value_of_t<kumi::element_t<I, Parent>>>;

  //================================================================================================================
  // Flattened-leaf model : a product flattens to scalar leaves, one fiber per leaf ; own recursion,
  // not `kumi::result::flatten_all_t`.
  //================================================================================================================
  // Leaf scalar types of `T` as a flat depth-first `kumi::tuple<T0, T1, ...>` (scalar : a
  // single-leaf tuple ; children concatenated).
  template<typename T> struct leaves_of
  {
    using type = kumi::tuple<T>;
  };
  template<kumi::concepts::product_type T> struct leaves_of<T>
  {
    // The child's leaf tuple : a local alias, so the pack expansion keeps its
    // `alias<...> {}` shape (a qualified-id is not a valid expansion pattern).
    template<std::size_t J> using child_t = typename leaves_of<element_value_t<T, J>>::type;

    template<std::size_t... I> static auto impl(std::index_sequence<I...>)
    {
      return kumi::cat(child_t<I> {}...);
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
      : std::integral_constant<std::size_t, kumi::size_v<typename leaves_of<T>::type>>
  {
  };
  //! @ingroup kiwaku_developer_layout
  //! @brief The number of leaves of a kind, 1 for a scalar kind
  template<typename T> inline constexpr std::size_t leaf_count_v = leaf_count_of<T>::value;

  //================================================================================================================
  // Nested-kind descent : whether a product element exists, and re-basing a flattened leaf index
  // into its top-level element.
  //================================================================================================================
  //! @ingroup kiwaku_developer_layout
  //! @brief Whether a field of a record is itself a record, `false` for a scalar kind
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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief Finds the field of a record that contains a flattened leaf

    @tparam R the record.
    @tparam J the index of the flattened leaf, depth first, less than `leaf_count_v<R>`.
    @return the index of the field.
  **/
  //====================================================================================================================
  template<typename R, std::size_t J> consteval std::size_t top_element() noexcept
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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief Finds the index of a flattened leaf of a record inside the field that contains it

    @tparam R the record.
    @tparam J the index of the flattened leaf, depth first, less than `leaf_count_v<R>`.
    @return the index of the leaf among the leaves of that field.
  **/
  //====================================================================================================================
  template<typename R, std::size_t J> consteval std::size_t local_leaf() noexcept
  {
    constexpr auto        counts = element_leaf_counts<R>();
    constexpr std::size_t g      = top_element<R, J>();
    std::size_t           acc    = 0;
    for(std::size_t i = 0; i < g; ++i) acc += counts[ i ];
    return J - acc;
  }

  //================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief Extracts the values of the flat leaves of a record, depth first

    @tparam Parent the type of the record.
    @param v the record.
    @return a tuple of the values of the scalar leaves.
  **/
  //================================================================================================================
  template<typename Parent> constexpr auto                          leafs_of(auto const& v);

  //================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief Extracts references to the flat leaves of a record, depth first

    @tparam Parent the type of the record.
    @param v the record.
    @return a tuple of references to the scalar leaves.
  **/
  //================================================================================================================
  template<typename Parent> constexpr auto                          leaf_refs_of(auto const& v);

  //! @ingroup kiwaku_developer_layout
  //! @brief Extracts the flat leaves of the element `I` of a record, as references when `Ref` is
  //!        `true`
  template<bool Ref, typename Parent, std::size_t I> constexpr auto element_leafs_of(auto const& v)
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

  // The base origin a cell-wise iteration shifts by : the k-th cell sits at base + k of the 0-based
  // walk, never below the physical origin. 0 for a space without a pipeline.
  template<typename C> constexpr std::int64_t base_origin_of(C const& c)
  {
    if constexpr(requires { c->accessor().base_origin(); }) return c->accessor().base_origin();
    else return std::int64_t {0};
  }

  //==================================================================================================================
  // Flat domain inner product of a position with its stride : every leaf converts to
  // `config::position_type` before its product.
  //==================================================================================================================
  template<typename Position, typename Stride>
  constexpr auto positioned_dot(Position&& position, Stride&& stride)
  {
    using out_t = kwk::config::position_type;
    return kumi::inner_product(kumi::flatten_all(KIWAKU_FWD(position)),
                               kumi::flatten_all(KIWAKU_FWD(stride)),
                               out_t {0},
                               kumi::function::plus,
                               [](auto p, auto s)
                               { return static_cast<out_t>(p) * static_cast<out_t>(s); });
  }

} // namespace __

namespace kwk
{
  //================================================================================================================
  /**
    @ingroup traits
    @brief The flat tuple of the leaf types of a kind (identity for a scalar kind).
  **/
  //================================================================================================================
  template<typename T> using leaves_t = typename __::leaves_of<T>::type;
} // namespace kwk
