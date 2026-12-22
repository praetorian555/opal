# CPU profiling in Opal

## Revision 1

### Goal and scope

Let an application see its own work and Opal worker activity in the same Tracy capture.
The same source builds without downloading or linking a profiler by default. This is the first
CPU profiling milestone in [the roadmap](../../ROADMAP.md). Opal owns marker definitions.
The host decides which work and frame boundaries to mark.

```cpp
#include "opal/profile.h"

void DecodeBatch(int count)
{
    OPAL_PROFILE_FUNCTION();
    OPAL_PROFILE_COUNTER("Assets/Batch", count);
    {
        OPAL_PROFILE_SCOPE("Decode");
        Decode(count);
    }
    OPAL_PROFILE_MESSAGE("Batch complete");
}
```

The host calls `OPAL_PROFILE_FRAME()` once after presenting. A worker can call
`OPAL_PROFILE_THREAD("Loader")` to label its own timeline.

Leave submission IDs, executor queue metrics, allocator and lock instrumentation for the next
roadmap milestones. Exclude GPU timing, a runtime backend registry, automatic frame markers,
explicit begin/end pairs, and edits to Facet, rndr or sandbox. Those projects can adopt Opal
later. The Opal library and tests must work without a checkout of any of those projects.

### Public contract

- Add the self-contained C++20 header `include/opal/profile.h`. All six macros are available
  in both modes. No setup, teardown or application-owned profiler object is required.
- `OPAL_PROFILE_SCOPE(name)` opens a named CPU zone from the statement to the end of its
  enclosing C++ scope. `OPAL_PROFILE_FUNCTION()` does the same with the current function's
  name. Nesting, separate markers in one block and early returns must balance. A scope stays
  on the thread that opened it.
- `OPAL_PROFILE_COUNTER(name, value)` emits one numeric sample. Support signed and unsigned
  Opal integers through 64 bits and f32/f64, including zero and negative signed values. A
  double plot is acceptable. Document possible rounding above 2^53 and avoid unsigned wrap
  through a signed intermediate. Scope and counter names are nonempty narrow string literals.
- `OPAL_PROFILE_MESSAGE(text)` records one short message. `OPAL_PROFILE_THREAD(name)`
  labels only the calling thread in the profiler. Both accept a valid NUL-terminated UTF-8
  string that may be temporary and need only live for the call. Callers supply at most 255 bytes
  excluding the terminator. No expectation of OS renaming from a marker.
- `OPAL_PROFILE_FRAME()` emits exactly one primary frame boundary per invocation. No automatic
  calls from Opal. Markers return no application result. In a disabled build no argument is
  evaluated and there is no runtime work. In an enabled build each expression argument is
  evaluated exactly once even without a viewer. Never put required program logic in a marker.
- With profiling enabled, named thread pools report the existing `<name> <zero-based index>`
  on the worker itself before its first task. Preserve current OS naming and best-effort
  behavior. Skip a formatted label over 255 bytes. Missing or failed profiler labels must never
  fail pool creation. The descriptor's name is borrowed only during creation. Do not keep its pointer in a worker.
  Existing scheduling, completion, close and exception-free library behavior stay intact.

### Builds and compatibility

- Builder selects `-Dprofiler=none|tracy` or `-Dopal::profiler=tracy` as a dependency.
  CMake selects `-DOPAL_PROFILER=none|tracy`. Both default to `none`. Reject unknown
  selections clearly. Support Tracy on Windows, Linux and macOS desktop. Reject an explicit
  Tracy request on web and Android at configuration with a clear diagnostic. Keep default
  platforms and default CMake installation behavior intact.
- Expose `OPAL_PROFILING` and `OPAL_PROFILER_TRACY` to Opal and consumers only in Tracy
  mode. Forward the required includes, compile definitions and link dependencies transitively.
  A consumer includes only the Opal header. Choosing `none` remains effective even if another
  dependency defines `TRACY_ENABLE`.
- Use Facet's current Tracy v0.11.1 pin, archive
  `https://github.com/wolfpld/tracy/archive/refs/tags/v0.11.1.tar.gz`, SHA-256
  `2c11ca816f2b756be2730f86b0092920419f3dabc7a7173829ffd897d91888a1`.
  Use the shared Builder package name `tracy` and module `TracyClient`. Compile one on-demand
  client per final process with `TRACY_ENABLE` and `TRACY_ON_DEMAND`. Share one target
  between consumers. A disabled Opal build must not fetch Tracy or add a Tracy dependency.
