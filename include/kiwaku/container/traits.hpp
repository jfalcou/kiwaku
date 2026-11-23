//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup container
    @brief The shape type carried by a collection

    Reaches *through* a collection's `properties` object (via `operator->`), so it gives the
    proper type regardless of which storage/bundle/accessor the collection is built upon.

    @tparam T a collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->shape(); }
  using shape_type = std::remove_cvref_t<decltype(std::declval<T>()->shape())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The stride type carried by a collection

    @tparam T a collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->stride(); }
  using stride_type = std::remove_cvref_t<decltype(std::declval<T>()->stride())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The layout type carried by a collection

    @tparam T a collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->layout(); }
  using layout_type = std::remove_cvref_t<decltype(std::declval<T>()->layout())>;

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
  using accessor_type = std::remove_cvref_t<decltype(std::declval<T>()->accessor())>;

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

    The kind's `element_type` : a scalar for a uniform collection, the record itself for a
    product (SoA) one.

    @tparam T a collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->kind(); }
  using value_type = typename kind_t<T>::element_type;
}
