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
    @brief Identifier of the option that gives a collection its topology

    A topology is a fiber or a bundle. Each is its own option, identified by `kwk::topology`. The
    `operator=` of `kwk::topology` returns its argument unchanged. The builder looks for a
    topology under this identifier in the options before it calls `kwk::make_topology`.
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
      @brief The topology of one leaf: its type and the byte at which its values start

      A fiber pairs a leaf's type `Element` with the leaf's origin. The origin is the byte at which
      the leaf's values start after a collection's base pointer. A scalar collection reads its
      elements through one fiber, and a [bundle](@ref kwk_dev_record_bundle) has one fiber per
      record leaf. `kwk::fiber` is the public name of the class.

      The class inherits from `kwk::__::compressed_tuple`, which stores the origin:
        - a constant `Offset`, as in `kwk::fiber<float, 24>`, is part of the type, and the fiber is
          an empty class of size 1.
        - `kwk::_` (the default) gives a run-time origin, stored as one `std::size_t` because an
          origin counts bytes. `kwk::config::size_type` counts elements and may be too small for a
          byte count.

      The constructor `fiber_t(Element, origin)` reads the type of its first argument and ignores
      its value. For a static origin, the constructor accepts `kwk::_` or a constant equal to that
      origin. For a run-time origin, it accepts any value convertible to `std::size_t`. The default
      constructor sets a run-time origin to 0. The deduction guide gives `kwk::fiber<float, kwk::_>`
      for `kwk::fiber {0.f, 24}`, and a static origin of 24 for `kwk::fiber {0.f, 24_c}`.

      A fiber can be passed to a factory without an identifier, as the option that `kwk::topology`
      identifies.

      @tparam Element the leaf type.
      @tparam Offset the origin in bytes, a constant or `kwk::_`.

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
        @brief The base class that stores the origin, empty for a constant origin
      **/
      //================================================================================================================
      using storage_type = compressed_tuple<as_origin_t<Offset>>;

      // The record this fiber paces : its own single-leaf record. A bare fiber is a scalar space
      // (a uniform collection, or a field view over one leaf): the readout is the flat walk,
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
      // list (the CTAD guide deduces it), the value is a type tag: only its TYPE is read.
      template<concepts::extent S0>
        requires(storage_type::template follow_mapping<kumi::tuple<S0>>())
      constexpr fiber_t(Element, S0 off)
          : storage_type {KIWAKU_FWD(off)}
      {
      }

      //================================================================================================================
      /**
        @brief The fiber's origin, in bytes after the base pointer

        @return the origin, a `std::size_t`.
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
        @brief Computes the pointer `base + offset()`

        The origin is added by pointer arithmetic on `Base*`, so the result is `offset()` bytes
        after `base` when `Base` is a byte type.

        @tparam Base the type that `base` points to.
        @param base the collection's base pointer.
        @return the pointer `base + offset()`.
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
        @brief Returns a reference to the `Element` at the byte `base + offset() + step`

        The function computes the reference in three steps:
          - it adds the origin and the byte step to `base` converted to a pointer to `std::byte`.
          - it converts the sum to a pointer to `Element`.
          - it passes that pointer to `std::launder`.

        The caller computes the byte step, since the function reads neither a shape nor a stride.
        The callers are the fiber's `operator()` and a bundle's `get` member.

        @tparam Self the fiber type.
        @tparam Base the type that `base` points to.
        @param base the collection's base pointer.
        @param step the element's byte step.
        @return `Element const&` when `Base` is a `const` type, and `Element&` otherwise.
      **/
      //================================================================================================================
      template<typename Self, typename Base>
      constexpr decltype(auto) resolve(this Self& self, Base* base, std::size_t step) noexcept
      {
        using out_t  = __::conditional_t<std::is_const_v<Base>, Element const, Element>;
        using byte_t = __::conditional_t<std::is_const_v<Base>, std::byte const, std::byte>;
        auto* at = reinterpret_cast<byte_t*>(base) + static_cast<std::ptrdiff_t>(self.offset()) +
                   static_cast<std::ptrdiff_t>(step);
        return *std::launder(reinterpret_cast<out_t*>(at));
      }

      //================================================================================================================
      /**
        @brief Returns a reference to the element at a slot

        The result is `resolve(base, slot * sizeof(Element))`. The slot counts elements of the leaf,
        as the accessor of a scalar collection or of a field view computes it.

        @tparam Self the fiber type.
        @tparam Base the type that `base` points to.
        @param base the collection's base pointer.
        @param slot the element's slot.
        @return a reference to the element at `slot`.
      **/
      //================================================================================================================
      template<typename Self, typename Base>
      constexpr decltype(auto)
      operator()(this Self& self, Base* base, kwk::config::position_type slot) noexcept
      {
        return self.resolve(base, static_cast<std::size_t>(slot) * sizeof(Element));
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
    @brief The public name of `kwk::__::fiber_t`, the topology of one leaf

    @tparam Element the leaf type.
    @tparam Offset the origin in bytes, a constant or `kwk::_`.
  **/
  //====================================================================================================================
  template<typename Element, concepts::extent auto Offset = kwk::_>
  using fiber = __::fiber_t<Element, Offset>;

} // namespace kwk
