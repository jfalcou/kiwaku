//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <kumi/tuple.hpp>

//==================================================================================================
// The AXES are the ground truth of a space's arrangement : a type-level object naming the space's
// RECORD (the kind, a product, or its scalar element) and the RECORD AXIS' splice position `d`
// among the space's `K` spatial axes (ordered slowest to fastest). The record axis is a
// FIRST-CLASS axis, spliced into the ordered axis list by the storage order's splice rule :
//   + splice_first       : `d = 0`      — SoA (each leaf a contiguous fiber).
//   + splice_penultimate : `d = K - 1`  — AoSoA (the field run blocked over the last axis).
//   + splice_last        : `d = K`      — AoS (the record run).
// There are no other splice positions : the rule has exactly these three values. The axes are
// templated on the (record, order) pair — NEVER on the shape — and the shape only names the
// spatial axis count `K` and the last flat extent at the read site.
//
// The axes are ALSO the ground truth of the byte space, read at the read site with the shape :
//   + record run (splice last) : the flat dot product `index · R`, the record's aligned size.
//   + blocked (splice penultimate over a static last extent) : `(index / W) · P + (index % W) ·
//     elsize`, W the shape's last flat extent, P the record's aligned `W`-element footprint.
//   + otherwise (SoA / scalar) : the flat walk — `index · elsize`, the leaf's own size threaded in.
// R and P are ONE aligned-prefix fold (`kwk::__::aligned_prefix`) over the record's leaves, with
// `k` the element count per leaf : 1 for the record, W for the block, count for a flat run. The
// region is the same fold : `count · R`, `(count / W) · P`, or the aligned footprint of the
// `count`-element runs (over-allocated, not packed).
//==================================================================================================

