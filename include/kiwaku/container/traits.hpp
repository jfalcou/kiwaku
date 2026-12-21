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
    @brief A collection's shape type

    The alias is the type of `c->shape()` for an object `c` of type `T`, without reference or
    qualifier, and does not compile for a type without the member `shape()`. The shape class is
    `kwk::__::shape_t`, which has the same name as this alias in another namespace.

    The aliases for a collection's other members are defined the same way:
      - `kwk::stride_t`: the type of `c->stride()`.
      - `kwk::layout_t`: the type of `c->layout()`.
      - `kwk::storage_t`: the type of `c->storage()`.
      - `kwk::accessor_t`: the type of `c->accessor()`.
      - `kwk::axes_t`: the type of `c->axes()`.
      - `kwk::topology_t`: the type of `c->topology()`.
      - `kwk::kind_t`: the type of `c->kind()`.

    @tparam T the collection type.
  **/
  //====================================================================================================================
  // The bare `shape_t` is this readout ; the layout's shape class is `__::shape_t`.
  template<typename T>
    requires requires { std::declval<T>()->shape(); }
  using shape_t = std::remove_cvref_t<decltype(std::declval<T>()->shape())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief A collection's stride type, the type of `c->stride()`

    @tparam T the collection type.
  **/
  //====================================================================================================================
  // The bare `stride_t` is this readout ; the layout's stride class is `__::stride_t`.
  template<typename T>
    requires requires { std::declval<T>()->stride(); }
  using stride_t = std::remove_cvref_t<decltype(std::declval<T>()->stride())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief A collection's layout type, the type of `c->layout()`

    @tparam T the collection type.
  **/
  //====================================================================================================================
  // The bare `layout_t` is this readout ; the layout class is `__::layout_t`.
  template<typename T>
    requires requires { std::declval<T>()->layout(); }
  using layout_t = std::remove_cvref_t<decltype(std::declval<T>()->layout())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief A collection's storage type, the type of `c->storage()`

    The alias does not compile for a generator, which has no storage.

    @tparam T the collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->storage(); }
  using storage_t = std::remove_cvref_t<decltype(std::declval<T>()->storage())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief A collection's accessor type, the type of `c->accessor()`

    @tparam T the collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->accessor(); }
  using accessor_t = std::remove_cvref_t<decltype(std::declval<T>()->accessor())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief A collection's axes type, the type of `c->axes()`

    @tparam T the collection type.
  **/
  //====================================================================================================================
  // The bare `axes_t` is this readout ; the axes product class is `__::axes_t`.
  template<typename T>
    requires requires { std::declval<T>()->axes(); }
  using axes_t = std::remove_cvref_t<decltype(std::declval<T>()->axes())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief A collection's topology type, the type of `c->topology()`

    The topology is a `kwk::__::fiber_t` for a scalar kind and a `kwk::__::bundle_t` for a record.

    @tparam T the collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->topology(); }
  using topology_t = std::remove_cvref_t<decltype(std::declval<T>()->topology())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief A collection's kind option type, the type of `c->kind()`

    @tparam T the collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->kind(); }
  using kind_t = std::remove_cvref_t<decltype(std::declval<T>()->kind())>;

  //====================================================================================================================
  /**
    @ingroup container
    @brief A collection's kind, the member `element_type` of `kind_t<T>`

    The kind is a scalar type, or the record for a collection of records.

    @tparam T the collection type.
  **/
  //====================================================================================================================
  template<typename T>
    requires requires { std::declval<T>()->kind(); }
  using value_type = typename kind_t<T>::element_type;

  //====================================================================================================================
  /**
    @ingroup container
    @brief The interleaving of a topology or of a storage order

    The alias is the member type `interleaving` of `std::remove_cvref_t<T>`, and `kwk::soa` for
    a type without that member.

    @tparam T the type of a topology or of a storage order.
  **/
  //====================================================================================================================
  template<typename T>
  using interleaving_t = typename __::interleaving_of<std::remove_cvref_t<T>>::type;

  //====================================================================================================================
  /**
    @ingroup container
    @brief A topology's record

    The alias is the kind of a `kwk::bundle`, and the member type `record` of any other topology.

    @tparam T a topology type.
  **/
  //====================================================================================================================
  template<typename T> using topology_record_t = typename __::topology_record_of<T>::type;
}
