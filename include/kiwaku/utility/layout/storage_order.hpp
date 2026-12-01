//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/detail/abi.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/detail/self_property.hpp>

#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    //================================================================================================================
    // The SPLICE RULE : where the record axis splices into the ordered spatial axes — first (SoA),
    // penultimate (AoSoA), or last (AoS). A type parameter of the option, not of the descriptor.
    //================================================================================================================
    struct splice_first
    {
    };
    struct splice_penultimate
    {
    };
    struct splice_last
    {
    };
  } // namespace __

  //====================================================================================================================
  /**
    @class storage_order_descriptor
    @ingroup layout-utility
    @brief Compile-time structural storage order : a function pointer to a dimension-mapping rule
  **/
  //====================================================================================================================
  struct storage_order_descriptor
  {
    using generator_t                    = int (*)(int, int);
    generator_t generator                = nullptr;

    consteval storage_order_descriptor() = default;

    //================================================================================================================
    /**
      @brief Construct a storage order from a stateless lambda.
      @param f A stateless function taking (index, ndim) and returning the dimension mapping.
    **/
    //================================================================================================================
    template<typename Func>
      requires(std::is_empty_v<Func>)
    consteval storage_order_descriptor(Func f)
        : generator(static_cast<generator_t>(f))
    {
    }

    //================================================================================================================
    /**
      @brief Functional interface : the dimension mapping for index `i` in `ndim` dimensions.
      @param i    Dimension index
      @param ndim Number of dimensions
      @return The dimension index where to find the actual size.
    **/
    //================================================================================================================
    constexpr int  operator()(int i, int ndim) const { return generator(i, ndim); }

    constexpr bool operator==(storage_order_descriptor const&) const noexcept = default;
  };

  // Shared canonical descriptors : the presets and the printer derive from these same constants —
  // two behaviourally-identical lambdas would not compare pointer-equal.
  inline constexpr storage_order_descriptor __row_major_desc    = [](int i, int) { return i; };
  inline constexpr storage_order_descriptor __column_major_desc = [](int i, int n)
  { return n - 1 - i; };

  //====================================================================================================================
  /**
    @class storage_order_option
    @ingroup layout-utility
    @brief Compile-time storage order option

    An empty (EBO-able) option : threading the order costs zero bytes.

    @tparam O the storage order descriptor carried by the option.
    @tparam Rule the record axis' splice position among the spatial axes.

    ## Example:
    @include doc/layout.cpp
  **/
  //====================================================================================================================
  template<storage_order_descriptor O, typename Rule = __::splice_first>
  struct storage_order_option
      : __::self_property<storage_order_option<O, Rule>, __::storage_order_id>
  {
    //================================================================================================================
    /**
      @brief The storage order descriptor carried by the option

      Not named `order` : that name belongs to the `order()` member below (the `kind()` /
      `shape()` idiom).
    **/
    //================================================================================================================
    static constexpr storage_order_descriptor desc = O;

    consteval operator storage_order_descriptor() const { return O; }

    consteval storage_order_option() {}

    consteval storage_order_option(auto) {}

    //================================================================================================================
    /**
      @brief Exposes the storage order as its own property

      The self-describing option : a collection reads the order uniformly through `order()`.

      @tparam Self the option's own type (value, lvalue or rvalue reference).
      @param self the option to expose.
      @return the option itself, forwarded with the value category of `self`.
    **/
    //================================================================================================================
    template<typename Self>
    [[nodiscard]] KWK_ABI constexpr decltype(auto) order(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, storage_order_option>;
      return std::forward_like<Self>(static_cast<self_t&>(self));
    }

    template<storage_order_descriptor P, typename R>
    constexpr bool operator==(storage_order_option<P, R> const&) const noexcept
    {
      return O == P && std::is_same_v<Rule, R>;
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         storage_order_option const&) noexcept
    {
      if constexpr(O == __row_major_desc)
      {
        if constexpr(std::is_same_v<Rule, __::splice_first>)
          return os << "Storage Order : Row Major";
        else if constexpr(std::is_same_v<Rule, __::splice_penultimate>)
          return os << "Storage Order : AoSoA";
        else return os << "Storage Order : Custom";
      }
      else if constexpr(O == __column_major_desc)
      {
        if constexpr(std::is_same_v<Rule, __::splice_last>)
          return os << "Storage Order : Column Major";
        else return os << "Storage Order : Custom";
      }
      else return os << "Storage Order : Custom";
    }
  };

  template<typename SO> storage_order_option(SO) -> storage_order_option<SO {}>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Row-major storage order : the last dimension is the fastest (stride 1)
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__row_major_desc, __::splice_first>   row_major_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Column-major storage order : the first dimension is the fastest (stride 1)
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__column_major_desc, __::splice_last> column_major_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief SoA (structure-of-arrays) storage order : each flattened leaf is a contiguous fiber.

    The canonical default : splices the record axis first (the row-major descriptor).
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__row_major_desc, __::splice_first>   soa_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief AoS (array-of-structures) storage order : product records are interleaved.

    Splices the record axis last (the column-major descriptor), transposing the leaves fast.
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__column_major_desc, __::splice_last> aos_order {};

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief AoSoA (array-of-structures-of-arrays) storage order : the field run is grouped into
    blocks over the last spatial axis

    The descriptor is shared with `soa_order` : the splice rule is what differs.
  **/
  //====================================================================================================================
  inline constexpr storage_order_option<__row_major_desc, __::splice_penultimate> aosoa_order {};

  namespace __
  {
    // The storage-order types behind the public constants (a constexpr namespace-scope variable is
    // const-qualified, so the cv is stripped).
    using soa_order_t   = std::remove_cv_t<decltype(kwk::soa_order)>;
    using aos_order_t   = std::remove_cv_t<decltype(kwk::aos_order)>;
    using aosoa_order_t = std::remove_cv_t<decltype(kwk::aosoa_order)>;
  }
}
