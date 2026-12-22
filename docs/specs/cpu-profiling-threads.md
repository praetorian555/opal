# Following work across threads

## Revision 1

### Goal and scope

A capture should follow one piece of work from the thread that posts it, through the queue, to the thread that runs it,
and on to where the owner thread uses the result. This is the second CPU profiling milestone in
[the roadmap](../../ROADMAP.md). It builds on [the first](cpu-profiling.md), which must be committed before work
starts.

Tracy 0.11.1 draws nothing between two threads. Its timeline puts every thread side by side, but has no arrow or flow
event. So every link here is an ID that each event for one job carries as its zone text, `#42`. Tracy's Find Zone
groups the zones it finds by that text, and the Messages window filters on it.

```cpp
void ResourceSystem::StartJob(Record& record)
{
    SharedPtr<Runnable> job = MakeLoadJob(record);
    record.profile_id = job->GetProfileId();
    if (m_executor->Post(Opal::Move(job)) == ErrorCode::Success)
    {
        return;
    }
    OPAL_PROFILE_RUN(record.profile_id);
    job->Run();
}

void ResourceSystem::Install(Record& record)
{
    OPAL_PROFILE_SCOPE_ID("Install", record.profile_id);
    ...
}
```

The post and the run come from Opal's executors. The inline run after a refusal and the install come from the host.
All carry `#<id>` for the same job.

In scope are `ThreadPool` and `TaskQueue`, and everything that reaches them through `Post`: `Executor::Submit`,
`Future::Then(executor, ...)` and `ParallelFor` helpers. Leave for later, or for milestone 3: custom executors (they can use the
markers themselves), wait zones for `Future::Get` and `WaitForAll`, lock and allocator events, overhead measurement,
plots for `TaskQueue`, and statistics that work without a profiler. Sandbox keeps its own statistics with
`GetMicroSeconds`. Exclude Tracy fibers, GPU timing, and edits to Facet, rndr or sandbox.

### Public contract

#### IDs

- `u64 Runnable::GetProfileId() const` returns the ID of that piece of work. In a profiling build it is nonzero, unique
  in the process and assigned when the `Runnable` is constructed, so it exists before `Post`. It does not change when
  `Post` refuses the work, when the caller then runs it inline, or when it is posted again. A copied `Runnable` gets
  an ID of its own, and assigning one `Runnable` to another keeps the target's ID. A retry should build a new object, so that each attempt has its own ID.
- `u64 Opal::GetCurrentProfileId()` in `opal/profile.h` returns the ID of the innermost run scope open on the calling
  thread, or 0 when none is open. Opal's executors open one around every `Run` they make, so a task built by `Submit`,
  which cannot see its own `Runnable`, can read its ID there and hand it back with its result.
- In a disabled build both return 0, `Runnable` gains no member and `sizeof(Runnable)` does not change. Nothing counts,
  and nothing reads a clock.

#### Markers

These follow milestone 1's rules: statements, available in both modes, every argument evaluated exactly once when enabled
and never when disabled, and type-checked in both modes. `name` is a nonempty narrow string literal, `text` is UTF-8
of at most 255 bytes that need only live for the call, and `id` is a `u64` expression.

- `OPAL_PROFILE_SCOPE_ID(name, id)` opens a zone like `OPAL_PROFILE_SCOPE(name)`, with the text `#<id>` when `id` is
  nonzero.
- `OPAL_PROFILE_RUN(id)` opens a zone named `Opal run` with the text `#<id>`. Until the end of its C++ scope,
  `GetCurrentProfileId()` returns `id`, and afterwards the value it returned before. It is for a caller that runs
  refused work inline, and for a custom executor. Opal's executors use it too.
- `OPAL_PROFILE_MESSAGE_ID(text, id)` records `text`, followed by ` #<id>` when `id` is nonzero.

#### Executor events

With profiling enabled, `ThreadPool` and `TaskQueue` record the following for valid work. `Post` with an invalid pointer
records nothing, since there is no ID.

| Event | Where and when |
| --- | --- |
| Zone `Opal post`, text `#<id>` | On the posting thread, from entry to `Post` until it returns. Time blocked on a full pool channel falls inside it, and so do the tasks a pool worker runs there to make room. |
| Message `Opal refused #<id> <ErrorCode name>` | On the posting thread, just before `Post` returns an error. A continuation whose executor refuses it is reported the same way, since it goes through `Post`. |
| Zone `Opal run`, text `#<id>` | On the running thread, around each call to `Run`: in a pool worker's loop, in a run made to free room in a full channel, and in `TaskQueue::RunPending`. `GetCurrentProfileId()` returns the ID inside it. |
| Zone `Opal abandon`, text `#<id>` | Around each call to `Abandon` an executor makes, which is `TaskQueue` destroyed with work still queued. |

