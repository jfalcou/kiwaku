#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_internals Under the hood

A **KIWAKU** collection is a small concrete object composed of components, which the builder
assembles from the options of the call. A collection of records has a region among them. A slice
of a collection read along a curve has a region and a placement, and an associative collection a
finder. A function-backed collection has a callable in place of the storage. The
[Developer Documentation](@ref kwk_developer) is the reference of these components.

@section kwk_internals_layout Memory layout

The internal type is the collection's nested `properties_t` struct, which **inherits** (rather
than member-stores) its components so that empty ones collapse via the empty-base optimization:

| Component | Role |
|-----------|------|
| `Storage` (or `Callable`) | raw bytes (a **blob**) — or the callable of a function-backed space |
| `Region` | the block levels of a table of records, or the extents of the table a slice of a curve comes from |
| `Layout` | shape + stride coupled into one component |
| `Topology` | per-field origins: a **bundle** of fibres (product) or one bare fibre (scalar) |
| `Axes` | the identifier of each axis, as a type |
| `Accessor` | addressing pipeline (continuous → boundary → sink, the base a frame property) |
| `Kind` | element type (`kwk::as<T>()`) |
| `Placement` | the first position and the step of a slice in the table of a curve |
| `Order` | the folded storage order, stored once and read back through `->order()` |

In the simple cases only storage and any dynamic shape occupy per-object state (a sliced
product sub-view also stores the re-based per-leaf origins in its topology, and an explicit
dynamic stride stores stride values in the layout):

- A fully-static 1-D view = a single pointer
- A dynamic 1-D view = a pointer + one size

**Storage backends:**

| Blob | Usage |
|------|-------|
| `blob<shallow_blob>` | borrowed pointer (`view`) — never owns |
| `blob<stack_allocator>` | inline storage for a fully static `table` of at most `kwk::config::stack_limit()` bytes |
| `blob<heap_allocator>` | heap region for any other `table` built without an allocator, or with `kwk::heap` |

A function-backed `kwk::generator` space is **not** a blob: the pack carries no storage component
at all. The `kwk::callable` bag option supplies the callable, and every read is produced on
demand by invoking it with the resolved flat index. Slicing such a space re-bases its reads by
wrapping the callable in an `offset_callable` that carries the slice shift as a value; there is
no pointer to re-point.

**Struct-of-arrays.** For product kinds (`kwk::as<kumi::tuple<T...>>()`) each field is a
contiguous **fibre** at its own origin in the shared region. Slicing/tiling re-bases each field
fibre individually, and `kwk::get<I>` yields a scalar collection over one fibre aliasing
the parent.

@section kwk_internals_dispatch Dispatch and customisation points

Dispatch is compile-time only — no virtual table. The **accessor** is a variadic strategy
pipeline per read:

```
position  →  [continuous]  →  [base]  →  [boundary]  →  sink  →  flat index  →  value
```

Each stage is a `constexpr` strategy type; an absent stage is the identity. The pipeline ends in
a flat index; the value terminal is a separate pack component: the topology addresses the blob
through the axes for a memory-backed space, and the packed callable produces the value for a
function-backed one. An associative space resolves the key through its finder to the flat index
first; the value still comes from the storage read.

**Customisation points:**

- **Custom source** — any memory type via `kwk::source = X`; specialize
  `kwk::config::preprocess_source<T>` so its `from` returns the source's base bag (a
  `kwk::options` carrying the held raw material, its `kind` and its `of_shape`), and provide a
  `source_pointer` overload findable by ADL for the held material
- **Custom slicer** — any type modeling `kwk::concepts::slicer` (`to_slicer(t)` via ADL); see
  @ref kwk_slicing
- **Custom strategy stages** — a boundary, a continuous quantizer, an adapter, or a sink
  implementing the stage contract
- **Custom allocator** — storage selection honours an explicit allocator option

@section kwk_internals_extending Extending the library

Extensions are type composition, not registration:

- **New element kind** — just a C++ type; pass `kwk::as<MyType>()` with matching storage
- **New addressing behaviour** — a new strategy type implementing the relevant stage's contract
- **New source form** — a type plus a `kwk::config::preprocess_source` specialization (its base
  bag: the held raw material, `kind`, `of_shape`) and a `source_pointer` overload found by ADL

There is no opaque engine to extend. The seams (storage blob, callable terminal, axes facts,
accessor stages, source/allocator/slicer options) are exactly where KIWAKU ends and your code
takes over.

**/
