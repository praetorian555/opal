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

## AC-2 and AC-9 headless checks

Run `builder build` and `builder build -Dprofiler=tracy` for the library without exceptions.
Run `builder test --exceptions` in both modes for the full suite, including the existing pool
teardown and allocation failure cases. Repeat with `'--filter=[Profile]~[.]'` for focused
headless checks. With CMake, configure separate trees for `none` and `tracy`, build the tests
and run `ctest --test-dir <build-dir> -C Debug --output-on-failure` in each.