//==================================================================================================
// The splice table : the storage order's splice rule fixes the record axis' position `d` among the
// `K` spatial axes. This is the "define a table, test several splice positions" check : we pin the
// exact `d` for each preset, over the degenerate (1-D) and 0-D corners.
//==================================================================================================
TTS_CASE("Axes : the splice position — the record axis' slot among the spatial axes")
{
  using namespace kwk;
  using K      = kumi::tuple<int, long>;

  using so_a   = __::axes_of<K, __::soa_order_t>;
  using ao_a   = __::axes_of<K, __::aos_order_t>;
  using aoao_a = __::axes_of<K, __::aosoa_order_t>;

  // One spatial axis (K = 1) : SoA splices first (0), AoS last (1), AoSoA penultimate — which
  // coincides with first at K = 1, the degenerate 1-D case.
  TTS_CONSTEXPR_EQUAL((so_a::splice_position<1>()), std::size_t {0});
  TTS_CONSTEXPR_EQUAL((ao_a::splice_position<1>()), std::size_t {1});
  TTS_CONSTEXPR_EQUAL((aoao_a::splice_position<1>()), std::size_t {0});

  // Two spatial axes (K = 2) : the three rules give three distinct slots — 0, 2, 1.
  TTS_CONSTEXPR_EQUAL((so_a::splice_position<2>()), std::size_t {0});
  TTS_CONSTEXPR_EQUAL((ao_a::splice_position<2>()), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((aoao_a::splice_position<2>()), std::size_t {1});

  // A 0-D space (K = 0) : every rule splices at 0 (the record axis alone).
  TTS_CONSTEXPR_EQUAL((so_a::splice_position<0>()), std::size_t {0});
  TTS_CONSTEXPR_EQUAL((ao_a::splice_position<0>()), std::size_t {0});
  TTS_CONSTEXPR_EQUAL((aoao_a::splice_position<0>()), std::size_t {0});
};

TTS_CASE("Axes : the axes name the record, its leaf count, and the order")
{
  using namespace kwk;
  using K    = kumi::tuple<int, long>;

  using so_a = __::axes_of<K, __::soa_order_t>;
  TTS_TYPE_IS((so_a::record), (K));
  TTS_CONSTEXPR_EQUAL((so_a::leaf_count), std::size_t {2});
  TTS_TYPE_IS((so_a::order), (__::soa_order_t));

  // A scalar kind names itself as a one-leaf record.
  using scalar = __::axes_of<double, __::soa_order_t>;
  TTS_TYPE_IS((scalar::record), (double));
  TTS_CONSTEXPR_EQUAL((scalar::leaf_count), std::size_t {1});

  // The order is carried verbatim (a view inherits its parent's order, never changes it).
  using ao_a = __::axes_of<K, __::aos_order_t>;
  TTS_TYPE_IS((ao_a::order), (__::aos_order_t));
};

//==================================================================================================
// The two reading gates : `blocked` (the record axis spliced penultimate over a static last
// extent) and `nested_blocked` (a nested record kind over a nested block hierarchy). SoA never
// blocks (the record is the slowest axis) and the record run (splice last) never does either.
//==================================================================================================
TTS_CASE("Axes : blocked and nested_blocked — the reading's two gates")
{
  using namespace kwk;
  using K = kumi::tuple<int, long>; // a flat record

  // A flat two-axis shape : AoSoA blocks (the record axis penultimate over a static last extent);
  // SoA and AoS never do.
  using S = shape<2, 4>;
  TTS_CONSTEXPR_EQUAL((__::axes_of<K, __::soa_order_t>::blocked<S>()), false);
  TTS_CONSTEXPR_EQUAL((__::axes_of<K, __::aos_order_t>::blocked<S>()), false);
  TTS_CONSTEXPR_EQUAL((__::axes_of<K, __::aosoa_order_t>::blocked<S>()), true);

  // A one-axis shape : AoSoA's penultimate slot coincides with first, so it never blocks (the
  // K >= 2 guard).
  using S1 = shape<4>;
  TTS_CONSTEXPR_EQUAL((__::axes_of<K, __::aosoa_order_t>::blocked<S1>()), false);

  // A nested shape : SoA-over-nested reads flat (never blocked); AoSoA-over-nested blocks over the
  // last flat extent.
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S2 = std::remove_cvref_t<decltype(shp)>;
  TTS_CONSTEXPR_EQUAL((__::axes_of<K, __::soa_order_t>::blocked<S2>()), false);
  TTS_CONSTEXPR_EQUAL((__::axes_of<K, __::aosoa_order_t>::blocked<S2>()), true);

  // A zero LAST extent never blocks (the guarded flat walk) : the zero sits on the last flat axis
  // (a zero in the middle of the flat list is a regular extent — the last one decides).
  auto shp0 = kwk::shape {
      2_c, kwk::shape {4_c, 0_c}
  };
  using Sz = std::remove_cvref_t<decltype(shp0)>;
  TTS_CONSTEXPR_EQUAL((__::axes_of<K, __::aosoa_order_t>::blocked<Sz>()), false);

  // nested_blocked : a NESTED record kind over a nested block hierarchy (block_count >= 2). A flat
  // record never engages it, whatever the shape.
  using NK = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>; // a nested record
  using NS =
      kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>; // a doubly-nested shape (block_count 2)
  TTS_CONSTEXPR_EQUAL((__::axes_of<K, __::soa_order_t>::nested_blocked<S2>()), false);
  TTS_CONSTEXPR_EQUAL((__::axes_of<NK, __::soa_order_t>::nested_blocked<NS>()), true);
};

TTS_CASE("Axes : block_extent — the three arrangements are three values of the block length")
{
  using namespace kwk;
  using K      = kumi::tuple<int, long>; // leaves 4 + 8 bytes

  // The block length `W` : the single fact the byte readout branches on. The record axis' splice
  // position fixes how many spatial axes it groups into a block, and the three arrangements are
  // three values of it, never three formulas.
  using so_a   = __::axes_of<K, __::soa_order_t>;
  using ao_a   = __::axes_of<K, __::aos_order_t>;
  using aoao_a = __::axes_of<K, __::aosoa_order_t>;

  // The flat reading groups the WHOLE domain (W = count — a runtime value, the walk paces elements
  // on every axis).
  using S7     = shape<7>;
  TTS_EQUAL((so_a::block_extent<S7>(std::size_t {5})), std::size_t {5});

  // The record run (splice last) groups a single element (W = 1 — a compile-time constant).
  TTS_CONSTEXPR_EQUAL((ao_a::block_extent<S7>(std::size_t {16})), std::size_t {1});

  // The blocked reading (splice penultimate over a static last extent) groups the last flat axis
  // (W = the shape's last flat extent — a compile-time constant, the shape's own fact).
  using S = shape<2, 4>;
  TTS_CONSTEXPR_EQUAL((aoao_a::block_extent<S>(std::size_t {8})), std::size_t {4});

  // A zero LAST extent never blocks : the reading is flat, so W is the whole domain (count), never
  // the zero last extent (which would divide by zero in the walk).
  auto shp0 = kwk::shape {
      2_c, kwk::shape {4_c, 0_c}
  };
  using Sz = std::remove_cvref_t<decltype(shp0)>;
  TTS_CONSTEXPR_EQUAL((aoao_a::blocked<Sz>()), false);
  TTS_EQUAL((aoao_a::block_extent<Sz>(std::size_t {4})), std::size_t {4});
};

TTS_CASE("Axes : flat SoA — each leaf paces by its own size")
{
  using namespace kwk;
  using K    = kumi::tuple<int, double>; // leaves 4 + 8 bytes, record footprint 16
  using S    = shape<4>;

  using ax_t = __::axes_of<K, __::soa_order_t>;
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);

  // The closed form : the contiguous `index · elsize` walk.
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(int))), std::size_t {12});
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(double))), std::size_t {24});

  // The region : the aligned footprint of the field blocks — the same fold as the record, over the
  // whole count (over-allocated, not packed : the running sum ends aligned).
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {4})), std::size_t {48});
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {5})), std::size_t {64});
};

