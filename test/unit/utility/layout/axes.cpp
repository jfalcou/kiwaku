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
// The AXES are the ground truth of a space's arrangement : the product of the space's individual
// axes — one axis per extent of the shape (each naming the element it looks at), plus, for a
// product kind, the FIELD (leaf) axis, which carries the record. The axes are templated on the
// axes themselves — never on the (order, kind, shape) triple — and the storage order's splice
// rule is the permutation that fixes the field axis' position among them :
//   + splice_first       : the field is FIRST   — SoA (each leaf a contiguous fiber).
//   + splice_penultimate : the field is PENULTIMATE — AoSoA (the field run blocked over the last
//     axis).
//   + splice_last        : the field is LAST    — AoS (the record run).
// The field axis never appears in the shape or the stride.
//
// The axes model the KUMI PRODUCT protocol over the axis list (`tuple_size` / `tuple_element` /
// `kumi::builder` / ADL `get<I>`) : the product holds no state (every axis is a type-level
// descriptor), so the value is empty (EBO-able), and the kumi algorithms manipulate the axes
// through that protocol — the field axis is found by ID with `kumi::locate`, wherever the
// permutation put it.
//
// The axes are ALSO the ground truth of the byte space, read at the read site with the shape :
//   + record run (field last) : the flat dot product `index · R`, the record's aligned size.
//   + blocked (field penultimate over at least two spatial axes and a static last extent) :
//     `(index / W) · P + (index % W) · elsize`, W the shape's last flat extent, P the record's
//     aligned `W`-element footprint.
//   + otherwise (SoA / scalar / field mid-list) : the flat walk — `index · elsize`, the leaf's
//     own size threaded in.
// R and P are ONE aligned-prefix fold (`kwk::__::aligned_prefix`) over the record's leaves, with
// `k` the element count per leaf : 1 for the record, W for the block, count for a flat run. The
// region is the same fold : `count · R`, `(count / W) · P`, or the aligned footprint of the
// `count`-element runs (over-allocated, not packed).
//==================================================================================================

//==================================================================================================
// The permutation table : the storage order's splice rule fixes the field axis' slot, so the
// inferred AXES are a specific permutation of (field, axis<0>, ..., axis<M-1>). This is the
// "define a table, test several axis permutations" check : we pin the exact inferred type for
// each preset, over the degenerate (1-D) and 0-D corners.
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

  // A scalar kind carries no field axis : the axes are the spatial axes alone (each naming the
  // scalar element).
  TTS_TYPE_IS((__::axes_of<double, S2, __::soa_order_t>),
              (__::axes_t<__::axis_<0, double>, __::axis_<1, double>>));

  // A 0-D space (M = 0) is a single point : its element — product or scalar — is a record run of
  // one, so the record axis is the SOLE axis, for every rule.
  TTS_TYPE_IS((__::axes_of<K, shape<>, __::soa_order_t>), (__::axes_t<__::axis_<__::field_id, K>>));
  TTS_TYPE_IS((__::axes_of<K, shape<>, __::aos_order_t>),
              (__::axes_of<K, shape<>, __::soa_order_t>));
  TTS_TYPE_IS((__::axes_of<double, shape<>, __::soa_order_t>),
              (__::axes_t<__::axis_<__::field_id, double>>));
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

  // The degenerate slots : a 1-D space's AoSoA shares the first slot with SoA (it recovers SoA),
  // a 0-D space's record axis is both first and last (it recovers AoS) — the shared slots are
  // byte-identical, so any consistent choice there is exact.
  using S1 = shape<4>;
  TTS_TYPE_IS((__::arrangement_order<__::axes_of<K, S1, __::aosoa_order_t>>), (__::soa_order_t));
  TTS_TYPE_IS((__::arrangement_order<__::axes_of<K, shape<>, __::soa_order_t>>), (__::aos_order_t));
};

