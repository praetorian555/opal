# Opal - Claude Code Guide

## Project Overview

C++20 utility library for game engines and real-time systems. Pluggable memory allocation throughout. No external dependencies in the default build (Catch2 and rapidhash vendored in `third-party/`; Google Benchmark is fetched only when `OPAL_BUILD_BENCHMARKS` is on).

**Namespace:** All public API lives in `Opal`.

**Platforms:** Windows, Linux, macOS 14.4 or newer, and the web. Cross-platform via `#if defined(OPAL_PLATFORM_WINDOWS)` / `#elif defined(OPAL_PLATFORM_POSIX)`,
where `OPAL_PLATFORM_POSIX` covers `OPAL_PLATFORM_LINUX`, `OPAL_PLATFORM_MACOS` and `OPAL_PLATFORM_WEB`; a branch for what they do not share
nests one of those inside it. macOS 14.4 is where `os_sync_wait_on_address`, which `Signal` waits on, first shipped. CI builds and
tests it with builder and Apple's clang from Xcode 26.3 on `macos-15`, beside Windows and Linux in `.github/workflows/builder.yml`. On macOS `SetThreadAffinity`
does nothing and `SetThreadName` names only the calling thread, so the thread pool's workers are neither pinned nor named there.
Android builds as Linux, since `__linux__` is defined there; a bionic call newer than API 29, the level builder targets, goes behind
`__ANDROID_API__`. `builder build --platform=android --exceptions` builds the tests for it: push `OpalTests` with
`opal_test_process_helper` beside it and run it from `adb shell`.

The web is emscripten as wasm64, wasm32 being out because `String` assumes eight-byte pointers. `builder build --platform=web` builds
it and `builder test --platform=web --exceptions` runs the tests under the emsdk's Node, with `EMSDK` naming the emsdk; a CI job does
both on Linux. It is single threaded, so `CreateThread` and `ThreadPool::Create` return `OSFailure`, `GetCpuInfo` reports one core, a
`Signal` or `ConditionVariable` wait that would block is a contract violation since nothing could end it, and their timed waits
return at once. `process.cpp` and `socket.cpp` are left out, since a browser can do neither, and `GetExecutablePath` returns
`NotImplemented`. `SystemMemoryAllocator` has no reserve and commit split there: `mmap` backs and zeroes the whole reservation up
front and the heap never shrinks, so size a reservation for what it will use. Heap growth stops at emscripten's default 2 GiB.

