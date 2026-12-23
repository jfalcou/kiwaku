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
    template<kumi::concepts::product_type T> constexpr auto operator=(T&& t) const
    {
      return as_shape(KIWAKU_FWD(t));
    }

    friend constexpr auto to_str(shape_id) { return kwk::str {"Shape"}; }
  };

  struct stride_id : kumi::identifier<stride_id>
  {
    template<kumi::concepts::product_type T> constexpr auto operator=(T&& t) const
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

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_layout
    @brief Identifier of the option that names the layout of a collection

    `self_property` is the base class of a value that is
    [its own option](@ref kwk_dev_builder_options). A `kwk::layout<Shape, Stride>` derives from
    `self_property` with `layout_id` as its identifier class. `to_str` returns the label of the
    option, `"Layout"`. The builder reads no option of this identifier, since it computes a
    collection's layout from its shape and its stride. The library defines no object of the class.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp layout_id
  **/
  //====================================================================================================================
  struct layout_id : kumi::identifier<layout_id>
  {
    template<typename Layout> constexpr auto operator=(Layout&& l) const noexcept
    {
      return KIWAKU_FWD(l);
    }

    friend constexpr auto to_str(layout_id) { return kwk::str {"Layout"}; }
  };

  //====================================================================================================================
  /**
    @ingroup kiwaku_developer_accessor
    @brief Identifier of the option that names the pipeline of a collection

    `self_property` is the base class of a value that is
    [its own option](@ref kwk_dev_builder_options). A `kwk::pipeline` derives from
    `self_property` with `accessor_id` as its identifier class. `to_str` returns the label of the
    option, `"Accessor"`. The object `kwk::__::accessor` is of this class. Its `operator=` returns
    its argument unchanged, so the [builder](@ref kwk_dev_builder) receives the same pipeline from
    `kwk::__::accessor = p` as from `p`.

    ## Example:
    @snippet{trimleft} doc/developer/layout_internals.cpp accessor_id
  **/
  //====================================================================================================================
  struct accessor_id : kumi::identifier<accessor_id>
  {
    template<typename Accessor> constexpr auto operator=(Accessor&& a) const noexcept
    {
      return KIWAKU_FWD(a);
    }

    friend constexpr auto to_str(accessor_id) { return kwk::str {"Accessor"}; }
  };
}
