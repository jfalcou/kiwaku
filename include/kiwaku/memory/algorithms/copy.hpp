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

namespace kwk
{
  //====================================================================================================================
  /**
    @ingroup memory
    @brief Copies every cell of `in` into the cell of `out` at the same position.

    Each collection is addressed from its own base index. `out` and `in` have the same shape: a
    mismatch of static shapes does not compile, and a mismatch of dynamic shapes is undefined
    behavior.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct copy_t
  {
    template<kwk::concepts::collection Out, kwk::concepts::collection In>
    constexpr void operator()(Out& o, In const& in) const noexcept
    {
      using out_shape = std::remove_cvref_t<decltype(o->shape())>;
      using in_shape  = std::remove_cvref_t<decltype(in->shape())>;
      if constexpr(kwk::concepts::fully_static<out_shape> && kwk::concepts::fully_static<in_shape>)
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
              // Leaf-by-leaf assignment : no whole-record `operator=` (not provided by every
              // accessor); `flatten_all` can't pair record tuples, so leaves pair by flat index.
              auto out_p    = o[ d0 + static_cast<kwk::config::position_type>(idxs)... ];
              auto in_p     = in[ s0 + static_cast<kwk::config::position_type>(idxs)... ];
              auto out_refs = kwk::__::leaf_refs_of<typename Out::value_type>(out_p);
              auto in_refs  = kwk::__::leaf_refs_of<typename In::value_type>(in_p);
              kumi::for_each([](auto& o_ref, auto const& i_ref)
                             { __::write_through(o_ref, i_ref); },
                             out_refs,
                             in_refs);
            }
            else
            {
              // A const kind's constness lands in the fiber (the position operator yields a const
              // reference) : the write goes through `write_through`, the blob is always writable.
              auto& d = o[ d0 + static_cast<kwk::config::position_type>(idxs)... ];
              __::write_through(d, in[ s0 + static_cast<kwk::config::position_type>(idxs)... ]);
            }
          },
          in->shape());
    }
  } inline constexpr copy {};
}
