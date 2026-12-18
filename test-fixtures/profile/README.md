# CPU profiling checks

Run from the Opal checkout root. Use fresh build and install directories for the initial pass.

## AC-1 and AC-3 consumer builds

The same two source files build with both build systems. They include `opal/profile.h`, check
the expected defines in both translation units, and check marker argument counts and normal
return values at runtime. Run these cases with the viewer disconnected.

```powershell
$profileFixture = Join-Path $env:TEMP ('opal-profile-consumer-' + [guid]::NewGuid())
cmake "-DFIXTURE_DIR=$profileFixture" -P test-fixtures/profile/prepare-builder.cmake
builder run "--root=$profileFixture" "--build-dir=$PWD/build/profile-builder-default" profile_consumer
builder run "--root=$profileFixture" "--build-dir=$PWD/build/profile-builder-none" -Dopal::profiler=none profile_consumer
builder run "--root=$profileFixture" "--build-dir=$PWD/build/profile-builder-enabled" -Dopal::profiler=tracy -Dexpect-tracy=true profile_consumer

cmake -S test-fixtures/profile -B build/profile-consumer-default -DOPAL_HARDENING=OFF
cmake -S test-fixtures/profile -B build/profile-consumer-none -DOPAL_HARDENING=OFF -DOPAL_PROFILER=none
cmake -S test-fixtures/profile -B build/profile-consumer-enabled -DOPAL_HARDENING=OFF -DOPAL_PROFILER=tracy -DOPAL_TEST_EXPECT_TRACY=ON
foreach ($mode in 'default', 'none', 'enabled') {
    cmake --build "build/profile-consumer-$mode" --config Debug
    ctest --test-dir "build/profile-consumer-$mode" -C Debug --output-on-failure
}
```

Builder stages the fixture outside the checkout for independent package discovery.
`profile_foreign_tracy` compiles with the Opal include directory and a foreign `TRACY_ENABLE`
definition. Its link needs neither library.

Inspect Builder's `compile_commands.json` and `build.ninja`. With CMake and Ninja, add
`-DCMAKE_EXPORT_COMPILE_COMMANDS=ON` and inspect the same files. With Visual Studio, inspect
the generated `.vcxproj` files and the executable's `link.command.1.tlog`.

- In default and `none`, check that the graphs contain no Tracy client compile action, Tracy
  include path or client link input. Check a fresh CMake build tree for Tracy fetch files.
  Run the unprofiled Builder checks with `BUILDER_CACHE_DIR` pointing to a fresh temporary
  cache to check that no Tracy package is downloaded. Restore the cache setting afterwards.
- In Tracy mode, count one `TracyClient.cpp` compile action and one client archive or object
  in the consumer link inputs per configuration. Check both Opal flags and the `TRACY_ENABLE`
  and `TRACY_ON_DEMAND` flags on the consumer compilation commands.

## AC-8 configuration and packaging

`builder build -Dprofiler=invalid` and
`cmake -S . -B build/profile-invalid -DOPAL_PROFILER=invalid` should reject the invalid value
during configuration. With working web and Android toolchains, expect a profiling diagnostic
from `builder build --platform=web -Dprofiler=tracy` and the analogous `--platform=android`
command. Repeat the configure check with CMake using the Emscripten and Android NDK toolchain
files. For Android, use `-DANDROID_ABI=arm64-v8a -DANDROID_PLATFORM=android-29`. A failure
to select or start the compiler does not exercise the profiling check.

```powershell
cmake -S . -B build/profile-install-check -DOPAL_HARDENING=OFF -DOPAL_BUILD_TESTS=OFF -DOPAL_PROFILER=tracy
cmake --build build/profile-install-check --config Debug
cmake --install build/profile-install-check --config Debug --prefix build/profile-refused
if ($LASTEXITCODE -eq 0) { throw 'The Tracy-enabled install unexpectedly succeeded.' }
if (Get-ChildItem build/profile-refused -Recurse -File -ErrorAction SilentlyContinue) { throw 'The rejected install wrote files.' }

cmake -S . -B build/profile-install-check -DOPAL_HARDENING=OFF -DOPAL_BUILD_TESTS=OFF -DOPAL_PROFILER=none
cmake --build build/profile-install-check --config Debug
cmake --install build/profile-install-check --config Debug --prefix build/profile-install
cmake -S test-fixtures/profile -B build/profile-installed-consumer -DOPAL_TEST_USE_INSTALLED_OPAL=ON -DCMAKE_PREFIX_PATH="$PWD/build/profile-install"
cmake --build build/profile-installed-consumer --config Debug
ctest --test-dir build/profile-installed-consumer -C Debug --output-on-failure
```

Check that the rejected install tells the caller to reconfigure without Tracy. Also
reconfigure `build/profile-consumer-enabled` with `-DOPAL_PROFILER=none` and
`-DOPAL_TEST_EXPECT_TRACY=OFF`. Rebuild and rerun CTest there. Inspect the new compile and link
inputs for Tracy references. Earlier downloads can remain in `_deps`.

## AC-4 through AC-7 capture

