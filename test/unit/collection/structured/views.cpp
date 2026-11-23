//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
#include <kumi/tuple.hpp>
#include <array>
#include <vector>

//==================================================================================================
// Slicing / tiling / dynamic + edge shapes on a product kind, under BOTH storage orders. These all
// go through the *index domain* (shape/stride) or the leaf re-base (`begin + k*s_l`), so they
// should be layout-agnostic : a slice re-anchors each fiber, a tile view just narrows the index
// space, and a dynamic or empty shape changes only how many elements each fiber covers — never the
// fiber math.
//==================================================================================================
TTS_CASE("Product kind : slicing re-bases every leaf fiber under column-major (AoS)")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<kumi::tuple<float, double>, int>;

  std::vector<K> aos = {
      kumi::tuple {kumi::tuple {1.f, 10.}, 100},
      kumi::tuple {kumi::tuple {2.f, 20.}, 200},
      kumi::tuple {kumi::tuple {3.f, 30.}, 300},
      kumi::tuple {kumi::tuple {4.f, 40.}, 400}
  };

  // Interleaved AoS source : the product storage is transposed, but slicing still just re-anchors
  // every leaf fiber by its own stride — the byte dump must reflect the *sliced* records only.
  auto v = kwk::table(kwk::source = aos, kwk::storage_order = kwk::column_major_order);
  auto s = v[ kwk::slicer {1, 3, 1} ]; // selects original records 1 and 2
  TTS_EQUAL(s->size(), 2);
  TTS_EQUAL(kwk::get<0>(s)[ 0 ], 2.f); // s[0] -> original record 1
  TTS_EQUAL(kwk::get<1>(s)[ 1 ], 30.); // s[1] -> original record 2 (double = 30)
  TTS_EQUAL(kwk::get<2>(s)[ 0 ], 200);

  // Writes through the AoS slice land in the re-anchored interleaved storage.
  auto p                        = s[ 1 ]; // original record 2
  kumi::get<1>(kumi::get<0>(p)) = 44.;
  kwk::get<2>(s)[ 0 ]           = 222; // original record 1
  TTS_EQUAL(kwk::get<1>(v)[ 2 ], 44.);
  TTS_EQUAL(kwk::get<2>(v)[ 1 ], 222);
};

TTS_CASE("Product kind : partial-index tile view works under row-major (SoA)")
{
  using namespace kwk::literals;
  using K                = kumi::tuple<int, long>; // 2 leaves, flat over a 2D shape {rows, cols}

  // A 2x2 matrix of records, laid out SoA ...
  std::vector<K> soa_src = {
      kumi::tuple {1, 10L},
       kumi::tuple {2, 20L},
       kumi::tuple {3, 30L},
       kumi::tuple {4, 40L}
  };
  auto soa = kwk::table(kwk::source = soa_src, kwk::of_shape = kwk::shape {2_c, 2_c});
  // Row 1 as a tile: a 1x2 sub-view (writes alias the parent).
  auto t1  = soa[ 1 ];
  TTS_EQUAL(t1->size(), 2);
  TTS_EQUAL(kwk::get<0>(t1)[ 0 ], 3);
  TTS_EQUAL(kwk::get<1>(t1)[ 1 ], 40L);
  kwk::get<0>(t1)[ 1 ] = 33;
  TTS_EQUAL((kwk::get<0>(soa)[ 1, 1 ]), 33);
};

TTS_CASE("Product kind : partial-index tile view works under column-major (AoS)")
{
  using namespace kwk::literals;
  using K                = kumi::tuple<int, long>; // 2 leaves, flat over a 2D shape {rows, cols}

  // Column-major is Fortran in the index domain too : the flat order is r0c0, r1c0, r0c1, r1c1.
  std::vector<K> soa_src = {
      kumi::tuple {1, 10L},
       kumi::tuple {2, 20L},
       kumi::tuple {3, 30L},
       kumi::tuple {4, 40L}
  };
  auto aos = kwk::table(kwk::source        = soa_src,
                        kwk::of_shape      = kwk::shape {2_c, 2_c},
                        kwk::storage_order = kwk::column_major_order);
  // Row 0 as a tile : cells r0c0 and r0c1 -> flat records {1,10} and {3,30}; writes alias the
  // parent.
  auto t2  = aos[ 0 ];
  TTS_EQUAL(t2->size(), 2);
  TTS_EQUAL(kwk::get<0>(t2)[ 0 ], 1);
  TTS_EQUAL(kwk::get<0>(t2)[ 1 ], 3);
  TTS_EQUAL(kwk::get<1>(t2)[ 0 ], 10L);
  kwk::get<1>(t2)[ 1 ] = 22L; // -> r0c1
  TTS_EQUAL((kwk::get<1>(aos)[ 0, 1 ]), 22L);
  TTS_EQUAL((kwk::get<0>(aos)[ 1, 0 ]), 2); // r1c0 untouched flat record 1
};

