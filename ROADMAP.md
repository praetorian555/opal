# Opal - Roadmap

Open work that is not an audit of one area. The audits are `threading-audit.md` and `views-audit.md`.

## Found by a consumer writing reflected objects as JSON

Met on 2026-12-10 by the `sandbox` repository, whose serializer reads and writes documents through `JsonReader` and
`JsonWriter`, against Opal 0.13.1 in a debug build on MSVC. Each item says what was run. The consumer works round all three
on its side, so nothing of its waits on them.

### 1. No checked way to read a document's number as a given type

`JsonValue::GetNumberAs<T>()` returns an `Expected`, but only for "this is no number". The conversion itself goes through
`Opal::Narrow` (`GetNumberAsUnchecked`), so a value that does not fit `T` is a contract violation in a debug build and a
plain `static_cast` in a release one. The doc comment says so. A document comes from outside the program, and
`docs/json-reader.md` treats malformed text as an expected outcome for that reason; a number of the wrong size in well-formed
text is the same kind of input and has no returned failure.

- **Reproduced:** `JsonReader::Parse("0.9")`, then `GetRoot().GetNumberAs<f32>()`, ends the program with
  `Opal contract violation: Narrow cast is lossy` at `casts.h:31`.
- That case is not even out of range. `Narrow` tests a round trip, and `0.9` as an `f64` does not survive one through `f32`,
  so `GetNumberAs<f32>` ends a debug program on nearly every decimal fraction a person would type. It is only usable for
  floats that happen to be exact in `f32`.
- Not run, read in `casts.h`: in a release build `300` asked as a `u8` comes back as `44` with nothing said.
- The quick start of `docs/json-reader.md` reads a score with `GetNumberAs<Opal::i32>()` straight from parsed text.

What would close it: a form whose failure is returned. For an integer type, a number outside its range, and a number with a
fraction; for a floating type, a number outside its finite range, with everything inside rounded to the nearest value and
never a failure for rounding. `GetNumberAs` already has the return type for it and `GetNumberAsUnchecked` can keep the
contract; or it is a new `TryGetNumberAs` beside them. The consumer does this by hand today on `GetNumber()` and
`GetIntegerNumber()`.

### 2. A `u64` above the largest `i64` does not survive as a number, in either direction

`JsonValue` stores an integer as `i64` and everything else as `f64`.

- **Reproduced, writing:** `JsonValue::MakeNumber(std::numeric_limits<u64>::max())` serializes as `-1`. The template
  overload takes every integral type through `static_cast<i64>`, with no check.
- **Reproduced, reading:** `18446744073709551615` parses as an `f64`, `1.8446744073709552e+19`: `IsIntegerNumber()` is
  false and the low bits are gone. `9223372036854775807` parses as an `i64`.

What would close it, in rising order of work: `MakeNumber` of a `u64` that does not fit being a contract violation, so it is
at least loud; or a third stored form, `u64`, for integers past `i64`, which the parser picks for a literal in that range,
the writer prints exactly, and `GetNumberAs<u64>` returns exactly. The consumer writes such a value as a string of digits.

### 3. A float is always written with seventeen digits

`JsonWriter` formats every `f64` with `{:.17g}` (`src/json-writer.cpp`, `WriteNumber`). That is exact and it is long.

- **Reproduced:** `MakeNumber(0.1)` is written as `0.10000000000000001`. `MakeNumber(0.9f)` is written as
  `0.89999997615814209`, since a number made from an `f32` is widened to `f64` first. `800.0f` and `45.0f` are written as
  `800` and `45`.
- Both read back to the value written. The cost is in files people edit and diff: a field typed as `0.9` comes back from one
  save as eighteen characters.

What would close it:

- The shortest text that reads back to the same `f64`, which is what `std::to_chars` gives without a precision. `0.1`
  stays `0.1`.