TTS_CASE("Axes : the flat region is the aligned footprint (no packing)")
{
  using namespace kwk;
  using K    = kumi::tuple<char, int, char>; // leaves 1 + 4 + 1 bytes
  using S    = shape<3>;

  using ax_t = __::axes_of<K, __::soa_order_t>;

  // The run ends at 19, not aligned : the region rounds up to the leaves' largest alignment (4) —
  // the count·sizeof runs are over-allocated, never packed to the tight end.
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {3})), std::size_t {20});

  // The per-leaf walk is unaffected.
  TTS_EQUAL((ax_t::step<S>(std::size_t {2}, sizeof(char))), std::size_t {2});
  TTS_EQUAL((ax_t::step<S>(std::size_t {2}, sizeof(int))), std::size_t {8});
};

TTS_CASE("Axes : flat AoS — every axis paces by the record")
{
  using namespace kwk;
  using K    = kumi::tuple<int, long>; // record size R = 16
  using S    = shape<5>;

  using ax_t = __::axes_of<K, __::aos_order_t>;

  // The record axis is LAST : the record run — every axis paces the record, whose aligned size is
  // the one-element fold over the record's leaves.
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((kwk::__::aligned_prefix<ax_t::record, kwk::__::leaf_count_v<ax_t::record>>(1)),
            std::size_t {16});

  // The closed form : `index · R`, leaf-INDEPENDENT (the leaf's in-record offset is its origin, on
  // the fiber — not the step).
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(int))), std::size_t {48});
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(long))), std::size_t {48});

  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {5})), std::size_t {80});
};

TTS_CASE("Axes : AoS over a nested shape — the record run ignores the nesting")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>; // record size R = 16
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S    = std::remove_cvref_t<decltype(shp)>;
  using ax_t = __::axes_of<K, __::aos_order_t>;

  // The record axis is LAST on a 4-axis space, and a block is just a run of the shared index
  // domain : the read is the flat `index · R` walk regardless of the nesting — never blocked.
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(int))), std::size_t {80});
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(long))), std::size_t {80});

  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {16})), std::size_t {256});
};