//==================================================================================================
// The field axis is recognized by its ID, wherever the permutation places it — the axes product
// finds it by identity (kumi::locate), not by a fixed position.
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

  // No field axis (a scalar space) : the record is the axes' common element (the last axis'
  // element).
  using S = __::axes_t<__::axis_<0, double>, __::axis_<1, double>>;
  TTS_CONSTEXPR_EQUAL((S::field_pos < S::naxes), false); // no field axis : a scalar space
  TTS_EQUAL(S::field_pos, std::size_t {2});
  TTS_TYPE_IS((S::record), (double));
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

  // `leaf_count` reads that radix off the field axis : the aligned-prefix fold runs to completion
  // over the field axis' count leaves. A product's count is the record's leaf count ; a scalar
  // names one element ; the empty product names none.
  using S      = shape<4>;
  using so_a   = __::axes_of<K, S, __::soa_order_t>;
  using scalar = __::axes_of<double, shape<7>, __::soa_order_t>;
  using zero   = __::axes_t<>;
  TTS_CONSTEXPR_EQUAL((so_a::leaf_count), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((scalar::leaf_count), std::size_t {1});
  TTS_CONSTEXPR_EQUAL((zero::leaf_count), std::size_t {0});
};

//==================================================================================================
// The KUMI PRODUCT protocol : the axes are a product of axis types — the std tuple traits read
// the axis list straight, kumi::builder rebuilds it, and the ADL get<I> is the element access the
// kumi algorithms run on. No bespoke accessor : the manipulations are the kumi algorithms.
//==================================================================================================
TTS_CASE("Axes : the kumi product protocol — tuple_size, tuple_element, get")
{
  using namespace kwk;
  using K    = kumi::tuple<int, long>;
  using S2   = shape<2, 3>;
  using ax_t = __::axes_of<K, S2, __::aosoa_order_t>; // (0, field, 1)

  // The product is the axis list : the std tuple traits read it straight.
  TTS_EQUAL(std::tuple_size_v<ax_t>, std::size_t {3});
  TTS_TYPE_IS((std::tuple_element_t<0, ax_t>), (__::axis_<0, K>));
  TTS_TYPE_IS((std::tuple_element_t<1, ax_t>), (__::axis_<__::field_id, K>));
  TTS_TYPE_IS((std::tuple_element_t<2, ax_t>), (__::axis_<1, K>));
  TTS_EQUAL(kumi::size_v<ax_t>, std::size_t {3});

  // The hand-written empty product : size 0, kumi's empty product.
  using empty_t = __::axes_t<>;
  TTS_EQUAL(std::tuple_size_v<empty_t>, std::size_t {0});
  TTS_CONSTEXPR_EQUAL((kumi::concepts::empty_product_type<empty_t>), true);

  // ADL get returns the I-th axis as its (empty) value — the element access the kumi algorithms
  // run on. The axis holds no state, so the value IS the type.
  ax_t ax {};
  TTS_TYPE_IS((decltype(get<1>(ax))), (__::axis_<__::field_id, K>));
  TTS_EXPECT(get<1>(ax) == kwk::field); // the axis' identity is its id (ADL)

  // kumi::builder rebuilds the product from its element types (the transformation protocol).
  TTS_TYPE_IS((kumi::builder_t<ax_t>), (ax_t));
  TTS_TYPE_IS((kumi::builder<ax_t>::template to<__::axis_<0, K>, __::axis_<1, K>>),
              (__::axes_t<__::axis_<0, K>, __::axis_<1, K>>));
};

TTS_CASE("Axes : the kumi algorithms manipulate the axes (locate, for_each, apply, fold)")
{
  using namespace kwk;
  using K    = kumi::tuple<int, long>;
  using S2   = shape<2, 3>;
  using ax_t = __::axes_of<K, S2, __::aosoa_order_t>; // (0, field, 1)
  ax_t           ax {};

  // The predicate the field axis is found by : its own identity fact.
  constexpr auto is_field = [](auto const& a)
  { return std::remove_cvref_t<decltype(a)>::is_field; };

  // kumi::locate finds the field axis by ID, wherever the permutation put it — the same fact
  // `field_pos` reads off the list.
  TTS_EQUAL(kumi::locate(ax, is_field), std::size_t {1});
  using so_a = __::axes_of<K, S2, __::soa_order_t>; // (field, 0, 1)
  so_a so {};
  TTS_EQUAL(kumi::locate(so, is_field), std::size_t {0});

  // kumi::for_each walks the list (ADL get) : count the field axes.
  std::size_t fields = 0;
  kumi::for_each(
      [ & ](auto const& a)
      {
        if(is_field(a)) ++fields;
      },
      ax);
  TTS_EQUAL(fields, std::size_t {1});

  // kumi::apply unrolls the axes as arguments.
  TTS_EQUAL(kumi::apply([](auto const&... a) { return std::size_t {sizeof...(a)}; }, ax),
            std::size_t {3});

  // kumi::fold_left folds over the axes' static facts (the element sizes) : three axes, each
  // naming the 16-byte record.
  TTS_EQUAL(kumi::fold_left([](std::size_t s, auto const& a)
                            { return s + std::remove_cvref_t<decltype(a)>::element_size; },
                            ax,
                            std::size_t {0}),
            std::size_t {3 * 16});

  // Structured bindings run through the tuple protocol.
  auto [ a0, af, a1 ] = ax;
  TTS_TYPE_IS((decltype(a0)), (__::axis_<0, K>));
  TTS_TYPE_IS((decltype(af)), (__::axis_<__::field_id, K>));
  TTS_TYPE_IS((decltype(a1)), (__::axis_<1, K>));
  TTS_EXPECT(af == kwk::field);
};