Every accepted job gets exactly one `Opal run` or one `Opal abandon`, including work accepted while a pool closes. A
zone opens and closes on one thread, so a scope that posts work may end before the work starts. A continuation posted by
`Then(executor, ...)` is a job of its own, with its own ID. Its `Opal post` zone falls inside the `Opal run` zone of the
task whose completion posted it, which is how the capture shows what caused it. There is no parent ID.

#### Pool plots

A `ThreadPool` whose `ThreadPoolDesc::name` is not empty keeps three plots:

- `<name>/Queued`: jobs accepted and not yet started.
- `<name>/Running`: jobs started and not yet finished.
- `<name>/Queue wait us`: time from acceptance to start of run, one sample per run, in microseconds.

Tracy reads a plot name through its pointer whenever a viewer asks for it, so these names live until the process ends,
including after the pool is destroyed. Opal keeps one copy for each distinct name. Pools that share a name share
plots, so their counts mix: give pools that run at the same time different names. An unnamed pool and a `TaskQueue`
have no plots, and neither has a pool whose name with the suffix exceeds 255 bytes.

#### Cost and behaviour

- In a disabled build nothing changes: no code, no members, no atomic operations.
- In a profiling build, each `Runnable` construction takes one relaxed atomic increment. That includes the state of
  every `Promise`, since it is a `Runnable` too. Each accepted job also stores its acceptance time. A named pool keeps
  two counters up to date, whether or not a viewer is connected, so the plots are correct when one connects in the
  middle of a run. Zone text and messages are formatted only while a viewer is connected.
- Executor behaviour stays the same: error codes, ordering, close semantics, which work runs where, and which work is
  abandoned. The events take no memory from Opal allocators and throw nothing. Tracy's own buffers are Tracy's
  concern.
- IDs, counters and the current ID are free of data races. A `Runnable` posted again while still queued keeps one ID,
  and the later acceptance time wins.

### Builds and compatibility

There is no new option. Everything above applies with `-Dprofiler=tracy` and `-DOPAL_PROFILER=tracy`, and is absent with
`none`. The layout of `Runnable` now depends on the mode, where milestone 1 left the layout of every public type alone. Every
translation unit in a program must therefore see the same Opal definitions, which the propagated definitions already
ensure. A translation unit that includes Opal's headers without the Opal target's definitions, like milestone 1's
foreign-`TRACY_ENABLE` consumer, must not be linked with a profiling Opal. The documentation says so. Install
behaviour and the Tracy pin are unchanged.

### Acceptance criteria and case matrix

Use Catch2 with the tag `[Profile]`, as milestone 1 does, and the AC numbers below as tags with the prefix `T`, such as
`[T-3]`. Keep assertions on the main thread. Tests run without a viewer unless they belong to the opt-in capture
scenario, which extends milestone 1's (`OPAL_TEST_PROFILE_CAPTURE=1`, 30-second connection window, unique begin and end
messages). Do not add a production test hook in place of the Tracy client. Where trace contents matter, the capture
checks them, and the headless tests check the behaviour that produces them.

