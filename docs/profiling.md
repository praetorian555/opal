# CPU profiling

Use `opal/profile.h` to see application work and Opal workers in one Tracy capture.
For example, to follow one batch from decoding to presentation, mark the work where
it happens and put a frame boundary after the host presents.

```cpp
#include "opal/profile.h"

void ProcessBatch(int count)
{
    OPAL_PROFILE_FUNCTION();
    OPAL_PROFILE_COUNTER("Assets/Batch", count);
    {
        OPAL_PROFILE_SCOPE("Decode");
        Decode(count);
    }
    OPAL_PROFILE_MESSAGE("Batch complete");
}

void RenderFrame()
{
    Draw();
    Present();
    OPAL_PROFILE_FRAME();
}
```

## Choose a build

| Build | Default or explicit off | Enable Tracy |
| --- | --- | --- |
| Builder in Opal | `-Dprofiler=none` | `-Dprofiler=tracy` |
| Builder with Opal as a dependency | `-Dopal::profiler=none` | `-Dopal::profiler=tracy` |
| CMake | `-DOPAL_PROFILER=none` | `-DOPAL_PROFILER=tracy` |

With `none`, Opal fetches and links no profiler. The markers do no work and never
evaluate their arguments, even if another dependency defines `TRACY_ENABLE`. The arguments
still compile, so a variable only a marker reads counts as used, and an argument of the
wrong type fails in both modes. With `tracy`, each argument runs exactly once, including
while the viewer is disconnected. Keep required program logic outside the markers.

Tracy is available on Windows, Linux and macOS desktops. Use `none` on web and Android.
The enabled build fetches Tracy v0.11.1 and supplies one on-demand client per process.
Depend on `opal::Opal` in Builder or link `opal::opal` in CMake. The target propagates
the includes, link dependencies, `OPAL_PROFILING`, `OPAL_PROFILER_TRACY`, `TRACY_ENABLE`
and `TRACY_ON_DEMAND`. Other components using Tracy should share `tracy::TracyClient`
in Builder or `Tracy::TracyClient` in CMake. If a parent project provides the CMake
target, add Tracy v0.11.1 from source with `FetchContent` or `add_subdirectory`, with
`TRACY_STATIC`, `TRACY_ENABLE` and `TRACY_ON_DEMAND` on and `TRACY_MANUAL_LIFETIME` off.
Configuration refuses an installed Tracy package and any other version. Do not compile
another copy of the client.

For profiling with CMake, use Opal in the build tree with
`add_subdirectory(opal EXCLUDE_FROM_ALL)`. The install step refuses a profiled build
because the package does not ship Tracy. Without `EXCLUDE_FROM_ALL`, that refusal also
stops the parent project's own `cmake --install`. Reconfigure with
`-DOPAL_PROFILER=none -DOPAL_HARDENING=OFF` for a standalone install of Opal.

## Place markers

- `OPAL_PROFILE_FUNCTION()` opens a zone with the current function's name.
  `OPAL_PROFILE_SCOPE("Decode")` opens a named zone. Each lasts to the end of the
  enclosing C++ scope, including early returns. Two markers in a block nest. Use
  separate blocks for siblings. Open and close a zone on the same thread.
- `OPAL_PROFILE_COUNTER("Assets/Batch", count)` plots one sample. Use nonempty
  narrow string literals for scope and counter names. Signed and unsigned integers
  through 64 bits and `f32` and `f64` are plotted as doubles. Integers with magnitude
  above 2^53 may round. A large unsigned value stays positive.
- `OPAL_PROFILE_MESSAGE(text)` records a message. `OPAL_PROFILE_THREAD(name)` labels
  the calling thread in the profiler. Pass a NUL-terminated UTF-8 string of at most
  255 bytes excluding the terminator to either marker. The text can be temporary
  and need only live for the call. Set a thread label near startup, before its
  first work. Tracy can cache the lane name and displays the process main lane
  as `Main thread` even when given a custom label.
- `OPAL_PROFILE_FRAME()` marks one primary frame boundary. The application decides
  when to call it. Opal never inserts a frame boundary automatically.

A named thread pool labels each worker before its first task. For example, a pool
with `ThreadPoolDesc::name` set to `"Loader"` starts with `Loader 0`. Name storage
can be released when creation returns. Missing labels, formatting failures and
formatted names over 255 bytes skip the profiler label. OS thread naming remains
independent and subject to platform limits.

## Follow work across threads

Tracy 0.11.1 draws nothing between two threads, so each event for one piece of work
carries the same ID as text, `#42`. Find Zone, with its results grouped by user text,
lists the zones of one job, and the Messages filter `#42` finds its messages.

```cpp
void ResourceSystem::StartJob(Record& record)
{
    Opal::SharedPtr<Opal::Runnable> job = MakeLoadJob(record);
    record.profile_id = job->GetProfileId();
    if (m_executor->Post(Opal::Move(job)) == Opal::ErrorCode::Success)
    {
        return;
    }
    OPAL_PROFILE_RUN(record.profile_id);
    job->Run();
}

void ResourceSystem::Install(Record& record)
{
    OPAL_PROFILE_SCOPE_ID("Install", record.profile_id);
    Apply(record);
}
```

The executor records the post and the run. The host records the inline run after a
refusal and the install, with the same `#<id>`.

### IDs

`Runnable::GetProfileId()` returns the ID of a piece of work. In a profiling build it
is nonzero and unique in the process, and it is fixed when the `Runnable` is
constructed, so it can be read before `Post`. It does not change when `Post` refuses
the work, when the caller then runs it inline, or when it is posted again. A copy of a
`Runnable` gets an ID of its own, and assigning one `Runnable` to another keeps the
target's. Build a new object for a retry, so that each attempt has its own ID.

