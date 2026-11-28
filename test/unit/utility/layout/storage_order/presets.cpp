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
#include <vector>

//==================================================================================================
// The storage-order PRESETS over a structure (product) kind. The presets are values of the same
// `storage_order_option` type — `row_major_order` / `soa_order` (c-order, the record axis spliced
// first), `column_major_order` / `aos_order` (fortran-order, the record axis spliced last) and
// `aosoa_order` (the record axis spliced penultimate, a distinct type from `soa_order` even though
// it paces the spatial axes the same way) — and they double as the layout storage-order option a
// built table carries. On a structure kind the preset's observable effect is the record axis'
// SPLICE POSITION among the space's spatial axes : these cases pin, for every preset, the inferred
// axes' type (the (record, order) fact), the descriptor the preset carries, and the physical byte
// layout a built table lays down.
//==================================================================================================

TTS_CASE("Storage-order presets : the option values and their descriptors")
{
  using namespace kwk;

  // c-order (row-major) and SoA are the SAME option : the same descriptor, the record axis spliced
  // first.
  TTS_EQUAL(row_major_order, soa_order);
  TTS_EQUAL(row_major_order.desc, soa_order.desc);
  TTS_TYPE_IS((std::remove_cv_t<decltype(soa_order)>), (__::soa_order_t));

  // fortran-order (column-major) and AoS are the SAME option : the same descriptor, the record
  // axis spliced last.
  TTS_EQUAL(column_major_order, aos_order);
  TTS_EQUAL(column_major_order.desc, aos_order.desc);
  TTS_TYPE_IS((std::remove_cv_t<decltype(aos_order)>), (__::aos_order_t));

  // AoSoA paces the spatial axes as SoA does (the SAME descriptor), but the record axis splices
  // PENULTIMATE instead of first, so it is a distinct storage-order type : what differs is the
  // splice rule, read off the type.
  TTS_EQUAL(aosoa_order.desc, soa_order.desc);
  TTS_TYPE_IS((std::remove_cv_t<decltype(aosoa_order)>), (__::aosoa_order_t));
  // Same descriptor, distinct type : the splice rule is the type's second fact.
  TTS_CONSTEXPR_EQUAL((std::is_same_v<std::remove_cv_t<decltype(aosoa_order)>,
                                      std::remove_cv_t<decltype(soa_order)>>),
                      false);
  // The option types the three preset aliases name : the descriptor plus the splice rule, fully
  // spelled (the rule is a type-level fact of the option, not a carried value).
  TTS_TYPE_IS((__::soa_order_t), (storage_order_option<__row_major_desc, __::splice_first>));
  TTS_TYPE_IS((__::aos_order_t), (storage_order_option<__column_major_desc, __::splice_last>));
  TTS_TYPE_IS((__::aosoa_order_t),
              (storage_order_option<__row_major_desc, __::splice_penultimate>));

  // The descriptors' dimension mapping : row-major keeps each dimension in place, column-major
  // reverses them.
  TTS_EQUAL(row_major_order.desc(2, 3), 2);
  TTS_EQUAL(column_major_order.desc(0, 3), 2);
  TTS_EQUAL(column_major_order.desc(2, 3), 0);
  TTS_EQUAL(aosoa_order.desc(1, 4), 1); // the identity spatial permutation
};

