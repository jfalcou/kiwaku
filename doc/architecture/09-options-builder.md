# Composition: options & builder
<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_arch_options Composition: *options* & *builder*

# Composition: `options` & *builder*

## What it is

**`kwk::options<Flags, Values>`** is a settings bag: a `kumi::record` of *named values* plus a
compile-time **bitfield** of *activated flags*:

\code{.cpp}
template<int Flags, kumi::concepts::product_type Values> struct options : Values { ... };
\endcode

Values are retrieved by identifier via `opts[identifier]` (yielding `maybe<T>`); flags via
`contains`/`validate<T>()`. Malformed bags (duplicate/unnamed options) are rejected at compile time.

**`kwk::builder<T>`** turns an `options` bag into a concrete object of template `T`:

\code{.cpp}
auto src       = get<kwk::source>(bag);                     // may be empty
auto shp       = get<kwk::of_shape>(bag).value_or(shape_of(src));
auto order     = get<kwk::storage_order>(bag).value_or(order::row_major);
auto stride    = get<kwk::of_stride>(bag).value_or(to_stride(shp, order));
auto type      = get<kwk::kind>(bag).value_or(extract from source).value_or(real64);
auto allocator = deduce(parse_allocator(shp,stride)).value_or(get<kwk::allocator>(bag));
// ... coordinate, boundary, interpolator ...
// congruence checks → filter missing → aggregate into T{opts...}
\endcode

The `view` and `table` factories are thin front-ends over `builder<kwk::collection>`;
`view` forbids an allocator, `table` owns (deduces allocator, allocates, initializes, copies).

## What it is mathematically

This is **descent**: assembling a *global object* from compatible *local specifications*:

1. **Local data**: every option is a local datum \f$x\in F(U)\f$.
2. **Completion**: absent data is uniquely filled from consistent sources.
3. **Compatibility**: `static_assert(congruent<...>)` enforces the sheaf *matching* condition
   \f$f_i|_{U_i\cap U_j} = f_j|_{U_i\cap U_j}\f$.
4. **Gluing**: filtering missing options and aggregating into `T{...}` is the unique global object.

The **Grothendieck topology** does not live in the options bag. It arises from:

- **Base space**: the RAM / blob.
- **Covering**: the layout defines which positions exist (shape), how they embed (stride),
  and how boundary positions relate to the interior (boundary conditions: clamp, tile, mirror).
- **Topology**: the boundary conditions define how positions at the boundary "cover"
  the interior; that is the covering structure.

The `options` bag carries the *local data* (specifications). The `builder` performs
*descent* (assembling a global object from those specs). The topology is in the
**layout + boundary conditions**, not in the options bag.

## What it does

- **`options`**: stores named values, tracks flags in a bitfield, rejects malformed bags.
- **`builder<collection>`**: default-completes, deduces, congruence-checks, *glues* a
  `collection`, and synthesizes storage (inline when the shape and the stride are static and the
  region spans at most `kwk::config::stack_limit()` bytes, heap otherwise).
- Establishes the invariant: same option *content* → same type, regardless of order.

## How to implement it

**Status: mostly complete, with a deliberate gap.** `settings/options.hpp` and
`container/builder.hpp` are functional.

**Notes and open work.**

1. **The sheaf entry point is declared but not realized.** One shape shared by everyone
   (fiber-bundle SoA) is fully wired; per-field-shape (jagged/sheaf) is **Phase K**.
2. **`blob` arity is settled.** Single arity; backend via `as_storage_t<Storage>`.
3. **Per-field offsets are live.** Computed by `make_scheme` and carried by the scheme for
   SoA, the seed for Phase K per-field shapes.
4. **`storage_order`/`coordinate` congruence.** `canonical` is wired; `morton`/`hilbert`
   are deferred zero-cost tags.
5. **Backend selection** (`parse_allocator`) returns `stack` only when `shape` and `stride`
   are fully static and the region spans at most `kwk::config::stack_limit()` bytes. A fully
   static geometry is the exact condition under which `cosize` is constant.

Continue to \ref kwk_arch_collection "the containers".
