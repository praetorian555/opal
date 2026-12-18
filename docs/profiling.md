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

With `none`, Opal fetches and links no profiler. The six markers do no work and never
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
    & ./build/profile/Debug/opal_test.exe '[.ProfileCapture]'
} finally {
    Remove-Item Env:OPAL_TEST_PROFILE_CAPTURE
}
```

Connect within 30 seconds. Between `Opal profile capture begin` and
`Opal profile capture end`, look for two calls to `MarkedFunction`, samples on
`Profile numeric`, two distinct mutable messages, `Loader 0`, `Profile Extra`
and three primary frame boundaries. Both delimiters belong to the same main lane.
The [profiling checks](../test-fixtures/profile/README.md) list the full sequence.
