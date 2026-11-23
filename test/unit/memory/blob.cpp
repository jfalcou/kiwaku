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
  friend void allocate(custom_alloc&, std::size_t) {}
  friend void deallocate(custom_alloc&, void*) {}
};

TTS_CASE("fiber - a flat strictly-positive array (a uniform space is a bare fiber)")
{
  using kwk::fiber_t;

  // Scalar kind: ONE fiber at the static origin 0, no per-field offsets — a plain MD array. A
  // uniform (one-fiber) space is the BARE FIBER, never a bundle.
  using uni_t = fiber_t<double, 0>;
  uni_t uniform {};

  TTS_CONSTEXPR_EQUAL((kumi::concepts::product_type<uni_t::element_type>), false);
  TTS_CONSTEXPR_EQUAL(kwk::__::leaf_count_v<uni_t::element_type>, std::size_t {1});
  TTS_CONSTEXPR_EQUAL(kumi::concepts::product_type<uni_t>, false);

  alignas(std::max_align_t) std::byte storage[ 4 * sizeof(double) ];
  std::byte*                          base = storage;

  auto                                p    = uniform.data(base);
  TTS_TYPE_IS((decltype(p)), (std::byte*));
  TTS_EQUAL(p, base);

  // The space's axes : a scalar kind over a flat shape is the contiguous `index · sizeof`
  // walk — the axes (read with the shape) the read takes in place of the shape.
  auto const shp  = kwk::shape {4u};
  using shp_t     = std::remove_cvref_t<decltype(shp)>;
  auto    ax      = kwk::__::axes_of<double, shp_t, kwk::__::soa_order_t> {};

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
  using nested_shp_t     = std::remove_cvref_t<decltype(nested)>;
  auto         nested_ax = kwk::__::axes_of<double, nested_shp_t, kwk::__::soa_order_t> {};
  double const t3        = uniform(base, 3u, nested_ax, nested);
  TTS_EQUAL(t3, a[ 3 ]);
};

TTS_CASE("bundle - product mode: one SoA fiber per field, the byte world is the axes")
{
  using record = kumi::tuple<int, double>;
  using kwk::bundle;

  // Product kind: two fields, each with its own byte offset (0 and 64 say). The bundle is its
  // two fibers (their own origins — a flat SoA origin depends on the runtime element count, so
  // both are the wildcard, a stored origin). The index-dependent byte world is NOT a bundle
  // type parameter : it is the space's axes, derived from the (kind, shape, order)
  // triple — flat SoA here (each leaf paces by its own size).
  using product_t = bundle<record, kwk::fiber_t<int, kwk::_>, kwk::fiber_t<double, kwk::_>>;
  product_t product {0u, 64u};

  TTS_CONSTEXPR_EQUAL((kumi::concepts::product_type<product_t::kind_type>), true);
  TTS_CONSTEXPR_EQUAL(kumi::size_v<product_t>, 2u);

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
  // The space's axes : flat SoA over (int, double) — each leaf paces by its own size.
  using shp_t    = std::remove_cvref_t<decltype(shp)>;
  auto ax        = kwk::__::axes_of<record, shp_t, kwk::__::soa_order_t> {};

  auto r0        = product(base, 0u, ax, shp);
  auto r1        = product(base, 1u, ax, shp);
  TTS_EQUAL(kumi::get<0>(r0), 7);
  TTS_EQUAL(kumi::get<1>(r0), 1.25);
  TTS_EQUAL(kumi::get<0>(r1), 9);
  TTS_EQUAL(kumi::get<1>(r1), 2.5);
  TTS_TYPE_IS((std::remove_reference_t<decltype(kumi::get<0>(r0))>), (int));
  TTS_TYPE_IS((std::remove_reference_t<decltype(kumi::get<1>(r0))>), (double));
};

