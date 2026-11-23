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
// The AXES are the ground truth of a space's arrangement : a compressed, type-level tuple of the
// space's individual axes (the spatial axes, plus the field axis for a product kind). They are
// templated on the axes themselves — never on the (order, kind, shape) triple — and the storage
// order is the permutation that fixes the field axis' position among them. The field axis never
// appears in the shape or the stride.
//
// The axes are ALSO the ground truth of the byte space : each axis paces the layout by its own
// byte jump, read at the read site off the arrangement (the field axis' slot) and the shape (its
// inner-group extent) — never stored. The single byte formula, keyed on the field axis' slot :
//   + field last (AoS)   : the record run — `index · R`, with the record's aligned size `R`.
//   + field penultimate  : the blocked (AoSoA) reading over the innermost axis —
//     `(index / W) · P + (index % W) · elsize`, W the shape's innermost extent, P the record's
//     aligned `W`-element footprint.
//   + field first over a statically nested shape : the same blocked reading (tiled SoA).
//   + otherwise          : the flat walk — `index · elsize`, the leaf's own size threaded in.
// R and P are ONE aligned-prefix fold (`kwk::__::aligned_prefix`) over the record's leaves, with
// `k` the element count per leaf : 1 for the record, W for the block, count for a flat run. The
// region is the same fold : `count · R`, `(count / W) · P`, or the aligned footprint of the
// `count`-element runs (over-allocated — no packing).
//==================================================================================================

//==================================================================================================
// The permutation table : the storage order fixes the field axis' slot, so the inferred AXES are
// a specific permutation of (field, axis<0>, ..., axis<M-1>). This is the "define a table, test
// several axis permutations" check : we pin the exact inferred type for each preset.
//==================================================================================================
TTS_CASE("Axes : the storage order permutes the axes (the field axis' slot)")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>;
  using S  = shape<4>;    // M = 1 spatial axis
  using S2 = shape<2, 3>; // M = 2 spatial axes

  // One spatial axis : SoA is (field, axis<0>), AoS is (axis<0>, field). AoSoA — with a single
  // spatial axis the field is both first and penultimate, so it infers the same tuple as SoA.
  TTS_TYPE_IS((__::axes_of<K, S, __::soa_order_t>),
              (__::axes_t<__::axis_<__::field_id, K>, __::axis_<0, K>>));
  TTS_TYPE_IS((__::axes_of<K, S, __::aos_order_t>),
              (__::axes_t<__::axis_<0, K>, __::axis_<__::field_id, K>>));
  TTS_TYPE_IS((__::axes_of<K, S, __::aosoa_order_t>), (__::axes_of<K, S, __::soa_order_t>));

  // Two spatial axes : the three presets give three distinct field slots — first, last,
  // penultimate — i.e. (field, 0, 1), (0, 1, field), (0, field, 1).
  TTS_TYPE_IS((__::axes_of<K, S2, __::soa_order_t>),
              (__::axes_t<__::axis_<__::field_id, K>, __::axis_<0, K>, __::axis_<1, K>>));
  TTS_TYPE_IS((__::axes_of<K, S2, __::aos_order_t>),
              (__::axes_t<__::axis_<0, K>, __::axis_<1, K>, __::axis_<__::field_id, K>>));
  TTS_TYPE_IS((__::axes_of<K, S2, __::aosoa_order_t>),
              (__::axes_t<__::axis_<0, K>, __::axis_<__::field_id, K>, __::axis_<1, K>>));

  // A scalar kind carries no field axis : the axes are the spatial axes alone.
  TTS_TYPE_IS((__::axes_of<double, S2, __::soa_order_t>),
              (__::axes_t<__::axis_<0, double>, __::axis_<1, double>>));
};

