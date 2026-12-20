# Shared library checks

The cases of `docs/specs/shared-library.md` that the test program cannot run itself. Run from the Opal checkout root
with fresh build directories. The `[Shared]` cases in `test/shared-library-test.cpp` run in every suite run; the
ones that need two modules run only in the shared suite, where `OPAL_TEST_SHARED` is defined and the library in
`helper/` is linked beside the test program.

## S-1 and S-3: the suite, static and shared

```powershell
builder test --exceptions
builder test --exceptions -Dshared=true
builder test --exceptions --config=Release -Dshared=true

cmake -S . -B build/shared-check-static -DOPAL_HARDENING=OFF
cmake --build build/shared-check-static --config Debug
ctest --test-dir build/shared-check-static -C Debug --output-on-failure

cmake -S . -B build/shared-check-shared -DOPAL_HARDENING=OFF -DOPAL_SHARED=ON
cmake --build build/shared-check-shared --config Debug
ctest --test-dir build/shared-check-shared -C Debug --output-on-failure
```

With `-Dshared=true` builder runs the suite as `OpalSharedTests`, linked against `opal_shared` and
`opal_test_shared_helper`, and `OpalTests` is off. Repeat the shared runs on Linux with GCC and Clang
(`--toolchain=gcc`, `--toolchain=clang`) to check hidden visibility.

## S-2: what the shared build produces

On Windows, check that `opal_shared.dll` and `opal_shared.lib` are in builder's `bin/` beside `OpalSharedTests.exe`,
and that the CMake build tree has `opal.dll` and its import library `opal.lib`. On Linux, `libopal_shared.so` and
`libopal.so`. Check with `dumpbin /dependents` or `ldd` that the test program loads the library rather than holding
its own copy.

## S-7: built the same way

```powershell
foreach ($mode in 'static', 'shared') {
    $shared = if ($mode -eq 'shared') { 'ON' } else { 'OFF' }
    cmake -S test-fixtures/shared -B "build/shared-fixture-$mode" -DOPAL_HARDENING=OFF "-DOPAL_SHARED=$shared"
    cmake --build "build/shared-fixture-$mode" --config Debug
    ctest --test-dir "build/shared-fixture-$mode" -C Debug --output-on-failure
}
cmake -S test-fixtures/shared -B build/shared-fixture-tracy -DOPAL_HARDENING=OFF -DOPAL_PROFILER=tracy
cmake --build build/shared-fixture-tracy --config Debug
ctest --test-dir build/shared-fixture-tracy -C Debug --output-on-failure
```

- `shared_consumer` is the consumer built the same way as the library. It links and runs.
- `shared_rejects_release_consumer_of_debug_opal` builds a consumer with `NDEBUG` against a debug Opal, and passes
  only when that build fails. Run with `-C Debug`; the test belongs to that configuration only.
- With Tracy, `shared_links_profiling_consumer_of_profiling_opal` builds a consumer with Opal's profiling defines
  against a profiling Opal and must link, and `shared_rejects_unprofiled_consumer_of_profiling_opal` builds one
  without them and passes only when that build fails.
- A failing build passes those tests for any reason, so read the output of each with `--verbose`: the only error
  must be the unresolved settings symbol, and its name must name the setting that differs.

## S-8: refusals

Each must stop at configuration with a message that names the option to change.

```powershell
builder build --platform=web -Dshared=true
builder build -Dshared=true -Dprofiler=tracy
cmake -S . -B build/shared-check-tracy -DOPAL_SHARED=ON -DOPAL_PROFILER=tracy
```

Repeat the web case with CMake and the Emscripten toolchain file when it is installed.

## S-9: threads and exit under AddressSanitizer

```powershell
builder test --exceptions --sanitize=address -Dshared=true
```

The `[S-9]` case, the `SmallBlockAllocator` thread exit cases and the thread pool cases run in it. The program must
exit with code 0 and AddressSanitizer must report nothing.

## S-10: install

```powershell
cmake -S . -B build/shared-install-check -DOPAL_HARDENING=OFF -DOPAL_BUILD_TESTS=OFF -DOPAL_SHARED=ON
cmake --build build/shared-install-check --config Debug
cmake --install build/shared-install-check --config Debug --prefix build/shared-install
cmake -S test-fixtures/shared -B build/shared-installed-consumer -DOPAL_TEST_USE_INSTALLED_OPAL=ON -DCMAKE_PREFIX_PATH="$PWD/build/shared-install"
cmake --build build/shared-installed-consumer --config Debug
ctest --test-dir build/shared-installed-consumer -C Debug --output-on-failure
```

Repeat with `-DOPAL_SHARED=OFF` and a fresh prefix to check that the installed static build still works.

## S-11: regression

Every existing CI job stays green. The implementation adds CI jobs that run `builder test --exceptions -Dshared=true`
on MSVC, GCC and Clang.
