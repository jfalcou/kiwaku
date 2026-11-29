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
#include <kiwaku/detail/product_type.hpp>
#include <kiwaku/traits/stage_traits.hpp>
#include <kiwaku/utility/accessor/boundaries/extensions.hpp>
#include <kiwaku/utility/accessor/boundaries/window.hpp>
#include <kiwaku/utility/accessor/recursion.hpp>
#include <kiwaku/utility/modifiers/slicer.hpp>

#include <kumi/kumi.hpp>

#include <concepts>
#include <cstddef>
#include <cstdint>
#include <type_traits>
#include <utility>

namespace kwk
{
  namespace __
  {
    // The pipeline's base property : the (logical) index origin, one extent per flat axis, each
    // static (an NTTP value, EBO'd away) or dynamic (`kwk::_`, a runtime `size_type`). A single
    // extent is a uniform base broadcast over every axis (`base_index = kumi::index<N>` folds
    // one); the empty carrier is the 0-based default of an unset base.
    template<concepts::deep_extent auto... Ns> struct base_t : __::as_sequence_t<Ns...>
    {
      using storage_type = __::as_sequence_t<Ns...>;

      constexpr base_t() = default;

      // A value constructor : the supplied bases must match the structure of `Ns`, the
      // shape/stride rule (a static base equals its compile-time value, a dynamic one is stored).
      template<concepts::extent... S>
        requires(sizeof...(S) == sizeof...(Ns) &&
                 storage_type::template follow_mapping<kumi::tuple<S...>>())
      constexpr base_t(S... s)
          : storage_type {s...}
      {
      }

      // The carrier, exposed to the kumi algorithms : base_t itself is not a kumi product (the
      // derived type has no tuple_size), so they reach the stored bases through this base view.
      constexpr storage_type const& self() const { return static_cast<storage_type const&>(*this); }
    };

    // The base carrier test : a `base_t` pack (the composition and the chain facts split stages
    // from bases on it).
    template<typename B> struct is_base : std::false_type
    {
    };
    template<concepts::deep_extent auto... Ns> struct is_base<base_t<Ns...>> : std::true_type
    {
    };
    template<typename B> inline constexpr bool is_base_v = is_base<std::remove_cvref_t<B>>::value;

    // The base's element offset : the dot of the (uniform-broadcast) base with the (flattened)
    // stride — the constant the affine sink absorbs so a shifted origin needs no per-leaf
    // subtraction at index time. `constexpr` for a static base, a single (runtime) fold for a
    // dynamic one. The stride leaves widen to the element-count domain before the fold, exactly
    // as `positioned_dot` does, so the product never runs in the 32-bit size domain.
    template<typename Base, typename Stride>
    constexpr auto base_offset(Base const& b, Stride const& stride)
    {
      auto const stride_sum =
          kumi::sum(kumi::map([](auto e) { return static_cast<kwk::config::position_type>(e); },
                              kumi::flatten_all(stride)),
                    kwk::config::position_type {0});
      return static_cast<kwk::config::position_type>(get<0>(b.self())) * stride_sum;
    }

    // The per-leaf translation onto the storage origin : subtract the base from every index leaf,
    // a uniform base (one extent) broadcast over the whole position. The callers guarantee a
    // non-empty carrier (the class mandate forbids the empty one in the pack). This is where the
    // base is applied on the chains that carry any stage in front of the affine sink (a
    // quantizer, a boundary, a roleless rule), or a parametric sink — only a chain whose sole
    // stage is the affine sink folds the base into the sink's constant instead, so the plain
    // affine pipeline never runs this.
    template<typename P, typename Base> constexpr auto apply_base(P&& p, Base const& b)
    {
      auto const base = static_cast<kwk::config::index_type>(get<0>(b.self()));
      return __::map_position(KWK_FWD(p),
                              [ base ](auto&& t)
                              { return static_cast<kwk::config::index_type>(t) - base; });
    }
  }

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