TTS_CASE("Storage-order presets on a structure : each preset splices the record axis at a slot")
{
  using namespace kwk::literals;
  using K = kumi::tuple<int, long>; // leaves 4 + 8 bytes, record size R = 16

  std::vector<K> src;
  for(int i = 0; i < 6; ++i) src.push_back(kumi::tuple {i, i * 1000L});

  // Two spatial axes, so the three presets splice the record axis at three distinct positions :
  // first (0), last (2) and penultimate (1).
  auto shp = kwk::shape {2_c, 3_c};

  // c-order / SoA : the record axis is spliced FIRST.
  {
    auto v =
        kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::soa_order);
    TTS_TYPE_IS((std::remove_cvref_t<decltype(v->axes())>),
                (kwk::__::axes_t<kwk::__::axis_<kwk::__::field_id, K>,
                                 kwk::__::axis_<0, K>,
                                 kwk::__::axis_<1, K>>));
    TTS_EQUAL((kwk::get<0>(v)[ 0, 0 ]), (0));
    TTS_EQUAL((kwk::get<1>(v)[ 1, 2 ]), (5000L)); // flat index 1 * 3 + 2 = 5
  }
  {
    // The c-order preset is the same arrangement spelled the other way.
    auto v = kwk::table(
        kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::row_major_order);
    TTS_TYPE_IS((std::remove_cvref_t<decltype(v->axes())>),
                (std::remove_cvref_t<decltype(kwk::table(kwk::source        = src,
                                                         kwk::of_shape      = shp,
                                                         kwk::storage_order = kwk::soa_order)
                                                  ->axes())>));
  }

  // fortran-order / AoS : the record axis is spliced LAST.
  {
    auto v =
        kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aos_order);
    TTS_TYPE_IS((std::remove_cvref_t<decltype(v->axes())>),
                (kwk::__::axes_t<kwk::__::axis_<0, K>,
                                 kwk::__::axis_<1, K>,
                                 kwk::__::axis_<kwk::__::field_id, K>>));
    TTS_EQUAL((kwk::get<0>(v)[ 1, 1 ]), (3));     // AoS strides {1, 2} : flat 1 + 2 * 1 = 3
    TTS_EQUAL((kwk::get<1>(v)[ 0, 2 ]), (4000L)); // flat 0 + 2 * 2 = 4
  }
  {
    auto v = kwk::table(
        kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::column_major_order);
    TTS_TYPE_IS((std::remove_cvref_t<decltype(v->axes())>),
                (std::remove_cvref_t<decltype(kwk::table(kwk::source        = src,
                                                         kwk::of_shape      = shp,
                                                         kwk::storage_order = kwk::aos_order)
                                                  ->axes())>));
  }

  // AoSoA : the record axis is spliced PENULTIMATE.
  {
    auto v =
        kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aosoa_order);
    TTS_TYPE_IS((std::remove_cvref_t<decltype(v->axes())>),
                (kwk::__::axes_t<kwk::__::axis_<0, K>,
                                 kwk::__::axis_<kwk::__::field_id, K>,
                                 kwk::__::axis_<1, K>>));
    TTS_EQUAL((kwk::get<0>(v)[ 0, 1 ]), (1));
    TTS_EQUAL((kwk::get<1>(v)[ 0, 2 ]), (2000L));
  }
};

TTS_CASE("Storage-order presets on a structure : the physical byte layout of each")
{
  using namespace kwk::literals;
  using K = kumi::tuple<int, long>; // record size R = 16, in-record prefixes 0 / 8

  std::vector<K> src;
  for(int i = 0; i < 8; ++i) src.push_back(kumi::tuple {i, i * 1000L});

  // SoA / c-order : each leaf is its own contiguous fiber — int[8] then long[8] (8*4 + 8*8 = 96).
  {
    auto        v = kwk::table(kwk::source = src, kwk::storage_order = kwk::soa_order);
    auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
    for(unsigned k = 0; k < 8; ++k)
    {
      TTS_EQUAL(*reinterpret_cast<int const*>(b + k * 4), int(k));
      TTS_EQUAL(*reinterpret_cast<long const*>(b + 8 * 4 + k * 8), long(k * 1000L));
    }
  }

  // AoS / fortran-order : record k at byte k * 16 (8 * 16 = 128).
  {
    auto        v = kwk::table(kwk::source = src, kwk::storage_order = kwk::aos_order);
    auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
    for(unsigned k = 0; k < 8; ++k)
    {
      TTS_EQUAL(*reinterpret_cast<int const*>(b + k * 16), int(k));
      TTS_EQUAL(*reinterpret_cast<long const*>(b + k * 16 + 8), long(k * 1000L));
    }
  }

  // AoSoA over a 2-axis shape : the field run is blocked over the innermost axis (W = 4) : block
  // b = k / 4, in-block j = k % 4, leaf I at b * P + prefix_I + j * sizeof(leaf I), P = 48 — the
  // tight aligned footprint of a 4-element field run (8 * 48 = 2 blocks = ... 8 elements = 2
  // blocks * 48 = 96).
  auto shp = kwk::shape {2_c, 4_c};
  {
    auto v =
        kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aosoa_order);
    auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
    for(unsigned k = 0; k < 8; ++k)
    {
      unsigned const ib = (k / 4) * 48 + (k % 4) * 4;
      unsigned const lb = (k / 4) * 48 + 16 + (k % 4) * 8;
      TTS_EQUAL(*reinterpret_cast<int const*>(b + ib), int(k));
      TTS_EQUAL(*reinterpret_cast<long const*>(b + lb), long(k * 1000L));
    }
  }
};

