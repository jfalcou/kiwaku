//==================================================================================================
/**
  KIWAKU - Shape Up Your Data
  Copyright : KIWAKU Project Contributors
**/
//==================================================================================================
#include "test.hpp"
#include <algorithm>
#include <kiwaku/kiwaku.hpp>

// A minimal, allocator-concept-modeling storage intent.
struct custom_alloc
{
  friend void allocate(custom_alloc&, std::size_t, std::size_t) {}
  friend void deallocate(custom_alloc&, void*) {}
};

struct failing_alloc
{
  friend void* allocate(failing_alloc&, std::size_t, std::size_t) { return nullptr; }
  friend void  deallocate(failing_alloc&, void*) {}
};

TTS_CASE("fiber : a flat strictly-positive array (a uniform space is a bare fiber)")
{
  using kwk::fiber;

  // Scalar kind: ONE fiber at the static origin 0, no per-field offsets — a plain MD array. A
  // uniform (one-fiber) space is the BARE FIBER, never a bundle.
  using uni_t = fiber<double, 0>;
  uni_t uniform {};

  TTS_CONSTEXPR_EQUAL((kumi::concepts::product_type<uni_t::element_type>), false);
  TTS_CONSTEXPR_EQUAL(kwk::__::leaf_count_v<uni_t::element_type>, std::size_t {1});
  TTS_CONSTEXPR_EQUAL(kumi::concepts::product_type<uni_t>, false);

  alignas(std::max_align_t) std::byte storage[ 4 * sizeof(double) ];
  std::byte*                          base = storage;

  auto                                p    = uniform.data(base);
  TTS_TYPE_IS((decltype(p)), (std::byte*));
  TTS_EQUAL(p, base);

  // The spatial axes (identity only) ride the read alongside the shape.
  auto const shp  = kwk::shape {4u};
  using shp_t     = std::remove_cvref_t<decltype(shp)>;
  auto    ax      = kwk::__::as_axes_t<shp_t> {};

  // operator() returns a reference into the array; a flat shape is the contiguous reading
  // (index * sizeof), which for a homogeneous array is exactly the contiguous layout.
  double* a       = reinterpret_cast<double*>(base);
  a[ 0 ]          = 1.5;
  a[ 2 ]          = 3.5;
  double const v0 = uniform(base, 0u, ax, shp);
  double const v2 = uniform(base, 2u, ax, shp);
  TTS_EQUAL(v0, 1.5);
  TTS_EQUAL(v2, 3.5);

  // It is a true reference: writing through it updates storage.
  uniform(base, 1u, ax, shp) = 4.25;
  TTS_EQUAL(a[ 1 ], 4.25);

  // A nested shape reads the same contiguous region (a one-leaf space has no outer/inner
  // distinction).
  auto const nested      = kwk::shape {2u, 2u};
  using nested_st        = std::remove_cvref_t<decltype(nested)>;
  auto         nested_ax = kwk::__::as_axes_t<nested_st> {};
  double const t3        = uniform(base, 3u, nested_ax, nested);
  TTS_EQUAL(t3, a[ 3 ]);
};

TTS_CASE("bundle : product mode, one SoA fiber per field, the byte world is the trivialization")
{
  using record = kumi::tuple<int, double>;
  using kwk::bundle;

  // Wildcard origins: a flat SoA origin depends on the runtime element count (a stored origin).
  // The bundle paces its record under the SoA interleaving, named on the bundle itself : the
  // fibers carry only their origins.
  using product_t = bundle<record, kwk::soa, kwk::fiber<int, kwk::_>, kwk::fiber<double, kwk::_>>;
  product_t product {0u, 64u};

  TTS_CONSTEXPR_EQUAL((kumi::concepts::product_type<product_t::kind_type>), true);
  TTS_CONSTEXPR_EQUAL(kumi::size_v<product_t>, 2u);
  TTS_TYPE_IS((product_t::interleaving), (kwk::soa));

  alignas(std::max_align_t) std::byte storage[ 128 ];
  std::byte*                          base   = storage;

  // data(base) => tuple of two byte pointers: { base, base + 64 }
  auto                                fibers = product.data(base);
  TTS_CONSTEXPR_EQUAL(kumi::size_v<decltype(fibers)>, 2u);
  TTS_EQUAL(static_cast<void*>(kumi::get<0>(fibers)), static_cast<void*>(base));
  TTS_EQUAL(static_cast<void*>(kumi::get<1>(fibers)), static_cast<void*>(base + 64));

  // Write two records' worth so that the threaded read sees both fibers.
  int    is[ 2 ] = {7, 9};
  double ds[ 2 ] = {1.25, 2.5};
  std::copy_n(reinterpret_cast<std::byte*>(is), 2 * sizeof(int), base);
  std::copy_n(reinterpret_cast<std::byte*>(ds),
              2 * sizeof(double),
              static_cast<std::byte*>(kumi::get<1>(fibers)));

  auto const shp = kwk::shape {2u};
  // The space's spatial axes : one per flat extent (identity only) — the flat SoA byte readout
  // (each leaf paces by its own size) keys off the bundle's own kind and interleaving.
  using shp_t    = std::remove_cvref_t<decltype(shp)>;
  auto ax        = kwk::__::as_axes_t<shp_t> {};

  auto r0        = product(base, 0u, ax, shp);
  auto r1        = product(base, 1u, ax, shp);
  TTS_EQUAL(kumi::get<0>(r0), 7);
  TTS_EQUAL(kumi::get<1>(r0), 1.25);
  TTS_EQUAL(kumi::get<0>(r1), 9);
  TTS_EQUAL(kumi::get<1>(r1), 2.5);
  TTS_TYPE_IS((std::remove_reference_t<decltype(kumi::get<0>(r0))>), (int));
  TTS_TYPE_IS((std::remove_reference_t<decltype(kumi::get<1>(r0))>), (double));
};

