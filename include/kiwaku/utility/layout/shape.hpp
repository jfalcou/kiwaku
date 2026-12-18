//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/slicer.hpp>
#include <kiwaku/detail/identifiers.hpp>
#include <kiwaku/detail/type_traits.hpp>
#include <kiwaku/traits/dimension.hpp>
#include <kiwaku/traits/shape.hpp>
#include <kiwaku/utility/layout/detail/compare.hpp>

#include <kumi/kumi.hpp>

namespace kwk
{
  namespace __
  {
    // Stores the indexes of the non-trivial (non-1) dimensions, to be used as an index map.
    consteval auto squeeze_dimensions(concepts::extent auto... Dims)
    {
      struct
      {
        std::size_t data[ sizeof...(Dims) ], count = {};
      } d {};

      [ & ]<std::size_t... I>(std::index_sequence<I...>)
      {
        ((void)((Dims != 1) ? (d.data[ d.count++ ] = I) : 0), ...);
      }(std::make_index_sequence<sizeof...(Dims)> {});
      return d;
    }

    // Whether a static extent is non-negative and fits the size type, a dynamic or a nested one
    // being checked apart.
    template<auto Dim> consteval bool valid_extent()
    {
      if constexpr(requires { std::in_range<kwk::config::size_type>(Dim + 0); })
        return Dim + 0 >= 0 && std::in_range<kwk::config::size_type>(Dim + 0);
      else return true;
    }
  }

  namespace __
  {
    //====================================================================================================================
    /**
      @class shape_t
      @ingroup layout-utility
      @brief Shape of a multi-dimensional container

      `shape {2_c, 3}` (one dynamic dim) and `shape {2_c, 3_c}` (all static) are not the same.

      @tparam Dims Constant template parameters defining the structure of the shape, including
                   the number of dimensions and which dimensions are static vs dynamic.
    **/
    //====================================================================================================================
    template<concepts::deep_extent auto... Dims>
    struct KIWAKU_STRUCT_ABI shape_t
        : __::self_property<shape_t<Dims...>, __::shape_id>
        , __::as_sequence_t<Dims...>
    {
      using size_type  = kwk::config::size_type;
      using shape_type = shape_t;

      static_assert((... && __::valid_extent<Dims>()),
                    "[KIWAKU] - an extent is negative or out of the range of the size type");

      //================================================================================================================
      /**
        @brief Internal type for efficient storage of hybrid static/dynamic dimensions
      **/
      //================================================================================================================
      using storage_type = __::as_sequence_t<Dims...>;

      // A shape is a property over itself : `shape()` exposes its own value — the cast runs here,
      // so it can reach shape_t through the enclosing layout's private bases.
      template<typename Self>
      [[nodiscard]] KIWAKU_ABI constexpr decltype(auto) shape(this Self&& self) noexcept
      {
        using self_t = __::copy_cvref_t<Self, shape_t>;
        return kwk::__::forward_like<Self>(static_cast<self_t&>(self));
      }

      //================================================================================================================
      /**
        @brief Number of dimensions in this shape
      **/
      //================================================================================================================
      static constexpr size_type ndim = sizeof...(Dims);

      //================================================================================================================
      /**
        @brief Number of dimensions in the shape once flattened
      **/
      //================================================================================================================
      static constexpr size_type flat_ndim =
          kumi::size_v<kumi::result::flatten_all_t<storage_type>>;

      //================================================================================================================
      /**
        @brief Total number of elements the current shape represents

        @return the product of all extents, flattened over the nesting.
      **/
      //================================================================================================================
      constexpr size_type size() const noexcept
      {
        // Read the dimension values directly (no bit-cast) : a fully-static shape may fold to a
        // single empty EBO byte, not bit-cast-able to a same-rank flat tuple.
        return static_cast<size_type>(kumi::prod(
            kumi::flatten_all(*this, [](auto const& e) { return static_cast<size_type>(e); }),
            size_type {1}));
      }

      //================================================================================================================
      /**
        @brief Default constructor
      **/
      //================================================================================================================
      constexpr shape_t()
          : storage_type()
      {
      }

      //================================================================================================================
      /**
        @brief Constructor from dimension sizes

        Does not participate in overload resolution if the sizes do not match the expected
        structure of the shape (static dimensions must match their compile-time values).

        The behavior is undefined if a dynamic dimension size is negative or out of the range of
        `kwk::config::size_type`.

        @param s Dimension sizes, which quantity must match ndim.
      **/
      //================================================================================================================
      template<concepts::deep_extent... S>
        requires(sizeof...(S) == ndim) &&
                (!std::same_as<kumi::tuple<S...>, kumi::tuple<shape_t>>) &&
                (storage_type::template follow_mapping<kumi::tuple<S...>>())
      constexpr shape_t(S... s)
          : storage_type {s...}
      {
        check_extents();
      }

      //================================================================================================================
      /**
        @brief Constructor from partial dimension sizes

        With fewer sizes than `ndim`, the missing trailing dimensions are filled with zeros. The
        behavior is undefined if a dynamic dimension size is negative or out of the range of
        `kwk::config::size_type`.

        @param s Dimension sizes, which quantity must be less than ndim.
      **/
      //================================================================================================================
      template<concepts::deep_extent... S>
        requires(sizeof...(S) < ndim)
      constexpr shape_t(S... s)
          : storage_type {[ & ]<std::size_t... I>(std::index_sequence<I...>)
                          {
                            return storage_type {s..., kumi::index<I * 0>...};
                          }(std::make_index_sequence<ndim - sizeof...(S)> {})}
      {
        check_extents();
      }

      //================================================================================================================
      /**
        @brief Assignment operator

        @tparam D the (non-type) extent values of the assigned shape.
        @param other the shape to assign from.
        @return a reference to this shape.
      **/
      //================================================================================================================
      template<concepts::extent auto... D>
      constexpr shape_t& operator=(shape_t<D...> const& other) & noexcept
      {
        this->self() = other.self();
        return *this;
      }

      //================================================================================================================
      /**
        @brief Equality comparison operator
      **/
      //================================================================================================================
      template<auto... D>
      friend constexpr bool operator==(shape_t const& a, shape_t<D...> const& b) noexcept
      {
        return kwk::__::products_equal(a, b);
      }

      constexpr storage_type const& self() const { return static_cast<storage_type const&>(*this); }

      constexpr storage_type&       self() { return static_cast<storage_type&>(*this); }

      template<std::size_t I> KIWAKU_ABI friend constexpr decltype(auto) get(shape_t const& s)
      {
        if constexpr(I >= shape_t::ndim) return fixed<1>;
        else return get<I>(s.self());
      }

      template<std::size_t I> KIWAKU_ABI friend constexpr decltype(auto) get(shape_t& s)
      {
        if constexpr(I >= shape_t::ndim) return fixed<1>;
        else return get<I>(s.self());
      }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           shape_t const& s) noexcept
      {
        os << "(";
        kumi::for_each([ & ](auto e) { os << " " << e; }, s);
        return os << " )";
      }