TTS_CASE("Axes : arrangement_order recovers the storage order from the field slot")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>;
  using S2 = shape<2, 3>; // M = 2 spatial axes : three distinct field slots

  // The inverse of the permutation above : the field axis' slot names the arrangement. A view
  // inherits its parent's arrangement (a view never changes the order), so this is how a sub-view
  // re-derives its axes with no stored order — the slot, not the order, is the ground truth.
  TTS_TYPE_IS((__::arrangement_order<__::axes_of<K, S2, __::soa_order_t>>), (__::soa_order_t));
  TTS_TYPE_IS((__::arrangement_order<__::axes_of<K, S2, __::aos_order_t>>), (__::aos_order_t));
  TTS_TYPE_IS((__::arrangement_order<__::axes_of<K, S2, __::aosoa_order_t>>), (__::aosoa_order_t));
};

//==================================================================================================
// The field axis is recognized by its ID, wherever the permutation places it — the axes tuple
// finds it by identity, not by a fixed position.
//==================================================================================================
TTS_CASE("Axes : the field axis is found by identity at any slot")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>;

  // Field first (SoA slot).
  using A0 = __::axes_t<__::axis_<__::field_id, K>, __::axis_<0, K>, __::axis_<1, K>>;
  TTS_CONSTEXPR_EQUAL((A0::field_pos < A0::naxes), true); // the list carries a field axis
  TTS_EQUAL(A0::field_pos, std::size_t {0});
  TTS_TYPE_IS((A0::record), (K));

  // Field last (AoS slot).
  using A2 = __::axes_t<__::axis_<0, K>, __::axis_<1, K>, __::axis_<__::field_id, K>>;
  TTS_EQUAL(A2::field_pos, std::size_t {2});
  TTS_TYPE_IS((A2::record), (K));

  // Field penultimate (AoSoA slot).
  using A1 = __::axes_t<__::axis_<0, K>, __::axis_<__::field_id, K>, __::axis_<1, K>>;
  TTS_EQUAL(A1::field_pos, std::size_t {1});
  TTS_TYPE_IS((A1::record), (K));

  // No field axis (a scalar space) : the record is the axes' common element.
  using S = __::axes_t<__::axis_<0, double>, __::axis_<1, double>>;
  TTS_CONSTEXPR_EQUAL((S::field_pos < S::naxes), false); // no field axis : a scalar space
  TTS_EQUAL(S::field_pos, std::size_t {2});
  TTS_TYPE_IS((S::record), (double));
};

TTS_CASE("Axes : flat SoA — each leaf paces by its own size")
{
  using namespace kwk;
  using K    = kumi::tuple<int, double>; // leaves 4 + 8 bytes, record footprint 16
  using S    = shape<4>;

  // No arrangement qualification : not a record run, not blocked over the inner group — the flat
  // walk, the leaf's own size threaded in.
  using ax_t = __::axes_of<K, S, __::soa_order_t>;
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);

  // The closed form : the contiguous `index · elsize` walk.
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(int))), std::size_t {12});
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(double))), std::size_t {24});

  // The region : the aligned footprint of the field blocks — the same fold as the record, over
  // the whole count (over-allocated, not packed : the running sum ends aligned).
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {4})), std::size_t {48});
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {5})), std::size_t {64});
};

TTS_CASE("Axes : the flat region is the aligned footprint (no packing)")
{
  using namespace kwk;
  using K    = kumi::tuple<char, int, char>; // leaves 1 + 4 + 1 bytes
  using S    = shape<3>;

  using ax_t = __::axes_of<K, S, __::soa_order_t>;

  // The run ends at 19, not aligned : the region rounds up to the leaves' largest alignment (4) —
  // the count·sizeof runs are over-allocated, never packed to the tight end.
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {3})), std::size_t {20});

  // The per-leaf walk is unaffected.
  TTS_EQUAL((ax_t::step<S>(std::size_t {2}, sizeof(char))), std::size_t {2});
  TTS_EQUAL((ax_t::step<S>(std::size_t {2}, sizeof(int))), std::size_t {8});
};

