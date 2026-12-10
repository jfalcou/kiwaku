//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/utility/topology/bundle.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup container
    @brief The shape type carried by a collection

    Read through the collection's `operator->` properties object, so it is the type regardless
    of which storage / bundle / accessor the collection is built upon.

    @tparam T a collection type.
  **/
  //====================================================================================================================
  // The bare `shape_t` is this readout ; the layout's shape class is `__::shape_t`.
  template<typename T>
    requires requires { std::declval<T>()->shape(); }
  using shape_t = std::remove_cvref_t<decltype(std::declval<T>()->shape())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The stride type carried by a collection

    @tparam T a collection type.
  **/
  //====================================================================================================================
  // The bare `stride_t` is this readout ; the layout's stride class is `__::stride_t`.
  template<typename T>
    requires requires { std::declval<T>()->stride(); }
  using stride_t = std::remove_cvref_t<decltype(std::declval<T>()->stride())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The layout type carried by a collection

    @tparam T a collection type.
  **/
  //====================================================================================================================
  // The bare `layout_t` is this readout ; the layout class is `__::layout_t`.
  template<typename T>
    requires requires { std::declval<T>()->layout(); }
  using layout_t = std::remove_cvref_t<decltype(std::declval<T>()->layout())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The storage type carried by a collection

    @tparam T a collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->storage(); }
  using storage_t = std::remove_cvref_t<decltype(std::declval<T>()->storage())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The accessor type carried by a collection

    @tparam T a collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->accessor(); }
  using accessor_t = std::remove_cvref_t<decltype(std::declval<T>()->accessor())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The axes type carried by a collection

    The type-level tuple of the space's individual axes — derived from the (kind, shape, storage
    order) at construction for a built table or a sub-view, kept from the parent for a field view.

    @tparam T a collection type.
  **/
  //====================================================================================================================
  // The bare `axes_t` is this readout ; the axes product class is `__::axes_t`.
  template<typename T>
    requires requires { std::declval<T>()->axes(); }
  using axes_t = std::remove_cvref_t<decltype(std::declval<T>()->axes())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The topology type carried by a collection

    The bundle of a product space, the bare fiber of a one-fiber one ; the record the space paces
    and the order's interleaving ride it.

    @tparam T a collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->topology(); }
  using topology_t = std::remove_cvref_t<decltype(std::declval<T>()->topology())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The kind option type carried by a collection

    @tparam T a collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->kind(); }
  using kind_t = std::remove_cvref_t<decltype(std::declval<T>()->kind())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The element type of a collection's kind

    The kind's `element_type` : a scalar for a uniform collection, the record for a product (SoA)
    one.

    @tparam T a collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->kind(); }
  using value_type = typename kind_t<T>::element_type;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The interleaving a topology or a storage order paces under

    One extraction serves the three carriers through their own `interleaving` member ; a type
    that carries none falls back to the default interleaving.

    @tparam T a topology (bundle / bare fiber) or a storage order (option / bare).
  **/
  //====================================================================================================================
  template<typename T>
  using interleaving_t = typename __::interleaving_of<std::remove_cvref_t<T>>::type;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The record a topology paces

    The bare fiber's own record (its element), the bundle's kind.

    @tparam T a topology (bundle / bare fiber).
  **/
  //====================================================================================================================
  template<typename T> using topology_record_t = typename __::topology_record_of<T>::type;
}
