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
#include <kiwaku/utility/topology/bundle.hpp>

namespace kwk
{
  namespace __
  {
    //================================================================================================================
    // Region population : copy / transpose a source into an owning storage region (a blob).
    //================================================================================================================
    // Copy a product-kind source into owning storage, element by element, through the bundle's
    // per-leaf address over the space's axes (read with the shape). The source's LAYOUT is
    // detected on the pointer type : a fiber-bundle source (a tuple of per-leaf pointers) is
    // copied per leaf, an array-of-structures source (a pointer to records of the bundle's kind)
    // is transposed from its interleaved records. Both write through the bundle's single leaf
    // address, so the destination layout is irrelevant. The kind is read off the bundle
    // (`kind_type`) — the caller threads no kind argument.
    template<typename Storage, typename Bundle, typename Axes, concepts::shape Shp, typename Sp>
    static constexpr void copy_fibers(Storage&    storage,
                                      Bundle&     bundle,
                                      Axes const& ax,
                                      Shp const&  shp,
                                      Sp const&   sp,
                                      std::size_t count)
    {
      using E               = typename Bundle::kind_type;
      std::byte* const base = storage.data();
      if constexpr(kumi::concepts::product_type<std::remove_cvref_t<Sp>>)
      {
        // A fiber-bundle source : one pointer per flattened leaf.
        auto const lsrc = kumi::flatten_all(sp);
        for(std::size_t k = 0; k < count; ++k)
        {
          [ & ]<std::size_t... I>(std::index_sequence<I...>)
          {
            ((bundle.template get<I>(base, k, ax, shp) = kumi::get<I>(lsrc)[ k ]), ...);
          }(std::make_index_sequence<kumi::size_v<leaves_t<E>>> {});
        }
      }
      else
      {
        // An array-of-structures source : the canonical AoS transpose across every flattened
        // leaf, each sample written through the bundle's per-leaf address.
        using record_t          = std::remove_pointer_t<std::remove_cvref_t<Sp>>;
        auto const* src_records = reinterpret_cast<record_t const*>(sp);
        for(std::size_t k = 0; k < count; ++k)
        {
          auto const leaves = kwk::__::leafs_of<E>(src_records[ k ]);
          [ & ]<std::size_t... I>(std::index_sequence<I...>)
          {
            ((bundle.template get<I>(base, k, ax, shp) = kumi::get<I>(leaves)), ...);
          }(std::make_index_sequence<kumi::size_v<leaves_t<E>>> {});
        }
      }
    }

    // Copy `byte_size` bytes from a memory source pointer `from` into the owning storage region —
    // the uniform-kind populate path (the region holds implicit-lifetime arithmetic bytes, so a
    // byte-for-byte copy is both initialization and population for the current case).
    template<typename Storage, typename From>
    static constexpr void
    copy_region_bytes(Storage& storage, From const* from, std::size_t byte_size)
    {
      std::byte const* from_bytes = reinterpret_cast<std::byte const*>(from);
      std::byte*       to_bytes   = storage.data();
      // Byte-domain walk : the region is a raw byte array, so the pointer loop keeps the native
      // `ptrdiff_t` step type (a `size_type` element count would mis-scale it).
      for(std::ptrdiff_t i = 0; i < static_cast<std::ptrdiff_t>(byte_size); ++i)
        to_bytes[ i ] = from_bytes[ i ];
    }
  }

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Copy every cell of `in` into the corresponding cell of `out`.

    Iterates the source's n-dimensional shape and assigns each element across, using the position
    operator on both collections (`out[idxs...] = in[idxs...]`).

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct copy_t
  {
    template<kwk::concepts::collection Out, kwk::concepts::collection In>
    constexpr void operator()(Out& o, In const& in) const noexcept
    {
      kwk::__::for_each(
          [ & ](auto... idxs)
          {
            if constexpr(kumi::concepts::product_type<typename Out::value_type>)
            {
              // Product kind : assign leaf by leaf, so the copy never depends on a whole-record
              // `operator=` (which is not provided by every accessor). The proxies mirror the
              // kind's nesting, so each is flattened to its scalar leaf references
              // (`leaf_refs_of`) and the leaves are paired by their flat index — the same
              // flattened-leaf model the bundle addresses with. A record containing a tuple
              // flattens to its leaves (kumi's own `flatten_all` cannot: it composes record
              // names), and the const source flattens to const references, so the pairing is
              // one uniform rule for every product kind.
              auto out_p    = o[ idxs... ];
              auto in_p     = in[ idxs... ];
              auto out_refs = kwk::__::leaf_refs_of<typename Out::value_type>(out_p);
              auto in_refs  = kwk::__::leaf_refs_of<typename In::value_type>(in_p);
              [ & ]<std::size_t... L>(std::index_sequence<L...>)
              {
                ((kumi::get<L>(out_refs) = kumi::get<L>(in_refs)), ...);
              }(std::make_index_sequence<kwk::__::leaf_count_v<typename Out::value_type>> {});
            }
            else o[ idxs... ] = in[ idxs... ];
          },
          in->shape());
    }
  } inline constexpr copy {};
}