TTS_CASE("Product kind : dynamic runtime shape works under both storage orders")
{
  using namespace kwk::literals;
  using K            = kumi::tuple<int, long>;

  std::vector<K> src = {
      kumi::tuple {1, 10L},
       kumi::tuple {2, 20L},
       kumi::tuple {3, 30L}
  };

  // Dynamic SoA (runtime n) : heap-owned owning region, shape read at runtime.
  auto soa = kwk::table(kwk::allocator = kwk::heap,
                        kwk::source    = src,
                        kwk::shape {static_cast<std::size_t>(src.size())});
  TTS_EQUAL(soa->size(), 3);
  TTS_EQUAL(kwk::get<0>(soa)[ 2 ], 3);
  TTS_EQUAL(kwk::get<1>(soa)[ 1 ], 20L);

  // Dynamic AoS (runtime n) : same source, column-major interleaved.
  auto aos = kwk::table(kwk::allocator = kwk::heap,
                        kwk::source    = src,
                        kwk::shape {static_cast<std::size_t>(src.size())},
                        kwk::storage_order = kwk::column_major_order);
  TTS_EQUAL(aos->size(), 3);
  TTS_EQUAL(kwk::get<0>(aos)[ 0 ], 1);
  TTS_EQUAL(kwk::get<0>(aos)[ 2 ], 3);
  TTS_EQUAL(kwk::get<1>(aos)[ 2 ], 30L);
};

TTS_CASE("Product kind : edge / empty (0-sized) kind works under both storage orders")
{
  using namespace kwk::literals;
  using K  = kumi::tuple<int, long>;

  // Empty SoA owning region : no elements, fibers sized 0, but the kind + get<I> still hold.
  auto soa = kwk::table(kwk::allocator = kwk::heap, kwk::as<K>(), kwk::shape {0u});
  TTS_EQUAL(soa->size(), 0);
  TTS_EQUAL(kwk::get<0>(soa)->size(), 0);
  TTS_EQUAL(kwk::get<1>(soa)->size(), 0);

  // Empty AoS owning region : interleaved but 0 records.
  auto aos = kwk::table(kwk::allocator = kwk::heap,
                        kwk::as<K>(),
                        kwk::shape {0u},
                        kwk::storage_order = kwk::column_major_order);
  TTS_EQUAL(aos->size(), 0);
  TTS_EQUAL(kwk::get<0>(aos)->size(), 0);
  TTS_EQUAL(kwk::get<1>(aos)->size(), 0);
};

