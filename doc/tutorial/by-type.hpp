#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_by_type Containers by type

KIWAKU offers one uniform abstraction — a **collection** — that adapts its geometry and semantics
to the kind of data you are modelling. This page walks the concrete container *types* you can build,
each with a minimal, compilable example (these same files are included verbatim in the reference
documentation of the corresponding features).

  - @subpage kwk_by_type_array
  - @subpage kwk_by_type_vector
  - @subpage kwk_by_type_matrix
  - @subpage kwk_by_type_soa
  - @subpage kwk_by_type_associative
  - @subpage kwk_by_type_boundary
  - @subpage kwk_by_type_interpolator

@section kwk_by_type_array Arrays (fixed-size)

Every extent is a compile-time constant, so the shape carries no runtime geometry. A `view` borrows
a C array or `std::array`; a `table` owns a copy.

@include doc/array.cpp

@section kwk_by_type_vector Vectors (dynamic size)

A single runtime extent. For a range source (`std::vector`, `std::span`) the extent is deduced from
the source — no shape is needed.

@include doc/vector.cpp

@section kwk_by_type_matrix Matrices (2-D)

Rows and columns addressed as `m[row, col]`. Row-major is the default layout; column-major is a
setting.

@include doc/matrix.cpp

@section kwk_by_type_soa Struct-of-arrays (product kind)

A product kind stores one contiguous fibre per field. The kind is set with `kwk::as<K>()` and the
source is a kumi tuple of per-field pointers; fields are reached through `kwk::get<I>`.

@include doc/soa.cpp

@section kwk_by_type_associative Associative collections (set / map)

A finder maps each key onto an index, routing a memory-backed space of values — the "set" of keys
and the associated "map" of values.

@include doc/associative.cpp

@section kwk_by_type_boundary Boundary conditions

Out-of-range positions are projected back onto a legal one with `clamp`, `tile`, or `mirror`.

@include doc/boundary.cpp

@section kwk_by_type_interpolator Interpolators

Fractional positions are snapped onto the lattice by a quantizer — `floor`, `ceil`, `round`, or
`nearest` — set as the collection's continuous front gate.

@include doc/interpolate.cpp

**/
