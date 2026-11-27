# Architecture

<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_architecture Architecture

# Architecture

KIWAKU is a header-only, C++23 library for the **non-self-referential, mathematically grounded
representation of collection types**. Every collection is **described declaratively** as a
combination of typed settings; the storage type is derived from that description. The design is
modeled on Grothendieck-style constructions (sheaves, fibered structures, descent) and on the
categorical theory of *containers*.

These pages describe each building block under four headings:

1. *What it is* : the concrete C++ object.
2. *What it is mathematically* : the Grothendieck / category-theoretic notion it realizes.
3. *What it does* : behavior and responsibilities.
4. *How to implement it* : the concrete implementation, what exists, what is open.

## Layout of the space

```
collection / table / view ....... the user-facing globals (a "global section")
│  options ── builder ────────── the specification (& "descent")
│  layout (shape × stride) ..... the "fiber": where each field lives
│  accessor .................... the "topology": coordinate, boundary, interpolation
│  bundle ──carries──► offsets . the "sheaf": per-field points over a shared blob
│  blob ........................ the "total space / base object": raw memory
```

| Kiwaku | Grothendieck / categorical notion |
| --- | --- |
| `blob` | base space / total space object `E` |
| `point` (kind + byte offset) | a *stalk* / *germ* at a single point |
| `bundle` | the *fibered structure*: per-field offset map over a shared blob (gluing via boundary conditions — WIP) |
| `kind` | the *strictly positive (container) type*: the fiber type `X` |
| `shape` / `stride` | the **positions** `P_s` and their embedding |
| `layout` | the **fiber** \f$F\f$ / local trivialization \f$U\times F\f$ |
| `accessor` | the **topology / section-resolution** |
| `options` + `builder` | **descent**: local specs → global object (topology lives in layout + boundary conditions) |
| `collection` / `table` / `view` | the **total object / global section** |

## Reading order

- \subpage kwk_arch_foundations
- \subpage kwk_arch_blob
- \subpage kwk_arch_element
- \subpage kwk_arch_scheme
- \subpage kwk_arch_kind
- \subpage kwk_arch_shape_position
- \subpage kwk_arch_layout
- \subpage kwk_arch_accessor
- \subpage kwk_arch_options
- \subpage kwk_arch_collection
- \subpage kwk_arch_rationale

Chapters are ordered pedagogically (blob → element → bundle → …). Implementation dependency is
the reverse. All layers are implemented, tested and wired together; the remaining work is
tracked in the separate \ref kwk_finalization_roadmap "Finalization Roadmap".