| ID | Case and setup | Action and required observation |
| --- | --- | --- |
| T-1 | Disabled build | `sizeof(Runnable) == sizeof(void*)`. `GetProfileId` and `GetCurrentProfileId` return 0, including inside a pool task. The three new markers evaluate no argument, count their arguments as used, and reject an argument of the wrong type. A consumer is warning-clean with MSVC `/W4 /WX` and GCC and Clang `-Wall -Wextra -Werror`. |
| T-2 | IDs, enabled | 1,000 `Runnable`s built on four threads have distinct nonzero IDs. A copy's ID differs from its source's. A job posted to a closed pool returns `ChannelClosed` and keeps its ID. Inside its inline run under `OPAL_PROFILE_RUN`, `GetCurrentProfileId()` equals it. Two `Submit` tasks see distinct nonzero current IDs, and outside a task the current ID is 0. |
| T-3 | Nested runs | A pool with one worker and channel capacity 2. A task fills the channel from the worker, so `Post` runs queued tasks to make room. Inside each nested run the current ID is that task's, and after it the outer task's again. Two nested `OPAL_PROFILE_RUN` scopes restore the outer ID the same way. |
| T-4 | Saturated pool | One worker, capacity 2, the worker held at a gate. A second thread posts six jobs. The main thread releases the gate once two of those posts have returned, so the second thread may block on the full channel without blocking the test. Headless: every future completes with its value. Capture: `Opal post` zones on the posting thread grow once the channel is full. `<name>/Queued` reaches the capacity, `<name>/Running` stays at 1, and `<name>/Queue wait us` rises. Each accepted ID has one `Opal post` and one `Opal run`. |
| T-5 | Refusal, then inline | Post to a closed pool, then run the work inline under `OPAL_PROFILE_RUN`. Also `Then(queue, ...)` to a closed `TaskQueue`, whose future reports `ChannelClosed`. Capture: `Opal refused #<id> ChannelClosed` for both, then an `Opal run` with the same ID on the main thread for the first. |
| T-6 | Abandon | Post three jobs to a `TaskQueue` and destroy it without `RunPending`. Headless: the three futures report `BrokenPromise`. Capture: three `Opal abandon` zones and no `Opal run` for those IDs. |
| T-7 | Shutdown | Close a pool while jobs are queued and while running jobs submit more. Headless: every accepted job runs once, as before. Capture: each ID whose `Opal post` succeeded has exactly one `Opal run`. |
| T-8 | Parent ends first | Open a scope, submit to a pool held at a gate, end the scope, release the gate. Capture: the parent zone ends before `Opal run` starts. All zones are balanced. |
| T-9 | Result used on the owner thread | A task returns `GetCurrentProfileId()` with its value. The main thread opens `OPAL_PROFILE_SCOPE_ID("Profile install", id)` and records `OPAL_PROFILE_MESSAGE_ID("Profile installed", id)`. Capture: Find Zone on each of the three zone names, grouped by user text, shows `#<id>`. The message filter `#<id>` finds the message. Record whether one search can cover zones of different names. |
| T-10 | Plot names | A named pool `Loader` and an unnamed pool both run work. Capture: the three `Loader/` plots exist and the unnamed pool has none. Destroy `Loader` mid-capture and keep capturing: its plot names still display. |
| T-11 | Regression | The full suite and the focused `[Profile]` cases in both modes, with builder and CMake: MSVC, GCC and Clang under ASan and UBSan, Clang TSan with Tracy, and the library built without exceptions in both modes. Milestone 1's checks still pass. No new failures in the executor, future, thread pool, task queue or allocation-failure tests. |

Record T-4 to T-10 trace observations as pending if no Tracy v0.11.1 viewer or capture client is available.

### Plan and verification

1. Start from a commit of milestone 1. A test worker writes the cases above into `test/profile-test.cpp` (or a new
   `test/profile-threads-test.cpp`, registered in `OPAL_TEST_FILES`), extends the capture scenario, and adds a
   `test-fixtures/profile/README.md` section for T-4 to T-10. No stubs. Missing declarations are the expected
   failure before implementation. The tests go to the user for approval, with their hashes recorded here.
2. After approval, an implementation worker changes `include/opal/profile.h`, `include/opal/threading/executor.h`,
   `src/thread-pool.cpp` and `src/task-queue.cpp`, and adds `src/profile.cpp` to `OPAL_FILES` for the ID counter,
   the current ID and the plot names. Watch for the precompiled header, the layout of `Runnable` across translation
   units, `noexcept` on the paths that now record, and TSan.
3. Extend `docs/profiling.md` with a section on following work, and `docs/threading.md` with `GetProfileId` for
   custom executors. Mark milestone 2 in `ROADMAP.md`.
4. A reviewer checks the diff against this contract and each case, then runs the commands from milestone 1's plan in
   both modes, plus the WSL ASan, UBSan, TSan and no-exceptions builds.

### Decisions for approval

1. **The ID lives on `Runnable`.** The other way is to carry it beside the work in each executor's queue. That leaves
   `Runnable` untouched, but the ID would not exist before `Post`, so work refused and run inline could not keep it,
   and a custom `Runnable` could not tell its owner its ID. Recommended: on `Runnable`.
2. **Links are zone text, not Tracy fibers.** Fibers (`TRACY_FIBERS`) would give each job a lane of its own. But they
   need a name that lives as long as the process for every job, change how the client is built for every consumer
   that shares it, and Facet's build does not enable them. Recommended: zone text.
3. **Plots only for named pools.** The other way is one set of plots for all pools together, which mixes pools that
   do unrelated work. Recommended: named pools only.
4. **No `Future::GetProfileId`.** A `Submit` task reads `GetCurrentProfileId()` and returns it with its result. Adding
   the accessor would save that step, but it would expose the ID of a promise state that `Then` never posts.
   Recommended: no accessor in this milestone.

## Review log

- 2026-12-18. Revision 1 drafted.
- 2026-12-18. Approval 1 received for revision 1 as written, with the four recommended decisions: the ID on
  `Runnable`, links by zone text, plots for named pools only, and no `Future::GetProfileId`. Approved SHA-256 of
  UTF-8 with LF endings up to the review log heading, excluding the heading itself,
  `0ADE5D9CC3F1A0DAA8B0550F19A9D935B9EE20102A7291933011C10EFA91B84A`.