Open a Tracy v0.11.1 viewer before running the enabled test. This example uses the Windows
Visual Studio generator.

```powershell
cmake -S . -B build/profile-suite-enabled -DOPAL_HARDENING=OFF -DOPAL_PROFILER=tracy
cmake --build build/profile-suite-enabled --config Debug
$env:OPAL_TEST_PROFILE_CAPTURE = '1'
try {
    & ./build/profile-suite-enabled/Debug/opal_test.exe '[.ProfileCapture]'
} finally {
    Remove-Item Env:OPAL_TEST_PROFILE_CAPTURE
}
```

Connect to `127.0.0.1:8086` within the test's 30-second connection window. Find the interval
between `Opal profile capture begin` and `Opal profile capture end` in Messages.

| Case | Record from the trace |
| --- | --- |
| AC-4 | Two balanced `MarkedFunction` zones. Within each, `Profile outer` encloses `Profile peer`, which encloses `Profile nested`. The second call has `Profile after nested` as a sibling of `Profile nested`. |
| AC-5 | `Profile numeric` samples in order `-7`, `0`, `-9000000000`, about `1.8446744073709552e19`, `1.25`, `-2.5`. The mutable messages should be `Profile mutable A` and `Profile mutable B` in order. |
| AC-6 | `Profile first task` and `Profile second task` appear on `Loader 0` and again on a separate unnamed worker. `Profile extra thread work` belongs to `Profile Extra`. Both delimiters belong to the main lane, which Tracy shows as `Main thread` whatever label it is given. |
| AC-7 | Exactly three primary frame boundaries inside the interval. Named and unnamed pool tasks run between the boundaries, with no additional boundaries. |

Tracy displays the thread name as lane metadata. Also inspect the worker entry code for
registration before the first task. If a compatible viewer or capture client is unavailable,
record the trace observations as pending.

## T-1 consumer checks for following work across threads

Both translation units also use `OPAL_PROFILE_SCOPE_ID`, `OPAL_PROFILE_RUN` and `OPAL_PROFILE_MESSAGE_ID`, each through
parameters that only that marker reads, and check at runtime that each argument was evaluated once with Tracy and never
without it. Without Tracy, the CMake fixture builds `profile_consumer` and `profile_foreign_tracy` with `/W4 /WX` on MSVC
and `-Wall -Wextra -Werror` on GCC and Clang, so a disabled marker that drops an argument fails the build with an
unused-parameter warning.

`second.cpp` also holds one marker use with an argument of the wrong type for each value of `OPAL_TEST_WRONG_ARGUMENT`, in a
block of its own, and compiles none of them when the macro is undefined. Five CTest tests each build `second.cpp` as an
object library excluded from the default build, with one of those values and without the warning flags, so that only a
compile error fails the build. Each passes only when that build fails:

| Test | Wrong argument |
| --- | --- |
| `profile_rejects_wrong_scope_name` | `OPAL_PROFILE_SCOPE_ID` name given a `u64` |
| `profile_rejects_wrong_scope_id` | `OPAL_PROFILE_SCOPE_ID` id given a `const char*` |
| `profile_rejects_wrong_run_id` | `OPAL_PROFILE_RUN` id given a `const char*` |
| `profile_rejects_wrong_message_text` | `OPAL_PROFILE_MESSAGE_ID` text given a `u64` |
| `profile_rejects_wrong_message_id` | `OPAL_PROFILE_MESSAGE_ID` id given a `const char*` |

They run in every mode, Tracy included, from the CTest commands of the AC-1 and AC-3 section. `profile_consumer` builds the
same file without the macro, so a failure there means the file itself does not build, and then the five tests prove
nothing. For GCC and Clang, configure and test the same fixture from WSL, for example:

```bash
wsl.exe -d Ubuntu-24.04 -e bash -lc 'cd /mnt/v/Dev/opal &&
  cmake -S test-fixtures/profile -B build/profile-consumer-wsl-gcc -DOPAL_HARDENING=OFF -DOPAL_PROFILER=none &&
  cmake --build build/profile-consumer-wsl-gcc -j "$(nproc)" &&
  ctest --test-dir build/profile-consumer-wsl-gcc --output-on-failure'
```

Repeat with `-DCMAKE_CXX_COMPILER=/bin/clang++-20` and a separate build directory for Clang.

## T-4 through T-10 capture

The scenario is the hidden test case `Capture Opal work across threads` in `test/profile-threads-test.cpp`. Open a Tracy
v0.11.1 viewer before running the enabled test.

```powershell
cmake -S . -B build/profile-threads-enabled -DOPAL_HARDENING=OFF -DOPAL_PROFILER=tracy
cmake --build build/profile-threads-enabled --config Debug
$env:OPAL_TEST_PROFILE_CAPTURE = '1'
try {
    & ./build/profile-threads-enabled/Debug/opal_test.exe 'Capture Opal work across threads'
} finally {
    Remove-Item Env:OPAL_TEST_PROFILE_CAPTURE
}
```

