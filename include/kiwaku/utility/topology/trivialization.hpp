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
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/traits/shape.hpp>
#include <kiwaku/utility/layout/shape.hpp>
#include <kiwaku/utility/layout/storage_order.hpp>
#include <kiwaku/utility/layout/stride.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    //================================================================================================================
    // The TRIVIALIZATION : the leaf address is `origin_J + sum_i digit_i(k) . stride_i(J)`, a
    // flat mixed-radix dot product against the shape's flat extents.
    //
    // Notation : the flat extents $e_1, \ldots, e_M$ (fastest last), the domain count
    // $C = \prod_i e_i$, the region's flat span $S \ge C$ (a gapped free embedding spans more
    // flat elements than the shape's position count), the block length $W$, the block levels
    // $\ell_1 \le \ell_2 \le \cdots$ (innermost first, $W = \ell_1$), the mixed-radix digits
    // $k = \sum_i d_i \prod_{j < i} e_j$ with $0 \le d_i < e_i$, and $A_a(n) = \lceil n/a \rceil
    // a$.
    //================================================================================================================

    /**
      @brief Round `n` up to a multiple of `a` (a power of two, every caller passes an `alignof`)

      \f$A_a(n) = \lceil n / a \rceil \, a\f$
    **/
    constexpr std::size_t align_up(std::size_t n, std::size_t a) noexcept
    {
      return (n + a - 1) & ~(a - 1);
    }

    /**
      @brief The flat span a full-domain walk reads against

      \f$W_{\mathrm{eff}} = (W = C) \cdot S + (W \ne C) \cdot W\f$: the region's flat span when the
      walk paces the whole domain (a gapped free embedding spans more flat elements than the
      shape's position count), the block length otherwise.
    **/
    constexpr std::size_t flat_span(std::size_t W, std::size_t count, std::size_t span) noexcept
    {
      return (W == count) ? span : W;
    }

    /**
      @brief The aligned prefix of leaf `I` within a `k`-element block of a product `Record`

      \f$X_0 = 0, \quad X_{j+1} = A_{a_j}(X_j) + k \, s_j, \qquad \mathrm{ap}(R, I, k) =
      \begin{cases} A_{a_I}(X_I) & I < \lvert R \rvert \\ A_{a_{\max}}(X_{\lvert R \rvert}) &
      I = \lvert R \rvert \end{cases}\f$

      with \f$s_j\f$ the \f$j\f$-th leaf's element size and \f$a_j\f$ its alignment. ONE fold serves
    every origin, pitch and unit (`k = 1`, `k = W`, `k = count`).
    **/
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

      // The aligned running sum over the first `I` leaves, `k` elements each (the empty range :
      // an empty fold, sum 0).
      std::size_t const acc = kumi::fold_left([ k ](std::size_t s, auto d)
                                              { return align_up(s, d.second) + k * d.first; },
                                              kumi::extract(dims, kumi::index<0>, kumi::index<I>),
                                              std::size_t {0});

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
    // The RECORD-NESTING descent : the nesting depth of a flattened leaf, and the descent of
    // the record's nesting from the top down to a block level.
    //================================================================================================================

    /**
      @brief The nesting depth of the flattened leaf `J` within the product `R`

      \f$\mathrm{depth}(R, J) = 0\f$ for a flat \f$R\f$, else \f$1 + \mathrm{depth}(R_{g_J}, j_J)\f$
    with
      \f$g_J\f$ the top-level element holding leaf `J` and \f$j_J\f$ the leaf re-based into it.
    **/
    template<typename R, std::size_t J> struct depth
    {
      static constexpr std::size_t value = 0;
    };
    template<kumi::concepts::product_type R, std::size_t J>
      requires(has_nested_element_v<R>)
    struct depth<R, J>
    {
      static constexpr std::size_t value =
          1 + depth<element_value_t<R, top_element<R, J>()>, local_leaf<R, J>()>::value;
    };
    template<typename R, std::size_t J> inline constexpr std::size_t depth_v = depth<R, J>::value;

    // One step of the descent : the top-level element of `R` containing the leaf `J`, with the
    // leaf re-based into it (the identity for a flat record).
    template<typename R, std::size_t J> struct descent_step
    {
      using type                        = R;
      static constexpr std::size_t leaf = J;
    };
    template<kumi::concepts::product_type R, std::size_t J>
      requires(has_nested_element_v<R>)
    struct descent_step<R, J>
    {
      static constexpr std::size_t g    = top_element<R, J>();
      using type                        = element_value_t<R, g>;
      static constexpr std::size_t leaf = local_leaf<R, J>();
    };

    // The record element and re-based leaf index at block level L : the descent of the record's
    // nesting from the top (level `Top`) down to level L.
    template<typename R, std::size_t J, std::size_t L, std::size_t Top> struct descent_at
    {
      static_assert(L < Top, "descent_at: level above the top");
      using Next                        = descent_at<R, J, L + 1, Top>;
      using step                        = descent_step<typename Next::type, Next::leaf>;
      using type                        = typename step::type;
      static constexpr std::size_t leaf = step::leaf;
    };
    template<typename R, std::size_t J, std::size_t Top> struct descent_at<R, J, Top, Top>
    {
      using type                        = R;
      static constexpr std::size_t leaf = J;
    };

    // The record sub-object paced at walk level `L`, clamped at the level the record's top split
    // paces.
    template<typename R, std::size_t J, std::size_t L, std::size_t LR> struct paced_subobject
    {
      using type = typename descent_at<R, J, (L < LR) ? L : LR, LR>::type;
    };

    //================================================================================================================
    // The PACING gates : whether the readout paces the record's nesting against the shape's
    // block levels.
    //================================================================================================================

    // Whether the readout PACES the record's nesting against the shape's block levels : a nested
    // record over a nested innermost group, and the interleaving walks at least one level.
    template<typename Record, typename Inter, concepts::shape Shp>
    inline constexpr bool pacing_v =
        has_nested_element_v<Record> && innermost_nested_v<Shp> && Inter::template walk<Shp> > 0;

    // Whether the readout's top block level is the TAIL count level : the outermost mode is a
    // flat extent (it stretches the domain, no block of its own) and the walk reaches it.
    template<typename Inter, concepts::shape Shp>
    inline constexpr bool tail_used_v = []()
    {
      if constexpr(kumi::size_v<Shp> == 0) return false;
      else
      {
        constexpr bool has_tail =
            !kumi::concepts::product_type<std::remove_cvref_t<kumi::result::front_t<Shp>>>;
        return has_tail && Inter::template walk<Shp> >= kumi::size_v<block_levels_t<Shp>>;
      }
    }();

    // Whether the readout is the BLOCKED (single-block-length) reading : the interleaving walks
    // the single innermost block level (walk count 1), and 0 < W < count.
    template<typename Inter, concepts::shape Shp>
    inline constexpr bool blocked_v = []()
    {
      std::size_t const W = Inter {}(Shp {});
      return Inter::template walk<Shp> == 1 && 0 < W && W < static_cast<std::size_t>(Shp {}.size());
    }();

    //================================================================================================================
    // The PACE-LEVEL facts : the per-leaf level geometry the byte strides are built from.
    //================================================================================================================

    /**
      @brief The level the record's top split paces

      \f$L_R = \mathrm{walk} - 1 - \mathbb{1}_{\mathrm{tail}}\f$: the walk's top level, minus the
      count level when the walk paces the whole domain (the count is the domain, not a block).
    **/
    template<typename Inter, concepts::shape Shp>
      requires(Inter::template walk<Shp> > 0)
    inline constexpr std::size_t pace_top_v =
        Inter::template walk<Shp> - 1 -
        (tail_used_v<Inter, Shp> ? std::size_t {1} : std::size_t {0});

    /**
      @brief The leaf's finest paced level

      \f$p = \max (L_R - \mathrm{depth}(R, J), 0)\f$: the record's nesting paces up to the leaf's
      own depth below the level the record's top split paces.
    **/
    template<typename Record, std::size_t J, typename Inter, concepts::shape Shp>
      requires(pacing_v<Record, Inter, Shp>)
    inline constexpr std::size_t pace_level = []()
    {
      constexpr std::size_t L_R = pace_top_v<Inter, Shp>;
      constexpr std::size_t d   = depth_v<Record, J>;
      return (d < L_R) ? (L_R - d) : std::size_t {0};
    }();

    /**
      @brief The aligned byte footprint of the record `R`'s sub-object at block level `L`

      \f$u(R, L) = \begin{cases} \mathrm{ap}(R, \lvert R \rvert, \ell_L) & L = 0 \text{ or } R
      \text{ flat} \\ \sum_{G \in R} r(G, \ell_L, L - 1) & \text{nested} \end{cases}\f$

      the flat leaves back-to-back at the finest level, the children's sub-blocks over that level
      otherwise.
    **/
    template<typename R, std::size_t L> constexpr std::size_t unit(auto const& levels) noexcept;

    /**
      @brief The byte region of the record `R` over `W` elements, read at block level `L`

      \f$r(R, W, L) = (W / \ell_L) \, u(R, L)\f$: the level's unit, repeated for every
      \f$\ell_L\f$ elements of the `W`.
    **/
    template<typename R, std::size_t L>
    constexpr std::size_t region(std::size_t W, auto const& levels) noexcept
    {
      std::size_t const Wl = static_cast<std::size_t>(kumi::get<L>(levels));
      return (W / Wl) * unit<R, L>(levels);
    }

    template<typename R, std::size_t L> constexpr std::size_t unit(auto const& levels) noexcept
    {
      std::size_t const Wl = static_cast<std::size_t>(kumi::get<L>(levels));
      if constexpr(L == 0 || !has_nested_element_v<R>)
        return aligned_prefix<R, leaf_count_v<R>>(Wl);
      else
        return [ Wl, &levels ]<std::size_t... G>(std::index_sequence<G...>)
        {
          return (region<element_value_t<R, G>, L - 1>(Wl, levels) + ...);
        }(std::make_index_sequence<kumi::size_v<R>> {});
    }

    /**
      @brief The aligned byte origin of the `J`-th flattened leaf of a record `R` at block level
             `L`

      \f$o(R, J, L) = \begin{cases} \mathrm{ap}(R, J, \ell_L) & L = 0 \text{ or } R \text{ flat} \\
      \sum_{G < g_J} r(G, \ell_L, L - 1) + o(R_{g_J}, j_J, L - 1) & \text{nested} \end{cases}\f$

      the preceding top-level elements' regions plus the leaf's origin (recursed).
    **/
    template<typename R, std::size_t J, std::size_t L>
    constexpr std::size_t group_origin(auto const& levels) noexcept
    {
      std::size_t const Wl = static_cast<std::size_t>(kumi::get<L>(levels));
      if constexpr(L == 0 || !has_nested_element_v<R>) return aligned_prefix<R, J>(Wl);
      else
      {
        constexpr std::size_t g       = top_element<R, J>();
        constexpr std::size_t j       = local_leaf<R, J>();
        // The preceding top-level elements' regions, over the level's block size, at level L - 1.
        auto const            regions = [ Wl, &levels ]<std::size_t... G>(std::index_sequence<G...>)
        {
          return kumi::tuple {region<element_value_t<R, G>, L - 1>(Wl, levels)...};
        }(std::make_index_sequence<kumi::size_v<R>> {});
        std::size_t const prefix =
            kumi::fold_left([](std::size_t a, std::size_t b) { return a + b; },
                            kumi::extract(regions, kumi::index<0>, kumi::index<g>),
                            std::size_t {0});
        return prefix + group_origin<element_value_t<R, g>, j, L - 1>(levels);
      }
    }

    //================================================================================================================
    // The UNIFORM readout : the per-leaf origin, the per-AXIS byte strides and the region, ONE
    // walk against the shape's flat extents.
    //================================================================================================================

    /**
      @brief The flat extents of a product of extents, slowest to fastest

      \f$\vec{e}(p) = (e_1, \ldots, e_M)\f$: the product's flat leaves as values (a static leaf
      its compile-time value, a dynamic leaf its runtime size).

      @param p the product of extents.
      @return the flat extent values.
    **/
    template<typename P> constexpr auto flat_extents(P const& p) noexcept
    {
      return kumi::flatten_all(p, [](auto const& e) { return static_cast<std::size_t>(e); });
    }

    /**
      @brief The per-leaf BYTE STRIDES over the domain's flat axes, fastest axis first

      With \f$s_i\f$ the axis suffix product (fastest first) and \f$s\f$ the leaf's element size :

      \f$b_i = \begin{cases} s \, s_i & s_i < W \\ P \, s_i / W & s_i \ge W \end{cases}\f$

      the blocked form with \f$P = \mathrm{ap}(R, \lvert R \rvert, W)\f$. The paced reading reads
    it with \f$W = \ell_p\f$ and \f$P\f$ the unit \f$u_L\f$ at \f$L = \max \{ L : \ell_L \le s_i
    \}\f$, the deepest level at or below the axis's suffix product.
    **/
    template<typename Record, std::size_t J, typename Inter, concepts::shape Shp>
    constexpr auto byte_strides(Shp const& shp) noexcept
    {
      using leaf_t               = kumi::element_t<J, leaves_t<Record>>;
      auto const            exts = flat_extents(shp); // slowest to fastest
      constexpr std::size_t M    = kumi::size_v<std::remove_cvref_t<decltype(exts)>>;
      // The flat extents, fastest axis first : the running suffix product multiplies them in
      // order (a dynamic extent reads its runtime size).
      std::size_t           e[ M ];
      [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        ((void)(e[ I ] = static_cast<std::size_t>(kumi::get<M - 1 - I>(exts))), ...);
      }(std::make_index_sequence<M> {});

      std::size_t bs[ M ];
      if constexpr(pacing_v<Record, Inter, Shp>)
      {
        // The pace level values (innermost to outermost) and the per-level units of the leaf's
        // paced sub-object (a static level value folds, a dynamic one reads its runtime size).
        constexpr std::size_t p   = pace_level<Record, J, Inter, Shp>;
        constexpr std::size_t T_  = Inter::template walk<Shp> - 1;
        constexpr std::size_t L_R = pace_top_v<Inter, Shp>;
        auto const            lv  = block_levels(shp);
        std::size_t           levels[ T_ + 1 ];
        std::size_t           units[ T_ + 1 ];
        [ & ]<std::size_t... L>(std::index_sequence<L...>)
        {
          // The per-level units of the leaf's paced sub-object (a static level value folds, a
          // dynamic one reads its runtime size).
          ((void)(levels[ L ] = static_cast<std::size_t>(kumi::get<L>(lv))), ...);
          ((void)(units[ L ] = unit<typename paced_subobject<Record, J, L, L_R>::type, L>(lv)),
           ...);
        }(std::make_index_sequence<T_ + 1> {});
        std::size_t const Wl = levels[ p ];
        std::size_t       s  = 1; // the running suffix product (fastest first)
        // L(i) : the level whose block this axis crosses, the deepest level at or below the
        // axis's suffix product. Both `s` and the levels are monotone : one two-pointer sweep.
        std::size_t       L  = 0;
        for(std::size_t i = 0; i < M; ++i)
        {
          while(L + 1 <= T_ && levels[ L + 1 ] <= s) ++L;
          if(s < Wl) bs[ i ] = sizeof(leaf_t) * s;
          else bs[ i ] = units[ L ] * s / levels[ L ];
          s *= e[ i ];
        }
      }
      else
      {
        std::size_t const W = Inter {}(shp);
        // The block's aligned footprint : the record's own over the block length (a zero block
        // reads 0).
        std::size_t const P = aligned_prefix<Record, leaf_count_v<Record>>(W);
        std::size_t       s = 1; // the running suffix product (fastest first)
        for(std::size_t i = 0; i < M; ++i)
        {
          if(s < W) bs[ i ] = sizeof(leaf_t) * s;
          else bs[ i ] = P * s / W;
          s *= e[ i ];
        }
      }
      return [ & ]<std::size_t... I>(std::index_sequence<I...>)
      { return kumi::tuple {bs[ I ]...}; }(std::make_index_sequence<M> {});
    }

    /**
      @brief The per-leaf origin : the aligned prefix of leaf `J` within the block

      \f$o_J = \mathrm{ap}(R, J, W_{\mathrm{eff}})\f$ with \f$W_{\mathrm{eff}}\f$ the flat span of
    the block. The paced reading reads it at the pace level instead, \f$o_J = o(R, J, L_R)\f$.
    **/
    template<typename Record, std::size_t J, typename Inter, concepts::shape Shp>
    constexpr auto origin(Shp const& shp, std::size_t span)
    {
      if constexpr(pacing_v<Record, Inter, Shp>)
      {
        // The origin is read at the level the record's top split paces.
        constexpr std::size_t L_R = pace_top_v<Inter, Shp>;
        if constexpr(concepts::fully_static<Shp>)
          return kwk::constant<group_origin<Record, J, L_R>(block_levels(Shp {}))> {};
        else return group_origin<Record, J, L_R>(block_levels(shp));
      }
      else if constexpr(Inter::template walk<Shp> == 0)
        return kwk::constant<aligned_prefix<Record, J>(std::size_t {1})> {};
      else if constexpr(concepts::fully_static<Shp>)
      {
        // A static shape : the block length folds to a compile-time constant.
        constexpr std::size_t Ws = Inter {}(Shp {});
        if constexpr(0 < Ws && Ws < static_cast<std::size_t>(Shp {}.size()))
          return kwk::constant<aligned_prefix<Record, J>(Ws)> {};
        else
          return aligned_prefix<Record, J>(
              flat_span(Ws, static_cast<std::size_t>(Shp {}.size()), span));
      }
      else
        return aligned_prefix<Record, J>(
            flat_span(Inter {}(shp), static_cast<std::size_t>(shp.size()), span));
    }

    /**
      @brief The flat-axis mixed-radix dot product of the dense slot `index`

      \f$\sigma_J^{\mathrm{dot}}(k) = \sum_i d_i \, b_i\f$ with digits \f$d_i = (k / s_i) \bmod
    e_i\f$,
      \f$s_i\f$ the finer suffix product, \f$b_i\f$ the leaf's per-axis byte strides.
    **/
    template<typename Record, std::size_t J, typename Inter, concepts::shape Shp>
    constexpr std::size_t dot_step(Shp const& shp, kwk::config::position_type index) noexcept
    {
      auto const            exts = flat_extents(shp); // slowest to fastest
      auto const            bs   = byte_strides<Record, J, Inter, Shp>(shp);
      constexpr std::size_t M    = kumi::size_v<std::remove_cvref_t<decltype(exts)>>;
      // The flat extents (the mixed-radix radices, finest to slowest) and the leaf's byte
      // strides, fastest axis first, as the C arrays the walk indexes at runtime.
      std::size_t           e[ M ];
      std::size_t           b[ M ];
      [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        ((void)(e[ I ] = static_cast<std::size_t>(kumi::get<M - 1 - I>(exts))), ...);
        ((void)(b[ I ] = static_cast<std::size_t>(kumi::get<I>(bs))), ...);
      }(std::make_index_sequence<M> {});
      std::size_t const k = static_cast<std::size_t>(index);
      // The dot against the leaf's byte strides : the digit d_i = (k / s_i) % e_i, s_i the
      // finer suffix product, axis by axis.
      std::size_t       s = 1, acc = 0;
      for(std::size_t i = 0; i < M; ++i)
      {
        acc += (k / s) % e[ i ] * b[ i ];
        s   *= e[ i ];
      }
      return acc;
    }

    /**
      @brief The index-dependent byte offset for leaf `J`

      \f$\sigma_J(k) = \begin{cases} \sigma_J^{\mathrm{dot}}(k) & \text{paced, or blocked } (0 < W <
    C) \\ k \cdot \mathrm{ap}(R, \lvert R \rvert, 1) & \mathrm{walk} = 0 \text{ (the record run, a
    linear walk)} \\ k \, s & W = C \text{ or } W = 0 \text{ (the flat fiber)} \end{cases}\f$

      The origin \f$o_J\f$ is the fiber's own offset, not part of the step. The record run (aos) and
      the flat SoA fiber are LINEAR walks (parent-space index) ; the paced and the blocked
      readings take a DENSE slot.
    **/
    template<typename Record, std::size_t J, typename Inter, concepts::shape Shp>
    constexpr std::size_t step(Shp const& shp, kwk::config::position_type index) noexcept
    {
      using leaf_t = kumi::element_t<J, leaves_t<Record>>;
      if constexpr(pacing_v<Record, Inter, Shp>) return dot_step<Record, J, Inter, Shp>(shp, index);
      else if constexpr(Inter::template walk<Shp> == 0)
      {
        // The record run (aos) : the linear walk `index · record pitch`, the original single-block
        // form `(index % 1) * elsize + (index / 1) * ap(1)`.
        return static_cast<std::size_t>(index) *
               aligned_prefix<Record, leaf_count_v<Record>>(std::size_t {1});
      }
      else
      {
        std::size_t const count = static_cast<std::size_t>(shp.size());
        std::size_t const W     = Inter {}(shp);
        // The blocked reading (W a proper factor of the domain) is the dot form over the dense
        // slot : the fine axes walk the leaf's size, the coarse ones pace the block's footprint.
        if(0 < W && W < count) return dot_step<Record, J, Inter, Shp>(shp, index);
        // The flat SoA walk (W = count, or the degenerate zero block) has the leaf as a
        // contiguous fiber : the plain `index · elsize`.
        return static_cast<std::size_t>(index) * sizeof(leaf_t);
      }
    }

    /**
      @brief The projected element stride of flat axis `I` in the leaf's units

      \f$\mathrm{step}(p_I) / |leaf|\f$ with \f$p_I\f$ the parent's per-axis element stride. It is
    the compile-time twin of the runtime walk (its integralness is the `static_assert`).
    **/
    template<typename Record,
             std::size_t J,
             typename Inter,
             concepts::shape Shp,
             typename ParentStride,
             std::size_t I>
    constexpr std::size_t projected_dim()
    {
      using leaf_t     = kumi::element_t<J, leaves_t<Record>>;
      constexpr auto p = static_cast<std::size_t>(kumi::get<I>(flat_extents(ParentStride {})));
      constexpr auto b = step<Record, J, Inter, Shp>(Shp {}, p);
      static_assert(b % sizeof(leaf_t) == 0,
                    "projected_stride: the leaf's element size does not divide the readout's "
                    "per-axis byte stride");
      return b / sizeof(leaf_t);
    }

    /**
      @brief The projected element stride of leaf `J`'s bare-fiber field view, re-nested onto the
    shape

      The field view is a scalar tensor over leaf `J` whose flat walk `index * sizeof(Element)`
      reproduces the parent's per-leaf byte readout. Its per-axis element stride is the readout's
      per-axis byte stride for leaf `J` over the leaf's element size, slowest axis first : the
      readout `step<Record, J, Inter, Shp>` at the parent's own per-axis element stride, divided by
      the leaf size — the record run (walk 0) is linear in the slot, the paced and the blocked
      readings pace the record's nesting, the flat SoA walk is the leaf's size.

      An EMPTY domain (any extent 0) has no positions to pace the view's embedding : the walk is
      unconstrained, and the shape's canonical stride for the carried order is the one to carry —
      its cosize is 0, where the projected record pitch would stride a domain of one origin and
      leave the layout's size domain.

      A fully static shape and parent stride yield a fully static projected stride (compile-time,
      exactness static_asserted) ; otherwise a runtime stride (exactness a construction error).

      @tparam Order the view's storage order (the canonical stride's order over an empty domain).
    **/
    template<typename Record,
             std::size_t J,
             typename Inter,
             concepts::shape Shp,
             typename ParentStride,
             typename Order>
    constexpr auto
    projected_stride(Shp const& shp, ParentStride const& parent_stride, Order const& order)
    {
      using leaf_t            = kumi::element_t<J, leaves_t<Record>>;
      using exts_t            = std::remove_cvref_t<decltype(flat_extents(shp))>;
      constexpr std::size_t M = kumi::size_v<exts_t>;

      constexpr bool        static_geometry =
          concepts::fully_static<Shp> && concepts::fully_static<std::remove_cvref_t<ParentStride>>;

      if constexpr(static_geometry)
      {
        // Fully static : the parent stride's values are its type's constants and the readout folds
        // at compile time — a fully static projected stride. An empty domain carries the canonical
        // stride (the default shape's zero extents make the emptiness a compile-time fact) : the
        // projection is discarded, not just skipped — its `dot_step` would divide by the zero flat
        // extent in a constant expression.
        if constexpr(kwk::empty_domain(Shp {})) return kwk::to_stride(shp, order);
        else
        {
          auto const flat = []<std::size_t... I>(std::index_sequence<I...>)
          {
            return kumi::tuple {
                kwk::fixed<projected_dim<Record, J, Inter, Shp, ParentStride, I>()>...};
          }(std::make_index_sequence<M> {});
          return kwk::__::layout_cast<Shp>(kwk::as_stride(flat));
        }
      }
      else
      {
        // Runtime geometry : the readout runs at construction, exactness a hard error. An empty
        // domain carries the canonical stride, materialized in this branch's leaf type.
        if(kwk::empty_domain(shp))
        {
          auto const canon = kwk::to_stride(shp, order);
          auto const flat  = kumi::map([](auto const& s) { return static_cast<std::size_t>(s); },
                                       kumi::flatten_all(canon));
          return kwk::__::layout_cast<Shp>(kwk::as_stride(flat));
        }
        auto const proj = [ & ](auto const& axis)
        {
          auto const p = static_cast<std::size_t>(axis);
          auto const b = step<Record, J, Inter, Shp>(shp, p);
          KIWAKU_ASSUME(b % sizeof(leaf_t) == 0,
                        "[KIWAKU] - the leaf's element size does not divide the readout's per-axis "
                        "byte stride : the field view's projected stride is not integral");
          return b / sizeof(leaf_t);
        };
        auto const flat = kumi::map(proj, kumi::flatten_all(flat_extents(parent_stride)));
        return kwk::__::layout_cast<Shp>(kwk::as_stride(flat));
      }
    }

    /**
      @brief The total byte size of the region of the shape's domain

      \f$\mathrm{region}(R, S) = \begin{cases} 0 & S = 0 \\ r(R, S, B - 1) & \text{paced} \\ 0 & W =
    0
    \\ (S / W_{\mathrm{eff}}) \, \mathrm{ap}(R, \lvert R \rvert, W_{\mathrm{eff}}) &
    \text{otherwise} \end{cases}\f$

      with \f$B\f$ the walk count and \f$W_{\mathrm{eff}}\f$ the flat span of the block.
    **/
    template<typename Record, typename Inter, concepts::shape Shp>
    constexpr std::size_t region_bytes(Shp const& shp, std::size_t span) noexcept
    {
      if(span == 0) return std::size_t {0};
      if constexpr(pacing_v<Record, Inter, Shp>)
        return region<Record, Inter::template walk<Shp> - 1>(span, block_levels(shp));
      else
      {
        std::size_t const count = static_cast<std::size_t>(shp.size());
        std::size_t const W     = Inter {}(shp);
        if(W == 0) return std::size_t {0};
        std::size_t const W_eff = flat_span(W, count, span);
        return (span / W_eff) * aligned_prefix<Record, leaf_count_v<Record>>(
                                    static_cast<kwk::config::position_type>(W_eff));
      }
    }

  } // namespace __
} // namespace kwk
