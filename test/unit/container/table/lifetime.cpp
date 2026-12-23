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
#include <string>
#include <utility>
#include <vector>

struct counted
{
  static inline int alive = 0;
  int               value = -1;

  counted() { ++alive; }
  counted(int v)
      : value(v)
  {
    ++alive;
  }
  counted(counted const& o)
      : value(o.value)
  {
    ++alive;
  }
  counted(counted&& o) noexcept
      : value(o.value)
  {
    ++alive;
  }
  counted& operator=(counted const&)     = default;
  counted& operator=(counted&&) noexcept = default;
  ~counted() { --alive; }
};

struct fragile
{
  static inline int alive  = 0;
  static inline int budget = -1;
  static inline int strays = 0;
  int               value  = 0;
  fragile const*    self   = this;

  static void       spend()
  {
    if(budget == 0) throw "fragile";
    if(budget > 0) --budget;
  }

  fragile()
  {
    spend();
    ++alive;
  }
  fragile(int v)
      : value(v)
  {
    ++alive;
  }
  fragile(fragile const& o)
      : value(o.value)
  {
    spend();
    ++alive;
  }
  fragile(fragile&& o) noexcept
      : value(o.value)
  {
    ++alive;
  }
  fragile& operator=(fragile const& o)
  {
    spend();
    value = o.value;
    return *this;
  }
  ~fragile()
  {
    if(self != this) ++strays;
    self = nullptr;
    --alive;
  }
};

namespace
{
  std::vector<fragile> make_fragile_source()
  {
    std::vector<fragile> src;
    src.reserve(6);
    for(int i = 0; i < 6; ++i) src.emplace_back(i);
    return src;
  }

  std::vector<counted> make_source()
  {
    return {counted {1}, counted {2}, counted {3}, counted {4}};
  }
}

TTS_CASE("Table : a heap table constructs each element from its source and destroys it")
{
  auto src = make_source();
  {
    auto t = kwk::table(kwk::source = src, kwk::shape {4});
    TTS_EQUAL(counted::alive, 8);
    TTS_EQUAL(t[ 0 ].value, 1);
    TTS_EQUAL(t[ 3 ].value, 4);
  }
  TTS_EQUAL(counted::alive, 4);
};

TTS_CASE("Table : a stack table constructs each element from its source and destroys it")
{
  using namespace kwk::literals;

  auto src = make_source();
  {
    auto t = kwk::table(kwk::source = src, kwk::shape {4_c});
    TTS_EQUAL(counted::alive, 8);
    TTS_EQUAL(t[ 0 ].value, 1);
    TTS_EQUAL(t[ 3 ].value, 4);
  }
  TTS_EQUAL(counted::alive, 4);
};

TTS_CASE("Table : a table without a source default-constructs each element")
{
  using namespace kwk::literals;

  {
    auto h = kwk::table(kwk::shape {4}, kwk::as<counted>());
    auto s = kwk::table(kwk::shape {4_c}, kwk::as<counted>());
    TTS_EQUAL(counted::alive, 8);
    TTS_EQUAL(h[ 2 ].value, -1);
    TTS_EQUAL(s[ 2 ].value, -1);
  }
  TTS_EQUAL(counted::alive, 0);
};

TTS_CASE("Table : a copy of a heap table owns copies of the elements")
{
  auto src = make_source();
  {
    auto t = kwk::table(kwk::source = src, kwk::shape {4});
    auto u = t;
    TTS_EQUAL(counted::alive, 12);
    u[ 0 ] = counted {10};
    TTS_EQUAL(u[ 0 ].value, 10);
    TTS_EQUAL(t[ 0 ].value, 1);
    TTS_EQUAL(u[ 3 ].value, 4);
  }
  TTS_EQUAL(counted::alive, 4);
};

TTS_CASE("Table : a moved heap table hands its elements over")
{
  auto src = make_source();
  {
    auto t = kwk::table(kwk::source = src, kwk::shape {4});
    auto u = std::move(t);
    TTS_EQUAL(counted::alive, 8);
    TTS_EQUAL(u[ 3 ].value, 4);
  }
  TTS_EQUAL(counted::alive, 4);
};

TTS_CASE("Table : a stack table copies and moves element by element")
{
  using namespace kwk::literals;

  auto src = make_source();
  {
    auto t = kwk::table(kwk::source = src, kwk::shape {4_c});
    auto u = t;
    auto v = std::move(u);
    TTS_EQUAL(counted::alive, 16);
    TTS_EQUAL(v[ 1 ].value, 2);
  }
  TTS_EQUAL(counted::alive, 4);
};