- For this milestone, support the enabled CMake build tree only. Refuse installation of a
  Tracy-enabled Opal package with an actionable message before writing package files, like
  the existing hardening guard. Keep default unprofiled installs consumable without Tracy.
  Explain this limitation, the options, name lifetimes, plot precision and capture procedure
  in durable documentation.

### Acceptance criteria and case matrix

Use the repository's Catch2 conventions, tag `[Profile]` and include AC numbers in names or tags.
Tests run without a viewer unless explicitly marked capture. Keep Catch2 assertions on the main
thread. Build checks inspect real artifacts. Do not replace the Tracy client with a production
test hook. A disconnected smoke run alone cannot prove what arrived in a capture.

| ID | Case and setup | Action and required observation |
| --- | --- | --- |
| AC-1 | Default and explicit off, clean build | Build a consumer of the header with both build systems. All macros compile, both Opal flags are absent and there is no Tracy download, include requirement or link input. Also compile an isolated disabled consumer defining only `TRACY_ENABLE`. |
| AC-2 | Disabled side effects | Pass incrementing helpers to counter value, message and thread. Exercise all six markers, repeated scopes and an early return. No helper runs and the caller's result is unchanged. |
| AC-3 | Enabled consumer and no viewer | Build and link two translation units using only the Opal target. Both see the enabled flags. Check one client in the build graph. Run the AC-2 helpers with no viewer. Each supplied expression runs once per call, the caller completes normally and exits without a connection. |
| AC-4 | Nested and repeated zones | Use a function marker, two separate scope declarations in one block and nested blocks. Return early once, then call again. Verify both code paths execute. Inspect the capture for named, balanced zones and a correctly nested second call. |
| AC-5 | Numeric plots and temporary text | Exercise i32, u32, i64, u64, f32 and f64 including zero, a negative, a fraction and the largest u64. Reuse a mutable message buffer after each call. Check evaluation counts. Inspect the capture for the ordered values, positive large sample and original distinct messages. |
| AC-6 | Named and unnamed workers | With one worker named `Loader`, release the descriptor's backing storage after creation. Run two tasks, wait and close. Repeat with an unnamed pool. Verify task results on the main thread. In capture verify `Loader 0` before its first task, a separate explicitly named thread and an unchanged main-thread label. |
| AC-7 | Host frame ownership | In a capture exercise three explicit frame calls with multiple zones, worker tasks and messages between them. Within the marked interval verify exactly three boundaries and none from Opal's internal work. |
| AC-8 | Build options and packaging | Reject invalid options and explicitly unsupported Tracy targets during configuration when their toolchains are available. Install unprofiled CMake with hardening off and build a minimal consumer. Check a profiled install fails before writing a package. Reconfigure back to none and check the consumer again. |
| AC-9 | Regression | Run the existing suite and focused cases in both modes. Build the library with exceptions disabled. Check no new failures against the existing baseline, including thread pool teardown and allocation-failure coverage. |

For AC-4 through AC-7 supply a repeatable, opt-in capture scenario in the tests, separate from the
ordinary headless run. Start a compatible Tracy viewer or capture client, connect to the enabled
test process before the measured interval and delimit it with unique start/end messages. Record
the observed zone hierarchy, values, worker names and frame count. Bound any wait for connection.
If the tool is unavailable, report the capture checks as pending. No timing thresholds or sleeps
as correctness assertions.

### Plan and verification

1. Establish baseline on the starting revision. The test worker owns test files, any isolated
   consumer fixtures and only the test registration lines of `CMakeLists.txt`. Builder scans
   `test/` automatically. Keep standalone consumers with their own main outside that scan.
   No stubs. A missing new header is an expected pre-implementation failure.
2. After test approval, the implementation worker owns `builder.json`, `opal.rules.cpp`, any
   conditional Tracy rules, production sections of `CMakeLists.txt` and `include/opal/profile.h`.
   Keep test registration intact. Check disabled builds first, then the enabled client and
   propagation to consumers. Pay special attention to precompiled headers, macro name collisions,
   dependency duplication, and the CMake export set.
3. Integrate worker labels in `src/thread-pool.cpp` with safe ownership across startup. Extend
   public docs in `docs/profiling.md` and link them from `README.md`. Preserve the pre-existing
   uncommitted `ROADMAP.md` edit. Keep workers within Opal.
