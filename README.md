# Opal

A modern C++20 utility library providing data structures, math primitives, threading utilities, and more. Designed for game engine and real-time systems development with pluggable memory allocation throughout.

## Requirements

- **C++20** compiler (MSVC, Clang, or GCC)
- **CMake 3.28+**, or builder, which CI uses
- **Platforms:** Windows, Linux, Android, macOS 14.4 or newer, and the web (emscripten, wasm64)

The default build needs no downloads. Catch2 and rapidhash are vendored.

## Building

```bash
cmake -B build
cmake --build build
```

### CMake Options

| Option | Default | Description |
|--------|---------|-------------|
| `OPAL_BUILD_TESTS` | `ON` | Build the test suite |
| `OPAL_PROFILER` | `none` | Set to `tracy` for [CPU profiling](docs/profiling.md) on Windows, Linux or macOS |
| `OPAL_HARDENING` | `ON` | Enable sanitizers (address, undefined behavior) |
| `OPAL_SHARED` | `OFF` | Build Opal as a shared library. Not on the web, and not with `OPAL_PROFILER=tracy` |
| `OPAL_BUILD_BENCHMARKS` | `OFF` | Build the benchmarks. Fetches Google Benchmark at configure time |
| `OPAL_TEST_PER_CASE` | `OFF` | Register one CTest test per test case instead of one for the whole test program. Slow; for finding which test case hangs |

Opal builds as a static library. There is no shared build.

Example with custom options:

```bash
cmake -B build -DOPAL_BUILD_TESTS=OFF -DOPAL_HARDENING=OFF
cmake --build build
```

### Running Tests

```bash
cd build
ctest
```

With builder, the tests need exceptions, since Catch2 does; the library itself builds without them:

```bash
builder test --exceptions                              # Debug, the host's default toolchain
builder test --exceptions --sanitize=address,undefined # ASan and UBSan
builder build                                          # The library alone, no exceptions
builder test --exceptions -Dshared=true                # The suite against opal_shared, the shared library
```

A project using builder puts the `Opal` module in a `SharedLibrary` target of its own to get one copy of Opal across its
modules, since builder links only shared libraries of the same package. A consumer must be built with the same `NDEBUG` and
profiling settings as the library it links, or the link fails on the symbol that names them. The shared library is loaded for
the life of the process: unloading it is not supported, and thread pools must be closed before `main` returns.

### Running Benchmarks

Off by default, since Google Benchmark is fetched rather than vendored and the fetch needs the network. Build them Release
with the sanitizers off, or the numbers measure the sanitizers:

```bash
cmake -B build/bench -DCMAKE_BUILD_TYPE=Release -DOPAL_BUILD_BENCHMARKS=ON -DOPAL_BUILD_TESTS=OFF -DOPAL_HARDENING=OFF
cmake --build build/bench --config Release
build/bench/opal_benchmark
```

See [docs/benchmarks.md](docs/benchmarks.md) for getting numbers that can be compared.

### Fuzzing

libFuzzer targets in `fuzz/` build with builder and clang on Linux, with `-Dfuzzers=true`. See [docs/fuzzing.md](docs/fuzzing.md).

### Installing

```bash
cmake -B build -DOPAL_BUILD_TESTS=OFF -DOPAL_HARDENING=OFF
cmake --build build
cmake --install build --prefix path/to/install
```

This installs the library, public headers, and a CMake package config so consumers
can use `find_package(opal)`.

> **Note:** `OPAL_HARDENING` must be `OFF` when installing. A hardened build bakes
> sanitizer instrumentation into the library, producing an install that consumers
> cannot link without enabling the same sanitizers. The install step refuses to run
> while `OPAL_HARDENING=ON`. Installation also requires `OPAL_PROFILER=none`.
> Use the CMake build tree for profiling. With `OPAL_SHARED=ON` the install holds the
> shared library, its import library on Windows, and a package whose consumers link it.

## Integration

### As a CMake Subdirectory

```cmake
add_subdirectory(path/to/opal)
target_link_libraries(your_target PRIVATE opal::opal)
```

### After Install

```cmake
find_package(opal REQUIRED)
target_link_libraries(your_target PRIVATE opal::opal)
```

## Features

All public API lives in the `Opal` namespace.

For how Opal reports failure, constructs and copies objects and uses allocators - and how to follow the same rules in a library
built on it - see the [Design Guide](docs/design-guide.md).

### Clone API

