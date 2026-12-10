# The Total Space: blob
<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_arch_blob The Total Space: *blob*

# The Total Space: `blob`

## What it is

`kwk::blob<Storage>` is the raw, uninterpreted byte region backing a collection. It is a thin wrapper:

\code{.cpp}
template<typename Storage> struct blob : private kwk::__::as_storage_t<Storage> { ... };
\endcode

The concrete backend is selected by `kwk::__::as_storage<Storage>`:

| intent | storage backend |
|---|---|
| static, stack-allocated | `stack_blob<Size, Alignment>` |
| dynamic, owning | `heap_blob` (wraps `any_allocator`) |
| non-owning / borrowed | `shallow_blob` |

## What it is mathematically

The **base object** / **total space** \f$E\f$. Like \f$B\f$ in a fiber bundle (`\ref kwk_arch_foundations`),
the blob carries no semantics of its own — *"there is memory, of this extent, at this address."*
All structure is imposed by layers above.

Every field/fiber is based on the blob: every **point** (kind + byte offset) is an offset into
it, every `layout` indexes into it, every `scheme` carries the per-fiber offsets *over* it.

## What it does

- Owns or borrows memory; knows its **size** and **alignment**.
- Exposes the raw byte pointer for the layers above to reinterpret.
- Supports moving, `swap`, and (for owning backends) release/reallocation.
- Is a `kumi::identifier` option flavor, usable inside an `\ref kwk_arch_options "options bag"`.

Backend selection is a **trait** (`as_storage<Storage>`):

\code{.cpp}
template<typename Storage> struct as_storage { using type = kwk::shallow_blob; };  // borrowed

template<std::size_t Size, std::size_t Alignment>
struct as_storage<kwk::stack_allocator<Size,Alignment>> { using type = kwk::stack_blob<Size,Alignment>; }; // static

template<kwk::concepts::allocator A>
struct as_storage<A> { using type = kwk::heap_blob; };  // dynamic
\endcode

## How to implement it

**Status: complete and compiling.** `include/kiwaku/memory/blob.hpp` implements the core:
the `as_storage` trait, `data()`, and the `kumi::identifier` interface. The `scheme` machinery
with its inline launder step lives in `utility/topology/scheme.hpp`.

- `blob` is single arity; the concrete backend is `kwk::__::as_storage_t<Storage>`.
  No `tuple_size`/`tuple_element` is provided — per-field views belong to the scheme layer.
- `blob::swap` forwards to the chosen backend's `swap`.

The `scheme` type lives above the blob in `kwk::__` and compiles cleanly
without pulling in the blob backend.

Continue to \ref kwk_arch_element "the point".