TTS_CASE("Storage-order preset : aosoa_order from an initializer-list source, with field views")
{
  using namespace kwk::literals;
  // Homogeneous leaves : the rank-2 initializer-list form applies (one element type per inner
  // sub-list). Record size R = 8 ; over the innermost extent 4 the block pitch is P = 32 — the
  // tight aligned footprint of a 4-element field run.
  using K  = kumi::tuple<int, int>;
  auto shp = kwk::shape {2_c, 4_c}; // flat index k = i0 * 4 + i1, innermost extent 4

  auto v   = kwk::table(
      {
          { 0,  1,  2,  3,  4,  5,  6,  7},
          {10, 11, 12, 13, 14, 15, 16, 17}
  },
      kwk::as<K>(),
      kwk::of_shape      = shp,
      kwk::storage_order = kwk::aosoa_order);

  // The IL fills the flat index domain layout-agnostically, through the axes' byte formula.
  // AoSoA paces the spatial axes as SoA does : the element stride is row-major, so (i0, i1) ->
  // flat i0 * 4 + i1.
  TTS_EQUAL((kwk::get<0>(v)[ 1, 2 ]), (6));  // flat 1 * 4 + 2 = 6
  TTS_EQUAL((kwk::get<1>(v)[ 1, 2 ]), (16)); // flat 6 -> 10 + 6
  auto r = v[ 0, 3 ];
  TTS_EQUAL(kumi::get<0>(r), 3);
  TTS_EQUAL(kumi::get<1>(r), 13);

  // The physical layout : block b = k / 4, in-block j = k % 4, leaf I at b * P + prefix_I +
  // j * 4, P = 32 (8 elements = 2 blocks = 64 bytes).
  auto const* b = reinterpret_cast<unsigned char const*>(v->storage().data());
  for(unsigned k = 0; k < 8; ++k)
  {
    unsigned const off = (k / 4) * 32 + (k % 4) * 4;
    TTS_EQUAL(*reinterpret_cast<int const*>(b + off), int(k));
    TTS_EQUAL(*reinterpret_cast<int const*>(b + off + 16), int(10 + k));
  }

  // The field views over the AoSoA arrangement KEEP the parent's axes whole : one value, the
  // blocked facts (W = 4, P = 32), read with the view's own shape.
  auto f0 = kwk::get<0>(v);
  auto f1 = kwk::get<1>(v);
  TTS_TYPE_IS((std::remove_cvref_t<decltype(f0->axes())>),
              (std::remove_cvref_t<decltype(v->axes())>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(f0->topology())>), (kwk::fiber_t<int, 0, 0>));
  TTS_TYPE_IS((std::remove_cvref_t<decltype(f1->topology())>), (kwk::fiber_t<int, 0, 1>));
  using f0axt = std::remove_cvref_t<decltype(f0->axes())>;
  using f0sht = std::remove_cvref_t<decltype(f0->shape())>;
  TTS_CONSTEXPR_EQUAL((f0axt::blocked<f0sht>()), true);
  TTS_EQUAL((kwk::__::last_extent<f0sht>()), std::size_t {4});
  TTS_EQUAL((kwk::__::aligned_prefix<f0axt::record, kwk::__::leaf_count_v<f0axt::record>>(4)),
            std::size_t {32});
  TTS_EQUAL((f0[ 0, 1 ]), (1));
  TTS_EQUAL((f1[ 1, 2 ]), (16));
};

