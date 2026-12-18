# The Topology: accessor
<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_arch_accessor The Topology: *accessor*

# The Topology: `accessor`

## What it is

`kwk::pipeline<Stages...>` **resolves a logical position into a flat index** (a key, through the
finder, into the same flat index). It is a **fibre**: an ordered, stateless chain of *pipe-able
stage objects*, composed with `operator|` and assembled by the builder into the collection's
`accessor` component. The last stage is the *sink*; the stages before it are the *transforms*.

```
  indexable   :  coordinate  ->  [continuous]  ->  [base]  ->  [boundary]  ->  sink  ->  flat index
  associative :  key  ->  finder  ->  flat index
```

The pipeline ends in a flat index; the **value terminal** (the storage read for a memory-backed
space, the packed callable for a function-backed one) is a separate component of the collection's
pack, outside the accessor (see `\ref kwk_arch_collection "collection"`).

The accessor carries **no storage and no stage state**: its stages are mostly empty tags whose
only decision is carried in their type. One call is `resolve(pos, shape, stride) -> flat index`;
the pipeline never writes, and the collection's write path (memory-backed spaces only) runs the
same resolution and stores the value through the terminal.

Settings and strategies:

| stage | setting | strategies |
|---|---|---|
| continuous (front gate) | `kwk::continuous` | `kwk::floor`, `kwk::ceil`, `kwk::round`, `kwk::nearest`, or a `(pos, shape) -> pos` callable that returns integral coordinates |
| base (a frame property) | `kwk::base_index` | `kwk::c_index` (=0), `kwk::fortran_index` (=1) |
| boundary | `kwk::boundary` | `kwk::clamp`, `kwk::wrap`, `kwk::mirror`, `kwk::extend<N>` |
| sink | `kwk::traversal` | `kwk::affine` (default), `kwk::morton`, `kwk::hilbert` |
| finder (a separate slot) | `kwk::finder` | `kwk::associative(keys, fallback)` |

The function-backed callable is **not** a pipeline stage. The `kwk::generator` factory packs it,
via the `kwk::callable` bag option, as the collection's value terminal, invoked with the
pipeline's flat-index result; the chain itself contains no stage for it.

**Two addressing modes, mutually exclusive.** An *indexable* space resolves by position through
the pipeline; an *associative* space resolves by key through its finder, a separate pack slot
consulted in place of the pipeline. The two never share one space; see
`\ref kwk_arch_collection "collection"` for the concept split (`indexable_collection` vs
`associative_collection`).

## What it is mathematically

The accessor is the **topology / section machinery**: how the *abstract index domain*
(out-of-range, negative, base-offset, non-integral, or key-addressed) lands coherently in the
base space.

- **Continuous** stage (the front gate): `kwk::continuous = kwk::floor | kwk::round |
  kwk::nearest` snaps each real leaf onto the lattice before anything else sees it. Without the
  setting the space is the implicit finite one, integral positions only.
- **Base**: `kwk::base_index` supplies the origin as a property of the pipeline's frame (a
  trailing carrier on the accessor chain). It is applied before the first physical-coordinate
  stage, folded into the affine sink's constant when the sink receives the coordinate directly
  (`kwk::fortran_index` maps a 1-based logical coordinate onto physical `n - 1`).
- **Boundary** stage: *how to glue a position to the sheaf* when outside the open region. clamp
  (project to nearest), wrap (periodic fold), mirror (reflection), extend (widen the valid
  interval by ghost cells).
- **Sink**: the stage that turns the coordinate into the flat index. The affine sink is the
  standard lattice form \f$\operatorname{affine}(p,\ \mathsf{stride}) = \sum_k p_k\,\mathsf{stride}_k.\f$
  The parametric sinks (`kwk::morton`, `kwk::hilbert`) order the coordinates along a
  space-filling curve of the shape and never read the stride. A slice of such a collection reads
  the curve of the table it comes from, at the positions its placement gives.