Many Opal types delete their copy constructor and copy assignment operator. This forces the user to be explicit about whether they want to transfer ownership via `std::move` or create a deep copy via `Clone`. This design prevents accidental expensive copies and makes the intent clear at the call site.

All containers and resource-owning types follow this pattern, including `DynamicArray`, `Deque`, `String`, `HashMap`, `HashSet`, `InPlaceArray`, `SharedPtr`, `Variant`, `Ref`, `ScopePtr`, and any type derived from `ClonableBase`.

```cpp
Opal::DynamicArray<int> original = Opal::DynamicArray<int>::Create({1, 2}).GetValue();

// Transfer ownership (no allocation, original is left in a moved-from state)
Opal::DynamicArray<int> moved = std::move(original);

// Deep copy (allocates new memory and copies elements)
auto cloned = moved.Clone();                     // Expected<DynamicArray<int>, ErrorCode>

// Deep copy with a specific allocator
auto cloned2 = moved.Clone(&my_allocator);
```

`Clone` returns `Expected<T, ErrorCode>`, since a copy needs memory and running out is an outcome to branch on:

```cpp
auto copy = moved.Clone(&frame_allocator);
if (!copy.HasValue())
{
    return copy.GetError();   // ErrorCode::OutOfMemory
}
Opal::DynamicArray<int> sure = moved.Clone().GetValue();   // Ends the program if there is no copy
```

The free function `Opal::Clone` copies a value of any type and returns `Expected<T, ErrorCode>`: plain data, which is a trivially
copyable type, is copied directly, other types through their `.Clone(allocator)`. The concept `Opal::Clonable<T>` says whether a
type can be copied this way, and a container has a `Clone` only when its elements can.

```cpp
#include "opal/common.h"

int x = Opal::Clone(42).GetValue();   // Plain data, direct copy
auto y = Opal::Clone(moved);          // Calls moved.Clone()
```

For user-defined types, inherit from `ClonableBase` and use the `OPAL_CLONE_FIELDS` macro to get automatic deep cloning with deleted copy operations.

```cpp
#include "opal/clonable-base.h"

struct Player : Opal::ClonableBase<Player>
{
    Opal::StringUtf8 name;
    Opal::i32 score = 0;

    OPAL_CLONE_FIELDS(name, score);
};

Player p;
p.name = "Alice";
p.score = 100;

// Player p2 = p;               // Compile error: copy constructor is deleted
auto p2 = p.Clone();            // Deep clone with default allocator: Expected<Player, ErrorCode>
auto p3 = p.Clone(&alloc);      // Deep clone with custom allocator
Player p4 = std::move(p);       // Move, p is now in a moved-from state
```

### Memory Management

Pluggable allocator architecture: every container and every function that returns memory takes an allocator, and null means a
default you can change for the whole process.

| Allocator | Description |
|-----------|-------------|
| `MallocAllocator` | General-purpose heap allocator, thread-safe |
| `LinearAllocator` | Bump/arena allocator with mark/reset, not thread-safe |
| `SystemMemoryAllocator` | Virtual memory allocator (VirtualAlloc/mmap), not thread-safe |
| `NullAllocator` | Always fails to allocate, used for moved-from state, thread-safe |
| `SmallBlockAllocator` | Per-thread caches for small blocks often freed on another thread, such as thread pool tasks, thread-safe |

```cpp
#include "opal/allocator.h"

// The default allocator starts as a MallocAllocator
Opal::DynamicArray<int> arr;

// Use a linear allocator for temporary work, named where it is used
Opal::LinearAllocator arena("Temp", {.bytes_to_reserve = OPAL_MB(64)});
Opal::DynamicArray<int> scratch(&arena);
```

See [docs/memory.md](docs/memory.md) for the full guide.

### Logging

Lightweight logging system with pluggable sinks, per-category level filtering, and configurable output patterns.

```cpp
#include "opal/logging.h"

Opal::GetLogger().Info("General", "Player {} joined", player_name);
```

See [docs/logging.md](docs/logging.md) for the full guide.

### CPU Profiling

Include `opal/profile.h` to mark CPU zones, counters, messages, threads and frame boundaries.
Enable Tracy with `builder build -Dprofiler=tracy` or `cmake -B build -DOPAL_PROFILER=tracy`.
By default the markers do no work and never evaluate their arguments. See [docs/profiling.md](docs/profiling.md)
for examples and capture instructions.

### Program Arguments

Typed command-line argument parser that binds arguments directly to C++ variables.

