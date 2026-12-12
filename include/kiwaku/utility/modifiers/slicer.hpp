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
#include <kiwaku/utility/numeric/extremum.hpp>
#include <kiwaku/utility/numeric/fixed.hpp>

#include <kumi/kumi.hpp>

#include <cstdint>
#include <type_traits>

namespace kwk
{
  namespace __
  {
    template<typename S, typename D> constexpr auto handle(S const& s, D dim, auto def)
    {
      if constexpr(std::is_invocable_v<S, D>) return s(dim);
      else if constexpr(kwk::concepts::integral_arithmetic_value<S>) return s;
      else return def;
    }

    // The sign of a possibly-constant value : a `fixed<...>` is read through its value_type (the
    // wrapper carries no signedness) and an unsigned type never compares negative (-Wtype-limits).
    template<typename T> constexpr bool step_down(T v) noexcept
    {
      if constexpr(concepts::static_constant<T>) return static_cast<typename T::value_type>(v) < 0;
      else if constexpr(std::is_signed_v<T>) return v < 0;
      else return false;
    }

    template<typename T> constexpr auto mag(T v) noexcept
    {
      if constexpr(concepts::static_constant<T>) return mag(static_cast<typename T::value_type>(v));
      else if constexpr(std::is_signed_v<T>) return (v < 0) ? -v : v;
      else return v;
    }

    // The ceil-division of `span` by `s` : static operands are read through their value_type so
    // the `fixed<...>` quotient stays constant-expression-fed, dynamic ones a runtime value.
    template<typename Span, typename Step> constexpr auto ceil_div(Span span, Step s) noexcept
    {
      if constexpr(concepts::static_constant<std::remove_cvref_t<Span>> &&
                   concepts::static_constant<std::remove_cvref_t<Step>>)
        return fixed<ceil_div(static_cast<typename std::remove_cvref_t<Span>::value_type>(span),
                              static_cast<typename std::remove_cvref_t<Step>::value_type>(s))>;
      else
      {
        auto const sp = mag(span);
        auto const w  = mag(s);
        return (w == 0) ? 0 : ((sp % w != 0) + sp / w);
      }
    }

  }

  //====================================================================================================================
  /**
    @class slicer
    @ingroup meta-utility
    @brief Sub-range selector : `slicer{start, stop, step}` selects a strided run of indices.

    An iterable range, `kwk::_` defaulting start/stop/step to `0`/`kwk::end`/`1`.

    @tparam Start the start type (an integral value, an `kwk::extremum`, or the `kwk::_` wildcard).
    @tparam Stop  the stop type (an integral value, an `kwk::extremum`, or the `kwk::_` wildcard).
    @tparam Step  the step type (an integral value or the `kwk::_` wildcard).

    ## Example:
    @include doc/slicer.cpp
  **/
  //====================================================================================================================
  template<typename Start, typename Stop, typename Step>
  struct slicer : private __::compressed_tuple<Start, Stop, Step>
  {
    using parent = __::compressed_tuple<Start, Stop, Step>;

    constexpr slicer(Start b, Stop e, Step s)
        : parent {b, e, s}
    {
    }

    constexpr slicer(Start b, kwk::wildcard_t const&, Step s)
        : parent {b, kwk::end, s}
    {
    }

    constexpr slicer(Start b, Stop e, kwk::wildcard_t const&)
        : parent {b, e, fixed<1>}
    {
    }

    constexpr slicer(kwk::wildcard_t const&, Stop e, Step s)
        : parent {fixed<0>, e, s}
    {
    }

    constexpr slicer(Start b, kwk::wildcard_t const&, kwk::wildcard_t const&)
        : parent {b, kwk::end, fixed<1>}
    {
    }

    constexpr slicer(kwk::wildcard_t const&, Stop e, kwk::wildcard_t const&)
        : parent {fixed<0>, e, fixed<1>}
    {
    }

    constexpr slicer(kwk::wildcard_t const&, kwk::wildcard_t const&, Step s)
        : parent {fixed<0>, kwk::end, s}
    {
    }

