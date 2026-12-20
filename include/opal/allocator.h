#pragma once

#include <utility>
#include <new>

#include "assert.h"
#include "container/ref.h"
#include "opal/error-codes.h"
#include "opal/export.h"
#include "opal/types.h"

OPAL_START_EXPORTED_TYPES

namespace Opal
{

struct OPAL_API AllocatorBase
{
    AllocatorBase(const char* debug_name) : m_debug_name(debug_name) {}
    virtual ~AllocatorBase() = default;

    /**
     * Allocate a block of memory.
     * @param size Number of bytes to allocate. Zero is taken as one, so that every block has an address of its own.
     * @param alignment Required alignment of the returned address. Anything but a power of two is a contract violation.
     * @return Address of the block, or nullptr when the allocation could not be satisfied. Running out of memory is an ordinary
     *         outcome for a budgeted allocator.
     */
    virtual void* Alloc(u64 size, u64 alignment) = 0;
    virtual void Free(void* ptr) = 0;

    /**
     * Change the size of a block without moving it. A caller that is refused allocates a new block and frees this one, so an
     * allocator that cannot do this loses nothing by not overriding it.
     * @param ptr Block this allocator handed out. Not null.
     * @param old_size Size in bytes the block was allocated with, or was last resized to.
     * @param new_size Size in bytes it should have. Its alignment stays what it was.
     * @return True when the block now has `new_size` bytes at the same address, with the bytes it had before. False when that
     *         could not be done, in which case the block is as it was.
     */
    [[nodiscard]] virtual bool Resize(void* ptr, u64 old_size, u64 new_size);

    [[nodiscard]] virtual bool IsThreadSafe() const = 0;
    [[nodiscard]] virtual const char* GetName() const { return m_debug_name; }

protected:
    const char* m_debug_name = nullptr;
};

struct SystemMemoryAllocatorDesc
{
    u64 bytes_to_reserve = OPAL_MB(1);
    u64 bytes_to_initially_alloc = OPAL_KB(100);
    // Whenever more memory needs to be commited this amount will be commited unless required
    // size is larger then that size will be commited.
    u64 commit_step_size = OPAL_KB(100);
};

/**
 * Allocator that has access to the system memory and is mostly used as a part of other allocators.
 */
struct OPAL_API SystemMemoryAllocator : public AllocatorBase
{
    /**
     * Reserves address space and commits the first part of it. When the system refuses the reservation the allocator is left
     * invalid and holds no memory: every Alloc returns nullptr and every Commit ErrorCode::OutOfMemory. When it refuses only the
     * first commit, the allocator is valid with nothing committed, and commits again on the first Alloc.
     * @param debug_name Name reported by GetName. Not copied.
     * @param desc Sizes to reserve and commit. Reserving nothing, or committing more up front than is reserved, is a contract
     * violation.
     */
    SystemMemoryAllocator(const char* debug_name, const SystemMemoryAllocatorDesc& desc = {});
    SystemMemoryAllocator(const SystemMemoryAllocator& other) = delete;
    SystemMemoryAllocator(SystemMemoryAllocator&& other) = delete;

    ~SystemMemoryAllocator() override;

    SystemMemoryAllocator& operator=(const SystemMemoryAllocator& other) = delete;
    SystemMemoryAllocator& operator=(SystemMemoryAllocator&& other) = delete;

    /** @return False when the address space could not be reserved, in which case the allocator never has memory to give. */
    [[nodiscard]] bool IsValid() const { return m_memory != nullptr; }

    /**
     * Allocate whole pages.
     * @param size Number of bytes, rounded up to a whole number of pages.
     * @param alignment Required alignment. Every block starts on a page, so one larger than a page is a contract violation.
     * @return Address of the block, or nullptr when the reservation is exhausted or the OS refuses to commit.
     */
    void* Alloc(u64 size, u64 alignment) override;
    void Free(void* ptr) override;

    [[nodiscard]] bool IsThreadSafe() const override { return false; }

    /**
     * Make more of the reserved address space usable.
     * @param size Number of bytes to commit, rounded up to a whole number of pages.
     * @return ErrorCode::Success, or ErrorCode::OutOfMemory when the reservation is exhausted or the OS refuses the commit.
     */
    [[nodiscard]] ErrorCode Commit(u64 size);

    /**
     * Give committed memory back to the system. It stays reserved, reads as zero once it is committed again, and what Alloc has
     * handed out is never given back. On the web nothing is given back, since the memory there cannot be.
     * @param size_to_keep Number of bytes from the start of the reservation to keep committed, rounded up to whole pages.
     * @return ErrorCode::Success, or ErrorCode::OSFailure when the OS refuses, in which case nothing is given back.
     */
    [[nodiscard]] ErrorCode Decommit(u64 size_to_keep);