TTS_CASE("Axes : named axes are first-class elements of the product")
{
  using namespace kwk;
  using K = kumi::tuple<int, long>;

  // A hand-written arrangement with NAMED spatial axes (the pre-made descriptors, the element
  // named by the space) : the field is found by identity, the named axes pace as spatial axes.
  using A = __::axes_t<__::axis_<__::field_id, K>,
                       __::axis_<kumi::str {"width"}, K>,
                       __::axis_<kumi::str {"height"}, K>>;
  TTS_EQUAL(A::naxes, std::size_t {3});
  TTS_EQUAL(A::field_pos, std::size_t {0});
  TTS_TYPE_IS((A::record), (K));
  TTS_CONSTEXPR_EQUAL((A::blocked<shape<2, 4>>()), false); // field first : the flat walk
  TTS_EQUAL((A::step<shape<2, 4>>(std::size_t {3}, sizeof(int))), std::size_t {12});

  // The inferred indexed axes are the pre-made axis types with the element named : `along<0>` is
  // `axis_<0>` (the void element), the inferred slot 0 of a SoA space is `axis_<0, K>`.
  using S2   = shape<2, 3>;
  using so_a = __::axes_of<K, S2, __::soa_order_t>;
  TTS_TYPE_IS((std::tuple_element_t<0, so_a>), (__::axis_<__::field_id, K>));
  TTS_TYPE_IS((std::tuple_element_t<1, so_a>), (__::axis_<0, K>));
  TTS_TYPE_IS((std::tuple_element_t<2, so_a>), (__::axis_<1, K>));
  TTS_TYPE_IS((std::remove_cv_t<decltype(along<0>)>), (__::axis_<0>));
};