TTS_CASE("Table : an assigned table destroys its former elements")
{
  using namespace kwk::literals;

  auto src = make_source();
  {
    auto h = kwk::table(kwk::source = src, kwk::shape {4});
    auto g = kwk::table(kwk::shape {4}, kwk::as<counted>());
    g      = h;
    TTS_EQUAL(counted::alive, 12);
    TTS_EQUAL(g[ 2 ].value, 3);
    g = std::move(h);
    TTS_EQUAL(counted::alive, 8);

    auto s = kwk::table(kwk::source = src, kwk::shape {4_c});
    auto r = kwk::table(kwk::shape {4_c}, kwk::as<counted>());
    r      = s;
    TTS_EQUAL(counted::alive, 16);
    TTS_EQUAL(r[ 2 ].value, 3);
  }
  TTS_EQUAL(counted::alive, 4);
};

TTS_CASE("Table : a product table constructs and destroys its non-trivial leaves")
{
  using K = kumi::tuple<counted, float>;
  {
    std::vector<K> src = {
        K {counted {1}, 1.f},
         K {counted {2}, 2.f},
         K {counted {3}, 3.f}
    };
    TTS_EQUAL(counted::alive, 3);
    {
      auto t = kwk::table(kwk::source = src, kwk::shape {3});
      auto u = t;
      TTS_EQUAL(counted::alive, 9);
      TTS_EQUAL(get<0>(u[ 2 ]).value, 3);
    }
    TTS_EQUAL(counted::alive, 3);
  }
  TTS_EQUAL(counted::alive, 0);
};

TTS_CASE("kwk::table assigns a table of records by copy and by move")
{
  using K = kumi::tuple<counted, float>;
  {
    std::vector<K> src = {
        K {counted {1}, 1.f},
         K {counted {2}, 2.f},
         K {counted {3}, 3.f}
    };
    auto t               = kwk::table(kwk::source = src, kwk::shape {3});
    auto u               = kwk::table(kwk::source = src, kwk::shape {3});
    get<0>(u[ 1 ]).value = 7;

    u                    = t;
    TTS_EQUAL(counted::alive, 9);
    TTS_EQUAL(get<0>(u[ 1 ]).value, 2);
    get<0>(t[ 1 ]).value = 8;
    TTS_EQUAL(get<0>(u[ 1 ]).value, 2);

    u = std::move(t);
    TTS_EQUAL(counted::alive, 6);
    TTS_EQUAL(get<0>(u[ 1 ]).value, 8);
  }
  TTS_EQUAL(counted::alive, 0);
};

TTS_CASE("A view of records takes the assigned view's source")
{
  using K             = kumi::tuple<float, double>;
  std::vector<K> left = {
      K {1.f, 1.},
       K {2.f, 2.}
  };
  std::vector<K> right = {
      K {3.f, 3.},
       K {4.f, 4.}
  };
  auto v = kwk::view(kwk::source = left, kwk::shape {2}, kwk::storage_order = kwk::order::aos);
  auto w = kwk::view(kwk::source = right, kwk::shape {2}, kwk::storage_order = kwk::order::aos);

  w      = v;
  TTS_EQUAL(get<1>(w[ 1 ]), 2.);
  get<1>(v[ 1 ]) = 5.;
  TTS_EQUAL(get<1>(w[ 1 ]), 5.);
  TTS_EQUAL(get<1>(right[ 1 ]), 4.);
};

TTS_CASE("Table : a table of strings owns its strings")
{
  std::vector<std::string> src = {"a string longer than the inline buffer of a std::string", "b"};
  auto                     t   = kwk::table(kwk::source = src, kwk::shape {2});
  auto                     u   = t;
  u[ 1 ]                       = std::string {"another string longer than the inline buffer"};
  TTS_EQUAL(t[ 0 ], src[ 0 ]);
  TTS_EQUAL(u[ 0 ], src[ 0 ]);
  TTS_EQUAL(t[ 1 ], std::string {"b"});
};

