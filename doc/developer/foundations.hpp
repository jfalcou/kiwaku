//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#error This file is for documentation only - DO NOT INCLUDE

//! @page kwk_dev_foundations Mathematical foundations
//!
//! The component names of **KIWAKU** come from two theories: the containers of type theory and the
//! fiber bundles of geometry. Fiber, bundle, section, and trivialization are among these names.
//! Each component is named after a notion of one of these theories. These notions are defined as
//! in the [references](@ref kwk_dev_foundations_references).
//!
//! @section kwk_dev_foundations_categories Categories and functors
//!
//! A category \f$\mathcal{C}\f$ has objects and morphisms between them, with an identity on each
//! object and an associative composition. A functor \f$F : \mathcal{C} \to \mathcal{D}\f$ maps
//! the objects and the morphisms of \f$\mathcal{C}\f$ to those of \f$\mathcal{D}\f$, and preserves
//! identities and composition. The categories used here are the category of sets and the category
//! of types.
//!
//! @section kwk_dev_foundations_containers Containers
//!
//! A strictly positive type is built from the following types and operations:
//!
//! - constant types \f$K\f$.
//! - type variables \f$X_i\f$.
//! - sums \f$U + V\f$.
//! - products \f$U \times V\f$.
//! - exponentials by a constant \f$K \Rightarrow U\f$.
//! - the fixed points \f$\mu X.U\f$ and \f$\nu X.U\f$.
//!
//! Lists, arrays, matrices, and trees are strictly positive types.
//!
//! A container \f$S \triangleright P\f$ is a set of shapes \f$S\f$ with, for each shape
//! \f$s \in S\f$, a set of positions \f$P(s)\f$. Its extension is the functor
//!
//! \f[
//!   [\![ S \triangleright P ]\!](X) = \sum_{s \in S} \prod_{p \in P(s)} X
//!                                   = \{\, (s, f) \mid s \in S,\ f : P(s) \to X \,\}.
//! \f]
//!
//! An element of \f$[\![ S \triangleright P ]\!](X)\f$ is a shape and a value of \f$X\f$ at each
//! position of that shape. Every strictly positive type is the extension of a container (Abbott,
//! Altenkirch, and Ghani, 2005).
//!
//! A **KIWAKU** collection is such an element:
//!
//! - its shape is a tuple of extents \f$s = (n_0, \dots, n_{d-1})\f$.
//! - its positions are the points of the box
//!   \f$P(s) = \{0, \dots, n_0 - 1\} \times \dots \times \{0, \dots, n_{d-1} - 1\}\f$.
//! - its element type \f$X\f$ is its kind.
//! - it has \f$|P(s)| = \prod_k n_k\f$ elements.
//!
//! **KIWAKU** builds its collections without the fixed points, so no collection type refers to
//! itself. Such a type is non-self-referential.
//!
//! When the kind is a product \f$X = X_0 \times \dots \times X_{n-1}\f$, the extension has two
//! isomorphic forms,
//!
//! \f[
//!   \prod_{p \in P(s)} (X_0 \times \dots \times X_{n-1})
//!   \ \cong\ \prod_{p \in P(s)} X_0 \times \dots \times \prod_{p \in P(s)} X_{n-1}.
//! \f]
//!
//! The left side is an array of structures, and the right side a structure of arrays. A
//! collection's storage order selects one of them, or a blocked form between the two.
//!
//! @section kwk_dev_foundations_bundles Fiber bundles
//!
//! A fiber bundle \f$F \to E \xrightarrow{\pi} B\f$ is a continuous surjection \f$\pi\f$ from a
//! total space \f$E\f$ onto a base space \f$B\f$, such that every point of \f$B\f$ has a
//! neighborhood \f$U\f$ with a homeomorphism
//!
//! \f[
//!   \varphi : \pi^{-1}(U) \to U \times F
//! \f]
//!
//! that commutes with the projections onto \f$U\f$. The space \f$F\f$ is the fiber, and
//! \f$\varphi\f$ is a local trivialization. The bundle is trivial when \f$E = B \times F\f$. A
//! bundle that is not trivial is twisted: the M&ouml;bius band over the circle is the usual
//! example. A section is a map \f$\sigma : B \to E\f$ with \f$\pi \circ \sigma = \mathrm{id}_B\f$,
//! which assigns to each point of the base one point of the fiber over it.
//!
//! A vector bundle is a bundle whose fiber is a vector space.
//!
//! A fibered category generalizes a bundle to a family of objects that varies over a base
//! category.
//!
//! @section kwk_dev_foundations_sheaves Presheaves and sheaves
//!
//! A presheaf \f$\mathcal{F}\f$ on a space \f$X\f$ assigns a set of sections \f$\mathcal{F}(U)\f$
//! to every open set \f$U \subseteq X\f$, and a restriction map
//! \f$\mathcal{F}(U) \to \mathcal{F}(V)\f$ to every inclusion \f$V \subseteq U\f$. A sheaf is a
//! presheaf that satisfies two conditions for every open cover \f$\{U_i\}\f$ of an open set
//! \f$U\f$:
//!
//! - locality: two sections over \f$U\f$ that agree on every \f$U_i\f$ are equal.
//! - gluing: sections over the \f$U_i\f$ that agree on every overlap \f$U_i \cap U_j\f$ are the
//!   restrictions of one section over \f$U\f$.
//!
//! The stalk of \f$\mathcal{F}\f$ at a point \f$p\f$ is the direct limit of the sections over the
//! neighborhoods of \f$p\f$,
//!
//! \f[
//!   \mathcal{F}_p = \varinjlim_{p \in U} \mathcal{F}(U),
//! \f]
//!
//! and its elements are germs.
//!
//! A site is a category with a Grothendieck topology. This topology defines which families of
//! morphisms are covers. On a site, the sheaf condition is descent along the covering families.
//!
//! @section kwk_dev_foundations_components Notion of each component
//!
//! | Component | Entity | Notion | Reading |
//! |-----------|--------|--------|---------|
//! | shape | `kwk::__::shape_t` | the shape \f$s\f$ of a container | its extents define the box of positions \f$P(s)\f$ |
//! | kind | `kwk::__::kind_option` | the type \f$X\f$ of a container, the fiber \f$F\f$ of a bundle | the type of the value at each position |
//! | storage | `kwk::__::blob_t` | the memory of the base space | the bytes of a region, without any structure |
//! | block levels | `kwk::__::region_t` | the structure of the base space | the numbers of elements at which the fields of a record alternate in the region |
//! | layout | `kwk::__::layout_t` | a local trivialization | the box \f$U\f$ of the positions and the stride, the linear map from \f$U\f$ to the slots of the region |
//! | fiber | `kwk::__::fiber_t` | the fiber \f$X_I\f$ of the bundle of one field | the type of a field and the byte at which its values start |
//! | bundle | `kwk::__::bundle_t` | a product of fibers | the fibers of the fields of a record |
//! | collection | `kwk::collection` | a section | one value of the kind at each position |
//! | view | `kwk::view` | the restriction of a section | the same values over a box \f$U' \subseteq U\f$ |
//! | field view | `kwk::get` | the projection onto the fiber \f$X_I\f$ | the field \f$I\f$ of each element |
//! | accessor | `kwk::pipeline` | a map from \f$\mathbb{Z}^d\f$ or \f$\mathbb{R}^d\f$ into \f$P(s)\f$ | a position outside the box, or a real one, resolved to a position of the box |
//! | builder | `kwk::builder` | gluing | one collection assembled from options that agree |
//!
//! Four names depart from the notion they come from:
//!
//! - the library's base space is the memory region with its block levels, and every table
//!   layout maps positions into this region. In a collection's bundle, the points of \f$B\f$ are
//!   the positions \f$P(s)\f$, and the region stores the value of the section at each position.
//! - a `kwk::fiber` describes one field of a record, by its type \f$X_I\f$ and the byte at which
//!   its values start, whereas the fiber \f$F\f$ of a collection's bundle is the kind \f$X\f$ of
//!   this collection.
//! - a layout is the part of a trivialization that maps the box into the region. The functions of
//!   `kiwaku/utility/topology/trivialization.hpp` compute the byte offsets of each field, and the
//!   bundle and the region call these functions.
//! - a collection's topology is the fiber of a scalar kind or the bundle of a record, which maps a
//!   slot to bytes: it defines no family of open sets.
//!
//! @section kwk_dev_foundations_scope Part of the theory the library implements
//!
//! Every record field shares the shape of its collection, so each collection's bundle is trivial:
//! \f$E = P(s) \times X\f$, with one fiber type over every position. A collection whose
//! fields have shapes of their own, a jagged array for instance, is a sheaf that is not a trivial
//! bundle, and the library does not implement it.
//!
//! @section kwk_dev_foundations_references References
//!
//! - A. Grothendieck, *Sur quelques points d'alg&egrave;bre homologique*, Tohoku Mathematical
//!   Journal, 1957.
//! - R. Hartshorne, *Algebraic Geometry*, Springer GTM 52, 1977, chapter II.
//! - M. Abbott, T. Altenkirch, and N. Ghani, *Containers: Constructing Strictly Positive Types*,
//!   Theoretical Computer Science 342, 2005, pages 3 to 27.
//! - nLab, [sheaf](https://ncatlab.org/nlab/show/sheaf),
//!   [presheaf](https://ncatlab.org/nlab/show/presheaf), and
//!   [stalk](https://ncatlab.org/nlab/show/stalk).
//! - Wikipedia, [Fiber bundle](https://en.wikipedia.org/wiki/Fiber_bundle).
