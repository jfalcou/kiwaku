//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/detail.hpp>
#include <kiwaku/concepts/layout.hpp>
#include <kiwaku/concepts/fully.hpp>
#include <kiwaku/traits/product_type.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    // Whether `Shape` is a STATICALLY nested shape : nested, with all-static extents in its
    // innermost group. A pure shape classification : it no longer gates any readout branch.
    template<kwk::concepts::shape Shape>
    inline constexpr bool shape_is_static_nested_v = []()
    {
      constexpr std::size_t S = kumi::size_v<Shape>;
      if constexpr(S == 0) return false;
      else
      {
        using last = std::remove_cvref_t<kumi::result::back_t<Shape>>;
        if constexpr(kumi::concepts::product_type<last>) return kwk::concepts::fully_static<last>;
        else return false;
      }
    }();

    // Whether a shape's innermost group is itself a nested group : its last top-level extent is a
    // product, and that group's last extent is too (the constrained specialization keeps it total).
    template<typename Shape> inline constexpr bool innermost_nested_v = false;

    template<kwk::concepts::shape Shape>
    inline constexpr bool innermost_nested_v<Shape> = []()
    {
      constexpr std::size_t S = kumi::size_v<Shape>;
      if constexpr(S == 0) return false;
      else
      {
        using last = std::remove_cvref_t<kumi::result::back_t<Shape>>;
        if constexpr(kumi::concepts::product_type<last>)
          return kumi::concepts::product_type<std::remove_cvref_t<kumi::result::back_t<last>>>;
        else return false;
      }
    }();

    //================================================================================================================
    // The BLOCK-LEVEL sequence : the block sizes the interleaving's walk paces, innermost to
    // outermost, read at the walk site. A static extent reads its compile-time value, a dynamic
    // one its runtime size.
    //================================================================================================================

    // The number of block levels of a shape : a type fact (the level values are runtime). The
    // last mode's contribution, the coarser group modes' flat-extent counts, and the whole count
    // when the outermost mode is a flat extent (the parts, summed by `block_level_count`).
    template<typename Mode> constexpr std::size_t                node_count() noexcept;
    template<std::size_t I, typename Mode> constexpr std::size_t child_node_count() noexcept;
    template<typename Mode, std::size_t... I>
    constexpr std::size_t sum_child_nodes(std::index_sequence<I...>) noexcept
    {
      return (std::size_t {0} + ... + child_node_count<I, Mode>());
    }
    template<typename Mode> constexpr std::size_t node_count() noexcept
    {
      if constexpr(kumi::concepts::product_type<Mode>)
        return 1 + sum_child_nodes<Mode>(std::make_index_sequence<kumi::size_v<Mode>> {});
      else return 1;
    }
    template<std::size_t I, typename Mode> constexpr std::size_t child_node_count() noexcept
    {
      using C = std::remove_cvref_t<kumi::element_t<I, Mode>>;
      if constexpr(kumi::concepts::product_type<C>) return node_count<C>();
      else return 0;
    }
    template<std::size_t I, typename Shp> constexpr std::size_t coarser_count() noexcept
    {
      using M = std::remove_cvref_t<kumi::element_t<I, Shp>>;
      if constexpr(kumi::concepts::product_type<M>)
        return kumi::size_v<kumi::result::flatten_all_t<M>>;
      else return 0;
    }
    template<typename Shp, std::size_t... I>
    constexpr std::size_t sum_coarser(std::index_sequence<I...>) noexcept
    {
      return (std::size_t {0} + ... + coarser_count<I, Shp>());
    }

    /**
      @brief The number of block levels of a shape, a type fact (the level values are runtime)

      \f$B = \lvert \mathrm{levels}(\sigma) \rvert\f$. All flat, it is the flat-extent count.
    Nested, it is the last mode's group children's products (depth-first) plus its own product, the
    coarser group modes' flat-extent counts, and the whole count when the outermost mode is a flat
    extent.

      @tparam Shp the shape type.
    **/
    template<concepts::shape Shp> constexpr std::size_t block_level_count() noexcept
    {
      constexpr std::size_t S = kumi::size_v<Shp>;
      if constexpr(!is_nested_product_type_v<Shp>)
        return kumi::size_v<kumi::result::flatten_all_t<Shp>>;
      else
      {
        using last  = std::remove_cvref_t<kumi::element_t<S - 1, Shp>>;
        using outer = std::remove_cvref_t<kumi::element_t<0, Shp>>;
        return node_count<last>() + sum_coarser<Shp>(std::make_index_sequence<S - 1> {}) +
               (kumi::concepts::product_type<outer> ? std::size_t {0} : std::size_t {1});
      }
    }

    /**
      @ingroup kiwaku_developer_space
      @brief The shape's block-level sequence, innermost to outermost

      A block level \f$\lambda\f$ of a shape is the element count of one of its nested blocks.
      `kwk::aosoa` takes the innermost level \f$\lambda_0\f$ as the smallest block size, counted in
      positions. `make_level` reads the first levels for a
      [paced region](@ref kwk_dev_base_space_levels).

      The result has one element per level. The interleavings `kwk::soa` and `kwk::aosoa` read the
      level count from the result type.

      \f$\mathrm{levels}(\sigma) = \begin{cases} () & S = 0 \\ \mathrm{sp}(\vec{e}) & \text{no
      mode is a shape} \\ \mathrm{nodes}(m_{S-1}) \mathbin{+\!+} \bigoplus_{i < S-1, \, m_i
      \text{ a shape}} (\Pi_i \, \mathrm{sp}(\vec{e}_i)) \mathbin{+\!+} t & \text{otherwise}
      \end{cases}\f$

      where:
        - \f$m_0, \ldots, m_{S-1}\f$ are the \f$S\f$ modes of the shape \f$\sigma\f$. The modes
          are the top-level elements of \f$\sigma\f$, and each is an extent or a shape.
        - \f$\vec{e}\f$ is the sequence of the flat extents, first to last.
        - \f$C\f$ is the shape's element count.
        - \f$\mathrm{sp}(x_1, \ldots, x_M) = (x_M, x_{M-1} x_M, \ldots, x_1 \cdots x_M)\f$ is the
          sequence of the suffix products, last first.
        - \f$\vec{e}_i\f$ is the sequence of the flat extents in mode \f$m_i\f$.
        - \f$\Pi_i \, \mathrm{sp}(\vec{e}_i)\f$ multiplies each term of \f$\mathrm{sp}(\vec{e}_i)\f$
          by \f$\Pi_i\f$.
        - \f$\Pi_i = \prod_{k > i} v(m_k)\f$ is the product of the modes after \f$m_i\f$, with
          \f$v(m)\f$ the product of the flat extents in mode \f$m\f$.
        - \f$\mathrm{nodes}(m) = \bigoplus_{c} \mathrm{nodes}(c) \mathbin{+\!+} (v(m))\f$ gives the
          product of each shape nested in \f$m\f$, depth-first, then the product of \f$m\f$ itself.
          In \f$\bigoplus_{c}\f$, \f$c\f$ runs over the extents of \f$m\f$ that are shapes. A last
          mode that is not a shape gives its own value.
        - \f$t = (C)\f$ when \f$m_0\f$ is an extent, and \f$t = ()\f$ when it is a shape.
        - \f$\mathbin{+\!+}\f$ and \f$\bigoplus\f$ concatenate sequences.
        - \f$\bigoplus_{i < S-1}\f$ runs from mode \f$S - 2\f$ down to mode 0.

      The extents nested in the last mode give no level, unless they are shapes.

      @param shp the shape value.
      @return the block-level sequence, innermost to outermost.

      ## Example:
      @snippet{trimleft} doc/developer/region_internals.cpp block_levels
    **/
    template<concepts::shape Shp> constexpr auto block_levels(Shp const& shp) noexcept
    {
      constexpr std::size_t S = kumi::size_v<Shp>;
      if constexpr(S == 0) return kumi::tuple<> {};
      else
      {
        using outer_t              = std::remove_cvref_t<kumi::element_t<0, Shp>>;
        // The number of block levels, a type fact (the level values are runtime).
        constexpr std::size_t B    = block_level_count<Shp>();

        // The flat leaves of `m` read into `*p` and on, slowest to fastest (a product's leaves
        // are its children's, in order).
        auto                  fill = [](auto&& self, auto const& m, std::size_t*& p) -> void
        {
          using T = std::remove_cvref_t<decltype(m)>;
          if constexpr(kumi::concepts::product_type<T>)
            [ & ]<std::size_t... I>(std::index_sequence<I...>)
            { ((self(self, get<I>(m), p)), ...); }(std::make_index_sequence<kumi::size_v<T>> {});
          else *p++ = static_cast<std::size_t>(m);
        };

        // The product of `m`'s flat leaves.
        auto value_of = [](auto&& self, auto const& m) -> std::size_t
        {
          using T = std::remove_cvref_t<decltype(m)>;
          if constexpr(kumi::concepts::product_type<T>)
          {
            std::size_t p = 1;
            [ & ]<std::size_t... I>(std::index_sequence<I...>)
            {
              ((void)(p *= self(self, get<I>(m))), ...);
            }(std::make_index_sequence<kumi::size_v<T>> {});
            return p;
          }
          else return static_cast<std::size_t>(m);
        };

        constexpr std::size_t MFL = kumi::size_v<kumi::result::flatten_all_t<Shp>>;
        std::size_t           lv[ B ];
        std::size_t           n = 0;
        if constexpr(!is_nested_product_type_v<Shp>)
        {
          // Every flat extent is a level : the suffix products, fastest first.
          std::size_t  e[ MFL ];
          std::size_t* p = e;
          fill(fill, shp, p);
          std::size_t s = 1;
          for(std::size_t i = MFL; i > 0; --i) lv[ MFL - i ] = s *= e[ i - 1 ];
          n = MFL;
        }
        else
        {
          // The last mode's node walk : the nested group children's products, depth-first,
          // then the mode's own product (a flat last mode, its own value).
          auto walk = [ & ](auto&& self, auto const& m) -> void
          {
            using T = std::remove_cvref_t<decltype(m)>;
            if constexpr(kumi::concepts::product_type<T>)
            {
              [ & ]<std::size_t... I>(std::index_sequence<I...>)
              {
                ((
                     [](auto&& self_, auto const& c)
                     {
                       using C = std::remove_cvref_t<decltype(c)>;
                       if constexpr(kumi::concepts::product_type<C>) self_(self_, c);
                     }(self, get<I>(m))),
                 ...);
              }(std::make_index_sequence<kumi::size_v<T>> {});
              lv[ n++ ] = value_of(value_of, m);
            }
            else lv[ n++ ] = static_cast<std::size_t>(m);
          };
          walk(walk, get<S - 1>(shp));
          // The coarser modes : a group mode's flat-extent suffix products, scaled by the
          // product of all finer modes (maintained as the walk proceeds outerward).
          std::size_t finer = value_of(value_of, get<S - 1>(shp));
          [ & ]<std::size_t... I>(std::index_sequence<I...>)
          {
            ((
                 [ & ]
                 {
                   constexpr std::size_t i = S - 2 - I;
                   using mode_t            = std::remove_cvref_t<kumi::element_t<i, Shp>>;
                   if constexpr(kumi::concepts::product_type<mode_t>)
                   {
                     constexpr std::size_t K = kumi::size_v<kumi::result::flatten_all_t<mode_t>>;
                     std::size_t           e[ K ];
                     std::size_t*          p = e;
                     fill(fill, get<i>(shp), p);
                     std::size_t s = finer;
                     for(std::size_t j = K; j > 0; --j) s = lv[ n++ ] = e[ j - 1 ] * s;
                     finer = s;
                   }
                   else finer *= static_cast<std::size_t>(get<i>(shp));
                 }()),
             ...);
          }(std::make_index_sequence<S - 1> {});
          // The whole count, when the outermost mode is a flat extent.
          if constexpr(!kumi::concepts::product_type<outer_t>)
            lv[ n++ ] = static_cast<std::size_t>(shp.size());
        }

        return [ & ]<std::size_t... I>(std::index_sequence<I...>)
        { return kumi::tuple {lv[ I ]...}; }(std::make_index_sequence<B> {});
      }
    }

    /**
      @brief The block-level sequence type of a shape

      \f$B = \lvert \mathrm{levels}(\sigma) \rvert\f$ : the sequence size is the shape's block-level
    count.

      @tparam Shp the shape type.
    **/
    template<concepts::shape Shp>
    using block_levels_t = std::remove_cvref_t<decltype(block_levels(std::declval<Shp const&>()))>;

  }

  //==================================================================================================================
  /**
    @ingroup traits
    @brief Whether a shape is a static nested reading

    A nested shape whose innermost group has all-static extents.

    ## Example:
    @include doc/traits.cpp
  **/
  //==================================================================================================================
  template<typename T> inline constexpr bool is_static_nested_v = false;

  template<kwk::concepts::shape Shape>
  inline constexpr bool is_static_nested_v<Shape> = kwk::__::shape_is_static_nested_v<Shape>;
}