TTS_CASE("Axes : flat SoA — each leaf paces by its own size")
{
  using namespace kwk;
  using K    = kumi::tuple<int, double>; // leaves 4 + 8 bytes, record footprint 16
  using S    = shape<4>;

  // No arrangement qualification : not a record run, not blocked over the last extent — the flat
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

TTS_CASE("Axes : block_extent — the arrangements are values of the block length")
{
  using namespace kwk;
  using K      = kumi::tuple<int, long>; // leaves 4 + 8 bytes

  // The block length `W` : the single fact the byte readout branches on. The field axis' slot
  // fixes how many spatial axes it groups into a block, and the arrangements are values of it,
  // never formulas.
  using so_a   = __::axes_of<K, shape<7>, __::soa_order_t>;      // field first
  using ao_a   = __::axes_of<K, shape<7>, __::aos_order_t>;      // field last
  using aoao_a = __::axes_of<K, shape<2, 4>, __::aosoa_order_t>; // field penultimate

  // The flat reading groups the WHOLE domain (W = count — a runtime value, the walk paces
  // elements on every axis).
  TTS_EQUAL((so_a::block_extent<shape<7>>(std::size_t {5})), std::size_t {5});

  // The record run (field last) groups a single element (W = 1 — a compile-time constant).
  TTS_CONSTEXPR_EQUAL((ao_a::block_extent<shape<7>>(std::size_t {16})), std::size_t {1});

  // The blocked reading (field penultimate over a static last extent) groups the last flat axis
  // (W = the shape's last flat extent — a compile-time constant, the shape's own fact).
  using S = shape<2, 4>;
  TTS_CONSTEXPR_EQUAL((aoao_a::block_extent<S>(std::size_t {8})), std::size_t {4});

  // A zero LAST extent never blocks : the reading is flat, so W is the whole domain (count),
  // never the zero last extent (which would divide by zero in the walk).
  auto shp0 = kwk::shape {
      2_c, kwk::shape {4_c, 0_c}
  };
  using Sz     = std::remove_cvref_t<decltype(shp0)>;
  using flat_z = __::axes_of<K, Sz, __::aosoa_order_t>;
  TTS_CONSTEXPR_EQUAL((flat_z::blocked<Sz>()), false);
  TTS_EQUAL((flat_z::block_extent<Sz>(std::size_t {4})), std::size_t {4});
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

TTS_CASE("Axes : AoS over a nested shape — the record run ignores the nesting")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>; // record size R = 16
  auto shp = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S    = std::remove_cvref_t<decltype(shp)>;
  using ax_t = __::axes_of<K, S, __::aos_order_t>;

  // The field is LAST on a 5-axis product, and a block is just a run of the shared index domain :
  // the read is the flat `index · R` walk regardless of the nesting — never blocked.
  TTS_EQUAL(ax_t::field_pos, std::size_t {4});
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

  using ax_t = __::axes_of<K, S, __::aosoa_order_t>;

  // The field axis is penultimate over a flat shape with a STATIC last extent : the blocked
  // (AoSoA) reading — W = 4 (the last flat extent), P = the aligned footprint of a 4-element
  // field run (align_up(4·4, 8) + 4·8 = 48).
  TTS_EQUAL(ax_t::field_pos, std::size_t {1});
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
  using ax_t = __::axes_of<K, S, __::aosoa_order_t>;

  // The field axis is penultimate over the nested shape's last flat axis : W = 2 (the last flat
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

  using ax_t = __::axes_of<K, S, __::aosoa_order_t>;

  // The penultimate slot coincides with the first on a one-axis space : the inferred axes are the
  // SoA axes themselves, no spatial axis remains after the record to block against (the
  // two-spatial-axes guard), and the reading is byte-identical to SoA's.
  TTS_TYPE_IS((ax_t), (__::axes_of<K, S, __::soa_order_t>));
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
  using ax_t = __::axes_of<K, S, __::aosoa_order_t>;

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
  using ax_t = __::axes_of<K, S, __::aosoa_order_t>;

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
  using ax_t = __::axes_of<double, S, __::soa_order_t>;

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
  using ax_t = __::axes_of<K, S, __::soa_order_t>;

  // The field view KEEPS the parent's axes verbatim (the same axes, read with the same shape) —
  // no per-leaf projection. The leaf's own size (threaded by the fiber's read) completes the byte
  // world : leaf 1's walk is this same value with sizeof(long), leaf 0's with sizeof(int).
  // SoA-over-nested reads flat, so the walk is the plain `index · elsize`.
  TTS_CONSTEXPR_EQUAL((ax_t::blocked<S>()), false);
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(long))), std::size_t {40});
  TTS_EQUAL((ax_t::step<S>(std::size_t {5}, sizeof(int))), std::size_t {20});
};

TTS_CASE("Axes : the 0-dimensional spaces are the corner cases")
{
  using namespace kwk;
  using K  = kumi::tuple<int, long>;

  // A 0-D space is a single point : its element — product or scalar — is a record run of one, so
  // the record axis is the SOLE axis (spliced at the only slot), for every rule. Every "element"
  // is a record of R bytes — step leaf-independent, region `count · R`.
  using P0 = __::axes_of<K, shape<>, __::soa_order_t>;
  TTS_TYPE_IS((P0), (__::axes_t<__::axis_<__::field_id, K>>));
  TTS_EQUAL(P0::naxes, std::size_t {1});
  TTS_EQUAL(P0::field_pos, std::size_t {0});
  TTS_CONSTEXPR_EQUAL((P0::blocked<shape<>>()), false);
  TTS_EQUAL((P0::step<shape<>>(std::size_t {3}, sizeof(int))), std::size_t {3 * 16});
  TTS_EQUAL((P0::region_bytes<shape<>>(std::size_t {3})), std::size_t {3 * 16});

  // A 0-D SCALAR names its element on the sole record axis : the plain `index · sizeof` walk,
  // region `count · sizeof` — the one formula, no construction-site case.
  using S0 = __::axes_of<double, shape<>, __::soa_order_t>;
  TTS_TYPE_IS((S0), (__::axes_t<__::axis_<__::field_id, double>>));
  TTS_TYPE_IS((S0::record), (double));
  TTS_CONSTEXPR_EQUAL((S0::leaf_count), std::size_t {1});
  TTS_CONSTEXPR_EQUAL((S0::blocked<shape<>>()), false);
  TTS_EQUAL((S0::step<shape<>>(std::size_t {3}, sizeof(double))), std::size_t {24});
  TTS_EQUAL((S0::region_bytes<shape<>>(std::size_t {3})), std::size_t {24});

  // The hand-written empty product names no element : the empty record, no axes to pace.
  using E0 = __::axes_t<>;
  TTS_EQUAL(E0::naxes, std::size_t {0});
  TTS_TYPE_IS((E0::record), (kumi::tuple<>));
  TTS_CONSTEXPR_EQUAL((E0::leaf_count), std::size_t {0});
};

