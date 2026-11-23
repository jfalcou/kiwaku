# Mathematical Foundations
<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_arch_foundations Mathematical Foundations

# Mathematical Foundations

Kiwaku takes Grothendieck's way of structuring "the data of a space" as the organizing principle
for container design. Each claim below is a standard result; pointers to sources are given at the end.

## Categories and functors

A **category** \f$\mathcal{C}\f$ has **objects** and **morphisms** between them, closed under
identity and composition. A **functor** \f$F : \mathcal{C}\to\mathcal{D}\f$ maps objects and
morphisms while preserving composition. Relevant categories are those of sets, types, or "data shapes."

## Strictly positive types and containers

A **strictly positive type** is built only from:

- constant types \f$K\f$, type variables \f$X_i\f$,
- **sums** \f$U+V\f$ and **products** \f$U\times V\f$,
- constant exponentials \f$K\Rightarrow U\f$,
- (optionally) least/greatest fixed points \f$\mu X.U\f$, \f$\nu X.U\f$.

A type that, *at the outer shape level*, does not recursively **refer to itself** — the
type-theoretic meaning of KIWAKU's "a collection type that does not refer to itself."

A **container** is the canonical representation of such types as a pair of a **shape** set \f$S\f$
and an \f$S\f$-indexed family of **position** sets \f$P\f$:

\f$\llbracket S\triangleright P\rrbracket(X) \;=\; \sum_{s:S}\,\prod_{p:P(s)} X \;=\; \{\,(s,\,f)\mid s:S,\ f:P(s)\to X\,\}.\f$

A shape \f$s\f$ selects "how many slots", the family \f$P(s)\f$ names the slots, and each slot is
filled with an \f$X\f$. Lists, arrays, matrices, trees all arise this way.

This is the formal home of Kiwaku's `shape ∘ kind`: the *positions* are the index set, the *fiber
type* \f$X\f$ is the `kind`, and the storage size is the cardinal of the product of extents.

## Fiber bundles

A **fiber bundle** \f$F \to E \overset{\pi}{\to} B\f$ is a continuous surjective **projection**
\f$\pi\f$ from a **total space** \f$E\f$ onto a **base space** \f$B\f$, such that every base
point has a neighborhood \f$U\f$ with a homeomorphism (**local trivialization**)
\f$\pi^{-1}(U)\ \cong\ U\times F\f$.

\f$F\f$ is the **fiber**; all fibers look like \f$F\f$, but the bundle may be globally *twisted*
(the Möbius band over the circle is the canonical example). A **section** is a map
\f$\sigma : B \to E\f$ with \f$\pi\circ\sigma = \mathrm{id}_B\f$.

Grothendieck generalized bundles into **fibered categories** (a family of objects varying over a
base). A bundle whose fiber is a vector space is a **vector bundle**; globally \f$B\times F\f$ is
**trivial**.

## Presheaves and sheaves

A **presheaf** on a space/site \f$X\f$ assigns to every open set \f$U \subseteq X\f$ a set of
**sections** \f$F(U)\f$, together with **restriction** maps for \f$V\subseteq U\f$.

A **sheaf** is a presheaf whose compatible local sections **glue** uniquely: given an open cover
\f$\{U_i\}\f$ of \f$U\f$:

1. (locality) two sections agreeing on every \f$U_i\f$ are equal;
2. (gluing / descent) local sections agreeing on overlaps assemble into a unique global section.

The **stalk** at \f$p\f$ is the direct limit over neighborhoods of \f$p\f$:
\f$F_p \;=\; \varinjlim_{p\,\in\,U}\, F(U).\f$
Elements are **germs**. A **global section** is an element of \f$F(X)\f$.

The "open sets + covers" structure is a **site** with a **Grothendieck topology**; the sheaf
condition becomes **descent** along covering families.

## How the two meet (Kiwaku's stance)

A **fiber bundle** has one fixed fiber type over the whole base; a **sheaf** lets the data over
points be *finer and glued*. Kiwaku uses both, with the current implementation being a **trivial
fiber bundle** and the full **sheaf** being in progress (sheaf WIP):

- **Uniform / fiber-bundle mode** — every field shares the same shape/fiber; SoA storage; trivial bundle \f$B\times F\to B\f$
- **Sheaf mode (WIP)** — fields have *different* shapes and sizes; jagged / Iliffe-orientation;
  proper gluing axioms via boundary conditions of subspaces

The **accessor** plays the role of the topology / section-resolving machinery (coordinate →
boundary → interpolate → resolver). The **builder** plays the role of *descent* — assembling
a global collection from compatible local specifications. The **Grothendieck topology** lives
in the **layout + boundary conditions**, not in the options bag.

## References

- A. Grothendieck, *Sur quelques points d'algèbre homologique* (Tohoku, 1957)
- R. Hartshorne, *Algebraic Geometry*, Springer GTM 52, 1977, ch. II
- nLab: *[sheaf](https://ncatlab.org/nlab/show/sheaf)*, *[presheaf](https://ncatlab.org/nlab/show/presheaf)*, *[stalk](https://ncatlab.org/nlab/show/stalk)*
- Wikipedia, *[Fibre bundle](https://en.wikipedia.org/wiki/Fibre_bundle)*
- M. Abbott, T. Altenkirch, N. Ghani, *Containers: Constructing Strictly Positive Types*, Theor. Comput. Sci. 342 (2005) 3–27

Continue to \ref kwk_arch_blob "the total space".
