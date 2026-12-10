//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>

#include <array>

using namespace kwk::literals;

//==================================================================================================
// The associative finder : a collection addressed by *key* rather than by position. Setting the
// `kwk::finder` option routes `kwk::allocator`-independent function-defined or memory-backed
//==================================================================================================

TTS_CASE("Associative : the finder option is detected and reports its key/index types")
{
  std::array<int, 4> keys = {10, 20, 30, 40};
  auto               f    = kwk::associative(keys, std::size_t {3});

  TTS_EXPECT(kwk::is_finder_v<decltype(f)>);

  using F = decltype(f);
  TTS_TYPE_IS(typename F::key_type, int);
  TTS_TYPE_IS(typename F::index_type, std::size_t);
  TTS_TYPE_IS(typename F::identifier_type, kwk::__::finder_id);
};

TTS_CASE("Associative : resolve returns the matched index or the fallback")
{
  std::array<char, 3> keys = {'x', 'y', 'z'};
  auto                f    = kwk::associative(keys, std::size_t {1});

  TTS_EQUAL(f.resolve('x'), std::size_t {0});
  TTS_EQUAL(f.resolve('y'), std::size_t {1});
  TTS_EQUAL(f.resolve('z'), std::size_t {2});

  // A miss returns the self-responsible fallback index, not undefined behaviour.
  TTS_EQUAL(f.resolve('q'), std::size_t {1});
};

TTS_CASE("Associative : find_key resolves through the finder option in a stage tuple")
{
  std::array<int, 3> keys  = {7, 8, 9};
  auto               f     = kwk::associative(keys, std::size_t {2});

  auto               rules = kumi::tuple {f};

  // find_key reads the (single) finder stage directly, reusing its resolve() — no duplicated logic.
  TTS_EQUAL(kwk::find_key(7, rules), std::size_t {0});
  TTS_EQUAL(kwk::find_key(9, rules), std::size_t {2});
  TTS_EQUAL(kwk::find_key(42, rules), std::size_t {2}); // miss -> fallback
};

TTS_CASE("Associative : a finder-backed table is associative_collection, never indexable")
{
  std::array<float, 4> ref  = {0.f, 1.f, 2.f, 3.f};
  std::array<int, 4>   keys = {10, 20, 30, 40};

  auto                 a    = kwk::table(
      kwk::source = ref, kwk::of_shape = kwk::shape {4_c}, kwk::finder = kwk::associative(keys, 0));

  TTS_EQUAL(a->size(), kwk::config::size_type {4});

  TTS_EXPECT(kwk::concepts::associative_collection<decltype(a)>);
  TTS_EXPECT(!kwk::concepts::indexable_collection<decltype(a)>);
  TTS_EXPECT(kwk::concepts::collection<decltype(a)>);
  TTS_EXPECT(kwk::concepts::relational_collection<decltype(a)>);
};

TTS_CASE("Associative : a view over an associative collection rides the finder")
{
  // The finder is a carried fact : a view over an associative collection keeps the base's finder
  // (a user-supplied one is refused) and stays key-addressed ; a key miss lands on the fallback
  // slot.
  using namespace kwk::literals;

  std::array<float, 4>       ref  = {0.f, 1.f, 2.f, 3.f};
  std::array<std::size_t, 4> keys = {10, 20, 30, 40};

  auto                       a = kwk::table(kwk::source   = ref,
                                            kwk::of_shape = kwk::shape {4_c},
                                            kwk::finder = kwk::associative(keys, std::size_t {3}));
  auto                       v = kwk::view(kwk::source = a);

  TTS_EXPECT(kwk::concepts::associative_collection<decltype(v)>);
  TTS_EXPECT(!kwk::concepts::indexable_collection<decltype(v)>);
  TTS_EQUAL(v[ std::size_t {10} ], 0.f);
  TTS_EQUAL(v[ std::size_t {40} ], 3.f);
  TTS_EQUAL(v[ std::size_t {99} ], 3.f); // a miss lands on the fallback slot
};

TTS_CASE("Associative : a memory-backed finder space keeps its value type and shape")
{
  using namespace kwk::literals;

  std::array<std::int16_t, 3> ref  = {5, 6, 7};
  std::array<char, 3>         keys = {'a', 'b', 'c'};

  auto                        a = kwk::table(kwk::source   = ref,
                                             kwk::of_shape = kwk::shape {3_c},
                                             kwk::finder = kwk::associative(keys, std::size_t {2}));

  TTS_EQUAL(a->ndim, 1);
  TTS_EQUAL(a->size(), kwk::config::size_type {3});
  TTS_TYPE_IS(std::decay_t<decltype(a->kind())>::element_type, std::int16_t);
};
