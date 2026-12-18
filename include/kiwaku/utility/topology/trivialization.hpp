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
#include <kiwaku/detail/compressed_tuple.hpp>
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/traits/shape.hpp>
#include <kiwaku/utility/layout/shape.hpp>
#include <kiwaku/utility/layout/storage_order.hpp>
#include <kiwaku/utility/layout/stride.hpp>
#include <kiwaku/utility/numeric/fixed.hpp>

#include <kumi/kumi.hpp>

#include <algorithm>
#include <array>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    //================================================================================================================
    // The TRIVIALIZATION : the address of leaf J at the position p is `origin_J + sum_i p_i .
    // step_J(s_i)`, with s_i the element stride of the axis i.
    //
    // Notation : the flat extents $e_i$ and their element strides $s_i$, the block levels $\ell_0
    // \le \ell_1 \le \cdots \le \ell_T$ in flat elements, innermost first, and $A_a(n) = \lceil
    // n/a \rceil a$.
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
      @brief The aligned prefix of leaf `I` within a `k`-element block of a product `Record`

      \f$X_0 = 0, \quad X_{j+1} = A_{a_j}(X_j) + k \, s_j, \qquad \mathrm{ap}(R, I, k) =
      \begin{cases} A_{a_I}(X_I) & I < \lvert R \rvert \\ A_{a_{\max}}(X_{\lvert R \rvert}) &
      I = \lvert R \rvert \end{cases}\f$

      with \f$s_j\f$ the \f$j\f$-th leaf's element size and \f$a_j\f$ its alignment. ONE fold serves
    every origin, pitch and unit of a flat record (`k = 1`, `k = W`, `k = count`).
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

    //================================================================================================================
    // The BLOCK LEVELS : the flat spans at which the leaves of the record alternate. They depend on
    // the region alone, so a sub-view keeps those of the collection it borrows.
    //================================================================================================================

    // Whether the readout PACES the record's nesting against the shape's block levels : a nested
    // record over a nested innermost group, and the interleaving walks at least one level.
    template<typename Record, typename Inter, concepts::shape Shp>
    inline constexpr bool pacing_v =
        has_nested_element_v<Record> && innermost_nested_v<Shp> && Inter::template walk<Shp> > 0;

    /**
      @brief The number of block levels of a record over a shape

      An array of structures has the level 1. A nested record over a nested shape has the levels its
      walk reads, except the whole count of a flat outermost mode. Any other record has its block
      in a blocked arrangement, and none in a structure of arrays, where each leaf is one run over
      the whole region.
    **/
    template<typename Record, typename Inter, concepts::shape Shp>
    inline constexpr std::size_t level_count_v = []()
    {
      constexpr std::size_t walk = Inter::template walk<Shp>;
      constexpr std::size_t B    = kumi::size_v<block_levels_t<Shp>>;
      if constexpr(walk == 0) return std::size_t {1};
      else if constexpr(pacing_v<Record, Inter, Shp>)
      {
        using outer_t = std::remove_cvref_t<kumi::result::front_t<Shp>>;
        return walk - ((walk == B && !kumi::concepts::product_type<outer_t>) ? 1 : 0);
      }
      else return walk == B ? std::size_t {0} : std::size_t {1};
    }();

    /**
      @brief The flat values of a product of extents or of strides, slowest to fastest
    **/
    template<typename P> constexpr auto flat_values(P const& p) noexcept
    {
      return kumi::apply(
          [](auto const&... e)
          { return std::array<std::size_t, sizeof...(e)> {static_cast<std::size_t>(e)...}; },
          kumi::flatten_all(p));
    }

    /**
      @brief The number of positions the block level `L` contains at least, 0 when an extent is
             unknown or null
    **/
    template<typename Record, typename Inter, std::size_t L, concepts::shape Shp>
    constexpr std::size_t nominal_count(Shp const& shp) noexcept
    {
      if constexpr(!pacing_v<Record, Inter, Shp>) return Inter {}(shp);
      else
      {
        auto const  levels = flat_values(block_levels(shp));
        std::size_t count  = 1;
        for(std::size_t l = 0; l <= L; ++l)
          count = count == 0 || levels[ l ] == 0 ? 0 : std::max(count, levels[ l ]);
        return count;
      }
    }

    /**
      @brief The smallest stride that splits the axes into whole blocks of at least `count`
    positions

      \f$\ell = \min \{ s_b : \sum_{s_i < s_b} (e_i - 1) s_i < s_b, \, s_b \mid s_i \text{ for } s_i
      \ge s_b, \, \prod_{s_i < s_b} e_i \ge \mathrm{count} \}\f$, 0 without any. An axis of extent 1
      has one position and takes no part.
    **/
    template<std::size_t M>
    constexpr std::size_t block_boundary(std::array<std::size_t, M> const& extents,
                                         std::array<std::size_t, M> const& strides,
                                         std::size_t                       count) noexcept
    {
      std::size_t best = 0;
      for(std::size_t b = 0; b < M; ++b)
      {
        std::size_t const block = strides[ b ];
        if(extents[ b ] == 1 || block == 0 || (best != 0 && block >= best)) continue;
        bool        whole = true;
        std::size_t inner = 1, reach = 0;
        for(std::size_t i = 0; i < M; ++i)
        {
          if(extents[ i ] == 1) continue;
          if(strides[ i ] >= block) whole = whole && strides[ i ] % block == 0;
          else if(extents[ i ] == 0) whole = false;
          else
          {
            inner *= extents[ i ];
            reach += (extents[ i ] - 1) * strides[ i ];
          }
        }
        if(whole && reach < block && inner >= count) best = block;
      }
      return best;
    }

    /**
      @brief The boundary of the block level `L` under a stride, 0 without any
    **/
    template<typename Record, typename Inter, std::size_t L, concepts::shape Shp, typename Stride>
    constexpr std::size_t level_boundary(Shp const& shp, Stride const& stride) noexcept
    {
      std::size_t const count = nominal_count<Record, Inter, L>(shp);
      return count == 0 ? 0 : block_boundary(flat_values(shp), flat_values(stride), count);
    }

    /**
      @brief The flat span of the block level `L` : its boundary, or the whole region without any

      It is a constant when the strides and the extents inside the block are static, and a stored
      value otherwise.
    **/
    template<typename Record, typename Inter, std::size_t L, concepts::shape Shp, typename Stride>
    constexpr auto make_level([[maybe_unused]] Shp const&    shp,
                              [[maybe_unused]] Stride const& stride) noexcept
    {
      auto const span_of = [](auto const& e, auto const& s)
      {
        std::size_t const boundary = level_boundary<Record, Inter, L>(e, s);
        return boundary != 0 ? boundary
                             : std::max(static_cast<std::size_t>(s.cosize(e)), std::size_t {1});
      };
      if constexpr(!concepts::fully_static<Stride>)
        return static_cast<kwk::config::size_type>(span_of(shp, stride));
      else if constexpr(concepts::fully_static<Shp>)
        return kwk::constant<span_of(Shp {}, Stride {})> {};
      else if constexpr(level_boundary<Record, Inter, L>(Shp {}, Stride {}) != 0)
        return kwk::constant<level_boundary<Record, Inter, L>(Shp {}, Stride {})> {};
      else return static_cast<kwk::config::size_type>(span_of(shp, stride));
    }

    /**
      @brief The block levels of a region, innermost first, in flat elements
    **/
    template<typename Record, typename Inter, concepts::shape Shp, typename Stride>
    constexpr auto make_levels(Shp const& shp, Stride const& stride) noexcept
    {
      if constexpr(Inter::template walk<Shp> == 0)
        return compressed_tuple<kwk::constant<std::size_t {1}>> {};
      else
        return [ & ]<std::size_t... L>(std::index_sequence<L...>)
        {
          return compressed_tuple<decltype(make_level<Record, Inter, L>(shp, stride))...> {
              make_level<Record, Inter, L>(shp, stride)...};
        }(std::make_index_sequence<level_count_v<Record, Inter, Shp>> {});
    }

    /**
      @brief Whether a window keeps each of its axes on one side of every block level

      \f$(o \bmod \ell) + \sum_{s_i < \ell} (e_i - 1) s_i < \ell\f$ and \f$\ell \mid s_i\f$ for
      \f$s_i \ge \ell\f$, for each level \f$\ell\f$ and the flat slot \f$o\f$ of the region at which
      the window starts.
    **/
    template<typename Levels, concepts::shape Shp, typename Stride>
    constexpr bool keeps_levels(Levels const& levels,
                                Shp const&    shp,
                                Stride const& stride,
                                std::size_t   start) noexcept
    {
      if constexpr(kumi::size_v<Levels> == 0) return true;
      else
      {
        if(kwk::empty_domain(shp)) return true;
        auto const extents = flat_values(shp);
        auto const strides = flat_values(stride);
        bool       keeps   = true;
        for(std::size_t const level: flat_values(levels))
        {
          std::size_t reach = start % level;
          for(std::size_t i = 0; i < extents.size(); ++i)
          {
            if(extents[ i ] == 1) continue;
            if(strides[ i ] < level) reach += (extents[ i ] - 1) * strides[ i ];
            else keeps = keeps && strides[ i ] % level == 0;
          }
          keeps = keeps && reach < level;
        }
        return keeps;
      }
    }

    //================================================================================================================
    // The BYTE GEOMETRY of the levels : the footprint of a block, the origin of a leaf in it.
    //================================================================================================================

    /**
      @brief The aligned byte footprint of the record `R`'s sub-object at block level `L`

      \f$u(R, L) = \begin{cases} \mathrm{ap}(R, \lvert R \rvert, \ell_L) & L = 0 \text{ or } R
      \text{ flat} \\ A_{a_R}(P_{\lvert R \rvert}(R, L)) & \text{nested} \end{cases}\f$

      the flat leaves back-to-back at the finest level, the children's sub-blocks over that level
      otherwise, rounded up to the alignment \f$a_R\f$ of the record. A block of one element is the
      record in its C++ layout, each nested record with its own padding.
    **/
    template<typename R, std::size_t L> constexpr std::size_t unit(auto const& levels) noexcept;

    using one_record =
        compressed_tuple<kwk::constant<std::size_t {1}>, kwk::constant<std::size_t {1}>>;

    /**
      @brief The byte region of the record `R` over `W` elements, read at block level `L`

      \f$r(R, W, L) = \lceil W / \ell_L \rceil \, u(R, L)\f$: the level's unit, repeated for every
      \f$\ell_L\f$ elements of the `W`.
    **/
    template<typename R, std::size_t L>
    constexpr std::size_t region(std::size_t W, auto const& levels) noexcept
    {
      std::size_t const Wl = static_cast<std::size_t>(get<L>(levels));
      return ((W + Wl - 1) / Wl) * unit<R, L>(levels);
    }

    /**
      @brief The bytes of the first `G` elements of the nested record `R` in a block of level `L`

      \f$P_0 = 0, \quad P_{G+1} = A_{a_G}(P_G) + r(R_G, \ell_L, L - 1)\f$, with \f$a_G\f$ the
      alignment of the element \f$G\f$.
    **/
    template<typename R, std::size_t L, std::size_t G>
    constexpr std::size_t elements_prefix(auto const& levels) noexcept
    {
      if constexpr(G == 0) return 0;
      else
      {
        using last_t = element_value_t<R, G - 1>;
        return align_up(elements_prefix<R, L, G - 1>(levels), alignof(last_t)) +
               region<last_t, L - 1>(static_cast<std::size_t>(get<L>(levels)), levels);
      }
    }

    template<typename R, std::size_t L> constexpr std::size_t unit(auto const& levels) noexcept
    {
      std::size_t const k = static_cast<std::size_t>(get<L>(levels));
      if constexpr(!has_nested_element_v<R>)
        return align_up(aligned_prefix<R, leaf_count_v<R>>(k), k == 1 ? alignof(R) : 1);
      else if constexpr(L == 0)
        return k == 1 ? unit<R, 1>(one_record {}) : aligned_prefix<R, leaf_count_v<R>>(k);
      else return align_up(elements_prefix<R, L, kumi::size_v<R>>(levels), alignof(R));
    }

    /**
      @brief The aligned byte origin of the `J`-th flattened leaf of a record `R` at block level
             `L`

      \f$o(R, J, L) = \begin{cases} \mathrm{ap}(R, J, \ell_L) & L = 0 \text{ or } R \text{ flat} \\
      A_{a_g}(P_g(R, L)) + o(R_g, j_J, L - 1) & \text{nested} \end{cases}\f$

      with \f$g\f$ the top-level element of the leaf: the aligned end of the preceding elements,
    plus the origin of the leaf in its own element.
    **/
    template<typename R, std::size_t J, std::size_t L>
    constexpr std::size_t group_origin(auto const& levels) noexcept
    {
      std::size_t const k = static_cast<std::size_t>(get<L>(levels));
      if constexpr(!has_nested_element_v<R>) return aligned_prefix<R, J>(k);
      else if constexpr(L == 0)
        return k == 1 ? group_origin<R, J, 1>(one_record {}) : aligned_prefix<R, J>(k);
      else
      {
        constexpr std::size_t g = top_element<R, J>();
        using group_t           = element_value_t<R, g>;
        return align_up(elements_prefix<R, L, g>(levels), alignof(group_t)) +
               group_origin<group_t, local_leaf<R, J>(), L - 1>(levels);
      }
    }

    //================================================================================================================
    // The READOUT : the origin of a leaf, its byte steps, and the region of a record.
    //================================================================================================================

    /**
      @brief The origin of leaf `J` in the region

      The aligned prefix of the leaf in the outermost block, or in the whole region of `span` flat
      elements without any block level.
    **/
    template<typename Record, std::size_t J, typename Levels>
    constexpr auto origin([[maybe_unused]] Levels const& levels,
                          [[maybe_unused]] std::size_t   span) noexcept
    {
      constexpr std::size_t N = kumi::size_v<Levels>;
      if constexpr(N == 0) return aligned_prefix<Record, J>(span);
      else if constexpr(std::is_empty_v<Levels>)
        return kwk::constant<group_origin<Record, J, N - 1>(Levels {})> {};
      else return group_origin<Record, J, N - 1>(levels);
    }

    /**
      @brief The byte step of leaf `J` from the start of the region to the flat slot `slot`

      \f$\mathrm{step}_J(k) = \sum_{L = p}^{T} q_L \, u_L + r \, \lvert J \rvert\f$, where \f$q_L\f$
      is the number of blocks of level \f$L\f$ in the rest of \f$k\f$ by the coarser levels,
      \f$u_L\f$ the footprint of one block of the sub-object of the leaf at that level, \f$p =
      \max (T - \mathrm{depth}(J), 0)\f$ the finest level that separates the leaf from its siblings,
      and \f$r\f$ the rest by the level \f$p\f$.
    **/
    template<typename Record, std::size_t J, typename Levels>
    constexpr std::size_t step([[maybe_unused]] Levels const& levels,
                               kwk::config::position_type     slot) noexcept
    {
      using leaf_t            = kumi::element_t<J, leaves_t<Record>>;
      constexpr std::size_t N = kumi::size_v<Levels>;
      std::size_t           k = static_cast<std::size_t>(slot), bytes = 0;
      if constexpr(N != 0)
      {
        auto const unwind = [ & ]<std::size_t L>(kumi::index_t<L>)
        {
          using sub_t              = typename descent_at<Record, J, L, N - 1>::type;
          std::size_t const block  = static_cast<std::size_t>(get<L>(levels));
          bytes                   += k / block * unit<sub_t, L>(levels);
          k                       %= block;
        };
        [ & ]<std::size_t... D>(std::index_sequence<D...>)
        {
          (unwind(kumi::index<N - 1 - D>), ...);
        }(std::make_index_sequence<std::min(depth_v<Record, J>, N - 1) + 1> {});
      }
      return bytes + k * sizeof(leaf_t);
    }

    /**
      @brief The flat slot whose first leaf is `bytes` bytes after the start of the region

      The inverse of the byte step of the first leaf.
    **/
    template<typename Record, typename Levels>
    constexpr std::size_t slot_at(Levels const& levels, std::size_t bytes) noexcept
    {
      constexpr std::size_t N    = kumi::size_v<Levels>;
      std::size_t           slot = 0;
      [ & ]<std::size_t... D>(std::index_sequence<D...>)
      {
        (
            [ & ]
            {
              using sub_t             = typename descent_at<Record, 0, N - 1 - D, N - 1>::type;
              std::size_t const block = unit<sub_t, N - 1 - D>(levels);
              slot  += bytes / block * static_cast<std::size_t>(get<N - 1 - D>(levels));
              bytes %= block;
            }(),
            ...);
      }(std::make_index_sequence<N == 0 ? 0 : std::min(depth_v<Record, 0>, N - 1) + 1> {});
      return slot + bytes / sizeof(kumi::element_t<0, leaves_t<Record>>);
    }

    /**
      @brief The byte step of leaf `J` to a position, axis by axis

      \f$\sum_i p_i \, \mathrm{step}_J(s_i)\f$, modulo \f$2^{64}\f$ so that a negative coordinate
      steps backward.
    **/
    template<typename Record, std::size_t J, typename Levels, typename Position, typename Stride>
    constexpr std::size_t
    step(Levels const& levels, Position const& position, Stride const& stride) noexcept
    {
      return kumi::inner_product(kumi::flatten_all(position),
                                 kumi::flatten_all(stride),
                                 std::size_t {0},
                                 kumi::function::plus,
                                 [ & ](auto p, auto s)
                                 {
                                   return static_cast<std::size_t>(static_cast<std::ptrdiff_t>(p)) *
                                          step<Record, J>(
                                              levels, static_cast<kwk::config::position_type>(s));
                                 });
    }

    /**
      @brief The static element stride of the view of leaf `J` along the flat axis `I`
    **/
    template<typename Record,
             std::size_t J,
             typename Levels,
             typename Shp,
             typename ParentStride,
             std::size_t I>
    inline constexpr std::size_t projected_dim_v = []()
    {
      constexpr std::size_t size  = sizeof(kumi::element_t<J, leaves_t<Record>>);
      constexpr std::size_t bytes = step<Record, J>(Levels {}, flat_values(ParentStride {})[ I ]);
      static_assert(flat_values(Shp {})[ I ] == 1 || bytes % size == 0,
                    "[KIWAKU] - the size of the field does not divide the byte step of an axis : a "
                    "field view has no integral stride");
      return bytes / size;
    }();

    /**
      @brief The element stride of the view of leaf `J`

      The byte step of the leaf along each axis over the size of the leaf, nested as the shape,
      rounded down along an axis of extent 1. An empty domain has no position to place, so it takes
      the canonical stride of the shape.

      It is fully static over a static shape, static strides and static block levels.

      @tparam Order the storage order of the view.
    **/
    template<typename Record,
             std::size_t J,
             typename Levels,
             concepts::shape Shp,
             typename ParentStride,
             typename Order>
    constexpr auto projected_stride([[maybe_unused]] Levels const&       levels,
                                    Shp const&                           shp,
                                    [[maybe_unused]] ParentStride const& parent_stride,
                                    Order const&                         order)
    {
      using leaf_t = kumi::element_t<J, leaves_t<Record>>;
      if constexpr(concepts::fully_static<Shp> && concepts::fully_static<ParentStride> &&
                   std::is_empty_v<Levels>)
      {
        if constexpr(kwk::empty_domain(Shp {})) return kwk::to_stride(shp, order);
        else
        {
          auto const flat = []<std::size_t... I>(std::index_sequence<I...>)
          {
            return kumi::tuple {
                kwk::fixed<projected_dim_v<Record, J, Levels, Shp, ParentStride, I>>...};
          }(std::make_index_sequence<kumi::size_v<kumi::result::flatten_all_t<Shp>>> {});
          return kwk::__::layout_cast<Shp>(kwk::as_stride(flat));
        }
      }
      else
      {
        auto const project = [ & ](auto const& s, auto const& e)
        {
          auto const bytes = step<Record, J>(levels, static_cast<kwk::config::position_type>(s));
          KIWAKU_ASSUME(static_cast<std::size_t>(e) == 1 || bytes % sizeof(leaf_t) == 0,
                        "[KIWAKU] - the size of the field does not divide the byte step of an axis "
                        ": a field view has no integral stride");
          return bytes / sizeof(leaf_t);
        };
        auto const canonical = [](auto const& s) { return static_cast<std::size_t>(s); };
        auto const flat =
            kwk::empty_domain(shp)
                ? kumi::map(canonical, kumi::flatten_all(kwk::to_stride(shp, order)))
                : kumi::map(project, kumi::flatten_all(parent_stride), kumi::flatten_all(shp));
        return kwk::__::layout_cast<Shp>(kwk::as_stride(flat));
      }
    }

    /**
      @brief The byte size of a region of `span` flat elements

      The footprint of its outermost blocks, the last one whole, or one run per leaf without any
      block level.
    **/
    template<typename Record, typename Levels>
    constexpr std::size_t region_bytes([[maybe_unused]] Levels const& levels,
                                       std::size_t                    span) noexcept
    {
      constexpr std::size_t N = kumi::size_v<Levels>;
      if(span == 0) return std::size_t {0};
      if constexpr(N == 0) return aligned_prefix<Record, leaf_count_v<Record>>(span);
      else return region<Record, N - 1>(span, levels);
    }

  } // namespace __
} // namespace kwk