Name the test case rather than `[.ProfileCapture]`, which also runs the milestone 1 scenario in the same process. Its zones,
messages and frame boundaries would then share the capture with this scenario, and its pool named `Loader` would feed the
`Loader/` plots that T-10 records. Connect to `127.0.0.1:8086` within the test's 30-second connection window. The run lies between
`Opal profile threads capture begin` and `Opal profile threads capture end` in Messages. Each case starts at a message
`Opal profile threads T-<n>`, in the order T-10, T-4, T-5, T-6, T-7, T-8, T-9, and ends at the next one. Below, `#<a>` and
the like stand for an ID read from the trace. To list zones by ID, use Find Zone with the zone's name and group the results
by user text. Workers are named `<pool> 0`, and a pool without a name has an unnamed worker lane.

| Case | Record from the trace |
| --- | --- |
| T-4 | Pool `Saturated`, one worker `Saturated 0`, channel capacity 2. One `Opal post` on `Main thread` for the task holding the gate, then six on the `Profile poster` lane. Record the duration of each of the six: the first two return at once, and the later ones, made while the channel is full, last longer. Record the maximum of `Saturated/Queued`, which should reach 2, the maximum of `Saturated/Running`, which should stay at 1, and the `Saturated/Queue wait us` samples in order, which rise for the jobs that waited behind the gate. For each of the seven IDs, Find Zone shows exactly one `Opal post` and exactly one `Opal run`, and every `Opal run` is on `Saturated 0`. |
| T-5 | Exactly two refusal messages, both on `Main thread`: `Opal refused #<a> ChannelClosed` for the work posted to the closed pool and `Opal refused #<b> ChannelClosed` for the continuation posted to the closed `TaskQueue`. Each lies inside an `Opal post` zone with the same ID on `Main thread`. After the first, one `Opal run #<a>` on `Main thread`. No `Opal run #<b>` anywhere. The two posts of an empty pointer, one to the open pool and one to the open queue, record nothing. |
| T-6 | Three `Opal post` zones on `Main thread`, `#<a>`, `#<b>` and `#<c>`, then, when the queue is destroyed, three `Opal abandon` zones on `Main thread` with the same three IDs. Find Zone `Opal run` has no group for any of them. |
| T-7 | Pool `Shutdown`, one worker `Shutdown 0`. Collect the ID of every `Opal post` in the section that has no refusal message: the parent, four queued jobs and the accepted probes on `Main thread`, and eight children on `Shutdown 0`, each inside the parent's `Opal run`. Record how many probes were accepted. Each collected ID has exactly one `Opal run`, on `Shutdown 0`. Record each `Opal refused #<id> ChannelClosed` message, from the first probe made once the pool was closing and from one more submission after the close, and check that none of those IDs has an `Opal run`. `Shutdown/Queued` ends at 0. |
| T-8 | On `Main thread`, the zone `Profile parent scope` holds one `Opal post #<a>`. Compare its end with the start of `Opal run #<a>` on the worker: the scope ends first. The `Opal run` of the task holding the gate, on the same worker, starts before the scope and ends after it. Record whether Tracy reports any unbalanced zone in the whole capture. |
| T-9 | Find Zone `Opal post`, then `Opal run`, then `Profile install`, each grouped by user text, shows a group for the same `#<a>`, with `Opal post` and `Profile install` on `Main thread` and `Opal run` on the worker. Filtering Messages by `#<a>` finds `Profile installed #<a>`. Record whether a single Find Zone search can cover zones of different names, and how. |
| T-10 | Plots `Loader/Queued`, `Loader/Running` and `Loader/Queue wait us` exist, fed by two pools named `Loader` in turn, both with the worker `Loader 0`. No plot belongs to the unnamed pool or to the pool named with 300 `L` characters. The pools named `Loader` are gone by the message `Profile Loader destroyed`, and the capture runs on through T-4 to T-9: record that the three `Loader/` names still display correctly in the plot list and on the timeline to the end. Also record the three `Saturated/` plots from T-4 and the three `Shutdown/` plots from T-7. |

If a compatible viewer or capture client is unavailable, record the T-4 to T-10 trace observations as pending.

## T-11 regression

Everything under AC-9 applies to milestone 2 as well, in both modes: `builder test --exceptions` and
`builder test --exceptions -Dprofiler=tracy` for the full suite, `'--filter=[Profile]~[.]'` for the focused cases of both
`test/profile-test.cpp` and `test/profile-threads-test.cpp`, the CMake trees with CTest, and the library built without
exceptions in both modes. Add the WSL GCC and Clang ASan and UBSan builds in both modes, the Clang TSan build with
`-DOPAL_PROFILER=tracy`, and the fixture runs of the AC-1, AC-3 and T-1 sections. The executor, future, thread pool, task
queue and allocation-failure tests have no new failures.

## AC-2 and AC-9 headless checks

Run `builder build` and `builder build -Dprofiler=tracy` for the library without exceptions.
Run `builder test --exceptions` in both modes for the full suite, including the existing pool
teardown and allocation failure cases. Repeat with `'--filter=[Profile]~[.]'` for focused
headless checks. With CMake, configure separate trees for `none` and `tracy`, build the tests
and run `ctest --test-dir <build-dir> -C Debug --output-on-failure` in each.
