#error This file is for documentation only - DO NOT INCLUDE
/**

@page kwk_io I/O with KIWAKU

KIWAKU's I/O surface is deliberately narrow: the *descriptors* of a collection — shape, stride,
kind, bundle, and storage blob — stream through `operator<<`, but there is **no whole-collection
value printer and no file/stream serialization**.

@section kwk_io_printing Printing containers

Every *structure* type has a streaming `operator<<` for inspecting metadata:

```cpp
#include <kiwaku/kiwaku.hpp>
#include <iostream>
using namespace kwk::literals;

float buf[6] = {0, 1, 2, 3, 4, 5};
auto  v     = kwk::view(kwk::source = buf, kwk::shape{2_c, 3_c});

std::cout << v->shape()  << '\n';   // the extents, e.g. `shape(2,3)`
std::cout << v->stride() << '\n';   // element strides between cells
std::cout << v->kind()   << '\n';   // the element kind, e.g. `Kind : float`
```

**No whole-collection printer** — `std::cout << v` (array values) does **not** compile.
Walk the shape with a loop:

```cpp
for (std::size_t i = 0; i < v->size(); ++i)
  std::cout << v[i] << (i + 1 < v->size() ? ", " : "");
std::cout << '\n';
```

Multi-dimensional: nest over the shape or iterate `->indexes(dim)`. Product kinds: stream each
field fibre via `kwk::get<I>(v)` separately.

@section kwk_io_streams Reading and writing streams

**No file or stream serialization** — no `np.save`/`np.load`/`savetxt` equivalent.
Storage is either borrowed from a caller buffer or owned inside a `table`.

Two primitives are available:

- **Dump raw memory** — `->data()` returns the storage pointer; byte length is
  `->cosize() * ->kind()->itemsize`:

```cpp
auto const* p = v.data();
std::size_t n_bytes = v->cosize() * v->kind()->itemsize;
// std::ofstream("out.bin").write(static_cast<char const*>(p), n_bytes);
```

- **Read raw memory back** — build a `view` or `table` over a filled buffer:

```cpp
float backing[6] = {};
auto  loaded     = kwk::view(kwk::source = backing, kwk::shape{2_c, 3_c});
// after filling `backing`, `loaded` is a ready 2x3 collection
```

The raw-memory round trip replaces binary `np.save`/`np.load`. There is no text/CSV writer.

**/