The tests of what the web lacks are out of that build (`process-test.cpp`, `socket-test.cpp`, `thread-test.cpp`, `executor-test.cpp`,
`future-test.cpp`), a test that needs a second thread skips through `OPAL_SKIP_WITHOUT_THREADS`, and `web-test.cpp` covers the
single-threaded behaviour. They link with `NODERAWFS`, so they see the real disk where a browser has MEMFS. On a Windows host `getcwd`
then returns a `C:\` path, which POSIX path handling reads as relative, so two `paths-test.cpp` cases skip there and not on Linux.
A run that fails before its cleanup can leave files in the output directory, which the next run reports as failures of its own.

## Build & Test

```bash
cmake -B build
cmake --build build
cd build && ctest
```

CMake options: `OPAL_BUILD_TESTS` (ON), `OPAL_HARDENING` (ON), `OPAL_BUILD_BENCHMARKS` (OFF),
`OPAL_TEST_PER_CASE` (OFF), `OPAL_SHARED` (OFF), `OPAL_PROFILER` (none).

`ctest` runs the test program once. `-DOPAL_TEST_PER_CASE=ON` registers one CTest test per test case instead, each with its own
timeout, so a hang names its test case. That starts the program once per test case and takes minutes under a sanitizer where the single
run takes seconds, so turn it on to chase a hang and leave it off otherwise. A build directory configured before the option
existed keeps the old per-case list until it is configured again.

Opal is a static library by default. `-DOPAL_SHARED=ON` in CMake, and `-Dshared=true` in builder, which adds the
`opal_shared` target, build it as a shared library as well; the spec is `docs/specs/shared-library.md`. `OPAL_API` in
`opal/export.h` marks what the library exports: export while it is built, import for a consumer of the shared build, nothing in a
static one. Builder defines the macro itself from `m.export_macro`. A header that declares something defined in `src/`
includes `opal/export.h`. A new class with a member defined in `src/` is declared
`class OPAL_API Name`, a new free function or `extern` object defined in `src/` gets `OPAL_API` before its type, and a header
that holds an exported class wraps its content in `OPAL_START_EXPORTED_TYPES` / `OPAL_END_EXPORTED_TYPES`, which silence MSVC's
C4251 and C4275. GCC and Clang compile Opal with hidden visibility in both builds, so a missing `OPAL_API` fails on Linux as on
Windows. `builder test --exceptions -Dshared=true` runs the whole suite against the shared library and catches it.

Every translation unit that includes `opal/export.h` refers to the symbol `opal_settings_<debug|release>_<profiled|unprofiled>`,
which the library defines for the settings it was built with, so a consumer built with another `NDEBUG` or profiling setting
fails to link. Headers that need no library, `types.h`, `defines.h` and the math types among them, do not include it, so a
consumer of those alone links nothing.

The test target uses a precompiled header (`test/test-helpers.h`), which is most of what a test file parses. It matters on a
machine with few cores - a `-j4` clean build went from 47s to 25s - and is close to free on a machine with many, where the
build is bound by the slowest translation unit rather than by total work. Disable it with
`-DCMAKE_DISABLE_PRECOMPILE_HEADERS=ON` when bisecting a compile error, since a PCH moves where the error is reported.

**Never start a header with a UTF-8 BOM.** GCC's `#pragma once` does not recognise a second inclusion of a file that begins
with one once the file is also inside a precompiled header, so the header is parsed twice and every definition in it collides.
Four headers had one and had to be stripped before the PCH would build. MSVC does not care, so this only shows up on GCC.

The library throws no exceptions and has no option about them: it builds the same with `-fno-exceptions` as without. The one
place that knows about them is `Opal::New`, which gives the storage back when the constructor of a caller's type throws, where
the compiler has exceptions at all. The tests need them, since Catch2 does and a test checks a contract by having the violation
handler throw. Nothing builds the library without exceptions automatically under CMake, so do it by hand after touching `New`:

```bash
wsl.exe -d Ubuntu-24.04 -e bash -lc 'cd /mnt/v/Dev/opal &&
  cmake -S . -B build/noexcept-wsl-gcc -DCMAKE_BUILD_TYPE=Debug -DOPAL_HARDENING=OFF -DOPAL_BUILD_TESTS=OFF \
    -DCMAKE_CXX_FLAGS=-fno-exceptions &&
  cmake --build build/noexcept-wsl-gcc -j "$(nproc)"'
```

### Building with GCC and Clang from Windows

MSVC alone does not exercise the whole library. Two classes of bug are invisible to it:

- `size_t` is `unsigned long long` on Windows, the same type as `u64`, and `unsigned long` everywhere
  else. An overload set taking both `u64` and `i64` resolves on MSVC and is ambiguous on Linux.
- A Debug MSVC build tends to zero padding bytes, hiding code that reads them. Release and other
  compilers do not.

Both GCC and Clang are available through WSL and can be driven from a Windows shell, so check there
before pushing anything that touches templates, overloads or raw bytes:

```bash
# GCC. CLion generates this directory with Makefiles, so do not pass -G Ninja.
wsl.exe -d Ubuntu-24.04 -e bash -lc 'cd /mnt/v/Dev/opal &&
  cmake -S . -B build/debug-wsl-gcc -DCMAKE_BUILD_TYPE=Debug -DOPAL_HARDENING=ON &&
  cmake --build build/debug-wsl-gcc -j "$(nproc)" &&
  cd build/debug-wsl-gcc && ctest --output-on-failure'

# Clang.
wsl.exe -d Ubuntu-24.04 -e bash -lc 'cd /mnt/v/Dev/opal &&
  cmake -S . -B build/debug-wsl-clang -G Ninja -DCMAKE_BUILD_TYPE=Debug -DOPAL_HARDENING=ON \
    -DCMAKE_C_COMPILER=/bin/clang-20 -DCMAKE_CXX_COMPILER=/bin/clang++-20 &&
  cmake --build build/debug-wsl-clang -j "$(nproc)" &&
  cd build/debug-wsl-clang && ctest --output-on-failure'
```