TTS_CASE("Axes : flat AoSoA — the field run is grouped into blocks over the last axis")
{
  using namespace kwk;
  using K    = kumi::tuple<int, long>; // record size R = 16
  using S    = shape<2, 4>; // a two-axis shape, last flat extent 4 : the block length is 4

  using ax_t = __::axes_of<K, __::aosoa_order_t>;

  // The record axis is penultimate over a flat shape with a STATIC last extent : the blocked
  // (AoSoA) reading — W = 4 (the last flat extent), P = the aligned footprint of a 4-element field
  // run (align_up(4·4, 8) + 4·8 = 48).
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), true);
  TTS_EQUAL((kwk::__::last_extent<S>()), std::size_t {4});
  TTS_EQUAL((kwk::__::aligned_prefix<ax_t::record, kwk::__::leaf_count_v<ax_t::record>>(4)),
            std::size_t {48});

  // The closed form : (index / W) · P + (index % W) · elsize. Index 5 = block 1, in-block 1.
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(int))), std::size_t {48 + 4});
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(long))), std::size_t {48 + 8});

  // The region : whole blocks only — 8 elements = 2 blocks · P.
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {8})), std::size_t {96});
};

TTS_CASE("Axes : AoSoA over a nested shape blocks over the last flat extent")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>; // record size R = 16
  // A 2x2 grid of 2x2 inner groups : the last flat extent is 2 (NOT the inner group's 4 elements).
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S    = std::remove_cvref_t<decltype(shp)>;
  using ax_t = __::axes_of<K, __::aosoa_order_t>;

  // The record axis is penultimate over the nested shape's last flat axis : W = 2 (the last flat
  // extent), P = the aligned footprint of a 2-element field run (align_up(2·4, 8) + 2·8 = 24).
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), true);
  TTS_EQUAL((kwk::__::last_extent<S>()), std::size_t {2});
  TTS_EQUAL((kwk::__::aligned_prefix<ax_t::record, kwk::__::leaf_count_v<ax_t::record>>(2)),
            std::size_t {24});

  // The closed form : (index / W) · P + (index % W) · elsize. Index 5 = block 2, in-block 1.
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(int))), std::size_t {2 * 24 + 4});
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(long))), std::size_t {2 * 24 + 8});

  // The region : whole blocks only — 16 elements = 8 blocks · P.
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {16})), std::size_t {8 * 24});
};

TTS_CASE("Axes : a one-axis AoSoA reads as the flat SoA (no slot to separate the field run)")
{
  using namespace kwk;
  using K    = kumi::tuple<int, long>;
  using S    = shape<4>; // a single axis : the field's first slot IS the penultimate slot

  using ax_t = __::axes_of<K, __::aosoa_order_t>;

  // The axes still name the AoSoA arrangement (a distinct (record, order) fact from SoA — the
  // rule is a type-level value, not a shape-level one) : on a one-axis space the penultimate slot
  // coincides with the first, and no spatial axis remains after the record to block against (the
  // K >= 2 guard), so the READING degenerates to the plain flat one, byte-identical to SoA's.
  TTS_CONSTEXPR_EQUAL((std::is_same_v<ax_t, __::axes_of<K, __::soa_order_t>>), false);
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(int))), std::size_t {12});
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {4})), std::size_t {48});
};

TTS_CASE("Axes : a zero-extent last axis never blocks (the guarded flat walk)")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>;

  // A statically nested shape whose last flat axis has a ZERO static extent : representable (a
  // zero is a static constant) and fully static — but a blocked reading would pace the walk in
  // W = 0 elements (a divide by zero). The AoSoA arrangement must read flat instead.
  auto shp = kwk::shape {
      2_c, kwk::shape {4_c, 0_c}
  };
  using S    = std::remove_cvref_t<decltype(shp)>;
  using ax_t = __::axes_of<K, __::aosoa_order_t>;

  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((kwk::__::last_extent<S>()), std::size_t {0});
  // The flat walk : the leaf's own size threaded in.
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(int))), std::size_t {12});
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(long))), std::size_t {24});
  // The flat region : the aligned footprint of the 4-element field runs.
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {4})), std::size_t {48});
  // The empty region (the shape's real size is 0) spans zero bytes — the boundary the `count / W`
  // group count would divide by zero on, taken outright.
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {0})), std::size_t {0});
};

