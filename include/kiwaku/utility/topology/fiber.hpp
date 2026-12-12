//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/configuration.hpp>
#include <kiwaku/concepts/extent.hpp>
#include <kiwaku/concepts/layout.hpp>
#include <kiwaku/detail/detail.hpp>
#include <kiwaku/traits/dimension.hpp>
#include <kiwaku/utility/layout/shape.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <cstdint>
#include <new>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    // TOPOLOGY option identifier : `bundle_t` and `fiber_t` identify through this SAME identifier
    // so the builder's `get<topology>` finds either ; defined here so both backends share it.
    struct topology_id : kumi::identifier<topology_id>
    {
      template<typename Topology> constexpr auto operator=(Topology&& t) const noexcept
      {
        return KIWAKU_FWD(t);
      }

      friend constexpr auto to_str(topology_id) { return kwk::str {"Topology"}; }
    };
  }

  //================================================================================================================
  /**
    @ingroup topology
    @brief The topology option : the space's topology (bundle or bare fiber)
  **/
  //================================================================================================================
  inline constexpr __::topology_id topology {};

  namespace __
  {
    // The storage form of an origin : a run-time one is a number of bytes, which `size_type`, the
    // type of the numbers of elements, may be too small for.
    template<concepts::extent auto Offset>
    using as_origin_t = __::conditional_t<kwk::is_wildcard_v<decltype(Offset)>,
                                          std::size_t,
                                          as_normalized_dimension_t<Offset>>;

    //====================================================================================================================
    /**
      @ingroup topology
      @brief A metadata-bearing position unit over a shared base : an origin offset.

      A list of NTTP dimensions, absorbed (zero-storage) or dynamic via the wildcard `kwk::_`:
      @code
      // A fiber at compile-time byte offset 24 : fully static, sizeof == 1.
      kwk::fiber<float, 24u>;

      // A fiber whose offset is filled at runtime (the bundle's per-field origins).
      kwk::fiber<float, kwk::_> f;
      @endcode

      ## Example:
      @include doc/vector.cpp
    **/
    //====================================================================================================================
    template<typename Element, concepts::extent auto Offset = kwk::_>
    struct KIWAKU_STRUCT_ABI fiber_t
        : __::self_property<fiber_t<Element, Offset>, __::topology_id, Element>
        , __::compressed_tuple<as_origin_t<Offset>>
    {
      //================================================================================================================
      /**
        @brief The offset storage : a `compressed_tuple` of the normalized form.
      **/
      //================================================================================================================
      using storage_type = __::compressed_tuple<as_origin_t<Offset>>;

      // The record this fiber paces : its own single-leaf record. A bare fiber is a scalar space
      // (a uniform collection, or a field view over one leaf) — the readout is the flat walk,
      // paced by the collection's own stride, so no parent record rides the topology.
      using record       = Element;

      // Re-expose the inherited identity `operator()(topology_id)` : the read `operator()` below
      // would otherwise hide it (the overloads differ in arity, so resolution stays unambiguous).
      using __::self_property<fiber_t<Element, Offset>, __::topology_id, Element>::operator();

      // Value-initialized in every ctor : a default-initialized wildcard slot reads back an
      // indeterminate origin.
      constexpr fiber_t()
          : storage_type()
      {
      }

      // The (kind, offset) value pair, validated by `follow_mapping` ; the kind leads the value
      // list (the CTAD guide deduces it), the value is a type tag — only its TYPE is read.
      template<concepts::extent S0>
        requires(storage_type::template follow_mapping<kumi::tuple<S0>>())
      constexpr fiber_t(Element, S0 off)
          : storage_type {KIWAKU_FWD(off)}
      {
      }

      //================================================================================================================
      /**
        @brief The fiber's origin offset, in bytes, from the blob base

        @return the origin offset, in bytes.
      **/
      //================================================================================================================
      constexpr std::size_t offset() const noexcept
      {
        return static_cast<std::size_t>(get<0>(static_cast<storage_type const&>(*this)));
      }

      //================================================================================================================
      /**
        @brief Exposes the fiber as its own topology

        The shared topology interface `bundle_t` exposes, so the collection reads every space
        uniformly through `topology()`.

        @tparam Self the fiber's own type (value, lvalue or rvalue reference).
        @param self the fiber to expose.
        @return the fiber itself, forwarded with the value category of `self`.
      **/
      //================================================================================================================
      template<typename Self>
      [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) topology(this Self&& self) noexcept
      {
        using self_t = __::copy_cvref_t<Self, fiber_t>;
        return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
      }

      //================================================================================================================
      /**
        @brief The base pointer of the fiber's region

        \f$D_J = \mathrm{base} + o_J\f$: the blob base plus the fiber's own (possibly runtime)
      origin
        \f$o_J\f$ (a byte count, hence the native pointer-arithmetic type `ptrdiff_t`).

        @tparam Base the base pointer type.
        @param base the blob base pointer.
        @return the pointer to the start of the fiber's region.
      **/
      //================================================================================================================
      template<typename Base> constexpr Base* data(Base* base) const noexcept
      {
        // Byte-domain walk : the fiber's origin is a byte count, so the offset stays in the native
        // pointer-arithmetic type `ptrdiff_t` (a `size_type` element count would mis-scale it).
        return base + static_cast<std::ptrdiff_t>(offset());
      }

      //================================================================================================================
      /**
        @brief The element `step` bytes into the fiber's region

        \f$x = * (D_J + \Delta)\f$: the shared RESOLVE step (byte offset → typed reference), used
      by the fiber's own `operator()` and the bundle's per-leaf read.

        @tparam Self the self type.
        @tparam Base the base pointer type.
        @param base the blob base pointer.
        @param step the index-dependent byte step.
        @return the element at `base` + `offset()` + `step`.
      **/
      //================================================================================================================
      template<typename Self, typename Base>
      constexpr decltype(auto) resolve(this Self& self, Base* base, std::size_t step) noexcept
      {
        using out_t = __::conditional_t<std::is_const_v<Base>, Element const, Element>;
        return *std::launder(reinterpret_cast<out_t*>(reinterpret_cast<std::uintptr_t>(base) +
                                                      static_cast<std::size_t>(self.offset()) +
                                                      step));
      }

      //================================================================================================================
      /**
        @brief The `index`-th point of the space the fiber covers, over the blob base

        \f$x_k = * (D_J + k \cdot \lvert E \rvert)\f$: a reference to the scalar `Element`. The
      bare fiber is a flat walk over its own element, the `index` the accessor's dot against the
        collection's own (projected) stride, already in leaf-element units.

        @tparam Self the self type.
        @tparam Base the base pointer type.
        @tparam Axes the (spatial) axes, threaded for interface uniformity.
        @tparam Shp the shape of the space.
        @param base the blob base pointer.
        @param index the dense slot to address.
        @param ax the space's axes (identity only).
        @param shp the shape value (identity only : the flat walk keys off the element size).
        @return a reference to the element at `index`.
      **/
      //================================================================================================================
      template<typename Self, typename Base, typename Axes, concepts::shape Shp>
      constexpr decltype(auto) operator()(this Self&                 self,
                                          Base*                      base,
                                          kwk::config::position_type index,
                                          Axes const&                ax,
                                          Shp const&                 shp)
      {
        (void)ax;  // identity only
        (void)shp; // the flat walk keys off the element size, not the radices
        return self.resolve(base, static_cast<std::size_t>(index) * sizeof(Element));
      }
    };
    //====================================================================================================================
    // CTAD : the kind leads, the trailing value is the offset, mapped to its NTTP by
    // `as_dimension_v`.
    template<typename E, concepts::deep_extent S0>
    fiber_t(E, S0&&) -> fiber_t<E, as_dimension_v<std::unwrap_ref_decay_t<S0>>>;
  } // namespace __

  //====================================================================================================================
  /**
    @ingroup topology
    @brief Alias for the fiber type (natural name of the property)

    @tparam Element the scalar element the fiber names.
    @tparam Offset the origin offset (a compile-time value or the `kwk::_` wildcard).
  **/
  //====================================================================================================================
  template<typename Element, concepts::extent auto Offset = kwk::_>
  using fiber = __::fiber_t<Element, Offset>;

} // namespace kwk