    void Reset();

    u64 GetCommitedSize() const { return m_commited_size; }
    /** @return How much address space is reserved, which is as much as can ever be committed. Zero when the allocator is invalid. */
    u64 GetReservedSize() const { return m_reserved_size; }
    u64 GetPageSize() const { return m_page_size; }
    void* GetMemory() const { return m_memory; }

protected:
    void* m_memory = nullptr;
    u64 m_reserved_size = 0;
    u64 m_commited_size = 0;
    u64 m_commit_step_size = 0;
    u64 m_offset = 0;
    u64 m_allocation_granularity = 0;
    u64 m_page_size = 0;
};

/**
 * Stateless allocator that uses system's malloc and free API.
 */
struct OPAL_API MallocAllocator final : public AllocatorBase
{
    MallocAllocator() : AllocatorBase("MallocAllocator") {}
    MallocAllocator(const MallocAllocator& other) = default;
    MallocAllocator(MallocAllocator&& other) = default;

    ~MallocAllocator() override = default;

    MallocAllocator& operator=(const MallocAllocator& other) = default;
    MallocAllocator& operator=(MallocAllocator&& other) = default;

    void* Alloc(u64 size, u64 alignment) override;
    void Free(void* ptr) override;

    [[nodiscard]] bool IsThreadSafe() const override { return true; }

    [[nodiscard]] const char* GetName() const override { return "MallocAllocator"; }
};

struct NullAllocator final : public AllocatorBase
{
    NullAllocator() : AllocatorBase("NullAllocator") {}
    NullAllocator(const NullAllocator& other) = default;
    NullAllocator(NullAllocator&& other) = default;

    ~NullAllocator() override = default;

    NullAllocator& operator=(const NullAllocator& other) = default;
    NullAllocator& operator=(NullAllocator&& other) = default;

    void* Alloc(u64, u64) override { return nullptr; }
    void Free(void*) override {}

    [[nodiscard]] bool IsThreadSafe() const override { return true; }

    [[nodiscard]] const char* GetName() const override { return "NullAllocator"; }
};

struct OPAL_API LinearAllocator final : public AllocatorBase
{
    /**
     * Reserves the memory the allocator hands out. When the system refuses it the allocator is left invalid: every Alloc returns
     * nullptr.
     * @param debug_name Name reported by GetName. Not copied.
     * @param desc Sizes to reserve and commit. Reserving nothing, or committing more up front than is reserved, is a contract
     * violation.
     */
    explicit LinearAllocator(const char* debug_name, const SystemMemoryAllocatorDesc& desc = {});
    LinearAllocator(const LinearAllocator& other) = delete;
    LinearAllocator(LinearAllocator&& other) = delete;

    ~LinearAllocator() override;

    LinearAllocator& operator=(const LinearAllocator& other) = delete;
    LinearAllocator& operator=(LinearAllocator&& other) = delete;

    void* Alloc(u64 size, u64 alignment) override;
    void Free(void* ptr) override;

    /**
     * Grows or shrinks the block allocated last, so that the next allocation starts where it now ends. Any other block can be
     * made smaller, which gives nothing back, and cannot be made larger.
     */
    [[nodiscard]] bool Resize(void* ptr, u64 old_size, u64 new_size) override;

    /** @return False when the memory could not be reserved, in which case the allocator never has memory to give. */
    [[nodiscard]] bool IsValid() const { return m_system_allocator.IsValid(); }

    /** @return Where the next allocation starts, to hand to Reset later. */
    u64 Mark() const { return m_offset; }

    /** Give back everything allocated so far. The memory stays committed, for the allocations that follow; see Trim. */
    void Reset();

    /**
     * Give back everything allocated since a mark was taken.
     * @param position Value Mark returned earlier. One past what is allocated now, which a mark taken before an earlier Reset can be,
     * is a contract violation.
     */
    void Reset(u64 position);

    /**
     * Give the memory past what is allocated back to the system, so that an allocator which was once full does not hold on to
     * all of it. It is committed again as allocations need it. On the web nothing is given back.
     * @return ErrorCode::Success, or ErrorCode::OSFailure when the OS refuses, in which case nothing is given back.
     */
    [[nodiscard]] ErrorCode Trim();

    [[nodiscard]] bool IsThreadSafe() const override { return false; }

private:
    /** Commit what it takes for the first `end_offset` bytes to be usable. @return False when the system refuses. */
    bool CommitUpTo(u64 end_offset);