- A number made from an `f32` written with the shortest text that reads back to the same `f32`: `0.9`. Read as an `f64`
  and rounded to `f32` it has to be the same value; that held for `0.9` and was not checked over every `f32`. This needs
  the value to remember that it came from an `f32`, or a second `MakeNumber` that picks the `f64` to store by that rule.
- Open: whether this is the default or a field of `JsonWriteOptions`. As the default it changes the text existing
  consumers write and none of the values.

## CPU profiling for Opal and its consumers

**Proposed.** A game should be able to follow a frame through Facet, its own code, rndr and Opal's worker pool in one
capture. Facet already has Tracy zones and a frame marker. rndr's CPU event functions currently do nothing. Put the
shared CPU instrumentation in Opal so a worker or a headless tool can use it without a rendering or UI dependency.

### 1. Scopes, frames and counters

- Start with a disabled build by default and an opt-in Tracy backend. A disabled build should neither link a profiler
  nor evaluate marker arguments. Build the Tracy client once for the process, including when several libraries use it.
- Provide named scopes, function scopes, frame boundaries, numeric plots, thread names and short messages. Possible
  spellings are `OPAL_PROFILE_SCOPE("Decode")`, `OPAL_PROFILE_FUNCTION()`, `OPAL_PROFILE_FRAME()`,
  `OPAL_PROFILE_COUNTER("Jobs/Queued", count)`, `OPAL_PROFILE_THREAD("Loader")` and `OPAL_PROFILE_MESSAGE("Reload")`.
  Reuse [the thread names](docs/threading.md) Opal already sets. Leave colours and extra backends for later.
- Let Facet and rndr forward their CPU markers once they consume this version. Preserve existing call sites and
  Facet's platform-specific backends. The host owns the frame boundary. In a Facet application its existing marker
  should be the only one per presented frame.

Check a disabled build with an argument that increments a counter. In an enabled build capture nested scopes on the
main thread and a named worker, a counter that changes and exactly one frame boundary per presented frame.

### 2. Follow work across threads