- Milestone 1 committed as `733c6c6` on `codex/cpu-profiling`, on top of `e3564c3`. Step 1 starts from there. This
  spec is not committed yet.
- 2026-12-18. Correction to revision 1. T-4's setup posts from a second thread, but its capture line said the `Opal post`
  zones are on the main thread. It now says the posting thread. Nothing else changed. New SHA-256 of the text above the
  review log heading: `FA5F0DFA5CD3328AC34FF4C6886AE10219E400D4C864C095F00D385F8E0569A6`.
- Step 1. A test writer wrote the cases, an independent reviewer found six minor problems, and the writer fixed all six.
  The fixes were: the `TaskQueue` declared before the pool that posts to it, a block with several ID markers and an
  early return, `u64` signatures pinned with `STATIC_REQUIRE`, the wrong-type checks folded into `second.cpp`, Opal
  types in the new fixture code, and a corrected README note.
  - In both modes the only translation unit that fails is `test/profile-threads-test.cpp`. Every root error names one
    of the five missing pieces: `Runnable::GetProfileId`, `GetCurrentProfileId`, `OPAL_PROFILE_SCOPE_ID`,
    `OPAL_PROFILE_RUN` and `OPAL_PROFILE_MESSAGE_ID`. The other errors follow from those, in lambdas that return an ID.
    The fixture fails only on the three missing macros.
  - Checked with builder on MSVC, and on WSL Clang 20 with no error limit. Against a scratch implementation of the
    disabled mode, which is not part of the work, the test file compiles with `/W4 /WX`, passes under Clang ASan and
    UBSan, and the fixture's negative checks each fail on their own line.
  - T-7 cannot guarantee that `Close` overlaps the children being submitted, but it does not depend on it. T-11 is the
    existing suite. Trace checks for T-4 to T-10 are pending a viewer.
- Tests submitted for Approval 2. SHA-256 of each file with LF endings, and the registration line. The aggregate is the
  SHA-256 of this listing with LF endings and a final newline:
  `483AC05FCEAC3A4B2F5FA3CB0CF30B3DA95A0C5E4C20BA45774E65AFC977D60B`.

~~~
test/profile-threads-test.cpp 2730F0AB9855F7A0CB327CED2D856F5F2D82262F0CD2554F5D9DD6615D02C22E
test-fixtures/profile/CMakeLists.txt 7728CE242019FA4A872EAFAD32EB756DA9461FE0DDBA01ED8553FCBCDE61DBFD
test-fixtures/profile/README.md A5BF941E03038FAD2BC19E27551B1F1FE38647D4F8194C5748D23C5E1E12EAF7
test-fixtures/profile/main.cpp 8C02776959FF44B925B04849399E41DF430756C21DEB2FA7821C67F8850B5EE4
test-fixtures/profile/second.cpp 824C0396C30A3E8C84A83332142FE52CBA066375DC95328815C070615027FEE0
CMakeLists.txt test/profile-threads-test.cpp
~~~
- 2026-12-18. Approval 2 received for the test snapshot above, aggregate
  `483AC05FCEAC3A4B2F5FA3CB0CF30B3DA95A0C5E4C20BA45774E65AFC977D60B`. The implementation worker may start. The approved
  test files are not to change; if one looks wrong, the worker reports it instead of editing it.
- 2026-12-18. Step 2. An implementation worker wrote the production code and docs. The user stopped the run before
  its verification and review stages and asked for one MSVC job with ASan instead. Reading the worker's code turned up
  one defect, which is now fixed. A named pool stamped the acceptance time before a blocking `Send`, so
  `<name>/Queue wait us` also counted time blocked in submission. It also raised `<name>/Queued` only after the send,
  so a worker could lower it first. Now the poster keeps a reference to the work across the send, raises the count,
  then stamps the time if the worker has not yet taken the job. A worker that takes the job first samples a wait of
  0, and the poster takes its count back. Work deferred by a run that makes room is stamped and counted when it is
  deferred.
  - One job, as asked: `builder test --exceptions --sanitize=address -Dprofiler=tracy` on MSVC passes 1,358 cases,
    1,341 existing and 17 new headless ones, with no AddressSanitizer report. The approved test files are unchanged.
  - Not run after the fix: the disabled mode, CMake, the consumer fixture with its negative checks, GCC, Clang, TSan
    and the no-exceptions builds. No independent review. Trace checks for T-4 to T-10 are pending a viewer.
- 2026-12-22. Opal's CMake build was removed, so what this spec says of CMake no longer applies. The consumer fixture is now a
  builder package, which `python test-fixtures/check.py profile` stages and runs with the same cases.
