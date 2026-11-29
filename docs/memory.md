# Memory Management

Header: `opal/allocator.h`

Opal uses a pluggable allocator architecture where every container, and every function that returns memory, accepts an optional
`AllocatorBase*`. Null means the default allocator, which is one setting for the whole process.

## AllocatorBase

Abstract base class for all allocators. Every allocator takes a `debug_name` string in its constructor.

```cpp
struct AllocatorBase
{
    AllocatorBase(const char* debug_name);
    virtual void* Alloc(u64 size, u64 alignment) = 0;
    virtual void Free(void* ptr) = 0;
    virtual bool Resize(void* ptr, u64 old_size, u64 new_size);  // Returns false unless overridden
    virtual bool IsThreadSafe() const = 0;
    virtual const char* GetName() const;  // Returns m_debug_name
};
```

`Alloc` takes a size of zero as one, so every block has an address of its own, and an alignment that is not a power of two is a
contract violation. It returns `nullptr` when there is no memory to give.

`Resize` changes the size of a block without moving it and returns whether it did. An allocator that cannot do that keeps the
default, which refuses, and loses nothing: `DynamicArray` and `String` ask before they grow, shrink or are reserved, and take a new
block and free the old one when they are refused. Of the allocators here only `LinearAllocator` resizes.

## Allocator Hierarchy

```
AllocatorBase (pure virtual)
 +-- MallocAllocator       Stateless, thread-safe, wraps aligned malloc/free
 +-- SystemMemoryAllocator  Reserve/commit via VirtualAlloc/mmap, not thread-safe
 +-- LinearAllocator        Bump allocator backed by SystemMemoryAllocator, not thread-safe
 +-- NullAllocator          Always fails to allocate, thread-safe
 +-- SmallBlockAllocator    Per-thread caches of small blocks, thread-safe
```

### MallocAllocator

General-purpose heap allocator. Thread-safe. All instances are equivalent. Uses `_aligned_malloc`/`_aligned_free` on Windows, `aligned_alloc`/`free` on Linux.
In case that user doesn't provide a default stack, system provides an instance of MallocAllocator. The debug name is always `"MallocAllocator"`.

### SystemMemoryAllocator

Reserves a virtual address range upfront (`VirtualAlloc` with `MEM_RESERVE` on Windows, `mmap` with `PROT_NONE` on Linux), then commits pages on demand. Not thread-safe. Used internally by `LinearAllocator` as its backing store. Allocations are page-aligned, so an alignment larger than a page is a contract violation. `Free` is a no-op.

Configuration via `SystemMemoryAllocatorDesc`:

| Field                      | Default        | Description                                       |
|----------------------------|----------------|---------------------------------------------------|
| `bytes_to_reserve`         | `OPAL_MB(1)`   | Virtual address space to reserve (must be > 0)    |
| `bytes_to_initially_alloc` | `OPAL_KB(100)` | Pages committed at construction                   |
| `commit_step_size`         | `OPAL_KB(100)` | Minimum commit granularity for on-demand commits  |

Additional API:

| Method              | Description                                                            |
|---------------------|------------------------------------------------------------------------|
| `Commit(u64 size)`  | Manually commit additional pages, returns `ErrorCode::OutOfMemory` on failure |
| `Decommit(u64 size_to_keep)` | Give back to the system what is committed past `size_to_keep`, never what `Alloc` handed out; returns `ErrorCode::OSFailure` if the OS refuses. Gives nothing back on the web |
| `Reset()`           | Reset the offset to 0 (no decommit)     |
| `GetCommitedSize()` | Total bytes currently committed          |
| `GetPageSize()`     | OS page size                             |
| `GetMemory()`       | Pointer to the reserved memory region    |

### LinearAllocator

Bump/arena allocator. Not thread-safe. Non-copyable, non-movable. Backed by an internal `SystemMemoryAllocator`. Allocations advance a pointer with proper alignment. `Free` is a no-op. Memory is reclaimed in bulk via `Reset()` or `Reset(position)` using `Mark()`/`Reset()` pairs. A position past what is allocated, which a mark taken before an earlier reset can be, is a contract violation.