    private:
      constexpr void check_extents() const
      {
        kumi::for_each(
            []([[maybe_unused]] auto const& e)
            {
              if constexpr(std::same_as<std::remove_cvref_t<decltype(e)>, size_type> &&
                           std::is_signed_v<size_type>)
                KIWAKU_ASSUME(e >= 0, "[KIWAKU] - an extent is negative");
            },
            self());
      }
    };

    //====================================================================================================================
    /**
      @ingroup layout-utility
      @brief Deduction guide

      Constructs a `shape_t` from a list of dimension sizes, capturing each as static (a
      compile-time constant) or dynamic (the `kwk::_` wildcard).
    **/
    //====================================================================================================================
#if defined(SPY_COMPILER_IS_GCC) || defined(SPY_COMPILER_IS_MINGW32) ||                            \
    defined(SPY_COMPILER_IS_MINGW64)
    template<concepts::deep_extent... S>
    shape_t(S&&...) -> shape_t<as_dimension_v<std::unwrap_ref_decay_t<S>>...>;
#else
    template<concepts::deep_extent S0, concepts::deep_extent... S>
    shape_t(S0&&, S&&...) -> shape_t<as_dimension_v<std::unwrap_ref_decay_t<S0>>,
                                     as_dimension_v<std::unwrap_ref_decay_t<S>>...>;
#endif
  } // namespace __

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Alias for the shape type (natural name of the property)
  **/
  //====================================================================================================================
  template<concepts::deep_extent auto... Dims> using shape = __::shape_t<Dims...>;

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Transforms an arbitrary product type into a shape

    Maps each leaf to a shape dimension, recursing into nested products; a shape that already
    carries a block level is kept verbatim.

    @param t the product type to transform.
    @return the `shape` mirroring `t` (or `t` itself when it carries a block level).
  **/
  //====================================================================================================================
  template<kumi::concepts::product_type T> constexpr auto as_shape(T&& t)
  {
    using T_            = std::remove_cvref_t<T>;
    // A shape whose innermost group is nested is kept verbatim : the walk below would flatten it
    // onto the top level, losing a level of the block-length hierarchy.
    constexpr bool keep = concepts::shape<T_> && __::innermost_nested_v<T_>;
    if constexpr(keep) return KIWAKU_FWD(t);
    else
      return kumi::apply(
          [](auto&&... elt)
          {
            [[maybe_unused]] auto v_or_t = []<typename V>(V&& v)
            {
              if constexpr(kumi::concepts::product_type<V>) return as_shape(KIWAKU_FWD(v));
              else return KIWAKU_FWD(v);
            };
            return kwk::__::shape_t {v_or_t(KIWAKU_FWD(elt))...};
          },
          KIWAKU_FWD(t));
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Squeezes a shape by removing trivial (extent-1) dimensions

    @param s the shape to squeeze.
    @return the shape with every extent-1 dimension removed.
  **/
  //====================================================================================================================
  template<auto... D> constexpr auto squeeze(shape<D...> const& s)
  {
    constexpr auto pos = __::squeeze_dimensions(D...);
    return [ & ]<std::size_t... I>(std::index_sequence<I...>)
    { return kwk::__::shape_t {get<pos.data[ I ]>(s)...}; }(std::make_index_sequence<pos.count> {});
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Appends one extent to a shape, increasing its rank by one

    @param s the shape to extend.
    @param N the extent of the appended (last) dimension.
    @return the shape with `N` appended as its innermost dimension.
  **/
  //====================================================================================================================
  template<auto... D, concepts::extent Dim> constexpr auto add_rank(shape<D...> const& s, Dim N)
  {
    return kumi::apply([ & ](auto&&... elts) { return kwk::__::shape_t {KIWAKU_FWD(elts)..., N}; },
                       s);
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Checks if two shapes are isomorphic, i.e. they describe the same data space

    Compares the two shapes after squeezing their trivial (extent-1) dimensions.

    @param a the first shape.
    @param b the second shape.
    @return `true` if both shapes describe the same data space.
  **/
  //====================================================================================================================
  template<auto... D1, auto... D2>
  constexpr bool equivalent(shape<D1...> const& a, shape<D2...> const& b)
  {
    return squeeze(a) == squeeze(b);
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Checks if the shape's domain is empty (any flat extent 0)

    The product form `size() == 0` overflows on huge non-empty domains ; the fold is exact.

    @param s the shape.
    @return `true` if any flattened extent is 0.
  **/
  //====================================================================================================================
  template<concepts::shape Shape> constexpr bool empty_domain(Shape const& s) noexcept
  {
    return kumi::fold_left([](bool acc, auto const& e)
                           { return acc || static_cast<std::size_t>(e) == 0; },
                           kumi::flatten_all(s),
                           false);
  }

  //====================================================================================================================
  /**
    @ingroup layout-utility
    @brief Reshapes a shape with a set of slicers, one per dimension

    Each dimension's extent is sliced by its slicer, so the result shapes the sliced sub-view
    over the same underlying space.

    @param s the shape to reshape.
    @param sl the slicers (a tuple of slicers, or one slicer per dimension).
    @return the shape of the sliced sub-view.
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shape, concepts::slicer... S>
  constexpr auto reshape(Shape&& s, kumi::tuple<S...> const& sl) noexcept
    requires(kumi::size_v<Shape> == sizeof...(S))
  {
    return kumi::apply(
        [](auto&&... elts)
        {
          return kwk::__::shape_t {
              slice_extent(get<0>(KIWAKU_FWD(elts)), get<1>(KIWAKU_FWD(elts)))...};
        },
        kumi::zip(s, sl));
  }

  template<kwk::concepts::shape Shape, concepts::slicer... S>
  constexpr auto reshape(Shape&& shp, S const&... sl) noexcept((... && __::is_nothrow_slicer_v<S>))
    requires(kumi::size_v<Shape> == sizeof...(S))
  {
    return reshape(shp, kumi::make_tuple(kwk::to_slicer(sl)...));
  }

  namespace __
  {
    template<std::size_t... I> constexpr auto make_shape(std::index_sequence<I...>) noexcept
    {
      return kwk::shape<((void)I, kwk::_)...> {};
    }
  }

  inline namespace literals
  {
    //====================================================================================================================
    /**
      @ingroup layout-utility
      @brief Literal operator to build an n-dimensional dynamic shape

      Every dimension is the `kwk::_` wildcard : `size() == 0` yet `ndim` is compile-time.

      @return a `kwk::shape` whose rank is the number of `c` digits and whose every dimension is
      `kwk::_` (fully dynamic).
    **/
    //====================================================================================================================
    template<char... c> inline constexpr auto operator""_D() noexcept
    {
      return kwk::__::make_shape(std::make_index_sequence<kwk::__::b10<c...>()> {});
    }
  }
}

#if !defined(KIWAKU_DOXYGEN_INVOKED)
template<auto... D>
struct std::tuple_size<kwk::shape<D...>> : std::integral_constant<std::size_t, sizeof...(D)>
{
};

template<std::size_t I, auto... D> struct std::tuple_element<I, kwk::shape<D...>>
{
  using type = std::remove_cvref_t<decltype(get<I>(std::declval<kwk::shape<D...>>()))>;
};

template<auto... D> struct kumi::builder<kwk::shape<D...>>
{
  using type = kwk::shape<D...>;

  template<typename... Us>
  using to = kwk::shape<kwk::as_dimension_v<std::unwrap_ref_decay_t<Us>>...>;

  template<typename... Args>
    requires requires { kwk::__::shape_t {std::declval<Args>()...}; }
  [[nodiscard]] KUMI_ABI static constexpr auto make(Args&&... args)
  {
    return kwk::__::shape_t {KUMI_FWD(args)...};
  }

  template<typename... Args> [[nodiscard]] KUMI_ABI static constexpr auto build(Args&&... args)
  {
    return kwk::__::shape_t {KUMI_FWD(args)...};
  }
};

#endif
