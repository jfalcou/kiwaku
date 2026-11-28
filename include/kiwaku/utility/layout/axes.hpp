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
    // SELF-CONTAINED value object (an empty one : they are a type-level fact, so the value holds
    // no state), so the pass-through `operator=` (the `topology_id` pattern) carries it verbatim.
    // The option rides the pack only for a field view — the one space that KEEPS the parent's
    // axes as its readout information (its leaf-only kind cannot re-derive the parent's
    // multi-leaf record geometry) : a field view on the whole has the same shape and stride as the
    // parent, hence the same axes, and a sub-tile of one inherits them, reaching only its own
    // subpart. Every other space derives its axes from its (kind, order) at construction.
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
    // reads off the axes (the record axis' splice position), the record the axes name, and the
    // aligned-prefix fold over the record's leaves.
    //================================================================================================================
    // Round `n` up to a multiple of `a`. Preconditions : `a` is a power of two (every caller
    // passes an `alignof`), and `n + a - 1` does not wrap (every caller's `n` is a region span
    // that fits the owning storage).
    constexpr std::size_t    align_up(std::size_t n, std::size_t a) noexcept
    {
      return (n + a - 1) & ~(a - 1);
    }

    // Aligned running sum over the leaves of a product `Record`, evaluated just before leaf `I`,
    // with `k` elements per leaf : the sum so far is aligned up to each leaf's own alignment
    // before that leaf's `k`-element block is packed. A kumi fold over the leaves'
    // `(sizeof, alignof)` pairs. With `I == leaf_count_v<Record>` the fold covers every leaf and
    // the result is the group's full footprint, rounded up to the leaves' largest alignment. ONE
    // fold serves every origin and pitch the layout carries : `k = 1` (the record size), `k = W`
    // (the block pitch, `W` the shape's last flat extent), `k = count` (the flat field origins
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

    // Forward declaration : `nested_region` and `nested_block` are mutually recursive (each calls
    // the other over the record's top-level elements), and a call spelled with explicit template
    // arguments is name-looked-up at the point of definition.
    template<typename R, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nested_region(std::size_t W) noexcept;

    // The aligned byte footprint of a record `R`'s top-level elements at block level `L` — the
    // elements back-to-back, each over `Wl` elements at level `L - 1` (a kumi fold over the
    // element pack). The one shared block-pitch computation `nested_region` and `nested_step`
    // pace against.
    template<typename R, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nested_block(std::size_t Wl) noexcept
    {
      return [ Wl ]<std::size_t... G>(std::index_sequence<G...>)
      {
        return (nested_region<element_value_t<R, G>, L - 1, Shp>(Wl) + ...);
      }(std::make_index_sequence<kumi::size_v<R>> {});
    }

    // The byte region of a record `R` over `W` elements, read at block level `L` : the record's
    // top-level elements back-to-back, each over `W` elements, down to the flat leaf level (a
    // `W / W_L`-block run of the record's aligned `W_L`-element footprint).
    template<typename R, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nested_region(std::size_t W) noexcept
    {
      constexpr std::size_t Wl = block_extent<L, Shp>();
      if constexpr(L == 0 || !has_nested_element_v<R>)
        return (W / Wl) * aligned_prefix<R, leaf_count_v<R>>(Wl);
      else return (W / Wl) * nested_block<R, L, Shp>(Wl);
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
        constexpr std::size_t g = top_element_of<R, J>();
        constexpr std::size_t j = local_leaf_of<R, J>();
        return (index / Wl) * nested_block<R, L, Shp>(Wl) +
               nested_step<element_value_t<R, g>, j, L - 1, Shp>(index % Wl);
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
    // The AXES : a type-level object naming the space's RECORD — the kind (a product) or its
    // scalar element — and the RECORD AXIS' splice position `d` among the space's `K` spatial
    // axes (ordered slowest to fastest). The record axis is a FIRST-CLASS axis of the space,
    // spliced into the ordered axis list by the storage order's splice rule :
    //   + splice_first       : `d = 0`  — the record is the slowest axis (SoA : each leaf a
    //     contiguous fiber over the whole domain).
    //   + splice_penultimate : `d = K - 1` (0 when K < 1) — the record axis sits just before the
    //     last spatial axis (AoSoA : the field run is blocked over the last axis).
    //   + splice_last        : `d = K`  — the record is the fastest axis (AoS : the record run).
    // There are no other splice positions : the rule has exactly these three values, and the
    // byte readout below is one dot product against them.
    //
    // The axes are ALSO the single ground truth of the byte geometry, read at the read site with
    // the shape the axes live alongside :
    //   + record run (splice last)        : the flat dot product `index · R` with the record's
    //     aligned size — leaf-independent (the in-record offset is the fiber's origin).
    //   + blocked (splice penultimate)    : the axes finer than the record pace elements (the
    //     leaf's own size), the coarser ones pace BLOCKS of the shape's last flat extent `W` —
    //     the decomposed walk `(index / W) · P + (index % W) · elsize`, `P` the record's aligned
    //     `W`-element footprint.
    //   + otherwise (SoA / scalar)        : the flat walk — `index · elsize`, the leaf's own
    //     size threaded in.
    //
    // The value is empty (EBO-able) : the axes are a type-level fact, so the collection carries
    // them at zero bytes.
    //================================================================================================================
    template<typename Record, typename Order>
    struct axes_t : self_property<axes_t<Record, Order>, axes_id>
    {
      using type                              = axes_t;

      // The kind the axes pace : a product kind (its record axis present) or a scalar element.
      using record                            = Record;

      // The record's leaf count, a kumi fact of the record : the aligned-prefix fold runs to
      // completion over this many leaves.
      static constexpr std::size_t leaf_count = leaf_count_v<Record>;

      // The storage order the axes were inferred under : the direct read a view inherits its
      // parent's order from (a view never changes the order).
      using order                             = std::remove_cvref_t<Order>;

      // The record axis' splice position `d` among the `K` spatial axes, selected by the order's
      // splice rule : first / penultimate / last. The penultimate of a one-axis (or 0-D) space
      // coincides with the first — the two arrangements share a slot there and are byte-identical.
      template<std::size_t K> static constexpr std::size_t splice_position() noexcept
      {
        if constexpr(std::is_same_v<order, aos_order_t>) return K;
        else if constexpr(std::is_same_v<order, aosoa_order_t>)
          return (K >= 1 ? K - 1 : std::size_t {0});
        else return std::size_t {0};
      }

      //================================================================================================================
      // Whether the reading is BLOCKED : the record axis spliced PENULTIMATE (`d = K - 1`) over a
      // space with at least two spatial axes and a statically known last extent. When true, the
      // block length is the shape's last flat extent (`last_extent`) and the block pitch is the
      // record's aligned `W`-element footprint — the two facts the blocked formula below reads.
      // The record run (splice last, `d = K`) never blocks, and a SoA reading (`d = 0`) never
      // does either : the record is the slowest axis, so every spatial axis paces elements of one
      // field run.
      //================================================================================================================
      template<concepts::shape Shp> static constexpr bool blocked() noexcept
      {
        constexpr std::size_t K = Shp::flat_ndim;
        return K >= 2 && splice_position<K>() == K - 1 && last_extent<Shp>() > 0;
      }

      //================================================================================================================
      // Whether the reading is the NESTED blocked reading : a NESTED record kind (one carrying a
      // product element — its own grouping the readout can pace against) over a shape with a
      // nested block hierarchy (`block_count >= 2`, the inner group is itself a statically known
      // shape). When true, the readout recurses into the record's own grouping, paced by the
      // shape's block-length hierarchy (`nested_step` / `nested_region` / `nested_origin`) — the
      // single-`W` walk is its `L = 0` instance. A FLAT record (all-scalar elements) and a shape
      // whose inner group is flat (`block_count < 2`) both read as the record's flat leaves (the
      // single-`W` walk) — never the nested readout. The record axis' splice position does not
      // enter the test : the nested readout is keyed on (kind nesting, shape block hierarchy)
      // alone, so it paces a nested record identically in every arrangement.
      //================================================================================================================
      template<concepts::shape Shp> static constexpr bool nested_blocked() noexcept
      {
        return is_static_nested_v<Shp> && block_count<Shp>() >= 2 && has_nested_element_v<Record>;
      }

      //================================================================================================================
      /*
        The block length `W` : the number of elements the record axis groups.

        The single fact the byte readout branches on. The record axis' splice position `d` fixes
        how many spatial axes it groups into a block — the product of the extents of the spatial
        axes FASTER than the record (axes `d .. K - 1`) :
          + splice last  (AoS)  : `1` — the record run, every axis paces a record.
          + splice penultimate
                                : the shape's last flat extent — the last axis paces elements,
              (AoSoA)             the coarser ones pace whole blocks.
          + otherwise (SoA /
            flat)                : `count` — the whole domain, every axis paces elements.

        The byte formula below is ONE walk against this `W` : the three arrangements are three
        values of `W`, not three formulas.
      */
      //================================================================================================================
      template<concepts::shape Shp>
      static constexpr std::size_t block_extent(std::size_t count) noexcept
      {
        constexpr std::size_t K = Shp::flat_ndim;
        constexpr std::size_t d = splice_position<K>();
        if constexpr(d == K) return std::size_t {1}; // the record run
        else if constexpr(d == K - 1)
          return blocked<Shp>() ? last_extent<Shp>() : count; // the last flat axis
        else return count;                                    // the whole domain
      }

      //================================================================================================================
      /*
        The `index`-dependent byte offset for a leaf of `elsize` bytes at the dense slot.

        THE byte readout, one walk against the block length `W` (see `block_extent`) :
          + the contiguous run (AoS or SoA) — every axis paces one unit, so the step is the
            plain `index · unit`, the unit being the record (AoS, the record run) or the element
            (the SoA / flat walk). The unit is a compile-time selection, not a branch of the
            formula.
          + the blocked run (AoSoA) — the last axis paces elements, the coarser ones pace whole
            blocks, so the step decomposes the index against the block : `(index / W) · P +
            (index % W) · elsize`, `W` the block length, `P` the record's aligned `W`-element
            footprint.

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
          // The blocked run : `W` the last flat axis, the coarser axes pace blocks, the last paces
          // elements.
          constexpr std::size_t W = last_extent<Shp>();
          return (index / W) * aligned_prefix<Record, leaf_count>(W) + (index % W) * elsize;
        }
        else
        {
          // The contiguous run : the per-element unit is the record (the record run, `d = K`) or
          // the element (everything else) — the selection folds at compile time (the condition is
          // constant), the walk is the single `index · unit`.
          constexpr std::size_t K = Shp::flat_ndim;
          std::size_t const     unit =
              (splice_position<K>() == K) ? aligned_prefix<Record, leaf_count>(1) : elsize;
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
        exactly the single-`W` walk above, byte-identical. The nested case (a nested record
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
          return nested_step<Record, I, block_count<Shp>() - 1, Shp>(index);
        else return step<Shp>(index, sizeof(kumi::element_t<I, leaves_t<Record>>));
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
        multiple of `W` — a zero-extent last axis never engages the blocked reading (flat).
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
          return nested_region<Record, block_count<Shp>() - 1, Shp>(count);
        std::size_t const W = block_extent<Shp>(count);
        return (count / W) * aligned_prefix<Record, leaf_count>(W);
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
    // Inference : the axes of a space of element kind `E` under the storage order `Order`. The
    // storage order's splice rule fixes where the record axis splices into the ordered list of
    // the space's spatial axes — and the shape plays no part : the axes are the (record, order)
    // fact, and the shape only names the spatial axis count `K` at the read site (its `flat_ndim`)
    // and the last flat extent the blocked reading blocks over (`last_extent`).
    //
    // A product kind carries its record axis (the record is the kind itself) ; a scalar kind
    // carries none — its record is its own element, and the axes read as the contiguous walk.
    //
    // The order the axes NAME : for a product record, the one given (the record axis is present
    // and its splice position observable) ; for a scalar record, the canonical one (row major) —
    // a scalar space carries no record axis, so no rule is observable there and the axes are
    // keyed on the record ALONE (every arrangement is byte-identical on a one-leaf record).
    // Normalized here, at the single inference point, so a scalar's stored axes never depend on
    // the construction-time order default : a scalar collection built under the default order
    // stays a fresh source for every order its layout recovers.
    template<typename E, typename Order>
    using axes_order_t = __::conditional_t<kumi::concepts::product_type<std::remove_cvref_t<E>>,
                                           std::remove_cvref_t<Order>,
                                           soa_order_t>;
    template<typename E, typename Order>
    using axes_of = axes_t<std::remove_cvref_t<E>, axes_order_t<E, Order>>;

  } // namespace __

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief The axes of a space : its record and the record axis' splice position

    The ground truth of a space's arrangement : the space's record (the kind, or its scalar
    element) plus the record axis' splice position among the space's spatial axes, as selected by
    the storage order's splice rule (first / penultimate / last). Templated on the record and the
    order — never on the shape. The value is empty (EBO-able).

    @tparam Record the record kind the space paces (a product kind, or a scalar element).
    @tparam Order the storage order option type the axes were inferred under.
  **/
  //====================================================================================================================
  template<typename Record, typename Order>
  using axes = __::axes_t<Record, __::axes_order_t<Record, Order>>;
} // namespace kwk
