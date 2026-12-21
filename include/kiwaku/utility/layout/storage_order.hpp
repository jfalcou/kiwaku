//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/layout.hpp>
#include <kiwaku/detail/abi.hpp>
#include <kiwaku/detail/identifiers.hpp>
#include <kiwaku/detail/self_property.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/traits/shape.hpp>

#include <kumi/kumi.hpp>

#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    /**
      @brief The block length `W` an interleaving groups over, read from the shape value

      \f$W = \begin{cases} 1 & \mathrm{walk} = 0 \\ C & \mathrm{walk} = B \\ \ell_1 &
    \text{otherwise}
    \end{cases}\f$

      with \f$B\f$ the block-level count, \f$C\f$ the count and \f$\ell_1\f$ the innermost block
    level.
    **/
    template<typename Inter, concepts::shape Shp>
    constexpr std::size_t block_length(Inter, Shp const& shp) noexcept
    {
      constexpr std::size_t B = kumi::size_v<block_levels_t<Shp>>;
      // `if constexpr` : the walk count and the block-level count are compile-time facts, and
      // the discarded branches must not instantiate (a 0-D shape has no block levels to read).
      if constexpr(Inter::template walk<Shp> == 0) return std::size_t {1};
      else if constexpr(Inter::template walk<Shp> == B) return static_cast<std::size_t>(shp.size());
      else return static_cast<std::size_t>(kumi::get<0>(block_levels(shp)));
    }

  } // namespace __

  //================================================================================================================
  // The INTERLEAVING types : the fiber order of a product arrangement — how the record's leaves
  // are grouped over the space's extents. Each carries one fact : the block levels its walk paces.
  //================================================================================================================

  struct aos
  {
    static constexpr auto label() noexcept { return kwk::str {"AoS"}; }

    /**
      @brief The block levels the record run paces

      \f$\mathrm{walk} = 0, \qquad W = 1\f$: the record groups over no extent.
    **/
    template<concepts::shape Shp> static constexpr std::size_t walk = std::size_t {0};

    template<concepts::shape Shp> static constexpr std::size_t operator()(Shp const& shp) noexcept
    {
      return __::block_length(aos {}, shp);
    }
  };

  // Structure-of-arrays : the record groups over the whole domain (W = size()). Each flattened
  // leaf is a contiguous fiber over the entire space.
  struct soa
  {
    static constexpr auto label() noexcept { return kwk::str {"SoA"}; }

    /**
      @brief The block levels the flat walk paces

      \f$\mathrm{walk} = B, \qquad W = C\f$: the record groups over the whole domain.
    **/
    template<concepts::shape Shp>
    static constexpr std::size_t walk = kumi::size_v<__::block_levels_t<Shp>>;

    template<concepts::shape Shp> static constexpr std::size_t operator()(Shp const& shp) noexcept
    {
      return __::block_length(soa {}, shp);
    }
  };

  // Array-of-structures-of-arrays : the record groups over the shape's innermost block level
  // (W = the first block level). The field run is grouped into blocks over the last spatial axis,
  // or over the next ones when the stride leaves it no block of its own.
  struct aosoa
  {
    static constexpr auto label() noexcept { return kwk::str {"AoSoA"}; }

    /**
      @brief The block levels the blocked walk paces

      \f$\mathrm{walk} = \min (1, B), \qquad W = \ell_1\f$: the record groups over the shape's
      innermost block level (0 for an empty shape).
    **/
    template<concepts::shape Shp>
    static constexpr std::size_t walk =
        (kumi::size_v<__::block_levels_t<Shp>> >= 1) ? std::size_t {1} : std::size_t {0};

    template<concepts::shape Shp> static constexpr std::size_t operator()(Shp const& shp) noexcept
    {
      return __::block_length(aosoa {}, shp);
    }
  };

  namespace __
  {
    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief The axis mapping of a row-major storage order, under which the axis `p` has the
             rank `p` in memory

      `kwk::storage_order_option` takes an [axis mapping](@ref kwk_dev_layout_order) as its first
      template argument. An axis mapping is an empty callable type that returns the axis of a
      [rank in memory](@ref kwk_dev_layout_order). To compute the step of an axis,
      `kwk::to_stride` multiplies the extents of the axes ranked after it. Under the row-major
      mapping, these axes are the axes after it in the shape, and the step of the final axis is 1.

      `kwk::order::row_major`, `kwk::order::soa`, and `kwk::order::aosoa` use the mapping.
      `kwk::to_stride` and an option's member `label()` compare their mapping type with the class.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp row_major_mapping
    **/
    //==================================================================================================================
    struct row_major_mapping
    {
      static constexpr int operator()(int i, int) noexcept { return i; }
      constexpr bool       operator==(row_major_mapping const&) const noexcept = default;
    };

    //==================================================================================================================
    /**
      @ingroup kiwaku_developer_layout
      @brief The axis mapping of a column-major storage order, under which the axis `n - 1 - p`
             of a shape with `n` flat axes has the rank `p` in memory

      `kwk::storage_order_option` takes an [axis mapping](@ref kwk_dev_layout_order) as its first
      template argument. An axis mapping is an empty callable type that returns the axis of a
      [rank in memory](@ref kwk_dev_layout_order). To compute the step of an axis,
      `kwk::to_stride` multiplies the extents of the axes ranked after it. Under the column-major
      mapping, these axes are the axes before it in the shape, and the step of axis 0 is 1.

      `kwk::order::column_major` and `kwk::order::aos` use the mapping. `kwk::to_stride` and an
      option's member `label()` compare their mapping type with the class.

      ## Example:
      @snippet{trimleft} doc/developer/layout_internals.cpp column_major_mapping
    **/
    //==================================================================================================================
    struct column_major_mapping
    {
      static constexpr int operator()(int i, int n) noexcept { return n - 1 - i; }
      constexpr bool       operator==(column_major_mapping const&) const noexcept = default;
    };
  }

  //====================================================================================================================
  /**
    @class storage_order_option
    @ingroup layout-utility
    @brief Storage order of a collection, defined by an axis mapping and an interleaving

    The class is empty. The static member `desc` is an object of `O`, and the alias
    `interleaving` names `Interleaving`. Two options compare equal when they have the same `O`
    and the same `Interleaving`. `label()` returns `"Row Major"`, `"Column Major"`, or `"Custom"`
    depending on the type `O`, and `operator<<` writes `Storage Order : `, this label, and the
    interleaving label.

    @tparam O the [axis mapping](@ref kwk_dev_layout_order). It is an empty callable type, and
              `O {}(p, n)` returns the axis of rank `p` among `n` flat axes.
    @tparam Interleaving the grouping of the record fields in the region: `kwk::soa` (the
                         default), `kwk::aos`, or `kwk::aosoa`.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  template<typename O, typename Interleaving>
  struct storage_order_option
      : __::self_property<storage_order_option<O, Interleaving>, __::storage_order_id>
  {
    //================================================================================================================
    /**
      @brief Object of `O` that is the option's axis mapping
    **/
    //================================================================================================================
    static constexpr O desc {};

    // The interleaving the option paces the record under : the descriptor paces the spatial axes,
    // the interleaving the record.
    using interleaving = Interleaving;

    constexpr storage_order_option() {}

    constexpr storage_order_option(auto) {}

    //================================================================================================================
    /**
      @brief Returns the option itself, which gives a collection its member `order()`

      @tparam Self the option's own type (value, lvalue or rvalue reference).
      @param self the option to expose.
      @return the option itself, forwarded with the value category of `self`.
    **/
    //================================================================================================================
    template<typename Self>
    [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) order(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, storage_order_option>;
      return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
    }

    template<typename P, typename I>
    constexpr bool operator==(storage_order_option<P, I> const&) const noexcept
    {
      return std::is_same_v<O, P> && std::is_same_v<Interleaving, I>;
    }

    // The base label is a fact of the descriptor (the spatial mapping) : the canonical
    // permutations name themselves, an arbitrary generator does not.
    static constexpr auto label() noexcept
    {
      if constexpr(std::is_same_v<O, __::row_major_mapping>) return kwk::str {"Row Major"};
      else if constexpr(std::is_same_v<O, __::column_major_mapping>)
        return kwk::str {"Column Major"};
      else return kwk::str {"Custom"};
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         storage_order_option const&) noexcept
    {
      // The interleaving's display : its own label when it names one, its type name otherwise
      // (the kumi typer fallback) — a display-only vocabulary, no behaviour.
      if constexpr(requires { Interleaving::label(); })
        return os << "Storage Order : " << label() << ' ' << Interleaving::label();
      else return os << "Storage Order : " << label() << ' ' << kumi::typer<Interleaving>();
    }
  };

  template<typename SO> storage_order_option(SO) -> storage_order_option<SO>;

  //==================================================================================================================
  // The storage-order PRESETS : the canonical arrangements as `kwk::order` constants.
  // `row_major` == `soa`, `column_major` == `aos`, `aosoa` the blocked arrangement.
  //==================================================================================================================
  namespace order
  {
    //================================================================================================================
    /**
      @ingroup layout-utility
      @brief Row-major storage order : the last dimension is the fastest (stride 1)

      The canonical default : the record groups over the whole domain (the SoA interleaving).
    **/
    //================================================================================================================
    inline constexpr storage_order_option<__::row_major_mapping, soa>    row_major {};

    //================================================================================================================
    /**
      @ingroup layout-utility
      @brief Column-major storage order : the first dimension is the fastest (stride 1)

      The record groups over no extent (the AoS interleaving).
    **/
    //================================================================================================================
    inline constexpr storage_order_option<__::column_major_mapping, aos> column_major {};

    //================================================================================================================
    /**
      @ingroup layout-utility
      @brief SoA (structure-of-arrays) storage order : each flattened leaf is a contiguous fiber.

      The canonical default : the record groups over the whole domain (the row-major descriptor).
    **/
    //================================================================================================================
    inline constexpr storage_order_option<__::row_major_mapping, soa>    soa {row_major};

    //================================================================================================================
    /**
      @ingroup layout-utility
      @brief AoS (array-of-structures) storage order : product records are interleaved.

      The record groups over no extent (the column-major descriptor). Each record has the layout of
      a C++ structure with the same fields in the same order, its nested records and their padding
      included.

      A view of an array of records requires the size of the record to be the size of this layout.
    **/
    //================================================================================================================
    inline constexpr storage_order_option<__::column_major_mapping, aos> aos {column_major};

    //================================================================================================================
    /**
      @ingroup layout-utility
      @brief AoSoA (array-of-structures-of-arrays) storage order : the field run is grouped into
      blocks over the last spatial axis
    **/
    //================================================================================================================
    inline constexpr storage_order_option<__::row_major_mapping, aosoa>  aosoa {};
  } // namespace order

  namespace __
  {
    // The storage-order types behind the public constants (a constexpr namespace-scope variable is
    // const-qualified, so the cv is stripped).
    using soa_order_t   = std::remove_cv_t<decltype(kwk::order::soa)>;
    using aos_order_t   = std::remove_cv_t<decltype(kwk::order::aos)>;
    using aosoa_order_t = std::remove_cv_t<decltype(kwk::order::aosoa)>;
  }
}