TTS_CASE("Storage-order preset : aosoa_order over a balanced nested kind (the nested readout "
         "ignores the field slot)")
{
  using namespace kwk::literals;
  // A BALANCED nested kind ((a, b), (c, d)) over the doubly-nested static shape (4 elements, an
  // inner 2x2 group) : the nested readout is keyed on (kind nesting, shape block hierarchy) —
  // the field axis' slot never enters the walk — so the AoSoA arrangement lays the kind over
  // the nested shape byte-for-byte as the SoA default does : leaf J of element e at
  // origin_J + (e/2)*16 + (e%2)*4, origins {0, 8, 32, 40} — 16 ints, 64 bytes.
  using K = kumi::tuple<kumi::tuple<int, int>, kumi::tuple<int, int>>;
  using S = kwk::shape_t<kwk::shape(2_c, kwk::shape(2_c))>; // the only extent is the group {2, {2}}
  auto           shp = S {};

  std::vector<K> src;
  for(int i = 0; i < 4; ++i)
    src.push_back(kumi::tuple {
        kumi::tuple {100 + i, 200 + i},
         kumi::tuple {300 + i, 400 + i}
    });
  auto v =
      kwk::table(kwk::source = src, kwk::of_shape = shp, kwk::storage_order = kwk::aosoa_order);
  TTS_EQUAL(v->size(), 4u);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));
  TTS_EQUAL(v->topology().offset<0>(), 0u);
  TTS_EQUAL(v->topology().offset<1>(), 8u);
  TTS_EQUAL(v->topology().offset<2>(), 32u);
  TTS_EQUAL(v->topology().offset<3>(), 40u);

  // The physical bytes : the AoSoA field slot (penultimate) does not change the nested readout.
  auto const*       b           = reinterpret_cast<unsigned char const*>(v->storage().data());
  std::size_t const origin[ 4 ] = {0, 8, 32, 40};
  for(int e = 0; e < 4; ++e)
    for(int j = 0; j < 4; ++j)
    {
      std::size_t const off = origin[ j ] + (std::size_t(e) / 2) * 16 + (std::size_t(e) % 2) * 4;
      TTS_EQUAL(*reinterpret_cast<int const*>(b + off), 100 * (j + 1) + e);
    }

  // The field views KEEP the parent's axes whole (the kept nested readout) : the fiber paces the
  // field's leaf through the nested per-leaf readout, and a tile of the view (fv[1], the second
  // 2-block) re-bases by the parent's per-leaf readout at element 2 (16 bytes) — the tile's
  // remainder lies within one parent 2-block, so it reads as a contiguous leaf run.
  auto field_view_J = [ & ]<std::size_t J>()
  {
    auto fv = kwk::get<J>(v);
    TTS_EQUAL(fv->kind(), (kwk::as<int>()));
    TTS_TYPE_IS((std::remove_cvref_t<decltype(fv->topology())>), (kwk::fiber_t<int, 0, J>));
    TTS_TYPE_IS((std::remove_cvref_t<decltype(fv->axes())>),
                (std::remove_cvref_t<decltype(v->axes())>));
    for(int i0 = 0; i0 < 2; ++i0)
      for(int i1 = 0; i1 < 2; ++i1)
      {
        int const e = i0 * 2 + i1;
        TTS_EQUAL((fv[ i0, i1 ]), 100 * int(J + 1) + e);
      }
    auto ft = fv[ 1 ];
    TTS_EQUAL(ft->size(), 2u);
    TTS_EQUAL((ft[ 1 ]), 100 * int(J + 1) + 3);
    TTS_EQUAL(reinterpret_cast<std::uintptr_t>(&ft[ 1 ]) - reinterpret_cast<std::uintptr_t>(b),
              origin[ J ] + 20);
  };
  field_view_J.template operator()<0>();
  field_view_J.template operator()<3>();
};

TTS_CASE("Storage-order descriptor : a non-self-inverse (3-cycle) permutation of the flat axes")
{
  using namespace kwk::literals;
  // The 3-cycle (i + 1) % n is NOT an involution : applying the descriptor twice does not
  // recover the flat axes, so the scan result must be un-permuted with the descriptor's true
  // inverse. (Identity and reversal — the row / column-major mappings — are self-inverse and
  // cannot catch the difference.)
  constexpr kwk::storage_order_descriptor cyc = [](int i, int n) { return (i + 1) % n; };

  // Flat {2, 3, 5} : the storage order is position 0 -> axis 1, 1 -> axis 2, 2 -> axis 0. The
  // last storage position (axis 0) strides 1, axis 2 strides the extent after it in storage
  // (2), axis 1 strides 2 * 5 = 10.
  auto                                    shp = kwk::shape {2_c, 3_c, 5_c};
  auto strd = kwk::to_stride(shp, kwk::storage_order_option<cyc> {});
  // Pin the type through CTAD from constant values : the extents normalize to the same static
  // dimensions the scan produces, without spelling the clamped scalar types by hand.
  TTS_TYPE_IS((std::remove_cvref_t<decltype(strd)>), (decltype(kwk::stride_t {1_c, 10_c, 2_c})));
  TTS_EQUAL(strd, (kwk::stride_t {1_c, 10_c, 2_c}));

  // The same 3-cycle over a NESTED shape {2, {3, 5}} : the true-inverse un-permute runs over the
  // flat axes and the result is re-nested onto the shape's structure, so the inner group carries
  // the strides of its two axes (10, 2) and the outer extent strides 1.
  auto nshp = kwk::shape {
      2_c, kwk::shape {3_c, 5_c}
  };
  auto nstrd = kwk::to_stride(nshp, kwk::storage_order_option<cyc> {});
  TTS_TYPE_IS((std::remove_cvref_t<decltype(nstrd)>),
              (decltype(kwk::stride_t {
                  1_c, kwk::stride {10_c, 2_c}
  })));
  TTS_EQUAL(nstrd,
            (kwk::stride_t {
                1_c, kwk::stride {10_c, 2_c}
  }));
};
