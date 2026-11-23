# The Type: kind
<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_arch_kind The Type: *kind*

# The Type: `kind`

## What it is

`kind` names the **type of the elements** of a collection. Written with `kwk::kind` and
`as<T>()`:

\code{.cpp}
kwk::table(kwk::shape = 4_c, kwk::kind = kwk::as<double>());  // 4-vector of double
kwk::kind = kwk::int32;                                       // shorthand for as<std::int32_t>()
\endcode

Stored as `kwk::__::kind_option<T>` with `element_type = T`, `itemsize = sizeof(T)`.
Ready-made: `real32`, `real64`, `int8` … `uint64`. For product types (`kumi` record),
components are the "fields" addressed by `kumi::element_t<I, T>`.

SoA splits the product at its **outer** boundary only: a nested field is laid out as
one interleaved fiber of its whole struct type, not sub-split into leaves.

## What it is mathematically

`kind` is the **fiber type** \f$X\f$ of the construction — the strictly positive type the
collection is "made of." In the container reading
\f$\llbracket S\triangleright P\rrbracket(X) = \sum_{s:S} \prod_{p:P(s)} X,\f$
`kind` supplies exactly the \f$X\f$: the datum placed into every position.

For a **product type** \f$X = X_0\times\cdots\times X_{n-1}\f$, the container theorem gives
two dual representations:

- **AoS** — store \f$(X_0,\dots,X_{n-1})\f$ contiguously per position
- **SoA** — store one array per \f$X_i\f$

Kiwaku's uniform-vs-sheaf split realizes the **SoA / fibered** side: one fiber per *outer*
field, each possibly a whole struct.

## What it does

- Names the element type \f$T\f$; lets the builder compute storage (`sizeof`, alignment, per-field flattening).
- Distinguishes scalar vs product (record) kinds; product activates the SoA/fielded regime.
- Participates in the `options` bag as a kumi field.
- Checked against the shape by the builder.

## How to implement it

**Status: complete and compiling.** `include/kiwaku/settings/kind.hpp` implements
`kind_option<T>`, the `kind` identifier, `as<T>()`, and standard scalar aliases.

**Notes and open work.**

1. **Builder's product-kind path is done.** Per-field storage and offsets via `make_scheme`.
2. **Shape-per-component generalization.** Different fields with different shapes is the *sheaf*
   regime — design intent for **Phase K**.
3. **`kind` stays out of "self-reference."** It is only ever a type used as \f$X\f$ and never
   recurses through the container's own structure — the type-theoretic guarantee behind
   "non-self-referential."

Continue to \ref kwk_arch_shape_position "positions: shape & stride".
