# The Containers: collection, table, view
<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_arch_collection The Containers: *collection*, *table*, *view*

# The Containers: `collection`, *table*, *view*

## What it is

The **user-facing objects** and their factories:

- **`kwk::collection<Opts...>`** — main container-view class: inherits its `options` via EBO
  as an aggregate; every collection *is* a bag of `(blob, shape, stride, kind, accessor…)`.
- **`kwk::table(...)`** — factory returning an **owning** container: deduces allocator, builds
  a view, constructs its cells and copies the source into them.
- **`kwk::view(source, ...)`** — factory returning a **non-owning** view: forbids allocator,
  wraps external memory via a `source` option.
- Traits: `table_t`, `view_t` alias generation; malformed option lists are deleted.

The core access protocol — scalar, product, slicer, tiler `operator[]`, plus `get<I>` for SoA
fields — goes through `layout() → accessor() → point` and rebuilds a `builder<collection>`
for sub-regions, so views of views stay cheap and correctly typed.

**Two addressing modes, mutually exclusive.** A collection addresses its storage either
*by position* (an **indexable** space, through a coordinate stage in its accessor fibre) or
*by key* (an **associative** space, through a finder stage). This is decided per space by the
accessor's single addressing stage:

- `indexable_collection` — positions: coordinate leaf; boundaries/interpolation apply. This is
  the classic table/view (e.g. `kwk::view(source, kwk::shape{...})`).
- `associative_collection` — keys: `kwk::finder = kwk::associative(keys, fallback)`; the fibre is
  just the finder stage (key → index → storage), with no position/neighbourhood semantics.
- `relational_collection` — kept as the plain `collection<T>` alias (deferred design).

The classification (`kwk::concepts::indexable_collection` / `associative_collection`) is done by
*which* resolver stage the accessor actually carries, never by the generic addressability
expression, so a space is exactly one of the two.

## What it is mathematically

A `collection` is the **global section** / **total object** obtained by assembling the local
`(layout, kind, accessor)` data over the base (`\ref kwk_arch_blob "blob"`):
\f$G(X)=\Gamma(X,F)\f$, the set of global sections of the fibered structure \f$F\f$.

- **`table`** = the **owning global section**: \f$E\f$ materialized.
- **`view`** = a **section** of a pre-existing object: same \f$\Gamma\f$, borrowed base.
- `get<I>` on a product kind = projection \f$\pi_I\f$ to the \f$I\f$-th fiber.
- Slicing/tiling = restricting the section to a sub-region \f$U'\subset U\f$.

The whole stack is **descent made concrete**: options → builder assemble the global section;
collection/view/table expose it; slices/tiles/`get<I>` are restriction and projection maps.

> **Precision on "sheaf" vs "fibered."** The current uniform/SoA regime is exact as a
> (trivial) fiber bundle — sound, but not yet the full sheaf. The gluing axioms via
> boundary conditions are the **sheaf WIP**. The proposed jagged regime (each field its
> own shape, Phase K) is closer to a **fibered category / Grothendieck construction** —
> a dependent / bigraded container.

## What it does

- **`view`**: `builder<collection>(options{source, opts...})` — non-owning.
- **`table`**: deduces allocator, builds, constructs the cells, and copies the source into them, for an owning collection.
- **`collection`**: holds options (EBO), exposes `layout()`, `accessor()`, `blob()`,
  resolves `(coords) → point`, rebuilds sub-regions.

## How to implement it

**Status: implemented and compiling.** `container/collection.hpp` and the test suite exercise
scalar, tuple/product, slicer, and tiler `operator[]` (mutable and `const` forms), plus
`get<I>` for SoA fields.

**Notes and open work.**

1. **Scalar `operator[]` is complete.** The full `layout → accessor → point → resolve` chain
   is live; slicers and tilers rebuild a `builder<collection>` for their sub-region.
2. **Sheaf/bundle regime is Phase K.** Shared-shape SoA is wired; per-field-shape is tracked
   in the \ref kwk_finalization_roadmap "Finalization Roadmap".
3. **`get<I>` assumes product kind.** Reinterprets the \f$I\f$-th field pointer; per-field
   shapes land with Phase K.
4. **Access-splitting helpers are live.** `indexes`, `retrieve`/`source_at` are implemented.
5. **Indexable vs associative is classified by the addressing stage.** `indexable_collection`
   and `associative_collection` (`concepts/collection.hpp`) fold the accessor's fibre: a
   coordinate stage → indexable, a finder stage → associative. The two are disjoint; both
   remain full collections (`relational_collection` aliases `collection<T>`, deferred).
   Runtime key reads on the shell are deferred to a concrete key-read user case.
6. **Deduction guides & malformed-option safety** are in place with `KIWAKU_DOXYGEN_INVOKED` guards.

For current status and next milestone, see the companion
**\ref kwk_finalization_roadmap "Finalization Roadmap"**.
