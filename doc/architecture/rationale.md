# Rationale
<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_arch_rationale Rationale

The design decisions that carry KIWAKU, and why. If one of these changes, the
architecture pages and the public API change with it.

## A collection is a bag of options

`kwk::collection<Opts...>` inherits its options by EBO: a collection *is* its component
pack (storage, layout, kind, accessor, ...). Slices, tiles and sub-views are rebuilt by
running the builder again on the resolved options, so a view of a view stays cheap and
correctly typed, and every derived object is a plain aggregate.

**Why**: the user-facing object, its options and its type are one thing; there is no
separate descriptor to keep in sync, and every component is reachable from any derived
object through the inherited bag.

## The layout is a construction-time fact

A collection stores `(shape, stride)`, not a storage order. The order (`order::soa`,
`order::aos`, an arbitrary generator) is consumed once, at construction, to derive the
strides through `to_stride`.

**Why**: an order is a way of *making* strides, not a property of the made thing;
storing it would duplicate what the strides already carry and would have to be
propagated through every slice and view.

## One index domain, byte steps live in the fibers

All fibers of a product kind share one shape and one set of element strides (one index
domain); each fiber bakes only its byte facts (leaf size and alignment) into its type.
The bundle is the single type-reading driver of the read path: no order, no
interleaving flag and no blocked/tiled special-casing below the topology layer.

**Why**: an address is (shared geometry) × (per-fiber byte facts); making the fibers
self-describing turns the read path into one dot product that never re-derives layout.

## SoA by default for product kinds

A product `kind` defaults to the SoA regime: the bundle carries one fiber per flattened
leaf, and the split happens at the product's outer boundary only (a nested field is one
interleaved fiber of its whole struct type). AoS is an opt-in storage order.

**Why**: per-field contiguity is the common performance case and makes `get<I>` a
contiguous view; the same bundle collapses to the byte-identical AoS layout when the
order asks for it.

## The accessor is a pipeline of stateless stages

`kwk::pipeline<Stages...>` resolves a logical position to a flat index: an ordered,
stateless chain of stages (continuous → boundary → traversal sink, the base origin a frame
property) composed
with `operator|`, where each stage is an empty tag whose only decision is its type. The
pipeline owns no storage and never writes.

**Why**: access policies become composable, substitutable values rather than modes of
the container; the write path reuses the exact same resolution, so read and write cannot
disagree.

## Two addressing modes, one slot

A space is either indexable (position → coordinate stages) or associative (key → finder
stage); the mode is decided by the accessor's single addressing slot and is mutually
exclusive per space.

**Why**: the shell's `operator[]` is generic and looks identical on both; classifying
by the option pack (does the bag carry a finder?) keeps the dispatch honest.

## Function-backed spaces own no memory

The `kwk::generator` factory builds a space from a callable: the value terminal is the
packed function and the collection carries no blob. A `kwk::view` is the borrowing sibling
of the same shape: it reads an existing region without owning it, including another
collection passed as `kwk::source` (an optional `kwk::offset` anchoring it at a sub-view).

**Why**: lazy/derived spaces and borrowed views express the same "fiber over a base"
idea with different terminals; keeping the terminal outside the accessor keeps the
pipeline pure.