`OPAL_HARDENING=ON` turns on ASan and UBSan, which is what the two builds above run under. CI has a
`sanitizers` job covering the same thing on GCC and Clang, with `UBSAN_OPTIONS=halt_on_error=1` so a
UBSan finding fails the run rather than being printed into a green log. Every other CI job passes
`-DOPAL_HARDENING=OFF`. Still run the local build for anything touching lifetimes or threading -
finding it before the push is cheaper than reading it off a CI log.

Data races need ThreadSanitizer, which cannot share a build with ASan. CI's `thread-sanitizer` job runs it on Clang; the same
build locally:

```bash
wsl.exe -d Ubuntu-24.04 -e bash -lc 'cd /mnt/v/Dev/opal &&
  cmake -S . -B build/tsan -G Ninja -DCMAKE_BUILD_TYPE=Debug -DOPAL_HARDENING=OFF \
    -DCMAKE_C_COMPILER=/bin/clang-20 -DCMAKE_CXX_COMPILER=/bin/clang++-20 "-DCMAKE_CXX_FLAGS=-fsanitize=thread -g" &&
  cmake --build build/tsan -j "$(nproc)" &&
  cd build/tsan && ctest --output-on-failure'
```

The suite is TSan-clean, so any report is new. Keep it that way: see the threading rule under Test Patterns.

The build directories match the CLion profiles of the same name and are gitignored.

Test framework: Catch2 (amalgamated, vendored). Custom `main` in `test/main-test.cpp`. Test helpers in `test/test-helpers.h` (custom Catch matchers for math types). When adding a new test file, it must be added to `OPAL_TEST_FILES` in `CMakeLists.txt`.

When adding a new source/header file, it must be added to `OPAL_FILES` in `CMakeLists.txt`.

Benchmarks: Google Benchmark, fetched with FetchContent when `OPAL_BUILD_BENCHMARKS=ON`. Sources in `benchmark/*-benchmark.cpp`, target
`opal_benchmark`. When adding a new benchmark file, it must be added to `OPAL_BENCHMARK_FILES` in `CMakeLists.txt`. Build them Release
with `OPAL_HARDENING=OFF`; see `docs/benchmarks.md` for running and comparing. Recorded runs of the full suite, with the machine
each came from, are in `docs/benchmark-results.md`, and their raw JSON in `benchmark/baselines/`; add a snapshot there when a
change moves the numbers.

Fuzz targets: libFuzzer programs in `fuzz/*-fuzz.cpp`, built by builder only, with clang on Linux and `-Dfuzzers=true`; CMake does
not know them. Each has a module and target in `opal.rules.cpp`, seeds in `fuzz/corpus/<name>/` and an entry in the `fuzz` CI job.
See `docs/fuzzing.md`. When a fuzzer finds a failing input, add it to the seeds once fixed.

## Directory Layout

```
include/opal/              Public headers
include/opal/container/    Container types (dynamic-array, string, hash-map, etc.)
include/opal/math/         Math types (vector, matrix, quaternion, etc.)
include/opal/threading/    Threading primitives (mutex, channel, thread-pool, etc.)
src/                       Source files (only for non-template code)
test/                      Test files (*-test.cpp)
benchmark/                 Benchmark files (*-benchmark.cpp)
fuzz/                      libFuzzer targets (*-fuzz.cpp), their seed corpora and dictionaries
cmake/                     CMake helper modules
third-party/               Vendored libraries (catch2, rapidhash)
docs/                      Feature documentation
```

## Type Aliases

Defined in `include/opal/types.h`:

| Alias | Type |
|-------|------|
| `i8`, `i16`, `i32`, `i64` | Signed integers |
| `u8`, `u16`, `u32`, `u64` | Unsigned integers |
| `f32`, `f64` | Floating point |
| `char8` | `char` |
| `char16` | `wchar_t` (Windows) / `char16_t` (Linux) |

Always use these instead of raw C++ types.

## String Types