When an allocation exceeds the currently committed region, additional pages are committed automatically via the backing `SystemMemoryAllocator`.

`Resize` grows or shrinks the block allocated last, so the next allocation starts where that block now ends. An array or a string
that is the last thing allocated from the arena therefore grows where it is and leaves no outgrown buffers behind it. With another
block allocated after it, it moves to a new block as it would on any other allocator, and the old one stays taken until the arena
is reset. Any other block can be made smaller, which gives nothing back, and cannot be made larger.

```cpp
LinearAllocator arena("Temp", {.bytes_to_reserve = OPAL_MB(64),
                                .bytes_to_initially_alloc = OPAL_MB(1),
                                .commit_step_size = OPAL_MB(1)});
void* a = arena.Alloc(256, 8);
void* b = arena.Alloc(512, 16);

u64 mark = arena.Mark();
void* c = arena.Alloc(128, 8);
arena.Reset(mark);  // c is now invalid, a and b are still valid

arena.Reset();  // All allocations invalidated
```

`LinearAllocatorScope` is the `Mark()`/`Reset()` pair as an object: it takes the mark when it is made and resets to it when it goes
out of scope.

```cpp
{
    LinearAllocatorScope scope(arena);
    DynamicArray<u32> visible(&arena);
    // ...
}  // Everything allocated from arena inside the braces is given back
```

`Reset` keeps the memory committed, which is what a frame allocator wants: the next frame takes the same pages without asking the
system for them. An arena that was full once and will not be again holds on to all of that, until `Trim()` gives the memory past
what is allocated back to the system. It is committed again as allocations need it.

```cpp
arena.Reset();
ErrorCode error = arena.Trim();  // ErrorCode::OSFailure if the OS refuses, in which case nothing is given back
```

### NullAllocator

Returns `nullptr` from every `Alloc`. `Free` is a no-op. Thread-safe, since it has no state. Useful for containers that should never allocate (e.g. moved-from state), and for exercising the out-of-memory path in tests. The debug name is always `"NullAllocator"`.

### SmallBlockAllocator

Header: `opal/small-block-allocator.h`

Thread-safe allocator for small blocks that are often freed on a different thread from the one that allocated them: tasks posted
to a `ThreadPool`, the state of their futures, messages handed between threads. Each thread allocates from a cache of its own, so
allocating and freeing on the same thread takes no lock and no atomic operation. A block freed on another thread goes back to the
cache it came from, in batches, without contending with that thread's allocations.

Blocks of up to `k_max_block_size` (512) bytes aligned to at most `k_max_alignment` (64) are served from the caches. Anything larger
or more aligned is passed straight to the upstream allocator.

```cpp
Opal::SmallBlockAllocator allocator;                        // Upstream: the default allocator, which must be thread safe
auto pool = Opal::ThreadPool::Create(8, 128, &allocator);   // Tasks and futures now come from the caches
```

Construction does not allocate. Memory is taken from upstream in 64 KiB pages as threads start allocating, and is kept for reuse
until the allocator is destroyed rather than handed back as soon as it is free, so the footprint follows the peak number of live
blocks. When a thread exits, its cache passes to the next thread that starts allocating; what the exiting thread allocates after
that, from a destructor of its own thread-local data, comes straight from upstream. Every block must be freed before the
allocator is destroyed, and no thread may use it during destruction. A thread that used an allocator may outlive it.

## The Default Allocator

Wherever an allocator can be given and null is, the default allocator is used. There is one for the whole process, the same on
every thread, and it starts as a `MallocAllocator`.

| Function                                 | Description                                                                          |
|------------------------------------------|--------------------------------------------------------------------------------------|
| `GetDefaultAllocator()`                  | The default allocator. Never null.                                                   |
| `SetDefaultAllocator(AllocatorBase*)`    | Make an allocator the default and return the one before it. Null goes back to the one the process started with. |