**Implemented.** `Runnable::GetProfileId`, `GetCurrentProfileId`, `OPAL_PROFILE_SCOPE_ID`, `OPAL_PROFILE_RUN` and
`OPAL_PROFILE_MESSAGE_ID`, with post, run, refusal and abandon events from `ThreadPool` and `TaskQueue` and plots for named
pools; see [CPU profiling](docs/profiling.md#follow-work-across-threads) and `docs/specs/cpu-profiling-threads.md`. So far it
has been tested only with MSVC under AddressSanitizer, and the trace checks are pending a Tracy v0.11.1 viewer.

Give each submission a correlation ID. Record entry to `Executor::Post`, acceptance into the queue, start and end of
`Runnable::Run`, and abandonment. Distinguish time blocked in submission from time already queued. Record refusals
separately so a caller that runs the work inline can continue the same trace. Plot queued and running jobs per pool.
Expose the ID to consumers so they can connect a worker result to its later use on the owner thread.

Test a saturated pool, a refused submission followed by inline execution, and an abandoned job. Each accepted job
should have one terminal event, even at shutdown. A parent scope must be allowed to end before the worker starts.

### 3. Memory and contention

Add opt-in allocation and free events by allocator, live and peak byte counts, and lock wait times. Keep these
independently switchable because they can be much busier than frame markers. Check that recording an allocation
cannot recursively instrument itself. Measure overhead with profiling disabled, enabled with no viewer and capturing.

The GPU work is in rndr's `docs/profiling-roadmap.md`. Sandbox's `docs/roadmap.md` describes the first consumer,
from a resource request through worker execution to installation.

## Opal as a shared library

**First milestone implemented.** `OPAL_API`, `-Dshared=true`, which makes builder's `Opal` target a shared library, a
link check of the debug and profiling settings, and the whole suite run against the shared library; see
`docs/specs/shared-library.md`. Opal's CMake build, which had a shared build of its own, was removed on 2026-12-22. Tested on
MSVC, GCC and Clang, not on macOS, and Tracy with the shared build is refused. What follows is the plan as first written. Before
it Opal built only as a static library and had no export annotations. When an engine is split into DLLs, each
one that links Opal gets its own default allocator, logger and contract violation handler. A shared build would give the
process one of each. It would be an option beside the static build, which stays the default: the web has no shared
libraries, and the tests reach into `src/`. Read from the code on 2026-12-19; the counts are from searches, not an audit,
and nothing here was built.

What already suits a DLL: every `thread_local` lives in `src/` and none is reached through a header, every static in a
header is `constexpr`, nothing uses `typeid` or an ID taken from a template's static, and no header calls `malloc` or
`free`, since memory goes through an allocator's virtual calls.

### 1. Export the interface

- Add `OPAL_API` to `defines.h`: `dllexport` while Opal is built, `dllimport` for a consumer of the shared build, a
  visibility attribute on GCC and Clang with `-fvisibility=hidden`, and nothing in a static build.
- Annotate what `src/` defines: about 26 classes with members there (`Logger`, `ThreadPool`, `File`, `Socket`, `Process`,
  the allocators), about 70 free functions, about 57 `Impl::` functions that header templates call, four `extern` objects
  (three encoding tables and `Impl::g_asymmetric_fence_ready`) and the `extern template` of `StringUtf8`.
- An exported class with a template member, such as a `DynamicArray` or an `Atomic`, raises C4251 on MSVC, which `/W4 /WX`
  makes an error. Export members one by one there, or silence the warning where the member is private.

### 2. Build it

- CMake: an option, `OPAL_SHARED`, in place of the fixed `add_library(opal STATIC ...)`, with the DLL, import library and
  PDB installed where a consumer finds them. Both sides use the `/MD` runtime.
- Builder links a DLL from 0.10.0: a `TargetKind::SharedLibrary` target, `m.export_macro`, which it defines as export,
  import or nothing for each target, and `t.shared_libraries` to link one. It links only libraries of the same package,
  so a project that depends on Opal puts the module in a library target of its own.
- The test program keeps linking the static build: two test files include `src/file-transfer.h`, several call `Impl::`,
  and a contract test throws out of the violation handler through library code. A small consumer of its own crosses the
  DLL boundary instead, in a CI job on Windows and Linux.

### 3. Keep the DLL and its consumers in step

Most of Opal is templates and inline code compiled into the consumer. `OPAL_PROFILING` changes the layout of `Runnable`
and `ThreadPool`, and `OPAL_DEBUG` changes what an inline `OPAL_ASSERT` does, so a consumer built another way than the DLL
corrupts memory without a word. Give the DLL one exported symbol whose name encodes profiling, debug and hardening, and
have every consumer reference it, so a mismatch fails at link time. A change to any header still means rebuilding every
consumer: the shared build shares state, not a stable ABI.

### 4. Lifetime at exit and unload

- `SmallBlockAllocator` frees a thread's heaps from a `thread_local` destructor. In a DLL that runs at thread detach, and
  at process exit other threads are gone before it would run. Check what is freed, and when, in both cases.
- A `ThreadPool` destroyed from a static destructor joins its workers while the loader lock is held.
- Load once and never unload: say so, and do not support `FreeLibrary`.

### 5. Tracy in a shared build

`opal/profile.h` expands to Tracy calls in the consumer's own code, so the consumer needs Tracy's symbols, and a process
may hold one client. The thread label code calls `tracy::GetThreadNameData`, which Tracy does not export, so it links
only against a static client. Not tried: compile the client into the Opal DLL and
export it from there (`TRACY_EXPORTS` in Opal, `TRACY_IMPORTS` for consumers), which keeps the label code beside the client
it reaches into. Facet would then take Tracy from Opal and not from its own module.

### 6. Documentation

`docs/design-guide.md`, the README and `CLAUDE.md`, which says there is no shared build and no export annotations.