```
StringUtf8     = String<char8, EncodingUtf8<char8>>       // Primary string type
StringUtf32    = String<uchar32, EncodingUtf32LE<uchar32>>
StringWide     = String<char16, EncodingUtf16LE<char16>>
StringViewUtf8 = StringView<char8, EncodingUtf8<char8>>   // Primary view type
```

Defined at end of `include/opal/container/string.h` and `include/opal/container/string-view.h`.

`InPlaceString<CodeUnitType, EncodingType, N>` in `include/opal/container/in-place-string.h` holds up to `N` code units inside
itself, null-terminated, with no allocator: it is plain data and copies like it. Use it through `InPlaceStringUtf8<N>`,
`InPlaceStringWide<N>` and `InPlaceStringUtf32<N>`. A write that does not fit returns `InsufficientSpace` and changes nothing;
`AppendFormat`, UTF-8 only like the formatter, keeps what fits, cut on a code point boundary. Library code formats into an
`InPlaceStringUtf8` instead of `snprintf`. Building its view type straight from one is ambiguous, since it is also a range of code
units: write `GetView()`.

## Coding Conventions

### Naming

- **Types/Classes:** `PascalCase` (e.g., `DynamicArray`, `MallocAllocator`)
- **Methods:** `PascalCase` (e.g., `PushBack`, `GetSize`, `IsEmpty`)
- **Exception:** `begin()`, `end()`, `cbegin()`, `cend()`, `empty()` are lowercase for STL compatibility
- **Member variables:** `m_` prefix with `snake_case` (e.g., `m_data`, `m_allocator`, `m_has_value`)
- **Local variables:** `snake_case` (e.g., `new_address`, `commit_size`)
- **Constants:** `k_` prefix with `snake_case` (e.g., `k_resize_factor`, `k_default_capacity`, `k_npos`)
- **Global variables:** `g_` prefix with `snake_case` (e.g., `g_default_stack`)
- **Static variables:** `s_` prefix with `snake_case` (e.g., `s_default_allocator`)
- **Template parameters:** `PascalCase` (e.g., `CodeUnitType`, `EncodingType`)
- **Compile-time bool constants:** `k_` prefix, e.g., `k_is_same_value`, `k_is_pointer_value`
- **Concepts:** `PascalCase` (e.g., `Integral`, `FloatingPoint`, `MoveConstructable`, `IsPOD`)
- **Enums:** `PascalCase` enum class with `PascalCase` values (e.g., `ErrorCode::OutOfBounds`)
- **Macros:** `OPAL_` prefix with `SCREAMING_SNAKE_CASE` (e.g., `OPAL_ASSERT`, `OPAL_PLATFORM_WINDOWS`)
- **Files:** `kebab-case` (e.g., `dynamic-array.h`, `string-encoding.cpp`)
- **Namespaces:** `PascalCase` (e.g., `Opal`, `Opal::Impl`)

### Formatting

Controlled by `.clang-format`:
- **Style:** Chromium-based, Allman braces
- **Indent:** 4 spaces, no tabs
- **Column limit:** 140
- Braces on their own line for functions, classes, control flow

### Comments

Be terse. Comments document the interface, not the implementation.

- Put documentation on function and class **declarations** - what it does, parameters, return value, error conditions.
- Avoid comments inside function bodies. If a body needs explaining, prefer clearer names and structure.
- Do not disclose implementation details in public documentation - describe observable behavior and contract, not the internal algorithm, data layout, or allocation strategy.
- Section banners and platform `#if` markers are exempt.

### Header Guards

Use `#pragma once` (no include guards).

### Include Style

- System includes (`<cstring>`, `<utility>`) first, then project includes (`"opal/..."`)
- Use full paths from include root: `"opal/container/dynamic-array.h"`, `"opal/types.h"`
- Relative includes also used within `include/opal/`: `"allocator.h"`, `"container/ref.h"`

### Template Implementation

Templates are implemented in the same `.h` file, below the class definition, separated by a comment banner:

```cpp
}  // namespace Opal

/** Implementation *******************************************************************************/
// or
/*************************************************************************************************/
/***************************************** Implementation ****************************************/
/*************************************************************************************************/
```

