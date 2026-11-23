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
#include <kiwaku/concepts/layout.hpp>
#include <kiwaku/detail/abi.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/detail/self_property.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/traits/shape.hpp>
#include <kiwaku/utility/layout/axis.hpp>
#include <kiwaku/utility/layout/storage_order.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    // Identifier of the AXES option (part of the uniform "field over itself" option protocol) :
    // the space's axes, their own value when carried in an option bag. The axes are a
    // SELF-CONTAINED value object (an empty one : they are a type-level tuple of axes, so the value
    // holds no state), so the pass-through `operator=` (the `topology_id` pattern) carries it
    // verbatim. The option rides the pack only for a field view — the one space that KEEPS the
    // parent's axes as its readout information (its leaf-only kind cannot re-derive the parent's
    // multi-leaf record geometry) : a field view on the whole has the same shape and stride as the
    // parent, hence the same axes, and a sub-tile of one inherits them, reaching only its own
    // subpart. Every other space derives its axes from its (kind, shape, order) at construction.
    struct axes_id : kumi::identifier<axes_id>
    {
      template<typename T> constexpr auto operator=(T&& t) const noexcept { return KWK_FWD(t); }

      friend constexpr auto               to_str(axes_id) { return kumi::str {"Axes"}; }
    };

    // Named `axes` (not `layout`) : `layout` is a common local name, and a namespace-scope
    // constant would shadow it under -Wshadow. The value carried is the space's axes.
    inline constexpr axes_id axes {};

    //================================================================================================================
    // Byte-geometry primitives shared by the axes (and the bundle's origins) : the arrangement
    // reads off the axes list, the record the axes name, and the aligned-prefix fold over the
    // record's leaves.
    //================================================================================================================
    // Round `n` up to a multiple of `a`. Preconditions : `a` is a power of two (every caller
    // passes an `alignof`), and `n + a - 1` does not wrap (every caller's `n` is a region span
    // that fits the owning storage).
    constexpr std::size_t    align_up(std::size_t n, std::size_t a) noexcept
    {
      return (n + a - 1) & ~(a - 1);
    }

    // The field axis' slot in a list of axes (the first `is_field` axis), the list's size when
    // there is no field axis : the arrangement the storage order fixed at construction, read
    // straight off the list.
    template<typename... A> struct field_slot_of
    {
      static constexpr std::size_t value = 0;
    };
    template<typename A0, typename... As> struct field_slot_of<A0, As...>
    {
      static constexpr std::size_t value = A0::is_field ? 0 : 1 + field_slot_of<As...>::value;
    };

    // The record a list of axes paces : the field axis' element (a product arrangement) — a
    // scalar arrangement names the same element on every axis, and the empty one (a 0-D scalar)
    // names no element : the empty record. The fallback threads the element of the axis last
    // seen, so a list without a field axis falls through to its (common) element.
    template<typename Fallback, typename... A> struct record_of
    {
      using type = Fallback;
    };
    template<typename Fallback, typename A0, typename... As> struct record_of<Fallback, A0, As...>
    {
      using type = __::conditional_t<A0::is_field,
                                     typename A0::element_type,
                                     typename record_of<typename A0::element_type, As...>::type>;
    };

    // Aligned running sum over the leaves of a product `Record`, evaluated just before leaf `I`,
    // with `k` elements per leaf : the sum so far is aligned up to each leaf's own alignment
    // before that leaf's `k`-element block is packed. A kumi fold over the leaves'
    // `(sizeof, alignof)` pairs. With `I == leaf_count_v<Record>` the fold covers every leaf and
    // the result is the group's full footprint, rounded up to the leaves' largest alignment. ONE
    // fold serves every origin and pitch the layout carries : `k = 1` (the record size), `k = W`
    // (the block pitch, `W` the shape's inner-group extent), `k = count` (the flat field origins
    // and region). The leaves'
    // `sizeof`/`alignof` are type-level constants, read straight off `leaves_t<Record>` in the
    // pack — no value product of the leaves is formed.
    template<typename Record, std::size_t I>
    constexpr std::size_t aligned_prefix(kwk::config::position_type k) noexcept
    {
      using Leaves               = leaves_t<Record>;
      constexpr std::size_t N    = kumi::size_v<Leaves>;

      // The `(size, alignment)` of every leaf, as the value tuple the fold runs over. The leaves
      // are type-level, so the tuple is a compile-time constant.
      constexpr auto        dims = []<std::size_t... J>(std::index_sequence<J...>)
      {
        return kumi::tuple {
            std::pair<std::size_t, std::size_t> {sizeof(kumi::element_t<J, Leaves>),
                                                 alignof(kumi::element_t<J, Leaves>)}
              ...
        };
      }(std::make_index_sequence<N> {});

      // The aligned running sum over the first `I` leaves, `k` elements each — folded over the
      // pair pack of exactly those leaves (the empty sequence : an empty fold, sum 0).
      std::size_t const acc = [ k, &dims ]<std::size_t... J>(std::index_sequence<J...>)
      {
        return kumi::fold_left([ k ](std::size_t s, auto d)
                               { return align_up(s, d.second) + k * d.first; },
                               kumi::tuple {kumi::get<J>(dims)...},
                               std::size_t {0});
      }(std::make_index_sequence<I> {});

      if constexpr(I < N) return align_up(acc, alignof(kumi::element_t<I, Leaves>));
      else
      {
        // The largest leaf alignment : the final round-up of the group's full footprint — folded
        // only where it is consumed (per-leaf origins align to their own leaf instead).
        constexpr std::size_t maxa =
            kumi::fold_left([](std::size_t a, auto d) { return a > d.second ? a : d.second; },
                            dims,
                            std::size_t {1});
        return align_up(acc, maxa);
      }
    }

    //================================================================================================================
    // The NESTED byte readout : the recursive per-level walk over the KIND's nesting, paced by the
    // SHAPE's block-length hierarchy (`block_extent`), innermost onto innermost. A nested record
    // kind over a shape with a nested block hierarchy (`block_count >= 2`) reads its top-level
    // elements back-to-back — each element's region over the level's block size — recursing into
    // the element's own nesting, down to the flat leaf level, where the elements pace in blocks of
    // the innermost extent. The flat (single-level) record is the `L = 0` instance : exactly the
    // single-`W` walk — so the nested readout generalizes it and every existing layout stays
    // byte-identical.
    //
    // `L` is the shape's block level for the record at this recursion depth : the top record is at
    // `block_count - 1` (the outermost), descending to `0` (the innermost). The block size at level
    // `L` is `block_extent<L, Shp>()`.
    //================================================================================================================

    // The byte region of a record `R` over `W` elements, read at block level `L` : the record's
    // top-level elements back-to-back, each over `W` elements, down to the flat leaf level (a
    // `W / W_L`-block run of the record's aligned `W_L`-element footprint).
    template<typename R, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nested_region(std::size_t W) noexcept
    {
      constexpr std::size_t Wl = block_extent<L, Shp>();
      if constexpr(L == 0 || !has_nested_element_v<R>)
        return (W / Wl) * aligned_prefix<R, leaf_count_v<R>>(Wl);
      else
      {
        constexpr auto block = []<std::size_t... G>(std::index_sequence<G...>)
        {
          return (nested_region<element_value_t<R, G>, L - 1, Shp>(Wl) + ...);
        }(std::make_index_sequence<kumi::size_v<R>> {});
        return (W / Wl) * block;
      }
    }

    // The `index`-dependent byte offset for the `J`-th flattened leaf of a record `R`, read at
    // block level `L` : the per-level walk — whole blocks pace by the level's block size, the
    // within-block offset recurses into the leaf's own top-level element (re-based by
    // `local_leaf_of`). The leaf's own size is read off its type (no `elsize` threaded).
    template<typename R, std::size_t J, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nested_step(std::size_t index) noexcept
    {
      constexpr std::size_t Wl = block_extent<L, Shp>();
      if constexpr(L == 0 || !has_nested_element_v<R>)
      {
        using leaf_t = kumi::element_t<J, leaves_t<R>>;
        return (index / Wl) * aligned_prefix<R, leaf_count_v<R>>(Wl) +
               (index % Wl) * sizeof(leaf_t);
      }
      else
      {
        constexpr std::size_t g     = top_element_of<R, J>();
        constexpr std::size_t j     = local_leaf_of<R, J>();
        constexpr auto        block = []<std::size_t... G>(std::index_sequence<G...>)
        {
          return (nested_region<element_value_t<R, G>, L - 1, Shp>(Wl) + ...);
        }(std::make_index_sequence<kumi::size_v<R>> {});
        return (index / Wl) * block + nested_step<element_value_t<R, g>, j, L - 1, Shp>(index % Wl);
      }
    }

    // The aligned byte origin of the `J`-th flattened leaf of a record `R`, read at block level
    // `L` : the preceding top-level elements' regions (each over the level's block size) plus the
    // leaf's origin within its own element (recursed). A compile-time constant — independent of the
    // element count — so it folds into the fiber's static origin.
    template<typename R, std::size_t J, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nested_origin() noexcept
    {
      constexpr std::size_t Wl = block_extent<L, Shp>();
      if constexpr(L == 0 || !has_nested_element_v<R>) return aligned_prefix<R, J>(Wl);
      else
      {
        constexpr std::size_t g      = top_element_of<R, J>();
        constexpr std::size_t j      = local_leaf_of<R, J>();
        std::size_t           prefix = 0;
        // The preceding top-level elements' regions (over the level's block size, at level L - 1).
        [ &prefix ]<std::size_t... G>(std::index_sequence<G...>)
        {
          ((G < g ? (prefix += nested_region<element_value_t<R, G>, L - 1, Shp>(Wl))
                  : std::size_t {0}),
           ...);
        }(std::make_index_sequence<kumi::size_v<R>> {});
        return prefix + nested_origin<element_value_t<R, g>, j, L - 1, Shp>();
      }
    }

    //================================================================================================================
    // The AXES : a compressed, TYPE-LEVEL tuple of the space's individual axes — the ground truth
    // of the arrangement. It is templated on the axes themselves (each an `__::axis_<ID,
    // Element>`), NEVER on the (order, kind, shape) triple. The axes live alongside the shape and
    // carry the static layout information (each axis names the element it looks at, hence its
    // `sizeof`).
    //
    // A product space's axes are its spatial axes plus ONE extra axis — the field (leaf) axis,
    // which carries the record. The field axis never appears in the shape or the stride : it
    // lives in the axes alone, and its POSITION among the axes (first / penultimate / last) is
    // what the storage order selects at construction. A scalar space's axes are its spatial
    // axes alone (no field axis).
    //
    // The axes are also the single ground truth of the byte geometry : each axis paces the
    // layout by its own byte jump, read at the read site off the arrangement (the field axis'
    // slot) and the shape (its inner-group extent) — never stored :
    //   + field last (AoS)              : every axis paces the record — the jump is the record's
    //     aligned size.
    //   + field penultimate (AoSoA)     : the innermost axis paces elements (the fiber's own
    //     size, threaded by the read), the other axes pace BLOCKS — the jump is the record's
    //     aligned `W`-element footprint, `W` the shape's innermost axis-group extent.
    //   + field first over a statically
    //     nested shape (tiled SoA)      : the same blocked reading over the nested inner group.
    //   + otherwise (flat field /
    //     scalar)                       : every axis paces elements — the contiguous walk.
    //
    // The value is empty (EBO-able) : the axes are a type-level fact, so the collection carries
    // them at zero bytes.
    //================================================================================================================
    template<typename... Axes> struct axes_t : self_property<axes_t<Axes...>, axes_id>
    {
      using type                             = axes_t;
      using axes_list                        = kumi::tuple<Axes...>;

      // The number of axes in the tuple.
      static constexpr std::size_t naxes     = sizeof...(Axes);

      // The field axis' slot in the tuple (the first `is_field` axis), or `naxes` when there is
      // no field axis (a scalar space) : the arrangement the storage order fixed at
      // construction, read straight off the list.
      static constexpr std::size_t field_pos = field_slot_of<Axes...>::value;

      // The record the axes pace : the field axis' element (a product arrangement), the axes'
      // common element (a scalar one), or the empty record (a 0-D scalar : its byte facts are
      // sized at the construction site as the plain `count * sizeof` walk, never consulted
      // here).
      using record                           = typename record_of<kumi::tuple<>, Axes...>::type;

      // The record's leaf count, read off the LAYOUT TREE : the field axis' `count` (the record's
      // own radix — 4 for an RGBA pixel) when a field axis is present, the record's own leaf
      // count otherwise (a scalar names one element ; a 0-D scalar names none). The byte readout's
      // aligned-prefix fold runs to completion over this many leaves — for a product it is the
      // field axis' count, so the axis is the single home of the record's leaf count.
      static constexpr std::size_t record_leaf_count = []()
      {
        if constexpr(field_pos < naxes) return kumi::element_t<field_pos, axes_list>::count;
        else return leaf_count_v<record>;
      }();

      //================================================================================================================
      // Whether the reading is BLOCKED over the shape's inner group : the field-penultimate
      // (AoSoA) arrangement over a statically known innermost extent, or the field-first (SoA)
      // arrangement over a statically nested shape. When true, the block length is the shape's
      // inner-group extent (`innermost_extent`) and the block pitch is the record's aligned
      // `W`-element footprint — the two facts the blocked formula below reads.
      //================================================================================================================
      template<concepts::shape Shp> static constexpr bool blocked() noexcept
      {
        if constexpr(field_pos == naxes - 1) return false; // the record run : never blocked
        else if constexpr(field_pos > 0 && field_pos == naxes - 2)
          return innermost_extent<Shp>() > 0; // AoSoA : blocked over the innermost axis group
        else if constexpr(field_pos == 0)
          // The tiled SoA : blocked over a NON-EMPTY inner group — a zero static inner extent
          // would pace the walk in `W = 0` elements (a divide by zero), reading flat instead.
          return is_static_nested_v<Shp> && innermost_extent<Shp>() > 0;
        else return false; // a hand-written mid-list field : the plain flat walk
      }

      //================================================================================================================
      // Whether the reading is the NESTED blocked reading : a BALANCED nested record kind (every
      // leaf at the same depth >= 2, sub-records at every level) over a shape with a nested block
      // hierarchy (`block_count >= 2`, the inner group is itself a statically known shape). When
      // true, the readout recurses into the record's own grouping, paced by the shape's
      // block-length hierarchy (`nested_step` / `nested_region` / `nested_origin`) — the single-`W`
      // walk is its `L = 0` instance. An UNBALANCED kind (a product element beside a scalar one)
      // and a shape whose inner group is FLAT (`block_count < 2`) both read as the record's flat
      // leaves (the single-`W` walk) — never the nested readout.
      //================================================================================================================
      template<concepts::shape Shp> static constexpr bool nested_blocked() noexcept
      {
        return is_static_nested_v<Shp> && block_count<Shp>() >= 2 && is_balanced_nested_v<record>;
      }

      //================================================================================================================
      /*
        The block length `W` : the number of elements the field axis groups.

        The single fact the byte readout branches on. The flat axes list is the layout tree
        unrolled, and the field axis' slot fixes how many spatial axes it groups into a block :
          + field last (AoS)              : `1` — the record run, every axis paces a record.
          + blocked (AoSoA / tiled SoA)   : the shape's inner-group extent — the axes finer than
            the field pace elements, the coarser ones pace whole blocks.
          + otherwise (flat)              : `count` — the whole domain, every axis paces elements.

        The byte formula below is ONE walk against this `W` : the three arrangements are three
        values of `W`, not three formulas.
      */
      //================================================================================================================
      template<concepts::shape Shp>
      static constexpr std::size_t block_extent(std::size_t count) noexcept
      {
        if constexpr(field_pos == naxes - 1) return std::size_t {1};      // the record run
        else if constexpr(blocked<Shp>()) return innermost_extent<Shp>(); // the inner group
        else return count;                                                // the whole domain
      }

      //================================================================================================================
      /*
        The `index`-dependent byte offset for a leaf of `elsize` bytes at the dense slot.

        THE byte readout, one walk against the block length `W` (see `block_extent`) :
          + the contiguous run (AoS or flat) — every axis paces one unit, so the step is the
            plain `index · unit`, the unit being the record (AoS, the field-last record run) or
            the element (the flat walk). The unit is a compile-time selection, not a branch of
            the formula.
          + the blocked run (AoSoA / tiled SoA) — the axes finer than the field pace elements,
            the coarser ones pace whole blocks, so the step decomposes the index against the
            inner group : `(index / W) · P + (index % W) · elsize`, `W` the block length, `P`
            the record's aligned `W`-element footprint.

        The leaf's own size `elsize` is the byte jump the element-paced axes carry — threaded by
        the read (the fiber's `byte_stride()`), so no per-leaf table is held here.

        Precondition : `index` is a dense slot within the owning region, so the products stay
        below the region span and cannot wrap.
      */
      //================================================================================================================
      template<concepts::shape Shp>
      static constexpr std::size_t step(kwk::config::position_type index,
                                        std::size_t                elsize) noexcept
      {
        if constexpr(blocked<Shp>())
        {
          // The blocked run : `W` the inner group, the coarser axes pace blocks, the finer pace
          // elements.
          constexpr std::size_t W = innermost_extent<Shp>();
          return (index / W) * aligned_prefix<record, record_leaf_count>(W) + (index % W) * elsize;
        }
        else
        {
          // The contiguous run : the per-element unit is the record (AoS) or the element (flat) —
          // the selection folds at compile time (the condition is constant), the walk is the single
          // `index · unit`.
          std::size_t const unit =
              (field_pos == naxes - 1) ? aligned_prefix<record, record_leaf_count>(1) : elsize;
          return index * unit;
        }
      }

      //================================================================================================================
      /*
        The `index`-dependent byte offset for the `I`-th flattened leaf — the NESTED readout.

        The generalization of the single-block-length walk above to a record that is ITSELF
        nested : the interleaving recurses into the record's own grouping, paced by the shape's
        block-length hierarchy (`block_count` / `block_extent`), innermost onto innermost. The
        leaf's own size is read off its type (no `elsize` threaded) — the record is a type-level
        fact of the axes, so the per-leaf byte facts are, too.

        A FLAT record (or a shape with no nested block hierarchy) is the `L = 0` instance :
        exactly the single-`W` walk above, byte-identical. The nested case (a multi-element record
        over a nested block hierarchy) decomposes the dense index level by level, each level
        pacing whole blocks of its own block size.

        This is the per-leaf address of the product space's one fiber-per-leaf read : the
        bundle's `get<J>`, and the bare fiber's own read when the axes' readout is nested (a
        field view keeps the parent's axes whole — which may BE the nested readout — and its
        fiber paces the field's leaf `I`). The single-`W` `step` above is its `L = 0` instance.

        Precondition : `index` is a dense slot within the owning region, so the products stay
        below the region span and cannot wrap.
      */
      //================================================================================================================
      template<std::size_t I, concepts::shape Shp>
      static constexpr std::size_t leaf_step(std::size_t index) noexcept
      {
        if constexpr(nested_blocked<Shp>())
          // The top record paces the outermost block level (`block_count - 1`), descending to 0.
          return nested_step<record, I, block_count<Shp>() - 1, Shp>(index);
        else return step<Shp>(index, sizeof(kumi::element_t<I, leaves_t<record>>));
      }

      //================================================================================================================
      /*
        The total byte size of the region of `count` elements.

        A construction-time sizing fact, ONE walk against the block length `W` : the group count
        `count / W` times the group's aligned footprint `P` (the record's aligned `W`-element
        footprint). The three arrangements are three values of `W` — the record run (`W = 1`,
        `count · R`), the blocked reading (`count / W` blocks), and the flat walk (`W = count`,
        the aligned footprint of the `count`-element field runs, over-allocated and aligned —
        not packed, the final round-up is a fact of the fold). A uniform (single-leaf) record is
        the same form with an empty prefix.

        Precondition : for a blocked reading the shape tiles the index domain, so `count` is a
        multiple of `W` — a zero-extent inner group never engages the blocked reading (flat).
      */
      //================================================================================================================
      template<concepts::shape Shp>
      static constexpr std::size_t region_bytes(kwk::config::position_type count) noexcept
      {
        // The empty region (no elements) spans zero bytes : the `count / W` group count would
        // divide by zero on the flat reading (`W = count`), so the boundary is taken outright —
        // an arrangement-independent fact, not a branch of the walk.
        if(count == 0) return std::size_t {0};
        // The nested readout (a nested record over a nested block hierarchy) sizes its region by
        // the recursive group walk : the top-level elements back-to-back, each over the full
        // `count`, the top record pacing the outermost block level. The single-`W` walk is the
        // `L = 0` instance (a flat record, or a shape with no nested block hierarchy).
        if constexpr(nested_blocked<Shp>())
          return nested_region<record, block_count<Shp>() - 1, Shp>(count);
        std::size_t const W = block_extent<Shp>(count);
        return (count / W) * aligned_prefix<record, record_leaf_count>(W);
      }

      constexpr axes_t() = default;

      //================================================================================================================
      /*
        Exposes the axes as their own property.

        The self-describing option : `axes()` exposes its own value, so a collection reads the
        axes uniformly through `axes()`.
      */
      //================================================================================================================
      template<typename Self>
      [[nodiscard]] KWK_ABI constexpr decltype(auto) axes(this Self&& self) noexcept
      {
        using self_t = std::
            conditional_t<std::is_const_v<std::remove_reference_t<Self>>, axes_t const, axes_t>;
        return std::forward_like<Self>(static_cast<self_t&>(self));
      }
    };

    //================================================================================================================
    // Inference : the axes of a space of element kind `E` over `Shape` under the storage order
    // `Order`. The storage order is the permutation that drives how the axes are concretely
    // stored — it fixes the field axis' position among the spatial axes :
    //   + SoA  (`soa_order`, the default) : the field is FIRST  — `(field, axis<0>, ...,
    //   axis<M-1>)`.
    //   + AoS  (`aos_order`)              : the field is LAST   — `(axis<0>, ..., axis<M-1>,
    //   field)`.
    //   + AoSoA(`aosoa_order`)            : the field is PENULTIMATE — `(axis<0>, ..., field,
    //   axis<M-1>)`.
    // A scalar kind carries no field axis : its axes are the spatial axes alone.
    //================================================================================================================
    // The field axis' slot, for M spatial axes, selected by the storage order.
    template<typename Order, std::size_t M> constexpr std::size_t field_pos_of() noexcept
    {
      using OrderT = std::remove_cvref_t<Order>;
      if constexpr(std::same_as<OrderT, aos_order_t>)
        return M; // AoS : the field is the fastest axis
      else if constexpr(std::same_as<OrderT, aosoa_order_t>)
        return (M == 0 ? 0 : M - 1); // AoSoA : penultimate
      else return 0;                 // SoA (and any custom order) : the field is the slowest axis
    }

    // The storage order RECOVERED from an inferred axes : the inverse of `field_pos_of` — the
    // field axis' slot among the spatial axes names the arrangement. A view inherits its parent's
    // arrangement (a view never changes the order), so this is how a sub-view / field view
    // re-derives its own axes with no stored order : field last is AoS, field first is SoA,
    // otherwise AoSoA. The degenerate slots (a 0-D / one-axis product, where two arrangements
    // share a slot) are byte-identical, so any consistent choice there is exact.
    template<typename Axes>
    using arrangement_order =
        __::conditional_t<(Axes::field_pos == Axes::naxes - 1),
                          aos_order_t,
                          __::conditional_t<(Axes::field_pos == 0), soa_order_t, aosoa_order_t>>;

    // The axis type for slot `I` of an arrangement with the field at slot `F` : the field axis
    // at `F`, and the spatial axes (element `El`) elsewhere, re-indexed to 0..M-1. The index is
    // the `std::int32_t` NTTP the `along<N>` pre-mades use, so an inferred axis type is identical
    // to the one written by hand.
    template<typename El, std::size_t F, std::size_t I>
    using axis_at = __::conditional_t<(I == F),
                                      axis_<field_id, El>,
                                      axis_<static_cast<std::int32_t>((I < F) ? I : (I - 1)), El>>;

    // Lift (element, field slot, the slot pack) to the `axes_t` that carries them.
    template<typename El, std::size_t F, typename Seq> struct axes_of_seq;
    template<typename El, std::size_t F, std::size_t... I>
    struct axes_of_seq<El, F, std::index_sequence<I...>>
    {
      using type = axes_t<axis_at<El, F, I>...>;
    };

    // The axes of a space of element kind `E` over `Shape` under the storage order `Order` :
    // the spatial axes (one per shape axis, element `E`), plus — for a product kind — the field
    // axis at the slot the order selects.
    template<typename E, concepts::shape Shp, typename Order>
    using axes_of = __::conditional_t<
        kumi::concepts::product_type<E>,
        typename axes_of_seq<E,
                             field_pos_of<std::remove_cvref_t<Order>, Shp::flat_ndim>(),
                             std::make_index_sequence<Shp::flat_ndim + 1>>::type,
        typename axes_of_seq<E, Shp::flat_ndim, std::make_index_sequence<Shp::flat_ndim>>::type>;

  } // namespace __

  //================================================================================================================
  /**
    @ingroup layout-utility
    @brief The axes of a space : a compressed, type-level tuple of its individual axes

    The ground truth of a space's arrangement : the spatial axes plus (for a product kind) the
    field (leaf) axis, in the order the storage order stores them. Templated on the axes
    themselves — never on the (order, kind, shape) triple. The value is empty (EBO-able).

    @tparam Axes the axis types making up the arrangement (the pre-made descriptors are
    `kwk::along`, `kwk::implicit`, `kwk::axis` and `kwk::field`).
  **/
  //================================================================================================================
  template<typename... Axes> using axes = __::axes_t<Axes...>;
} // namespace kwk
