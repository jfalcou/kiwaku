\page kwk_finalization_roadmap Finalization Roadmap

# KIWAKU Finalization Roadmap

This page tracks where KIWAKU stands and what remains to reach "done."

The library is **built and green**: `plain` (release-style) and `Debug` builds compile with
`-Werror`, the Doxygen job is warning-free, and the unit suite (28 tests) passes. The
architecture described on these pages is the **current** one ; `blob` → `scheme` → `layout`
→ `accessor` → `options`/`builder` → `collection`/`table`/`view` are all
implemented, tested and wired together. What remains is feature depth, not scaffolding.

## Where the library is

| layer | status |
|---|---|
| `blob` (stack / heap / shallow storage, `as_storage` backend trait) | done |
| point (kind + byte offset), launder inlined in the scheme | done |
| `scheme` (per-field offset map, a kumi record) | done |
| `shape` / `stride` (hybrid static/dynamic, `cosize`, `to_stride`) | done |
| `storage_order` (row-major / column-major / arbitrary generator) | done |
| `accessor` (coordinate → boundary → interpolator pipeline, `down`/`up`) | done |
| `options` bag and `builder` (defaulting, deduction, storage synthesis, SoA offsets) | done |
| `collection` / `table` / `view` (scalar, slicer, tiler, SoA `get<I>`, interpolating) | done |
| boundaries (`clamp` / `tile` / `mirror`) and interpolators (`none` / `nearest` / `linear` / `floor` / `ceil` / `round`) | done |
| phantom strategies (`morton` / `hilbert` space-filling curves) | reserved (empty tags) |

## What is still open

1. **Per-field geometry (the *fibered category / Grothendieck construction* regime) ; Phase K,
   the active work.** Today a product `kind` shares **one** shape across all fields
   (fiber-bundle regime). Phase K lets each field carry its **own** shape and extents ; jagged /
   Iliffe-orientation storage for heterogeneous fields, while still collapsing to the
   byte-identical SoA fast path when shapes coincide.
2. **Real per-field `congruent` check.** The builder's congruence logic is currently shape-wide;
   with per-field geometry it becomes a real, per-field compatibility check (replacing the
   former `congruent` placeholder).
3. **Space-filling coordinates.** `morton_t` / `hilbert_t` are kept as zero-cost strategy
   tags but not yet implemented; `to_stride`'s arbitrary `storage_order` hook is the
   integration point.
4. **Expansion of the test suite** alongside Phase K (per-field shapes, jagged access,
   sheaf `size()` per the container maths).

## Landing order

```
Phases A–J (build, core, accessor, SoA, audit)  ..... DONE
   └─ Phase K — per-field / sheaf geometry        ..... NEXT
        ├─ per-field extents + builder offsets
        ├─ get<I> per-field shape/stride
        ├─ jagged size()/shape()
        ├─ real per-field congruent
        └─ tests + docs
```

Everything lands in small increments; after each increment the project compiles and the suite
passes.
