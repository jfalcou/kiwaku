//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/dependencies.hpp>
#include <kiwaku/concepts/collection.hpp>
#include <kiwaku/concepts/fully.hpp>
#include <kiwaku/detail/product_type.hpp>

#include <type_traits>
#include <utility>

namespace kwk::__
{
  template<typename T> inline constexpr bool mutable_leaves_v = !std::is_const_v<T>;

  template<typename... Ts>
  using mutable_leaves_trait = std::bool_constant<(mutable_leaves_v<Ts> && ...)>;

  template<kumi::concepts::product_type T>
  inline constexpr bool mutable_leaves_v<T> =
      !std::is_const_v<T> && kumi::apply_traits_t<mutable_leaves_trait, T>::value;

  template<typename C>
  inline constexpr bool static_shape_v =
      kwk::concepts::fully_static<std::remove_cvref_t<decltype(std::declval<C&>()->shape())>>;

  template<std::size_t> using cell_position_t = kwk::config::position_type;

  template<typename C>
  using cell_sequence_t = std::make_index_sequence<
      kumi::size_v<decltype(kumi::flatten_all(std::declval<C&>()->shape()))>>;

  template<typename C, typename V>
  inline constexpr bool nothrow_cell_write_v = []<std::size_t... I>(std::index_sequence<I...>)
  {
    return noexcept(std::declval<C&>()[ std::declval<cell_position_t<I>>()... ] =
                        std::declval<V const&>());
  }(cell_sequence_t<C> {});

  template<typename Out, typename In, typename OutCell, typename InCell>
  inline constexpr bool nothrow_leaf_assign_v = []<std::size_t... J>(std::index_sequence<J...>)
  {
    using out_refs = decltype(leaf_refs_of<typename Out::value_type>(std::declval<OutCell>()));
    using in_refs  = decltype(leaf_refs_of<typename In::value_type>(std::declval<InCell>()));
    return (
        std::is_nothrow_assignable_v<std::remove_reference_t<kumi::element_t<J, out_refs>>&,
                                     std::remove_reference_t<kumi::element_t<J, in_refs>> const&> &&
        ...);
  }(std::make_index_sequence<kumi::size_v<kwk::leaves_t<typename Out::value_type>>> {});

  template<typename Out, typename In>
  inline constexpr bool nothrow_cell_copy_v = []<std::size_t... I>(std::index_sequence<I...>)
  {
    if constexpr(kumi::concepts::product_type<typename Out::value_type>)
      return noexcept(std::declval<Out&>()[ std::declval<cell_position_t<I>>()... ]) &&
             noexcept(std::declval<In const&>()[ std::declval<cell_position_t<I>>()... ]) &&
             nothrow_leaf_assign_v<
                 Out,
                 In,
                 decltype(std::declval<Out&>()[ std::declval<cell_position_t<I>>()... ]),
                 decltype(std::declval<In const&>()[ std::declval<cell_position_t<I>>()... ])>;
    else
      return noexcept(std::declval<Out&>()[ std::declval<cell_position_t<I>>()... ] =
                          std::declval<In const&>()[ std::declval<cell_position_t<I>>()... ]);
  }(cell_sequence_t<In> {});

  template<typename C>
  concept writable_cells = kwk::concepts::writable_storage<C> &&
                           mutable_leaves_v<typename std::remove_cvref_t<C>::value_type>;
}