    constexpr slicer(kwk::wildcard_t const&, kwk::wildcard_t const&, kwk::wildcard_t const&)
        : parent {fixed<0>, kwk::end, fixed<1>}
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

      @param self the slicer.
      @return an iterator at the first selected index.
    **/
    //================================================================================================================
    constexpr iterator begin(this auto&& self) noexcept
    {
      return {.i = static_cast<iterator::value_type>(self.process_start()),
              .s = static_cast<iterator::value_type>(self.step())};
    }

    //================================================================================================================
    /**
      @brief The iterator at the (one-past-the-end) stop index

      @param self the slicer.
      @return an iterator at the one-past-the-end stop index.
    **/
    //================================================================================================================
    constexpr iterator end(this auto&& self) noexcept
    {
      static_assert(!kwk::concepts::extremum<Stop>,
                    "[KIWAKU] - Can't iterate over a slicer with non-finite upper bound");
      return {.i = static_cast<iterator::value_type>(self.stop()),
              .s = static_cast<iterator::value_type>(self.step())};
    }

    //================================================================================================================
    /**
      @brief The concrete start index, resolving an `extremum` start against the space

      @tparam Self the slicer's own type.
      @param self the slicer.
      @return the concrete start index.
    **/
    //================================================================================================================
    template<typename Self> constexpr auto process_start(this Self&& self) noexcept
    {
      if constexpr(kwk::concepts::extremum<Start>) return self.start()(0);
      else return self.start();
    }

    //================================================================================================================
    /**
      @brief The concrete stop index, resolved against the space extent `e`

      A concrete stop is clamped to `e` ; an `extremum` stop is evaluated against it. Both
      extrema : the composed slicer keeps the (inner) extremum stop for the next resolution.

      @tparam Self the self type.
      @tparam E the space extent type.
      @param e the space extent.
      @return the concrete stop index.
    **/
    //================================================================================================================
    template<typename Self, typename E> constexpr auto process_end(this Self&& self, E e) noexcept
    {
      // Signed-domain comparison : an unsigned extent compares as make_signed_t<E> (-Wsign-compare
      // clean).
      bool cond;
      if constexpr(std::integral<E>) cond = self.stop() < static_cast<std::make_signed_t<E>>(e);
      else cond = self.stop() < e;
      if constexpr(!kwk::concepts::extremum<Stop> && kwk::concepts::extremum<E>)
        return e(self.stop() - self.process_start() / self.step());
      else if constexpr(kwk::concepts::extremum<Stop> && kwk::concepts::extremum<E>) return e;
      else return self.stop() * cond + e * (1 - cond);
    }

    //================================================================================================================
    /**
      @brief Selects a sub-run of this slicer with another slicer

      @tparam Slc the selecting slicer type.
      @param s the selecting slicer.
      @return the composed sub-run slicer.
    **/
    //================================================================================================================
    template<typename Self, kwk::concepts::slicer Slc>
    constexpr auto operator[](this Self&& self, Slc s) noexcept
    {
      return self[ to_slicer(s) ];
    }

