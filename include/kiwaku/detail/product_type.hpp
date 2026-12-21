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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief Returns the name of field `I` in a labeled record, and the digits of `I` for any other
           kind

    The name is a `kumi::str`. `build_nested` gives it to the field `I` of the element that a
    collection of labeled records returns, so a field of an element is selected by the name it
    has in the kind.

    @tparam Kind the record.
    @tparam I the index of the field.
    @return the name of the field, or the digits of `I`.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp field_label
  **/
  //====================================================================================================================
  template<typename Kind, std::size_t I> consteval auto field_label()
  {
    if constexpr(kumi::concepts::record_type<Kind>)
      return kumi::label_of<kumi::element_t<I, Kind>>();
    else return positional_label<I>();
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief The type of field `I` in a record, without the `kumi::field` of a labeled record

    The element `I` of a labeled record is a `kumi::field`, which pairs a name with a value. The
    alias is the type of that value, and the type of the element itself for a `kumi::tuple`, both
    without reference and without cv-qualifier.

    The fields of a record are read through this alias by:
      - the leaf traits.
      - `build_nested`.
      - the functions that compute the
        [origin and the byte step](@ref kwk_dev_record_trivialization) of a leaf.

    @tparam Parent the record.
    @tparam I the index of the field.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp element_value_t
  **/
  //====================================================================================================================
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
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief The number of leaves of a kind, 1 for a scalar kind

    A leaf is a field that is not a record, at any depth of nesting. For a record, the trait is the
    size of `kwk::leaves_t<T>`. `kwk::as_bundle_t` and `kwk::make_bundle` expand an index
    sequence of this length, which gives a [bundle](@ref kwk_dev_record_bundle) one fiber per
    leaf.

    @tparam T the kind.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp leaf_count_v
  **/
  //====================================================================================================================
  template<typename T> inline constexpr std::size_t leaf_count_v = leaf_count_of<T>::value;

  //================================================================================================================
  // Nested-kind descent : whether a product element exists, and re-basing a flattened leaf index
  // into its top-level element.
  //================================================================================================================
  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief Whether a field of a record is itself a record, `false` for a scalar kind

    A record without such a field is flat, and its
    [byte layout](@ref kwk_dev_record_trivialization) depends on its leaves alone: `unit` and
    `group_origin` compute it with `aligned_prefix` at every block level. For a
    [nested record](@ref kwk_dev_record_nested), the trait is one of the conditions of `pacing_v`,
    which is `true` when the block levels of a region follow the nesting of its record.

    @tparam R the kind to test.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp has_nested_element_v
  **/
  //====================================================================================================================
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

    The leaves of a record are numbered depth first, as in `kwk::leaves_t<R>`, so a field that is
    a record contains several of them. `depth_v`, `descent_at`, and `group_origin` descend from
    a [nested record](@ref kwk_dev_record_nested) to the field that this function returns, then
    into that field, down to the leaf.

    @tparam R the record.
    @tparam J the index of the flattened leaf, depth first, less than `leaf_count_v<R>`.
    @return the index of the field.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp top_element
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
    @brief Finds the index of a flattened leaf inside the record field that contains it

    The index is `J` minus the number of leaves of the fields before that field. The leaf `J` of
    `R` is the leaf `local_leaf<R, J>()` of the field `top_element<R, J>()`. Inside a
    [nested record](@ref kwk_dev_record_nested), `depth_v`, `descent_at`, and `group_origin` call
    themselves on that field with that leaf index.

    @tparam R the record.
    @tparam J the index of the flattened leaf, depth first, less than `leaf_count_v<R>`.
    @return the index of the leaf among the leaves of that field.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp local_leaf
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
    @brief Extracts the flat leaf values of a record, depth first

    The result is a `kumi::tuple` of copies of the leaves, in the order of
    `kwk::leaves_t<Parent>`. `leaf_refs_of` returns references instead. The library calls this
    function from `element_leafs_of` alone, for a field that is itself a record.

    @tparam Parent the type of the record.
    @param v the record.
    @return a tuple of the scalar leaf values.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp leafs_of
  **/
  //================================================================================================================
  template<typename Parent> constexpr auto                          leafs_of(auto const& v);

  //================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief Extracts references to the flat leaves of a record, depth first

    The element that a collection of records returns is a tuple of references, nested like the
    record. `leaf_refs_of` flattens it to a tuple with a reference per leaf, in the order of
    `kwk::leaves_t<Parent>`. `kwk::copy` assigns each leaf of an element to the same leaf of
    another through two such tuples. When a source fills a table, the builder reads an element of
    that source through such a tuple.

    `v` is taken by reference to `const`: a leaf stored by value is returned as a reference to
    `const`, and a leaf that is a reference keeps its type.

    @tparam Parent the type of the record.
    @param v the record.
    @return a tuple of references to the scalar leaves.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp leaf_refs_of
  **/
  //================================================================================================================
  template<typename Parent> constexpr auto                          leaf_refs_of(auto const& v);

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief Extracts the flat leaves of element `I` in a record, as references when `Ref` is `true`

    `leafs_of` and `leaf_refs_of` concatenate the results of this function over the elements of
    a record. An element that is a record gives the leaves that these functions return for it,
    and any other element gives a tuple of one leaf.

    @tparam Ref whether the leaves are returned as references.
    @tparam Parent the type of the record.
    @tparam I the index of the element.
    @param v the record.
    @return a tuple of the leaves of the element.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp element_leafs_of
  **/
  //====================================================================================================================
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
