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
      @ingroup kiwaku_developer_space
      @brief Rounds a number of bytes up to a multiple of an alignment

      \f$A_a(n) = \lceil n / a \rceil \, a\f$

      @param n the number of bytes.
      @param a the alignment, a power of two.
      @return the smallest multiple of `a` that is at least `n`.
    **/
    constexpr std::size_t align_up(std::size_t n, std::size_t a) noexcept
    {
      return (n + a - 1) & ~(a - 1);
    }

    /**
      @ingroup kiwaku_developer_space
      @brief Computes the byte at which the values of a leaf start in a block of a record

      A block has `k` consecutive values of each leaf, leaf after leaf, and the values of a leaf
      start on the alignment of that leaf:

      \f$X_0 = 0, \quad X_{j+1} = A_{a_j}(X_j) + k \, s_j, \qquad \mathrm{ap}(R, I, k) =
      \begin{cases} A_{a_I}(X_I) & I < \lvert R \rvert \\ A_{a_{\max}}(X_{\lvert R \rvert}) &
      I = \lvert R \rvert \end{cases}\f$

      with \f$s_j\f$ the size of the leaf \f$j\f$ and \f$a_j\f$ its alignment.

      @tparam Record the record.
      @tparam I the index of the flattened leaf, or the number of leaves of the record.
      @param k the number of values of each leaf in the block.
      @return the byte of the first value of the leaf `I`. When `I` is the number of leaves, the
              number of bytes of the block, rounded up to the largest alignment of a leaf.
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
      @ingroup kiwaku_developer_space
      @brief The nesting depth of a flattened leaf in a record

      \f$\mathrm{depth}(R, J) = 0\f$ for a record without a nested record, else
      \f$1 + \mathrm{depth}(R_{g_J}, j_J)\f$, with \f$g_J\f$ the top-level element of `R` that
      contains the leaf `J` and \f$j_J\f$ the index of the leaf in that element.

      @tparam R the record.
      @tparam J the index of the flattened leaf.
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
    //! @ingroup kiwaku_developer_space
    //! @brief The nesting depth of the flattened leaf `J` in the record `R`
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

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_space
      @brief The record whose blocks of a level contain a flattened leaf

      The member `type` is the record `R` at the level `Top`. One level below, it is the top-level
      element of the record of the level above that contains the leaf, or that record itself when
      it contains no record. The member `leaf` is the index of the leaf in `type`.

      @tparam R the record of the region.
      @tparam J the index of the flattened leaf in `R`.
      @tparam L the index of the block level, at most `Top`.
      @tparam Top the index of the outermost block level.
    **/
    //==================================================================================================================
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

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_space
      @brief Whether the block levels of a region follow the nesting of its record

      A region is paced under three conditions:
        - the record contains a record.
        - the final extent of the shape is a shape whose own final extent is a shape.
        - the interleaving groups the fields over a block level of the shape at least, which
          `kwk::aos` never does.

      Under `kwk::soa`, a paced region has a level per block level of the shape, without the
      outermost level when the shape starts with an extent that is not a shape.

      @tparam Record the record of the region.
      @tparam Inter the interleaving of the storage order.
      @tparam Shp the type of the shape.
    **/
    //==================================================================================================================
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
      @ingroup kiwaku_developer_space
      @brief Finds the smallest step of a stride that divides a region into whole blocks

      \f$\ell = \min \{ s_b : \sum_{s_i < s_b} (e_i - 1) s_i < s_b, \, s_b \mid s_i \text{ for } s_i
      \ge s_b, \, \prod_{s_i < s_b} e_i \ge \mathrm{count} \}\f$: the axes with a smaller step stay
      inside one block and count `count` positions at least together, and the step divides every
      step that is not smaller. An axis of extent 1 has one position and takes no part.

      @tparam M the number of flat axes.
      @param extents the flat extents \f$e_i\f$, in the order of `strides`.
      @param strides the flat steps \f$s_i\f$, in elements.
      @param count the least number of positions of a block.
      @return the step \f$\ell\f$, or 0 when no step satisfies the three conditions.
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
      @ingroup kiwaku_developer_space
      @brief Computes one block level of a region, as a constant or as a stored value

      The level is the step that `block_boundary` finds for the block level `L`. When it finds
      none, the whole region is one block, and the level is the number of slots that the stride
      spans over the shape, 1 at least.

      The result is a `kwk::constant` in two cases, and a `kwk::config::size_type` otherwise:
        - the stride and the shape are static.
        - the stride is static, and `block_boundary` finds the level from the static extents alone.

      @tparam Record the record of the region.
      @tparam Inter the interleaving of the storage order.
      @tparam L the index of the block level, innermost first.
      @param shp the shape of the collection.
      @param stride the stride of the collection.
      @return the level, in elements.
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
      @ingroup kiwaku_developer_space
      @brief Computes the block levels of a region

      A block level counts the elements after which the fields of a record alternate. The result
      has the single constant level 1 when the fields alternate at each element, and no level when
      each field is one run over the whole region.

      @tparam Record the record of the region.
      @tparam Inter the interleaving of the storage order.
      @param shp the shape of the collection.
      @param stride the stride of the collection.
      @return a `compressed_tuple` of the levels, in elements, innermost first.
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
      @ingroup kiwaku_developer_space
      @brief Whether each axis of a view stays on one side of every block level of a region

      \f$(o \bmod \ell) + \sum_{s_i < \ell} (e_i - 1) s_i < \ell\f$ and \f$\ell \mid s_i\f$ for
      \f$s_i \ge \ell\f$, for each level \f$\ell\f$: the axes with a step smaller than a block stay
      in the block where the view starts, and the other axes step by whole blocks. An axis of
      extent 1 takes no part. An empty shape and a region without a level give `true`.

      @param levels the block levels of the region.
      @param shp the shape of the view, of flat extents \f$e_i\f$.
      @param stride the stride of the view, of flat steps \f$s_i\f$ in elements of the region.
      @param start the slot \f$o\f$ of the region where the view starts.
      @return `true` when the view satisfies both conditions for every level.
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
      @ingroup kiwaku_developer_space
      @brief Computes the number of bytes of one block of a record at a block level

      \f$u(R, L) = \begin{cases} \mathrm{ap}(R, \lvert R \rvert, \ell_L) & L = 0 \text{ or } R
      \text{ flat} \\ A_{a_R}(P_{\lvert R \rvert}(R, L)) & \text{nested} \end{cases}\f$

      the flat leaves back-to-back at the finest level, the children's sub-blocks over that level
      otherwise, rounded up to the alignment \f$a_R\f$ of the record. A block of one element is the
      record in its C++ layout, each nested record with its own padding.

      @tparam R the record.
      @tparam L the index of the block level, innermost first.
      @param levels the block levels of the region.
      @return the number of bytes of the block.
    **/
    template<typename R, std::size_t L> constexpr std::size_t unit(auto const& levels) noexcept;

    //! @ingroup kiwaku_developer_space
    //! @brief The block levels of a single record
    using one_record =
        compressed_tuple<kwk::constant<std::size_t {1}>, kwk::constant<std::size_t {1}>>;

    /**
      @ingroup kiwaku_developer_space
      @brief Computes the number of bytes of a run of elements of a record at a block level

      \f$r(R, W, L) = \lceil W / \ell_L \rceil \, u(R, L)\f$: the unit of the level, repeated for
      every \f$\ell_L\f$ elements of `W`, the last block counted whole.

      @tparam R the record.
      @tparam L the index of the block level, innermost first.
      @param W the number of elements.
      @param levels the block levels of the region.
      @return the number of bytes.
    **/
    template<typename R, std::size_t L>
    constexpr std::size_t region(std::size_t W, auto const& levels) noexcept
    {
      std::size_t const Wl = static_cast<std::size_t>(get<L>(levels));
      return ((W + Wl - 1) / Wl) * unit<R, L>(levels);
    }

    /**
      @ingroup kiwaku_developer_space
      @brief Computes the bytes of the first fields of a nested record in a block

      \f$P_0 = 0, \quad P_{G+1} = A_{a_G}(P_G) + r(R_G, \ell_L, L - 1)\f$, with \f$R_G\f$ the
      top-level element \f$G\f$ of the record and \f$a_G\f$ its alignment.

      @tparam R the record.
      @tparam L the index of the block level, 1 at least.
      @tparam G the number of top-level elements counted.
      @param levels the block levels of the region.
      @return the number of bytes \f$P_G\f$.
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
      @ingroup kiwaku_developer_space
      @brief Computes the byte at which the values of a leaf start in a region

      The origin is the aligned prefix of the leaf in the outermost block, or in the whole region
      of `span` slots without any block level. It is a `kwk::constant` when the region has block
      levels that are all constants.

      @tparam Record the record of the region.
      @tparam J the index of the flattened leaf.
      @param levels the block levels of the region.
      @param span the number of slots of the region, read without a block level alone.
      @return the origin, in bytes from the start of the region.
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
      @ingroup kiwaku_developer_space
      @brief Computes the byte step of a leaf from the start of a region to a slot

      \f$\mathrm{step}_J(k) = \sum_{L = p}^{T} q_L \, u_L + r \, \lvert J \rvert\f$, where \f$q_L\f$
      is the number of blocks of level \f$L\f$ in the rest of \f$k\f$ by the coarser levels,
      \f$u_L\f$ the footprint of one block of the sub-object of the leaf at that level, \f$p =
      \max (T - \mathrm{depth}(J), 0)\f$ the finest level that separates the leaf from its siblings,
      and \f$r\f$ the rest by the level \f$p\f$.

      @tparam Record the record of the region.
      @tparam J the index of the flattened leaf.
      @param levels the block levels of the region.
      @param slot the slot, in elements from the start of the region.
      @return the byte step of the leaf.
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
      @ingroup kiwaku_developer_space
      @brief Computes the slot whose first leaf is a number of bytes after the start of a region

      The function is the inverse of the byte step of the first leaf.

      @tparam Record the record of the region.
      @param levels the block levels of the region.
      @param bytes the byte step of the first leaf at the slot.
      @return the slot.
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
      @ingroup kiwaku_developer_space
      @brief Computes the byte step of a leaf from the start of a region to a position, axis by
             axis

      \f$\sum_i p_i \, \mathrm{step}_J(s_i)\f$, modulo \f$2^{64}\f$ so that a negative coordinate
      steps backward.

      @tparam Record the record of the region.
      @tparam J the index of the flattened leaf.
      @param levels the block levels of the region.
      @param position the coordinates \f$p_i\f$ of an element, counted from 0.
      @param stride the step \f$s_i\f$ of each axis, in elements.
      @return the byte step of the leaf.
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
      @ingroup kiwaku_developer_space
      @brief Computes the stride of the view of one leaf of a collection of records

      Each step is the byte step of the leaf along an axis over the size of the leaf, rounded down
      along an axis of extent 1. The size of the leaf divides the byte step of every other axis,
      which a `static_assert` checks over static types and a `KIWAKU_ASSUME` otherwise. An empty
      shape has no position to place, so it takes the canonical stride of the shape.

      The stride is fully static over a static shape, static strides and static block levels.

      @tparam Record the record of the collection.
      @tparam J the index of the flattened leaf.
      @tparam Order the storage order of the view.
      @param levels the block levels of the region.
      @param shp the shape of the collection.
      @param parent_stride the stride of the collection.
      @param order the storage order of the view.
      @return the stride, in elements of the leaf, nested as the shape.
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
      @ingroup kiwaku_developer_space
      @brief Computes the number of bytes of a region of records

      The region takes the bytes of its outermost blocks, with the last one counted whole. Without
      any block level, it takes one run per leaf.

      @tparam Record the record of the region.
      @param levels the block levels of the region.
      @param span the number of slots of the region.
      @return the number of bytes, 0 for a span of 0.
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