TTS_CASE("Axes : block_extent — the three arrangements are three values of the block length")
{
  using namespace kwk;
  using K   = kumi::tuple<int, long>; // leaves 4 + 8 bytes
  auto shp0 = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S      = std::remove_cvref_t<decltype(shp0)>;

  // The block length `W` : the single fact the byte readout branches on. The field axis' slot
  // fixes how many spatial axes it groups into a block, and the three arrangements are three
  // values of it, never three formulas.
  using so_a   = __::axes_of<K, S, __::soa_order_t>;        // field first
  using ao_a   = __::axes_of<K, S, __::aos_order_t>;        // field last
  using aoao_a = __::axes_of<K, S, __::aosoa_order_t>;      // field penultimate
  using flat   = __::axes_of<K, shape<7>, __::soa_order_t>; // a flat (non-nested) shape

  // The flat reading groups the WHOLE domain (W = count — a runtime value, the walk paces
  // elements on every axis).
  TTS_EQUAL((flat::block_extent<shape<7>>(std::size_t {5})), std::size_t {5});
  // The record run (field last) groups a single element (W = 1 — a compile-time constant).
  TTS_CONSTEXPR_EQUAL((ao_a::block_extent<S>(std::size_t {16})), std::size_t {1});
  // The blocked readings (field first or penultimate over a static inner group) group the inner
  // group (W = the shape's innermost extent — a compile-time constant, the shape's own fact).
  TTS_CONSTEXPR_EQUAL((so_a::block_extent<S>(std::size_t {16})), std::size_t {4});
  TTS_CONSTEXPR_EQUAL((aoao_a::block_extent<S>(std::size_t {16})), std::size_t {4});
  // A zero-extent inner group never blocks : the reading is flat, so W is the whole domain
  // (count), never the zero inner extent (which would divide by zero in the walk).
  auto shp0z = kwk::shape {
      2_c, kwk::shape {0_c, 4_c}
  };
  using Sz     = std::remove_cvref_t<decltype(shp0z)>;
  using flat_z = __::axes_of<K, Sz, __::soa_order_t>;
  TTS_CONSTEXPR_EQUAL((flat_z::blocked<Sz>()), false);
  TTS_EQUAL((flat_z::block_extent<Sz>(std::size_t {4})), std::size_t {4});
};

TTS_CASE("Axes : each axis carries its count — the layout tree's radix")
{
  using namespace kwk;
  using K = kumi::tuple<int, long>; // a 2-leaf record

  // A spatial axis groups ONE record element (radix 1) ; the field axis groups the WHOLE record
  // (radix = the record's leaf count : 2 here, 4 for an RGBA pixel). A void element (an unnamed
  // descriptor) names no element, so its count is 0.
  TTS_CONSTEXPR_EQUAL((__::axis_<0, int>::count), std::size_t {1});
  TTS_CONSTEXPR_EQUAL((__::axis_<__::field_id, K>::count), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((__::axis_<0, void>::count), std::size_t {0});

  // `record_leaf_count` reads that radix off the field axis : the aligned-prefix fold runs to
  // completion over the field axis' count leaves. A product's count is the record's leaf count ;
  // a scalar names one element ; a 0-D scalar names none.
  using S      = shape<4>;
  using so_a   = __::axes_of<K, S, __::soa_order_t>;
  using scalar = __::axes_of<double, shape<7>, __::soa_order_t>;
  using zero   = __::axes_t<>;
  TTS_CONSTEXPR_EQUAL((so_a::record_leaf_count), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((scalar::record_leaf_count), std::size_t {1});
  TTS_CONSTEXPR_EQUAL((zero::record_leaf_count), std::size_t {0});
};

TTS_CASE("Axes : tiled (nested) SoA — the record's aligned W-element footprint")
{
  using namespace kwk;
  using K   = kumi::tuple<int, long>; // leaves 4 + 8 bytes, record footprint 16
  // A 2x2 grid of 2x2 inner groups : W = 4 elements per block.
  auto shp0 = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S    = std::remove_cvref_t<decltype(shp0)>;
  using ax_t = __::axes_of<K, S, __::soa_order_t>;

  // The field-first arrangement IS blocked over the nested shape's inner group : W = 4 (the
  // shape's innermost extent), P = the aligned footprint of one 4-element block —
  // align_up(4·4, 8) + 4·8 = 48 (the record-padded 4·16 = 64 would over-allocate).
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), true);
  TTS_EQUAL((kwk::__::innermost_extent<S>()), std::size_t {4});
  TTS_EQUAL((kwk::__::aligned_prefix<ax_t::record, kwk::__::leaf_count_v<ax_t::record>>(4)),
            std::size_t {48});

  // The closed form : (index / W) · P + (index % W) · elsize. Index 5 = block 1, in-block 1.
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(int))), std::size_t {48 + 4});
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(long))), std::size_t {48 + 8});

  // The region : whole blocks only — 16 elements = 4 blocks · P.
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {16})), std::size_t {192});
};

