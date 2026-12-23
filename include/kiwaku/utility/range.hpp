//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/utility/layout/shape.hpp>

namespace kwk
{
  namespace __
  {
    // Kumi only supports one-dimensional raw arrays : peel multi-dimensional C-arrays rank by rank
    // here.
    template<typename T> struct container_layer
    {
      using type = kumi::container_type_t<T>;
    };
    template<typename T, std::size_t N> struct container_layer<T[ N ]>
    {
      using type = T;
    };
    template<typename T, std::size_t N> struct container_layer<T const[ N ]>
    {
      using type = T const;
    };
    template<typename T, std::size_t N> struct container_layer<T (&)[ N ]>
    {
      using type = T;
    };

    template<typename T> using container_layer_t = typename container_layer<T>::type;

    // Weird requirements : to investigate
    template<typename T> extern container_layer_t<T>       member_t;
    template<typename T> extern container_layer_t<T> const member_t<T const>;
    template<typename T> extern container_layer_t<T> const member_t<T const&>;
  }

  //====================================================================================================================
  /**
    @ingroup utility
    @brief The qualified underlying element type of a range-like type

    `container_member_t<T>` strips the range `T` down to the (possibly cv-qualified) type of its
    elements, peeling multi-dimensional raw C-arrays that kumi's `container_type` alone cannot.

    @tparam T the range-like type to analyze.
  **/
  //====================================================================================================================
  template<typename T> using container_member_t = decltype(__::member_t<T>);

  //====================================================================================================================
  /**
    @ingroup utility
    @brief The qualified underlying element type of a range-like type, as a type trait

    The classic `::type` form of `container_member_t<T>`.

    @tparam T the range-like type to analyze.
  **/
  //====================================================================================================================
  template<typename T> struct container_member
  {
    using type = container_member_t<T>;
  };

  //====================================================================================================================
  /**
    @ingroup utility
    @brief The shape of a range-like object, from the type of its elements

    `container_shape<T>` has one static extent per container layer of a nested range-like `T`,
    the outer layer first, so `int[2][3]` and `std::array<std::array<int, 3>, 2>` give the shape
    `{2_c, 3_c}`. A type that is not a range gives the empty shape.

    @tparam T the range-like type to analyze.
  **/
  //====================================================================================================================
  template<typename T> struct container_shape
  {
    static constexpr auto value = kwk::__::shape_t<> {};
  };

  template<kwk::concepts::range T> struct container_shape<T>
  {
    static constexpr auto value = kumi::apply(
        [](auto... inner) { return kwk::__::shape_t {fixed<kumi::container_size_v<T>>, inner...}; },
        container_shape<__::container_layer_t<T>>::value);
  };

  //====================================================================================================================
  /**
    @ingroup utility
    @brief The shape of a range-like type, as a variable template

    The `value` of `container_shape<T>`.

    @tparam T the range-like type to analyze.
  **/
  //====================================================================================================================
  template<typename T> inline constexpr auto container_shape_v = container_shape<T>::value;

  //====================================================================================================================
  /**
    @ingroup utility
    @brief Pointer to the first element of a range-like value

    Static containers recurse to the first element ; otherwise falls back to `kwk::data` for
    ranges, the pointer itself for pointers, and the value's address.

    @tparam T the range-like type.
    @param val the value to read the base address of.
    @return a pointer to the first element of `val` (or to `val` itself when it is not a range).
  **/
  //====================================================================================================================
  template<typename T> constexpr auto*       container_base_address(T&& val)
  {
    if constexpr(kumi::concepts::static_container<T>)
      return container_base_address(KIWAKU_FWD(val)[ 0 ]);
    else if constexpr(concepts::range<T>) return kwk::data(KIWAKU_FWD(val));
    else if constexpr(concepts::pointer<T>) return KIWAKU_FWD(val);
    else return &val;
  }

  //====================================================================================================================
  /**
    @ingroup utility
    @brief The element type of a range-like type, with the pointer stripped

    The pointed-to type of `container_base_address` — the actual element type the storage starts
    with.

    @tparam T the range-like type to analyze.
  **/
  //====================================================================================================================
  template<typename T>
  using container_base_t =
      std::remove_pointer_t<decltype(container_base_address(std::declval<T>()))>;
}