//==================================================================================================
// Borrowed product views (kwk::view) : the view pairing for the owning-table cases above. A view
// carries its own constraints against the table it mirrors : no owning storage (the object is the
// borrowed pointer — sizeof(void*) static, 2 * sizeof(void*) dynamic), no initializer-list source
// (there is no owning region to fill), and rebased / read-only addressing over the borrowed bytes.
//
// Both product forms are borrowable. The interleaved (AoS) one is a single contiguous region of
// records read column-major; the per-field pointer (SoA) one borrows a single region anchored at
// the FIRST field's pointer, so the remaining fields must sit at their canonical byte offsets
// from it (the bundle's per-leaf origins) — checked at construction, refused when the pointers
// span separated allocations (those need an owning table, which copies each fiber).
//==================================================================================================
TTS_CASE("Product view : borrowed AoS (column-major) range, no owning storage")
{
  using namespace kwk::literals;
  using K   = kumi::tuple<int, long>;

  K pp[ 3 ] = {
      kumi::tuple {1, 100L},
       kumi::tuple {2, 200L},
       kumi::tuple {3, 300L}
  };

  // Static shape : the object is the borrowed storage pointer plus the bundle's single metadata
  // tag byte. The AoS (interleaved) leaf origins are compile-time record prefixes, so the bundle
  // ABSORBS them into the fiber types — the per-leaf fibers store nothing and the whole bundle
  // collapses into that tag. No data of the source is copied in. (pointer + tag) The byte world
  // is a type-level derivation from the axes — nothing of it is stored. The kind is inferred
  // from the source, as on the table. The interleaved records are read column-major : every
  // leaf paces by the record size.
  auto v =
      kwk::view(kwk::source = pp, kwk::shape {3_c}, kwk::storage_order = kwk::column_major_order);
  TTS_EQUAL(sizeof(v), 2 * sizeof(void*));
  TTS_EQUAL(v->size(), 3);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));
  TTS_EQUAL((kwk::get<0>(v)[ 1 ]), 2);
  TTS_EQUAL((kwk::get<1>(v)[ 2 ]), 300L);

  // A write through a field view is visible in the user's own array (no owning copy is made).
  kwk::get<1>(v)[ 0 ] = 999L;
  TTS_EQUAL(kumi::get<1>(pp[ 0 ]), 999L);

  // Dynamic shape : the borrowed pointer plus one stored runtime extent. The AoS leaf origins
  // are still absorbed (compile-time record prefixes), so the bundle adds nothing, and the byte
  // world is a type-level derivation from the axes — nothing of it is stored.
  std::vector<K> recs = {
      kumi::tuple {7, 70L},
       kumi::tuple {8, 80L}
  };
  auto w =
      kwk::view(kwk::source = recs, kwk::shape {2u}, kwk::storage_order = kwk::column_major_order);
  TTS_EQUAL(sizeof(w), 2 * sizeof(void*));
  TTS_EQUAL((kwk::get<0>(w)[ 1 ]), 8);
};

TTS_CASE("Product view : rebased slice and tile sub-view over the borrowed records")
{
  using namespace kwk::literals;
  using K   = kumi::tuple<int, long>;

  // A 2x3 matrix of interleaved records borrowed as-is.
  K pp[ 6 ] = {
      kumi::tuple {0, 10L},
      kumi::tuple {1, 20L},
      kumi::tuple {2, 30L},
      kumi::tuple {3, 40L},
      kumi::tuple {4, 50L},
      kumi::tuple {5, 60L}
  };
  auto m = kwk::view(
      kwk::source = pp, kwk::shape {2_c, 3_c}, kwk::storage_order = kwk::column_major_order);
  TTS_EQUAL((kwk::get<0>(m)[ 1, 2 ]), 5);

  // A slice re-anchors the field fibers onto the same borrowed bytes (column-major : flat = j*2 +
  // i).
  auto s = m[ kwk::slicer {0_c, 2_c, 1_c}, kwk::slicer {1_c, 3_c, 1_c} ];
  TTS_EQUAL(s->size(), 4);
  TTS_EQUAL((kwk::get<1>(s)[ 0, 0 ]), 30L); // m[0,1] -> flat 2
  TTS_EQUAL((kwk::get<1>(s)[ 1, 0 ]), 40L); // m[1,1] -> flat 3

  // A partial-index tile view : row 1 as a 1D sub-view; writing through it aliases the source
  // array.
  auto row = m[ 1 ];
  TTS_EQUAL(row->size(), 3);
  TTS_EQUAL((kwk::get<0>(row)[ 1 ]), 3); // m[1,1] -> flat 3
  kwk::get<1>(row)[ 2 ] = 666L;          // m[1,2] -> flat 5
  TTS_EQUAL(kumi::get<1>(pp[ 5 ]), 666L);
};

TTS_CASE("Product view : const source is read-only, even through a rebased sub-view")
{
  using namespace kwk::literals;
  using K         = kumi::tuple<int, long>;

  K const pp[ 4 ] = {
      kumi::tuple {1, 10L},
       kumi::tuple {2, 20L},
       kumi::tuple {3, 30L},
       kumi::tuple {4, 40L}
  };

  auto v =
      kwk::view(kwk::source = pp, kwk::shape {4_c}, kwk::storage_order = kwk::column_major_order);
  TTS_EQUAL((kwk::get<0>(v)[ 2 ]), 3);
  TTS_EXPECT_NOT_COMPILES(v, { kwk::get<0>(v)[ 0 ] = 9; });

  // The rebased sub-view keeps the read-only backend.
  auto s = v[ kwk::to_slicer(1_c) ];
  TTS_EQUAL((kwk::get<1>(s)[ 1 ]), 30L); // s[1] = record 2
  TTS_EXPECT_NOT_COMPILES(s, { kwk::get<1>(s)[ 0 ] = 9L; });
};