    SystemMemoryAllocator m_system_allocator;
    void* m_memory;
    u64 m_commit_step_size = 0;
    u64 m_offset = 0;
    u64 m_size = 0;
};

/**
 * Gives back, when it goes out of scope, everything allocated from a linear allocator since the scope was made. Nothing allocated
 * from it in between may be used after that. Resetting the allocator to before the scope while the scope is alive is a contract
 * violation when the scope ends.
 */
class LinearAllocatorScope
{
public:
    explicit LinearAllocatorScope(LinearAllocator& allocator) : m_allocator(allocator), m_mark(allocator.Mark()) {}
    ~LinearAllocatorScope() { m_allocator.Reset(m_mark); }

    LinearAllocatorScope(const LinearAllocatorScope&) = delete;
    LinearAllocatorScope& operator=(const LinearAllocatorScope&) = delete;

private:
    LinearAllocator& m_allocator;
    u64 m_mark = 0;
};

/**
 * Get the default allocator: the one used wherever an allocator can be given and null was. There is one for the whole process,
 * and it starts as one that takes memory from the system heap.
 * @return The default allocator. Never null.
 */
OPAL_API AllocatorBase* GetDefaultAllocator();

/**
 * Make an allocator the default for the whole process, from every thread. What was allocated before keeps the allocator it came
 * from; only what is allocated from now on uses the new one.
 * @param allocator Allocator to use from now on, or null to go back to the one the process started with. Must be thread safe, and
 * must outlive every use of it as the default.
 * @return The default before this call.
 */
OPAL_API AllocatorBase* SetDefaultAllocator(AllocatorBase* allocator);

namespace Impl
{
/**
 * Constructs a T in memory taken from the allocator. T is a caller's type, so its constructor may throw even though nothing in
 * this library does: where the compiler has exceptions, the memory is then given back and the exception carries on.
 */
template <typename T, class... Args>
T* ConstructIn(AllocatorBase* allocator, void* memory, Args&&... args)
{
#if defined(__cpp_exceptions) || defined(__EXCEPTIONS) || defined(_CPPUNWIND)
    try
    {
        return new (memory) T(std::forward<Args>(args)...);
    } catch (...)
    {
        allocator->Free(memory);
        throw;
    }
#else
    (void)allocator;
    return new (memory) T(std::forward<Args>(args)...);
#endif
}
}  // namespace Impl

/**
 * Allocate and construct a single object.
 * @param allocator Allocator used for the object's storage. If nullptr, the default allocator is used.
 * @param args Arguments forwarded to T's constructor.
 * @return Pointer to the constructed object, or nullptr when the allocator could not supply storage.
 */
template <typename T, class... Args>
T* New(AllocatorBase* allocator, Args&&... args)
{
    if (allocator == nullptr)
    {
        allocator = GetDefaultAllocator();
    }
    void* memory = allocator->Alloc(sizeof(T), alignof(T));
    if (memory == nullptr) [[unlikely]]
    {
        return nullptr;
    }
    return Impl::ConstructIn<T>(allocator, memory, std::forward<Args>(args)...);
}

/**
 * Allocate and construct a single object with an explicit alignment.
 * @param allocator Allocator used for the object's storage. If nullptr, the default allocator is used.
 * @param args Arguments forwarded to T's constructor.
 * @return Pointer to the constructed object, or nullptr when the allocator could not supply storage.
 */
template <typename T, u32 Alignment, class... Args>
T* New(AllocatorBase* allocator, Args&&... args)
{
    if (allocator == nullptr)
    {
        allocator = GetDefaultAllocator();
    }
    void* memory = allocator->Alloc(sizeof(T), Alignment);
    if (memory == nullptr) [[unlikely]]
    {
        return nullptr;
    }
    return Impl::ConstructIn<T>(allocator, memory, std::forward<Args>(args)...);
}

/**
 * Destroy a single object and return its storage.
 * @param allocator Allocator that supplied the object's storage. If nullptr, the default allocator is used.
 * @param ptr Object to destroy. Deleting nullptr does nothing.
 */
template <typename T>
void Delete(AllocatorBase* allocator, T* ptr)
{
    if (ptr == nullptr)
    {
        return;
    }
    if (allocator == nullptr)
    {
        allocator = GetDefaultAllocator();
    }
    ptr->~T();
    allocator->Free(ptr);
}

namespace Impl
{
/** Destroys an object made with New<T> given only its address, for owners that hold it through a base class. */
using DestroyFunction = void (*)(AllocatorBase* allocator, void* object);

template <typename T>
void DestroyAs(AllocatorBase* allocator, void* object)
{
    Delete(allocator, static_cast<T*>(object));
}
}  // namespace Impl

}  // namespace Opal

OPAL_END_EXPORTED_TYPES