4. The main reviewer checks the complete diff, agreed test contents and each AC independently.
   Run the following from the Opal root. Use fresh CMake build and install directories. For CMake
   repeat with `tracy` in place of `none`. Use the built Catch2 executable with `"[Profile]"`
   for focused checks. Record unavailable platforms explicitly. Use the project's WSL GCC and Clang sanitizer
   builds for the worker lifetime changes where available.

```powershell
builder build
builder test --exceptions
builder build -Dprofiler=tracy
builder test --exceptions -Dprofiler=tracy
cmake -S . -B build/profile-none -DOPAL_HARDENING=OFF -DOPAL_PROFILER=none
cmake --build build/profile-none --config Debug
ctest --test-dir build/profile-none -C Debug --output-on-failure
cmake --install build/profile-none --config Debug --prefix build/profile-none-install
```

## Review log

- 2026-12-18. Approval 1 received for revision 1, the plan, case matrix and worker settings.
  Test writer gpt-6.2-sol high. Implementation writer gpt-6.3-astra high after Approval 2.
  Approved SHA-256 of UTF-8 with LF endings up to the review log heading, excluding the heading itself,
  `C69FC8A431A072D0B428CDBA81F0D4A4A99168099F5F6F5FEEEE011DB233B0D9`.
- Branch `codex/cpu-profiling` from local `main` at `e3564c3f83c44d8c6d6239b7a6d3467417c0fa85`,
  six commits ahead of origin/main. Initially only `ROADMAP.md` had an unstaged change.
  Its SHA-256 was `2E855ABF936EBCB7CFF88C6FB79478BEFCB4B9AC8EE7B1885F01370567F51593`.
  No staged or untracked files at the start.
- Snapshot the content before this log at approval. Track test file hashes and the CMake
  registration fragment separately from production build changes after test approval.
- Baseline on Windows MSVC passed before the test writer started. Builder built the library
  without exceptions. Builder with exceptions and a clean CMake Debug build with CTest each
  passed 1,338 existing cases.
- Test review. Builder attributed a nested consumer to Opal, leaving no consumer target.
  The test writer moved staging outside the checkout. Independent review confirmed the
  profile_consumer target and both translation units. Both root test builds and isolated
  consumers reached the expected missing opal/profile.h error. No new test ran yet.
- Tests submitted for Approval 2. The review copy includes test/profile-test.cpp, test-fixtures/profile/
  and the CMake test registration. Runtime results, packaging and trace checks remain open.
- Approval 2 received. The implementation worker may start. Approved test snapshot follows.
  SHA-256 of each file and literal registration line, with aggregate SHA-256
  `8605E4A50A6867AF9100135298FFE27737F2BFE374402C607D438815AC9F5D07`.

~~~
test/profile-test.cpp 8CBA4CA41E4F5D7F2622825F6F9B1BD8B9BBA24758D50730AA9C04CA896F97F7
test-fixtures/profile/builder.json.in F33C42A9F4082C7809AAF957584436F16173A600D4E63A2AE632AB78C13EC122
test-fixtures/profile/CMakeLists.txt 16F5D65BC1DBFF2BBF374934072FA95BD71459B95287CB8FD179C12E2DD1BA76
test-fixtures/profile/expect-profile-mode.h 68C77B043F6E7DCE731D51D4D794E83A33925BFD8B3A5ABB83303C81E0D8B793
test-fixtures/profile/main.cpp 910A8845E6E937151C81F210BC555DDF08BCFF5D626DB2B1557C99EFDCEE671D
test-fixtures/profile/prepare-builder.cmake EBE4D7FAC1F26BC11198166D7BB60AAE772DE82D284F7F12FBC4EE9D24D77E9B
test-fixtures/profile/profile-consumer.rules.cpp.in 13F266F3EFD6C4DFD900DF4133A2E92EE7534FA838F1F74128F7EE350C9B2D38
test-fixtures/profile/README.md 96C809675DB3BAF98105A247C874D24C0B0C8E4509F544761BBC49BC6D8A9257
test-fixtures/profile/second.cpp 0DCAA89200C3251CDC190411BC56332A6E13E830A964762EC217E9AA60D3C395
CMakeLists.txt             test/profile-test.cpp
~~~