TTS_CASE("Axes : a single-element inner group is a naturally-aligned record (W = 1)")
{
  using namespace kwk;
  using K    = kumi::tuple<int, long>; // record size R = 16

  // A nested shape whose last flat axis has extent 1 : the AoSoA block length is W = 1, so each
  // "block" is a single element and the blocked walk collapses to the record run (`index · R`).
  auto shp   = kwk::shape {3_c, kwk::shape {1_c}};
  using S    = std::remove_cvref_t<decltype(shp)>;
  using ax_t = __::axes_of<K, __::aosoa_order_t>;

  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), true);
  TTS_EQUAL((kwk::__::last_extent<S>()), std::size_t {1});
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(int))), std::size_t {3 * 16});
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(long))), std::size_t {3 * 16});
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {3})), std::size_t {3 * 16});
};

TTS_CASE("Axes : a scalar kind is the contiguous walk")
{
  using namespace kwk;
  using S    = shape<7>;
  using ax_t = __::axes_of<double, __::soa_order_t>;

  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(double))), std::size_t {24});
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {7})), std::size_t {56});
};

TTS_CASE("Axes : the field view keeps the parent's axes whole")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>;
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S    = std::remove_cvref_t<decltype(shp)>;
  using ax_t = __::axes_of<K, __::soa_order_t>;

  // The field view KEEPS the parent's axes verbatim (the same (record, order) fact, read with the
  // same shape) — no per-leaf projection. The leaf's own size (threaded by the fiber's read)
  // completes the byte world : leaf 1's walk is this same value with sizeof(long), leaf 0's with
  // sizeof(int). SoA-over-nested reads flat, so the walk is the plain `index · elsize`.
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(long))), std::size_t {40});
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(int))), std::size_t {20});
};

TTS_CASE("Axes : the 0-dimensional spaces are the corner cases")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>;

  // A 0-D PRODUCT (the record axis alone) is a record run for every rule : the only axis is the
  // record, so every "element" is a record of R bytes — step leaf-independent, region `count · R`.
  using P0 = __::axes_of<K, __::soa_order_t>;
  TTS_CONSTEXPR_EQUAL((P0::splice_position<0>()), std::size_t {0});
  TTS_CONSTEXPR_EQUAL((P0::blocked<shape<>>()), false);
  TTS_EQUAL((P0::step<shape<>>(std::size_t {3}, sizeof(int))), std::size_t {3 * 16});
  TTS_EQUAL((P0::region_bytes<shape<>>(std::size_t {3})), std::size_t {3 * 16});

  // A 0-D SCALAR names a one-leaf record : the plain `index · elsize` walk, region `count ·
  // sizeof`.
  using S0 = __::axes_of<double, __::soa_order_t>;
  TTS_TYPE_IS((S0::record), (double));
  TTS_CONSTEXPR_EQUAL((S0::leaf_count), std::size_t {1});
  TTS_CONSTEXPR_EQUAL((S0::blocked<shape<>>()), false);
  TTS_EQUAL((S0::step<shape<>>(std::size_t {3}, sizeof(double))), std::size_t {24});
  TTS_EQUAL((S0::region_bytes<shape<>>(std::size_t {3})), std::size_t {24});
};

TTS_CASE("Axes : the self-describing option protocol (a type-level derivation)")
{
  using namespace kwk;
  using K    = kumi::tuple<int, double>;
  using ax_t = __::axes_of<K, __::soa_order_t>;
  ax_t ax {};

  // The "field over itself" protocol : the option is its own value, identified through the axes
  // identifier, labeled from it.
  TTS_TYPE_IS((ax_t::identifier_type), (kwk::__::axes_id));
  TTS_TYPE_IS((ax_t::element_type), (ax_t));
  TTS_EQUAL(ax_t::label(), kumi::str {"Axes"});

  // The identity `operator()` re-identifies the option through its own name (the bag lookup).
  TTS_TYPE_IS((std::remove_reference_t<decltype(ax(__::axes))>), (ax_t));

  // The pass-through `operator=` of the identifier carries the value verbatim into an option bag.
  TTS_TYPE_IS((decltype(__::axes = ax)), (ax_t));

  // The axes are a TYPE-LEVEL derivation : the (record, order) fact, not stored members — the
  // value is empty (EBO-able to one byte).
  TTS_EQUAL(sizeof(ax_t), std::size_t {1});
};

