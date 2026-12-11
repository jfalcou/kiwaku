//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/abi.hpp>
#include <kiwaku/detail/dependencies.hpp>

#include <type_traits>

namespace kwk::__
{
  struct row_major_mapping;
  struct wildcard_t;
}

namespace kwk
{
  struct soa;

  template<typename O = __::row_major_mapping, typename Interleaving = soa>
  struct storage_order_option;

  template<kumi::concepts::product_type T> constexpr auto as_shape(T&& t);
  template<kumi::concepts::product_type T> constexpr auto as_stride(T&& t);
}

namespace kwk::__
{
  struct shape_id : kumi::identifier<shape_id>
  {
    template<kumi::concepts::product_type T> constexpr auto operator=(T&& t) const noexcept
    {
      return as_shape(KIWAKU_FWD(t));
    }

    friend constexpr auto to_str(shape_id) { return kwk::str {"Shape"}; }
  };

  struct stride_id : kumi::identifier<stride_id>
  {
    template<kumi::concepts::product_type T> constexpr auto operator=(T&& t) const noexcept
    {
      return as_stride(KIWAKU_FWD(t));
    }

    friend constexpr auto to_str(stride_id) { return kwk::str {"Stride"}; }
  };

  struct storage_order_id : kumi::identifier<storage_order_id>
  {
    template<typename O, typename R>
    constexpr auto operator=(storage_order_option<O, R>) const noexcept
    {
      return storage_order_option<O, R> {};
    }

    template<typename Func>
      requires(std::is_empty_v<Func>)
    constexpr auto operator=(Func) const noexcept
    {
      return storage_order_option<Func> {};
    }

    friend constexpr auto to_str(storage_order_id) { return kwk::str {"Storage Order"}; }
  };
}