- 2026-12-18. Implementation review and verification. The implementation worker's review builds stopped while
  `CMakeLists.txt`, `src/thread-pool.cpp` and `docs/profiling.md` were still changing, so every check was run
  again on the final tree.
  - Windows MSVC, builder: the library without exceptions in both modes, and 1,341 cases with exceptions in both
    modes (the 1,338 baseline plus three headless `[Profile]` cases). Tracy mode compiles `TracyClient.cpp` once,
    and every library source gets both Opal flags and both Tracy flags. `-Dprofiler=invalid` is rejected. The web
    and Android Tracy builds fail with the profiling diagnostic, and both control builds with `none` succeed.
  - Windows MSVC, CMake: CTest and the focused run pass in both modes. Without a viewer, the capture case skips
    and the process exits normally. The Tracy install fails before writing to the prefix. The unprofiled install
    has no Tracy reference and its consumer passes.
  - Builder and CMake consumers (AC-1, AC-3): default and `none` have no Tracy compile, include or link input, and
    no download into a fresh `BUILDER_CACHE_DIR`. Tracy mode has one client compile and one client archive in the
    consumer link, with all four flags on both translation units. The foreign `TRACY_ENABLE` consumer passes, and
    reconfiguring an enabled consumer to `none` drops every Tracy input.
  - WSL GCC 13.3 and Clang 20.1 with ASan and UBSan, in both modes: 1,341 cases pass. One locale case skips in
    both modes because the environment lacks the locale. Clang TSan in Tracy mode passes the full suite with no
    reports. Both modes build with `-fno-exceptions` on GCC, the Tracy client included. No web toolchain is
    installed in WSL, so the CMake web rejection is unchecked.
  - AC-4 to AC-7 capture observations are pending, because no Tracy v0.11.1 viewer or capture client is installed.
- Review fixes after that run, built and tested again with builder (MSVC, both modes), CMake (MSVC, both modes) and
  WSL GCC and Clang with ASan and UBSan (both modes):
  - A disabled marker discarded its arguments, so a variable that only a marker reads was unused under `/W4 /WX`
    or `-Wextra -Werror`, and a wrong argument type compiled until the first Tracy build. Disabled markers now
    put their arguments in an `if constexpr (false)` branch. The arguments are still never evaluated and cost
    nothing at runtime, but they count as used and are type-checked. A `sizeof` operand would warn under Clang's
    `-Wunevaluated-expression` for the incrementing helpers of AC-2. A counter value is checked by a call to a
    declaration constrained on conversion to `double`, since GCC's `-Wuseless-cast` reports a cast of a value that
    is already `double`. Checked with MSVC `/W4 /WX`, and with GCC and Clang `-Wall -Wextra -Wpedantic
    -Wconversion -Wsign-conversion -Wdouble-promotion -Werror` (GCC also `-Wuseless-cast`), including an `if`
    without braces. A message, a thread label or a counter value of a type the enabled build rejects fails to
    compile in both modes.
  - `Impl::ProfileThread` writes Tracy's thread name list directly. Tracy 0.11.1's `SetThreadName` would also
    rename the OS thread, racing the pool's own `SetThreadName`, and on Windows it converts UTF-8 through the
    system locale. Because the list is internal to Tracy, `src/thread-pool.cpp` now has a `static_assert` that
    the client is v0.11.1. CMake now requires the parent's `Tracy::TracyClient` to have version 0.11.1, which
    rejects an installed Tracy package (it has no `VERSION` and does not ship `TracyVersion.hpp`). It also
    rejects `TRACY_MANUAL_LIFETIME`, under which a named pool created before `StartupProfiler` would dereference
    null. Checked with a parent project that fetches Tracy itself: accepted normally, rejected with manual lifetime.
  - The web and Android rejection now also names `-Dopal::profiler=none` for a dependent package.
  - `docs/profiling.md` recommends `add_subdirectory(opal EXCLUDE_FROM_ALL)`, because otherwise Opal's install
    refusal stops the parent's own install.
  - The checklist in `test-fixtures/profile/README.md` expected the capture delimiters on a lane named
    `Profile Main`. Tracy 0.11.1 always shows the main lane as `Main thread`, so the line now says that. This
    changes a file of the approved test snapshot: its SHA-256 is now
    `FCBAB6C39CAB70CD7AC66E0433A4774C9D3DB9B071903A06858BEDEC0188D52F`. `test/profile-test.cpp` is unchanged.
  - Implementation comments were removed from `profile.h`, `thread-pool.cpp`, `CMakeLists.txt` and
    `tracy.rules.cpp`.
- 2026-12-22. Opal's CMake build was removed, so what this spec says of CMake no longer applies. The consumer fixture is now a
  builder package, which `python test-fixtures/check.py profile` stages and runs with the same cases.