```cpp
#include "opal/program-arguments.h"

Opal::i32 port = 8080;
Opal::ProgramArgumentsBuilder builder;
builder.AddArgument("port", "Server port", Opal::Ref{port}, true);
if (builder.Build(argv, argc) != Opal::ProgramArgumentsResult::Success)
{
    return 1;
}
```

See [docs/program-arguments.md](docs/program-arguments.md) for the full guide.

### Processes

Start a child process, capture its output, wait with a time limit, and kill it together with everything it started.

```cpp
#include "opal/process.h"

const Opal::StringViewUtf8 arguments[] = {"--version"};
Opal::ProcessDesc desc;
desc.executable = "git";
desc.arguments = arguments;
Opal::Expected<Opal::ProcessResult, Opal::ErrorCode> result = Opal::RunProcess(desc);
```

See [docs/process.md](docs/process.md) for the full guide.

### Containers

| Header | Description |
|--------|-------------|
| `opal/container/dynamic-array.h` | Variable-size array with allocator support |
| `opal/container/deque.h` | Double-ended queue |
| `opal/container/array-view.h` | Non-owning view over contiguous memory |
| `opal/container/in-place-array.h` | Fixed-capacity array with stack storage |
| `opal/container/string.h` | Full-featured UTF-8 string |
| `opal/container/string-view.h` | Non-owning UTF-8 string view |
| `opal/container/in-place-string.h` | Fixed-capacity string held inside the object, no allocator |
| `opal/container/string-format.h` | `Format`, `AppendFormat` and `FormatTo` with compile-time checked format strings |
| `opal/container/string-encoding.h` | UTF-8, UTF-16, UTF-32 and Windows-1250, 1251 and 1252 encoding support |
| `opal/container/string-hash.h` | String hashing utilities |
| `opal/container/hash-map.h` | Hash map using Swiss tables algorithm |
| `opal/container/hash-set.h` | Hash set using Swiss tables algorithm |
| `opal/container/expected.h` | Result type `Expected<T, E>` for error handling |
| `opal/container/optional.h` | Value that may be absent |
| `opal/container/function.h` | Type-erased callable |
| `opal/container/scope-ptr.h` | Unique ownership smart pointer |
| `opal/container/shared-ptr.h` | Reference-counted smart pointer with thread-safe and single-threaded policies |
| `opal/container/ref.h` | Reference wrapper with Clone support |
| `opal/container/iterator.h` | Iterator utilities |

Every container accepts an optional `AllocatorBase*` parameter. When omitted, the current default allocator is used.

```cpp
#include "opal/container/dynamic-array.h"

Opal::DynamicArray<int> arr;           // Uses default allocator
Opal::DynamicArray<int> arr(&alloc);   // Uses explicit allocator
```

See [docs/containers.md](docs/containers.md) for the full guide.

### Math

Linear algebra types for 2D/3D applications.

| Header | Description |
|--------|-------------|
| `opal/math/vector2.h` - `vector4.h` | Vector types (2, 3, 4 components) |
| `opal/math/point2.h` - `point4.h` | Point types (2, 3, 4 components) |
| `opal/math/normal3.h` | Surface normal |
| `opal/math/bounds2.h`, `bounds3.h` | Axis-aligned bounding boxes |
| `opal/math/matrix.h` | 4x4 matrix |
| `opal/math/quaternion.h` | Quaternion rotation |
| `opal/math/dual-quaternion.h` | Dual quaternion for rigid transformations |
| `opal/math/rotator.h` | Euler angle rotation |
| `opal/math/transform.h` | Combined translation, rotation, and scale |
| `opal/math-base.h` | Math functions and vector operations |
| `opal/math-constants.h` | Common mathematical constants |

```cpp
#include "opal/math/quaternion.h"
#include "opal/math/vector3.h"
#include "opal/math-constants.h"

const Opal::Vector3<Opal::f32> direction(1.0f, 0.0f, 0.0f);
const auto rotation = Opal::Quaternion<Opal::f32>::FromAxisAngleRadians(Opal::Vector3<Opal::f32>(0.0f, 1.0f, 0.0f),
                                                                         Opal::k_pi<Opal::f32> / 2.0f);
```

### Threading

Cross-platform threading primitives and concurrency utilities.

