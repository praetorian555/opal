# Opal as a shared library

## Revision 2

### Goal and scope

A program split into several DLLs should hold one copy of Opal: one default allocator, one logger, one contract
violation handler. Today Opal is a static library, so every DLL that links it gets its own. This spec adds a shared
build beside the static one, which stays the default. It is the first milestone of
[the roadmap's shared library entry](../../ROADMAP.md).

```cpp
// engine.dll and game.exe both link opal.dll
Opal::SetDefaultAllocator(&arena);              // in game.exe
Opal::DynamicArray<Opal::i32> scratch;          // in engine.dll: uses the same arena
Opal::GetLogger().Info("Game", "loaded");       // one logger, one set of sinks
```

In scope: the export annotations, a shared build in builder 0.10.0, a check that a consumer was built the same way as
the library, the suite running against the shared library, and documentation. Windows with MSVC is
the main target. Linux with GCC and Clang and macOS build and test the same way.

Left for later: Android; unloading the
library; a stable ABI between Opal versions; a shared library target that a package depending on Opal can link by
name, which builder does not offer yet. The web has no shared libraries and refuses the option.

### Public contract

#### The export macro

- `OPAL_API` marks everything a consumer links: every class or struct that has a member defined in `src/`, every free
  function declared under `include/` and defined in `src/`, the `Impl::` functions that header templates call, the
  `extern` objects (`g_windows_1250_table`, `g_windows_1251_table`, `g_windows_1252_table`,
  `Impl::g_asymmetric_fence_ready`) and the explicit instantiation of `StringUtf8`. Templates and code defined in a
  header are not marked.
- Builder defines `OPAL_API` for each target, from `m.export_macro = "OPAL_API"`: the export attribute while the shared
  library itself is compiled, the import attribute for a consumer of it, and nothing in a static build.
  `opal/export.h` defines it as nothing where it is not already defined, for code that sees Opal's
  headers without depending on the module.
- A static build is unchanged: the same symbols, the same warnings, no new definitions for a consumer.
- `Impl::SetFileTransferPieceSize` in `src/file-transfer.h` is marked too. It is the one function the tests reach
  that no public header declares.

#### Building it

- The `Opal` module declares the export macro. A project puts the module in a `TargetKind::SharedLibrary`
  target of its own and links it with `t.shared_libraries`, since builder links only libraries of the same package.
  In Opal's own package `-Dshared=true` makes the `Opal` target such a library in place of the static one, and
  enables a test target that links `opal_test_shared`, the same library built with exceptions.
- On GCC and Clang, Opal is compiled with hidden visibility in both kinds of build, so a
  missing `OPAL_API` fails on Linux and macOS as it does on Windows.
- Refused at configuration, with a message that names the option to change: Opal in a shared library on the web.
- With Tracy, the client is compiled into the library that holds Opal and exported from it, so every module of the process
  records to one client. On Windows the library finishes the capture when the program returns from `main` or calls `exit`.

#### Built the same way

Most of Opal is templates and inline code compiled into the consumer, so the library and its consumers must agree
on what changes a layout or a contract: whether profiling is on, which changes the size of `Runnable` and
`ThreadPool`, and whether `OPAL_DEBUG` is defined, which decides what an inline `OPAL_ASSERT` does.

- The library exports one symbol whose name spells those settings, and every translation unit that includes an Opal
  header refers to it. A consumer built another way fails to link, and the unresolved name says which setting
  differs.
- The check applies to the static build as well.
- It is not an ABI promise. A change to any Opal header still means rebuilding every consumer.

#### One copy of the state

With the shared build, every module of a process that links it sees the same default allocator, logger, fatal log
handler, contract violation handler and report writer, and the last OS error of a thread. Setting one from any
module changes it for all.

#### Lifetime

- The library is loaded for the life of the process. Unloading it is not supported, and the documentation says so.
- A thread that used a `SmallBlockAllocator` and then exits gives its heaps back, as in a static build.
- A `ThreadPool` or `TaskQueue` is closed before `main` returns. One destroyed from a static destructor in another
  module is not supported, since its workers would be joined while the loader holds its lock.
- A program that uses the shared library exits with the code it returned, with no report from AddressSanitizer.

### Builds and compatibility

- Builder 0.10.0 or newer is needed for `m.export_macro`. CI moves to it. An older builder rejects the rules file,
  as 0.6.1 rejected the Tracy dependency.
- Both sides use the same compiler and the dynamic C runtime (`/MD`, `/MDd`), which builder
  already does.
- MSVC warns with C4251 for an exported class that holds a template member, and C4275 for one whose base is not
  exported. Both are silenced inside Opal's headers for the shared build only, since the check above already
  requires the consumer to be built with the same compiler and settings.
- Sanitizers apply to a shared build as to a static one.

### Acceptance criteria and case matrix

Tags are `[Shared]` plus the case, such as `[S-3]`. Cases that need two modules use a small helper library built
for the tests, which links the shared Opal and reports what it sees.

| ID | Case and setup | Action and required observation |
| --- | --- | --- |
| S-1 | Static build unchanged | The full suite passes in the default build. `OPAL_API` expands to nothing. The archive has the symbols it had. |
| S-2 | Shared build links | Builder with `-Dshared=true` produces the library, and on Windows its import library. |
| S-3 | Whole suite against the library | Every test file, with none left out, builds against the shared library and passes: MSVC Debug and Release, and GCC and Clang on Linux with hidden visibility. This is the check that nothing a consumer can call lacks `OPAL_API`. |
| S-4 | One copy of the state | The test program and the helper library both link the shared Opal. Set the default allocator, the logger and the contract violation handler in one and read them in the other, in both directions: each sees the other's value. A container built in the helper allocates from an allocator the program installed. |
| S-5 | Memory across the boundary | A `DynamicArray`, a `StringUtf8` past its inline capacity and a `SharedPtr` made in the helper are grown, moved and destroyed in the program, and the reverse. A counting allocator shows every block freed, and AddressSanitizer reports nothing. |
| S-6 | Contract violation through the library | `REQUIRE_CONTRACT_VIOLATION` on a check inside the shared library passes: the handler the test installs throws through the library's frames. |
| S-7 | Built the same way | A consumer compiled with profiling off against a library built with profiling on, and one compiled with `NDEBUG` against a debug library, each fail to link. The unresolved symbol names the setting. The matching consumer links. Checked for the shared and the static build, and with a linker told to drop unused sections. |
| S-8 | Refusals | Opal in a shared library on the web stops at configuration with a message naming the option. |
| S-9 | Threads and exit | In the shared suite, a thread that allocated from a `SmallBlockAllocator` exits and its memory is given back. A program with a named pool closes it and returns from `main` with its exit code, under AddressSanitizer on MSVC. |
| S-10 | Install | Withdrawn in revision 2 with the CMake build, which was what installed Opal. |
| S-11 | Regression | The default static suite on every CI job stays green. New CI jobs: shared on MSVC, GCC and Clang. |
| S-12 | One Tracy client | With `-Dprofiler=tracy`, the program and a second library reach the same client, current profile ID and pool plots, and a capture holds the zones, plots and messages of both. It ends with Tracy's termination notice, the last message included. |

### Plan and verification

1. Tests first, for approval: the helper library, the `[Shared]` cases, the builder targets that build the suite
   against the shared library, and the mismatch fixtures for S-7. Before the implementation the shared
   targets fail to configure or link, which is the expected failure. In builder a module that is a root of a target
   cannot also be inside a library the target links, so the shared test target needs a module of its own that
   carries the same test sources and depends on `Opal`. Confirm that shape against builder 0.10.0 first.
2. Implementation: `OPAL_API` in `export.h` and across the headers, the builder export macro and targets, hidden
   visibility, the settings symbol, and the refusals. Start with MSVC, where a
   missing annotation is an unresolved symbol, then Linux.
3. Documentation: `docs/design-guide.md`, the README, `CLAUDE.md`, which says there is no shared build, and the
   roadmap entry.
4. Verification: S-1 to S-11 on MSVC, and on GCC and Clang under WSL, then CI.

### Decisions for approval

1. **Classes are exported whole.** `class OPAL_API Logger` exports every member, and C4251 and C4275 are silenced
   for the shared build. The other way is to mark each member function, which needs no silenced warning but touches
   every declaration of about 26 classes and is easy to get wrong when a member is added. Recommended: whole
   classes.
2. **Hidden visibility on GCC and Clang, in the static build too.** It makes a missing annotation fail on Linux and
   not only on Windows. The cost is that a project which today links static Opal into its own `.so` and expects
   Opal's symbols to be exported from it would lose them. Recommended: hidden.
3. **The whole suite runs against the shared library,** with `Impl::SetFileTransferPieceSize` exported for it. The
   other way is a small hand-written consumer, which is quicker to build and checks only what it happens to call.
   Recommended: the whole suite, in its own CI jobs.
4. **The settings check also covers the static build,** and it covers debug against release as well as profiling.
   A consumer that mixes a release build of its own code with a debug Opal would stop linking. Recommended: both,
   since such a mix already disagrees about what an inline assert does.
5. **Tracy with the shared build is refused for now.** Making it work means compiling the Tracy client into the
   Opal library and exporting it from there, which is a milestone of its own. Recommended: refuse. Done on 2026-12-23; see the
   review log.
6. **There is no CMake build.** Revision 1 had a shared build in CMake with its install. Builder no longer builds itself
   with CMake, so nothing needs Opal's CMake build, and it was removed on 2026-12-22, static library included.

## Review log

- 2026-12-20. Revision 1 drafted from the code and builder 0.10.0's design notes. Nothing was built.
- 2026-12-20. Approval 1 received for revision 1 as written, with the six recommended decisions: whole classes
  exported, hidden visibility on GCC and Clang, the whole suite against the shared library, the settings check for
  both builds and for debug against release, Tracy refused with the shared build, and install included. The goal,
  one copy of Opal's state across the modules of a process, was the author's assumption and was approved with it.
  Approved SHA-256 of UTF-8 with LF endings up to the review log heading, excluding the heading itself,
  `F46821CDA46A99B269CC0467AF9F90640C3A07AFFCBE224F46B020D7CD75039B`.
- 2026-12-20. Step 1, written by hand.
  - A scratch project confirmed the builder shape first. Builder refuses two modules claiming one test file, so with
    `-Dshared=true` the `Opal` module gives up its test sources, `OpalTests` is off, and a module of its own,
    `OpalSharedSuite`, carries the suite into `OpalSharedTests`. That target links a helper library,
    `opal_test_shared_helper`, which links `opal_shared`. In the scratch project the test program and the helper library
    saw the same state through one DLL. Builder 0.9.0 still loads the rules file and builds the default library, since
    the shared targets are off by default.
  - `test/shared-library-test.cpp` has S-1 (static build only), S-4, S-5 and S-6 (shared suite only, through the helper
    in `test-fixtures/shared/helper/`) and S-9 (both). Each two-module case restores both copies of what it changes, so
    a failure does not leave the helper's copy pointing at a destroyed object. `test-fixtures/shared/` holds the
    consumer for S-7 and S-10 and the checklist for S-2, S-3 and S-7 to S-11. S-7 is checked with CMake only.
  - Expected failures before the implementation, as observed on MSVC:
    - `builder test --exceptions`: 1,357 cases pass, and S-1 fails with `OPAL_API is not defined`.
    - `-Dshared=true`: configuration stops at `unknown shared library 'opal_shared'`.
    - CMake with `-DOPAL_SHARED=ON`: it builds, and the helper DLL links its own static Opal. S-9 passes. All seven
      two-module cases fail, each because the helper sees a different allocator, logger, handler or OS error, or
      allocates from its own default, and S-6 stops at its first `REQUIRE` before any violation would abort.
    - The fixture, static Debug and with Tracy: the matching consumers build and pass. Both mismatch checks fail,
      because the mismatched consumers still link.
  - GCC 13 with the static CMake build: no warnings, and only S-1 fails. Clang with `-DOPAL_SHARED=ON` fails to link
    the helper `.so`, because the static `libopal.a` is not built position-independent. That is also expected before
    the implementation makes Opal itself the shared library.
  - Not run: Linux with builder 0.10.0, macOS, the web and Android refusals, install.
- Tests submitted for Approval 2. SHA-256 of each file with LF endings, and of the registration patch: the diff
  against `3bc1fe2` of the three build files, with LF endings. The aggregate is the SHA-256 of this listing with LF
  endings and a final newline: `EEFC685AFC4F168E5205A3FBBB3D07539C512945ABAC5930F80A4BCF3C237908`.

~~~
test/shared-library-test.cpp 2F517E7ACB8BD312600BDDA06FDF0E90194CF11821C97A5DC1281533A238B347
test-fixtures/shared/helper/shared-helper.h CC2F286E3146305C5B23056949893AE457C39FD7BDD267392E17914D8330402B
test-fixtures/shared/helper/shared-helper.cpp 418F97FDA3BC31513DF270F6E2B6F79D3613DB74D7CCB4F8A04E9DB9B53B6B97
test-fixtures/shared/CMakeLists.txt A778C79932888E7E0B713294C7731E933B9A3F0ACB369EDDA74E3381A62922F4
test-fixtures/shared/main.cpp B30E1E0873E7505A478FAF7725223B1DA00A6212CEADB2EBB157FF36850D66B2
test-fixtures/shared/README.md 393C1078F2B6C79A88813DE933F1DF2682F075AB61516E1CC61BF0A7972AAE8A
registration patch (git diff HEAD of CMakeLists.txt, opal.rules.cpp, builder.json) 9F209BBDF52D46988A650798C1FA3183F9F8F2CA1A3AAB42EFCF8E4643E77C61
~~~
- 2026-12-20. Approval 2 received for the test snapshot above, aggregate
  `EEFC685AFC4F168E5205A3FBBB3D07539C512945ABAC5930F80A4BCF3C237908`. Builder 0.10.0 is now installed in WSL too. The
  implementation may start. The approved test files are not to change.
- 2026-12-20. Correction to an approved test. S-1 checked that `OPAL_API` is empty by stringizing it. MSVC's traditional
  preprocessor, which neither build replaces with `/Zc:preprocessor`, stringizes an empty argument to nothing, so
  `sizeof()` did not compile; a version with a token after the macro kept the space and gave `" x"`. S-1 now writes
  `constexpr i32 k_after_opal_api = OPAL_API 1;`, which compiles only when the macro is empty, and checks the value. What
  it checks is unchanged. New SHA-256 of `test/shared-library-test.cpp`, after clang-format: `822EB0DC6C15AF7A3D58E6A6A0BE1D27EDD14E299B7E53D25B603C317CCE2BD8`. The other approved files are unchanged.
- 2026-12-20. Step 2, implementation.
  - `opal/export.h` defines `OPAL_API` unless builder already has: `dllexport` with `OPAL_SHARED_BUILD`, `dllimport` with
    `OPAL_SHARED`, default visibility on other compilers, and nothing in a static build. The marked surface comes from the
    strong symbols of the GCC-built archive: 32 classes, including `JsonValue`'s three nested iterator and range classes,
    which need their own mark, plus 90 functions, four `extern` objects and the `StringUtf8` instantiation. MSVC takes
    `dllexport` on that instantiation in `src/string.cpp`; GCC refuses an attribute there and takes visibility from the
    `extern template` in the header, so the definition is marked on MSVC only.
  - The settings symbol is an `extern "C"` function, `opal_settings_<debug|release>_<profiled|unprofiled>`, defined in
    `src/build-settings.cpp`. MSVC forces a reference to it with `/include`, and GCC and Clang with a `[[gnu::used]]`
    pointer in each translation unit.
  - Departure: the spec put `OPAL_API` in `defines.h`. With the settings check there, every user of `types.h`, which
    includes `defines.h`, needed the library, and milestone 1's committed consumer of the profile markers alone, which
    links nothing, failed to link. So `OPAL_API`, the settings check and the macros below live in `opal/export.h`. It is
    included by the 32 headers that declare something the library defines, and by `profile.h` only with profiling on. A
    translation unit that sees only headers which need no library has no check, and links no library.
  - C4251 and C4275 are silenced between `OPAL_START_EXPORTED_TYPES` and `OPAL_END_EXPORTED_TYPES` in the 19 headers that
    hold exported classes, so the pragma never reaches code after an Opal header. C4910, `dllexport` on the
    `extern template`, is silenced around that one line, since the definition carries the export.
  - CMake: `OPAL_SHARED`, `OPAL_SHARED` as a public define and `OPAL_SHARED_BUILD` as a private one, hidden visibility for
    `opal` in both builds, install rules for the runtime and the PDB, and refusals for the web and for Tracy. Builder:
    `m.export_macro`, hidden visibility on GCC and Clang, the `opal_shared` target and the same two refusals. CI moves to
    builder 0.10.0 and gains three shared jobs: MSVC, GCC, and Clang with ASan and UBSan.
  - Verified, with the case it covers:
    - Builder on MSVC (S-1, S-3, S-4 to S-6, S-9): static 1,358 cases pass, S-1 included. Shared passes 1,364 in Debug,
      Release and under ASan. The test program and the helper both load `opal_shared.dll`, which exports 574 symbols.
      Both library builds without exceptions succeed.
    - Builder on Linux, GCC and Clang (S-3): static and shared both pass, shared 1,364 cases, including GCC under ASan and
      UBSan and Clang in Release. `ldd` shows the test program loading `libopal_shared.so`.
    - CMake on MSVC (S-2, S-10) and on Linux with GCC under ASan and UBSan (S-3): the shared suite passes. The shared
      install writes `opal.dll`, `opal.lib` and `opal.pdb`, and its installed consumer passes.
    - Fixture (S-7) on MSVC in static, shared and Tracy modes, and with GCC in static and shared: the matching consumers
      pass and every mismatch check passes. Each mismatch fails with one unresolved symbol, which names the setting:
      `opal_settings_release_unprofiled` for a release consumer of a debug Opal, `opal_settings_debug_unprofiled` for an
      unprofiled consumer of a profiling Opal.
    - Refusals (S-8): CMake and builder refuse Tracy with the shared build, and builder refuses the web, each naming the
      option. The web static suite still passes: 1,206 cases, with 27 skipped for lack of threads.
  - Not run: macOS, Android, the CMake web refusal with the Emscripten toolchain file, ThreadSanitizer on the shared build,
    and the new CI jobs, which run once this is pushed. A GCC shared run first failed on a precompiled header that an
    earlier build in the same directory had left; a fresh directory passed.
- 2026-12-22. Revision 2, at the author's direction: CMake is dropped, first for the shared build and then for Opal as a whole. The
  CMake build, its install and package, and the CMake parts of the fixtures are gone. `opal/export.h` no longer has
  import and export attributes of its own, since builder defines `OPAL_API`, and the test helper's header lost the same
  fallback. S-1 no longer looks for `OPAL_SHARED`, which nothing defines. The text of revision 2 was not put up for approval.
  - The consumer for S-7 is now a builder package that `test-fixtures/check.py` stages and runs. It checks a release consumer
    against a debug Opal in the shared build as well as the static one, and it checks that the missing symbol names the setting.
  - Verified on MSVC under ASan: the static suite passes 1,358 cases and the shared one 1,364, and the library builds without
    exceptions. Both fixtures pass on MSVC and on GCC 13. Not run on this change: Clang, the web, macOS, and CI.
  - New SHA-256 of `test/shared-library-test.cpp`: `DE7202BFB87F35F8C3599915D5FD333C0094BC6C667CB76B62C24F6838D81754`.
- 2026-12-22. Two defects found in review, fixed.
  - `--gc-sections` dropped the pointer that refers to the settings symbol, so on Linux a release consumer linked against a
    debug Opal. `[[gnu::used]]` keeps a variable through the compiler only. The pointer is now `[[gnu::retain]]` as well where
    the compiler has it, on Linux and Android, which marks its section for the linker to keep.
  - The Tracy refusal looked at Opal's own `shared` option, so a project that put Opal in a shared library of its own got past
    it and failed on C4251 inside Tracy's header. It and the web refusal now look at the kind of the target Opal goes into.
  - The new fixture cases failed before the fixes on GCC and Clang, and all 11 pass after them on MSVC, GCC and Clang. The shared
    suite passes 1,364 cases on MSVC under ASan. Not run: Android, and dead stripping on macOS.
- 2026-12-22. `-Dshared=true` now makes the `Opal` target a shared library instead of adding a second target, `opal_shared`, beside
  the static one. The library is `Opal.dll` or `libOpal.so`. The option still reaches only Opal's own build, since builder does not
  link another package's shared library.
- 2026-12-22. The test targets turn exceptions on for themselves, so the suites no longer need `--exceptions`. The shared suite links
  `opal_test_shared`, the shared library built with exceptions, and `Opal.dll` stays without them. Linked against a library without
  exceptions, 5 of the 1,364 cases failed: the violation handler the tests install throws through the library, whose destructors were
  skipped, so a contract report stayed marked as in progress and later ones were lost.
- 2026-12-23. Tracy in the shared build, at the author's request, without a round of approvals.
  - `third-party/tracy/tracy.rules.cpp` names `TRACY_API` as the module's export macro, so builder compiles the client into the
    library that holds Opal and gives each target the export or import attribute. Tracy's `TracyApi.h` defines the same macro
    without a check for an earlier definition, and Tracy includes it by relative path, so the module also defines that header's
    include guard, `__TRACYAPI_H__`. Check both against a new Tracy version.
  - `profile.h` silences C4251 around `ProfileIdScope` and `ProfileRunScope`, which hold a Tracy zone.
  - Windows ends every other thread before it detaches the libraries, so the client's destructor in a DLL had no thread left to
    send with, and a capture lost its last events. `src/profile.cpp` now asks the client to finish from `_crt_atexit`, whose
    table the C runtime runs while the threads live. A plain `atexit` in a DLL runs at detach, which is too late. Linux needs none
    of this.
  - Before the change every new fixture case stopped at the refusal, and before the exit fix the plugin's check ended the
    program with code 9.
  - Verified with Tracy and the shared build: 1,369 cases pass on MSVC in Release and under ASan, with GCC 13, and with Clang under
    ASan and UBSan. On Linux one more is skipped. Static with Tracy, shared without it and the default build pass on MSVC. The shared
    fixture passes its 16 cases on MSVC, GCC and Clang, the profile fixture its 14 on MSVC.
  - Captures were read on Windows by a small client written for the check, speaking Tracy's protocol 69, not by the Tracy viewer.
    They held the zones, plots, messages and thread names of the program, the second library and Opal, and ended cleanly.
  - Not run: macOS, the Tracy viewer, a capture on Linux.