TTS_CASE("bundle - field views are bare fibers over the parent's axes kept whole")
{
  using record = kumi::tuple<int, long, double>;
  using kwk::bundle;

  // Product bundle (SoA) : the field view is the BARE FIBER of the leaf's element at origin 0
  // (a one-fiber space is a fiber, never a bundle) and KEEPS the PARENT's axes WHOLE — a
  // leaf-only kind cannot re-derive the parent's multi-leaf geometry, and the leaf's own size
  // (threaded by the fiber's read) completes the byte world. A flat SoA origin depends on the
  // runtime count, so every leaf's offset is the wildcard (a stored origin).
  using product_t = bundle<record,
                           kwk::fiber_t<int, kwk::_>,
                           kwk::fiber_t<long, kwk::_>,
                           kwk::fiber_t<double, kwk::_>>;
  product_t product {0u, 24u, 72u};

  // get<I>(topology) pulls the I-th self-describing fiber (element type, offset) — the fiber
  // carries only its origin : the index-dependent byte world is the space's axes.
  TTS_TYPE_IS((std::remove_cvref_t<decltype(kwk::get<1>(product))>), (kwk::fiber_t<long, kwk::_>));
  TTS_CONSTEXPR_EQUAL(kwk::get<1>(product).byte_stride(), sizeof(long));
  TTS_EQUAL(kwk::get<1>(product).offset(), std::size_t {24});

  // The field-view topology is a BARE FIBER at the ABSORBED static origin 0 (the dispatch
  // re-derives it), and the field view KEEPS the parent's axes whole : the same value serves
  // every leaf, the leaf's own size (threaded by the fiber's read) completing the byte world.
  // A flat shape's leaf step is the plain `index · sizeof(leaf)` walk.
  TTS_TYPE_IS((kwk::as_fiber_t<int>), (kwk::fiber_t<int, 0>));
  using flat_sht = kwk::shape<1>;
  using flat_axt = kwk::__::axes_of<record, flat_sht, kwk::__::soa_order_t>;
  TTS_EQUAL((flat_axt::step<flat_sht>(std::size_t {3}, sizeof(int))),
            std::size_t {12}); // 3 · sizeof(int)
  TTS_EQUAL((flat_axt::step<flat_sht>(std::size_t {3}, sizeof(long))),
            std::size_t {24}); // 3 · sizeof(long)
  TTS_CONSTEXPR_EQUAL((flat_axt::blocked<flat_sht>()), false);

  // flat AoS : every leaf paces by the packed record size (4 + 8 + 8 = 24, already aligned) —
  // the leaf step is leaf-INDEPENDENT. An interleaved (AoS) origin is the static record prefix,
  // so each leaf's offset is ABSORBED (0 / 8 / 16) : the fibers are empty (the absorbed static
  // origin).
  using aosp =
      bundle<record, kwk::fiber_t<int, 0>, kwk::fiber_t<long, 8>, kwk::fiber_t<double, 16>>;
  // Constructible with (redundant) origins — the absorbed static origins validate them.
  [[maybe_unused]] aosp aos {kwk::_, kwk::_, kwk::_};
  using aos_axt = kwk::__::axes_of<record, flat_sht, kwk::__::aos_order_t>;
  TTS_EQUAL((aos_axt::step<flat_sht>(std::size_t {2}, sizeof(int))),
            std::size_t {48}); // 2 · R, R = 24
  TTS_EQUAL((aos_axt::step<flat_sht>(std::size_t {2}, sizeof(double))),
            std::size_t {48}); // 2 · R — leaf-independent
};

TTS_CASE("as_storage - selects the concrete backend from a storage intent")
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
  kwk::blob<kwk::heap_allocator>      b {kwk::heap_allocator {}, 16u};
  alignas(std::max_align_t) std::byte storage[ 16 ];
  kwk::blob<kwk::shallow_blob<true>>  c {storage};
  TTS_NOT_EQUAL(b.data(), nullptr);
  TTS_EQUAL(c.data(), storage);
};