Some headers use `TEMPLATE_HEADER` / `CLASS_HEADER` macros for brevity:

```cpp
#define TEMPLATE_HEADER template <typename T>
#define CLASS_HEADER Opal::DynamicArray<T>

TEMPLATE_HEADER
CLASS_HEADER::DynamicArray(...) { ... }
```

### Non-Template Code

Non-template implementations go in `src/*.cpp`. Method definitions use fully qualified names:

```cpp
void Opal::ClassName::MethodName(...) { ... }
```

Some `.cpp` files are minimal (just include the header) because all logic is in templates:
```cpp
// src/string.cpp
#include "opal/container/string.h"
```

Anonymous namespaces for file-local helpers:
```cpp
namespace
{
// helper functions
}  // namespace
```

### Section Dividers

Use comment banners to separate sections:

```cpp
// ------------------------------------------------------------------------------------------------
// Section name.
// ------------------------------------------------------------------------------------------------

// or

/*************************************************************************************************/
/** Section Name *********************************************************************************/
/*************************************************************************************************/
```

## Key Design Patterns

### Clone Instead of Copy

Copy constructors and copy assignment are **deleted** on all resource-owning types. Use `std::move()` or `.Clone()`:

```cpp
DynamicArray(const DynamicArray&) = delete;
DynamicArray& operator=(const DynamicArray&) = delete;
DynamicArray(DynamicArray&&) noexcept;
DynamicArray& operator=(DynamicArray&&) noexcept;
[[nodiscard]] Expected<DynamicArray, ErrorCode> Clone(AllocatorBase* allocator = nullptr) const;
```

`Clone` returns `Expected<T, ErrorCode>`: a copy needs memory, and running out is returned like any other failure. There is no
`TryClone`. Where the copy cannot fail, take the value with `.GetValue()`, which ends the program in every build if there is none.

The free function `Opal::Clone()` in `common.h` copies a value of any type and returns `Expected<T, ErrorCode>`: plain data, a
trivially copyable type with a usable copy constructor, copies directly, anything else goes through `.Clone(allocator)`. A type
whose `Clone` hands back the object itself, because it shares what it holds (`SharedPtr`, `JsonValue`, `Function`, a channel
end), is wrapped and never gives an error. `Opal::CloneAt(destination, value, allocator)` builds the copy in raw storage and
returns an `ErrorCode`; containers copy their elements through it.

The concept `Clonable<T>` beside them says whether a type can be copied this way: plain data, or a `Clone(AllocatorBase*) const`
returning `T` or `Expected<T, ErrorCode>`. `Clone` and `CloneAt` require it, and every container puts `requires Clonable<T>` on
its own `Clone`, so `Clonable<DynamicArray<T>>` and `requires { array.Clone(); }` answer for the element at any depth. A new
type that clones values of a type parameter does the same, on the declaration and on the definition outside the class. Do not
test `IsPOD` to decide how a value is copied: standard layout has nothing to do with it.

For user types, inherit `ClonableBase<Derived>` and use `OPAL_CLONE_FIELDS(field1, field2, ...)`.

### Allocator Pattern

Every container, and every function that returns memory, takes an optional `AllocatorBase*`. `nullptr` means
`GetDefaultAllocator()` everywhere, `Clone` included. A constructor that takes only an allocator is `explicit`, beside a plain
`noexcept` default constructor, so an allocator pointer never converts into an object:

```cpp
DynamicArray() noexcept : DynamicArray(nullptr) {}
explicit DynamicArray(allocator_type* allocator) noexcept;
// In constructor body:
m_allocator = (allocator == nullptr) ? GetDefaultAllocator() : allocator;
```

A container copies the elements it is given onto its own allocator. A function that returns memory takes the allocator last
and defaulted; one whose last parameter is variadic (`Format`, `Paths::Combine`, `CreateThread`) has an overload taking it first.

Allocator hierarchy: `AllocatorBase` (abstract) -> `MallocAllocator`, `LinearAllocator`, `NullAllocator`, `SystemMemoryAllocator`.

