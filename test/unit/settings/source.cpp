//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Contributors & Maintainers
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <vector>
#include <array>
#include <list>
#include <span>

using container_types =
    tts::types<std::vector<float>, std::array<int, 10>, std::span<short>>; //, long[10]>;

TTS_CASE_TPL("Source : behaves as expected in options", container_types)
<typename T>(tts::type<T>)
{
  auto o = kwk::options(kwk::source = T {});
  TTS_EXPECT_COMPILES(o, { o[ kwk::source ]; });
};

TTS_CASE("Source : special sources behave as expected")
{
  using namespace kwk::literals;
  auto r = std::list<int> {};
  TTS_EXPECT_NOT_COMPILES(r, { kwk::options(kwk::source = r); });

  auto a                            = std::array<int, 10> {};
  auto f_sp                         = std::span<int, 5> {a.data(), 5};
  auto v                            = std::vector<float> {};
  auto sv                           = std::vector<int> {3, 4, 5, 6};
  auto d_sp                         = std::span<float> {v};
  long c_array[ 10 ]                = {};
  long md_c_array[ 10 ][ 20 ][ 30 ] = {};
  auto md_array                     = std::array<std::array<std::array<long, 30>, 20>, 10> {};
  int* ptr                          = &sv[ 0 ];

  // `kwk::source = X` rides the source's base bag : the held raw material, its kind, and its
  // shape. The raw material is read off the bag's own `source` slot, the shape off its
  // `of_shape` slot.
  {
    auto        opt  = kwk::options(kwk::source = a);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, int);
    TTS_EQUAL(source_pointer(held), a.data());
    TTS_EQUAL(kwk::get<kwk::of_shape>(base).value, kwk::shape {10_c});
  }
  {
    auto        opt  = kwk::options(kwk::source = f_sp);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, int);
    TTS_EQUAL(source_pointer(held), f_sp.data());
    TTS_EQUAL(kwk::get<kwk::of_shape>(base).value, kwk::shape {5_c});
  }
  {
    auto        opt  = kwk::options(kwk::source = v);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, float);
    TTS_EQUAL(source_pointer(held), v.data());
    TTS_EQUAL(kwk::get<kwk::of_shape>(base).value, kwk::shape {kwk::_});
  }
  {
    auto        opt  = kwk::options(kwk::source = sv);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, int);
    TTS_EQUAL(source_pointer(held), sv.data());
    TTS_EQUAL(kwk::get<kwk::of_shape>(base).value, kwk::shape {4});
  }
  {
    auto        opt  = kwk::options(kwk::source = d_sp);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, float);
    TTS_EQUAL(source_pointer(held), d_sp.data());
    TTS_EQUAL(kwk::get<kwk::of_shape>(base).value, kwk::shape {kwk::_});
  }
  {
    auto        opt  = kwk::options(kwk::source = c_array);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, long);
    TTS_EQUAL(source_pointer(held), c_array);
    TTS_EQUAL(kwk::get<kwk::of_shape>(base).value, kwk::shape {10_c});
  }
  {
    auto        opt  = kwk::options(kwk::source = md_c_array);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, long);
    TTS_EQUAL(source_pointer(held), md_c_array[ 0 ][ 0 ]);
    TTS_TYPE_IS(std::remove_cvref_t<decltype(kwk::get<kwk::of_shape>(base).value)>,
                decltype(kwk::shape {10_c, 20_c, 30_c}));
  }
  {
    auto        opt  = kwk::options(kwk::source = md_array);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, long);
    TTS_EQUAL(source_pointer(held), md_array[ 0 ][ 0 ].data());
    TTS_TYPE_IS(std::remove_cvref_t<decltype(kwk::get<kwk::of_shape>(base).value)>,
                decltype(kwk::shape {10_c, 20_c, 30_c}));
  }
  {
    auto        opt  = kwk::options(kwk::source = ptr);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, int);
    TTS_EQUAL(source_pointer(held), ptr);
    TTS_EQUAL(kwk::get<kwk::of_shape>(base).value, kwk::shape {kwk::_});
  }
};