```cpp
Opal::SmallBlockAllocator heap;
Opal::SetDefaultAllocator(&heap);                // every thread now allocates from heap by default
Opal::DynamicArray<int> numbers;                 // on heap
Opal::DynamicArray<int> frame_data(&frame_arena);// on frame_arena, named at the call
```

The default is used from every thread, so it has to be thread safe: setting one that is not is a contract violation. Set it at
start-up, before other threads run, and keep it alive for as long as anything may use it. What was allocated before a change
keeps the allocator it came from.

There is no stack of defaults and no scratch allocator behind the scenes. Short-lived or per-frame data goes on an allocator the
code names, usually a `LinearAllocator` that is reset with `Mark()` and `Reset()`:

```cpp
const Opal::u64 mark = frame_arena.Mark();
Opal::StringUtf8 label = Opal::Format(&frame_arena, "Frame {}", frame_index).GetValue();
// ...
frame_arena.Reset(mark);
```

## Container Integration

Every container (`DynamicArray`, `String`, `HashMap`, etc.) stores an `AllocatorBase*` member:

```cpp
// Explicit allocator. The constructor is explicit, so an allocator never turns into a container by itself.
DynamicArray<int> arr(&my_allocator);

// The default allocator
DynamicArray<int> arr;

// Change allocator at runtime (copies data to new allocator's memory)
arr.SetAllocator(&other_allocator);
```

**Clone** copies onto the allocator it is given, and null means the default, as everywhere else:
```cpp
auto copy = original.Clone();                            // copy uses the default allocator
auto copy = original.Clone(&my_alloc);                   // copy uses my_alloc
auto copy = original.Clone(&original.GetAllocator());    // copy uses the allocator of original
```

A container copies elements it is given - `PushBack` of a copy, `Resize` and `Assign` with a value, `Append` - onto its own
allocator.

**Move constructors** transfer the source's allocator (zero-copy ownership transfer).

## Object-Level Allocation

`New<T>` and `Delete<T>` wrap placement new / explicit destructor + free:

```cpp
auto* obj = Opal::New<MyClass>(allocator, arg1, arg2);
Opal::Delete(allocator, obj);

// With explicit alignment
auto* aligned = Opal::New<MyClass, 64>(allocator, arg1);
```

A `nullptr` allocator means the default one, for `New` as for `Delete`. `New` returns `nullptr` when the allocator has no memory.

---

## Pattern Analysis

### What works well

**1. One default, named allocators everywhere else.** A process sets its default once. Code that wants another allocator - a
per-frame or per-system arena - names it at the call, so a line of code shows where its memory comes from.

**2. Non-null guarantee.** Every container's `m_allocator` is guaranteed non-null after construction. The fallback to `GetDefaultAllocator()` eliminates null-checks in the hot path (Alloc/Free).

**3. Clean separation of allocation strategies.** `MallocAllocator` for general use, `LinearAllocator` for scratch, `SystemMemoryAllocator` as a building block. Each has clear ownership semantics.

**4. Mark/Reset on LinearAllocator.** Enables nested scratch scopes:
```cpp
u64 mark = arena.Mark();
// do work with temporary allocations...
arena.Reset(mark);
```

**5. Explicit ownership.** The user creates and owns the allocators, and sets the default once. Allocator lifetimes are clear.

### Areas for improvement

**1. No ownership tracking or leak detection.**

There's no way to know how many live allocations exist from a given allocator, or to detect leaks when an allocator is destroyed. A simple allocation counter in debug builds would catch common mistakes.

**2. Copy/move assignment allocator semantics differ across containers.**

The move assignment in `DynamicArray` unconditionally takes the source allocator. But the copy assignment only copies data if the allocators differ, and takes the source allocator. This is a valid design but it's not documented, and getting it wrong has caused bugs (per commit history: "Fix move assignment to assign allocator as well", "Fix move constructor where receiving string has nullptr allocator").

### Potential additions to consider

| Feature | Purpose |
|---------|---------|
| Debug allocation counters | Leak detection per allocator |
| Allocator stats/profiling | Track peak usage, allocation count, fragmentation |