- **Finder**: the *associative* map \f$\mathsf{Key} \to \text{index}\f$, the functor on keys
  instead of positions.

The accessor is the continuous/logical-to-discrete *descent*: it guarantees every requested
index (or key) yields a single, well-defined point (germ).

**Design invariants.**

- *Stride never determines access legality.* Stride only embeds memory; the accessor decides
  which positions are legal and how to reach them. Under the default affine sink the resolved
  index is the plain zero-based inner product \f$\sum_k p_k\,\mathsf{stride}_k\f$; the parametric
  sinks replace it with the space-filling-curve order of the shape.
- *Base offset is applied before the boundary.* The base origin (`kwk::base_index` provenance)
  is the pipeline's **frame property**, a logical-to-physical shift of the incoming position
  applied *before* any boundary (folded into the affine sink's constant when nothing sits
  between the base and the sink), so a boundary keeps its 0-based \f$[0,E-1]\f$ domain and the
  storage pointer is never shifted.

## What it does

- **Assembles the fibre**: the present continuous gate, the present boundary, and the sink, in
  that order; the base origin (when nonzero) rides the pipeline as its frame property, not a
  stage. A present finder routes keys through its own resolve in place of the pipeline. The
  function-backed callable is not piped in: it is packed beside the accessor as the value
  terminal.
- **`resolve(pos, shape, stride) -> position_type`**: the ordered read. Quantize the real
  coordinate (when a continuous gate is present), apply the base (the frame property), apply the
  boundary, run the sink, then hand the flat index to the collection's value terminal (the
  storage read, or the packed callable for a function-backed space).
- **`locate(pos, shape)`**: the stages before the sink alone, down to the 0-based coordinates the
  sink receives. A product collection in a blocked arrangement reads its elements from these
  coordinates and its stride, axis by axis, when its sink is affine and it has no finder.
- **Key reads/writes**: a position whose type is a *key* for a present finder is resolved
  through the finder's `resolve()` to the final flat index; the key read does not re-run the
  pipeline.
- **Derived topology**: `indexes(dim)`, the valid positions of one dimension, exposed through
  the collection shell (`collection->indexes(...)`).
- **Is a *setting***: users pick boundary/traversal/continuous/base_index/finder per collection
  in the options bag; a sub-view or field view carries the parent's assembled pipeline verbatim
  through `kwk::pipeline`.
- **Pipes**: a bare pipeline can be extended by `acc | kwk::clamp` etc.; the sink is the
  terminal stage, nothing may follow it (compile-time `static_assert`).

## How to implement it

**Status: implemented and compiling.** `utility/accessor/` provides the stages by family
(`boundaries/restrictions.hpp`, `boundaries/extensions.hpp`, `quantizers.hpp`,
`traversal/affine.hpp`, `traversal/parametric.hpp`, `associative.hpp`); `pipeline.hpp` assembles
and runs them; `settings/accessor.hpp` exposes the identifiers. Both compilers green.

**Notes and open work.**

1. The accessor is a **stateless fibre of empty tags**, with no `Storage` member; the addressing
   mode and all transform decisions live in the stage *types*, so the fibre is zero-cost and
   fully `constexpr`.
2. Boundaries are per-dimension total maps (\f$\mathbb{Z}\to[0,s)\f$) and `constexpr`.
   Product/tile positions are handled recursively.
3. Extension boundaries (`kwk::extend<N>`) widen the valid interval by ghost cells.
4. Base handling is a **pipeline frame property** (a trailing `__::base_t` carrier), never a
   storage pointer offset: the pointer stays put and the boundary domain stays 0-based.
5. The associative path (finder) is wired end to end: the collection's shell routes a key
   through the finder's `resolve()` to the flat index, and the value terminal produces the value.
6. `kwk::finder` is a build-time addressing mode, not a runtime store.

Continue to \ref kwk_arch_options "composition: options & builder".
