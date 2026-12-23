# Design Guide

How Opal reports failure, constructs objects, copies them and uses memory, and how to follow the same rules in a library or
engine built on top of it. Types that follow them compose with Opal's containers without surprises: they can be stored by
value, cloned with a budgeted allocator, and built in code that has to keep running when memory runs out.

## Contents

- [Pillars](#pillars)
  - [Where Opal falls short](#where-opal-falls-short)
- [Failure](#failure)
- [Construction](#construction)
- [Copying](#copying)
- [Allocators](#allocators)
- [Exceptions Off](#exceptions-off)
- [Shared Library](#shared-library)
- [Checklist for a New Type](#checklist-for-a-new-type)

## Pillars

Five rules that the rest of this guide follows from. They say where Opal is going as much as where it is: the library does not
hold to all of them everywhere yet. [Where Opal falls short](#where-opal-falls-short) lists the gaps, and the sections after it
describe the library as it is today. New code follows the pillars, also where the code beside it does not.

Rust and Zig settled on much the same rules, and their standard libraries are a good place to look when a question has no answer
here yet.

### 1. Failure is a value, and cannot be ignored

A failure the caller can act on is returned, as `ErrorCode` or `Expected<T, ErrorCode>`, and the compiler objects when the result
is dropped. Nothing throws. A function has one form, the one that returns the failure: there is no raising version with a
returning twin beside it.

Running out of memory is such a failure. Allocators are pluggable and often budgeted, so exhausting one is an outcome to branch
on.

### 2. A bug stops the program, in every build

A broken contract - a value taken out of an `Expected` that holds an error, a JSON value iterated as an array when it is not
one - is not reported back and is not left undefined. It goes to the contract violation handler, in a release build as in a debug
one. An access that skips the check says so in its name.

### 3. An access returns an Expected, a search an Optional

Getting an element by index, by key or by type returns an `Expected`, with `ErrorCode::OutOfBounds`, `ErrorCode::NotFound` or
`ErrorCode::TypeMismatch` when it is not there: `operator[]`, `Front`, `Back`, `HashMap::GetValue`, `Variant::Get`, the JSON
getters. Every container does it the same way. The same access without the check is named for it - `GetUnchecked`,
`GetValueUnchecked`, `GetBoolUnchecked` - and checks in a debug build only. There is no `At` and no `Try` form beside them.

A search that finds nothing has one way of coming back empty, so it returns an `Optional`. It does not return a position that
means "none", or a `bool` beside an out-parameter.

### 4. Memory is asked for by name

Whatever returns memory it owns takes the allocator to get it from, and a null allocator means the same thing everywhere. Nothing
allocates behind a conversion: a constructor that allocates is `explicit`. Making an empty object allocates nothing. An object is
copied only when the code says `Clone`.

Read at a call site, a line of code shows whether it allocates and where from.

### 5. Text says what it is

A string carries its encoding in its type, and the library can check that the bytes match it. The type is a label, not a promise:
a `StringUtf8` holds whatever code units it was given, and nothing checks them on the way in. Code that needs well-formed text
checks it where the text arrives, with `IsWellFormed` or `FindInvalidSequence`. Positions and sizes count code units; `CodePoints`
walks code points and `IsCodePointBoundary` says whether one starts at a position. An operation that understands only ASCII says
so in its name. An operation that works on code units does not present itself as working on characters. Text is
converted the same way on every platform and under every locale: no encoding reads the C library's locale.

### Where Opal falls short

What is listed here is known and meant to change. It is not a reason to add more of the same.

- **A few calls still reach for the default allocator when their input is unusually large** (pillar 4). A file, path, process
  or thread function keeps what it needs along the way, such as a path converted for the OS, in a buffer inside the call, and
  takes what does not fit there from the allocator it was given. One that is given no allocator, `Exists` or `DeleteFile` for
  one, takes it from the default allocator: for a path of about a thousand UTF-16 code units on Windows, and for the process
  table when a child and its descendants are killed.
- **An iterator is not checked** (pillar 2). Dereferencing one that is at the end, or one that a container left behind when it
  grew, is checked in a debug build at most, and nothing in its name says so. The accessors that take an index are the checked
  way in.

## Failure

There are two kinds of failure, and they are reported differently.

**A failure the caller can act on is returned.** Running out of memory is the main one. Allocators are pluggable and often
budgeted - a `LinearAllocator` per frame, a `NullAllocator` around code that must not allocate - so exhausting one is an
ordinary outcome to branch on, not an exceptional one.

- An operation with nothing to hand back returns `ErrorCode`: `Reserve`, `Insert`, `PushBack`, `Erase`.
- An operation that hands back a value returns `Expected<T, ErrorCode>`: `operator[]`, `Front`, `Create`, `Clone`.
- `AllocatorBase::Alloc` returns `nullptr`. It never throws.

`ErrorCode` and `Expected` are both `[[nodiscard]]` as types, so a call whose result is dropped is a warning wherever it is
made, and an error under warnings as errors. Where a failure really changes nothing, such as naming a thread, say so with a
cast to `void`.

```cpp
if (Opal::ErrorCode error = names.PushBack(Opal::Move(name)); error != Opal::ErrorCode::Success)
{
    return error;
}
```

A function that only passes the failure on to its own caller says so in one line. `OPAL_TRY` evaluates an expression giving an
`ErrorCode` or an `Expected` and returns from the function with the error if there is one. `OPAL_TRY_LET` does the same and
keeps the value, in what its first argument declares or names. Both are in `opal/try.h`, and both work in a function returning
`ErrorCode` or an `Expected` with that error type.

```cpp
Opal::Expected<Config, Opal::ErrorCode> LoadConfig(Opal::StringViewUtf8 path)
{
    OPAL_TRY_LET(Opal::StringUtf8 text, Opal::ReadFileAsString(path));   // returns the error, or declares text
    Config config;
    OPAL_TRY_LET(config.name, ParseName(text));                          // or assigns to what exists
    OPAL_TRY(config.entries.Reserve(64));                                // nothing to keep
    return config;
}
```

They hide a `return`, so nothing is undone on the way out except what destructors undo. Write the `if` where the error has to be
turned into another one.

`ErrorCode` lists what Opal itself reports. It is closed: a library built on Opal does not add codes to it, and Opal may add one
in any release, so a `switch` over it keeps a `default`. Such a library has an error type of its own, an enum or a struct, and
uses it as the error of `Expected`. `OPAL_TRY` and `OPAL_TRY_LET` then carry an Opal error across: in a function whose error
type is the library's, they convert the `ErrorCode` on the way out. A type with a constructor from `ErrorCode` that is not
`explicit` converts through it. An enum says how by specializing `Opal::ErrorConversion`:

```cpp
enum class EngineError : Opal::u8 { None, NoMemory, FileSystem, ShaderFailed };

template <>
struct Opal::ErrorConversion<Opal::ErrorCode, EngineError>
{
    static EngineError Convert(Opal::ErrorCode error)
    {
        return error == Opal::ErrorCode::OutOfMemory ? EngineError::NoMemory : EngineError::FileSystem;
    }
};

Opal::Expected<Shader, EngineError> LoadShader(Opal::StringViewUtf8 path)
{
    OPAL_TRY_LET(Opal::StringUtf8 source, Opal::ReadFileAsString(path));   // an ErrorCode leaves as an EngineError
    return Compile(source);
}
```

The conversion is between any two error types, so the same works between two libraries. A pair that has neither a constructor
nor a specialization does not compile, which is where to write the `if`.

`ErrorCode::OSFailure` says only that the operating system refused. What it said is kept for the thread that called: after a call
returns `OSFailure`, `GetLastOSError()` from `opal/os-error.h` gives the OS's own error number, and `DescribeOSError` gives its text,
for a log line or a message to the user. It stays until the next `OSFailure` on that thread, so read it before anything else can fail.

```cpp
if (Opal::Paths::SetCurrentWorkingDirectory(path) == Opal::ErrorCode::OSFailure)
{
    Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> reason = Opal::DescribeOSError(Opal::GetLastOSError());
    // "No such file or directory", "Access is denied", ...
}
```

A library that calls the OS itself reports its own failures the same way, so its callers can ask the same question.
`RecordOSFailure(code)` keeps the number and returns `ErrorCode::OSFailure`; `RecordOSFailure()` takes the number the OS holds
right now, `errno` or `GetLastError()`, so call it before any cleanup that could overwrite it:

```cpp
const int fd = open(path, O_RDONLY);
if (fd < 0)
{
    return Opal::RecordOSFailure();
}
```

Where something has to be put back when a later step fails, say so once, next to the work, with a guard from `opal/scope-guard.h`.
`MakeScopeGuard` runs a function when it goes out of scope unless `Dismiss` was called first, so it is dismissed at the point the
work is kept. `OPAL_DEFER` is the same for what is undone on every path, such as closing a file.

```cpp
Opal::ErrorCode AddAll(Opal::DynamicArray<Item>& items, const Batch& batch)
{
    const Opal::u64 old_size = items.GetSize();
    auto remove_added = Opal::MakeScopeGuard(
        [&]
        {
            while (items.GetSize() > old_size)
            {
                (void)items.PopBack();
            }
        });
    for (const Item& item : batch)
    {
        OPAL_TRY_LET(Item copy, item.Clone());
        OPAL_TRY(items.PushBack(Opal::Move(copy)));
    }
    remove_added.Dismiss();
    return Opal::ErrorCode::Success;
}
```

A failed operation then leaves things as they were, or as the function says it leaves them, and not part done.

**A failure that means the caller broke a contract is not reported back.** Taking the value out of an `Expected` that holds an
error, iterating a JSON value that is not an array. `OPAL_VERIFY(condition, message)` checks such a contract in every build, and `OPAL_ASSERT`
is the same check in a debug build and nothing in a release one. The fix is in the calling code, not in a branch that handles
it.

A check that fails writes a report, runs the contract violation handler and ends the program:

```
Opal contract violation: Index out of bounds
  condition: pos < m_size
  at include/opal/container/string-view.h:115
  call stack:
    #0 Opal::StringView<char, Opal::EncodingUtf8<char> >::GetUnchecked(unsigned long long) const + 0xc1 (/app/game+0x4a8d)
    #1 /app/game+0x467d
    #2 main + 0xd2 (/app/game+0x492a)
```

The report goes to the logger, as errors in the category `Contract` whatever the log levels are set to, once a logger is in use,
and to stderr before that. `SetContractReportWriter` sends it somewhere else, a line at a time. The handler runs after the report
is written and is where to do what has to happen before the program ends:

```cpp
// Install once at startup, before other threads run. Write a crash report, flush logs, then let it abort.
Opal::SetContractViolationHandler([](const char* message) { WriteCrashReport(message); });
```

How much a line of the call stack says depends on the build. Windows names the function, file and line when the program database
is beside the executable. Linux and macOS name the functions a module exports, which for an executable means linking it with
`-rdynamic`; without it they give the module and an offset that `addr2line` and `atos` turn into a line. The web has no call
stack to give. `CaptureStackTrace` and `DescribeStackFrame` in `opal/stack-trace.h` are what the report is built from, for code
that wants a call stack of its own.

Owning pointers have an empty state of their own, so they use it. `MakeScoped`, `MakeShared`, `ScopePtr` and `SharedPtr`
come back invalid when an allocation fails, and the caller checks `IsValid()`. So does an allocator the system refuses memory:
`SystemMemoryAllocator` and `LinearAllocator` cannot move, so there is no `Create` to return one from, and the caller checks
`IsValid()` on the allocator before using it. The pointers can move, so each also has a `Create`: `ScopePtr<T>::Create` and
`SharedPtr<T>::Create` return an `Expected`, for the caller who would rather pass `OutOfMemory` on or end on it.

## Construction

Making an empty object never fails. Only filling it can.

### Default constructors never allocate

The default constructors of `DynamicArray`, `Deque`, `String`, `HashMap` and `HashSet` are `noexcept` and do not touch the
allocator beyond remembering which one to use. Room is
made by the first insertion or by `Reserve`. A struct whose members are Opal containers therefore default constructs for free,
and `= {}` member initializers are always safe:

```cpp
struct Scene
{
    Opal::DynamicArray<Entity> entities;
    Opal::HashMap<Opal::StringUtf8, Opal::u32> entity_by_name;
    Opal::Deque<Event> pending_events;
};

static_assert(std::is_nothrow_default_constructible_v<Scene>);
Scene scene = {};  // Cannot fail
```

A moved-from object is left in this same empty state, so it can be destroyed, assigned to or reused.

### What needs memory is built through Create

A constructor has no way to return a code, so no constructor allocates. A container that starts with something in it - a
capacity, a number of elements, a list, a copy of some data - is built by the static `Create`, which returns
`Expected<T, ErrorCode>`:

```cpp
auto lookup = Opal::HashMap<Opal::i32, Opal::i32>::Create(1024, &frame_allocator);
if (!lookup.HasValue())
{
    return lookup.GetError();  // ErrorCode::OutOfMemory
}

OPAL_TRY_LET(Opal::DynamicArray<Opal::i32> primes, Opal::DynamicArray<Opal::i32>::Create({2, 3, 5, 7}));
```

Where the allocation cannot fail, or the program has nothing to do but stop if it does, take the value. `GetValue` on an
`Expected` that holds an error ends the program in every build:

```cpp
Opal::DynamicArray<Opal::i32> primes = Opal::DynamicArray<Opal::i32>::Create({2, 3, 5, 7}).GetValue();
```

Or construct empty, which cannot fail, and fill through calls that return a code:

```cpp
Opal::DynamicArray<Opal::i32> values(&frame_allocator);
if (Opal::ErrorCode error = values.Reserve(1024); error != Opal::ErrorCode::Success)
{
    return error;
}
```

A string is the one container with a constructor that takes content: a literal short enough to be kept inside the string itself.
It takes no memory, so it cannot fail, and a literal too long for it does not compile:

```cpp
Opal::StringUtf8 name("player");                                              // Fits in the string, no allocation
auto path = Opal::StringUtf8::Create("assets/textures/terrain/stone.png");    // Expected<StringUtf8, ErrorCode>
```

### Types that need a resource are built through a factory

A type whose invariants need a resource to exist at all - a thread pool needs its threads - has no usable empty state. It is
built only through `Create`, which returns the error instead of a half-made object. `ThreadPool` does this with a passkey: the
constructor is public so the allocation helpers can call it, but it takes a key type only `Create` can make.

```cpp
class Device
{
    struct CreateKey
    {
        explicit CreateKey() = default;
    };

public:
    [[nodiscard]] static Opal::Expected<Opal::ScopePtr<Device>, Opal::ErrorCode> Create(const DeviceDesc& desc);

    /** Used by Create; call Create instead. */
    Device(CreateKey key, const DeviceDesc& desc);
};
```

Avoid a separate `Init` method instead. It allows an object that exists but is not ready, and every other method then has to
check for that state.

### Keep allocations visible at call sites

A function that only reads a string should take `StringViewUtf8`, not `const StringUtf8&`. A literal then converts to a view
without allocating, and a string is only built where one is actually stored. Opal's file, path, time, socket and JSON functions
take their strings this way, and so do `String`'s own `Append`, `Assign`, `Insert`, `Replace`, `ReplaceAll`, `ReplaceFirst`
and `Contains`. Those accept a view of the string they are called on, so `str.Append(str)` and
`str.Assign(StringViewUtf8(str.GetData() + 4, 5))` both work.

A view is not null-terminated. Code that hands one to a C API needing a terminator has to copy it first; Opal's file functions copy
a path into a stack buffer on Linux, so they still do not allocate.

This holds for map lookups too. A `HashMap` or `HashSet` keyed by `StringUtf8` can be searched with a view or a literal, so a
function that only looks a key up can take `StringViewUtf8` as well. To give your own key type the same lookups, specialize
`HashLookupKey` with the cheaper type it can be searched by.

## Copying

### Clone instead of copy

Resource-owning types delete their copy constructor and copy assignment. A copy is spelled out, so an expensive one is never
made by accident:

```cpp
Opal::DynamicArray<Opal::i32> moved = Opal::Move(original);   // Transfers ownership, no allocation
auto copy = moved.Clone();                                    // Deep copy, default allocator
auto copy2 = moved.Clone(&allocator);                         // Deep copy, given allocator
```

The allocator passed to `Clone` is used for the copy and handed down to every element it clones, so a cloned
`DynamicArray<StringUtf8>` keeps all of its strings in the same allocator.

### Clone returns the copy or why there is none

A copy needs memory, so `Clone` returns `Expected<T, ErrorCode>`. It stops at the first element that fails to copy and destroys
what it had already copied:

```cpp
OPAL_TRY_LET(Opal::DynamicArray<Entity> snapshot, world.entities.Clone(&snapshot_allocator));
```

Where the copy cannot fail, or the program has nothing to do but stop if it does, take the value. `GetValue` on an `Expected`
that holds an error is a broken contract and ends the program, in a release build too:

```cpp
Opal::DynamicArray<Opal::i32> defaults = k_defaults.Clone().GetValue();
```

Returning the copy costs a move: `Clone` builds it and then moves it into the `Expected`, and a container moves each element's
copy once more into its own storage. For a type that keeps its contents on the heap that is a few words, and for a short string
a few dozen bytes, beside the allocation the copy makes anyway, so it is accepted. A type whose move is as costly as the copy,
such as `InPlaceArray`, builds its copy where it is returned with `Expected(k_in_place, ...)`.

`Deque`, `DynamicArray`, `String`, `HashMap`, `HashSet`, `InPlaceArray`, `Optional`, `Variant`, `Pair` and every `ClonableBase`
type copy this way. `SharedPtr`, `JsonValue`, `Function` and the ends of a channel have a `Clone` that hands back the object
itself: it shares what they hold instead of copying it, so it cannot fail. That is deliberate. What such a type is, is a handle
to something shared, and a copy of a handle is another handle to the same thing; a container of them clones the handles. Where
a separate copy of what is shared is wanted, the code makes one from the value behind the handle.

### Opal::Clone and Opal::CloneAt

The free functions in `opal/common.h` copy a value of any type:

| Type | `Opal::Clone(value, allocator)` |
|------|---------------------------------|
| Plain data | Copies it |
| `Clone` returns an `Expected` | Returns what it returned |
| `Clone` returns the object | Returns it; never an error |

Plain data is a trivially copyable type with a copy constructor that can be called. Whether its members are public, or it has a
base class with members of its own, does not matter. It is copied as it is even when it has a `Clone` as well.

`Opal::CloneAt(destination, value, allocator)` builds the copy in storage that holds no object yet and returns an `ErrorCode`,
which is what a container wants when it fills its own memory. Generic code that copies values of a type it does not know should
call these rather than the members.

`Opal::Clonable<T>` says whether a `T` can be copied this way, and both functions require it. A type that is not plain data
satisfies it with a `Clone(AllocatorBase*) const` that returns `T` or `Expected<T, ErrorCode>`; a `Clone` that takes no
allocator, or returns something else, does not count. A container has its `Clone` only when what it holds is `Clonable`, so the
answer is right at any depth:

```cpp
static_assert(Opal::Clonable<Opal::DynamicArray<Opal::StringUtf8>>);
static_assert(!Opal::Clonable<Opal::DynamicArray<Opal::ScopePtr<int>>>);   // ScopePtr has no Clone
static_assert(!requires(const Opal::DynamicArray<Opal::ScopePtr<int>>& array) { array.Clone(); });
```

Generic code asks this before it offers a copy. A type of your own that holds values of a type parameter and clones them puts
`requires Opal::Clonable<T>` on its `Clone`, so that it answers for its elements too.

### Making your own type clonable

Inherit `ClonableBase` and list the fields. It deletes the copy operations and provides `Clone`, which copies each field with
`Opal::Clone` and stops at the first one that fails:

```cpp
#include "opal/clonable-base.h"

struct Player : Opal::ClonableBase<Player>
{
    Opal::StringUtf8 name;
    Opal::i32 score = 0;
    Opal::DynamicArray<Opal::u32> inventory;

    OPAL_CLONE_FIELDS(name, score, inventory);
};
```

The type has to be default constructible, which costs nothing when its members follow the construction rules above.

A type that writes its own `Clone` returns an `Expected` from it and passes on what its members report:

```cpp
Opal::Expected<Mesh, Opal::ErrorCode> Mesh::Clone(Opal::AllocatorBase* allocator) const
{
    Mesh copy(allocator);
    OPAL_TRY_LET(copy.m_vertices, m_vertices.Clone(allocator));
    OPAL_TRY_LET(copy.m_indices, m_indices.Clone(allocator));
    return copy;
}
```

## Allocators

Every container, and every function that returns memory, takes an optional `AllocatorBase*`, and `nullptr` means the default
allocator everywhere, `Clone` included. A container copies the elements it is given onto its own allocator. Moving hands the
allocator over with the memory: the destination of a move takes the allocator of the source. A type in your library should take an
allocator the same way and pass it on to the containers it owns. Take it through an `explicit` constructor, so that an allocator
pointer never turns into one of your objects by itself.

```cpp
class Inventory
{
public:
    explicit Inventory(Opal::AllocatorBase* allocator = nullptr) noexcept : m_items(allocator), m_counts(allocator) {}

private:
    Opal::DynamicArray<Item> m_items;
    Opal::HashMap<ItemId, Opal::u32> m_counts;
};
```

### The default allocator

There is one default allocator for the whole process, the same on every thread. `SetDefaultAllocator` replaces it and returns
the one before it; set it once at start-up, before other threads run. It is used from every thread, so it has to be thread safe.
There is no stack of defaults to push a scope's allocator onto: code that wants its memory from somewhere else names the
allocator at the call. See [memory.md](memory.md).

```cpp
const Opal::u64 mark = frame_arena.Mark();
OPAL_TRY_LET(Opal::DynamicArray<Opal::u32> visible, CollectVisible(scene, &frame_arena));  // Allocates from frame_arena
Submit(visible);
frame_arena.Reset(mark);
```

### Catching allocations that should not happen

To prove a hot path does not allocate, give the containers and calls on it a `NullAllocator`. Anything that tries to allocate
from it fails, and since everything that allocates returns a code or an `Expected`, the failure comes back as
`ErrorCode::OutOfMemory` from the call that tried.

```cpp
Opal::NullAllocator no_allocations;
Opal::DynamicArray<Particle> particles(&no_allocations);
OPAL_TRY(particles.Reserve(k_max_particles));   // fails: reserve up front with a real allocator instead
```

A test can also make a `NullAllocator` the default for its length, to catch what allocates through the default. That affects
every thread, so do it only where no other thread runs.

## Exceptions Off

Opal throws no exceptions and has no option about them. It builds the same with `-fno-exceptions` (`/EHs-c-` on MSVC) as
without, and the public API is the same either way, so compile it the way the rest of your program is compiled.

Opal does not catch exceptions either. A constructor passed to `Opal::New` must not throw: the storage taken for the object would
leak. A test can install a contract violation handler that throws, in order to check that a contract is enforced: Opal's own tests
do that, so they are built with exceptions.

## Shared Library

Opal can be one shared library for a whole process, so that every module sees one default allocator, logger and contract
violation handler: put the `Opal` module in a `SharedLibrary` target of your own. Most of Opal is templates and inline code that
your modules compile themselves, so the shared build shares state, not a stable interface: rebuild every module when Opal changes, and build them all with the same `NDEBUG` and profiling settings as
the library. A module built another way does not link, and the missing symbol names the setting that differs.

Load the library once and keep it for the life of the process. Close thread pools and task queues before `main` returns rather
than in a static destructor of another module, which would join their workers while the loader holds its lock.

With `profiler=tracy` that library also holds the one Tracy client, and the markers of every module record to it. See
[CPU profiling](profiling.md#opal-as-a-shared-library).

## Checklist for a New Type

- [ ] Default constructor is `noexcept`, takes an optional `AllocatorBase*` and does not allocate.
- [ ] Move constructor and move assignment are `noexcept` and leave the source in the default-constructed state.
- [ ] Copy constructor and copy assignment are deleted.
- [ ] `Clone(AllocatorBase* = nullptr)` exists and returns `Expected<T, ErrorCode>`, with `requires Opal::Clonable<T>` on it
      when the type clones values of a type parameter. `ClonableBase` with `OPAL_CLONE_FIELDS`
  gives it.
- [ ] No constructor allocates. What needs memory to be built comes from a static `Create` returning `Expected<T, ErrorCode>`.
- [ ] Operations that can run out of memory return `ErrorCode` or `Expected`. They do not throw.
- [ ] A mutator that fails part way undoes what it did, with a scope guard, or says what it leaves.
- [ ] A broken precondition goes through `OPAL_VERIFY` (every build) or `OPAL_ASSERT` (debug only), not an error code.
- [ ] A type that cannot exist without a resource is built only through `Create`, with no `Init` method.
- [ ] Read-only string parameters are `StringViewUtf8`.
