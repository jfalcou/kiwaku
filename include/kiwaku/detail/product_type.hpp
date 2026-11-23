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
  // Generic tuple / leaf toolkit : labeling, the flattened-leaf model, and flat leaf extraction
  // over values. Shared by the bundle topology, the builder, the collection, and the memory copy
  // algorithms.
  //
  // kumi routing: everything below is expressed over kumi's primitives (`kumi::element_t`,
  // `kumi::size_v`, `kumi::label_of`, `kumi::field_value_of(_t)`, `kumi::cat`, the
  // `kumi::concepts::product_type`/`record_type` concepts) — kumi's algorithms are used wherever
  // directly equivalent. The one documented exception is the leaf *flattening* itself
  // (`leaf_types_of`, `leafs_of`, `leaf_refs_of` below): kumi's
  // `flatten_all` composes *record names* (concatenating the labels of nested records, see
  // `kumi::result::flatten_case_t`), so it cannot flatten a record that itself contains a tuple —
  // it would emit duplicate labels. Our own recursion only ever needs the leaf scalar types,
  // which is strictly less than what kumi's flatten produces.
  //==================================================================================================================
  //================================================================================================================
  // Field-fiber labeling : a plain tuple is named positionally (`fiber<"0">`, `fiber<"1">`, ...)
  // and a labeled kumi record takes each field's label via `kumi::label_of`. The bundle's
  // record-vs-tuple nature falls out of the `Kind`'s own labeling.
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

  // The value type held at element `I` of a `Parent` kind, unwrapping a record's `field<Id,T>`
  // wrapper down to its stored `T`. For a tuple parent (or a scalar element) it is the element
  // type itself. This is the type used whenever we recurse into a kind's elements: a record's
  // fields must be unwrapped before any product/scalar test or further traversal.
  template<typename Parent, std::size_t I>
  using element_value_t =
      std::remove_cvref_t<kumi::result::field_value_of_t<kumi::element_t<I, Parent>>>;

  //================================================================================================================
  // Flattened-leaf model : a product kind is flattened into its scalar *leaves*; the bundle holds
  // exactly one fiber per leaf. `leaf_count_v` is the number of fibers a product kind spans
  // (== 1 for a uniform/non-product kind). The user-facing rule is : *field count == leaf count*
  // — the checks always ask for the flattened count.
  //
  // Note: leaves are computed with our own recursion (not `kumi::result::flatten_all_t`), because
  // kumi's flatten composes *record names* (concatenating labels) and therefore cannot flatten a
  // record that itself contains a tuple — it would emit duplicate labels. We only need the leaf
  // scalar *types*.
  //================================================================================================================
  // Leaf scalar types of `T`, as a flat `kumi::tuple<T0, T1, ...>` in depth-first order. Scalars
  // are a single-leaf tuple; product kinds (records and tuples alike) concatenate their
  // children's leaf tuples.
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
  // Nested-kind descent : whether a product kind carries a product element (a nested kind, as
  // opposed to a flat one whose elements are all scalar leaves), and the descent of a flattened
  // leaf index into the kind's top-level element. The nested byte readout (the axes' recursive
  // per-level walk) descends the kind's nesting through these — one top element per level, the
  // leaf's index re-based into that element's own leaf span.
  //================================================================================================================
  // Whether a product kind has at least one element that is itself a product (a nested kind). A
  // non-product kind and a flat kind (all-scalar elements) are `false`.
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

  // The (min, max) path lengths from a kind to its leaves : a scalar is depth 0 (it is a leaf), a
  // flat product (all-scalar elements) is depth 1, a nested product is `1 +` its elements' depths.
  // A BALANCED nested kind has every leaf at the same depth (min == max) — the regular nesting the
  // nested byte readout paces against (innermost onto innermost). An UNBALANCED kind (a product
  // element beside a scalar one, e.g. a record with a tuple field and a scalar field) has leaves at
  // different depths and reads as its flat leaves (the single-`W` walk), never the nested readout.
  template<typename T> struct leaf_depth_range
  {
    static constexpr std::size_t min_depth = 0;
    static constexpr std::size_t max_depth = 0;
  };
  template<kumi::concepts::product_type T> struct leaf_depth_range<T>
  {
    // An empty product (the 0-D scalar's record) has no leaves : depth 1, like a flat product.
    static constexpr std::size_t min_depth = []()
    {
      if constexpr(kumi::size_v<T> == 0) return std::size_t {1};
      else
      {
        constexpr auto m = []<std::size_t... I>(std::index_sequence<I...>)
        {
          std::size_t r = leaf_depth_range<element_value_t<T, 0>>::min_depth;
          ((r = r < leaf_depth_range<element_value_t<T, I>>::min_depth
                    ? r
                    : leaf_depth_range<element_value_t<T, I>>::min_depth),
           ...);
          return r;
        };
        return std::size_t {1} + m(std::make_index_sequence<kumi::size_v<T>> {});
      }
    }();
    static constexpr std::size_t max_depth = []()
    {
      if constexpr(kumi::size_v<T> == 0) return std::size_t {1};
      else
      {
        constexpr auto m = []<std::size_t... I>(std::index_sequence<I...>)
        {
          std::size_t r = leaf_depth_range<element_value_t<T, 0>>::max_depth;
          ((r = r > leaf_depth_range<element_value_t<T, I>>::max_depth
                    ? r
                    : leaf_depth_range<element_value_t<T, I>>::max_depth),
           ...);
          return r;
        };
        return std::size_t {1} + m(std::make_index_sequence<kumi::size_v<T>> {});
      }
    }();
  };
  template<typename T>
  inline constexpr std::size_t leaf_depth_min_v = leaf_depth_range<T>::min_depth;
  template<typename T>
  inline constexpr std::size_t leaf_depth_max_v = leaf_depth_range<T>::max_depth;
  // Whether a kind is a BALANCED nested product : every leaf at the same depth, and that depth >= 2
  // (a flat product is depth 1, a scalar depth 0 — neither is a nested readout).
  template<typename T>
  inline constexpr bool is_balanced_nested_v =
      (leaf_depth_min_v<T> >= 2) && (leaf_depth_min_v<T> == leaf_depth_max_v<T>);

  // The flattened leaf count of each top-level element of a product `R`, as the value array the
  // descent below runs over (a compile-time constant, runtime-indexable).
  template<typename R> consteval auto element_leaf_counts()
  {
    return []<std::size_t... I>(std::index_sequence<I...>)
    {
      return std::array {leaf_count_v<element_value_t<R, I>>...};
    }(std::make_index_sequence<kumi::size_v<R>> {});
  }

  // The index of the top-level element of a product `R` whose leaf span contains the flattened
  // leaf `J` (depth-first order). Precondition : `R` is a product and `J < leaf_count_v<R>`.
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

  // The index of the flattened leaf `J` within its own top-level element of `R` : `J` re-based by
  // the leaf count of the preceding top-level elements. The descent of `J` into the kind's nesting.
  template<typename R, std::size_t J> consteval std::size_t local_leaf_of() noexcept
  {
    constexpr auto        counts = element_leaf_counts<R>();
    constexpr std::size_t g      = top_element_of<R, J>();
    std::size_t           acc    = 0;
    for(std::size_t i = 0; i < g; ++i) acc += counts[ i ];
    return J - acc;
  }

  //================================================================================================================
  // Flat leaf extraction from a *value* (not a blob) : `leafs_of(v)` returns the flat depth-first
  // `kumi::tuple<leaf0, leaf1, ...>` of scalar leaf *values* read out of a (possibly nested)
  // product value `v`. This mirrors `build_nested`'s recursion but works on concrete values, and
  // — unlike `kumi::flatten_all` — never composes record names, so it is safe for a record that
  // contains a tuple. Used by the AoS → SoA transpose (the `copy_fibers` array-of-records branch).
  //
  // `leaf_refs_of(v)` is the same walk but keeps the references (a proxy stays a view — writing
  // through a flattened leaf aliases the underlying storage); used by `copy`.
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
  // The flat domain inner product of a position with its stride, seeded as a `position_type`.
  // Both operands flatten (`kumi::flatten_all`) and every INTEGRAL leaf widens to the unsigned
  // element-count type BEFORE the fold, so a per-term product of a nested position never runs in
  // the 32-bit size domain (a large stride or a far position reads as an exact flat offset). A
  // REAL leaf keeps its value : the affine sink's coordinates must not truncate a fractional
  // index before the fold. kumi's fold is one expression, so a real term promotes the whole sum
  // and the result truncates ONCE when it lands in the `position_type` seed — the per-leaf
  // widening, not the seed, sets the arithmetic type, so an all-integral fold never narrows and
  // lands on the exact flat offset. Positions are element counts (non-negative by
  // contract : the boundaries remap before the sink), so the widening never wraps a negative
  // leaf. Shared by the collection read paths and the `kwk::affine` sink.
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
