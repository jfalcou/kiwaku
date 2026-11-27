//======================================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
  SPDX-License-Identifier: BSL-1.0
**/
//======================================================================================================================
#include <kiwaku/kiwaku.hpp>
#include <iostream>
#include <type_traits>
#include <array>

using namespace kwk::literals;

// The accessor options are namespace-scope constexpr, so decltype() carries a const that must be
// stripped before the role trait (specialized on the plain option wrapper) matches.
template<typename Opt> using opt_t = std::remove_cvref_t<Opt>;

constexpr auto flat                = [](auto n) { return static_cast<int>(n); };

int            main()
{
  // The role traits classify an accessor *option* by the stage it models. Every option opts in
  // by specializing its trait; an unrelated type stays false.
  static_assert(kwk::is_restriction_v<opt_t<decltype(kwk::wrap)>>);
  static_assert(kwk::is_restriction_v<opt_t<decltype(kwk::clamp)>>);
  static_assert(kwk::is_restriction_v<opt_t<decltype(kwk::mirror)>>);
  static_assert(!kwk::is_restriction_v<int>);

  // The domain-widening rules are *extensions*, never restrictions : they let a position leave
  // the base cell instead of projecting it back.
  static_assert(kwk::is_extension_v<opt_t<decltype(kwk::extend<1>)>>);
  static_assert(!kwk::is_extension_v<opt_t<decltype(kwk::wrap)>>);

  auto periodic = [](auto i, auto) { return i; };
  static_assert(kwk::is_extension_v<opt_t<decltype(kwk::halo(periodic))>>);

  // Every boundary — restriction or extension — is caught by the boundary union.
  static_assert(kwk::is_boundary_v<opt_t<decltype(kwk::clamp)>>);
  static_assert(kwk::is_boundary_v<opt_t<decltype(kwk::extend<1>)>>);
  static_assert(kwk::is_boundary_v<opt_t<decltype(kwk::halo(periodic))>>);
  static_assert(!kwk::is_boundary_v<opt_t<decltype(kwk::affine)>>);

  std::array<int, 4> keys = {10, 20, 30, 40};
  static_assert(kwk::is_finder_v<opt_t<decltype(kwk::associative(keys, 0))>>);
  static_assert(kwk::is_generator_v<opt_t<decltype(kwk::callable = flat)>>);

  // The wildcard extent kwk::_ is detected by the wildcard trait.
  static_assert(kwk::is_wildcard_v<kwk::wildcard_t>);
  static_assert(!kwk::is_wildcard_v<int>);

  // The nested-product traits classify a shape by whether any top-level extent is itself a
  // product (an inner group) : a product there makes the shape nested; a static inner group
  // makes it a valid nested reading. The leaf count is the flat arity of any (possibly nested)
  // product.
  auto nst = kwk::shape {
      2_c, kwk::shape {3_c, 4_c}
  };
  auto fla = kwk::shape {2_c, 3_c};
  static_assert(kwk::nested_size_v<kumi::tuple<int, kumi::tuple<int, int>>> == 3);
  static_assert(kwk::is_nested_product_type_v<decltype(nst)>);
  static_assert(!kwk::is_nested_product_type_v<decltype(fla)>);
  static_assert(!kwk::is_nested_product_type_v<void>);
  static_assert(kwk::is_static_nested_v<decltype(nst)>);
  static_assert(!kwk::is_static_nested_v<decltype(fla)>);

  std::cout << "wrap is a restriction option   : " << std::boolalpha
            << kwk::is_restriction_v<opt_t<decltype(kwk::wrap)>> << "\n";
  std::cout << "halo is an extension option    : "
            << kwk::is_extension_v<opt_t<decltype(kwk::halo(periodic))>> << "\n";
  std::cout << "associative is a finder opt    : "
            << kwk::is_finder_v<opt_t<decltype(kwk::associative(keys, 0))>> << "\n";
  std::cout << "kwk::_ is the wildcard extent  : " << kwk::is_wildcard_v<kwk::wildcard_t> << "\n";
  std::cout << "nested shape is inner-grouped  : "
            << kwk::is_nested_product_type_v<decltype(nst)> << "\n";
  std::cout << "nested product leaf count      : "
            << kwk::nested_size_v<kumi::tuple<int, kumi::tuple<int, int>>> << "\n";
}