TTS_CASE("Axes : flat AoS — every axis paces by the record")
{
  using namespace kwk;
  using K    = kumi::tuple<int, long>; // record size R = 16
  using S    = shape<5>;

  using ax_t = __::axes_of<K, S, __::aos_order_t>;

  // The field is LAST : the record run — every axis paces the record, whose aligned size is the
  // one-element fold over the record's leaves.
  TTS_EQUAL(ax_t::field_pos, std::size_t {1});
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((kwk::__::aligned_prefix<ax_t::record, kwk::__::leaf_count_v<ax_t::record>>(1)),
            std::size_t {16});

  // The closed form : `index · R`, leaf-INDEPENDENT (the leaf's in-record offset is its origin,
  // on the fiber — not the step).
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(int))), std::size_t {48});
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(long))), std::size_t {48});

  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {5})), std::size_t {80});
};

TTS_CASE("Axes : tiled AoS — the record run ignores the nesting")
{
  using namespace kwk;
  using K   = kumi::tuple<int, long>; // record size R = 16
  // W = 4 records per block.
  auto shp0 = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S    = std::remove_cvref_t<decltype(shp0)>;
  using ax_t = __::axes_of<K, S, __::aos_order_t>;

  // The field is LAST on a 5-axis tuple, and a block is just a run of the shared index domain :
  // the read is the flat `index · R` walk regardless of the nesting — never blocked.
  TTS_EQUAL(ax_t::field_pos, std::size_t {4});
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(int))), std::size_t {80});
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(long))), std::size_t {80});

  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {16})), std::size_t {256});
};

TTS_CASE("Axes : flat AoSoA — the field run is grouped into blocks over the innermost axis")
{
  using namespace kwk;
  using K    = kumi::tuple<int, long>; // record size R = 16
  using S    = shape<2, 4>; // a two-axis shape, innermost extent 4 : the block length is 4

  using ax_t = __::axes_of<K, S, __::aosoa_order_t>;

  // The field axis is penultimate over a flat shape with a STATIC innermost extent : the blocked
  // (AoSoA) reading — W = 4 (the innermost extent), P = the aligned footprint of a 4-element
  // field run (align_up(4·4, 8) + 4·8 = 48).
  TTS_EQUAL(ax_t::field_pos, std::size_t {1});
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), true);
  TTS_EQUAL((kwk::__::innermost_extent<S>()), std::size_t {4});
  TTS_EQUAL((kwk::__::aligned_prefix<ax_t::record, kwk::__::leaf_count_v<ax_t::record>>(4)),
            std::size_t {48});

  // The closed form : (index / W) · P + (index % W) · elsize. Index 5 = block 1, in-block 1.
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(int))), std::size_t {48 + 4});
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(long))), std::size_t {48 + 8});

  // The region : whole blocks only — 8 elements = 2 blocks · P.
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {8})), std::size_t {96});
};

TTS_CASE("Axes : a one-axis AoSoA reads as the flat SoA (no slot to separate the field run)")
{
  using namespace kwk;
  using K    = kumi::tuple<int, long>;
  using S    = shape<4>; // a single axis : the field's first slot IS the penultimate slot

  using ax_t = __::axes_of<K, S, __::aosoa_order_t>;

  // The field is FIRST (the same tuple a SoA table infers), there is no spatial axis after it to
  // block against, and the shape is flat : the reading degenerates to the plain flat one.
  TTS_TYPE_IS((ax_t), (__::axes_of<K, S, __::soa_order_t>));
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(int))), std::size_t {12});
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {4})), std::size_t {48});
};

