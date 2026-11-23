# The Point: elements
<!--
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
-->
\page kwk_arch_element The Point: *elements*

# The Point: elements

## What it is

A **point** of the space is *type + byte offset*. There is no `element` class wrapping it anymore
— the byte offset is the data itself, and the **`\ref kwk_arch_scheme "scheme"` carries the
offsets directly** (one per fiber). The type comes from the *kind*. So a point is just "an offset
into a `\ref kwk_arch_blob "blob"`, read as the kind's scalar type."

## What it is mathematically

A point is a **stalk** / **germ** — a single slot of a shape:
\f$F_p \;=\; \varinjlim_{p\,\in\,U}\,F(U).\f$

In this regime (uniform / fiber bundle) the pair \f$(\,kind,\ offset\,)\f$ is the datum over that
slot. There is no object standing between the pair and its use: the offset is stored in the
scheme and the inline launder resolves it against the blob base into a typed pointer.

## What it does

- Answers "this typed value lives at this byte offset" — the pair \f$(\,kind,\ offset\,)\f$ is
  the primitive the scheme organizes and the accessor produces.
- The launder step is inlined in the scheme's `operator()`: given a blob base and a byte offset it
  yields a correctly typed pointer (`Kind*` for a mutable base, `Kind const*` for a const one —
  `Base`'s constness selects it, so no `const_cast`).

## How it is implemented

**Status: implemented and compiling.** There is no separate `element` or `resolve` object; the
offset lives in the `scheme` and the launder runs inline in `scheme_t::operator()`:

\code{.cpp}
// uniform : base + index * sizeof(Kind), laundered to Kind* / Kind const*
return *std::launder(reinterpret_cast<out_t*>(reinterpret_cast<std::uintptr_t>(base)
                                              + index * sizeof(Kind)));
\endcode

- A uniform scalar point is `base + index * sizeof(Kind)`.
- A product (SoA) point resolves each field `I` through its own fiber's byte pointer,
  advanced by `index * sizeof(field)`.
- No object is rebuilt on the fly: the per-field offsets live in the scheme, and reads launder
  them directly. The offset is the same thing whether stored (scheme) or used (resolve).

Continue to \ref kwk_arch_scheme "the scheme".