TTS_CASE("Axes : the nested readout — a nested kind over a doubly-nested shape")
{
  using namespace kwk;
  // The confirmed nested bytes : a BALANCED nested kind ((a, b), (c, d)) — every leaf at depth 2 —
  // over a doubly-nested static shape. The readout interleaves the KIND's nesting against the
  // SHAPE's block hierarchy, innermost onto innermost. The flat (single-level) record is the
  // `L = 0` instance of the same walk, so every pre-existing layout stays byte-identical.
  using K = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
  using S = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>;

  // The shape's block-length hierarchy : level 0 = 2 (the innermost {2}), level 1 = 4 (the inner
  // group) — the two block lengths the nested walk paces, innermost onto innermost.
  TTS_CONSTEXPR_EQUAL((__::block_count<S>()), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((__::block_extent<0, S>()), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((__::block_extent<1, S>()), std::size_t {4});

  using so_a = __::axes_of<K, __::soa_order_t>;

  // A nested kind over the nested block hierarchy engages the NESTED readout — the gate is keyed
  // on the kind's nesting (a product element) and the shape's block hierarchy alone, so an
  // UNBALANCED kind (a product element beside a scalar one) engages it too : the readout paces the
  // kind's top-level elements level-wise, a scalar element reading as its flat leaf.
  TTS_CONSTEXPR_EQUAL((so_a::nested_blocked<S>()), true);
  using U    = kumi::tuple<kumi::tuple<int, int>, int>;
  using so_u = __::axes_of<U, __::soa_order_t>;
  TTS_CONSTEXPR_EQUAL((so_u::nested_blocked<S>()), true);
  // ... but a nested kind over a FLAT shape (no block hierarchy) keeps the flat-leaf single-`W`
  // readout.
  using flat_s = kwk::shape<2, 2>;
  TTS_CONSTEXPR_EQUAL((so_a::nested_blocked<flat_s>()), false);

  // The region is the recursive group walk — the two top groups back-to-back, each a run of inner
  // blocks : 4 elements x 4 leaves x 4 bytes = 64 (the block is exactly tight).
  TTS_EQUAL((so_a::region_bytes<S>(std::size_t {4})), std::size_t {64});

  // The per-leaf ORIGINS : the preceding top-level group's region (each over the level's block
  // size) plus the leaf's own aligned prefix — a0 @ 0, b0 @ 8, c0 @ 32, d0 @ 40. The top record
  // paces the outermost level (`block_count - 1` = 1).
  TTS_CONSTEXPR_EQUAL((__::nested_origin<K, 0, 1, S>()), std::size_t {0});
  TTS_CONSTEXPR_EQUAL((__::nested_origin<K, 1, 1, S>()), std::size_t {8});
  TTS_CONSTEXPR_EQUAL((__::nested_origin<K, 2, 1, S>()), std::size_t {32});
  TTS_CONSTEXPR_EQUAL((__::nested_origin<K, 3, 1, S>()), std::size_t {40});

  // The index-dependent WALK : whole inner blocks pace the inner record's aligned 2-element
  // footprint (16), the within-block offset paces the leaf — element e @ (e / 2) * 16 + (e % 2) *
  // 4 = {0, 4, 16, 20}. Leaf-identical here (every leaf an int) : the origin above carries the
  // leaf identity, so the full byte address is origin + walk.
  TTS_EQUAL((so_a::leaf_step<0, S>(std::size_t {0})), std::size_t {0});
  TTS_EQUAL((so_a::leaf_step<0, S>(std::size_t {1})), std::size_t {4});
  TTS_EQUAL((so_a::leaf_step<0, S>(std::size_t {2})), std::size_t {16});
  TTS_EQUAL((so_a::leaf_step<0, S>(std::size_t {3})), std::size_t {20});
  TTS_EQUAL((so_a::leaf_step<3, S>(std::size_t {3})), std::size_t {20}); // leaf d, element 3
  // The full address : d3 @ origin 40 + walk 20 = 60, the last int of the 64-byte region.
  TTS_EQUAL((__::nested_origin<K, 3, 1, S>() + so_a::leaf_step<3, S>(std::size_t {3})),
            std::size_t {60});
};
