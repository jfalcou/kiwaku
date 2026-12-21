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

      `aligned_prefix`, `elements_prefix`, and `unit` call it to start the values of each leaf and
      each nested record on their alignment, and to round the size of a block. The bytes that these
      roundings add are the [padding](@ref kwk_dev_record_padding) of a region.

      @param n the number of bytes.
      @param a the alignment, a power of two.
      @return the smallest multiple of `a` that is at least `n`.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp align_up
    **/
    constexpr std::size_t align_up(std::size_t n, std::size_t a) noexcept
    {
      return (n + a - 1) & ~(a - 1);
    }

    /**
      @ingroup kiwaku_developer_space
      @brief Computes the byte at which a leaf's values start in a record block

      A block has `k` consecutive values of each leaf, leaf after leaf, and each leaf's values
      start at an offset that is a multiple of its alignment:

      \f$X_0 = 0, \quad X_{j+1} = A_{a_j}(X_j) + k \, \lvert V_j \rvert, \qquad
      \mathrm{ap}(R, I, k) = \begin{cases} A_{a_I}(X_I) & I < n_R \\ A_{a_{\max}}(X_{n_R}) &
      I = n_R \end{cases}\f$

      In this formula:
        - \f$V_0, \ldots, V_{n_R - 1}\f$ are the leaves of the record \f$R\f$, in the order of
          `kwk::leaves_t`.
        - \f$\lvert V_j \rvert\f$ is the size of \f$V_j\f$.
        - \f$a_j\f$ is the alignment of \f$V_j\f$.
        - \f$a_{\max}\f$ is the largest \f$a_j\f$.

      `unit` calls it with a block level as `k` to compute the size of a block, and `origin` calls
      it the same way to compute the origin of a leaf in that block. Without a block level, the
      whole region is one block: `origin` and `region_bytes` call it with the number of slots in
      the region.

      @tparam Record the record \f$R\f$.
      @tparam I the index of the leaf in `kwk::leaves_t<Record>`, or the number of leaves.
      @param k the number of values of each leaf in the block.
      @return the byte offset of the first value of leaf `I`. When `I` is the number of leaves, the
              block size in bytes, rounded up to the largest leaf alignment.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp aligned_prefix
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
        // The largest leaf alignment : the final round-up of the group's full footprint, folded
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
      @brief The nesting depth of a leaf in a record

      \f$\mathrm{depth}(R, J) = 0\f$ when \f$R\f$ is a scalar or a record without a nested record,
      else \f$1 + \mathrm{depth}(F_{g_J}, j_J)\f$, with \f$F_{g_J}\f$ the field of \f$R\f$ that
      contains the leaf \f$J\f$ and \f$j_J\f$ the index of the leaf in that field. The depth counts
      the records with a nested record on the path from \f$R\f$ to the leaf, so a scalar field of a
      record with a nested record has depth 1.

      The fields of a record alternate on the outermost block level of a
      [paced region](@ref kwk_dev_record_nested). The fields of a nested record alternate on the
      level below.

      `step` and `slot_at` read the \f$d + 1\f$ outermost block levels of the region for a leaf of
      depth \f$d\f$, or all of them when the region has fewer.

      @tparam R the record \f$R\f$, or the type of a leaf.
      @tparam J the index of the leaf in `kwk::leaves_t<R>`.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp depth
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
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_space
      @brief The nesting depth of the leaf `J` in the record `R`

      The variable is the member `value` of `depth<R, J>`. `step` and `slot_at` read it to bound
      the number of block levels they go through for the leaf.

      @tparam R the record, or the type of a leaf.
      @tparam J the index of the leaf in `kwk::leaves_t<R>`.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp depth_v
    **/
    //==================================================================================================================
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
      @brief The record or the leaf whose blocks of a block level contain a given leaf

      The member `type` is written \f$R_L\f$ at the level \f$L\f$, and it is the record \f$R\f$ at
      the level `Top`. At the level \f$L - 1\f$, it is the field of \f$R_L\f$ that contains the leaf
      when \f$R_L\f$ has a nested record, and \f$R_L\f$ otherwise. That field is the type of the
      leaf when the leaf is a field of \f$R_L\f$. The member `leaf` is the index of the leaf in
      `type`.

      `step` and `slot_at` pass `type` to `unit` at each block level they read. `unit` then returns
      the byte size of one block at that level for the leaf.

      @tparam R the record of the region.
      @tparam J the index of the leaf in `kwk::leaves_t<R>`.
      @tparam L the index of the block level, at most `Top`.
      @tparam Top the index of the outermost block level.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp descent_at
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
      @brief Trait that is `true` when the block levels of a region follow the nesting of its record

      A region is paced under three conditions:
        - the record contains a record.
        - the final extent of the shape is a shape whose own final extent is a shape.
        - the interleaving groups the fields over at least one block level of the shape, which
          `kwk::aos` never does.

      `make_levels` and `make_level` read the trait to count the
      [block levels](@ref kwk_dev_base_space_levels) of a region and to size each one. A region that
      is not paced has one block level at most, whatever the nesting of its record.

      @tparam Record the record of the region.
      @tparam Inter the interleaving of the storage order.
      @tparam Shp the type of the shape.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp pacing_v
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

      \f$\ell = \min \{ s_b : e_b > 1, \, s_b > 0, \, \sum_{i \in I_b} (e_i - 1) s_i < s_b, \,
      \prod_{i \in I_b} e_i \ge \mathrm{count}, \, s_b \mid s_i \text{ for } e_i > 1, s_i \ge s_b
      \}\f$, with \f$I_b = \{ i : e_i > 1, \, s_i < s_b \}\f$, and \f$\ell = 0\f$ when no step
      satisfies the conditions. The axes with a smaller step stay inside one block and together
      have at least `count` positions, and the step divides every step that is not smaller. An axis
      of extent 1 has one position and takes no part.

      `make_level` calls it on the flat extents and steps of a collection, and takes the step it
      returns as the slot count of each block in the region.

      @tparam M the number of flat axes.
      @param extents the flat extents \f$e_i\f$, in the order of `strides`.
      @param strides the flat steps \f$s_i\f$, in elements.
      @param count the least number of positions of a block.
      @return the step \f$\ell\f$, or 0 when no step satisfies the three conditions.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp block_boundary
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

      The level \f$\ell_L\f$ is the step that `block_boundary` finds with the count
      \f$\max(\lambda_0, \ldots, \lambda_L)\f$, with \f$\lambda_0, \lambda_1, \ldots\f$ the block
      levels of the shape that `block_levels` returns. The count is \f$\lambda_0\f$ for the single
      level of `kwk::aosoa`. When `block_boundary` finds no step, or when one of these block levels
      is 0, the whole region is one block. The level is then the
      [cosize](@ref kwk_dev_layout_measures) of the stride over the shape, or 1 when that cosize
      is 0.

      The result is a `kwk::constant` in two cases, and a `kwk::config::size_type` otherwise:
        - the stride and the shape are static.
        - the stride is static, and `block_boundary` finds the level from the static extents alone.

      `make_levels` calls it once per [block level](@ref kwk_dev_base_space_levels) of a region. A
      constant level takes no storage in the `region_t` of a collection, and any other level is
      stored in it.

      @tparam Record the record of the region.
      @tparam Inter the interleaving of the storage order.
      @tparam L the index of the block level, innermost first.
      @param shp the shape of the collection.
      @param stride the stride of the collection.
      @return the level, in elements.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp make_level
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

      A [block level](@ref kwk_dev_base_space_levels) is the number of elements after which the
      fields of a record alternate. The levels depend on the interleaving:
        - `kwk::aos`: the single constant level 1, as the fields alternate at each element.
        - `kwk::soa`: no level, as each field is one run over the whole region.
        - `kwk::aosoa`: one level from `make_level`, or no level over a shape with a single block
          level.
        - `kwk::soa` in a region for which `pacing_v` is `true`: one level from `make_level` per
          block level of the shape, without the outermost one when the shape starts with an extent
          that is not a shape.

      Under `kwk::aosoa`, a paced region has the single level of a region that is not paced.

      The builder calls it for a table of records and for a view of records over a pointer or a
      range, and gives the result to the `region_t` of the collection. `kwk::make_bundle` and
      `kwk::region_bytes` call it too, to compute the origin of each leaf and the size of the
      region.

      @tparam Record the record of the region.
      @tparam Inter the interleaving of the storage order.
      @param shp the shape of the collection.
      @param stride the stride of the collection.
      @return a `compressed_tuple` of the levels, in elements, innermost first.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp make_levels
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
      @brief Checks whether each axis of a view stays inside one block or steps by whole blocks, at
             every block level of a region

      \f$(k_0 \bmod \ell) + \sum_{i \in I_\ell} (e_i - 1) s_i < \ell\f$ and \f$\ell \mid s_i\f$ for
      every \f$i\f$ with \f$e_i > 1\f$ and \f$s_i \ge \ell\f$, for each level \f$\ell\f$, with
      \f$I_\ell = \{ i : e_i > 1, \, s_i < \ell \}\f$: the axes with a step smaller than a block
      stay in the block where the view starts, and the other axes step by whole blocks. An axis of
      extent 1 takes no part. An empty shape and a region without a level give `true`. The steps
      are read as `std::size_t`, and the [builder](@ref kwk_dev_builder_checks) rejects a negative
      step.

      When the result is `true`, the byte step from the slot \f$k_0\f$ to a position of the view is
      the sum of the byte steps of its coordinates, which the position form of `step` computes. A
      [view over a collection of records](@ref kwk_dev_base_space_views) addresses the region of
      that collection axis by axis, with the block levels of the collection. The builder function
      `check_window` calls `keeps_levels` in a `KIWAKU_ASSUME` for such a view when the region is
      not linear.

      @param levels the block levels of the region.
      @param shp the shape of the view, with flat extents \f$e_i\f$.
      @param stride the stride of the view, with flat steps \f$s_i\f$ in elements of the region.
      @param start the slot \f$k_0\f$ of the region where the view starts.
      @return `true` when the view satisfies both conditions for every level.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp keeps_levels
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
      @brief Computes the byte size of one record block at a block level

      \f[
        u(R, L) = \begin{cases}
          \mathrm{ap}(R, n_R, \ell_L) & R \text{ scalar or flat}, \ \ell_L \ne 1 \\
          A_{a_R}(\mathrm{ap}(R, n_R, 1)) & R \text{ scalar or flat}, \ \ell_L = 1 \\
          \mathrm{ap}(R, n_R, \ell_0) & R \text{ nested}, \ L = 0, \ \ell_0 \ne 1 \\
          u_1(R, 1) & R \text{ nested}, \ L = 0, \ \ell_0 = 1 \\
          A_{a_R}(P_{N_R}(R, L)) & R \text{ nested}, \ L \ge 1
        \end{cases}
      \f]

      In this formula:
        - \f$n_R\f$ is the number of leaves of \f$R\f$.
        - \f$N_R\f$ is the number of fields of \f$R\f$.
        - \f$a_R\f$ is the `alignof` of \f$R\f$.
        - \f$P_{N_R}(R, L)\f$ is the number of bytes that `elements_prefix` computes over all the
          fields of \f$R\f$.
        - \f$u_1\f$ is the unit \f$u\f$ computed with the block levels of `one_record`.

      A nested record has a field that is a record.

      A block of one element at level 0 has the size of the record as a C++ structure, each nested
      record with its own padding. The rounding to \f$a_R\f$ changes the size only when \f$a_R\f$
      exceeds the largest leaf alignment, as for a structure declared with `alignas`.

      Three functions use the unit:
        - `region` multiplies the unit by a number of blocks.
        - `step` multiplies the unit by the number of blocks before a slot.
        - `slot_at` divides a byte step by the unit.

      A `static_assert` of the builder compares the unit of one record with its `sizeof` for an
      array-of-structures view over an array of that record.

      @tparam R the record, or the type of a leaf.
      @tparam L the index of the block level, innermost first.
      @param levels the block levels of the region.
      @return the number of bytes of the block.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp unit
    **/
    template<typename R, std::size_t L> constexpr std::size_t unit(auto const& levels) noexcept;

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_space
      @brief Block levels of a single record

      The type has two constant levels equal to 1: a block of either level is one element. When
      the innermost level of a region is 1, `unit` computes the size of a nested record over this
      type, which gives each nested record the layout of the C++ structure. The builder trait
      `whole_record_v` calls `unit` over it to compare the unit of one record with its `sizeof`.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp one_record
    **/
    //==================================================================================================================
    using one_record =
        compressed_tuple<kwk::constant<std::size_t {1}>, kwk::constant<std::size_t {1}>>;

    /**
      @ingroup kiwaku_developer_space
      @brief Computes the byte size of a run of record elements at a block level

      \f$\rho(R, W, L) = \lceil W / \ell_L \rceil \, u(R, L)\f$: the unit of the level, repeated
      for every \f$\ell_L\f$ elements of `W`, the last block counted whole.

      `elements_prefix` calls it for each field of a nested record, over the elements of one block
      at the level above. `region_bytes` calls it at the outermost level, over the slots of the
      whole region.

      @tparam R the record, or the type of a leaf.
      @tparam L the index of the block level, innermost first.
      @param W the number of elements.
      @param levels the block levels of the region.
      @return the number of bytes.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp region
    **/
    template<typename R, std::size_t L>
    constexpr std::size_t region(std::size_t W, auto const& levels) noexcept
    {
      std::size_t const Wl = static_cast<std::size_t>(get<L>(levels));
      return ((W + Wl - 1) / Wl) * unit<R, L>(levels);
    }

    /**
      @ingroup kiwaku_developer_space
      @brief Computes the number of bytes that the first fields of a nested record occupy in a block

      \f$P_0(R, L) = 0, \quad P_{G+1}(R, L) = A_{b_G}(P_G(R, L)) + \rho(F_G, \ell_L, L - 1)\f$,
      with \f$F_G\f$ the field \f$G\f$ of the record \f$R\f$ and \f$b_G\f$ its alignment.

      In a block of a [paced region](@ref kwk_dev_record_nested), each field of the record is a run
      of blocks of the level below. `unit` calls the function over all the fields to compute the
      size of the block. `origin` calls it over the fields that precede the field of the leaf.

      @tparam R the record.
      @tparam L the index of the block level, at least 1.
      @tparam G the number of fields counted.
      @param levels the block levels of the region.
      @return the number of bytes \f$P_G(R, L)\f$.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp elements_prefix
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
      @brief Computes the byte offset of a leaf's first value in a block at a block level

      The function computes \f$o(R, J, L)\f$ by the formula of `origin`.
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

      Let \f$W\f$ be the `span`. The origin \f$o_J\f$ is \f$\mathrm{ap}(R, J, W)\f$ without a block
      level, and \f$o(R, J, T)\f$ with the levels \f$\ell_0, \ldots, \ell_T\f$:

      \f[
        o(R, J, L) = \begin{cases}
          \mathrm{ap}(R, J, \ell_L) & R \text{ scalar or flat} \\
          \mathrm{ap}(R, J, \ell_0) & R \text{ nested}, \ L = 0, \ \ell_0 \ne 1 \\
          o_1(R, J, 1) & R \text{ nested}, \ L = 0, \ \ell_0 = 1 \\
          A_{b_g}(P_g(R, L)) + o(F_g, j_J, L - 1) & R \text{ nested}, \ L \ge 1, \ g = g_J
        \end{cases}
      \f]

      In this formula:
        - \f$F_g\f$ is the field of \f$R\f$ that contains the leaf.
        - \f$b_g\f$ is the alignment of \f$F_g\f$.
        - \f$j_J\f$ is the leaf's index in \f$F_g\f$.
        - \f$P_g(R, L)\f$ is the number of bytes that `elements_prefix` computes over the fields
          before \f$F_g\f$.
        - \f$o_1\f$ is the origin \f$o\f$ computed with the block levels of `one_record`.

      The origin is a `kwk::constant` when the region has block levels that are all constants.

      `kwk::make_bundle` calls it once per leaf and gives the result to the
      [fiber](@ref kwk_dev_record_fiber) of the leaf. A constant origin is a template argument of
      the fiber, and any other origin is stored in it.

      @tparam Record the record \f$R\f$ of the region.
      @tparam J the index of the leaf in `kwk::leaves_t<Record>`.
      @param levels the block levels of the region.
      @param span the number of slots in the region, which the function reads only when the region
                  has no block level.
      @return the origin, in bytes from the start of the region.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp origin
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
      @brief Computes the byte step of a leaf from the first slot of a region to a slot

      Without a block level, \f$\mathrm{step}_J(k) = k \, \lvert V_J \rvert\f$, with
      \f$\lvert V_J \rvert\f$ the size of the leaf. With the levels \f$\ell_0, \ldots, \ell_T\f$,
      the function reads the levels \f$T\f$ down to
      \f$L_J = T - \min(\mathrm{depth}(R, J), T)\f$:

      \f[
        r_{T+1} = k, \quad q_L = \lfloor r_{L+1} / \ell_L \rfloor, \quad
        r_L = r_{L+1} \bmod \ell_L, \qquad
        \mathrm{step}_J(k) = \sum_{L = L_J}^{T} q_L \, u(R_L, L) + r_{L_J} \, \lvert V_J \rvert
      \f]

      with \f$R_L\f$ the type `descent_at<R, J, L, T>::type`.

      The read of an element adds the [byte step](@ref kwk_dev_record_trivialization) of each leaf
      to the origin of the leaf, which gives the address of its value. `region_t::step` calls the
      function with the levels of the region and the slot of the element, and `projected_stride`
      calls it on each step of a stride.

      @tparam Record the record \f$R\f$ of the region.
      @tparam J the index of the leaf in `kwk::leaves_t<Record>`.
      @param levels the block levels of the region.
      @param slot the slot \f$k\f$, in elements from the first slot of the region.
      @return the byte step of the leaf.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp step_slot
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
      @brief Computes the slot whose first leaf is at a given byte offset from the start of a region

      Without a block level, the slot is \f$\lfloor b / \lvert V_0 \rvert \rfloor\f$ for the byte
      count \f$b\f$. With the levels \f$\ell_0, \ldots, \ell_T\f$, and \f$R_L\f$ and \f$L_0\f$ as
      in `step` for the leaf 0:

      \f[
        b_{T+1} = b, \quad q_L = \lfloor b_{L+1} / u(R_L, L) \rfloor, \quad
        b_L = b_{L+1} \bmod u(R_L, L), \qquad
        \mathrm{slot} = \sum_{L = L_0}^{T} q_L \, \ell_L
                      + \lfloor b_{L_0} / \lvert V_0 \rvert \rfloor
      \f]

      The slot of \f$b = \mathrm{step}_0(k)\f$ is \f$k\f$, as \f$q_L\f$ is then the number of
      blocks of level \f$L\f$ before the slot \f$k\f$.

      The builder function `first_slot` calls it on the first leaf's origin in a collection of
      records, to find the slot of the region where the collection starts. A view with
      `kwk::offset` over a region that is not linear counts its byte steps from that slot.

      @tparam Record the record \f$R\f$ of the region.
      @param levels the block levels of the region.
      @param bytes the byte count \f$b\f$, a byte step of the leaf 0.
      @return the slot.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp slot_at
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
      @brief Computes the byte step of a leaf to a position, as the sum of the byte steps of its
             coordinates

      The function computes \f$\sum_i p_i \, \mathrm{step}_J(s_i)\f$ in `std::size_t`, modulo
      \f$2^w\f$ for a `std::size_t` of \f$w\f$ bits, so a negative coordinate steps backward. With
      \f$k_0\f$ the slot where a view starts, the sum is
      \f$\mathrm{step}_J(k_0 + \sum_i p_i s_i) - \mathrm{step}_J(k_0)\f$ when no step \f$s_i\f$ is
      negative and `keeps_levels` is true at \f$k_0\f$.

      In a region that is not linear, the byte step of a leaf is not proportional to the slot. For
      such a region, the read of an element passes the element's coordinates and the collection's
      stride to `region_t::step`, which calls this function. When a finder or a curve computes the
      slot, the read passes that slot to `region_t::step` instead.

      @tparam Record the record of the region.
      @tparam J the index of the leaf in `kwk::leaves_t<Record>`.
      @param levels the block levels of the region.
      @param position the coordinates \f$p_i\f$ of an element, counted from 0.
      @param stride the step \f$s_i\f$ of each axis, in elements.
      @return the byte step of the leaf.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp step_position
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
      @brief Computes the field view stride of one leaf in a collection of records

      Each step is \f$\lfloor \mathrm{step}_J(s_i) / \lvert V_J \rvert \rfloor\f$, with \f$s_i\f$
      the step of the collection and \f$\lvert V_J \rvert\f$ the size of the leaf. The size of the
      leaf must divide the byte step of every axis whose extent is not 1. Over static types, a
      `static_assert` tests this condition, and a `KIWAKU_ASSUME` asserts it otherwise. An axis of
      extent 1 has the single coordinate 0, so the rounding of its step changes no address. An
      empty shape has no position to place, so its stride is the canonical stride of the shape
      under `order`. The function uses `order` in this case alone.

      The stride is fully static over a static shape, static strides and static block levels.

      A [field view](@ref kwk_dev_record_field) is a scalar collection that reads the values of one
      leaf in the memory of a collection of records. `kwk::get<I>` gives the result as
      `kwk::of_stride` to the builder of a field view.

      @tparam Record the record of the collection.
      @tparam J the index of the leaf in `kwk::leaves_t<Record>`.
      @tparam Order the storage order of the view.
      @param levels the block levels of the region.
      @param shp the shape of the collection.
      @param parent_stride the stride of the collection.
      @param order the storage order of the view.
      @return the stride, in elements of the leaf, nested like the shape.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp projected_stride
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
      @brief Computes the byte size of a region of records

      The result is:
        - 0 when \f$W = 0\f$.
        - \f$\mathrm{ap}(R, n_R, W)\f$ without a block level.
        - \f$\rho(R, W, T) = \lceil W / \ell_T \rceil \, u(R, T)\f$ with the levels
          \f$\ell_0, \ldots, \ell_T\f$. The factor \f$\lceil W / \ell_T \rceil\f$ is the number of
          outermost blocks that cover the \f$W\f$ slots, the last one counted whole.

      `kwk::region_bytes` calls it with the levels that `make_levels` computes and with the
      [cosize](@ref kwk_dev_layout_measures) of the stride over the shape. A table of records
      allocates that number of bytes.

      @tparam Record the record \f$R\f$ of the region.
      @param levels the block levels of the region.
      @param span the slot count \f$W\f$ of the region.
      @return the number of bytes, 0 when `span` is 0.

      ## Example:
      @snippet{trimleft} doc/developer/trivialization_internals.cpp region_bytes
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
