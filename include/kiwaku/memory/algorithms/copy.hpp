//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/concepts.hpp>
#include <kiwaku/memory/utils.hpp>

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup memory
    @brief Copies every cell of `in` into the cell of `out` at the same position.

    The function reads and writes each element through `operator[]` and never reads `data()`, so
    it accepts any stride and any storage order. Each collection is addressed from its own base
    index, and an element of a [record](@ref kwk_dev_record) is assigned leaf by leaf.

    `out` and `in` have the same shape: a mismatch of static shapes does not compile, and a
    mismatch of dynamic shapes is undefined behavior. A call whose `out` has read-only cells does
    not compile: a view over const data, or a table of a const kind.

    The call is `noexcept` when both shapes are static and neither the access to a cell nor the
    assignment of a cell of `in` to a cell of `out` can throw.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct copy_t
  {
    template<kwk::concepts::collection Out, kwk::concepts::collection In>
      requires(kwk::__::writable_cells<Out>)
    constexpr void operator()(Out& o, In const& in) const
        noexcept(kwk::__::static_shape_v<Out> && kwk::__::static_shape_v<In> &&
                 kwk::__::nothrow_cell_copy_v<Out, In>)
    {
      using out_shape = std::remove_cvref_t<decltype(o->shape())>;
      using in_shape  = std::remove_cvref_t<decltype(in->shape())>;
      if constexpr(kwk::__::static_shape_v<Out> && kwk::__::static_shape_v<In>)
        static_assert(out_shape {} == in_shape {},
                      "[KIWAKU] - kwk::copy needs an output and an input of the same shape");
      else
        KIWAKU_ASSUME(o->shape() == in->shape(),
                      "[KIWAKU] - kwk::copy needs an output and an input of the same shape");

      auto const d0 = static_cast<kwk::config::position_type>(kwk::__::base_origin_of(o));
      auto const s0 = static_cast<kwk::config::position_type>(kwk::__::base_origin_of(in));
      kwk::__::for_each(
          [ & ](auto... idxs)
          {
            if constexpr(kumi::concepts::product_type<typename Out::value_type>)
            {
              auto out_p    = o[ d0 + static_cast<kwk::config::position_type>(idxs)... ];
              auto in_p     = in[ s0 + static_cast<kwk::config::position_type>(idxs)... ];
              auto out_refs = kwk::__::leaf_refs_of<typename Out::value_type>(out_p);
              auto in_refs  = kwk::__::leaf_refs_of<typename In::value_type>(in_p);
              kumi::for_each(
                  [](auto& o_ref, auto const& i_ref) { o_ref = i_ref; }, out_refs, in_refs);
            }
            else
              o[ d0 + static_cast<kwk::config::position_type>(idxs)... ] =
                  in[ s0 + static_cast<kwk::config::position_type>(idxs)... ];
          },
          in->shape());
    }
  } inline constexpr copy {};
}