`AllocatorBase::Resize(ptr, old_size, new_size)` changes the size of a block where it is, and refuses unless an allocator overrides
it. `LinearAllocator` grants it for the block allocated last. `DynamicArray` and `String` try it before they take a new block, so on
an arena they grow without leaving outgrown buffers behind. A new container that owns one growing buffer does the same.

The default allocator is one for the whole process: `SetDefaultAllocator(allocator)` replaces it and returns the previous one,
and null goes back to the `MallocAllocator` it starts as. It has to be thread safe. There is no stack of defaults and no scratch
allocator; code that wants another allocator names it. What a library function needs along the way, a path converted for the
OS for one, goes on an `Impl::WorkAllocator` from `src/work-allocator.h`: a buffer inside the call that falls back to the
allocator the function was given, so an ordinary call takes no memory at all. Never put it on the default allocator, and never
let anything the function returns hold memory from it. Tests change the default for a scope with `ScopedDefaultAllocator` from
`test/test-helpers.h`.

`Opal::New<T>(allocator, args...)` and `Opal::Delete<T>(allocator, ptr)` for allocator-aware heap objects.

### Error Handling

A failure the caller can act on is returned. A failure that means the caller broke a contract ends the program. Nothing throws.

1. **`ErrorCode`** when the operation has no value to hand back - `Reserve`, `Insert`, `Erase`.
2. **`Expected<T, ErrorCode>`** when it does - `operator[]`, `Front`, `Back`, `HashMap::GetValue`, an `Insert` that yields an
   iterator.

   Both are `[[nodiscard]]` as types, so a dropped result is a warning, and an error on MSVC (`/WX`) and builder. Where a
   failure really changes nothing, discard it with `(void)`. Tests check it with `REQUIRE(... == ErrorCode::Success)`, or
   `OPAL_VERIFY` inside a thread body, where Catch2 cannot be used.
3. **Contract violations** are not reported back. `OPAL_VERIFY` sends them to the contract violation handler in every build (`GetValue` on an `Expected` that holds an error, a JSON value iterated as an array when it is not one, an argument defined with no name). `Expected::GetValue` and `GetError` take a defaulted `SourceLocation`, so their report names the file and line of the call; `*expected` and `expected->` cannot, and name `expected.h`.

Accessors follow one shape. `operator[]`, `Front`, `Back` and every `Get*` that can miss (`HashMap::GetValue`, `Variant::Get`,
the `JsonValue` getters, `GetPath`, `Logger::GetCategoryLevel`) return `Expected`, with `OutOfBounds`, `NotFound` or
`TypeMismatch`. Beside each is an unchecked form named for it - `GetUnchecked(index)`, `GetValueUnchecked(key)`,
`GetBoolUnchecked()` - that checks with `OPAL_ASSERT` only. There is no `At` and no `TryAt`/`TryGet` form. Library code that has
already checked the index or type uses the unchecked form; tests take the value with `*x[i]`. The `Try` prefix is left only on
threading operations that do not wait (`TryLock`, `TryReceive`, `Future::TryGet`).

Some types report a failed allocation through an empty state they already have instead of a code. `ScopePtr`, `SharedPtr`, `MakeScoped` and `MakeShared` come back invalid, and so does a `SystemMemoryAllocator` or `LinearAllocator` the system refused memory: neither can move, so there is no `Create` to return one from. The caller checks `IsValid()`. A `ThreadSafe` `SharedPtr` given an allocator that is not thread-safe is a contract violation, since that is a bug rather than a shortage. `ScopePtr<T>::Create` and `SharedPtr<T>::Create` are the same construction returning `Expected<..., ErrorCode>`, for a caller that passes `OutOfMemory` on with `OPAL_TRY_LET` or ends on it with `.GetValue()`.

Allocation failure is recoverable, not exceptional. Allocators are pluggable and often budgeted (`LinearAllocator`, `NullAllocator`), so exhausting one is an ordinary event to branch on: return `ErrorCode::OutOfMemory`. `AllocatorBase::Alloc` returns `nullptr` for the same reason.

`ErrorCode` enum in `error-codes.h`. There are no exception types.

