//==================================================================================================
/*
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
*/
//==================================================================================================
#include "test.hpp"
#include <kiwaku/kiwaku.hpp>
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

namespace
{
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
