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
#include <kiwaku/utility/accessor/associative.hpp>
#include <kiwaku/utility/accessor/boundaries/extensions.hpp>
#include <kiwaku/utility/accessor/boundaries/restrictions.hpp>
#include <kiwaku/utility/accessor/pipeline.hpp>
#include <kiwaku/utility/accessor/quantizers.hpp>
#include <kiwaku/utility/accessor/space.hpp>
#include <kiwaku/utility/accessor/traversal/affine.hpp>
#include <kiwaku/utility/accessor/traversal/parametric.hpp>
#include <kiwaku/utility/modifiers/slicer.hpp>

#include <kumi/kumi.hpp>

#include <concepts>
#include <cstddef>
#include <type_traits>
#include <utility>

namespace kwk
{
  // The two family tables below are line comments (not a block comment) on purpose : clang-format
  // reflows block-comment text to the column limit and would break the table rows, while it never
  // touches line comments inside a real clang-format off/on region.
  // clang-format off
  //! | Family | Symbols | Input (one call) | Returns (one call) | Exposes | Notes |
  //! |---|---|---|---|---|---|
  //! | affine sink, default | `kwk::affine` | coord and the stride, from the container | flat offset, element reference | writable pipeline | a real index is quantized by the continuous front gate when present, truncated onto the lattice otherwise (the finite space); no base parameter, a shifted origin is supplied by shifted_base; row, column and padded orders differ in the stride |
  //! | parametric sink | `kwk::morton`, `kwk::hilbert` | integer coord; extents read from the shape | linear offset, element reference | writable pipeline | never reads the stride; blocked, triangular and banded layouts fit, and only banded and triangular need a validity test |
  //! | continuous gate | `kwk::continuous` = `kwk::floor` / `kwk::ceil` / `kwk::round` / `kwk::nearest` (or a callable) | real coord | the quantized coord | real coordinates | the front gate for real input : the quantizer snaps each real leaf onto the lattice; it comes first in the chain |
  //! | coordinate adapter | shifted_base, stretch, flip, transpose, slice, step, broadcast, project, reshape, block_split, matrix, normalize | coord | transformed coord | writable pipeline | rank changes only for reshape, project and slice-drop; the affine sink fuses some into strides |
  //! | restriction boundary | clamp, wrap, mirror, constant, zero | coord over the per-axis half-open domain [lo, hi); the value fills take the coord and the inner access | coord inside the domain; the value fills return a value | writable pipeline; the value fills expose a read-only view | clamp projects into the domain, wrap folds periodically, mirror reflects; constant and zero are the restrictive value fills (zero = constant at 0) |
  //! | extension boundary | extend<N>, halo, extrapolate | coord over the widened domain; extrapolate takes the coord and the inner access | coord inside the widened domain; extrapolate returns a value | writable pipeline; extrapolate exposes a read-only view | extend<N> and halo widen the valid interval by ghost cells (halo is the user rule); extrapolate is the extending value fill |
  //! | interpolator | `kwk::interpolator(kernel)` | real coord; kernel and inner accessor | a value | read-only view | linear, cubic and nearest kernels; also quantizes a continuous pipeline; sits outside the pipeline |
  //! | stencil | `kwk::stencil = ...` | integer coord; offsets, weights, inner accessor, and a boundary | a value | read-only view | runs the pipeline once per tap; the boundary is mandatory |
  //! | associator, second pipeline | `kwk::associator(f, capacity)` | the key, via its own operator[] | a slot reference (pointer or optional, for lookups) | own operator[](key); does not compose | f maps key to slot and owns collision handling, fixed at construction; resizing is external |
  //!
  //! | Stage | Adapter | Continuous | Restriction | Sink |
  //! |---|---|---|---|---|
  //! | Adapter | + fusable | x not the front gate | + | + fused into strides (affine) |
  //! | Continuous | + | x at most one | + | + |
  //! | Restriction | ~ keeps the lattice | x not the front gate | ~ per-axis or symmetric | + |
  //! | Sink | x terminal | x | x | x at most one |
  // clang-format on
  //====================================================================================================================
  /**
    @defgroup accessor Accessor
    @ingroup utility
    @brief The address pipeline : a coordinate flows through composable stages into one sink.

    The collection's `operator[]` is the pipeline's entry point. A coordinate enters on the left,
    passes through zero or more coordinate-to-coordinate stages, and reaches exactly one sink that
    turns it into a storage offset:

        coord -> [continuous?] -> [adapters...] -> [restriction?] -> sink

    Above, `?` marks an optional stage. Stages compose with `operator|`, in std::ranges style.
    The sink is mandatory, sits last, and stays unique. A pipe that does not compose is a
    compile error raised by a static_assert carrying the reason. From the assembled pipeline the
    collection reads three facts : the sink kind (affine or parametric), whether real coordinates
    are legal (a continuous quantizer guards the front), and whether the view is
    writable (no constant, zero or extrapolate boundary, interpolator or stencil in the chain).

    ## What each family takes and returns

    The family table (above) lists, per family, what one call takes and returns, what the stage
    exposes, and the notes on its behaviour.

    ## What may follow what

    The composition table (above) : rows name the pipeline stage, columns name the stage that
    follows it. `+` composes, `~` composes when the cell's condition holds and the compiler flags
    the pipe otherwise, `x` is a compile error, `-` composes and leaves the coordinate integer.
    Extension boundaries, the interpolator and the stencil wrap the pipeline rather than sitting
    in it, and the associator composes with nothing : it is a second, key-addressed pipeline.
    `kwk::table`, `kwk::view` and `kwk::generator` are the collection factories and stay
    orthogonal to addressing; `kwk::generator` fills its cells with a `kwk::callable` functor.

    Stages live in `utility/accessor` by family : `boundaries/restrictions`,
    `boundaries/extensions`, `traversal/affine` and `traversal/parametric`.
  **/
  //====================================================================================================================
} // namespace kwk
