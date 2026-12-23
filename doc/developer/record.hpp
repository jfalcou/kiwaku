//======================================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//======================================================================================================================
#error This file is for documentation only - DO NOT INCLUDE

//! @page kwk_dev_record Record
//!
//! Collections read elements from a memory region, which extends from the first byte they read
//! to the last.
//!
//! The kind is the element type. A kind that is a product type is called a record. The members of
//! a record are called its fields. A field that is not a record itself is a leaf.
//!
//! No object represents an element. Reading an element computes an address for each leaf and
//! returns a reference to the value at that address:
//!
//! \f[
//!   \mathrm{address}_J = \mathrm{base} + o_J + \mathrm{step}_J.
//! \f]
//!
//! The three terms of this sum are:
//!
//! - \f$\mathrm{base}\f$, which points to the first byte of the storage.
//! - the origin \f$o_J\f$, which is the byte where the values of leaf \f$J\f$ start.
//! - the byte step \f$\mathrm{step}_J\f$, which is the number of bytes that separate the first
//!   value of that leaf from the value belonging to the element.
//!
//! A fiber pairs a leaf type with an origin. A bundle groups the leaf fibers of a record. The class
//! templates `kwk::fiber` and `kwk::bundle` implement them. The component
//! that reads elements is called the topology: collections whose kind is scalar use a fiber, and
//! collections of records use a bundle.
//!
//! | Kind | `kumi::concepts::product_type<Kind>` | Topology |
//! |------|--------------------------------------|----------|
//! | scalar | `false` | `kwk::fiber<Kind, 0>`, one fiber at the origin 0 |
//! | record | `true` | `kwk::bundle<Kind, Interleaving, Fibers...>`, one fiber per leaf |
//!
//! Fibers store the origins, whereas each read computes the byte step from the block levels of
//! the [base space](@ref kwk_dev_base_space) by calling functions defined in
//! `kiwaku/utility/topology/trivialization.hpp`.
//!
//! `kiwaku/settings/kind.hpp` defines the kind option. `kiwaku/detail/product_type.hpp` and
//! `kiwaku/traits/product_type.hpp` define the traits that describe leaves. The classes are
//! defined in `fiber.hpp`, `bundle.hpp`, and `trivialization.hpp`, under
//! `kiwaku/utility/topology`. `kiwaku/utility/topology.hpp` includes these headers and defines
//! `kwk::make_topology` and `kwk::region_bytes`.
//!
//! On x86-64 Linux, `float` and `int` occupy 4 bytes aligned on 4, while `double`, `long`, and
//! `long long` occupy 8 bytes aligned on 8.
//!
//! @section kwk_dev_record_kind Kind option
//!
//! `kwk::as<T>()` returns a `kwk::__::kind_option<T>`, which gives the kind to a collection. Its
//! member `element_type` is `T`, and its member `label()` returns the text `Kind`.
//!
//! KUMI is the tuple library that **KIWAKU** uses, and its concept
//! `kumi::concepts::product_type<T>` separates records from scalar kinds. This concept is satisfied
//! by every type that follows the standard tuple protocol through `std::tuple_size` and
//! `std::tuple_element`: `kumi::tuple`, `kumi::record`, and user structures that provide these
//! specializations. Every other type is a scalar kind, including structures without the tuple
//! protocol: `struct point { float x, y, z; }` is a scalar kind that occupies 12 bytes.
//!
//! Records whose fields are named are called labeled records. They satisfy
//! `kumi::concepts::record_type`, as `kumi::record` does.
//!
//! @section kwk_dev_record_leaves Leaves of a record
//!
//! `kwk::leaves_t<T>` lists the leaf types found in `T` as a `kumi::tuple`, in depth-first order.
//! The leaf index is the position of a leaf in this tuple. Three parts of the library use it:
//!
//! - the bundle stores the leaf's fiber at that index.
//! - the functions of `trivialization.hpp` take it as the template argument `J`.
//! - `kwk::get<I>` takes it as `I`.
//!
//! | Kind | `kwk::leaves_t` |
//! |------|-----------------|
//! | `float` | `kumi::tuple<float>` |
//! | `kumi::tuple<float, double>` | `kumi::tuple<float, double>` |
//! | `kumi::tuple<char, kumi::tuple<kumi::tuple<double, char>, char>, short>` | `kumi::tuple<char, double, char, char, short>` |
//! | labeled record of `vec`, a `kumi::tuple<float, double>`, and `tag`, an `int` | `kumi::tuple<float, double, int>` |
//! | `kumi::tuple<kumi::tuple<>, int, char>` | `kumi::tuple<int, char>` |
//!
//! Records that contain no nested record are called flat.
//!
//! These traits describe the leaves and the fields of a record:
//!
//! - `kwk::__::leaf_count_v`.
//! - `kwk::__::element_value_t`.
//! - `kwk::__::has_nested_element_v`.
//! - `kwk::__::top_element`.
//! - `kwk::__::local_leaf`.
//! - `kwk::__::field_label`.
//! - `kwk::__::leaf_refs_of`.
//!
//! @section kwk_dev_record_fiber Fiber
//!
//! The class `kwk::__::fiber_t` implements a fiber, which reads the values of one leaf: it adds its
//! origin to the base pointer and to the byte step that its caller computes.
//!
//! @htmlinclude[block] developer/record-fiber.svg
//!
//! Given a buffer of 64 bytes where the `float` values 1, 2, 3, 4 were written starting at byte 8,
//! `kwk::fiber<float, 8>` reads slot 2 at byte \f$8 + 2 \cdot 4 = 16\f$ and returns the value 3.
//!
//! The library constructs fibers in four places:
//!
//! - for scalar kinds, `kwk::make_topology` returns `kwk::as_fiber_t<Kind>`, which is an alias of
//!   `kwk::fiber<Kind, 0>`.
//! - `kwk::make_bundle` constructs a fiber for each leaf found in a record.
//! - `kwk::get<I>` passes `kwk::__::fiber_t<Field, 0>` to the field view.
//! - the builder constructs fibers with run-time origins for each view created with `kwk::offset`
//!   over a collection of records.
//!
//! Scalar views created with `kwk::offset` keep the fiber at origin 0, because the builder instead
//! advances the storage pointer by `sizeof(Kind)` bytes multiplied by the offset.
//!
//! @section kwk_dev_record_bundle Bundle
//!
//! The class `kwk::__::bundle_t` implements a bundle, which reads an element of a record with one
//! fiber per leaf. `kwk::as_bundle_t` computes the type of the bundle and `kwk::make_bundle` its
//! value: both call `kwk::__::make_levels` for the block levels, then `kwk::__::origin` for the
//! origin of each leaf. The block levels themselves are stored in the collection's
//! `kwk::__::region_t`, and each read receives this region.
//!
//! For the record that contains a `float` named `f` and a `double` named `d`, stored in SoA over 8
//! elements, the region occupies 96 bytes and the fibers store the origins 0 and 32:
//!
//! @htmlinclude[block] developer/record-region.svg
//!
//! The builder reuses the topology found in the [options](@ref kwk_dev_builder_options) when a
//! view provides one, and calls `kwk::make_topology` otherwise:
//!
//! - tables never provide a topology, so the builder computes their bundle from `shape` and
//!   `stride`.
//! - views created over a collection of records without `kwk::offset` reuse the bundle stored by
//!   their source.
//! - views created over a collection of records with `kwk::offset` receive a new bundle containing
//!   run-time origins, which `kwk::__::rebased_product_bundle` computes.
//!
//! With the offset \f$\Delta\f$, the origin of the leaf \f$J\f$ in the new bundle is
//! \f$o_J + \mathrm{step}_J(k_0 + \Delta) - \mathrm{step}_J(k_0)\f$, with \f$o_J\f$ the origin in
//! the source and \f$k_0\f$ the slot of the region where the source starts. `kwk::__::first_slot`
//! computes \f$k_0\f$ with `kwk::__::slot_at` from the origin of the leaf 0. Over a linear region,
//! the origin is \f$o_J + \mathrm{step}_J(\Delta)\f$, and over that SoA table, a view with the
//! offset 3 has the origins \f$0 + 3 \cdot 4 = 12\f$ and \f$32 + 3 \cdot 8 = 56\f$.
//!
//! @section kwk_dev_record_trivialization Origin and byte step of a field
//!
//! `trivialization.hpp` defines all its functions in `kwk::__`. They take a record and a leaf index
//! as template arguments, receive the block levels that describe a region as their first argument,
//! and return byte counts without ever reading memory. These symbols have the same meaning in the
//! reference entries of all these functions:
//!
//! - \f$R\f$ is a record whose leaves are \f$V_0, \dots, V_{n_R - 1}\f$, where \f$V_j\f$ occupies
//!   \f$\lvert V_j \rvert\f$ bytes aligned on \f$a_j\f$. \f$a_{\max}\f$ is the largest \f$a_j\f$,
//!   and \f$a_R\f$ is `alignof(R)`.
//! - the fields of \f$R\f$ are \f$F_0, \dots, F_{N_R - 1}\f$. The field \f$F_G\f$ is aligned on
//!   \f$b_G\f$. The leaf \f$J\f$ is the leaf \f$j_J\f$ of the field \f$F_{g_J}\f$.
//! - \f$A_a(x) = \lceil x / a \rceil\,a\f$, which `kwk::__::align_up` computes for a power of
//!   two \f$a\f$.
//! - the block levels count elements and are written \f$\ell_0 \le \dots \le \ell_T\f$, innermost
//!   first.
//! - \f$k\f$ is a slot.
//! - the span \f$W\f$ is the [cosize](@ref kwk_dev_layout_measures) of the stride over the shape.
//!   When no step is negative, \f$W\f$ is the number of slots from the first element of a region
//!   to the last one.
//!
//! | Function | Value |
//! |----------|-------|
//! | `kwk::__::aligned_prefix` | \f$\mathrm{ap}(R, I, k)\f$, the byte where the values of leaf \f$I\f$ start when each leaf has \f$k\f$ consecutive values |
//! | `kwk::__::unit` | \f$u(R, L)\f$, the bytes of a block of level \f$L\f$ |
//! | `kwk::__::origin` | \f$o_J\f$, the origin of leaf \f$J\f$ |
//! | `kwk::__::step` | \f$\mathrm{step}_J(k)\f$ for a slot, and \f$\sum_i p_i\,\mathrm{step}_J(s_i)\f$ for the coordinates \f$p_i\f$ under the steps \f$s_i\f$ |
//! | `kwk::__::region_bytes` | the bytes of the region |
//! | `kwk::__::slot_at` | the slot whose leaf 0 is at a byte step |
//! | `kwk::__::projected_stride` | the stride of the field view of a leaf |
//!
//! For the record that contains a `float` named `f` and a `double` named `d`, over the shape
//! `{2, 4}` and under the canonical stride `kwk::to_stride(shape, order)` of each storage order,
//! these functions return the following values, where \f$q\f$ and \f$r\f$ denote the quotient and
//! the remainder obtained when dividing \f$k\f$ by 4:
//!
//! | Storage order | Stride | Block levels | Unit | Origin of `f` | Origin of `d` | \f$\mathrm{step}_f(k)\f$ | \f$\mathrm{step}_d(k)\f$ | Region |
//! |---------------|--------|--------------|------|---------------|---------------|--------------------------|--------------------------|--------|
//! | SoA, `kwk::order::soa` | \f$(4, 1)\f$ | none | none | 0 | 32 | \f$4k\f$ | \f$8k\f$ | 96 |
//! | AoS, `kwk::order::aos` | \f$(1, 2)\f$ | 1 | 16 | 0 | 8 | \f$16k\f$ | \f$16k\f$ | 128 |
//! | AoSoA, `kwk::order::aosoa` | \f$(4, 1)\f$ | 4 | 48 | 0 | 16 | \f$48q + 4r\f$ | \f$48q + 8r\f$ | 96 |
//!
//! In AoSoA, the origins 0 and 16 locate both fields inside a block that occupies 48 bytes and
//! contains four `float` followed by four `double`. Each element then occupies the bytes given in
//! the [byte map](@ref kwk_dev_base_space_bytes) of the base space.
//!
//! The position form returns the same byte steps as the slot form. In AoSoA,
//! \f$\mathrm{step}_f(4) = 48\f$ and \f$\mathrm{step}_f(1) = 4\f$, so the position form places `f`
//! of the element \f$(1, 2)\f$ at \f$1 \cdot 48 + 2 \cdot 4 = 56\f$.
//!
//! The same header defines `make_levels` and `keeps_levels`. `make_levels` computes the
//! [block levels](@ref kwk_dev_base_space_levels) of a region, and `keeps_levels` checks them.
//!
//! @section kwk_dev_record_padding Padding and alignment
//!
//! Values start at a multiple of their leaf's alignment. `kwk::__::aligned_prefix` pads each group
//! of values to a multiple of \f$a_{\max}\f$ bytes, and `kwk::__::unit` pads a block of one element
//! to a multiple of \f$a_R\f$ bytes. Tables allocate their storage aligned on
//! `kwk::__::kind_alignment_v` of their kind.
//!
//! In SoA, the group covers the whole region. `kumi::tuple<float, double>` over 5 elements yields
//! the origins 0 and \f$A_8(20) = 24\f$ and a region occupying 64 bytes, including 4 padding bytes
//! inserted after the `float` values. `kumi::tuple<char, double>` over 3 elements yields the
//! origins 0 and 8 and a region occupying 32 bytes.
//!
//! In AoS, each element has the layout that a C++ structure with the same fields in the same order
//! would have, including nested records and their padding.
//! `kumi::tuple<char, double, std::int16_t>` yields the origins 0, 8, and 16 and occupies 24 bytes,
//! so 3 elements require 72 bytes.
//!
//! AoS views created over an array of user structures advance by the unit computed from the
//! leaves, which `kwk::__::whole_record_v` compares with `sizeof`. A view over a structure that
//! declares a `double`, an `int`, and a `long[2]` while exposing only the first two members
//! through the tuple protocol therefore does not compile, because the unit equals 16 bytes whereas
//! `sizeof` returns 32.
//!
//! @section kwk_dev_record_nested Nested records
//!
//! Nested records receive a fiber for each leaf, however deeply that leaf is nested, and their
//! byte layout depends on how many block levels the region contains.
//!
//! When the region contains no block level, or a single level different from 1, nested records are
//! laid out exactly like the flat record made from their leaves, because `unit` and `origin` call
//! `aligned_prefix` over `kwk::leaves_t`.
//!
//! When the level equals 1, which corresponds to AoS, each nested record starts at a multiple of
//! `alignof` applied to that record, and its size is rounded up to the same alignment, exactly as
//! for C++ structures. `kumi::tuple<char, kumi::tuple<kumi::tuple<double, char>, char>, short>`
//! yields the origins 0, 8, 16, 24, and 32 and occupies 40 bytes, which match the `offsetof` and
//! `sizeof` values obtained from the equivalent structure.
//!
//! When the region contains several block levels, which happens in a
//! [paced region](@ref kwk_dev_base_space_levels), they follow the record's nesting from the
//! outside in: fields declared by the record alternate at the outermost level \f$\ell_T\f$, fields
//! nested inside each one alternate at level \f$\ell_{T-1}\f$, and so on.
//!
//! To lay out nested records over several block levels, the functions defined in
//! `trivialization.hpp` read four quantities:
//!
//! - \f$\mathrm{depth}(R, J)\f$ (`kwk::__::depth_v`): the number of levels below the outermost
//!   one on which the byte step of the leaf \f$J\f$ depends.
//! - \f$R_L\f$ (`kwk::__::descent_at`): the record whose blocks of level \f$L\f$ contain the
//!   leaf.
//! - \f$\rho(R, W, L)\f$ (`kwk::__::region`): the number of bytes that a run of \f$W\f$ elements
//!   occupies at level \f$L\f$.
//! - \f$P_G(R, L)\f$ (`kwk::__::elements_prefix`): the number of bytes that the first \f$G\f$
//!   fields of \f$R\f$ occupy in a block of level \f$L\f$.
//!
//! The leaves of `kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>` are written
//! \f$a_0, a_1, b_0, b_1\f$. The table `pairs` stores 4 elements of this record over the shape
//! \f$((2, (2)))\f$, in a region of 64 bytes with the levels \f$(2, 4)\f$:
//!
//! - `unit` returns \f$\mathrm{ap}(F_0, 2, 2) = 16\f$ for either field at level 0.
//! - `region` returns 32 for that field over 4 elements.
//! - `unit` returns 64 for the whole record at level 1.
//!
//! The resulting origins are 0, 8, 32, and 40.
//!
//! @htmlinclude[block] developer/record-nested.svg
//!
//! The four leaves have the same size, and the two fields have the same unit, so each leaf has the
//! byte step \f$0 \cdot 64 + 1 \cdot 16 + 1 \cdot 4 = 20\f$ at slot 3. The value of \f$b_1\f$ at
//! slot 3 is therefore at byte \f$40 + 20 = 60\f$.
//!
//! The table `tiles` stores 96 labeled records over the shape \f$(2, 3, (2, 2, (2, 2)))\f$, whose
//! block levels are \f$(4, 16, 96)\f$. Each record has the field `vec` of type
//! `kumi::tuple<float, double>` and the field `tag` of type `int`. The shape starts with
//! the extent 2, so the region under `kwk::soa` has the levels \f$(4, 16)\f$. The three leaves
//! have the depth 1, `tag` included, since the record is not flat, and the byte step of each leaf
//! depends on both levels.
//!
//! Inside a block of 16 elements, `vec` occupies 192 bytes in four blocks of level 4, and each of
//! these blocks contains 4 `float` followed by 4 `double` in 48 bytes. The field `tag` occupies 64
//! bytes for 16 `int`. The resulting origins are 0, 16, and 192, and the region occupies 1536 bytes
//! in six 256-byte blocks of level 16.
//!
//! The table `wrapped` stores the same record over the shape type
//! `kwk::shape<kwk::shape(2_c, 3_c, kwk::shape(2_c, 2_c, kwk::shape(2_c, 2_c)))>`, which has that
//! shape as its single extent. This table's region therefore keeps the outermost level and has the
//! levels \f$(4, 16, 96)\f$. The fields `vec` and `tag` then alternate on a block of 96 elements,
//! and inside a block of 16 elements, `vec` contains 16 `float` followed by 16 `double`. The
//! resulting origins are 0, 64, and 1152, and the region occupies the same 1536 bytes.
//!
//! @section kwk_dev_record_read Read forms of a collection
//!
//! Regions are called linear when `kwk::__::linear_v` is true for their type, and the byte step
//! of each leaf is then proportional to the slot. For the record containing `f` and `d`, stored in
//! AoSoA over the shape `{2, 4}`, \f$\mathrm{step}_f(3) + \mathrm{step}_f(1) = 16\f$ whereas
//! \f$\mathrm{step}_f(4) = 48\f$, so the byte step is not linear.
//!
//! A record collection over a region that is not linear
//! [calls its topology](@ref kwk_dev_base_space_read) with the element's coordinates and the
//! collection's stride. This call is the position form. Every other record collection calls its
//! topology with the element's slot, and this call is the slot form.
//!
//! @section kwk_dev_record_field Field view
//!
//! Given a collection of records `c`, `kwk::get<I>(c)` returns the field view over leaf `I`: a
//! scalar collection that reads the values belonging to this leaf directly from the memory that
//! `c` uses. It passes these options to the builder:
//!
//! | Option | Value |
//! |--------|-------|
//! | `kwk::source` | the pointer of the storage of `c` plus the origin of the leaf |
//! | `kwk::kind` | the type of the leaf |
//! | `kwk::topology` | `kwk::__::fiber_t<Field, 0>` |
//! | `kwk::of_shape` | the shape of `c` |
//! | `kwk::of_stride` | the stride that `kwk::__::projected_stride` computes |
//! | `kwk::storage_order` | the storage order of `c` |
//! | the pipeline | the accessor of `c`, so the base index and the boundary of `c` apply |
//!
//! Along axis \f$i\f$, the view advances by \f$\mathrm{step}_J(s_i) / \lvert V_J \rvert\f$ slots.
//! Over the shape `{2, 4}`, the views over `f` and `d` receive these strides:
//!
//! | Storage order | Stride of the table | Stride of the view of `f` | Stride of the view of `d` |
//! |---------------|---------------------|---------------------------|---------------------------|
//! | SoA | \f$(4, 1)\f$ | \f$(16 / 4,\ 4 / 4) = (4, 1)\f$ | \f$(32 / 8,\ 8 / 8) = (4, 1)\f$ |
//! | AoS | \f$(1, 2)\f$ | \f$(16 / 4,\ 32 / 4) = (4, 8)\f$ | \f$(16 / 8,\ 32 / 8) = (2, 4)\f$ |
//! | AoSoA | \f$(4, 1)\f$ | \f$(48 / 4,\ 4 / 4) = (12, 1)\f$ | \f$(48 / 8,\ 8 / 8) = (6, 1)\f$ |
//!
//! `I` indexes the leaves listed by `kwk::leaves_t`, so `kwk::get<1>` returns the second leaf
//! nested inside the first field when that field contains two leaves. Collections of records also
//! follow the tuple protocol: `std::tuple_size` is the number of fields in their kind, and element
//! `I` has the type that `kwk::get<I>` returns. Both index the same members for a flat record,
//! whose fields are its leaves.
//!
//! A call to `kwk::get<I>` fails for three categories of collections:
//!
//! - collections that use a parametric sink, through a `static_assert`.
//! - collections where the leaf size does not divide the byte step along an axis whose extent
//!   differs from 1. The check of this condition is in `kwk::__::projected_stride`.
//! - collections with a generator, which provide no storage, so the call does not compile.
//!
//! The second case applies to `kumi::tuple<point, char>` stored in AoSoA, where `point` is a scalar
//! kind occupying 12 bytes. Because a block containing 8 elements occupies 104 bytes, which 12 does
//! not divide, `kwk::get<0>` is refused over the shape `{4, 8}` and accepted over `{1, 8}`.
//!
//! The table `t` stores 8 records, each containing a `float` named `f` and a `double` named `d`,
//! over the shape `{2, 4}`. Under the default storage order `kwk::order::row_major`, the fields are
//! stored in SoA. Slot \f$k\f$ contains the values \f$k\f$ and \f$10k\f$, and `t->topology()`
//! stores the origins 0 and 32.
//!
//! `byte_of` returns how many bytes separate `t->storage().data()` from the object passed as an
//! argument. Position \f$(1, 2)\f$ corresponds to slot 6, where `f` is located at byte 24 and `d`
//! at byte 80, and both field views return references to these bytes.
//!
//! `kumi::get<kumi::name<"d"> {}>` selects the field named `d` inside an element. Writing to
//! `d[1, 2]` changes the value read through `t[1, 2]`, and writing to the field `d` selected from
//! `t[0, 3]` changes the value read through `d[0, 3]`.
//!
//! @include doc/developer/record.cpp