`Opal::GetCurrentProfileId()` returns the ID of the innermost `OPAL_PROFILE_RUN` scope
open on the calling thread, or 0 when none is open. Opal's executors open one around
every `Run`, so a task made by `Submit`, which cannot see its own `Runnable`, reads its
ID there and returns it with its result:

```cpp
auto load = pool.Submit([path] { return Loaded{Decode(path), Opal::GetCurrentProfileId()}; });
```

Without profiling both return 0, and `Runnable` is the size of a pointer.

### Markers

The three markers follow the rules of the others: statements, arguments evaluated
exactly once with Tracy and never without it, and type-checked in both modes. `name`
is a nonempty narrow string literal, `text` is NUL-terminated UTF-8 of at most 255
bytes that need only live for the call, and `id` is a `u64`.

- `OPAL_PROFILE_SCOPE_ID(name, id)` opens a zone like `OPAL_PROFILE_SCOPE(name)`,
  with the text `#<id>` when `id` is not 0.
- `OPAL_PROFILE_RUN(id)` opens a zone named `Opal run` with the text `#<id>`. Until
  the end of its C++ scope `GetCurrentProfileId()` returns `id`, and afterwards what
  it returned before. Use it to run refused work inline, and in a custom executor.
- `OPAL_PROFILE_MESSAGE_ID(text, id)` records `text`, followed by ` #<id>` when `id`
  is not 0.

### Executor events

With profiling enabled, `ThreadPool` and `TaskQueue` record these for valid work.
Posting an invalid pointer records nothing, since there is no ID. `Executor::Submit`,
`Future::Then(executor, ...)` and `ParallelFor` reach them through `Post`.

| Event | Where and when |
| --- | --- |
| Zone `Opal post`, text `#<id>` | On the posting thread, from entry to `Post` until it returns. Time blocked on a full pool channel is inside it, and so are the tasks a pool worker runs there to make room. |
| Message `Opal refused #<id> <ErrorCode name>` | On the posting thread, just before `Post` returns an error, such as `ChannelClosed`. A continuation whose executor refuses it is reported the same way. |
| Zone `Opal run`, text `#<id>` | On the running thread, around each call to `Run`, wherever an executor makes it. `GetCurrentProfileId()` returns the ID inside it. |
| Zone `Opal abandon`, text `#<id>` | Around each call to `Abandon`, which is a `TaskQueue` destroyed with work still queued. |

Every accepted job gets exactly one `Opal run` or one `Opal abandon`, including work
accepted while a pool closes. A zone opens and closes on one thread, so a scope that
posts work may end before the work starts. A continuation posted by
`Then(executor, ...)` is a job of its own, with its own ID. Its `Opal post` lies
inside the `Opal run` of the task whose completion posted it, which shows what caused
it. There is no parent ID.

### Pool plots

A `ThreadPool` whose `ThreadPoolDesc::name` is not empty keeps three plots:

- `<name>/Queued`: jobs the pool has accepted and not yet started.
- `<name>/Running`: jobs started and not yet finished.
- `<name>/Queue wait us`: microseconds from the moment `Post` queues a job to the start
  of its run, one sample per run. A `Post` that waits for room in a full channel counts
  that wait here as well as in its `Opal post` zone.

The counts are kept while no viewer is connected, so the plots are right when one
connects in the middle of a run. Plot names live until the process ends, including
after the pool is destroyed, and pools with the same name share one set of plots and
mix their counts: give pools that run at the same time different names. An unnamed
pool, a `TaskQueue`, and a pool whose name with `/Queue wait us` exceeds 255 bytes
have no plots.

### Cost and compatibility

Without profiling nothing changes: no code, no members and no atomic operations. With
it, constructing a `Runnable` takes one relaxed atomic increment, which includes the
state of every `Promise`. A named pool reads the clock once for each job it accepts and
once for each job it starts. Zone text and messages are formatted only while a viewer
is connected. The events take no memory from Opal allocators and throw nothing.

The layout of `Runnable` depends on the mode, so every translation unit of a program
must see the same Opal definitions, which the definitions the Opal target propagates
ensure. A translation unit that includes Opal's headers without them, such as one
built with only the include directory and its own `TRACY_ENABLE`, must not be linked
with a profiled Opal.

## Capture

Launch the enabled application, connect a Tracy v0.11.1 viewer to the process
(normally `127.0.0.1:8086`) and exercise the marked work. On-demand recording
starts when the viewer connects. Inspect the CPU lanes, plots, messages and
primary frame track, then save the capture from the viewer.

To try a bounded example, open the viewer and run the following from the Opal
root with PowerShell and the Visual Studio generator.

```powershell
cmake -S . -B build/profile -DOPAL_PROFILER=tracy -DOPAL_HARDENING=OFF
cmake --build build/profile --config Debug
$env:OPAL_TEST_PROFILE_CAPTURE = '1'
try {
    & ./build/profile/Debug/opal_test.exe 'Capture Opal CPU markers'
} finally {
    Remove-Item Env:OPAL_TEST_PROFILE_CAPTURE
}
```

Connect within 30 seconds. Between `Opal profile capture begin` and
`Opal profile capture end`, look for two calls to `MarkedFunction`, samples on
`Profile numeric`, two distinct mutable messages, `Loader 0`, `Profile Extra`
and three primary frame boundaries. Both delimiters belong to the same main lane.

`'Capture Opal work across threads'` in place of the first test name runs the
scenario for following work, between `Opal profile threads capture begin` and
`Opal profile threads capture end`: a saturated pool, refusals, abandoned work, a
pool closing, a parent scope that ends first, a result installed on the main thread,
and the plots of named pools. Run one scenario at a time, since both use a pool named
`Loader`. The [profiling checks](../test-fixtures/profile/README.md) list the full
sequence of each.