TTS_CASE("Axes : the self-describing option protocol (a type-level derivation)")
{
  using namespace kwk;
  using K    = kumi::tuple<int, double>;
  using S    = shape<4>;
  using ax_t = __::axes_of<K, S, __::soa_order_t>;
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

  // The axes are a TYPE-LEVEL derivation : a product of axis types, not stored members — the
  // value is empty (EBO-able to one byte).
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
  TTS_EQUAL((kwk::__::last_extent<S>()), std::size_t {4}); // the last flat extent

  // A hand-written MID-TUPLE permutation (the field at slot 1 of 4 axes) is a valid arrangement
  // of its own : the field is neither last (the record run) nor penultimate (blocked), so the
  // reading is the plain flat one — the axes are the ground truth, the reading follows the
  // field's position. This is the "deeper permutation" the arrangement model must admit.
  using custom =
      __::axes_t<__::axis_<0, K>, __::axis_<__::field_id, K>, __::axis_<1, K>, __::axis_<2, K>>;
  TTS_EQUAL(custom::field_pos, std::size_t {1});
  TTS_CONSTEXPR_EQUAL((custom::blocked<S>()), false);
  TTS_EQUAL((custom::step<S>(std::size_t {3}, sizeof(int))), std::size_t {12});
  TTS_EQUAL((custom::region_bytes<S>(std::size_t {4})), std::size_t {48});

  // Over a NESTED shape the mid-tuple field is STILL neither last nor penultimate : the reading
  // stays the plain flat one (only a field-penultimate arrangement blocks, and only over a static
  // last extent). The region is value-identical to the blocked one — the block is exactly tight —
  // but the step is the flat walk, not the blocked one.
  auto shp2 = kwk::shape {
      2_c, 2_c, kwk::shape {2_c, 2_c}
  };
  using S2 = std::remove_cvref_t<decltype(shp2)>; // the nested 2x2(2x2) shape, 16 elements
  TTS_CONSTEXPR_EQUAL((custom::blocked<S2>()), false);
  TTS_EQUAL((custom::step<S2>(std::size_t {5}, sizeof(int))), std::size_t {20}); // 5 * 4, flat
  TTS_EQUAL((custom::region_bytes<S2>(std::size_t {16})), std::size_t {192});
};

TTS_CASE("Axes : the nested readout — a nested kind over a doubly-nested shape")
{
  using namespace kwk;
  // The confirmed nested bytes : a nested kind ((a, b), (c, d)) — every leaf at depth 2 — over a
  // doubly-nested static shape. The readout interleaves the KIND's nesting against the SHAPE's
  // block hierarchy, innermost onto innermost. The flat (single-level) record is the `L = 0`
  // instance of the same walk, so every pre-existing layout stays byte-identical.
  using K = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
  using S = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>;

  // The shape's block-length hierarchy : level 0 = 2 (the innermost {2}), level 1 = 4 (the inner
  // group) — the two block lengths the nested walk paces, innermost onto innermost.
  TTS_CONSTEXPR_EQUAL((__::block_count<S>()), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((__::block_extent<0, S>()), std::size_t {2});
  TTS_CONSTEXPR_EQUAL((__::block_extent<1, S>()), std::size_t {4});

  using so_a = __::axes_of<K, S, __::soa_order_t>;

  // A nested kind over the nested block hierarchy engages the NESTED readout — the gate is keyed
  // on the kind's nesting (a product element) and the shape's block hierarchy alone, so an
  // UNBALANCED kind (a product element beside a scalar one) engages it too : the readout paces the
  // kind's top-level elements level-wise, a scalar element reading as its flat leaf.
  TTS_CONSTEXPR_EQUAL((so_a::nested_blocked<S>()), true);
  using U    = kumi::tuple<kumi::tuple<int, int>, int>;
  using so_u = __::axes_of<U, S, __::soa_order_t>;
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
