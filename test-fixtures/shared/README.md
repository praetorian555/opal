# Shared library checks

The cases of `docs/specs/shared-library.md` that the test program cannot run itself. Run from the Opal checkout root. The
`[Shared]` cases in `test/shared-library-test.cpp` run in every suite run; the ones that need two modules run only in the shared
suite, where `OPAL_TEST_SHARED` is defined and the library in `helper/` is linked beside the test program.

## S-1 and S-3: the suite, static and shared

```powershell
builder test
builder test -Dshared=true
builder test --config=Release -Dshared=true
```

With `-Dshared=true` builder runs the suite as `OpalSharedTests`, linked against `opal_test_shared` and
`opal_test_shared_helper`, and `OpalTests` is off. `opal_test_shared` is the shared `Opal` built with exceptions, which the suite
throws through. Repeat the shared runs on Linux with GCC and Clang
(`--toolchain=gcc`, `--toolchain=clang`) to check hidden visibility.

## S-2: what the shared build produces

After `builder build -Dshared=true`, check on Windows that `Opal.dll` and `Opal.lib` are in builder's `bin/` beside
`OpalSharedTests.exe`. On Linux, `libOpal.so`. Check with `dumpbin /dependents` or `ldd` that the test program loads `opal_test_shared` rather than
holding its own copy.

## S-7: built the same way

```powershell
python test-fixtures/check.py shared
```

The script stages the consumer outside the checkout, since builder takes a package inside another one's directory for a part of
it, and runs each case. Other arguments, such as `--toolchain=gcc`, go to builder. `--verbose` prints what builder said.

- A consumer built the same way as Opal links and runs, with Opal linked statically, from a shared library of the consumer's own
  package (`-Dlibrary=true`), and with Tracy.
- One compiled with `NDEBUG` against a debug Opal does not link, statically or from the shared library, and the missing symbol
  is `opal_settings_release_unprofiled`.
- The same two consumers with `-Ddrop-unused=true`, which has the linker drop every section nothing refers to, as many release
  builds do. The check must survive that.
- One without the profiling defines against a profiling Opal does not link, and the missing symbol is
  `opal_settings_debug_unprofiled`.

- One that puts Opal in a shared library of its own with Tracy is refused at configuration.

A case that must fail passes only when builder fails with the expected message.

## S-8: refusals

Each must stop at configuration with a message that names the option to change.

```powershell
builder build --platform=web -Dshared=true
builder build -Dshared=true -Dprofiler=tracy
```

## S-9: threads and exit under AddressSanitizer

```powershell
builder test --sanitize=address -Dshared=true
```

The `[S-9]` case, the `SmallBlockAllocator` thread exit cases and the thread pool cases run in it. The program must
exit with code 0 and AddressSanitizer must report nothing.

## S-11: regression

Every CI job stays green, the ones that run `builder test -Dshared=true` on MSVC, GCC and Clang included.