| Header | Description |
|--------|-------------|
| `opal/threading/thread.h` | Thread wrapper |
| `opal/threading/mutex.h` | Mutex with value-based RAII locking |
| `opal/threading/read-write-mutex.h` | Reader-writer lock with value-based RAII locking |
| `opal/threading/condition-variable.h` | Condition variable |
| `opal/threading/signal.h` | Lightweight signaling primitive (WaitOnAddress/futex) |
| `opal/threading/channel-spsc.h` | Single-producer, single-consumer channel |
| `opal/threading/channel-mpsc.h` | Multi-producer, single-consumer channel |
| `opal/threading/channel-mpmc.h` | Multi-producer, multi-consumer channel |
| `opal/threading/thread-pool.h` | Task-based thread pool |
| `opal/threading/future.h` | Future and promise for a value produced on another thread |
| `opal/threading/executor.h` | Interface for anything that runs submitted work |
| `opal/threading/task-queue.h` | Executor drained by its owner thread, such as a UI thread |
| `opal/threading/cpu-pause.h` | CPU pause/yield hint and `SpinBackoff` for spin-wait loops |
| `opal/threading/atomic.h` | `Atomic<T>` with the memory order as a template argument |

Channels split into a `Transmitter` (producer) and `Receiver` (consumer) that can be moved to separate threads. Both SPSC and MPMC channels accept a `bool UseSignaling` template parameter that controls how blocking operations wait:

- **`true`** — blocks via `std::atomic::wait/notify` (WaitOnAddress/futex), freeing the CPU while waiting.
- **`false`** — busy-waits, pausing with backoff and then yielding the time slice, lowest latency but consumes CPU.

Both default to `true` (signaling).

```cpp
#include "opal/threading/channel-spsc.h"

// Default: uses OS signaling (UseSignaling = true)
Opal::ChannelSPSC<int> channel(128);
channel.transmitter.Send(42);
Opal::Expected<int, Opal::ErrorCode> val = channel.receiver.Receive();   // ChannelClosed once closed and drained

// Explicit: use spin-waiting for lowest latency
Opal::ChannelSPSC<int, false> fast_channel(128);
```

```cpp
#include "opal/threading/mutex.h"

Opal::Mutex<int> counter(0);
{
    auto guard = counter.Lock();
    *guard.Deref() += 1;
}
```

See [docs/threading.md](docs/threading.md) for the full guide.

### Sorting

`opal/sort.h` sorts anything whose elements sit next to each other - `DynamicArray`, `InPlaceArray`, `ArrayView`, a string - in
place. `Sort` is `std::sort`: it takes no memory and cannot fail, but may change the order of equal elements. `StableSort` keeps
them in order and takes scratch space for half the elements from an allocator, so it returns `ErrorCode::OutOfMemory` when it
cannot have it, leaving the range as it was. Both order with `operator<` unless given a comparator, which must be a strict weak
ordering.

```cpp
Opal::Sort(values);                                                   // Ascending
Opal::Sort(values, Opal::Greater{});                                  // Descending
Opal::Sort(entities, [](const Entity& a, const Entity& b) { return a.depth < b.depth; });
OPAL_TRY(Opal::StableSort(draws, ByMaterial{}, &frame_allocator));  // Equal materials keep their order
```

### Delegates

Single-cast and multi-cast function delegates for event-driven patterns.

`Delegate<ReturnType(Args...)>` binds a single callable. Executing an unbound delegate returns a default-constructed value.

```cpp
#include "opal/delegate.h"

Opal::Delegate<int(int, int)> on_add;
on_add.Bind([](int a, int b) { return a + b; });
int result = on_add.Execute(3, 4);  // 7
on_add.Unbind();
```

`MultiDelegate<void(Args...)>` binds multiple callables, each identified by a handle for later removal. It accepts an optional `AllocatorBase*` for the internal storage.

```cpp
Opal::MultiDelegate<void(float)> on_damage;            // Uses default allocator
Opal::MultiDelegate<void(float)> on_damage(&allocator); // Uses explicit allocator

Opal::DelegateHandle h1 = on_damage.Bind([](float dmg) { /* update health bar */ });
Opal::DelegateHandle h2 = on_damage.Bind([](float dmg) { /* play sound */ });

on_damage.Execute(25.0f);  // Invokes both callbacks
on_damage.Unbind(h1);      // Remove first callback
on_damage.Execute(10.0f);  // Invokes only second callback
```

### Variant

Type-safe discriminated union supporting multiple alternative types with visit and pattern matching.

```cpp
#include "opal/variant.h"

Opal::Variant<int, float, Opal::StringUtf8> value(42);

// Visit — must handle all types
value.Visit(Opal::Overloaded{
    [](int v)                     { /* handle int */ },
    [](float v)                   { /* handle float */ },
    [](const Opal::StringUtf8& v) { /* handle string */ },
});

// VisitPartial — only handle types you care about, rest are ignored
value.VisitPartial(Opal::Overloaded{
    [](int v) { /* handle int only */ },
});
```