TTS_CASE("Source : const-qualified containers behave as expected")
{
  auto const r = std::list<int> {};
  TTS_EXPECT_NOT_COMPILES(r, { kwk::options(kwk::source = r); });

  auto const   base_a        = std::array<int, 10> {};
  auto         base_v        = std::vector<float> {};

  auto const   a             = std::array<int, 10> {};
  auto const   f_sp          = std::span<int const, 5> {base_a.data(), 5};
  auto const   v             = std::vector<float> {1, 2, 3, 4, 5};
  auto const   d_sp          = std::span<float> {base_v};
  long const   c_array[ 10 ] = {};
  float const* ptr           = &v[ 0 ];

  {
    auto        opt  = kwk::options(kwk::source = a);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, int const);
    TTS_EQUAL(source_pointer(held), a.data());
  }
  {
    auto        opt  = kwk::options(kwk::source = f_sp);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, int const);
    TTS_EQUAL(source_pointer(held), f_sp.data());
  }
  {
    auto        opt  = kwk::options(kwk::source = v);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, float const);
    TTS_EQUAL(source_pointer(held), v.data());
  }
  {
    auto        opt  = kwk::options(kwk::source = d_sp);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, float const);
    TTS_EQUAL(source_pointer(held), d_sp.data());
  }
  {
    auto        opt  = kwk::options(kwk::source = c_array);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, long const);
    TTS_EQUAL(source_pointer(held), c_array);
  }
  {
    auto        opt  = kwk::options(kwk::source = ptr);
    auto const& base = opt[ kwk::source ].value;
    auto const& held = kwk::get<kwk::source>(base).value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, float const);
    TTS_EQUAL(source_pointer(held), ptr);
  }
};

TTS_CASE("Source : a collection is a valid source, held shallowly")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  {
    auto        opt  = kwk::options(kwk::source = coll);
    // The slot holds the option itself (a shallow, pointer-level hold) : the builder re-derives
    // the base bag from the collection's components at build time. The region it borrows is the
    // collection's own storage, read through the collection's public interface.
    auto const& held = opt[ kwk::source ].value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, decltype(coll));
    TTS_EQUAL(source_pointer(held), coll->storage().data());
  }
  {
    // A const collection borrows a read-only region : the constness rides the held type.
    auto const  ccoll = coll;
    auto        copt  = kwk::options(kwk::source = ccoll);
    auto const& held  = copt[ kwk::source ].value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, decltype(ccoll));
    TTS_EQUAL(source_pointer(held), ccoll->storage().data());
  }
  {
    // A function-backed collection is a source too : it owns no addressable storage, so the
    // built view stays function-backed (a table fills its fresh region from the callable).
    auto        gen  = kwk::generator([](auto n) { return static_cast<int>(n); }, kwk::shape {4_c});
    auto        gopt = kwk::options(kwk::source = gen);
    auto const& held = gopt[ kwk::source ].value;
    TTS_TYPE_IS(typename std::remove_cvref_t<decltype(held)>::element_type, decltype(gen));
  }
};

TTS_CASE("Source : a view over a collection borrows the collection's region")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  // The kind / order / shape ride from the source collection — no `as<...>` / order to state.
  // The user bag only overwrites what it is allowed to (here: a re-shape of the same region).
  auto  v        = kwk::view(kwk::source = coll, kwk::shape {3_c, 2_c});
  TTS_TYPE_IS(std::remove_cvref_t<decltype(v)>::value_type, float);

  // It reads the collection's values — the same bytes, re-shaped...
  float const vref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  for(std::size_t i = 0; i < 3; ++i)
    for(std::size_t j = 0; j < 2; ++j) TTS_EQUAL((v[ i, j ]), vref[ i * 2 + j ]);

  // ...and writes straight into the collection's region (one shared region, no copy).
  v[ 2, 1 ] = 42.f;
  TTS_EQUAL((coll[ 1, 2 ]), 42.f);
  TTS_EQUAL(ref[ 5 ], 42.f);

  // A const collection borrows read-only : the view is not writable but still readable.
  auto const ccoll = coll;
  auto       w     = kwk::view(kwk::source = ccoll, kwk::shape {6_c});
  TTS_EXPECT_NOT_COMPILES(w, { w[ 0 ] = 1.f; });
  TTS_EQUAL(w[ 0 ], 1.f);

  // Equality is the acceptance : the source's own kind and order are carried, not refused.
  auto same_kind = kwk::view(kwk::source = coll, kwk::as<float>());
  TTS_TYPE_IS(std::remove_cvref_t<decltype(same_kind)>::value_type, float);
};

TTS_CASE("Source : a table over a collection copies the collection's bytes")
{
  using namespace kwk::literals;

  float ref[ 6 ] = {1.f, 2.f, 3.f, 4.f, 5.f, 6.f};
  auto  coll     = kwk::view(kwk::source = ref, kwk::shape {2_c, 3_c});

  // The kind / order / shape ride from the source collection (no `as<...>` to state); the table
  // OWNS its region, filled from the collection's.
  auto  t        = kwk::table(kwk::source = coll);
  for(std::size_t i = 0; i < 2; ++i)
    for(std::size_t j = 0; j < 3; ++j) TTS_EQUAL((t[ i, j ]), ref[ i * 3 + j ]);

  // Independent of the source : mutating the collection does not move the copy.
  coll[ 0, 0 ] = 99.f;
  TTS_EQUAL((t[ 0, 0 ]), 1.f);
  TTS_EQUAL((coll[ 0, 0 ]), 99.f);
};
