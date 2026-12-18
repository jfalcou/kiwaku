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
//! Collections read elements from a region, the part of memory that extends from the first byte
//! they read to the last. The kind is the element type. When that type is a product type, the kind
//! is called a record, its members are fields, and fields that are not records themselves are
//! leaves.
//!
//! No object represents an element: reading one computes an address for each leaf and returns a
//! reference to that address:
//!
//! \f[
//!   \mathrm{address}_J = \mathrm{base} + o_J + \mathrm{step}_J.
//! \f]
//!
//! Here \f$\mathrm{base}\f$ points to the first byte of the storage, the origin \f$o_J\f$ locates
//! the byte where the values of leaf \f$J\f$ start, and the byte step \f$\mathrm{step}_J\f$ counts
//! the bytes that separate the first value of that leaf from the value belonging to the element.
//!
//! A fiber is an object of the class `kwk::fiber`, which pairs the type of one leaf with an origin,
//! and a bundle is an object of the class `kwk::bundle`, which groups the fibers of the leaves of a
//! record. The component that reads elements is called the topology: collections whose kind is
//! scalar use a fiber, and collections of records use a bundle.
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
//! `kiwaku/settings/kind.hpp` defines the kind option, and `kiwaku/detail/product_type.hpp` defines
//! the traits that describe leaves. The classes are defined in `fiber.hpp`, `bundle.hpp`, and
//! `trivialization.hpp`, under `kiwaku/utility/topology`. `kiwaku/utility/topology.hpp` includes
//! these headers and defines `kwk::make_topology` and `kwk::region_bytes`.
//!
//! Worked cases assume x86-64 Linux, where `float` and `int` occupy 4 bytes aligned on 4, while
//! `double`, `long`, and `long long` occupy 8 bytes aligned on 8.
//!
//! @section kwk_dev_record_kind Kind option
//!
//! `kwk::as<T>()` returns a `kwk::__::kind_option<T>`, an empty class that takes the kind as
//! template parameter. Factories accept this object alone or written as
//! `kwk::kind = kwk::as<T>()`, and the bag stores it as the field identified by `kwk::kind`.
//! `kind.hpp` also defines ten constants with this type: `kwk::real32`, `kwk::real64`, `kwk::int8`
//! to `kwk::int64`, and `kwk::uint8` to `kwk::uint64`.
//!
//! | Member of `kind_option<T>` | Value |
//! |----------------------------|-------|
//! | `element_type`, `kind_t` | `T` |
//! | `itemsize` | `sizeof(T)` |
//! | `kind()` | the option itself |
//! | `label()` | the text `Kind` |
//!
//! Two kind options compare equal when they share the same `T`. Given a collection type `C`,
//! `kwk::value_type<C>` aliases the kind, whereas `kwk::kind_t<C>` aliases the kind option, unlike
//! the member `kind_t`.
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
//! `kwk::__::kind_alignment_v<T>` equals `alignof(T)` for scalar kinds and the largest `alignof`
//! among the fields for records. The builder passes this value to the allocator that a table uses,
//! which aligns the storage accordingly.
//!
//! @section kwk_dev_record_leaves Leaves of a record
//!
//! `kwk::leaves_t<T>` lists the leaf types found in `T` as a `kumi::tuple`, in depth-first order.
//! The position that a leaf occupies in this tuple is the leaf index: the bundle stores the
//! corresponding fiber at that index, the functions of `trivialization.hpp` take it as template
//! argument `J`, and `kwk::get<I>` takes it as `I`.
//!
//! | Kind | `kwk::leaves_t` |
//! |------|-----------------|
//! | `float` | `kumi::tuple<float>` |
//! | `kumi::tuple<float, double>` | `kumi::tuple<float, double>` |
//! | `kumi::tuple<char, kumi::tuple<kumi::tuple<double, char>, char>, short>` | `kumi::tuple<char, double, char, char, short>` |
//! | labeled record of `vec`, a `kumi::tuple<float, double>`, and `tag`, an `int` | `kumi::tuple<float, double, int>` |
//! | `kumi::tuple<kumi::tuple<>, int, char>` | `kumi::tuple<int, char>` |
//!
//! The namespace `kwk::__` contains the other traits that describe leaves:
//!
//! | Trait | Value |
//! |-------|-------|
//! | `leaf_count_v<T>` | the number of leaves of `T`, 1 for a scalar kind |
//! | `element_value_t<R, I>` | the type of field `I` of `R`, without the `kumi::field` of a labeled record |
//! | `has_nested_element_v<R>` | `true` when a field of `R` is a record |
//! | `top_element<R, J>()` | the index of the field of `R` that contains leaf `J` |
//! | `local_leaf<R, J>()` | the index of leaf `J` inside that field |
//! | `field_label<R, I>()` | the name of field `I` of a labeled record, the digits of `I` otherwise |
//! | `leaf_refs_of<R>(v)` | the tuple of references to the leaves of the value `v` |
//!
//! For `kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>`, `top_element` returns 1 and
//! `local_leaf` returns 0 when applied to leaf 2. Records that contain no nested record are called
//! flat.
//!
//! @section kwk_dev_record_fiber Fiber
//!
//! `kwk::__::fiber_t<Element, Offset>` is publicly aliased as `kwk::fiber`. `Element` specifies the
//! leaf type, and `Offset` specifies the origin in bytes, either as an integral constant or as
//! `kwk::_`, the default, when the origin is known at run time.
//!
//! | `Offset` | Storage | Size of the fiber |
//! |----------|---------|-------------------|
//! | a constant, as in `kwk::fiber<float, 24>` | none, the origin is in the type | 1 |
//! | `kwk::_` | one `std::size_t` | `sizeof(std::size_t)` |
//!
//! Fibers inherit from `kwk::__::compressed_tuple`, which stores the origin and is empty when the
//! origin is a constant. Run-time origins are stored as `std::size_t` rather than
//! `kwk::config::size_type`, because origins count bytes and the type that counts elements may be
//! too small for them.
//!
//! The default constructor initializes run-time origins to 0. The constructor
//! `fiber_t(Element, origin)` ignores the value passed first and only uses the type of that
//! argument. Static origins accept `kwk::_` or a constant equal to them, whereas run-time
//! origins accept any value convertible to `std::size_t`. Through the deduction guide,
//! `kwk::fiber {0.f, 24}` deduces `kwk::fiber<float, kwk::_>`, and `kwk::fiber {0.f, 24_c}` deduces
//! a fiber whose static origin equals 24.
//!
//! | Member | Result |
//! |--------|--------|
//! | `offset()` | the origin in bytes, a `std::size_t` |
//! | `resolve(base, step)` | a reference to the `Element` at the byte `base + offset() + step` |
//! | `operator()(base, slot)` | `resolve(base, slot * sizeof(Element))` |
//! | `data(base)` | the pointer `base + offset()` |
//! | `topology()` | the fiber itself |
//!
//! `resolve` converts `base` to an integer, adds the origin and the step, converts the sum to a
//! pointer to `Element`, and passes that pointer to `std::launder`. It returns `Element const&`
//! when `base` points to a `const` type, and `Element&` otherwise. Because `resolve` reads neither
//! a shape nor a stride, callers compute the step themselves. `data` adds the origin by pointer
//! arithmetic, which places the result `offset()` bytes after `base` when `base` points to bytes.
//!
//! ```{.unparsed}
//!  base                  base + origin              base + origin + 2 * sizeof(Element)
//!  |                     |                          |
//!  [ . . . . . . . . . . | value 0    | value 1     | value 2     | value 3     | . . . ]
//!                        <------- values of one leaf, read by one fiber ------->
//! ```
//!
//! Given a buffer of 64 bytes where the `float` values 1, 2, 3, 4 were written starting at byte 8,
//! `kwk::fiber<float, 8>` reads slot 2 at byte \f$8 + 2 \cdot 4 = 16\f$ and returns the value 3.
//!
//! The library constructs fibers in four places:
//!
//! - `kwk::make_topology` returns `kwk::as_fiber_t<Kind>`, which aliases `kwk::fiber<Kind, 0>`,
//!   for scalar kinds.
//! - `kwk::make_bundle` constructs a fiber for each leaf found in a record.
//! - `kwk::get<I>` passes `kwk::__::fiber_t<Field, 0>` to the field view.
//! - the builder constructs fibers with run-time origins for views of records created with
//!   `kwk::offset`.
//!
//! Scalar views created with `kwk::offset` keep the fiber at origin 0, because the builder instead
//! advances the storage pointer by `sizeof(Kind)` bytes multiplied by the offset.
//!
//! Fibers and bundles are their own option. Both are identified by `kwk::topology`, whose
//! `operator=` returns the argument unchanged, and the builder looks for a topology under that
//! identifier in the bag before calling `kwk::make_topology`.
//!
//! @section kwk_dev_record_bundle Bundle
//!
//! `kwk::__::bundle_t<Kind, Interleaving, Fibers...>` is publicly aliased as `kwk::bundle`.
//!
//! | Parameter | Content |
//! |-----------|---------|
//! | `Kind` | the record, checked by a `static_assert` on `kumi::concepts::product_type` |
//! | `Interleaving` | `kwk::aos`, `kwk::soa`, or `kwk::aosoa`, the member type `interleaving` of the storage order |
//! | `Fibers...` | one `fiber_t` per leaf, in the order of `kwk::leaves_t<Kind>` |
//!
//! Bundles inherit from `kumi::tuple<Fibers...>` and declare no other data member, so they only
//! store the run-time origins that their fibers contain. Block levels are stored separately, in the
//! `kwk::__::region_t` that belongs to the collection, and each read receives that region as an
//! argument. `sizeof` returns 1 for bundles whose origins are all static, and \f$n\f$ times
//! `sizeof(std::size_t)` for bundles that store \f$n\f$ run-time origins.
//!
//! `kwk::as_bundle_t<Kind, Order, Shape, Stride>` computes the bundle type, and
//! `kwk::make_bundle<Kind, Order>(shape, stride)` constructs the corresponding value. Both call
//! `kwk::__::make_levels` to obtain the block levels, then `kwk::__::origin` to obtain an origin
//! for each leaf. Origins are static when the region has at least one block level and every level
//! is static:
//!
//! | Region of a flat record | Origins |
//! |-------------------------|---------|
//! | SoA, without block level | run-time: `origin` computes them from its argument `span`, a `std::size_t`, over a static shape too |
//! | AoS | static |
//! | AoSoA with a static level | static |
//! | AoSoA with a level known at run time | run-time |
//!
//! For `kumi::tuple<int, double>` in SoA over a static shape that contains 4 elements, both
//! origins are stored although the shape is static, and the bundle type is:
//!
//! ```{.unparsed}
//! kwk::bundle< kumi::tuple<int, double>, kwk::soa
//!            , kwk::fiber<int, kwk::_>, kwk::fiber<double, kwk::_>>
//! ```
//!
//! | Member | Result |
//! |--------|--------|
//! | `bundle_t(origins...)` | the bundle of these origins, one per fiber |
//! | `offset<I>()` | the origin of leaf `I` in bytes |
//! | `get<J>(base, region, at...)` | a reference to leaf `J` of one element |
//! | `leaf_refs(base, region, at...)` | the `kumi::tuple` of the references to every leaf of one element |
//! | `operator()(base, region, at...)` | the element, with the nesting of `Kind` |
//! | `data(base)` | the tuple of the pointers `base + offset<I>()` |
//! | `topology()` | the bundle itself |
//!
//! The free function `kwk::get<I>(bundle)` returns fiber `I`. Bundles follow the tuple protocol and
//! expose each fiber as an element, and `kumi::is_record_type_v` is true for bundles whose kind is
//! a labeled record containing as many fields as leaves. Given a topology type `T`,
//! `kwk::interleaving_t<T>` returns the interleaving when `T` is a bundle and `kwk::soa` when `T`
//! is a fiber, while `kwk::topology_record_t<T>` returns the kind when `T` is a bundle and
//! `Element` when `T` is a fiber.
//!
//! `get<J>` reads a single leaf:
//!
//! ```{.unparsed}
//! fiber J .resolve(base, region.step<Kind, J>(at...))
//! ```
//!
//! The arguments `at...` take two forms:
//!
//! - the slot form passes a single argument, the slot that contains the element.
//! - the position form passes two arguments, the coordinates of the element followed by the stride
//!   that the collection uses.
//!
//! `region_t::step` accepts no other form, and calls `kwk::__::step`, a function of
//! `trivialization.hpp`, with these arguments and the block levels stored in the region.
//!
//! `operator()` calls `leaf_refs`, then passes these references to `kwk::__::build_nested`, which
//! returns a temporary object nested like `Kind` and containing a reference for each leaf:
//!
//! - `kumi::tuple` kinds produce a `kumi::tuple` that contains references, with a nested tuple for
//!   each nested record.
//! - labeled records produce a `kumi::record` whose fields keep the names declared by the kind.
//!
//! When the kind is a labeled record that contains `vec`, a `kumi::tuple<float, double>`, and
//! `tag`, an `int`, the element is a record that contains `vec`, a `kumi::tuple<float&, double&>`,
//! and `tag`, an `int&`. Assigning to any leaf therefore writes directly into the region, and all
//! references become `const` when `base` points to a `const` type.
//!
//! For the record that contains a `float` named `f` and a `double` named `d`, stored in SoA over 8
//! elements, the region occupies 96 bytes and the fibers store the origins 0 and 32:
//!
//! ```{.unparsed}
//!  byte    0                            32                                               96
//!  region  | f0 f1 f2 f3 f4 f5 f6 f7    | d0    d1    d2    d3    d4    d5    d6    d7    |
//!          ^                            ^
//!  bundle  fiber<float>, origin 0       fiber<double>, origin 32
//!  step    4 bytes per slot             8 bytes per slot
//!
//!  slot 6  f at 0 + 6 * 4 = 24          d at 32 + 6 * 8 = 80
//! ```
//!
//! The builder reuses the topology found in the bag when a view provides one, and calls
//! `kwk::make_topology` otherwise:
//!
//! - tables never provide a topology, so the builder computes their bundle from `shape` and
//!   `stride`.
//! - views created over a collection of records without `kwk::offset` reuse the bundle stored by
//!   their source.
//! - views created over a collection of records with `kwk::offset` receive a new bundle containing
//!   run-time origins, each computed as the origin stored by the source plus the byte step
//!   computed for that leaf up to the offset.
//!
//! Over that SoA table, creating a view with offset 3 yields the origins \f$0 + 3 \cdot 4 = 12\f$
//! and \f$32 + 3 \cdot 8 = 56\f$. When the region is not linear, the builder counts the byte step
//! from the slot where the source starts, which `kwk::__::slot_at` computes from `offset<0>()`.
//!
//! Views created over separate pointers, one per field, are accepted when each pointer equals the
//! first pointer plus the origin computed for that field, a condition checked by `KIWAKU_ASSUME`.
//!
//! @section kwk_dev_record_trivialization Origin and byte step of a field
//!
//! `trivialization.hpp` defines all its functions in `kwk::__`. They take a record and a leaf index
//! as template arguments, receive the block levels that describe a region as first argument, and
//! return byte counts without ever reading memory.
//!
//! Let \f$R\f$ be a record whose leaves are \f$V_0, \dots, V_{n-1}\f$, where \f$V_j\f$ occupies
//! \f$|V_j|\f$ bytes aligned on \f$a_j\f$, and let \f$a_{\max}\f$ denote the largest alignment.
//! `align_up(x, a)` computes \f$A_a(x) = \lceil x / a \rceil\,a\f$ when \f$a\f$ is a power of two.
//! Block levels count elements and are written \f$\ell_0 \le \dots \le \ell_T\f$, innermost first.
//! The span \f$W\f$ equals `stride.cosize(shape)`, which counts the slots from the first element
//! contained in a region to the last one when no step is negative.
//!
//! `aligned_prefix<R, I>(k)` returns the byte where the values of leaf \f$I\f$ start when each
//! leaf contributes \f$k\f$ consecutive values:
//!
//! \f[
//!   X_0 = 0, \qquad X_{j+1} = A_{a_j}(X_j) + k\,|V_j|, \qquad
//!   \mathrm{ap}(R, I, k) = \begin{cases} A_{a_I}(X_I) & I < n \\ A_{a_{\max}}(X_n) & I = n
//!   \end{cases}
//! \f]
//!
//! When \f$I = n\f$, the function returns how many bytes the whole group occupies. For the record
//! containing a `float` and a `double`, it returns:
//!
//! | \f$k\f$ | \f$\mathrm{ap}(R, 0, k)\f$ | \f$\mathrm{ap}(R, 1, k)\f$ | \f$\mathrm{ap}(R, 2, k)\f$ |
//! |---------|----------------------------|----------------------------|----------------------------|
//! | 1 | 0 | \f$A_8(4) = 8\f$ | 16 |
//! | 4 | 0 | \f$A_8(16) = 16\f$ | 48 |
//! | 8 | 0 | \f$A_8(32) = 32\f$ | 96 |
//!
//! For `kumi::tuple<char, int, char>` with \f$k = 3\f$, the recurrence produces \f$X_1 = 3\f$,
//! \f$X_2 = A_4(3) + 12 = 16\f$, and \f$X_3 = 16 + 3 = 19\f$, so the group occupies
//! \f$A_4(19) = 20\f$ bytes.
//!
//! `unit<R, L>(levels)` returns how many bytes a block of level \f$L\f$ occupies, written
//! \f$u(R, L)\f$. For flat records it returns \f$\mathrm{ap}(R, n, \ell_L)\f$, rounded up to
//! `alignof(R)` when \f$\ell_L = 1\f$. This rounding changes the value only when `alignof(R)`
//! exceeds \f$a_{\max}\f$, as for a structure declared with `alignas`.
//!
//! `origin<R, J>(levels, span)` computes the origin assigned to leaf \f$J\f$:
//!
//! | Block levels | Origin | Form |
//! |--------------|--------|------|
//! | none | \f$\mathrm{ap}(R, J, W)\f$ | a `std::size_t` |
//! | all static | \f$\mathrm{ap}(R, J, \ell_T)\f$ for a flat record | a `kwk::constant` |
//! | one known at run time | \f$\mathrm{ap}(R, J, \ell_T)\f$ for a flat record | a `std::size_t` |
//!
//! `origin` reads the span only when the region contains no block level, and the returned type
//! determines whether the fiber stores a static or a run-time origin.
//!
//! `step<R, J>(levels, slot)` computes the byte step that separates slot \f$k\f$ from the first
//! slot in the region, for leaf \f$J\f$. The slot has the type `kwk::config::position_type`,
//! `std::size_t` by default, so \f$k \ge 0\f$. For flat records:
//!
//! \f[
//!   \mathrm{step}_J(k) = \begin{cases} k\,|V_J| & \text{without block level} \\
//!   \lfloor k / \ell_0 \rfloor\,u(R, 0) + (k \bmod \ell_0)\,|V_J| & \text{with the level } \ell_0
//!   \end{cases}
//! \f]
//!
//! `step<R, J>(levels, position, stride)` flattens the coordinates \f$(p_i)\f$ and the stride
//! \f$(s_i)\f$, then adds one term per axis:
//!
//! \f[
//!   \mathrm{step}_J(p, s) = \sum_i p_i\,\mathrm{step}_J(s_i).
//! \f]
//!
//! With a block level, \f$\mathrm{step}_J\f$ is not additive, and this sum is the byte step that
//! reaches the coordinates under two conditions:
//!
//! - no step is negative, since each step is converted to `kwk::config::position_type` before
//!   \f$\mathrm{step}_J(s_i)\f$ is computed. The [builder](@ref kwk_dev_builder_checks) refuses a
//!   negative step in `kwk::of_stride`.
//! - the axes whose step is smaller than a level stay inside one block, and every other step is a
//!   multiple of that level. `make_levels` gives a table such levels, and the builder checks
//!   `keeps_levels` on a view over a region with blocks.
//!
//! Because this sum is evaluated in `std::size_t`, modulo \f$2^{64}\f$, negative coordinates
//! produce the same step as a signed computation would.
//!
//! `region_bytes<R>(levels, span)` returns how many bytes the region occupies: 0 when the span is
//! 0, \f$\mathrm{ap}(R, n, W)\f$ without block level, and
//! \f$\lceil W / \ell_T \rceil\,u(R, T)\f$ otherwise, so the last block is always counted
//! whole. The public function `kwk::region_bytes<Kind, Order>(shape, stride)` computes the levels
//! and the span before calling it, and returns the span multiplied by `sizeof(Kind)` for scalar
//! kinds, which gives 28 bytes for 7 `float`.
//!
//! The canonical stride of a shape under a [storage order](@ref kwk_dev_layout_order) is
//! `kwk::to_stride(shape, order)`. `kwk::order::aos` has the column-major mapping, in which the
//! first axis has the step 1, whereas `kwk::order::soa` and `kwk::order::aosoa` have the row-major
//! mapping.
//!
//! For the record that contains a `float` named `f` and a `double` named `d`, over the shape
//! `{2, 4}` and under the canonical stride of each storage order, these functions return the
//! following values, where \f$q\f$ and \f$r\f$ denote the quotient and the remainder obtained
//! when dividing \f$k\f$ by 4:
//!
//! | Storage order | Stride | Block levels | Unit | Origin of `f` | Origin of `d` | \f$\mathrm{step}_f(k)\f$ | \f$\mathrm{step}_d(k)\f$ | Region |
//! |---------------|--------|--------------|------|---------------|---------------|--------------------------|--------------------------|--------|
//! | SoA, `kwk::order::soa` | \f$(4, 1)\f$ | none | none | 0 | 32 | \f$4k\f$ | \f$8k\f$ | 96 |
//! | AoS, `kwk::order::aos` | \f$(1, 2)\f$ | 1 | 16 | 0 | 8 | \f$16k\f$ | \f$16k\f$ | 128 |
//! | AoSoA, `kwk::order::aosoa` | \f$(4, 1)\f$ | 4 | 48 | 0 | 16 | \f$48q + 4r\f$ | \f$48q + 8r\f$ | 96 |
//!
//! In AoSoA, the origins 0 and 16 locate both fields inside a block that occupies 48 bytes and
//! contains four `float` followed by four `double`. The element located at position \f$(1, 2)\f$
//! occupies these bytes:
//!
//! | Storage order | Slot | Byte of `f` | Byte of `d` |
//! |---------------|------|-------------|-------------|
//! | SoA | \f$1 \cdot 4 + 2 = 6\f$ | \f$0 + 4 \cdot 6 = 24\f$ | \f$32 + 8 \cdot 6 = 80\f$ |
//! | AoS | \f$1 + 2 \cdot 2 = 5\f$ | \f$0 + 16 \cdot 5 = 80\f$ | \f$8 + 16 \cdot 5 = 88\f$ |
//! | AoSoA | \f$1 \cdot 4 + 2 = 6\f$ | \f$0 + 48 + 4 \cdot 2 = 56\f$ | \f$16 + 48 + 8 \cdot 2 = 80\f$ |
//!
//! The position form returns identical bytes: in AoSoA, \f$\mathrm{step}_f(4) = 48\f$ and
//! \f$\mathrm{step}_f(1) = 4\f$, which places `f` at \f$1 \cdot 48 + 2 \cdot 4 = 56\f$.
//!
//! Two additional functions convert byte steps:
//!
//! - `slot_at<R>(levels, bytes)` inverts the step computed for leaf 0. For a flat record with the
//!   level \f$\ell_0\f$ and a byte count \f$b\f$ that is a value of \f$\mathrm{step}_0\f$, it
//!   returns \f$\lfloor b / u(R, 0) \rfloor\,\ell_0 + (b \bmod u(R, 0)) / |V_0|\f$. With level 4,
//!   unit 48, and a leaf of 4 bytes, the values obtained in AoSoA, 52 bytes correspond to slot
//!   \f$\lfloor 52 / 48 \rfloor \cdot 4 + (52 \bmod 48) / 4 = 5\f$.
//! - `projected_stride<R, J>(levels, shape, stride, order)` computes the stride used by the field
//!   view over leaf \f$J\f$.
//!
//! `make_levels` and `keeps_levels`, defined in the same header, respectively compute and check the
//! block levels of the [base space](@ref kwk_dev_base_space), which has the byte map of each
//! storage order.
//!
//! @section kwk_dev_record_padding Padding and alignment
//!
//! Values always start at a multiple of the alignment that their leaf requires:
//!
//! - inside a group containing \f$k\f$ elements, the values of leaf \f$j\f$ start where the
//!   preceding values end, rounded up to \f$a_j\f$.
//! - group sizes are rounded up to \f$a_{\max}\f$.
//! - blocks that contain a single element are additionally rounded up to `alignof(R)`.
//! - tables allocate storage aligned on `kind_alignment_v`, computed from their kind.
//!
//! In SoA, the group covers the whole region. `kumi::tuple<float, double>` over 5 elements yields
//! the origins 0 and \f$A_8(20) = 24\f$ and a region occupying 64 bytes, including 4 padding bytes
//! inserted after the `float` values. `kumi::tuple<char, double>` over 3 elements yields the
//! origins 0 and 8 and a region occupying 32 bytes.
//!
//! In AoS, each element reproduces the layout that a C++ structure declaring identical fields in
//! identical order would receive, including nested records and their padding.
//! `kumi::tuple<char, double, std::int16_t>` yields the origins 0, 8, and 16 and occupies 24 bytes,
//! so 3 elements require 72 bytes.
//!
//! AoS views created over an array of user structures advance by the unit computed from the leaves,
//! so the builder requires through a `static_assert` that this unit equals `sizeof` applied to the
//! structure. It therefore refuses a structure that declares a `double`, an `int`, and a `long[2]`
//! while exposing only the first two members through the tuple protocol, because the unit equals
//! 16 bytes whereas `sizeof` returns 32.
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
//! `alignof` applied to that record and occupies a size rounded up to the same alignment, exactly
//! as C++ structures do. `kumi::tuple<char, kumi::tuple<kumi::tuple<double, char>, char>, short>`
//! yields the origins 0, 8, 16, 24, and 32 and occupies 40 bytes, which match the `offsetof` and
//! `sizeof` values obtained from the equivalent structure.
//!
//! When the region contains several block levels, they follow the nesting of the record from the
//! outside in: fields declared by the record alternate at the outermost level \f$\ell_T\f$, fields
//! nested inside each one alternate at level \f$\ell_{T-1}\f$, and so on. The functions use four
//! definitions:
//!
//! - \f$\mathrm{depth}(R, J)\f$, implemented by `depth_v`, equals 0 for flat records, and otherwise
//!   1 plus the depth computed for the same leaf inside the field that contains it.
//! - \f$R_L\f$, implemented by `descent_at`, denotes the record whose blocks of level \f$L\f$
//!   contain the leaf: \f$R\f$ at level \f$T\f$, then the field containing the leaf, descending by
//!   one level at a time.
//! - `region<R, L>(W, levels)` returns how many bytes \f$W\f$ elements occupy when read at level
//!   \f$L\f$, namely \f$\rho(R, W, L) = \lceil W / \ell_L \rceil\,u(R, L)\f$. The ceiling counts
//!   the last block whole, so \f$\ell_L\f$ need not divide \f$W\f$.
//! - `elements_prefix<R, L, G>(levels)` returns how many bytes the first \f$G\f$ fields of \f$R\f$
//!   occupy inside a block of level \f$L\f$. Writing \f$F_G\f$ for field \f$G\f$ and \f$b_G\f$ for
//!   `alignof` applied to it, \f$P_0 = 0\f$ and
//!   \f$P_{G+1} = A_{b_G}(P_G) + \rho(F_G, \ell_L, L - 1)\f$.
//!
//! At level 0, the unit of a nested record is \f$\mathrm{ap}(R, n, \ell_0)\f$ over its leaves, or
//! the size of the equivalent C++ structure when \f$\ell_0 = 1\f$. For \f$L \ge 1\f$, it equals
//! \f$P\f$ over all its fields, rounded up to `alignof(R)`. The origin assigned to a leaf equals
//! \f$P_g\f$, rounded up to the alignment required by the field \f$g\f$ that contains this leaf,
//! plus the origin computed for the leaf inside that field at level \f$L - 1\f$.
//!
//! Computing the byte step unwinds the levels from \f$T\f$ down to
//! \f$p = \max(T - \mathrm{depth}(R, J), 0)\f$. With \f$r_{T+1} = k\f$, each of these levels
//! \f$L\f$ gives the quotient \f$q_L = \lfloor r_{L+1} / \ell_L \rfloor\f$ and the remainder
//! \f$r_L = r_{L+1} \bmod \ell_L\f$, and
//!
//! \f[
//!   \mathrm{step}_J(k) = \sum_{L = p}^{T} q_L\,u(R_L, L) + r_p\,|V_J|.
//! \f]
//!
//! Levels under \f$p\f$ are never read for that leaf.
//!
//! The leaves of `kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>` are written
//! \f$a_0, a_1, b_0, b_1\f$. A table that stores 4 elements of this record in a region using the
//! levels \f$(2, 4)\f$ occupies 64 bytes: `unit` returns \f$\mathrm{ap}(\cdot, 2, 2) = 16\f$ for
//! either field at level 0, `region` returns 32 for that field over 4 elements, and `unit` returns
//! 64 for the whole record at level 1. The resulting origins are 0, 8, 32, and 40.
//!
//! ```{.unparsed}
//!  byte    0        8        16       24       32       40       48       56       64
//!          | a0 a0  | a1 a1  | a0 a0  | a1 a1  | b0 b0  | b1 b1  | b0 b0  | b1 b1  |
//!  element   0  1     0  1     2  3     2  3     0  1     0  1     2  3     2  3
//! ```
//!
//! Reaching slot 3 requires a byte step equal to \f$0 \cdot 64 + 1 \cdot 16 + 1 \cdot 4 = 20\f$ for
//! each of the four leaves, which have the same size and whose fields have the same unit, and
//! element 3 therefore stores \f$b_1\f$ at byte \f$40 + 20 = 60\f$.
//!
//! In the labeled record that contains `vec`, a `kumi::tuple<float, double>`, and `tag`, an `int`,
//! stored over the 96 elements of the shape \f$(2, 3, (2, 2, (2, 2)))\f$ under the levels
//! \f$(4, 16, 96)\f$, the three leaves have the depth 1, `tag` included, since the record is not
//! flat. Computing the byte step consequently reads only the levels 96 and 16: inside a block
//! containing 16 elements, `vec` occupies 192 bytes, 16 `float` followed by 16 `double`, and `tag`
//! occupies 64 bytes, 16 `int`. The resulting origins are 0, 64, and 1152, and the region, one
//! block of level 96, occupies 1536 bytes.
//!
//! @section kwk_dev_record_read Read forms of a collection
//!
//! Regions are called linear when the byte step computed for each leaf is proportional to the
//! slot. `kwk::__::linear_v`, defined in `region.hpp`, is true for such regions:
//!
//! | Block levels of the region | `linear_v` | Case |
//! |----------------------------|------------|------|
//! | none | `true` | a flat record in SoA |
//! | the constant 1 | `true` | AoS |
//! | one constant other than 1 | `false` | AoSoA with a static level |
//! | one level known at run time | `false` | AoSoA with a level known at run time |
//! | several levels | `false` | a nested record over a nested shape |
//!
//! For the record containing `f` and `d`, stored in AoSoA over the shape `{2, 4}`,
//! \f$\mathrm{step}_f(3) + \mathrm{step}_f(1) = 16\f$ whereas \f$\mathrm{step}_f(4) = 48\f$, so the
//! byte step is not linear.
//!
//! `collection::resolve` selects at compile time how the topology is called, where `base` denotes
//! `storage().data()`:
//!
//! | Collection | Call | Argument |
//! |------------|------|----------|
//! | scalar | `topology()(base, slot)` | the slot the accessor, the finder, or the curve returns |
//! | of records, with a linear region | `topology()(base, region(), slot)` | the same slot |
//! | of records, with a finder or a curve | `topology()(base, region(), slot)` | the same slot, whatever the region |
//! | of records, with a region that is not linear | `topology()(base, region(), coordinates, stride())` | `accessor().locate(position, shape())` |
//!
//! The last call uses the position form: it passes the coordinates that the sink of the
//! [accessor](@ref kwk_dev_accessor_read) receives, counted from 0, and computes no slot.
//! Collections with a generator call neither form.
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
//! | `kwk::of_stride` | `projected_stride`, the byte step of the leaf along each axis over its size |
//! | `kwk::storage_order` | the storage order of `c` |
//! | the pipeline | the accessor of `c`, so the base index and the boundary of `c` apply |
//!
//! Along axis \f$i\f$, the view advances by \f$\mathrm{step}_J(s_i) / |V_J|\f$ slots. Over the
//! shape `{2, 4}`, the views over `f` and `d` receive these strides:
//!
//! | Storage order | Stride of the table | Stride of the view of `f` | Stride of the view of `d` |
//! |---------------|---------------------|---------------------------|---------------------------|
//! | SoA | \f$(4, 1)\f$ | \f$(16 / 4,\ 4 / 4) = (4, 1)\f$ | \f$(32 / 8,\ 8 / 8) = (4, 1)\f$ |
//! | AoS | \f$(1, 2)\f$ | \f$(16 / 4,\ 32 / 4) = (4, 8)\f$ | \f$(16 / 8,\ 32 / 8) = (2, 4)\f$ |
//! | AoSoA | \f$(4, 1)\f$ | \f$(48 / 4,\ 4 / 4) = (12, 1)\f$ | \f$(48 / 8,\ 8 / 8) = (6, 1)\f$ |
//!
//! Views created from an empty collection receive the canonical stride that corresponds to their
//! shape.
//!
//! `I` indexes the leaves listed by `kwk::leaves_t`, so `kwk::get<1>` returns the second leaf
//! nested inside the first field when that field contains two leaves. Collections of records also
//! follow the tuple protocol: `std::tuple_size` is the number of fields of their kind, and element
//! `I` has the type that `kwk::get<I>` returns, the view over leaf `I`. Both index the same members
//! for a flat record, whose fields are its leaves.
//!
//! Views created from an lvalue borrow the memory that this lvalue owns, whereas calling
//! `kwk::get<I>` on a temporary table returns a `kwk::__::expiring_view`, which can only be used as
//! the source of a table.
//!
//! `kwk::get<I>` refuses three categories of collections:
//!
//! - collections that use a parametric sink, through a `static_assert`.
//! - collections where the size of the leaf does not divide the byte step computed along an axis
//!   whose extent differs from 1, through a `static_assert` when the shape, the stride, and the
//!   levels are static, and through a `KIWAKU_ASSUME` otherwise.
//! - collections with a generator, which provide no storage, so the call does not compile.
//!
//! The second case applies to `kumi::tuple<point, char>` stored in AoSoA, where `point` is a scalar
//! kind occupying 12 bytes. Because a block containing 8 elements occupies 104 bytes, which 12 does
//! not divide, `kwk::get<0>` is refused over the shape `{4, 8}` and accepted over `{1, 8}`.
//!
//! The table `t` stores 8 records, each containing a `float` named `f` and a `double` named `d`,
//! over the shape `{2, 4}` and in SoA, the interleaving of the default storage order,
//! `kwk::order::row_major`. Slot \f$k\f$ contains the values \f$k\f$ and \f$10k\f$, and
//! `t->topology()` stores the origins 0 and 32.
//!
//! `byte_of` returns how many bytes separate `t->storage().data()` from the object passed as
//! argument. Position \f$(1, 2)\f$ corresponds to slot 6, where `f` is located at byte 24 and `d`
//! at byte 80, and both field views return references to these bytes.
//!
//! `kumi::get<kumi::name<"d"> {}>` selects the field named `d` inside an element. Writing to
//! `d[1, 2]` changes the value read through `t[1, 2]`, and writing to the field `d` selected from
//! `t[0, 3]` changes the value read through `d[0, 3]`.
//!
//! @include doc/developer/record.cpp