### JSON

Read and write JSON with allocator support. Malformed input is returned as a `JsonParseError` with the line, column and reason,
never a crash: the reader is fuzzed, and arrays and objects may nest at most `JsonReader::k_max_depth` (256) deep.

```cpp
#include "opal/container/json-reader.h"
#include "opal/container/json-writer.h"

// Parse
Opal::Expected<Opal::JsonReader, Opal::JsonParseError> parsed = Opal::JsonReader::Parse(R"({"name":"Alice","score":100})");
if (!parsed.HasValue())
{
    // parsed.GetError().line, .column, .GetMessage()
}
const Opal::JsonValue& root = parsed.GetValue().GetRoot();
Opal::Expected<Opal::StringViewUtf8, Opal::ErrorCode> name = (*root["name"]).GetString();

// Serialize (compact)
Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> json = Opal::JsonWriter::Serialize(root);

// Serialize (pretty)
Opal::JsonWriteOptions options;
options.pretty = true;
Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> pretty_json = Opal::JsonWriter::Serialize(root, options);
```

See [docs/json-reader.md](docs/json-reader.md) and [docs/json-writer.md](docs/json-writer.md) for the full guides.

### Other Utilities

| Header | Description |
|--------|-------------|
| `opal/casts.h` | Checked narrow cast for integral and floating-point conversions |
| `opal/type-traits.h` | Compile-time type traits and C++20 concepts |
| `opal/common.h` | `Swap`, `Clone`, `GetArraySize` |
| `opal/clonable-base.h` | CRTP base for automatic deep cloning via `OPAL_CLONE_FIELDS` macro |
| `opal/error-codes.h` | Error code enumeration |
| `opal/enum-flags.h` | `OPAL_ENUM_CLASS_FLAGS` macro for type-safe enum bitmasks |
| `opal/time.h` | Time measurement utilities |
| `opal/paths.h` | Cross-platform path manipulation |
| `opal/file-system.h` | File and directory operations |
| `opal/file.h` | `File`: an open file read and written in blocks, at its position or at an offset |
| `opal/bit.h` | Bitwise utility functions |
| `opal/hash.h` | Hash functions (rapidhash) |
| `opal/rng.h` | Random number generation |
| `opal/source-location.h` | Source code location information |

### Files

`opal/file-system.h` reads and writes whole files in one call. `opal/file.h` has `File` for everything else: streaming a file too
large to hold, reading parts of a pack file, or writing a log as it grows. It goes straight to the operating system with no buffering
of its own, so read and write in large blocks. `ReadAt` and `WriteAt` name their offset, so several threads can read one file at
once.

```cpp
OPAL_TRY_LET(Opal::File pack, Opal::File::Open("assets.pak"));
Opal::InPlaceArray<Opal::u8, 64> header;
OPAL_TRY(pack.ReadExactAt(0, Opal::ArrayView<Opal::u8>(header.GetData(), header.GetSize())));   // EndOfFile when it is shorter

OPAL_TRY_LET(Opal::File log, Opal::File::Open("game.log", {.access = Opal::FileAccess::Write,
                                                            .creation = Opal::FileCreation::OpenOrCreate,
                                                            .append = true}));
OPAL_TRY(log.Write(Opal::AsBytes(line)));   // At the end, even when another process writes to the log too
OPAL_TRY(log.Close());   // Closing can fail too; the destructor closes without saying
```

### Narrow Cast

`Opal::Narrow` is the preferred way to cast between integral and floating-point types instead of `static_cast`. In debug builds, it validates that the conversion is lossless by round-tripping the value, and a lossy one is a contract violation. In release builds, it compiles down to a plain `static_cast`.

```cpp
#include "opal/casts.h"

Opal::i32 big = 300;
Opal::u8 small = Opal::Narrow<Opal::u8>(big);   // Contract violation in debug (300 > 255)

Opal::f64 pi = 3.14159265358979;
Opal::f32 pi_f = Opal::Narrow<Opal::f32>(pi);   // OK, no precision loss in this case

Opal::i64 value = 42;
Opal::i32 safe = Opal::Narrow<Opal::i32>(value); // OK, 42 fits in i32
```

## License

[MIT](LICENSE) - Copyright (c) 2023 Marko Kostić