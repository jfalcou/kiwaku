# Positions: shape & stride
<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_arch_shape_position Positions: *shape* & *stride*

# Positions: `shape` & `stride`

## What it is

**`kwk::shape<Dims...>`** describes the *extents* in each dimension. Each `Dims` is a compile-time
constant (static) or `kwk::_` (dynamic):

\code{.cpp}
kwk::shape<3, 4, kwk::_> s;   // two static dims and one dynamic
auto s2 = kwk::shape(2_c, 3, 4_c); // hybrid from sizes + _c literals
\endcode

Stores dimensions as a compressed hybrid tuple; exposes `size() = ∏ dims`, `ndim`,
`flat_ndim`, `get<I>`, equivalence/squeeze helpers.

**`kwk::stride<Dims...>`** describes the *step* in element units along each dimension. Key
invariant: **cosize** — the total memory interval spanned:
\f$\operatorname{cosize}(\mathtt{shape}, \mathtt{stride}) = 1 + \sum_{i=0}^{N-1}(\mathtt{shape}_i - 1)\cdot\mathtt{stride}_i.\f$

Given a `storage_order`, `to_stride(shape, order)` derives strides by exclusive scan.

## What it is mathematically

`shape` and `stride` jointly name the **positions** \f$P\f$ of the container:

- the **shape** \f$s\f$ is the position set itself — for N dimensions,
  \f$P(s)=\{0,\dots,s_0-1\}\times\cdots\times\{0,\dots,s_{N-1}-1\}\f$;
- the **stride** is the *lattice embedding* \f$(i_0,\dots,i_{N-1})\ \mapsto\ \sum_k i_k\,\mathsf{stride}_k.\f$

A **Z-module / monomial lattice** picture: shape gives the bounded box, stride the linear form
embedding into the base \f$\mathbb{Z}\f$. Row-major vs column-major are two standard bases;
an arbitrary `storage_order` generator enables transposed / permuted / (future) space-filling layouts.

**Stride does not decide access semantics** — that is the job of the `\ref kwk_arch_accessor "accessor"`.

## What it does

- **shape**: hybrid extents, `size()`, `ndim`, `flat_ndim`, comparison, `squeeze`, `reshape`, `add_rank`, `equivalent`
- **stride**: per-dim step, `cosize(shape)`, `to_stride(shape, order)`, `restride`, `get<I>`, comparison
- Together they form the **`layout`**: the pair the accessor and `operator[]` walk.

## How to implement it

**Status: implemented and largely complete.** `include/kiwaku/utility/layout/shape.hpp` and
`stride.hpp` provide the classes, deduction guides, and layout helpers.

**Notes and open work.**

1. Verify `size()` against `flat_ndim` semantics for tiled kinds.
2. Confirm `squeeze`/`equivalent` are correct when a shape component is a product (tile).
3. `to_stride` for arbitrary `storage_order` uses a compile-time `generator` permutation —
   the hook for future space-filling strategies.
4. Static vs dynamic mixing must keep `cosize` a constant expression when fully static
   (so a `stack_blob<N, align>` can be chosen by the builder).

Continue to \ref kwk_arch_layout "the fiber: layout".
