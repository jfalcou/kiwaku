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
    // Identifier of the TOPOLOGY option (part of the uniform "field over itself" option protocol)
    // : the space's topology is its own value when carried in an option bag. Both the product
    // space's `bundle_t` and the scalar space's bare `fiber_t` identify through this SAME
    // identifier, so the builder's `get<__::topology>` (keyed on it) finds either : a sub-view /
    // field view carries the parent's re-based topology verbatim, and the builder uses it instead
    // of re-deriving. The pass-through `operator=` (the `layout_id` pattern) lets the option bag
    // carry the topology verbatim. Defined here (the fiber is the more fundamental backend,
    // included before the bundle) so both backends share the one identifier.
    struct topology_id : kumi::identifier<topology_id>
    {
      template<typename Topology> constexpr auto operator=(Topology&& t) const noexcept
      {
        return KWK_FWD(t);
      }

      friend constexpr auto to_str(topology_id) { return kumi::str {"Topology"}; }
    };
    // Named `topology` (not `bundle`) : `bundle` is a common local name, and a namespace-scope
    // constant would shadow it under -Wshadow. The value carried is the space's topology.
    inline constexpr topology_id topology {};
  }

  //====================================================================================================================
  /**
    @ingroup topology
    @brief A metadata-bearing position unit over a shared base : an origin offset.

    The `fiber` is the *topology* of a scalar (single-leaf) space. It lives at the intersection
    between a product factor (field) of the space and the shared blob that backs it.

    Like `shape` / `stride`, the fiber is a list of NTTP dimensions, each dimension carrying its
    own value at compile time (absorbed, zero-storage, EBO-friendly) or marked dynamic by the
    wildcard `kwk::_` (a runtime value stored in the fiber):
    @code
    // A fiber at compile-time byte offset 24 : fully static, sizeof == 1.
    kwk::fiber<float, 24u>;

    // A fiber whose offset is filled at runtime (the bundle's per-field origins).
    kwk::fiber<float, kwk::_> f;
    @endcode

    The KIND (`Element`) leads — a fiber always names its flattened scalar element, which can
    never be `void`. The leaf's byte size is NOT a dimension : it is `sizeof(Element)`, a pure
    type-level fact read by `byte_stride()`. The name is NOT a dimension either : it is implicit
    in the space's kind (a record kind's field labels, positional for a tuple, `"0"` for a
    scalar), read from the kind where the labels are needed — the fiber carries no label.

    A fiber is NOT an accessor. The accessor is the coordinate *morphism* (the operation that maps
    a position onto a physical index); the fiber is the *object* (the data slice / field metadata).
    The accessor tells the collection *how to get* to an index; the fiber tells it *what is there*
    (which field, at what offset, spanning how many bytes).

    The fiber carries ONLY its origin and its leaf identity — the index-dependent part of the
    byte address (the walk) is the space's AXES (`utility/layout/axes.hpp`), the byte-world
    counterpart of the element stride, which the read receives as its own argument (together with
    the shape). A bare fiber at origin 0 is the topology of every one-fiber space : a uniform
    (scalar) collection (leaf 0 of its own single-leaf record), and a field view cut from a
    product parent (its field's leaf, which KEEPS the parent's axes whole — the nested readout
    included).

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
      @brief The index of this fiber's leaf among the flattened leaves of the record its space's
             axes name

      Every one-fiber space paces exactly one leaf of its axes' record : a scalar space paces
      leaf `0` of its own single-leaf record (the default), a field view paces its field's leaf
      of the PARENT's record, kept whole in the view's axes. The read routes through the axes'
      per-leaf readout at this index — `leaf_step<leaf_index>` — when the axes' readout is
      nested (the `nested_blocked` gate : a balanced nested record over a nested block
      hierarchy), and takes the single-`W` walk with the fiber's own element size otherwise.
    **/
    //================================================================================================================
    static constexpr std::size_t leaf_index = Leaf;

    // The read `operator()` below (fiber, base, index, axes) would otherwise HIDE the
    // inherited identity `operator()(topology_id)` of the "field over itself" protocol. Re-expose
    // it : the two overloads differ in arity, so resolution stays unambiguous (the `bundle_t`
    // pattern).
    using __::self_property<fiber_t<Element, Offset, Leaf>, __::topology_id, Element>::operator();

    // The storage is VALUE-initialized in every ctor, never left default-initialized : a
    // wildcard-form slot left default-initialized read back an indeterminate origin.
    constexpr fiber_t()
        : storage_type()
    {
    }

    // The (kind, offset) value pair, validated against the fiber's own static/dynamic pattern
    // (a static slot takes a matching constant or a wildcard, a dynamic slot any convertible
    // runtime value). The kind leads the value list (the CTAD guide deduces it from this first
    // argument) — the value itself is a type tag, only its TYPE is read.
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

      Its contiguous per-element byte step. A pure type-level fact (`sizeof(Element)`) — not a
      dimension, not a stored value.

      @return the per-element byte stride of the leaf.
    **/
    //================================================================================================================
    static constexpr std::size_t byte_stride() noexcept { return sizeof(Element); }

    //================================================================================================================
    /**
      @brief Exposes the fiber as its own topology

      The shared topology interface — the SAME surface `bundle_t` exposes, so the collection
      reads every space uniformly through `topology()`. A bare fiber is a single-leaf space :
      one contiguous `Element` region at its origin, addressed by the shared index domain.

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

      The shared RESOLVE step (the byte offset → typed reference), used by the fiber's own
      `operator()` and by the bundle's per-leaf read : the region base (the blob base plus the
      fiber's own origin) advanced by the index-dependent byte step, reinterpreted to the scalar
      type and `std::launder`-ed. Constness is carried by `Base` — a `std::byte const*` yields
      `Element const*`, a `std::byte*` yields `Element*`, so no const_cast is ever needed.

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

      A reference to the scalar `Element`. The space's AXES are THREADED from the enclosing
      collection for interface uniformity with `bundle_t` : the index-dependent byte step is
      the axes' own per-leaf readout at the fiber's own leaf. When the axes' readout is nested
      (the `nested_blocked` gate — a balanced nested record over a nested block hierarchy, as
      a field view keeps the parent's axes whole), the fiber addresses its leaf `leaf_index`
      through the axes' NESTED per-leaf readout (`leaf_step`), the same formula the bundle's
      `get<J>` uses for its per-leaf read. Otherwise the single-`W` walk with the fiber's own
      element size threaded in — so a flat one degenerates to the contiguous
      `index · sizeof(Element)` walk and a blocked one decomposes against the inner block.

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
  // CTAD : the kind leads (a fiber always names its scalar element), the trailing value is the
  // offset, mapped to its NTTP by the shared `as_dimension_v` rule (a compile-time value keeps
  // its constant, a runtime value — or the wildcard — becomes `kwk::_`).
  template<typename E, concepts::deep_extent S0>
  fiber_t(E, S0&&) -> fiber_t<E, __::as_dimension_v<std::unwrap_ref_decay_t<S0>>>;
} // namespace kwk