TTS_CASE("Table : a build that throws destroys the elements it built and no other")
{
  using namespace kwk::literals;

  auto src = make_fragile_source();
  TTS_EQUAL(fragile::alive, 6);

  fragile::budget = 3;
  TTS_THROW(kwk::table(kwk::source = src, kwk::shape {6}), char const*);
  TTS_EQUAL(fragile::alive, 6);

  fragile::budget = 3;
  TTS_THROW(kwk::table(kwk::source = src, kwk::shape {6_c}), char const*);
  TTS_EQUAL(fragile::alive, 6);

  fragile::budget = 2;
  TTS_THROW(kwk::table(kwk::shape {4}, kwk::as<fragile>()), char const*);
  TTS_EQUAL(fragile::alive, 6);
  fragile::budget = -1;
  TTS_EQUAL(fragile::strays, 0);
};

TTS_CASE("Table : a product build that throws in a cell destroys the leaves built before")
{
  using K         = kumi::tuple<fragile, fragile>;

  fragile::budget = 3;
  TTS_THROW(kwk::table(kwk::shape {4}, kwk::as<K>()), char const*);
  TTS_EQUAL(fragile::alive, 0);
  fragile::budget = -1;
  TTS_EQUAL(fragile::strays, 0);
};

TTS_CASE("Table : a copy that throws destroys the copied elements and keeps the original")
{
  using namespace kwk::literals;

  auto src = make_fragile_source();
  {
    auto h = kwk::table(kwk::source = src, kwk::shape {6});
    auto s = kwk::table(kwk::source = src, kwk::shape {6_c});
    TTS_EQUAL(fragile::alive, 18);

    fragile::budget = 4;
    TTS_THROW([ & ] { auto c = h; }(), char const*);
    TTS_EQUAL(fragile::alive, 18);

    fragile::budget = 4;
    TTS_THROW([ & ] { auto c = s; }(), char const*);
    TTS_EQUAL(fragile::alive, 18);
    fragile::budget = -1;
    TTS_EQUAL(h[ 5 ].value, 5);
  }
  TTS_EQUAL(fragile::alive, 6);
  TTS_EQUAL(fragile::strays, 0);
};

TTS_CASE("Table : an assignment that throws reaches the caller with every element alive")
{
  using namespace kwk::literals;

  auto src = make_fragile_source();
  {
    auto s = kwk::table(kwk::source = src, kwk::shape {6_c});
    auto r = kwk::table(kwk::shape {6_c}, kwk::as<fragile>());
    TTS_EQUAL(fragile::alive, 18);

    fragile::budget = 2;
    TTS_THROW(r = s, char const*);
    fragile::budget = -1;
    TTS_EQUAL(fragile::alive, 18);
    TTS_EQUAL(r[ 1 ].value, 1);
    TTS_EQUAL(r[ 2 ].value, 0);

    auto h = kwk::table(kwk::source = src, kwk::shape {6});
    auto g = kwk::table(kwk::shape {6}, kwk::as<fragile>());
    TTS_EQUAL(fragile::alive, 30);

    fragile::budget = 2;
    TTS_THROW(g = h, char const*);
    fragile::budget = -1;
    TTS_EQUAL(fragile::alive, 30);
    TTS_EQUAL(g[ 1 ].value, 0);
  }
  TTS_EQUAL(fragile::alive, 6);
  TTS_EQUAL(fragile::strays, 0);
};

TTS_CASE("Table : a product build from a source that throws destroys the leaves built before")
{
  using K = kumi::tuple<fragile, fragile>;
  {
    std::vector<K> src;
    for(int i = 0; i < 4; ++i) src.push_back(K {fragile {i}, fragile {i}});
    TTS_EQUAL(fragile::alive, 8);

    fragile::budget = 7;
    TTS_THROW(kwk::table(kwk::source = src, kwk::shape {4}), char const*);
    fragile::budget = -1;
    TTS_EQUAL(fragile::alive, 8);
  }
  TTS_EQUAL(fragile::alive, 0);
  TTS_EQUAL(fragile::strays, 0);
};

TTS_CASE("Table : an associative table with a gapped stride destroys the cells it built")
{
  std::array<std::size_t, 4> keys = {10, 20, 30, 40};
  auto                       src  = make_fragile_source();
  {
    auto t = kwk::table(kwk::source    = src,
                        kwk::of_shape  = kwk::shape {4},
                        kwk::of_stride = kwk::stride {2},
                        kwk::finder    = kwk::associative(keys, std::size_t {0}));
    auto u = t;
    TTS_EQUAL(fragile::alive, 14);
    TTS_EQUAL(u[ 30u ].value, 2);
  }
  TTS_EQUAL(fragile::alive, 6);
  TTS_EQUAL(fragile::strays, 0);
};
