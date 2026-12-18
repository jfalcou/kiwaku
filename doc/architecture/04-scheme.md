# The Sheaf: bundle

<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_arch_scheme The Sheaf: *bundle*

# The Sheaf: `bundle`

## What it is

`kwk::bundle<Kind, Interleaving, Fibers...>` **carves a shared**
\ref kwk_arch_blob "blob" **into typed points.** Where a blob is "there is memory of this size,"
the bundle is "and here is *how* that memory is carved into per-leaf typed points." The
`Interleaving` names the arrangement the bundle paces the record under (a fact of the sheaf,
never of its leaves). The block levels of the region, innermost first, are the numbers of flat
elements at which its leaves alternate. The collection stores them beside the bundle, in its
`kwk::__::region_t`. The region of a flat record has none as a
structure of arrays, the level 1 as an array of structures, and its block in a blocked arrangement.
In an array of structures, each record has the layout of a C++ structure with the same fields in the
same order, its nested records and their padding included. A nested record over a nested shape has
one level per nested block. The
`Fibers...` are the per-leaf `fiber` types the bundle stores, each with its origin alone. There is
no `element` wrapper. A point is a leaf reference, the blob base plus the leaf's fiber origin plus
the index-dependent byte step the trivialization supplies.

Its central discriminator is whether the kind is a product type:

\code{cpp}
kumi::concepts::product_type<Kind>
\endcode

| `product_type<Kind>` | meaning | topology |
| --- | --- | --- |
| `false` | single homogeneous `kind` | the bare `fiber` (trivial / uniform) |
| `true` | `kind` is a product type | the `bundle`: one fiber per flattened leaf (SoA by default) |

## What it is mathematically

A **sheaf** assigns to every open region a set of sections and glues compatible local data. The
bundle turns the bare base \f$B\f$ into a **fibered structure**:

- **Uniform mode** (`product_type<Kind> == false`): every fiber is the single type \f$T\f$,
  giving the trivial fiber bundle \f$B\times T \to B\f$: sound, but not yet the full sheaf. The
  gluing axioms (compatible local sections over subspaces agreeing on overlaps) are built via
  boundary conditions and are *sheaf WIP*.
- **Product mode** (`product_type<Kind> == true`): the field
  \f$T \simeq T_0\times\cdots\times T_{n-1}\f$ splits into one fiber per flattened leaf, giving a
  genuine multi-fibered structure; the storage arrangement (SoA, AoS, or blocked AoSoA) is fixed
  at construction by the storage order.

The bundle organizes points over the shared blob. *Current regime*: *fiber-bundle* geometry
(one shared shape, one storage arrangement), with the byte geometry split: the per-leaf
origins live in the bundle's fibers; the index-dependent byte step and the region size live
in the trivialization (keyed on the record and the block levels). *Sheaf WIP*:
proper gluing axioms via boundary conditions of subspaces, built incrementally. *Phase K*:
each field with its own shape / extents (jagged / Iliffe-style), completing the fibered
category / Grothendieck construction.

## What it does

- Carves the shared blob into per-leaf typed points. The caller supplies the blob base and the
  element at read time, in one of two forms:
  - a flat slot of the region, which the block levels split into whole blocks and a rest.
  - the 0-based coordinates of the element and the stride of the space, each axis adding its own
    byte step.
  A collection with blocks reads by coordinates, and by slot when a finder or a curve gives the
  slot.
- Reads a view over a part of the region with the block levels of the region, whatever the shape
  and the stride of the view. The axes shorter than a block stay in the block the view starts in, and the
  others step whole blocks: any other view is refused.
- **Uniform mode**: the topology is the bare `fiber`, and `data(base)` returns the region pointer.
- **Product mode**: `data(base)` returns a per-leaf byte-pointer tuple, `get<I>(topology)` hands
  back the `I`-th fiber, and the per-leaf read resolves a leaf reference.
- Supplies the tuple / record protocol (`get<I>`, `operator<<`).

## How to implement it

**Status: implemented and compiling.** `include/kiwaku/utility/topology/bundle.hpp` defines the
bundle as a `kumi::tuple` product of its per-leaf fibers (a `kumi` record when the kind is a
flat labeled record: one fiber per top-level field, a tuple otherwise):

```cpp
template<typename Kind, typename Interleaving, typename... Fibers>
struct bundle_t : /* ... */, kumi::tuple<Fibers...> { /* ... */ };

template<typename Kind, typename Interleaving, typename... Fibers>
using bundle = bundle_t<Kind, Interleaving, Fibers...>;
```

- Lives in `kwk` (public). `get<I>(topology)` hands back the `I`-th fiber, whose `offset()` is
  the leaf's origin, and the per-leaf read launders the address in the fiber's `resolve`.
- A blob is an opaque byte region, and the **bundle** is the layer that carves it into typed points.
- The bundle is built by the single `make_bundle<E, Order>(shape, stride)` factory: one fiber per
  flattened leaf, each placed at its `origin`. `make_levels` computes the block levels of the
  region. A uniform
  (scalar) kind is the bare fiber `as_fiber_t<E>` at origin 0, never a bundle. The region's byte
  size is the trivialization's `region_bytes<E, Order>(shape, stride)` sizing fact, not part of the
  topology.

**Current and future split.** Today: *fiber-bundle* geometry, with the byte geometry split
between the fibers' origins and the trivialization's index-dependent step. The heterogeneous
direction: each field with its *own* shape/extents (jagged / Iliffe-style) is **Phase K**
(\ref kwk_finalization_roadmap).

Continue to \ref kwk_arch_kind "the type".
