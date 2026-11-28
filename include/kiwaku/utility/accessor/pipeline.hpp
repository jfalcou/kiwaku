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
#include <kiwaku/detail/detail.hpp>
#include <kiwaku/traits/stage_traits.hpp>
#include <kiwaku/utility/accessor/boundaries/extensions.hpp>
#include <kiwaku/utility/accessor/boundaries/window.hpp>
#include <kiwaku/utility/modifiers/slicer.hpp>

#include <kumi/kumi.hpp>

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{
  template<typename... Stages> struct pipeline;

  namespace __
  {
    // Chain detection for `operator|` : a stage operand is a bare value, a pipeline operand is a
    // whole chain. The free composition operator splits each operand into a tuple of stage values,
    // concatenates them and re-assembles the pipeline (see below).
    template<typename T> struct is_pipeline : std::false_type
    {
    };
    template<typename... S> struct is_pipeline<kwk::pipeline<S...>> : std::true_type
    {
    };
    template<typename T>
    inline constexpr bool is_pipeline_v = is_pipeline<std::remove_cvref_t<T>>::value;
  }

  //====================================================================================================================
  /**
    @class pipeline
    @ingroup accessor
    @brief The positional access pipeline : a coordinate flows through stages into one sink.

    `kwk::pipeline<Stages...>` holds the chain of a positional addressing as a tuple of stage
    values, left to right. The collection's `operator[]` is the pipeline's entry point : the
    coordinate enters on the left, each coordinate-coordinate stage maps `(pos, shape) -> pos`
    (a continuous quantizer, a boundary restriction, a base shift), and the unique final stage —
    the *sink* (`kwk::affine`, or a parametric `kwk::morton` / `kwk::hilbert`) — maps the
    position onto a flat element index (the affine sink through the stride, the parametric sinks
    through the collection's shape). Stages compose with `operator|`, in std::ranges style, and a
    chain that does not compose is a compile error :

        coord -> [continuous?] -> [adapters...] -> [restriction?] -> sink

    The mandates checked when the class is instantiated : exactly one sink, sink last, and the
    continuous stage (the front gate for real coordinates, which quantizes them) is unique and
    sits first in the chain.

    The pipeline reads as the collection's accessor : `resolve` folds the stages left to right,
    `domain(shape)` reports the identity window of the last coordinate-coordinate stage, and the
    self-property protocol (`operator()(kwk::__::accessor_id)`, `->accessor()`) lets a sub-view /
    field view carry the parent's chain verbatim in the option bag.

    @tparam Stages the stage types of the chain, left to right.

    ## Example:
    @include doc/boundary.cpp
  **/
  //====================================================================================================================
  template<typename... Stages>
  struct pipeline : private __::self_property<pipeline<Stages...>, __::accessor_id>
  {
    // The "field over itself" protocol the option bag requires (the `layout_t` pattern) : the
    // pipeline is its own value, so a sub-view / field view carries the parent's chain verbatim
    // and the builder re-uses it instead of re-folding the (not-recoverable) settings.
    using type = pipeline;
    using identifier_type =
        typename __::self_property<pipeline<Stages...>, __::accessor_id>::identifier_type;
    using label_type = typename __::self_property<pipeline<Stages...>, __::accessor_id>::label_type;
    using element_type =
        typename __::self_property<pipeline<Stages...>, __::accessor_id>::element_type;
    using __::self_property<pipeline<Stages...>, __::accessor_id>::label;
    using __::self_property<pipeline<Stages...>, __::accessor_id>::operator();

    // ── composition facts ──
    // The role counts the chain must satisfy. The composition diagnostics live here, next to the
    // data they validate, so a bad pipe is rejected at the point the resulting type is named.
    static constexpr std::size_t continuous_count =
        ((kwk::is_continuous_v<Stages> ? 1 : 0) + ... + 0);
    static constexpr std::size_t sink_count = ((kwk::is_traversal_v<Stages> ? 1 : 0) + ... + 0);

    using last_stage_t =
        __::conditional_t<sizeof...(Stages) != 0,
                          kumi::element_t<sizeof...(Stages) - 1, kumi::tuple<Stages...>>,
                          void>;

    // The sink rules : at most one sink in the chain (a *complete* accessor pipeline always ends
    // with the traversal sink the builder folds from the settings — the affine default, or the
    // explicit parametric sink), and no stage may follow the sink. An in-progress chain without a
    // sink yet (`a | b` under left-associative chained composition) is legal and stays composable —
    // the builder terminates it later. The continuous stages form a prefix (the front gate) : once
    // a non-continuous stage appears, no continuous one may follow.
    static constexpr bool sink_is_last      = sink_count != 0 && kwk::is_traversal_v<last_stage_t>;
    // The sink reads the collection's shape (the parametric curves) : the builder uses this to
    // refuse the operations a shape-reading sink cannot soundly support (slicing, product fill).
    static constexpr bool parametric_sink   = kwk::is_parametric_v<last_stage_t>;
    static constexpr bool continuous_prefix = []()
    {
      bool ok    = true;
      bool front = true;
      auto visit = [ & ](bool is_continuous)
      {
        if(!is_continuous) front = false;
        else if(!front) ok = false;
      };
      (void(visit(kwk::is_continuous_v<Stages>)), ...);
      return ok;
    }();

    static_assert(sizeof...(Stages) == 0 || sink_count <= 1,
                  "[KWK] - a pipeline holds at most one sink (kwk::affine or a parametric sink)");
    static_assert(sink_count == 0 || sink_is_last,
                  "[KWK] - the sink is the pipeline's terminal stage : nothing may follow it");
    static_assert(sizeof...(Stages) == 0 || continuous_prefix,
                  "[KWK] - the continuous quantizer is the front gate : only the leading stage may "
                  "be continuous");
    static_assert(sizeof...(Stages) == 0 || continuous_count <= 1,
                  "[KWK] - at most one continuous stage (kwk::floor / kwk::ceil / kwk::round / "
                  "kwk::nearest or a continuous_t carrier) may sit in a pipeline");

    // ── the chain ──
    // The stage values, left to right. Values (not types) : a `kwk::halo` boundary carries its
    // caller-provided rule, and a pipeline obtained by composition owns copies of its operands.
    kumi::tuple<Stages...> stages;

    constexpr pipeline() = default;
    constexpr pipeline(Stages... s) noexcept((std::is_nothrow_move_constructible_v<Stages> && ...))
        : stages {static_cast<Stages&&>(s)...}
    {
    }

    //================================================================================================================
    /**
      @brief The property accessor : returns the pipeline's own sub-object.

      The pack reaches the carried chain verbatim, never the enclosing collection through the
      inheritance chain.

      @tparam Self the pipeline's own type (value, lvalue or rvalue reference).
      @param self the pipeline to expose.
      @return the pipeline itself, forwarded with the value category of `self`.
    **/
    //================================================================================================================
    template<typename Self> constexpr decltype(auto) accessor(this Self&& self) noexcept
    {
      using self_t = __::copy_cvref_t<Self, pipeline>;
      return std::forward_like<Self>(static_cast<self_t&>(self));
    }

    //================================================================================================================
    /**
      @brief The continuity fact : real (fractional) positions are legal iff a continuous stage
             (the quantizer front gate) guards the front of the chain.

      Without one, the space is the implicit finite one.
    **/
    //================================================================================================================
    static constexpr bool continuous = continuous_count != 0;

    //================================================================================================================
    /**
      @brief Resolve a logical position to a flat element offset.

      Folds the stages left to right — every coordinate-coordinate stage maps `(pos, shape) ->
      pos`, and the sink maps the position onto an index (the affine sink through the stride, the
      parametric sinks through the shape) — and casts the resulting index to
      `kwk::config::position_type`.

      @tparam Position the position type.
      @tparam Shape the shape the coordinate-coordinate stages run against.
      @tparam Stride the stride the affine sink runs against.
      @param pos the logical position to resolve.
      @param shape the shape.
      @param stride the stride.
      @return the flat element offset of `pos`.
    **/
    //================================================================================================================
    template<typename Position, typename Shape, typename Stride>
    constexpr kwk::config::position_type
    resolve(Position&& pos, Shape const& shape, Stride const& stride) const
    {
      return static_cast<kwk::config::position_type>(run<0>(KWK_FWD(pos), shape, stride));
    }

  private:
    template<std::size_t I, typename Position, typename Shape, typename Stride>
    constexpr auto run(Position&& pos, Shape const& shape, Stride const& stride) const
    {
      if constexpr(I == sizeof...(Stages)) return KWK_FWD(pos);
      else
      {
        using stage_t   = kumi::element_t<I, kumi::tuple<Stages...>>;
        auto const& cfg = kumi::get<I>(stages);
        // Only the affine sink reads the stride : every other stage — the parametric sinks, the
        // boundaries, the adapters, the quantizers — is a `(pos, shape)` coordinate map.
        if constexpr(kwk::is_traversal_v<stage_t> && !kwk::is_parametric_v<stage_t>)
          return run<I + 1>(cfg(KWK_FWD(pos), stride), shape, stride);
        else return run<I + 1>(cfg(KWK_FWD(pos), shape), shape, stride);
      }
    }

  public:
    //================================================================================================================
    /**
      @brief The domain window of the pipeline.

      The identity region (`{ base, box }`) the last coordinate-coordinate stage maps to itself —
      the innermost boundary's window (the widened halo for `extend<N>` or `halo`), or the plain
      extent `[0, E)` when no boundary stage precedes the traversal. A const member : a boundary's
      window may read its own (runtime) parameters, so it is reported off the stage *value*, not
      the stage type.

      @tparam Shape the shape the domain is reported over.
      @param shape the shape.
      @return the `kwk::window` of the pipeline's identity region.
    **/
    //================================================================================================================
    template<kwk::concepts::shape Shape> constexpr auto domain(Shape const& shape) const
    {
      if constexpr(sizeof...(Stages) == 0)
        return __::identity_window(
            shape,
            [](auto) { return kwk::config::index_type {0}; },
            [](auto e) { return static_cast<kwk::config::index_type>(e); });
      else return stage_domain<sizeof...(Stages) - 1>(shape);
    }

    //================================================================================================================
    /**
      @brief The enumerable index range of one dimension.

      The box of the pipeline's domain window — the plain extent `[0, E)` for the default chain
      and the widened halo for `extend<N>`.

      @tparam Dim the (integral) dimension descriptor.
      @tparam Shape the shape the domain is reported over.
      @param dim the dimension.
      @param shape the shape.
      @return the `kwk::slicer` enumerating `dim`'s indices.
    **/
    //================================================================================================================
    template<typename Dim, typename Shape>
    constexpr auto indexes(Dim dim, Shape const& shape) const
      requires std::integral<Dim>
    {
      auto const dom  = domain(shape);
      auto const src  = dom.box.shape();
      auto const flat = kumi::flatten_all(src);
      // The extent is read in the (signed) size domain, so the resulting slicer composes with
      // the (signed) offsets of `kwk::extremum` descriptors without sign-compare friction. The
      // (runtime) dimension is matched against the leaf index the kumi for_each_index hands out,
      // so the picked extent is the one of `dim`.
      auto       len  = kwk::config::size_type {0};
      kumi::for_each_index(
          [ & ](auto const& idx, auto const& e)
          {
            if(static_cast<kwk::config::size_type>(idx) == static_cast<kwk::config::size_type>(dim))
              len = static_cast<kwk::config::size_type>(e);
          },
          flat);
      return kwk::slicer {kwk::fixed<0>, len, kwk::fixed<1>};
    }

  private:
    // Walk backward from the (mandatory, terminal) traversal over the boundary-only stages : the
    // domain the chain exposes is the innermost boundary's window. A non-boundary stage (the
    // continuous quantizer, an adapter) is an origin/type-only remap, so the plain extent `[0, E)`
    // is reported when the walk leaves the boundary prefix. The window is read off the stage
    // *value* : a boundary may carry runtime parameters (a dynamic ghost width) its window
    // depends on, and a static rule's window is reachable through the value just the same.
    template<std::size_t I, typename Shape> constexpr auto stage_domain(Shape const& shape) const
    {
      using stage_t = kumi::element_t<I, kumi::tuple<Stages...>>;
      if constexpr(kwk::is_boundary_v<stage_t>) return kumi::get<I>(stages).domain(shape);
      else if constexpr(I == 0)
        return __::identity_window(
            shape,
            [](auto) { return kwk::config::index_type {0}; },
            [](auto e) { return static_cast<kwk::config::index_type>(e); });
      else return stage_domain<I - 1>(shape);
    }
  };

  template<typename... Stages> pipeline(Stages&&...) -> pipeline<std::remove_cvref_t<Stages>...>;

  namespace __
  {
    // Split an operand of `operator|` into a tuple of stage values : a bare stage is wrapped by
    // value (so a `halo`-built boundary keeps its rule), an already-composed pipeline is copied
    // whole. The operator concatenates these tuples and reassembles the chain.
    template<typename T> constexpr auto to_stage_tuple(T const& t)
    {
      if constexpr(kwk::__::is_pipeline_v<T>) return t.stages;
      else return kumi::tuple {t};
    }
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Composes two stages (or whole pipelines) with `|`, in std::ranges style.

    `left | right` concatenates the chains : the left operand's stages are followed by the right
    operand's. The composed validity is checked the moment the resulting `kwk::pipeline` type is
    instantiated (one sink, sink last, a unique continuous front gate), so a non-composing pipe
    fails at compile time carrying the reason.

    Defined in `kwk::__` (the namespace of the stage types) so ADL finds it for bare and piped
    operands alike, then re-exported in `kwk` for `pipeline | pipeline`. It returns the composed
    `kwk::pipeline`.
  **/
  //====================================================================================================================
  namespace __
  {
    template<typename L, typename R> constexpr auto operator|(L const& lhs, R const& rhs)
    {
      auto const chain = kumi::cat(kwk::__::to_stage_tuple(lhs), kwk::__::to_stage_tuple(rhs));
      return kumi::apply(
          [](auto&&... s)
          { return kwk::pipeline<std::remove_cvref_t<decltype(s)>...>(KWK_FWD(s)...); },
          chain);
    }
  }

  using kwk::__::operator|;
} // namespace kwk
