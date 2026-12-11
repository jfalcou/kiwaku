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

#include <type_traits>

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

  template<typename C>
  concept writable_cells = kwk::concepts::writable_storage<C> &&
                           mutable_leaves_v<typename std::remove_cvref_t<C>::value_type>;
}
