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
#include <kiwaku/configuration.hpp>
#include <kiwaku/settings/source.hpp>

#include <cstddef>
#include <cstring>
#include <initializer_list>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    // Kind a topology paces : bundle `kind_type`, else fiber `element_type` — SFINAE keeps the
    // non-matching member unnamed.
    template<typename Topo, typename = void> struct topology_kind_of
    {
      using type = typename Topo::element_type;
    };
    template<typename Topo> struct topology_kind_of<Topo, std::void_t<typename Topo::kind_type>>
    {
      using type = typename Topo::kind_type;
    };
    template<typename Topo> using topology_kind_of_t = typename topology_kind_of<Topo>::type;

    template<typename E, typename V>
    void il_fill_flat(V* out, std::size_t& pos, std::initializer_list<E> const& il)
    {
      if constexpr(is_initializer_list_v<E>)
        for(auto const& sub: il) il_fill_flat(out, pos, sub);
      else
        for(auto const& v: il) out[ pos++ ] = v;
    }

    // Mixed-radix slot of walk index `k` under the free embedding : `k = c + e*k'`, `slot = c*s +
    // slot(k')` ; last axis fastest.
    template<std::size_t depth, typename Sl, typename Fl>
    constexpr kwk::config::position_type
    strided_slot_rec(std::size_t k, Sl const& sl, Fl const& fl, kwk::config::position_type acc)
    {
      if constexpr(depth == kumi::size_v<Fl>) return acc;
      else
      {
        constexpr std::size_t i = kumi::size_v<Fl> - 1 - depth;
        auto const            e = static_cast<std::size_t>(kumi::get<i>(fl));
        auto const            s = static_cast<kwk::config::position_type>(kumi::get<i>(sl));
        return strided_slot_rec<depth + 1>(
            k / e, sl, fl, acc + static_cast<kwk::config::position_type>(k % e) * s);
      }
    }

    template<typename E, typename V, typename Stride, typename Flat>
    void il_fill_flat_scatter(V*                              out,
                              std::size_t&                    pos,
                              Stride const&                   stride,
                              Flat const&                     flat,
                              std::initializer_list<E> const& il)
    {
      if constexpr(is_initializer_list_v<E>)
        for(auto const& sub: il) il_fill_flat_scatter(out, pos, stride, flat, sub);
      else
      {
        auto const sl = kumi::flatten_all(stride);
        auto const fl = kumi::flatten_all(flat);
        for(auto const& v: il)
          out[ strided_slot_rec<0>(pos++, sl, fl, kwk::config::position_type {0}) ] = v;
      }
    }

    // Field `I`'s fiber, filled from the I-th inner sub-list via the bundle's per-leaf address :
    // the layout is a space property, never a fill one.
    template<std::size_t I,
             typename V,
             typename ByteBase,
             typename Bundle,
             typename Axes,
             concepts::shape Shp>
    void il_fill_field(ByteBase*                       base,
                       Bundle&                         bundle,
                       Axes const&                     ax,
                       Shp const&                      shp,
                       std::initializer_list<V> const& il)
    {
      std::size_t pos = 0;
      for(auto const& v: il)
      {
        bundle.template get<I>(base, pos, ax, shp) = v;
        ++pos;
      }
    }

    template<std::size_t I,
             typename V,
             typename ByteBase,
             typename Bundle,
             typename Axes,
             concepts::shape Shp,
             typename Stride,
             typename Flat>
    void il_fill_field_scatter(ByteBase*                       base,
                               Bundle&                         bundle,
                               Axes const&                     ax,
                               Shp const&                      shp,
                               Stride const&                   stride,
                               Flat const&                     flat,
                               std::initializer_list<V> const& il)
    {
      auto const  sl  = kumi::flatten_all(stride);
      auto const  fl  = kumi::flatten_all(flat);
      std::size_t pos = 0;
      for(auto const& v: il)
        bundle.template get<I>(
            base, strided_slot_rec<0>(pos++, sl, fl, kwk::config::position_type {0}), ax, shp) = v;
    }
  } // namespace __

  //====================================================================================================================
  /**
    @ingroup memory
    @brief Fill every cell of a collection with a value.

    Iterates the shape assigning `value` via the position operator, nested/product spaces included.

    ## Example:
    @include doc/memory.cpp
  **/
  //====================================================================================================================
  struct fill_t
  {
    template<kwk::concepts::collection InOut, typename T>
    constexpr void operator()(InOut& io, T const& value) const noexcept
    {
      kwk::__::for_each([ & ](auto... idxs) { io[ idxs... ] = value; }, io->shape());
    }

    //================================================================================================================
    // Fresh-region fill : the source's kind selects the fill, the destination's layout never does.
    //================================================================================================================
    template<typename Storage,
             typename Bundle,
             typename Axes,
             concepts::shape Shp,
             typename Stride,
             typename Canon,
             typename Src>
    constexpr void operator()(Storage&                   storage,
                              Bundle&                    bundle,
                              Axes const&                ax,
                              Shp const&                 shp,
                              Stride const&              stride,
                              Canon const&               canon,
                              Src const&                 src,
                              kwk::config::position_type off) const
    {
      using E          = __::topology_kind_of_t<Bundle>;
      // The shape's position count the source paces (one source element per position).
      auto const count = static_cast<kwk::config::position_type>(shp.size());
      // Scatter to `dot(p, stride)` : the sequential flat copy is valid only when `stride == canon`
      // (a gapped or transposed stride names slots, not order).
      if(stride != canon)
      {
        auto const flat = kumi::flatten_all(shp);
        if constexpr(__::is_initializer_list_source_v<Src>)
        {
          // The list's walk IS the canonical walk : its rectangularity was validated at shape
          // derivation.
          if constexpr(kumi::concepts::product_type<E>)
            [ & ]<std::size_t... I>(std::index_sequence<I...>)
            {
              (__::il_fill_field_scatter<I>(
                   storage.data(), bundle, ax, shp, stride, flat, src.list_.begin()[ I ]),
               ...);
            }(std::make_index_sequence<kumi::size_v<E>> {});
          else
          {
            std::size_t pos = 0;
            __::il_fill_flat_scatter(
                reinterpret_cast<E*>(storage.data()), pos, stride, flat, src.list_);
          }
        }
        else if constexpr(requires { src(kwk::config::position_type {0}); })
        {
          // The generator is read per slot (`gen(f)`), no hoistable face invariant.
          __::for_each(
              [ & ](auto... idxs)
              {
                auto const pos  = kumi::tuple {idxs...};
                auto const slot = __::positioned_dot(pos, stride);
                if constexpr(kumi::concepts::product_type<E>)
                {
                  auto const vals =
                      kwk::__::leafs_of<E>(src(static_cast<kwk::config::position_type>(slot)));
                  kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                                 bundle.leaf_refs(storage.data(), slot, ax, shp),
                                 vals);
                }
                else
                  bundle(storage.data(), slot, ax, shp) =
                      src(static_cast<kwk::config::position_type>(slot));
              },
              shp);
        }
        else if constexpr(__::is_collection_source_option<Src>)
        {
          // Scattered double readout : source leaf read at its canonical-walk index, written to the
          // strided slot (face invariants hoisted).
          auto const& s_topo = src.collection()->topology();
          auto const& s_ax   = src.collection()->axes();
          auto const& s_shp  = src.collection()->shape();
          auto* const s_base = source_pointer(src);
          __::for_each(
              [ & ](auto... idxs)
              {
                auto const pos    = kumi::tuple {idxs...};
                auto const slot   = __::positioned_dot(pos, stride);
                auto const srcidx = __::positioned_dot(pos, canon);
                kumi::for_each([](auto& d_ref, auto const& s_ref) { d_ref = s_ref; },
                               bundle.leaf_refs(storage.data(), slot, ax, shp),
                               s_topo.leaf_refs(s_base, off + srcidx, s_ax, s_shp));
              },
              shp);
        }
        else
        {
          // Memory source : per-field pointer product or a record pointer (product kind), one fiber
          // (uniform) ; invariants hoisted.
          auto const sp = source_pointer(src);
          if constexpr(kumi::concepts::product_type<E>)
          {
            if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(sp)>>)
            {
              // Fiber-bundle source : one pointer per flattened leaf, paired with the destination's
              // leaf refs.
              auto const lsrc = kumi::flatten_all(sp);
              __::for_each(
                  [ & ](auto... idxs)
                  {
                    auto const pos    = kumi::tuple {idxs...};
                    auto const slot   = __::positioned_dot(pos, stride);
                    auto const srcidx = __::positioned_dot(pos, canon);
                    auto const srcs = kumi::map([ & ](auto const* p) { return p[ srcidx ]; }, lsrc);
                    kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                                   bundle.leaf_refs(storage.data(), slot, ax, shp),
                                   srcs);
                  },
                  shp);
            }
            else
            {
              // Array-of-structures source : the record is read as its aggregate and transposed
              // across the leaves.
              using record_t          = std::remove_pointer_t<std::remove_cvref_t<decltype(sp)>>;
              auto const* src_records = reinterpret_cast<record_t const*>(sp);
              __::for_each(
                  [ & ](auto... idxs)
                  {
                    auto const pos    = kumi::tuple {idxs...};
                    auto const slot   = __::positioned_dot(pos, stride);
                    auto const srcidx = __::positioned_dot(pos, canon);
                    auto const leaves = kwk::__::leafs_of<E>(src_records[ srcidx ]);
                    kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                                   bundle.leaf_refs(storage.data(), slot, ax, shp),
                                   leaves);
                  },
                  shp);
            }
          }
          else
          {
            // Raw byte copy : the source offset is in BYTES (`srcidx * sizeof(E)`) — a collection
            // source yields a byte pointer, a memory source an element one.
            __::for_each(
                [ & ](auto... idxs)
                {
                  auto const pos    = kumi::tuple {idxs...};
                  auto const slot   = __::positioned_dot(pos, stride);
                  auto const srcidx = __::positioned_dot(pos, canon);
                  std::memcpy(reinterpret_cast<std::byte*>(storage.data()) + slot * sizeof(E),
                              reinterpret_cast<std::byte const*>(sp) + srcidx * sizeof(E),
                              sizeof(E));
                },
                shp);
          }
        }
        return;
      }
      if constexpr(__::is_initializer_list_source_v<Src>)
      {
        // Each inner sub-list fills its own leaf's fiber via the bundle's per-leaf address :
        // layout-independent.
        if constexpr(kumi::concepts::product_type<E>)
          [ & ]<std::size_t... I>(std::index_sequence<I...>)
          {
            (__::il_fill_field<I>(storage.data(), bundle, ax, shp, src.list_.begin()[ I ]), ...);
          }(std::make_index_sequence<kumi::size_v<E>> {});
        else
        {
          std::size_t pos = 0;
          __::il_fill_flat(reinterpret_cast<E*>(storage.data()), pos, src.list_);
        }
      }
      else if constexpr(requires { src(kwk::config::position_type {0}); })
      {
        // Read per flat index ; checked before the collection discriminator : a generator is not a
        // bag slot option.
        if constexpr(kumi::concepts::product_type<E>)
          for(kwk::config::position_type k = 0; k < count; ++k)
          {
            auto const vals = kwk::__::leafs_of<E>(src(k));
            kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                           bundle.leaf_refs(storage.data(), k, ax, shp),
                           vals);
          }
        else
          for(kwk::config::position_type k = 0; k < count; ++k)
            bundle(storage.data(), k, ax, shp) = src(k);
      }
      else if constexpr(__::is_collection_source_option<Src>)
      {
        // Double readout : source leaf read from its own topology at the rebase-anchored flat
        // index, written via the destination bundle's per-leaf address.
        auto const& s_topo = src.collection()->topology();
        auto const& s_ax   = src.collection()->axes();
        auto const& s_shp  = src.collection()->shape();
        auto* const s_base = source_pointer(src);
        for(kwk::config::position_type k = 0; k < count; ++k)
        {
          kumi::for_each([](auto& d_ref, auto const& s_ref) { d_ref = s_ref; },
                         bundle.leaf_refs(storage.data(), k, ax, shp),
                         s_topo.leaf_refs(s_base, off + k, s_ax, s_shp));
        }
      }
      else
      {
        // Memory source : pointer product or record pointer (product kind), one fiber (uniform) ; a
        // record pointer is no borrowable layout.
        auto const sp = source_pointer(src);
        if constexpr(kumi::concepts::product_type<E>)
        {
          if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(sp)>>)
          {
            // Fiber-bundle source : one pointer per flattened leaf, paired with the destination's
            // leaf refs.
            auto const lsrc = kumi::flatten_all(sp);
            for(kwk::config::position_type k = 0; k < count; ++k)
            {
              auto const srcs = kumi::map([ & ](auto const* p) { return p[ k ]; }, lsrc);
              kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                             bundle.leaf_refs(storage.data(), k, ax, shp),
                             srcs);
            }
          }
          else
          {
            // Array-of-structures source : the record is read as its aggregate and transposed
            // across the leaves.
            using record_t          = std::remove_pointer_t<std::remove_cvref_t<decltype(sp)>>;
            auto const* src_records = reinterpret_cast<record_t const*>(sp);
            for(kwk::config::position_type k = 0; k < count; ++k)
            {
              auto const leaves = kwk::__::leafs_of<E>(src_records[ k ]);
              kumi::for_each([](auto& d_ref, auto const& s_v) { d_ref = s_v; },
                             bundle.leaf_refs(storage.data(), k, ax, shp),
                             leaves);
            }
          }
        }
        else std::memcpy(storage.data(), sp, ax.template region_bytes<Shp>(count));
      }
    }
  } inline constexpr fill {};
}
