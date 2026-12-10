# The Fiber: layout
<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_arch_layout The Fiber: *layout*

# The Fiber: `layout`

## What it is

A **layout** is the pair \f$\mathsf{layout} = (\,\mathsf{shape},\ \mathsf{stride}\,)\f$ — the
bounded box of positions and the linear step embedding it into the base blob. It is what a
collection hands to its `\ref kwk_arch_accessor "accessor"` to resolve a logical position.

The collection `operator[]` decomposes access as:

\code{.cpp}
auto &&[l, r] = self.layout()[is...];          // the layout at this point
auto idx      = self.accessor()(kumi::tuple{is...}, l); // topology resolves it
\endcode

**geometry → topology**, applied in that order.

## What it is mathematically

A layout is precisely a **local trivialization** \f$\pi^{-1}(U)\ \cong\ U\times F\f$:

- the **shape** is the coordinate box \f$U\f$ (which positions exist)
- the **stride** is the linear embedding (affine chart) from \f$U\f$ into the base blob
- the **kind** is the fiber \f$F\f$

`(shape, stride, kind)` together realize \f$U\times F\f$ over the blob. When a slice or view
is taken, the collection recomputes a **new layout** — a new neighborhood \f$U'\f$ with its
own chart, still backed by the original blob.

For product kinds (SoA), the layout is duplicated per field via `make_scheme`'s per-field offsets.

## What it does

- Holds `(shape, stride)` and is turned into byte offsets by the accessor.
- Underlies `operator[]` (scalar and slicer forms): splits into layout to *resolve* and layout to *keep*.
- Is rederived by views/slices so every sub-region remains a faithfully described fiber.

## How to implement it

**Status: emergent.** No standalone `layout` class today; layout is the *combination* of
`shape` + `stride` as recomputed by slicing/tiling helpers, consumed in `collection.hpp`.

**Notes and open work.**

1. The `auto [l, r] = self.layout()[is...]` split into resolve/keep is live and tested.
2. `layout()` returns the pair consistently after every slice/tile.
3. Per-field layouts for product kinds: the SoA path is live; per-field *shapes* are Phase K.
4. Tiling: `operator[](tiler)` applies `t(self.layout())` — a block becomes a coarser lattice.

Continue to \ref kwk_arch_accessor "the topology: accessor".