TTS_CASE("Product view : a named initializer-list source is rejected (no owning storage to fill)")
{
  using namespace kwk::literals;
  using K                                              = kumi::tuple<int, int>;

  // A view borrows : there is no owning region to fill from a list, so a named initializer-list
  // source is rejected at compile time (mirrors the scalar guarantee in indexable/table/
  // init_list.cpp).
  std::initializer_list<std::initializer_list<int>> il = {
      {1, 2, 3, 4},
      {5, 6, 7, 8}
  };
  TTS_EXPECT_NOT_COMPILES(il,
                          { (void)kwk::view(kwk::source = il, kwk::shape {4_c}, kwk::as<K>()); });
};

TTS_CASE("Product view : borrowed SoA over one canonical per-field buffer")
{
  using namespace kwk::literals;

  // One region holding both fibers back-to-back in the SoA (row-major) order : 4 ints, then 4
  // longs (16 bytes in, 8-aligned — the bundle's canonical leaf origins). The per-field pointers
  // into it are canonical, so the view may anchor its single borrowed region at the first
  // field's pointer.
  alignas(long) std::array<std::byte, 4 * sizeof(int) + 4 * sizeof(long)> buf {};
  auto const xs = reinterpret_cast<int*>(buf.data());
  auto const ys = reinterpret_cast<long*>(buf.data() + 4 * sizeof(int));
  for(int i = 0; i != 4; ++i)
  {
    xs[ i ] = i;
    ys[ i ] = 10L + i;
  }

  // The kind is inferred from the pointer tuple (int* / long* -> kumi::tuple<int, long>).
  auto v = kwk::view(kwk::source = kumi::tuple {xs, ys}, kwk::shape {4_c});
  TTS_EQUAL(v->size(), 4);
  TTS_EQUAL(v->kind(), (kwk::as<kumi::tuple<int, long>>()));
  TTS_EQUAL((kwk::get<0>(v)[ 2 ]), 2);
  TTS_EQUAL((kwk::get<1>(v)[ 3 ]), 13L);

  // The write path aliases the borrowed region — no owning copy is made.
  kwk::get<0>(v)[ 1 ] = 77;
  TTS_EQUAL(xs[ 1 ], 77);
  kwk::get<1>(v)[ 0 ] = 999L;
  TTS_EQUAL(ys[ 0 ], 999L);
};

TTS_CASE("Product view : borrowed AoS over per-field pointers into the records")
{
  using namespace kwk::literals;
  using K             = kumi::tuple<int, long>;

  // The interleaved records, addressed through one pointer per field : the second field's
  // pointer is each record's own long member, at its canonical offset from the first field's
  // pointer — the same geometry the bundle derives, so the borrowed view is sound.
  std::vector<K> recs = {
      kumi::tuple {1, 10L},
       kumi::tuple {2, 20L},
       kumi::tuple {3, 30L}
  };

  auto v = kwk::view(kwk::source = kumi::tuple {&kumi::get<0>(recs[ 0 ]), &kumi::get<1>(recs[ 0 ])},
                     kwk::shape {3_c},
                     kwk::storage_order = kwk::column_major_order);
  TTS_EQUAL(v->size(), 3);
  TTS_EQUAL(v->kind(), (kwk::as<K>()));
  TTS_EQUAL((kwk::get<0>(v)[ 1 ]), 2);
  TTS_EQUAL((kwk::get<1>(v)[ 2 ]), 30L);

  // The write path aliases the borrowed records.
  kwk::get<1>(v)[ 0 ] = 999L;
  TTS_EQUAL(kumi::get<1>(recs[ 0 ]), 999L);
};

TTS_CASE("Product view : per-field pointers outside one canonical region are refused")
{
  using namespace kwk::literals;

  // The view borrows ONE region anchored at the first field's pointer; the second field must sit
  // at the first's address plus the bundle's offset (16 bytes for 4 ints). This pointer is 8
  // bytes in — a deterministic misfit (separated allocations are the same misfit in kind) — so
  // the construction is refused at runtime.
  alignas(long) std::array<std::byte, 4 * sizeof(int) + 4 * sizeof(long)> buf {};
  TTS_THROW(kwk::view(kwk::source = kumi::tuple {reinterpret_cast<int*>(buf.data()),
                                                 reinterpret_cast<long*>(buf.data()) + 1},
                      kwk::shape {4_c}),
            char const*);
};