TTS_CASE("Axes : a zero-extent inner group never blocks (the guarded flat walk)")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>;

  // A statically nested shape whose inner group has a ZERO static extent : representable (a zero
  // is a static constant) and fully static — but a blocked reading would pace the walk in W = 0
  // elements (a divide by zero). The field-first (tiled SoA) arrangement must read flat instead.
  auto shp = kwk::shape {
      2_c, kwk::shape {0_c, 4_c}
  };
  using S    = std::remove_cvref_t<decltype(shp)>;
  using ax_t = __::axes_of<K, S, __::soa_order_t>;

  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((kwk::__::innermost_extent<S>()), std::size_t {0});
  // The flat walk : the leaf's own size threaded in.
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(int))), std::size_t {12});
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(long))), std::size_t {24});
  // The flat region : the aligned footprint of the 4-element field runs.
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {4})), std::size_t {48});
  // The empty region (the shape's real size is 0) spans zero bytes — the boundary the `count / W`
  // group count would divide by zero on, taken outright.
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {0})), std::size_t {0});
};

TTS_CASE("Axes : a scalar kind is the contiguous walk")
{
  using namespace kwk;
  using S    = shape<7>;
  using ax_t = __::axes_of<double, S, __::soa_order_t>;

  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((ax_t::step<S>(std::size_t {3}, sizeof(double))), std::size_t {24});
  TTS_EQUAL((ax_t::region_bytes<S>(std::size_t {7})), std::size_t {56});
};

TTS_CASE("Axes : the field view keeps the parent's axes whole")
{
  using namespace kwk;
  using K   = kumi::tuple<int, long>;
  auto shp0 = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S    = std::remove_cvref_t<decltype(shp0)>;
  using ax_t = __::axes_of<K, S, __::soa_order_t>;

  // The field view KEEPS the parent's axes verbatim (the same axes, read with the same shape) —
  // no per-leaf projection. The leaf's own size (threaded by the fiber's read) completes the byte
  // world : leaf 1's walk is this same value with sizeof(long), leaf 0's with sizeof(int).
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), true);
  TTS_EQUAL((kwk::__::innermost_extent<S>()), std::size_t {4});
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(long))), std::size_t {48 + 8});
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(int))), std::size_t {48 + 4});
};

TTS_CASE("Axes : the field position selects the reading")
{
  using namespace kwk;
  using K   = kumi::tuple<int, long>;
  auto shp0 = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S      = std::remove_cvref_t<decltype(shp0)>;

  // The field axis' position is a fact of the inferred axes : SoA is field-first, AoS is
  // field-last, AoSoA is field-penultimate.
  using so_a   = __::axes_of<K, S, __::soa_order_t>;
  using ao_a   = __::axes_of<K, S, __::aos_order_t>;
  using aoao_a = __::axes_of<K, S, __::aosoa_order_t>;
  // The nested shape has M = 4 spatial axes, so the axes tuple holds 5 axes : the field is at
  // slot 0 (SoA), 4 (AoS, last) or 3 (AoSoA, penultimate).
  TTS_EQUAL(so_a::field_pos, std::size_t {0});
  TTS_EQUAL(ao_a::field_pos, std::size_t {4});
  TTS_EQUAL(aoao_a::field_pos, std::size_t {3});

  // The position selects the reading over the SAME nested shape : the field-first (SoA) reading
  // paces whole blocks by the aligned W-footprint and the in-block offset by the leaf's size, the
  // field-last (AoS) reading paces every axis by the record, the field-penultimate (AoSoA)
  // reading blocks the field run over the innermost axis (the same blocked walk).
  TTS_CONSTEXPR_EQUAL((so_a::blocked<S>()), true);
  TTS_CONSTEXPR_EQUAL((ao_a::blocked<S>()), false);
  TTS_CONSTEXPR_EQUAL((aoao_a::blocked<S>()), true);
  TTS_EQUAL((so_a::step<S>(std::size_t {5}, sizeof(long))), std::size_t {48 + 8});
  TTS_EQUAL((ao_a::step<S>(std::size_t {5}, sizeof(long))), std::size_t {5 * 16});
  TTS_EQUAL((aoao_a::step<S>(std::size_t {5}, sizeof(long))), std::size_t {48 + 8});
};

