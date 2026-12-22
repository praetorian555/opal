# CPU profiling checks

Run from the Opal checkout root.

## AC-1 and AC-3 consumer builds

Two source files include `opal/profile.h`, check
the expected defines in both translation units, and check marker argument counts and normal
return values at runtime. Run these cases with the viewer disconnected.

```powershell
python test-fixtures/check.py profile
```

The script stages the consumer outside the checkout, in `opal-profile-consumer` under the temporary directory, since builder
takes a package inside another one's directory for a part of it. It runs the consumer by default, with
`-Dopal::profiler=none` and with Tracy, then the cases below. Other arguments, such as `--toolchain=gcc`, go to builder.
`--verbose` prints what builder said.

With `-Dforeign-tracy=true` the consumer compiles with the Opal include directory and a foreign `TRACY_ENABLE`
definition, and depends on neither library.

Inspect `compile_commands.json` and `build.ninja` in the staged directory's `out/`.

- In default and `none`, check that the graphs contain no Tracy client compile action, Tracy
  include path or client link input. Run the unprofiled checks with `BUILDER_CACHE_DIR` pointing to a fresh temporary
  cache to check that no Tracy package is downloaded. Restore the cache setting afterwards.
- In Tracy mode, count one `TracyClient.cpp` compile action and one client archive or object
  in the consumer link inputs per configuration. Check both Opal flags and the `TRACY_ENABLE`
  and `TRACY_ON_DEMAND` flags on the consumer compilation commands.

## AC-8 configuration

`builder build -Dprofiler=invalid` should reject the invalid value during configuration. With
working web and Android toolchains, expect a profiling diagnostic from
`builder build --platform=web -Dprofiler=tracy` and the analogous `--platform=android`
command. A failure to select or start the compiler does not exercise the profiling check.

## AC-4 through AC-7 capture

Open a Tracy v0.11.1 viewer before running the enabled test.

```powershell
$env:OPAL_TEST_PROFILE_CAPTURE = '1'
try {
    builder test --exceptions -Dprofiler=tracy '--filter=Capture Opal CPU markers'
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
without it. Without Tracy, the consumer builds with builder's strict warnings as errors, so a disabled marker that drops an
argument fails the build with an unused-parameter warning.

`second.cpp` also holds one marker use with an argument of the wrong type for each value of `OPAL_TEST_WRONG_ARGUMENT`, in a
block of its own, and compiles none of them when the macro is undefined. `-Dwrong-argument=<name>` sets the macro. The script
builds the consumer once with each name, with and without Tracy, and each case passes only when that build fails with an error in
`second.cpp`:

| Name | Wrong argument |
| --- | --- |
| `scope-name` | `OPAL_PROFILE_SCOPE_ID` name given a `u64` |
| `scope-id` | `OPAL_PROFILE_SCOPE_ID` id given a `const char*` |
| `run-id` | `OPAL_PROFILE_RUN` id given a `const char*` |
| `message-text` | `OPAL_PROFILE_MESSAGE_ID` text given a `u64` |
| `message-id` | `OPAL_PROFILE_MESSAGE_ID` id given a `const char*` |

The consumer builds the same file without the macro, so a failure there means the file itself does not build, and then the
five cases prove nothing. For GCC and Clang, run the script from WSL:

```bash
wsl.exe -d Ubuntu-24.04 -e bash -lc 'cd /mnt/v/Dev/opal && python3 test-fixtures/check.py profile --toolchain=gcc'
```

## T-4 through T-10 capture

The scenario is the hidden test case `Capture Opal work across threads` in `test/profile-threads-test.cpp`. Open a Tracy
v0.11.1 viewer before running the enabled test.

```powershell
$env:OPAL_TEST_PROFILE_CAPTURE = '1'
try {
    builder test --exceptions -Dprofiler=tracy '--filter=Capture Opal work across threads'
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
`test/profile-test.cpp` and `test/profile-threads-test.cpp`, and the library built without
exceptions in both modes. Add the WSL GCC and Clang ASan and UBSan builds in both modes, the Clang TSan build with
`-Dprofiler=tracy`, and the fixture runs of the AC-1, AC-3 and T-1 sections. The executor, future, thread pool, task
queue and allocation-failure tests have no new failures.

## AC-2 and AC-9 headless checks

Run `builder build` and `builder build -Dprofiler=tracy` for the library without exceptions.
Run `builder test --exceptions` in both modes for the full suite, including the existing pool
teardown and allocation failure cases. Repeat with `'--filter=[Profile]~[.]'` for focused
headless checks.