Every `ErrorCode::OSFailure` the library returns comes from `RecordOSFailure` in `opal/os-error.h`, which keeps the OS's error
number per thread for `GetLastOSError()` and `DescribeOSError()`. It is public, for libraries built on Opal to do the same. Pass
the number when the OS hands it back (`pthread_create`, a `GetLastError()` already read) or call it with none right after the
failed call, before a cleanup can overwrite `errno` or `GetLastError()`; pass zero when there is no OS number. Never write
`return ErrorCode::OSFailure` directly.

A C function that fills a buffer writes into an `InPlaceString` through `GetData()`, given `GetCapacity() + 1` code units of
room, and the string takes the result with `SetSize(count)` or `TruncateAtNull()`. Prefer that to a raw `char` array.

`OPAL_VERIFY(condition, message)` checks in every build. `OPAL_ASSERT(condition, message)` is the same check in a debug build
(`OPAL_DEBUG`) and nothing in a release one, where the condition is not evaluated either. Where `opal/container/string-format.h` is
included the message may be a format string literal followed by its arguments, `OPAL_VERIFY(index < size, "Index {} of {}", index,
size)`; they are evaluated only when the check fails and the text is formatted without taking memory. A check that fails writes a report - the
message, the condition, the file and line, the call stack - to the logger once one is in use and to stderr before that
(`SetContractReportWriter` redirects it), runs the contract violation handler and aborts. `opal/stack-trace.h` has what captures
and describes the call stack.

`OPAL_TRY(expression)` returns from the enclosing function with the error of an `ErrorCode` or `Expected` expression, and
`OPAL_TRY_LET(declaration, expression)` does that or moves the value into what it declares or names. `OPAL_VERIFY_SUCCESS(expression)`
is for a call site with nowhere to pass the failure: it ends the program through the contract violation handler, naming the
expression. All three are in `opal/try.h`.
Use them where a function only passes a failure on; write the `if` where the error is translated. In a function with
another error type they convert the error on the way out, through a constructor of that type that is not `explicit` or a
specialization of `Opal::ErrorConversion<From, To>`. `ErrorCode` is Opal's own list and closed to other libraries, which use an
error type of their own.

Work that has to be undone when a later step fails gets a guard next to it, from `opal/scope-guard.h`:
`auto undo = MakeScopeGuard([&] { ... });` and `undo.Dismiss();` once the work is kept. `OPAL_DEFER { ... };` runs on every path,
for closing a handle or freeing a buffer. Do not repeat the cleanup before each `return`. A failed mutator leaves the object as it
was, or as its documentation says (`Assign` leaves it empty), never part done.

`Deque`, `DynamicArray`, `String`, `HashSet` and `HashMap` all follow this. What has nowhere to put a code does not exist: no constructor allocates, and there is no `operator+`, `operator+=` or `operator=` from an initializer list. `Create`, `Append` and `Assign` do that work.

A test checks that a contract is enforced with `REQUIRE_CONTRACT_VIOLATION(expression)` from `test/test-helpers.h`, which installs a handler that throws for the length of the check. It cannot see a check inside a `noexcept` function: the throw ends the program there.

A test checks what running out of memory does with `CheckEachAllocationFailing` from `test/allocation-failure.h`: it reruns an
operation with its first allocation failing, then its second, and so on until one run has none fail, once with every later
allocation failing too and once with only that one. It checks that each such run reports failure, that the last succeeds, and that
none leaves memory behind; the operation checks what a failure left its objects as. Use `FailingAllocator` from the same header
rather than writing another failing allocator. `test/allocation-failure-test.cpp` holds the sweeps; add one there for new code that
allocates.

### Construction

Making an empty object never fails. Only filling it can.

- A default constructor does not allocate and is `noexcept`. A struct of containers then default constructs for free and
  `= {}` member initializers are safe. A moved-from object is left in this same empty state.
- No constructor allocates, since it would have nowhere to return the failure. What needs memory to be built (a capacity, a
  list of elements, a copy of data) comes from a static `Create` returning `Expected<T, ErrorCode>`. A new container provides
  it. Where the allocation cannot fail, take the value with `.GetValue()`.