TTS_CASE("Axes : the 0-dimensional spaces are the corner cases")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>;

  // A 0-D PRODUCT (the field axis alone) is a record run : the only axis is the field, so every
  // "element" is a record of R bytes — step leaf-independent, region `count · R`.
  using P0 = __::axes_of<K, shape<>, __::soa_order_t>;
  TTS_EQUAL(P0::naxes, std::size_t {1});
  TTS_EQUAL(P0::field_pos, std::size_t {0});
  TTS_CONSTEXPR_EQUAL((P0::blocked<shape<>>()), false);
  TTS_EQUAL((P0::step<shape<>>(std::size_t {3}, sizeof(int))), std::size_t {3 * 16});
  TTS_EQUAL((P0::region_bytes<shape<>>(std::size_t {3})), std::size_t {3 * 16});

  // A 0-D SCALAR names no element : the empty record folds to a zero footprint and the step is
  // the plain walk (`index · elsize`). Its storage is sized at the construction site, never by
  // the axes' byte facts.
  using S0 = __::axes_t<>;
  TTS_EQUAL(S0::naxes, std::size_t {0});
  TTS_TYPE_IS((S0::record), (kumi::tuple<>));
  TTS_CONSTEXPR_EQUAL((S0::blocked<shape<>>()), false);
  TTS_EQUAL((S0::step<shape<>>(std::size_t {3}, sizeof(double))), std::size_t {24});
  TTS_EQUAL((S0::region_bytes<shape<>>(std::size_t {3})), std::size_t {0});
};

TTS_CASE("Axes : the self-describing option protocol (a type-level derivation)")
{
  using namespace kwk;
  using K    = kumi::tuple<int, double>;
  using S    = shape<4>;
  using ax_t = __::axes_of<K, S, __::soa_order_t>;
  ax_t ax {};

  // The "field over itself" protocol : the option is its own value, identified through the
  // axes identifier, labeled from it.
  TTS_TYPE_IS((ax_t::identifier_type), (kwk::__::axes_id));
  TTS_TYPE_IS((ax_t::element_type), (ax_t));
  TTS_EQUAL(ax_t::label(), kumi::str {"Axes"});

  // The identity `operator()` re-identifies the option through its own name (the bag lookup).
  TTS_TYPE_IS((std::remove_reference_t<decltype(ax(__::axes))>), (ax_t));

  // The pass-through `operator=` of the identifier carries the value verbatim into an option bag.
  TTS_TYPE_IS((decltype(__::axes = ax)), (ax_t));

  // The axes are a TYPE-LEVEL derivation : they are a tuple of axis types, not stored members —
  // the value is empty (EBO-able to one byte).
  TTS_EQUAL(sizeof(ax_t), std::size_t {1});
};