TTS_CASE("bundle : field views are bare fibers over the parent's axes kept whole")
{
  using record = kumi::tuple<int, long long, double>;
  using kwk::bundle;

  // A one-fiber space is a bare fiber (never a bundle) : the field view keeps the parent's axes
  // whole.
  using product_t = bundle<record,
                           kwk::soa,
                           kwk::fiber<int, kwk::_>,
                           kwk::fiber<long long, kwk::_>,
                           kwk::fiber<double, kwk::_>>;
  product_t product {0u, 24u, 72u};

  // get<I>(topology) pulls the I-th self-describing fiber (element type, offset) — the fiber
  // carries only its origin : the index-dependent byte world is the trivialization's step.
  TTS_TYPE_IS((std::remove_cvref_t<decltype(kwk::get<1>(product))>),
              (kwk::fiber<long long, kwk::_>));
  TTS_EQUAL(kwk::get<1>(product).offset(), std::size_t {24});

  TTS_TYPE_IS((kwk::as_fiber_t<int>), (kwk::fiber<int, 0>));
  using flat_sht = kwk::shape<4>;
  TTS_EQUAL((kwk::__::step<record, 0, kwk::soa, flat_sht>(flat_sht {}, std::size_t {3})),
            std::size_t {12}); // 3 · sizeof(int)
  TTS_EQUAL((kwk::__::step<record, 1, kwk::soa, flat_sht>(flat_sht {}, std::size_t {3})),
            std::size_t {24}); // 3 · sizeof(long long)
  TTS_CONSTEXPR_EQUAL((kwk::__::blocked_v<kwk::soa, flat_sht>), false);

  // flat AoS : every leaf paces by the packed record size (4 + 8 + 8 = 24, already aligned) —
  // the leaf step is leaf-INDEPENDENT.
  using aosp = bundle<record,
                      kwk::aos,
                      kwk::__::fiber_t<int, 0>,
                      kwk::__::fiber_t<long long, 8>,
                      kwk::__::fiber_t<double, 16>>;
  TTS_TYPE_IS((aosp::interleaving), (kwk::aos));
  // Constructible with (redundant) origins — the absorbed static origins validate them.
  [[maybe_unused]] aosp aos {kwk::_, kwk::_, kwk::_};
  TTS_EQUAL((kwk::__::step<record, 0, kwk::aos, flat_sht>(flat_sht {}, std::size_t {2})),
            std::size_t {48}); // 2 · R, R = 24
  TTS_EQUAL((kwk::__::step<record, 2, kwk::aos, flat_sht>(flat_sht {}, std::size_t {2})),
            std::size_t {48}); // 2 · R — leaf-independent
};

TTS_CASE("as_storage : selects the concrete backend from a storage intent")
{
  using kwk::__::as_storage_t;

  TTS_TYPE_IS((as_storage_t<kwk::heap_allocator>), (kwk::heap_blob));
  TTS_TYPE_IS((as_storage_t<kwk::stack_allocator<128, 16>>), (kwk::stack_blob<128, 16>));
  TTS_TYPE_IS((as_storage_t<kwk::shallow_blob<true>>), (kwk::shallow_blob<true>));
  TTS_TYPE_IS((as_storage_t<kwk::shallow_blob<false>>), (kwk::shallow_blob<false>));

  // A custom allocator still selects the owning dynamic heap backend.
  TTS_EXPECT(kwk::concepts::allocator<custom_alloc>);
  TTS_TYPE_IS((as_storage_t<custom_alloc>), (kwk::heap_blob));

  // Runtime smoke check: constructing a heap blob allocates a non-null region.
  kwk::blob<kwk::heap_allocator>      b {kwk::heap_allocator {}, 16u, 16u};
  alignas(std::max_align_t) std::byte storage[ 16 ];
  kwk::blob<kwk::shallow_blob<true>>  c {storage};
  TTS_NOT_EQUAL(b.data(), nullptr);
  TTS_EQUAL(c.data(), storage);
};

TTS_CASE("blob : an allocator that returns no region is refused")
{
  TTS_THROW((kwk::blob<failing_alloc> {failing_alloc {}, 16u, 16u}), char const*);
  TTS_NO_THROW((kwk::blob<failing_alloc> {failing_alloc {}, 0u, 16u}));
};
