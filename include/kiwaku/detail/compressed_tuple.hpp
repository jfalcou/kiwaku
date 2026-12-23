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
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/utility/numeric/wildcard.hpp>

#include <concepts>
#include <utility>

namespace kwk::__
{
  //====================================================================================================================
  // Compute a compile-time map of dynamic/static dimensions
  //====================================================================================================================
  template<kumi::concepts::product_type T> consteval auto compute_storage_map()
  {
    struct storage_map
    {
      int           data[ kumi::size_v<T> ] = {};

      consteval int operator[](int i) const { return data[ i ]; }
    } map;

    int  storage_idx = 0, logical_idx = 0;

    auto step = [ & ]<typename E>(E&)
    {
      map.data[ logical_idx ] = !std::is_empty_v<E> ? storage_idx++ : -1;
      logical_idx++;
    };

    auto v = kumi::values_of(T {});
    kumi::for_each(step, v);

    return map;
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief The empty base of a `compressed_tuple` whose types are all empty

    A `compressed_tuple` derives from a `kumi::tuple` of its non-empty types, and from this class
    when it has none, as for a shape whose extents are all static. The class is distinct for each
    list of types: two bases of one type, such as `kumi::tuple<>`, cannot both take no storage in
    the same object. A layout derives from its shape and from its stride, and its size is 1 when
    both are static and their lists of constants differ.

    @tparam Ts the types of the `compressed_tuple`.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp empty_product
  **/
  //====================================================================================================================
  template<typename... Ts> struct empty_product
  {
    template<typename... Us> constexpr empty_product(Us&&...) noexcept {}
  };

  template<typename... Ts>
  using mixed_type = __::conditional_t<(std::is_empty_v<Ts> && ...),
                                       empty_product<Ts...>,
                                       decltype(kumi::filter_not<std::is_empty>(
                                           std::declval<kumi::tuple<Ts...>>()))>;

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief A tuple that stores only its elements of non-empty type

    A shape stores its extents in this tuple, which its member `self()` returns. A stride stores
    its steps in such a tuple, and a region its block levels. A slicer, an extremum, a ratio, and a
    fiber derive from it too.

    A value known at compile time is stored as an element of empty type, which takes no storage.
    `kwk::constant` is such a type. For that element, `get<I>` returns a default-constructed
    object. It returns the stored value for every other element.

    The static members `rank` and `stored_rank` count the elements and the stored elements. The
    static member `mapping` gives each element its index among the stored elements, or -1 when
    its type is empty. The constructor converts each argument to the type of its stored element.
    A `KIWAKU_ASSUME` declares the precondition that each integral argument fits in that type.

    `follow_mapping<U>()` returns `true` when `U` has at most `rank` elements and each one matches
    the tuple element of the same index:
      - an empty element matches `kwk::_` or a constant of its value. It also matches an empty type
        without a `value` member.
      - a stored element matches `kwk::_` or a type that converts to the stored type. The
        constructor stores 0 for `kwk::_`.

    @tparam Ts the type of each element.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp compressed_tuple
  **/
  //====================================================================================================================
  template<typename... Ts> struct compressed_tuple : mixed_type<Ts...>
  {
    using base_tuple                  = kumi::tuple<Ts...>;
    using parent                      = mixed_type<Ts...>;

    static constexpr auto rank        = sizeof...(Ts);
    static constexpr auto stored_rank = kumi::size_v<parent>;
    static constexpr auto mapping     = compute_storage_map<base_tuple>();

    template<kumi::concepts::product_type U> static consteval bool follow_mapping()
    {
      // mapping[I] == -1 : the slot is STATIC, so U must carry a wildcard or a matching constant ;
      // otherwise its element converts to the stored one.
      bool valid = true;

      auto check = [ & ]<std::size_t I>(kumi::index_t<I>)
      {
        using u_type = std::remove_cvref_t<kumi::element_t<I, U>>;

        if constexpr(mapping[ I ] == -1)
        {
          // Static slot : wildcard, matching constant, or another fully-static product.
          if constexpr(std::same_as<u_type, kwk::wildcard_t>) return true;
          else if constexpr(requires { u_type::value; })
            return (u_type::value == kumi::element_t<I, base_tuple>::value);
          else return std::is_empty_v<u_type>;
        }
        else
          return std::same_as<u_type, kwk::wildcard_t> ||
                 std::convertible_to<u_type, kumi::element_t<mapping[ I ], parent>>;
      };

      if constexpr(kumi::size_v<U> > rank) return false;
      else
      {
        [ & ]<std::size_t... I>(std::index_sequence<I...>)
        {
          valid = (valid && ... && check(kumi::index<I>));
        }(std::make_index_sequence<kumi::size_v<U>> {});
        return valid;
      }
    }

    template<typename... Us> static constexpr auto pre_convert(Us&&... us)
    {
      auto base    = kumi::tuple {KIWAKU_FWD(us)...};

      // Follow the mapping : -1 keeps `us` as-is (empty), else convert to the mixed_type element.
      auto convert = [ & ]<std::size_t I>(kumi::index_t<I>, auto m)
      {
        if constexpr(mapping[ I ] == -1) return m;
        else
        {
          using stored_t = kumi::element_t<mapping[ I ], parent>;
          if constexpr(std::same_as<decltype(m), kwk::wildcard_t>) return stored_t {};
          else
          {
            if constexpr(std::integral<stored_t> && !std::same_as<stored_t, decltype(m)>)
            {
              KIWAKU_ASSUME(std::in_range<stored_t>(m + 0),
                            "[KIWAKU] - a value is out of the range of the type that stores it");
            }
            return static_cast<stored_t>(m);
          }
        }
      };

      return kumi::map_index(convert, base);
    }

    constexpr compressed_tuple() = default;

    template<typename... Us>
      requires(... && !std::is_base_of_v<compressed_tuple, std::decay_t<Us>>)
    KIWAKU_ABI constexpr compressed_tuple(Us&&... us)
        : parent {kumi::filter_not<std::is_empty>(pre_convert(KIWAKU_FWD(us)...))}
    {
    }

    template<typename C, typename Ct>
    friend auto& operator<<(std::basic_ostream<C, Ct>& os, compressed_tuple const& ms)
    {
      os << "(";
      kumi::for_each([ & ](auto e) { os << " " << e; }, ms);
      return os << " )";
    }

    template<std::size_t I>
      requires(I < rank)
    KIWAKU_ABI constexpr decltype(auto) operator[](this auto&& self, kumi::index_t<I>) noexcept
    {
      if constexpr(mapping[ I ] == -1) return kumi::element_t<I, base_tuple> {};
      else
      {
        // Cast `self` to its `parent` subobject with the same cv-/ref-qualifiers : a plain
        // `parent&` cast would silently drop const.
        using self_ref  = decltype(self);
        using plain     = std::remove_reference_t<self_ref>;
        using parent_cv = __::conditional_t<std::is_const_v<plain>, parent const, parent>;
        using parent_view =
            __::conditional_t<std::is_lvalue_reference_v<self_ref>, parent_cv&, parent_cv&&>;
        return kumi::get<mapping[ I ]>(static_cast<parent_view>(self));
      }
    }

    template<std::size_t I> KIWAKU_ABI friend constexpr decltype(auto) get(compressed_tuple& s)
    {
      return s[ kumi::index<I> ];
    }

    template<std::size_t I> KIWAKU_ABI friend constexpr decltype(auto) get(compressed_tuple&& s)
    {
      return static_cast<compressed_tuple&&>(s)[ kumi::index<I> ];
    }

    template<std::size_t I>
    KIWAKU_ABI friend constexpr decltype(auto) get(compressed_tuple const& s)
    {
      return s[ kumi::index<I> ];
    }
  };

  template<> struct compressed_tuple<>
  {
    static constexpr auto rank        = 0;
    static constexpr auto stored_rank = 0;
  };

  template<typename... Ts>
  compressed_tuple(Ts&&...) -> compressed_tuple<std::unwrap_ref_decay_t<Ts>...>;

  template<typename T> KIWAKU_ABI consteval auto extract_map(std::size_t N)
  {
    if constexpr(kumi::concepts::product_type<T>)
      return [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        return kumi::tuple {extract_map<kumi::element_t<I, T>>(I)...};
      }(std::make_index_sequence<kumi::size_v<T>> {});
    else return N;
  }

  template<auto t> KIWAKU_ABI consteval auto as_projection_map()
  {
    if constexpr(kumi::concepts::product_type<decltype(t)>)
      return [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        return kumi::projection_map {as_projection_map<get<I>(t)>()...};
      }(std::make_index_sequence<kumi::size_v<decltype(t)>> {});
    else return kumi::index<t>;
  }

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief Nests the elements of a product type as another product type is nested

    The elements of `t` are flattened and regrouped with the nesting of `Target`. The result is `t`
    converted by `std::bit_cast`, and has the size of `T`. A `static_assert` stops the compilation
    when the regrouped type and `T` differ in size.

    `kwk::to_stride` computes the steps of a shape as a flat stride, and calls this function to
    nest them as the shape is nested. `projected_stride` does the same for the stride of a
    [field view](@ref kwk_dev_record_field).

    @tparam Target the product type that gives the nesting, with as many leaves as `T`.
    @param t the product type to convert.
    @return the elements of `t`, nested as `Target`.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp layout_cast
  **/
  //====================================================================================================================
  template<kumi::concepts::product_type Target, kumi::concepts::product_type T>
  [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) layout_cast(T&& t) noexcept
  {
    using flat_t             = kumi::result::flatten_all_t<T>;
    constexpr auto t_1       = kwk::__::extract_map<flat_t>(0);
    using t_2                = decltype(kwk::__::extract_map<Target>(0));

    constexpr auto final_map = as_projection_map<std::bit_cast<t_2>(t_1)>();
    using skeletton_t        = kumi::result::reindex_t<flat_t, final_map>;

    static_assert(sizeof(skeletton_t) == sizeof(T),
                  "[KIWAKU] - Cannot layout_cast product types of incompatible size");

    return std::bit_cast<skeletton_t>(KUMI_FWD(t));
  }
}

//======================================================================================================================
// Structured Binding Support
//======================================================================================================================
template<typename... Ts>
struct std::tuple_size<kwk::__::empty_product<Ts...>> : std::integral_constant<std::size_t, 0>
{
};

template<typename... Dims>
struct std::tuple_size<kwk::__::compressed_tuple<Dims...>>
    : std::integral_constant<std::size_t, sizeof...(Dims)>
{
};

template<std::size_t I, typename... Dims>
struct std::tuple_element<I, kwk::__::compressed_tuple<Dims...>>
{
  using type = kumi::stored_element_t<I, typename kwk::__::compressed_tuple<Dims...>::base_tuple>;
};

#ifndef KIWAKU_DOXYGEN_INVOKED
// Builder protocol
template<typename... Ts> struct kumi::builder<kwk::__::compressed_tuple<Ts...>>
{
  using type                        = kwk::__::compressed_tuple<Ts...>;

  template<typename... Us> using to = kwk::__::compressed_tuple<Us...>;

  template<typename... Args> [[nodiscard]] KUMI_ABI static constexpr auto make(Args&&... args)
  {
    return kwk::__::compressed_tuple(KUMI_FWD(args)...);
  }

  template<typename... Args> [[nodiscard]] KUMI_ABI static constexpr auto build(Args&&... args)
  {
    return kwk::__::compressed_tuple {KUMI_FWD(args)...};
  }
};

#endif