TTS_CASE("Axes : any permutation is expressible by hand (the field mid-tuple)")
{
  using namespace kwk;
  using K         = kumi::tuple<int, long>;
  using S         = shape<2, 3, 4>; // M = 3 spatial axes

  // The canonical AoSoA over three spatial axes : the field is PENULTIMATE — (0, 1, field, 2).
  using canonical = __::axes_of<K, S, __::aosoa_order_t>;
  TTS_TYPE_IS(
      (canonical),
      (__::axes_t<__::axis_<0, K>, __::axis_<1, K>, __::axis_<__::field_id, K>, __::axis_<2, K>>));
  TTS_EQUAL(canonical::field_pos, std::size_t {2});
  TTS_CONSTEXPR_EQUAL((canonical::blocked<S>()), true);
  TTS_EQUAL((kwk::__::innermost_extent<S>()), std::size_t {4}); // the innermost extent

  // A hand-written MID-TUPLE permutation (the field at slot 1 of 4 axes) is a valid arrangement
  // of its own : the field is neither last (the record run) nor penultimate (blocked) nor first,
  // so the reading is the plain flat one — the axes are the ground truth, the reading follows the
  // field's position. This is the "deeper permutation" the arrangement model must admit.
  using custom =
      __::axes_t<__::axis_<0, K>, __::axis_<__::field_id, K>, __::axis_<1, K>, __::axis_<2, K>>;
  TTS_EQUAL(custom::field_pos, std::size_t {1});
  TTS_CONSTEXPR_EQUAL((custom::blocked<S>()), false);
  TTS_EQUAL((custom::step<S>(std::size_t {3}, sizeof(int))), std::size_t {12});
  TTS_EQUAL((custom::region_bytes<S>(std::size_t {4})), std::size_t {48});

  // Over a NESTED shape the mid-tuple field is STILL neither first, last nor penultimate : the
  // reading stays the plain flat one (only a field-first, field-last or field-free arrangement
  // groups the nested shape into blocks). The region is value-identical to the tiled (field-first)
  // one — the block is exactly tight — but the step is the flat walk, not the blocked one.
  auto shp2 = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S2 = std::remove_cvref_t<decltype(shp2)>; // the nested 2x2(2x2) shape, 16 elements
  TTS_CONSTEXPR_EQUAL((custom::blocked<S2>()), false);
  TTS_EQUAL((custom::step<S2>(std::size_t {5}, sizeof(int))), std::size_t {20}); // 5 * 4, flat
  TTS_EQUAL((custom::region_bytes<S2>(std::size_t {16})), std::size_t {192});
};

TTS_CASE("Axes : the nested readout — a balanced nested kind over a doubly-nested shape")
{
  using namespace kwk;
  // The confirmed AoSoAoSoA bytes : a BALANCED nested kind ((a, b), (c, d)) — every leaf at depth
  // 2 — over a doubly-nested static shape (4 elements, an inner 2x2 group of 4 paced by blocks of
  // 2). The readout interleaves the KIND's nesting against the SHAPE's block hierarchy, innermost
  // onto innermost. The flat (single-level) record is the `L = 0` instance of the same walk, so
  // every pre-existing layout stays byte-identical.
  using K = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
  using S = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>; // the only extent is the group {2, {2}}

  // The shape's block-length hierarchy : level 0 = 2 (the innermost {2}), level 1 = 4 (the inner
  // group {2, {2}}) — the two block lengths the nested walk paces, innermost onto innermost.
  TTS_CONSTEXPR_EQUAL((__::block_count<S>()), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((__::block_extent<0, S>()), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((__::block_extent<1, S>()), std::size_t {4});

  using so_a = __::axes_of<K, S, __::soa_order_t>;

  // The balanced nested kind over the nested block hierarchy engages the NESTED readout :
  TTS_CONSTEXPR_EQUAL((so_a::nested_blocked<S>()), true);
  // ... and the region is the recursive group walk — the two top groups back-to-back, each a run
  // of inner blocks : 4 elements x 4 leaves x 4 bytes = 64 (the block is exactly tight).
  TTS_EQUAL((so_a::region_bytes<S>(std::size_t {4})), std::size_t {64});

  // The gate is selective : an UNBALANCED kind (a product element beside a scalar one — the
  // nesting is not regular, so it cannot be paced level-wise) over the SAME shape keeps the
  // flat-leaf single-`W` readout, as does a balanced kind over a FLAT shape (no block hierarchy).
  using U       = kumi::tuple<kumi::tuple<int, int>, int>;
  using so_u    = __::axes_of<U, S, __::soa_order_t>;
  using flat_s  = kwk::shape<2, 2>;
  using so_flat = __::axes_of<K, flat_s, __::soa_order_t>;
  TTS_CONSTEXPR_EQUAL((so_u::nested_blocked<S>()), false);
  TTS_CONSTEXPR_EQUAL((so_flat::nested_blocked<flat_s>()), false);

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
