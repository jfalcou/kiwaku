//======================================================================================================================
//! @file
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#pragma once

#include <kiwaku/concepts/extremum.hpp>
#include <kiwaku/concepts/slicer.hpp>
#include <kiwaku/utility/numeric/extremum.hpp>
#include <kiwaku/utility/numeric/fixed.hpp>

#include <kumi/kumi.hpp>

#include <algorithm>
#include <concepts>
#include <cstdint>
#include <limits>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    //! @ingroup kiwaku_developer_slicing
    //! @brief Whether a bound of a slicer is known at compile time
    template<typename T>
    inline constexpr bool static_bound_v =
        is_wildcard_v<T> || kwk::concepts::static_constant<T> ||
        (kwk::concepts::extremum<T> && std::is_empty_v<T> && std::is_default_constructible_v<T>);

    //! @ingroup kiwaku_developer_slicing
    //! @brief Whether a bound or a step of a slicer is integral, an extremum by its offset and its
    //!        ratio
    template<typename T>
    inline constexpr bool integral_bound_v =
        is_wildcard_v<T> || kwk::concepts::integral_arithmetic_value<T>;
    template<kwk::concepts::extremum T>
    inline constexpr bool integral_bound_v<T> =
        kwk::concepts::integral_arithmetic_value<decltype(std::declval<T>().offset())> &&
        kwk::concepts::integral_arithmetic_value<decltype(std::declval<T>().ratio().num())> &&
        kwk::concepts::integral_arithmetic_value<decltype(std::declval<T>().ratio().denom())>;

    //! @ingroup kiwaku_developer_slicing
    //! @brief Whether the bounds and the step of a slicer are known at compile time
    template<typename T> inline constexpr bool static_slicer_v = false;
    template<typename B, typename E, typename S>
    inline constexpr bool static_slicer_v<slicer<B, E, S>> =
        static_bound_v<B> && static_bound_v<E> && static_bound_v<S>;
    template<typename O, typename I>
    inline constexpr bool static_slicer_v<sub_slicer<O, I>> =
        static_slicer_v<O> && static_slicer_v<I>;

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief The indices a slicer selects, in the signed 64-bit domain

      The indices are `first + k * step` for `k` from 0 to `count - 1`.
    **/
    //================================================================================================================
    struct run
    {
      std::int64_t first, count, step;
    };

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the run of the indices from a start to a stop

      The run has \f$\max(0, \lceil (e - b) / s \rceil)\f$ indices. A run without an index starts
      at 0, and a run of fewer than two indices has the step 1.

      @param b the first index.
      @param e the stop, which the run excludes.
      @param s the step, different from zero.
      @return the run.
    **/
    //================================================================================================================
    constexpr run run_between(std::int64_t b, std::int64_t e, std::int64_t s) noexcept
    {
      std::int64_t const n =
          (s > 0) ? (b < e ? (e - b - 1) / s + 1 : 0) : (b > e ? (e - b + 1) / s + 1 : 0);
      return {n > 0 ? b : 0, n, n > 1 ? s : 1};
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the run a second run selects among the indices of a first one

      The indices of `in` are positions in `out`: the result starts at the index of `out` at the
      position `in.first`, and its step is the product of the two steps. A result without an index
      starts at 0, and a result of fewer than two indices has the step 1.

      @param out the run whose indices are selected.
      @param in the run of the selected positions.
      @return the run of the selected indices.
    **/
    //================================================================================================================
    constexpr run run_within(run out, run in) noexcept
    {
      return {in.count > 0 ? out.first + in.first * out.step : 0,
              in.count,
              in.count > 1 ? out.step * in.step : 1};
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Resolves a bound of a slicer against an extent

      An extremum of offset `o` and of ratio `p / q` gives the floor of `(n * p + o) / q`, and an
      integral bound gives its value. The result is not clamped to the extent.

      @param b the bound.
      @param n the extent.
      @param open the result for a wildcard bound.
      @return the index of the bound, in the signed 64-bit domain.
    **/
    //================================================================================================================
    template<typename B>
    constexpr std::int64_t bound_at(B const& b, std::int64_t n, std::int64_t open) noexcept
    {
      if constexpr(is_wildcard_v<B>) return open;
      else if constexpr(kwk::concepts::extremum<B>)
      {
        std::int64_t const num = n * to_int64(b.ratio().num()) + to_int64(b.offset());
        std::int64_t const den = to_int64(b.ratio().denom());
        return num / den - ((num % den != 0 && (num < 0) != (den < 0)) ? 1 : 0);
      }
      else return to_int64(b);
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the run a slicer selects in a dimension

      Each bound is resolved against the extent, then clamped to `[0, n]` under a positive step and
      to `[-1, n - 1]` under a negative step. Under a positive step, a wildcard start is 0 and a
      wildcard stop is `n`. Under a negative step, they are `n - 1` and -1.

      @param slc the slicer.
      @param n the extent of the dimension.
      @return the run of the selected indices.
    **/
    //================================================================================================================
    template<typename B, typename E, typename S>
    constexpr run run_over(slicer<B, E, S> const& slc, std::int64_t n) noexcept;
    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the run a slice of a slice selects in a dimension

      The outer slicer is resolved against the extent, and the inner one against the number of
      indices the outer one selects.

      @param slc the slicer of the slice of a slice.
      @param n the extent of the dimension.
      @return the run of the selected indices.
    **/
    //================================================================================================================
    template<typename O, typename I>
    constexpr run run_over(sub_slicer<O, I> const& slc, std::int64_t n) noexcept;

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the run a slicer selects without an extent

      A slicer with an extremum bound does not compile. A wildcard start is the index 0 and requires
      a positive step, and a wildcard stop is the index -1 and requires a negative step. A static
      step of the other sign does not compile, and the behavior is undefined for a run-time one.

      @param slc the slicer.
      @return the run of the selected indices.
    **/
    //================================================================================================================
    template<typename B, typename E, typename S>
    constexpr run                                  run_alone(slicer<B, E, S> const& slc) noexcept;
    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the run a slice of a slice selects without an extent

      The outer slicer is resolved without an extent, and the inner one against the number of
      indices the outer one selects.

      @param slc the slicer of the slice of a slice.
      @return the run of the selected indices.
    **/
    //================================================================================================================
    template<typename O, typename I> constexpr run run_alone(sub_slicer<O, I> const& slc) noexcept;
  }

  //====================================================================================================================
  /**
    @class slicer
    @ingroup meta-utility
    @brief Sub-range selector : `slicer{start, stop, step}` selects a strided run of indices.

    The selected indices are `start`, `start + step`, and the next ones at the same distance, before
    the stop, which is excluded. A bound past the dimension is clamped to it, and a range without an
    index gives an empty slice, as in NumPy.

    If the step is negative, the indices decrease from the start to the stop. If a bound is
    `kwk::_`, the slice extends to the end of the dimension in the direction of the step. `kwk::end`
    is the extent of the dimension. A negative bound is a position before the first index, since
    `kwk::end - i` already counts from the end.

    A slicer is an iterable range if no bound depends on the extent. The step is different from
    zero.

    @tparam Start the start type (an integral value, a `kwk::extremum`, or the `kwk::_` wildcard).
    @tparam Stop  the stop type (an integral value, a `kwk::extremum`, or the `kwk::_` wildcard).
    @tparam Step  the step type (an integral value or the `kwk::_` wildcard).

    ## Example:
    @include doc/slicer.cpp
  **/
  //====================================================================================================================
  template<typename Start, typename Stop, typename Step>
  struct slicer : private __::compressed_tuple<Start, Stop, Step>
  {
    static_assert(__::integral_bound_v<Start> && __::integral_bound_v<Stop> &&
                      __::integral_bound_v<Step>,
                  "[KIWAKU] - the bounds and the step of a slicer are integral values");

    using parent = __::compressed_tuple<Start, Stop, Step>;

    constexpr slicer()
      requires(__::static_slicer_v<slicer>)
        : parent {Start {}, Stop {}, Step {}}
    {
    }

    constexpr slicer(Start b, Stop e, Step s)
        : parent {b, e, s}
    {
      if constexpr(kwk::concepts::static_constant<Step>)
        static_assert(Step::value != 0, "[KIWAKU] - the step of a slicer is not zero");
      else
      {
        KIWAKU_ASSUME(s != 0, "[KIWAKU] - the step of a slicer is not zero");
      }
    }

    constexpr slicer(Start b, Stop e, kwk::wildcard_t const&)
        : parent {b, e, fixed<1>}
    {
    }

    //================================================================================================================
    /**
      @brief The slicer's iterator : steps through the selected indices by `step`
    **/
    //================================================================================================================
    struct iterator
    {
      // 64-bit signed state : the stop sentinel sits one step past the last member, past the narrow
      // index domain for base-anchored runs.
      using value_type      = std::int64_t;
      using difference_type = std::ptrdiff_t;

      value_type     i;
      value_type     s;

      constexpr bool operator==(iterator const& b) const noexcept
      {
        // Compare along the direction of travel : ascending walks up to the stop, descending down
        // to it.
        return (s >= 0) ? (i >= b.i) : (i <= b.i);
      }

      constexpr auto      operator<=>(iterator const& b) const noexcept { return i <=> b.i; }

      constexpr iterator& operator++() noexcept
      {
        i += s;
        return *this;
      }

      constexpr iterator& operator--() noexcept
      {
        i -= s;
        return *this;
      }

      constexpr iterator operator++(int) noexcept
      {
        auto copy = *this;
        ++*this;
        return copy;
      }

      constexpr iterator operator--(int) noexcept
      {
        auto copy = *this;
        --*this;
        return copy;
      }

      friend constexpr auto operator+(iterator a, difference_type b) noexcept
      {
        return iterator {a.i + (b * a.s), a.s};
      }

      friend constexpr auto operator-(iterator a, difference_type b) noexcept
      {
        return iterator {a.i - (b * a.s), a.s};
      }

      friend constexpr auto operator+(difference_type b, iterator a) noexcept
      {
        return iterator {a.i + (b * a.s), a.s};
      }

      constexpr iterator& operator+=(difference_type b) noexcept
      {
        i += (b * s);
        return *this;
      }

      constexpr iterator& operator-=(difference_type b) noexcept
      {
        i -= (b * s);
        return *this;
      }

      constexpr difference_type operator-(iterator const& b) const noexcept
      {
        return (static_cast<difference_type>(i) - static_cast<difference_type>(b.i)) /
               static_cast<difference_type>(s);
      }

      constexpr auto operator*() const noexcept { return i; }

      constexpr auto operator[](difference_type b) const noexcept { return i + (b * s); }
    };

    //================================================================================================================
    /**
      @brief The slicer's start index

      @param self the slicer.
      @return the start index.
    **/
    //================================================================================================================
    constexpr auto     start(this auto&& self) noexcept { return get<0>(KIWAKU_FWD(self)); }

    //================================================================================================================
    /**
      @brief The slicer's (one-past-the-end) stop index

      @param self the slicer.
      @return the one-past-the-end stop index.
    **/
    //================================================================================================================
    constexpr auto     stop(this auto&& self) noexcept { return get<1>(KIWAKU_FWD(self)); }

    //================================================================================================================
    /**
      @brief The slicer's step

      @param self the slicer.
      @return the step.
    **/
    //================================================================================================================
    constexpr auto     step(this auto&& self) noexcept { return get<2>(KIWAKU_FWD(self)); }

    //================================================================================================================
    /**
      @brief The iterator at the first selected index

      @return an iterator at the first selected index.
    **/
    //================================================================================================================
    constexpr iterator begin() const noexcept
    {
      auto const r = __::run_alone(*this);
      return {.i = r.first, .s = r.step};
    }

    //================================================================================================================
    /**
      @brief The iterator past the last selected index

      @return an iterator past the last selected index.
    **/
    //================================================================================================================
    constexpr iterator end() const noexcept
    {
      auto const r = __::run_alone(*this);
      return {.i = r.first + r.count * r.step, .s = r.step};
    }

    //================================================================================================================
    /**
      @brief Selects among the indices of this slicer with another slicer

      On a dimension, `a[b]` selects what `b` selects in the slice of `a`, so `v[a[b]]` and
      `v[a][b]` have the same elements. The result has no start, stop, or step, since they depend on
      the extent it is applied to.

      @tparam S the selecting slicer type.
      @param s the selecting slicer.
      @return a slicer for the slice of a slice.
    **/
    //================================================================================================================
    template<kwk::concepts::slicer S>
    constexpr auto operator[](S const& s) const noexcept(__::is_nothrow_slicer_v<S>)
    {
      return __::sub_slicer<slicer, decltype(kwk::to_slicer(s))> {*this, kwk::to_slicer(s)};
    }

    template<std::size_t I>
      requires(I < 3)
    friend constexpr decltype(auto) get(slicer const& self) noexcept
    {
      return get<I>(static_cast<parent const&>(self));
    }

    template<std::size_t I>
      requires(I < 3)
    friend constexpr decltype(auto) get(slicer& self) noexcept
    {
      return get<I>(static_cast<parent&>(self));
    }

    template<std::size_t I>
      requires(I < 3)
    friend constexpr decltype(auto) get(slicer&& self) noexcept
    {
      return get<I>(static_cast<parent&&>(KIWAKU_FWD(self)));
    }

    template<typename CharT, typename Traits>
    friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                         slicer const& s) noexcept
    {
      return os << s.start() << ':' << s.stop() << ':' << s.step();
    }
  };

  template<typename B, typename E, typename S> slicer(B, E, S) -> slicer<B, E, S>;
  template<typename B, typename E>
  slicer(B, E, kwk::wildcard_t const&) -> slicer<B, E, constant<1>>;

  namespace __
  {
    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief The slicer of a slice of a slice

      It selects, among the indices of the outer slicer, those at the positions the inner slicer
      selects. It is an iterable range when the outer slicer is one.

      @tparam Outer the type of the slicer of the first slice.
      @tparam Inner the type of the slicer applied to the first slice.
    **/
    //================================================================================================================
    template<typename Outer, typename Inner> struct sub_slicer
    {
      using iterator = typename Outer::iterator;

      Outer              outer;
      Inner              inner;

      constexpr iterator begin() const noexcept
      {
        auto const r = run_alone(*this);
        return {.i = r.first, .s = r.step};
      }

      constexpr iterator end() const noexcept
      {
        auto const r = run_alone(*this);
        return {.i = r.first + r.count * r.step, .s = r.step};
      }

      template<kwk::concepts::slicer S>
      constexpr auto operator[](S const& s) const noexcept(is_nothrow_slicer_v<S>)
      {
        return sub_slicer<sub_slicer, decltype(kwk::to_slicer(s))> {*this, kwk::to_slicer(s)};
      }

      template<typename CharT, typename Traits>
      friend std::basic_ostream<CharT, Traits>& operator<<(std::basic_ostream<CharT, Traits>& os,
                                                           sub_slicer const& s) noexcept
      {
        return os << s.outer << '[' << s.inner << ']';
      }
    };

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief The slicer of one index of a dimension, given by its 0-based coordinate

      The coordinate is the one the stages of a pipeline compute for a subscript. It is neither
      resolved against the extent nor clamped to it. The sliced dimension has the extent 1 and keeps
      its stride.

      @tparam Index the type of the coordinate.
    **/
    //================================================================================================================
    template<typename Index> struct index_slicer
    {
      Index index;
    };

    template<typename I> index_slicer(I) -> index_slicer<I>;

    template<typename B, typename E, typename S>
    constexpr run run_over(slicer<B, E, S> const& slc, std::int64_t n) noexcept
    {
      auto const         s    = to_int64(slc.step());
      bool const         down = s < 0;
      std::int64_t const low  = down ? -1 : 0;
      std::int64_t const high = down ? n - 1 : n;
      return run_between(std::clamp(bound_at(slc.start(), n, down ? high : low), low, high),
                         std::clamp(bound_at(slc.stop(), n, down ? low : high), low, high),
                         s);
    }

    template<typename O, typename I>
    constexpr run run_over(sub_slicer<O, I> const& slc, std::int64_t n) noexcept
    {
      auto const out = run_over(slc.outer, n);
      return run_within(out, run_over(slc.inner, out.count));
    }

    template<typename B, typename E, typename S>
    constexpr run run_alone(slicer<B, E, S> const& slc) noexcept
    {
      static_assert(!kwk::concepts::extremum<B> && !kwk::concepts::extremum<E>,
                    "[KIWAKU] - the indices of this slicer depend on the extent it is applied to");
      if constexpr(kwk::concepts::static_constant<S>)
        static_assert(
            (!is_wildcard_v<B> || S::value > 0) && (!is_wildcard_v<E> || S::value < 0),
            "[KIWAKU] - the indices of this slicer depend on the extent it is applied to");
      else
      {
        KIWAKU_ASSUME(
            (!is_wildcard_v<B> || to_int64(slc.step()) > 0) &&
                (!is_wildcard_v<E> || to_int64(slc.step()) < 0),
            "[KIWAKU] - the indices of this slicer depend on the extent it is applied to");
      }
      return run_between(
          bound_at(slc.start(), 0, 0), bound_at(slc.stop(), 0, -1), to_int64(slc.step()));
    }

    template<typename O, typename I> constexpr run run_alone(sub_slicer<O, I> const& slc) noexcept
    {
      auto const out = run_alone(slc.outer);
      return run_within(out, run_over(slc.inner, out.count));
    }

    //! @ingroup kiwaku_developer_slicing
    //! @brief Whether a type is a compile-time constant equal to `N`
    template<typename T, auto N> inline constexpr bool constant_equal_v = false;
    template<kwk::concepts::static_constant T, auto N>
    inline constexpr bool                      constant_equal_v<T, N> = T::value == N;

    //! @ingroup kiwaku_developer_slicing
    //! @brief Whether the type of a slicer selects a whole dimension, the one selection of a nested
    //!        axis
    template<typename S> inline constexpr bool canonical_slicer_v     = false;
    template<typename B, typename E, typename S>
    inline constexpr bool canonical_slicer_v<slicer<B, E, S>> =
        (is_wildcard_v<B> || constant_equal_v<B, 0>) &&
        (is_wildcard_v<E> || std::same_as<E, std::remove_cv_t<decltype(kwk::end)>>) &&
        constant_equal_v<S, 1>;

    //! @ingroup kiwaku_developer_slicing
    //! @brief Whether the step of a slicer is known at compile time
    template<typename S> inline constexpr bool static_step_v = true;
    template<typename B, typename E, typename S>
    inline constexpr bool static_step_v<slicer<B, E, S>> = kwk::concepts::static_constant<S>;
    template<typename O, typename I>
    inline constexpr bool static_step_v<sub_slicer<O, I>> = static_step_v<O> && static_step_v<I>;

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Resolves the step of a slicer against the extent of a dimension

      A slicer with a static step, and any slicer of a nested dimension, is returned unchanged. A
      run-time step gives a slicer with wildcard bounds and the step of the run of `slc`, which is 1
      for a slice of fewer than two indices.

      @param dim the extent of the dimension.
      @param slc the slicer.
      @return a slicer whose step is the step of the slice.
    **/
    //================================================================================================================
    template<typename Dim, typename S> constexpr auto axis_step(Dim const& dim, S const& slc)
    {
      if constexpr(kumi::concepts::product_type<Dim> || static_step_v<S>) return slc;
      else return slicer {kwk::_, kwk::_, run_over(slc, to_int64(dim)).step};
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Resolves the step of each slicer of a slice against its dimension

      @param shp the sliced shape.
      @param slicers the slicers, one per dimension.
      @return the results of `axis_step`, one per dimension.
    **/
    //================================================================================================================
    template<typename Shape, typename Slicers>
    constexpr auto stepped(Shape const& shp, Slicers const& slicers)
    {
      return kumi::map(
          [](auto const& slc, auto const& dim) { return axis_step(dim, slc); }, slicers, shp);
    }

    //================================================================================================================
    /**
      @ingroup kiwaku_developer_slicing
      @brief Computes the first index of a slice along one dimension

      A nested dimension gives one zero per axis. The index is a compile-time constant when the
      slicer and the extent are static.

      @param dim the extent of the dimension.
      @param slc the slicer.
      @return the first index.
    **/
    //================================================================================================================
    template<typename Dim, typename S> constexpr auto axis_origin(Dim const& dim, S const& slc)
    {
      if constexpr(kumi::concepts::product_type<Dim>) return kumi::map([](auto) { return 0; }, dim);
      else if constexpr(static_slicer_v<S> && kwk::concepts::static_constant<Dim>)
        return fixed<run_over(S {}, to_int64(Dim {})).first>;
      else return static_cast<kwk::config::index_type>(run_over(slc, to_int64(dim)).first);
    }

    //! @ingroup kiwaku_developer_slicing
    //! @brief Returns the coordinate of an `index_slicer`, the first index of its slice
    template<typename Dim, typename I>
    constexpr auto axis_origin(Dim const&, index_slicer<I> const& slc)
    {
      return slc.index;
    }
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The number of indices a slicer selects along dimension `dim`

    The extent of the slice, a compile-time constant when `dim` and the bounds of the slicer are.

    @param dim the (integral or nested) dimension descriptor.
    @param slc the slicer.
    @return the number of selected indices.
  **/
  //====================================================================================================================
  template<typename S>
    requires(__::is_slicer_v<S>)
  constexpr auto slice_extent(auto dim, S const& slc)
  {
    using dim_t = decltype(dim);
    if constexpr(kumi::concepts::product_type<dim_t>)
    {
      static_assert(__::canonical_slicer_v<S>,
                    "[KIWAKU] - a nested (product) axis must be selected as a whole axis : use the "
                    "wildcard kwk::_ for it, partial nested slicing is not supported");
      return dim;
    }
    else if constexpr(__::static_slicer_v<S> && kwk::concepts::static_constant<dim_t>)
      return fixed<__::run_over(S {}, __::to_int64(dim_t {})).count>;
    else
    {
      using extent_t = __::conditional_t<std::integral<dim_t>, dim_t, kwk::config::size_type>;
      return static_cast<extent_t>(__::run_over(slc, __::to_int64(dim)).count);
    }
  }

  template<typename I> constexpr auto slice_extent(auto dim, __::index_slicer<I> const&)
  {
    static_assert(!kumi::concepts::product_type<decltype(dim)>,
                  "[KIWAKU] - a nested (product) axis must be selected as a whole axis : use the "
                  "wildcard kwk::_ for it, partial nested slicing is not supported");
    return fixed<1>;
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The stride of a dimension sliced by `slc`

    The dimension's stride multiplied by the slicer's step (unchanged for a nested axis).

    @param strd the dimension's stride.
    @param slc the slicer.
    @return the stride of the sliced dimension.
  **/
  //====================================================================================================================
  template<typename B, typename E, typename S>
  constexpr auto slice_stride(auto strd, slicer<B, E, S> const& slc)
  {
    // A nested (product) stride belongs to a whole axis : passed through unmultiplied.
    if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(strd)>>) return strd;
    else if constexpr(concepts::static_constant<S>) return slc.step() * strd;
    else return static_cast<kwk::config::size_type>(slc.step()) * strd;
  }

  template<typename O, typename I>
  constexpr auto slice_stride(auto strd, __::sub_slicer<O, I> const& slc)
  {
    return slice_stride(slice_stride(strd, slc.outer), slc.inner);
  }

  template<typename I> constexpr auto slice_stride(auto strd, __::index_slicer<I> const&)
  {
    return strd;
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The element offsets of a sliced sub-view, one per dimension

    The position each slicer starts at along its dimension — the offset to re-point the
    sub-view's storage onto the sliced region.

    @tparam Shape the shape type.
    @tparam S the slicer types, one per dimension.
    @param s the shape.
    @param sl the slicers.
    @return a tuple of per-dimension start positions.
  **/
  //====================================================================================================================
  template<kwk::concepts::shape Shape, concepts::slicer... S>
  constexpr auto origin(Shape&& s, kumi::tuple<S...> const& sl) noexcept
    requires(kumi::size_v<Shape> == sizeof...(S))
  {
    return kumi::apply(
        [](auto&&... elts)
        {
          return kumi::tuple {
              __::axis_origin(get<0>(KIWAKU_FWD(elts)), get<1>(KIWAKU_FWD(elts)))...};
        },
        kumi::zip(s, sl));
  }

  template<kwk::concepts::shape Shape, concepts::slicer... S>
  constexpr auto origin(Shape&& shp, S const&... sl) noexcept((... && __::is_nothrow_slicer_v<S>))
    requires(kumi::size_v<Shape> == sizeof...(S))
  {
    return origin(shp, kumi::make_tuple(kwk::to_slicer(sl)...));
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The single index `i`

    @param i the index to select.
    @return the slicer selecting only `i`.
  **/
  //====================================================================================================================
  constexpr auto at(std::integral auto i) { return kwk::to_slicer(i); }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Every `s`-th index, from the last one down for a negative `s`

    @param s the step between selected indices.
    @return the slicer selecting every `s`-th index.
  **/
  //====================================================================================================================
  constexpr auto every(std::integral auto s) { return kwk::slicer {kwk::_, kwk::_, s}; }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The first `i` indices

    @param i the count of leading indices.
    @return the slicer selecting `[0, i)`.
  **/
  //====================================================================================================================
  constexpr auto first(std::integral auto i) { return kwk::slicer {fixed<0>, i, fixed<1>}; }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The last `i` indices

    @param i the count of trailing indices.
    @return the slicer selecting `[end - i, end)`.
  **/
  //====================================================================================================================
  constexpr auto last(std::integral auto i)
  {
    return kwk::slicer {kwk::end - i, kwk::end, fixed<1>};
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief All indices from `i` onward

    @param i the index to start from.
    @return the slicer selecting `[i, end)`.
  **/
  //====================================================================================================================
  constexpr auto drop_first(std::integral auto i) { return kwk::slicer {i, kwk::end, fixed<1>}; }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief All indices up to `i` from the end

    @param i the count of trailing indices to drop.
    @return the slicer selecting `[0, end - i)`.
  **/
  //====================================================================================================================
  constexpr auto drop_last(std::integral auto i)
  {
    return kwk::slicer {fixed<0>, kwk::end - i, fixed<1>};
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The contiguous range `[b, e)`

    @param b the start index.
    @param e the (one-past-the-end) stop index.
    @return the slicer selecting `[b, e)`.
  **/
  //====================================================================================================================
  template<typename Start, typename Stop> constexpr auto between(Start b, Stop e)
  {
    return kwk::slicer {b, e, fixed<1>};
  }
}

#if !defined(KIWAKU_DOXYGEN_INVOKED)
template<typename B, typename E, typename S>
struct std::tuple_size<kwk::slicer<B, E, S>> : std::integral_constant<std::size_t, 3>
{
};

template<std::size_t I, typename B, typename E, typename S>
struct std::tuple_element<I, kwk::slicer<B, E, S>>
{
  using type = decltype(get<I>(std::declval<kwk::slicer<B, E, S>>()));
};

namespace kwk
{
  template<typename Start, typename Stop, typename Step>
    requires((!kwk::concepts::integral_arithmetic_value<Start> && !kwk::concepts::extremum<Start> &&
              !kwk::is_wildcard_v<Start>) &&
             (!kwk::concepts::integral_arithmetic_value<Stop> && !kwk::concepts::extremum<Stop> &&
              !kwk::is_wildcard_v<Stop>) &&
             (!kwk::concepts::integral_arithmetic_value<Step> && !kwk::is_wildcard_v<Step>))
  struct slicer<Start, Stop, Step>
  {
    constexpr slicer(Start&& b, Stop&& e, Step&& s) = delete;

    static constexpr bool valid_start =
        (kwk::concepts::integral_arithmetic_value<Start> || kwk::concepts::extremum<Start>);
    static constexpr bool valid_stop =
        (kwk::concepts::integral_arithmetic_value<Stop> || kwk::concepts::extremum<Stop>);
    static constexpr bool valid_step = kwk::concepts::integral_arithmetic_value<Step>;

    static_assert(valid_start,
                  "[KIWAKU] - Start must either model kwk::concepts::arithmetic_integral_value or "
                  "kwk::concepts::extremum");
    static_assert(valid_stop,
                  "[KIWAKU] - Stop must either model kwk::concepts::arithmetic_integral_value or "
                  "kwk::concepts::extremum");
    static_assert(valid_step,
                  "[KIWAKU] - Step must model kwk::concepts::arithmetic_integral_value");
  };
}
#endif