- `String` has one constructor that takes content: an array of code units short enough to be kept inside the string
  (`k_sso_capacity`, 24 for `StringUtf8`, terminator included). It takes no memory and is `noexcept`. A longer literal or a
  `const char*` does not compile there and goes through `Create`. A function that only reads text takes `StringViewUtf8`, so a
  literal of any length can be passed to it.
- A type whose invariants need a resource to exist at all (`ThreadPool`) is built only through `Create`, using a passkey
  constructor. No separate `Init` method: it allows an object that exists but is not ready.

`docs/design-guide.md` explains these rules for libraries built on Opal. Keep it in step when they change.

### Move Utility

`Opal::Move()` in `type-traits.h` is the project's own `std::move` equivalent. Used throughout instead of `std::move()` (though `std::move()` also appears in some places).

### Concepts and Type Traits

Custom concepts in `type-traits.h`: `IsPOD`, `Integral`, `FloatingPoint`, `IntegralOrFloatingPoint`, `MoveConstructable`, `RandomAccessIterator`, etc. Used with `requires` clauses.

`Convertible`, `Constructible` and `Decay` are `std::is_convertible`, `std::is_constructible` and `std::decay` under Opal's names;
do not write them by hand again, since a cast in a `requires` accepts far more than a conversion. `SignedIntegral` and
`UnsignedIntegral` go by the type's own sign: `char16` and `uchar32` are unsigned, and `char8` is whatever the platform makes `char`,
which is unsigned on ARM Linux and Android.

A `Range` has the members `begin()` and `end()`, returning random access iterators, and `empty()`. Its elements can be reached by
index but may be anywhere in memory. Code that takes the address of one element and reads on from it - a `memcpy`, a view, a hash of
the bytes - asks for `ContiguousRange` or `ContiguousIterator` instead, and before copying bytes also checks that the element type
is the one it expects. A new iterator class over one block of memory says so with `static constexpr bool k_is_contiguous = true;`
and names its `reference` and `difference_type`; a reverse iterator never is contiguous.

`if constexpr (IsPOD<T>)` pattern used to optimize for trivial types (memcpy vs placement new).

## Test Patterns

- Test framework: Catch2 amalgamated
- Test file naming: `<feature>-test.cpp`
- Use `using namespace Opal;` at top of test files
- Include `"test-helpers.h"` for Catch2 and custom matchers
- Catch2 include wrapped with warning suppression macros
- Test structure: `TEST_CASE("Description", "[Tag]")` with `SECTION("...")` nesting
- Tags match the feature name: `[String]`, `[DynamicArray]`, `[JsonReader]`, `[JsonWriter]`
- Math tests use custom matchers: `CHECK_QUATERNION`, `CHECK_VECTOR3`, `CHECK_POINT3`
- Catch2 assertions run on the main thread only. Catch2 is not thread-safe, so a `REQUIRE` inside a thread body, a pool task
  or a continuation is a data race that TSan reports and that can corrupt the test's own bookkeeping. Have the worker record
  what it saw, an out-value or a mismatch count, and assert on it after `JoinThread` or `WaitForAll`.

## Platform Abstractions

Platform-specific code uses preprocessor:
```cpp
#if defined(OPAL_PLATFORM_WINDOWS)
    // Windows implementation (VirtualAlloc, _aligned_malloc, etc.)
#elif defined(OPAL_PLATFORM_POSIX)
    // Linux and macOS implementation (mmap, aligned_alloc, etc.)
#endif
```

File I/O goes through `File` (`opal/file.h`, `src/file.cpp`), which calls the OS directly - `CreateFileW`/`ReadFile` on Windows,
`open`/`pread` elsewhere - in pieces under 4 GiB. The whole-file functions in `file-system.cpp` are thin wrappers over it; add
platform file code to `File`, not beside it.

Compiler detection: `OPAL_COMPILER_MSVC`, `OPAL_COMPILER_CLANG`, `OPAL_COMPILER_GCC`.

Warning suppression macros: `OPAL_START_DISABLE_WARNINGS`, `OPAL_DISABLE_WARNING(name)`, `OPAL_END_DISABLE_WARNINGS`.

## Commits

Do not add `Co-Authored-By:` or any other co-author trailer to commit messages. No tool attribution lines either.