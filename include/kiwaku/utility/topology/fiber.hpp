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
    // Identifier of the TOPOLOGY option (the uniform "field over itself" protocol) : bundle and
    // bare fiber share it, so the builder's `get<__::topology>` finds either.
    struct topology_id : kumi::identifier<topology_id>
    {
      template<typename Topology> constexpr auto operator=(Topology&& t) const noexcept
      {
        return KWK_FWD(t);
      }

      friend constexpr auto to_str(topology_id) { return kumi::str {"Topology"}; }
    };
    // Named `topology`, not `bundle` : a namespace-scope `bundle` would shadow that common local
    // name under -Wshadow.
    inline constexpr topology_id topology {};
  }

  //====================================================================================================================
  /**
    @ingroup topology
    @brief A metadata-bearing position unit over a shared base : an origin offset.

    The topology of a scalar (single-leaf) space : the kind leads, the offset is its only state.
    @code
    kwk::fiber<float, 24u>;       // a fiber at compile-time byte offset 24 (fully static, sizeof ==
  1) kwk::fiber<float, kwk::_> f;  // an offset filled at runtime (the bundle's per-field origins)
    @endcode

    ## Example:
    @include doc/vector.cpp
  **/
  //====================================================================================================================
  template<typename Element, concepts::extent auto Offset = kwk::_, std::size_t Leaf = 0>
  struct fiber_t
      : __::self_property<fiber_t<Element, Offset, Leaf>, __::topology_id, Element>
      , __::compressed_tuple<as_normalized_dimension_t<Offset>>
  {
    //================================================================================================================
    /**
      @brief The offset storage : a `compressed_tuple` of the normalized form.

      A `constant<N>` (absorbed) for a compile-time value, the runtime `size_type` for a
      wildcard one. EBOs to zero bytes when static.
    **/
    //================================================================================================================
    using storage_type = __::compressed_tuple<as_normalized_dimension_t<Offset>>;

    //================================================================================================================
    /**
      @brief The index of this fiber's leaf among the flattened leaves of its axes' record

      A one-fiber space paces exactly one leaf : a scalar paces leaf `0` of its own record, a
      field view its field's leaf of the parent's, kept whole.
    **/
    //================================================================================================================
    static constexpr std::size_t leaf_index = Leaf;

    // Re-expose the inherited identity `operator()(topology_id)` : the 4-arg read below would hide
    // it, breaking the option bag's `field` requirement (the arities keep resolution unambiguous).
    using __::self_property<fiber_t<Element, Offset, Leaf>, __::topology_id, Element>::operator();

    // The storage is VALUE-initialized in every ctor : a wildcard-form slot left
    // default-initialized would read back an indeterminate origin.
    constexpr fiber_t()
        : storage_type()
    {
    }

    // The (kind, offset) pair : the kind is a type tag, only its TYPE is read ; the offset
    // validates against the fiber's static / dynamic pattern.
    template<concepts::extent S0>
      requires(storage_type::template follow_mapping<kumi::tuple<S0>>())
    constexpr fiber_t(Element, S0 off)
        : storage_type {KWK_FWD(off)}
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
      @brief The in-blob byte size of this fiber's leaf.

      Its contiguous per-element byte step : a pure type-level fact (`sizeof(Element)`) — not a
      dimension, not a stored value.

      @return the per-element byte stride of the leaf.
    **/
    //================================================================================================================
    static constexpr std::size_t byte_stride() noexcept { return sizeof(Element); }

    //================================================================================================================
    /**
      @brief Exposes the fiber as its own topology

      The same topology surface `bundle_t` exposes, so every space reads uniformly.

      @tparam Self the fiber's own type (value, lvalue or rvalue reference).
      @param self the fiber to expose.
      @return the fiber itself, forwarded with the value category of `self`.
    **/
    //================================================================================================================
    template<typename Self>
    [[nodiscard]] KWK_ABI constexpr decltype(auto) topology(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, fiber_t>;
      return std::forward_like<Self>(static_cast<self_t&>(self));
    }

    //================================================================================================================
    /**
      @brief The base pointer of the fiber's region

      The fiber's region starts at the blob base plus its own (possibly runtime) origin.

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

      The shared read of the fiber's `operator()` and the bundle's per-leaf read : base + the
      fiber's origin advanced by the byte step, reinterpreted and `std::launder`-ed.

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
      return *std::launder(reinterpret_cast<out_t*>(
          reinterpret_cast<std::uintptr_t>(base) + static_cast<std::size_t>(self.offset()) + step));
    }

    //================================================================================================================
    /**
      @brief The `index`-th point of the space the fiber covers, over the blob base

      A reference to the scalar `Element` ; the byte step is the axes' per-leaf readout at the
      fiber's own leaf.

      @tparam Self the self type.
      @tparam Base the base pointer type.
      @tparam Axes the axes type carrying the byte readout.
      @tparam Shp the shape of the space.
      @param base the blob base pointer.
      @param index the dense slot to address.
      @param ax the space's axes.
      @return a reference to the element at `index`.
    **/
    //================================================================================================================
    template<typename Self, typename Base, typename Axes, concepts::shape Shp>
    constexpr decltype(auto) operator()(this Self&                 self,
                                        Base*                      base,
                                        kwk::config::position_type index,
                                        Axes const&                ax,
                                        Shp const&)
    {
      if constexpr(Axes::template nested_blocked<Shp>())
        return self.resolve(base, ax.template leaf_step<Leaf, Shp>(index));
      else return self.resolve(base, ax.template step<Shp>(index, sizeof(Element)));
    }
  };

  //====================================================================================================================
  /**
    @ingroup topology
    @brief The fiber type (natural name of the property, the `shape`/`stride` pattern)

    @tparam Element the scalar element the fiber names.
    @tparam Offset the origin offset (a compile-time value or the `kwk::_` wildcard).
  **/
  //====================================================================================================================
  template<typename Element, concepts::extent auto Offset = kwk::_>
  using fiber = fiber_t<Element, Offset>;

  //====================================================================================================================
  // CTAD : the kind leads ; the trailing offset maps to an NTTP via the shared `as_dimension_v`
  // (a compile-time value keeps its constant, a runtime one — or the wildcard — becomes `kwk::_`).
  template<typename E, concepts::deep_extent S0>
  fiber_t(E, S0&&) -> fiber_t<E, __::as_dimension_v<std::unwrap_ref_decay_t<S0>>>;
} // namespace kwk