    template<typename Self, typename B, typename E, typename S>
    constexpr auto operator[](this Self&& self, slicer<B, E, S> const& slc) noexcept
    {
      // Slot descriptors resolve against the composed run : concrete = outer-index domain, extremum
      // = emit-count domain.
      if constexpr(kwk::concepts::extremum<decltype(self.stop())>)
      {
        return kwk::slicer {self.process_start() + slc.process_start() * self.step(),
                            self.process_end(slc.stop()),
                            self.step() * slc.step()};
      }
      else
      {
        auto const step    = self.step();
        auto const sstep   = step * slc.step();

        // Slot domain in the signed 64-bit widened domain : outer bounds may sit one past the
        // narrow index domain.
        auto const slot    = [](auto v) { return static_cast<std::int64_t>(v); };
        auto const p0      = slot(self.process_start());
        auto const upper   = slot(self.stop());

        // Inner bounds in the slot domain : a concrete descriptor is a slot index, an extremum one
        // resolves against the slot count.
        auto const resolve = [ & ](auto slots)
        {
          auto const lo  = slot(__::handle(slc.start(), slots, fixed<0>));
          auto const hi  = slot(__::handle(slc.stop(), slots, slots));
          auto const clo = (lo < 0) ? 0 : ((kwk::concepts::extremum<B> && lo > slots) ? slots : lo);
          // A negative stop : clamped to the start when the composed step ascends, kept as the
          // floor of the run when it descends.
          auto const chi = (hi < 0) ? (__::step_down(sstep) ? hi : 0)
                                    : ((kwk::concepts::extremum<E> && hi > slots) ? slots : hi);
          // Slot -> spatial index : an extremum descriptor maps by the composed step, a concrete
          // one by the outer step.
          auto const start = p0 + clo * (kwk::concepts::extremum<B> ? slot(sstep) : slot(step));
          auto const stop  = p0 + chi * (kwk::concepts::extremum<E> ? slot(sstep) : slot(step));
          return kumi::tuple {start, stop};
        };

        if(__::step_down(step))
        {
          // Descending : slots count the descent to 0 from the head, and the clamp bound lands one
          // composed step under the outer stop.
          auto const slots           = slot(__::ceil_div(p0 + 1, slot(sstep)));
          auto const [ start, stop ] = resolve(slots);
          auto const bound           = upper - __::mag(slot(sstep));
          return kwk::slicer {start, (stop < bound ? bound : stop), sstep};
        }
        else
        {
          // Ascending : slots count [p0, upper).
          auto const slots           = slot(__::ceil_div(upper - p0, slot(sstep)));
          auto const [ start, stop ] = resolve(slots);
          return kwk::slicer {start, (stop > upper ? upper : stop), sstep};
        }
      }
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

  template<typename B, typename S>
  slicer(B, kwk::wildcard_t const&, S) -> slicer<B, decltype(kwk::end), S>;
  template<typename B, typename E>
  slicer(B, E, kwk::wildcard_t const&) -> slicer<B, E, constant<1>>;
  template<typename E, typename S>
  slicer(kwk::wildcard_t const&, E, S) -> slicer<constant<0>, E, S>;

  template<typename B>
  slicer(B, kwk::wildcard_t const&, kwk::wildcard_t const&)
      -> slicer<B, decltype(kwk::end), constant<1>>;
  template<typename E>
  slicer(kwk::wildcard_t const&, E, kwk::wildcard_t const&) -> slicer<constant<0>, E, constant<1>>;
  template<typename S>
  slicer(kwk::wildcard_t const&, kwk::wildcard_t const&, S)
      -> slicer<constant<0>, decltype(kwk::end), S>;

  slicer(kwk::wildcard_t const&, kwk::wildcard_t const&, kwk::wildcard_t const&)
      -> slicer<constant<0>, decltype(kwk::end), constant<1>>;

  namespace __
  {
    // The canonical whole-axis spelling : the wildcard `kwk::slicer {kwk::_, kwk::_, kwk::_}` — the
    // only selection legal over a nested (product) axis. The stop's cv is ignored : the wildcard
    // CTAD stores `decltype(kwk::end)` (a constexpr object is const), a spelled `kwk::end` the
    // non-cv type.
    template<typename S> inline constexpr bool canonical_slicer_v = false;
    template<typename B, typename E, typename S>
    inline constexpr bool canonical_slicer_v<slicer<B, E, S>> =
        std::is_same_v<B, constant<0>> &&
        std::is_same_v<std::remove_cv_t<E>, std::remove_cv_t<decltype(end)>> &&
        std::is_same_v<S, constant<1>>;

    // An axis's origin : the slicer's start for a flat axis, an all-zero mirror for a nested
    // (product) axis selected as a whole.
    template<typename Dim, typename B, typename E, typename S>
    constexpr auto axis_origin(Dim const& dim, slicer<B, E, S> const& slc)
    {
      if constexpr(kumi::concepts::product_type<Dim>) return kumi::map([](auto) { return 0; }, dim);
      else return handle(slc.start(), dim, fixed<0>);
    }
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Builds a `kwk::slicer` from a type

    A `slicer` is returned as-is ; an integral value picks that index, an `extremum` keeps its
    offset/ratio, and the `kwk::_` wildcard selects the whole range.

    @param s the value to convert.
    @return the `kwk::slicer` describing `s`.
  **/
  //====================================================================================================================
  template<typename B, typename E, typename S>
  KIWAKU_ABI constexpr auto to_slicer(slicer<B, E, S> const& s) noexcept
  {
    return s;
  }

  template<kwk::concepts::integral_arithmetic_value T>
    requires(!is_wildcard_v<T>)
  constexpr auto to_slicer(T const& t) noexcept
  {
    return slicer {t, t + fixed<1>, fixed<1>};
  }

  template<kwk::concepts::extremum T> constexpr auto to_slicer(T const& t) noexcept
  {
    return slicer {t.offset(), t.ratio(), fixed<1>};
  }

  template<typename T>
  constexpr auto to_slicer(T const&) noexcept
    requires(is_wildcard_v<std::remove_cvref_t<T>>)
  {
    return slicer {fixed<0>, kwk::end, fixed<1>};
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The number of indices a slicer selects along dimension `dim`

    The sliced extent : the ceil-division of the selected range by the step (for a non-negative
    step), evaluated at compile time whenever the slicer's bounds are static.

    @param dim the (integral or nested) dimension descriptor.
    @param slc the slicer.
    @return the number of selected indices.
  **/
  //====================================================================================================================
  template<typename B, typename E, typename S>
  constexpr auto slice_extent(auto dim, slicer<B, E, S> const& slc)
  {
    // A nested (product) dim is selected as a whole axis ; the flat arithmetic below is discarded
    // by if constexpr over an integral dim.
    if constexpr(kumi::concepts::product_type<std::remove_cvref_t<decltype(dim)>>)
    {
      static_assert(__::canonical_slicer_v<slicer<B, E, S>>,
                    "[KIWAKU] - a nested (product) axis must be selected as a whole axis : use the "
                    "wildcard spelling (kwk::slicer {kwk::_, kwk::_, kwk::_}) for it, partial "
                    "nested slicing is not supported");
      return dim;
    }
    else
    {
      auto b = __::handle(slc.start(), dim, fixed<0>);
      auto e = __::handle(slc.stop(), dim, dim);
      auto s = __::handle(slc.step(), dim, fixed<1>);

      return (s >= 0) ? __::ceil_div(e - b, s) : __::ceil_div(b + 1_c, s);
    }
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The stride of a dimension sliced by `slc`

    The dimension's stride multiplied by the slicer's step (unchanged for a wildcard step).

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
    else if constexpr(is_wildcard_v<std::remove_cvref_t<S>>) return strd;
    else if constexpr(concepts::static_constant<S>) return slc.step() * strd;
    else return static_cast<kwk::config::size_type>(slc.step()) * strd;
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
  constexpr auto origin(Shape&& shp, S const&... sl) noexcept
    requires(kumi::size_v<Shape> == sizeof...(S))
  {
    return origin(shp, kumi::make_tuple(to_slicer(sl)...));
  }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The single index `i`

    @param i the index to select.
    @return the slicer selecting only `i`.
  **/
  //====================================================================================================================
  constexpr auto at(std::integral auto i) { return kwk::slicer {i, i + 1, fixed<1>}; }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief Every `s`-th index from the start

    @param s the step between selected indices.
    @return the slicer selecting every `s`-th index.
  **/
  //====================================================================================================================
  constexpr auto every(std::integral auto s) { return kwk::slicer {fixed<0>, kwk::end, s}; }

  //====================================================================================================================
  /**
    @ingroup meta-utility
    @brief The first `i` indices (0 to i)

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