    // The base property of a composition operand : a pipeline's own base, the empty base for a
    // bare stage. The base is a property of the chain's entry domain — where a logical coordinate
    // is first received — so a composition inherits it from the left operand only.
    template<typename T> struct pipe_base
    {
      using type = base_t<>;
    };
    template<typename... S> struct pipe_base<kwk::pipeline<S...>>
    {
      using type = kwk::pipeline<S...>::base_type;
    };
    template<typename T> using pipe_base_t = typename pipe_base<std::remove_cvref_t<T>>::type;
  }

  //====================================================================================================================
  /**
    @class pipeline
    @ingroup accessor
    @brief The positional access pipeline : a coordinate flows through stages into one sink.

    `kwk::pipeline<Stages...>` holds the chain of a positional addressing as a tuple of stage
    values, left to right. The collection's `operator[]` is the pipeline's entry point : the
    coordinate enters on the left, passes through the stages in order, and reaches the terminal
    traversal sink, which flattens it onto a storage offset. The stages are the boundary rules
    (`kwk::clamp`, `kwk::wrap`, ...), the continuous front gate (`kwk::floor`, ...) and the sink
    itself (`kwk::affine`, `kwk::morton`, `kwk::hilbert`).

    The chain may carry a BASE CARRIER as its last element (`__::base_t<Ns...>`, one static or
    dynamic extent per flat axis) : the (logical) index origin, a property of the frame rather
    than a coordinate transform. `resolve` applies it before the sink — folded into the affine
    sink's constant when the affine sink is the chain's sole stage, per leaf just after the
    continuous front gate otherwise — `indexes` enumerates from it, and `domain` reports the
    window it translates into the logical domain. A chain without a carrier is 0-based.

    The mandates checked when the class is instantiated : at least one stage (a base carrier
    alone is not a chain), the base carrier (when present) last, unique and non-empty, at most
    one sink, sink last, and the continuous stage (the front gate for real coordinates, which
    quantizes them) is unique and sits first in the chain.

    The pipeline reads as the collection's accessor : `resolve` folds the stages left to right
    (applying the base origin on the way, see below), `domain(shape)` reports the innermost
    boundary's window (the plain extent when none) translated by the base, and the self-property
    protocol (`operator()(kwk::__::accessor_id)`, `->accessor()`) lets a sub-view / field view
    carry the parent's chain verbatim in the option bag.

    @tparam Stages the stage types of the chain, left to right, a trailing base carrier last.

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

    // ── the base property ──
    // The base carrier, if the chain carries one : the trailing pack element (a property of the
    // frame, not a stage — `run` skips it, the composition re-attaches it, the facts below read
    // it). The empty base (no carrier) is the 0-based default. The core is the pack's prefix
    // (the base sits last), so the core facts read the pack at the core's indices.
    static_assert(sizeof...(Stages) != 0, "[KWK] - a pipeline carries at least one stage");
    using last_pack_t = kumi::element_t<sizeof...(Stages) - 1, kumi::tuple<Stages...>>;
    static constexpr std::size_t base_count = ((__::is_base_v<Stages> ? 1 : 0) + ... + 0);
    static_assert(base_count <= 1,
                  "[KWK] - a pipeline carries at most one base carrier (the last chain element)");
    static_assert(base_count == 0 || __::is_base_v<last_pack_t>,
                  "[KWK] - the base carrier is the LAST element of the pipeline's chain");
    static constexpr bool has_base = __::is_base_v<last_pack_t>;
    // The empty carrier is the 0-based default as a TYPE (the builder elides it at origin 0, the
    // composition refuses to re-attach it) : it is never a chain element.
    static_assert(!has_base || !std::is_same_v<last_pack_t, __::base_t<>>,
                  "[KWK] - an empty base carrier is not a chain element : the 0-based default "
                  "carries no carrier");
    using base_type = std::conditional_t<has_base, last_pack_t, __::base_t<>>;

    // The chain's core : the stages minus the trailing base carrier (the facts below are over
    // the core, the base is a property, not a stage).
    static constexpr std::size_t core_size = sizeof...(Stages) - (has_base ? 1 : 0);
    static_assert(core_size != 0,
                  "[KWK] - a pipeline needs at least one stage : a base carrier is a property, "
                  "not a stage");

    // ── composition facts ──
    // The role counts the chain must satisfy. The composition diagnostics live here, next to the
    // data they validate, so a bad pipe is rejected at the point the resulting type is named. The
    // base carrier is role-neutral (it claims no role), so the folds may run over the whole pack.
    static constexpr std::size_t continuous_count =
        ((kwk::is_continuous_v<Stages> ? 1 : 0) + ... + 0);
    static constexpr std::size_t sink_count = ((kwk::is_traversal_v<Stages> ? 1 : 0) + ... + 0);

    using last_stage_t                    = kumi::element_t<core_size - 1, kumi::tuple<Stages...>>;

    // The sink rules : at most one sink in the chain (a *complete* accessor pipeline always ends
    // with the traversal sink the builder folds from the settings — the affine default, or the
    // explicit parametric sink), and no stage may follow the sink. An in-progress chain without a
    // sink yet (`a | b` under left-associative chained composition) is legal and stays composable —
    // the builder terminates it later. The continuous stages form a prefix (the front gate) : once
    // a non-continuous stage appears, no continuous one may follow.
    static constexpr bool sink_is_last    = sink_count != 0 && kwk::is_traversal_v<last_stage_t>;
    // The sink reads the collection's shape (the parametric curves) : the builder uses this to
    // refuse the operations a shape-reading sink cannot soundly support (slicing, product fill).
    static constexpr bool parametric_sink = kwk::is_parametric_v<last_stage_t>;
    // The base's two application paths. A chain whose sole stage is the affine sink — nothing of
    // any kind (a quantizer, a boundary, a parametric curve, or a roleless user rule) sits
    // between the base and the sink — folds the base into the sink's constant at index time
    // (case A of `resolve`), so the plain affine pipeline keeps one dot and a scalar
    // subtraction. The gate is on the core's SIZE, not on roles : a stage that claims no role
    // still maps the coordinate, so it must keep the base out of the fold. Otherwise the base is
    // applied per leaf to the coordinate the first physical-coordinate stage receives (case B) :
    // the quantizer snaps before the shift (the historical continuous -> shift -> sink order),
    // and the boundary and the parametric curve both map the *physical* coordinate, so they must
    // see the base applied.
    static constexpr bool affine_sink =
        kwk::is_traversal_v<last_stage_t> && !kwk::is_parametric_v<last_stage_t>;
    static constexpr bool base_foldable     = has_base && affine_sink && core_size == 1;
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
    static_assert(sink_count <= 1,
                  "[KWK] - a pipeline holds at most one sink (kwk::affine or a parametric sink)");
    static_assert(sink_count == 0 || sink_is_last,
                  "[KWK] - the sink is the pipeline's terminal stage : nothing may follow it");
    static_assert(continuous_prefix,
                  "[KWK] - the continuous quantizer is the front gate : only the leading stage may "
                  "be continuous");
    static_assert(continuous_count <= 1,
                  "[KWK] - at most one continuous stage (kwk::floor / kwk::ceil / kwk::round / "
                  "kwk::nearest or a continuous_t carrier) may sit in a pipeline");

    // ── the chain ──
    // The stage values, left to right, the trailing base carrier last when present. Values (not
    // types) : a `kwk::halo` boundary carries its caller-provided rule, and a pipeline obtained
    // by composition owns copies of its operands.
    kumi::tuple<Stages...> stages;

    constexpr pipeline() = default;
    constexpr pipeline(Stages... s) noexcept((std::is_nothrow_move_constructible_v<Stages> && ...))
        : stages {static_cast<Stages&&>(s)...}
    {
    }

    // ── the base property ──
    // The (logical) index origin : the trailing carrier's value, or the empty 0-based base. A
    // chain whose sole stage is the affine sink absorbs the base into the sink's constant
    // (`resolve`), so it is a property of the frame, not a stage of the chain.
    [[nodiscard]] constexpr base_type const& base() const
    {
      if constexpr(has_base) return kumi::back(stages);
      else
      {
        static constexpr base_type empty {};
        return empty;
      }
    }

    // The base origin as a single number, in the signed 64-bit domain : the (uniform) base extent
    // the `indexes` start and the `domain` window translation anchor on, 0 for the 0-based
    // default. The partial-indexing anchor reads the carrier's leaf directly in the (unsigned)
    // element-count domain instead, so a static origin wider than `index_type` anchors exactly on
    // every read path.
    [[nodiscard]] constexpr std::int64_t base_origin() const
    {
      if constexpr(has_base) return static_cast<std::int64_t>(get<0>(base().self()));
      else return std::int64_t {0};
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

      The base origin (the `base` property) is applied before the sink on every path :
        - when the affine sink is the chain's sole stage (nothing of any kind sits between the
          entry and the sink), the base is folded into the sink's constant —
          `positioned_dot(pos, stride) - base_offset(base, stride)`, algebraically the same as
          subtracting the base per leaf before the dot (the fold is a linear map), as a single
          scalar subtraction after the fold so the common affine pipeline never translates a
          leaf. The constant is compile-time for a static base.
        - otherwise the base is applied per leaf to the coordinate the first physical-coordinate
          stage receives (see `run`) : the quantizer snaps before the shift (the historical
          continuous -> shift order), and the boundary and the parametric curve both map the
          *physical* coordinate, so they must see the base already applied.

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
      if constexpr(base_foldable)
      {
        // Case A : the base folded into the affine fold's constant. The sink's physical-coordinate
        // contract holds — `positioned_dot(pos, stride) - base_offset` equals
        // `positioned_dot(pos - base, stride)` — with the origin absorbed in the scalar `c`.
        return static_cast<kwk::config::position_type>(
            kwk::__::positioned_dot(KWK_FWD(pos), stride) - __::base_offset(base(), stride));
      }
      else return static_cast<kwk::config::position_type>(run<0>(KWK_FWD(pos), shape, stride));
    }

  private:
    // Fold the stages left to right. The trailing base carrier is a property, not a stage : it is
    // skipped. On a chain that carries a base without the constant fold (case B) the base is
    // applied at stage `continuous_count` — just after the continuous front gate (absent when
    // the count is 0), just before the first stage that maps the physical coordinate (a
    // boundary, the parametric sink). The front-gate mandate (a unique leading continuous
    // stage) makes the count the index of the first physical-coordinate stage.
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
        if constexpr(__::is_base_v<stage_t>) return run<I + 1>(KWK_FWD(pos), shape, stride);
        else if constexpr(has_base && I == continuous_count)
        {
          auto const p = __::apply_base(KWK_FWD(pos), base());
          if constexpr(kwk::is_traversal_v<stage_t> && !kwk::is_parametric_v<stage_t>)
            return run<I + 1>(cfg(p, stride), shape, stride);
          else return run<I + 1>(cfg(p, shape), shape, stride);
        }
        else if constexpr(kwk::is_traversal_v<stage_t> && !kwk::is_parametric_v<stage_t>)
          return run<I + 1>(cfg(KWK_FWD(pos), stride), shape, stride);
        else return run<I + 1>(cfg(KWK_FWD(pos), shape), shape, stride);
      }
    }

  public:
    //================================================================================================================
    /**
      @brief The domain window of the pipeline.

      The identity region (`{ base, box }`) the whole pipeline maps to itself — the innermost
      boundary's window (the widened halo for `extend<N>` or `halo`), or the plain extent
      `[0, E)` when no boundary stage precedes the traversal, translated by the base into the
      logical domain (a base-1 space reports `[1, E)`, a base-1 `extend<2>` reports
      `[-1, E + 3)`). A const member : a boundary's window may read its own (runtime) parameters,
      so it is reported off the stage *value*, not the stage type.

      @tparam Shape the shape the domain is reported over.
      @param shape the shape.
      @return the `kwk::window` of the pipeline's identity region.
    **/
    //================================================================================================================
    template<kwk::concepts::shape Shape> constexpr auto domain(Shape const& shape) const
    {
      return base_translated(stage_domain<sizeof...(Stages) - 1>(shape));
    }

    //================================================================================================================
    /**
      @brief The enumerable index range of one dimension.

      The box of the pipeline's domain window — the plain extent `[0, E)` for the default chain
      and the widened halo for `extend<N>` — enumerated from the base's starting point: a
      base-1 (fortran) space enumerates `[1, E + 1)` rather than `[0, E)`, so a nested
      `->indexes(d)` scan walks the logical index space directly (position `b` reads physical
      `b - base`, exactly as `operator[]` does).

      @tparam Dim the (integral) dimension descriptor.
      @tparam Shape the shape the domain is reported over.
      @param dim the dimension.
      @param shape the shape.
      @return the `kwk::slicer` enumerating `dim`'s logical indices.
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
      // The base origin is the starting point of the enumeration (one uniform extent, broadcast
      // over the flat leaf count; the 0-based default starts at 0, as before), read in the signed
      // 64-bit domain so a base wider than `index_type` enumerates from its exact origin. The stop
      // stays in that same domain end to end : a base-anchored stop can sit one past the index
      // domain (base + extent > INT_MAX), past the narrow index_type the elements themselves still
      // fit in — the slicer's iteration state and its composition both carry it.
      auto const b    = base_origin();
      auto const stop = b + static_cast<std::int64_t>(len);
      return kwk::slicer {b, stop, kwk::fixed<1>};
    }

  private:
    // Walk backward from the (mandatory, terminal) traversal over the boundary-only stages : the
    // domain the chain exposes is the innermost boundary's window. A non-boundary stage (the
    // continuous quantizer, an adapter, the base carrier) is an origin/type-only remap, so the
    // plain extent `[0, E)` is reported when the walk leaves the boundary prefix. The window is
    // read off the stage *value* : a boundary may carry runtime parameters (a dynamic ghost width)
    // its window depends on, and a static rule's window is reachable through the value just the
    // same.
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

    // The base origin translated into the logical domain : the identity region is where the whole
    // pipeline (base included) maps a coordinate to itself, so the window the chain reports is
    // shifted by the base (one uniform extent, broadcast over the window's leaves).
    template<typename W> constexpr auto base_translated(W w) const
    {
      if constexpr(has_base)
      {
        auto const b = base_origin();
        auto const wb =
            __::map_position(w.base, [ b ](auto&& x) { return static_cast<std::int64_t>(x) + b; });
        return kwk::window {wb, w.box};
      }
      else return w;
    }
  };

  // The trailing base carrier argument (at most one, last) deduces with the stage values :
  // `pipeline {affine, base_t<1>{}}` deduces `pipeline<affine_t, base_t<1>>`, a stage-only pack
  // the plain (0-based) chain.
  template<typename... Stages> pipeline(Stages&&...) -> pipeline<std::remove_cvref_t<Stages>...>;

  namespace __
  {
    // Split an operand of `operator|` into a tuple of STAGE values : a bare stage is wrapped by
    // value (so a `halo`-built boundary keeps its rule), an already-composed pipeline is copied
    // whole minus its base carrier (the base is the chain's frame property, re-attached by the
    // composition from the left operand). The operator concatenates these tuples and
    // reassembles the chain.
    template<typename T> constexpr auto to_core_tuple(T const& t)
    {
      if constexpr(kwk::__::is_pipeline_v<T>)
      {
        // The core prefix, the trailing carrier stripped : the full-range extract (the
        // baseless case) yields the stage tuple unchanged.
        using p_t = std::remove_cvref_t<T>;
        return kumi::extract(t.stages, kumi::index<0>, kumi::index<p_t::core_size>);
      }
      else return kumi::tuple {t};
    }
  }

  //====================================================================================================================
  /**
    @ingroup accessor
    @brief Composes two stages (or whole pipelines) with `|`, in std::ranges style.

    `left | right` concatenates the chains : the left operand's stages are followed by the right
    operand's. The composed base is the left operand's (the base is a property of the chain's
    entry domain, and the composition's entry is the left chain's). The composed validity is
    checked the moment the resulting `kwk::pipeline` type is instantiated (one sink, sink last, a
    unique continuous front gate), so a non-composing pipe fails at compile time carrying the
    reason.

    Defined in `kwk::__` (the namespace of the stage types) so ADL finds it for bare and piped
    operands alike, then re-exported in `kwk` for `pipeline | pipeline`. It returns the composed
    `kwk::pipeline`.
  **/
  //====================================================================================================================
  namespace __
  {
    template<typename L, typename R> constexpr auto operator|(L const& lhs, R const& rhs)
    {
      using base_type  = __::pipe_base_t<L>;
      auto const chain = kumi::cat(__::to_core_tuple(lhs), __::to_core_tuple(rhs));
      return kumi::apply(
          [ & ](auto&&... s)
          {
            if constexpr(!std::is_same_v<base_type, base_t<>>)
            {
              // The composed base is the left operand's, re-attached as the chain's last
              // element (the frame property of the composed chain's entry domain).
              auto const base = base_type {kumi::back(lhs.stages)};
              return kwk::pipeline<std::remove_cvref_t<decltype(s)>..., base_type>(KWK_FWD(s)...,
                                                                                   base);
            }
            else return kwk::pipeline<std::remove_cvref_t<decltype(s)>...>(KWK_FWD(s)...);
          },
          chain);
    }
  }

  using kwk::__::operator|;
} // namespace kwk
