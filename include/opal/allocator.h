#pragma once

#include <utility>
#include <new>

#include "assert.h"
#include "container/ref.h"
#include "exceptions.h"
#include "opal/error-codes.h"
#include "opal/types.h"

namespace Opal
{

struct AllocatorBase
{
    AllocatorBase(const char* debug_name) : m_debug_name(debug_name) {}
    virtual ~AllocatorBase() = default;

    /**
     * Allocate a block of memory.
     * @param size Number of bytes to allocate.
     * @param alignment Required alignment of the returned address.
     * @return Address of the block, or nullptr when the allocation could not be satisfied. Running out of memory is an ordinary
     *         outcome for a budgeted allocator and is never reported as an exception.
     */
    virtual void* Alloc(u64 size, u64 alignment) = 0;
    virtual void Free(void* ptr) = 0;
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
struct SystemMemoryAllocator : public AllocatorBase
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
    ~SystemMemoryAllocator() override;

    /** @return False when the address space could not be reserved, in which case the allocator never has memory to give. */
    [[nodiscard]] bool IsValid() const { return m_memory != nullptr; }

    void* Alloc(u64 size, u64 alignment) override;
    void Free(void* ptr) override;

    [[nodiscard]] bool IsThreadSafe() const override { return false; }

    /**
     * Make more of the reserved address space usable.
     * @param size Number of bytes to commit, rounded up to a whole number of pages.
     * @return ErrorCode::Success, or ErrorCode::OutOfMemory when the reservation is exhausted or the OS refuses the commit.
     */
    [[nodiscard]] ErrorCode Commit(u64 size);

    void Reset();

    u64 GetCommitedSize() const { return m_commited_size; }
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
struct MallocAllocator final : public AllocatorBase
{
    MallocAllocator() : AllocatorBase("MallocAllocator") {}
    MallocAllocator(const MallocAllocator& other) = default;
    MallocAllocator(MallocAllocator&& other) = default;

    ~MallocAllocator() override = default;

    MallocAllocator& operator=(const MallocAllocator& other) = default;
    MallocAllocator& operator=(MallocAllocator&& other) = default;

    bool operator==(const MallocAllocator&) const { return true; }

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

    bool operator==(const NullAllocator&) const { return true; }

    void* Alloc(u64, u64) override { return nullptr; }
    void Free(void*) override {}

    [[nodiscard]] bool IsThreadSafe() const override { return false; }

    [[nodiscard]] const char* GetName() const override { return "NullAllocator"; }
};

struct LinearAllocator final : public AllocatorBase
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

    LinearAllocator& operator=(const LinearAllocator& other) = default;
    LinearAllocator& operator=(LinearAllocator&& other) = default;

    bool operator==(const LinearAllocator& other) const;

    void* Alloc(u64 size, u64 alignment) override;
    void Free(void* ptr) override;

    /** @return False when the memory could not be reserved, in which case the allocator never has memory to give. */
    [[nodiscard]] bool IsValid() const { return m_system_allocator.IsValid(); }

    u64 Mark() const { return m_offset; }
    void Reset();
    void Reset(u64 position);

    [[nodiscard]] bool IsThreadSafe() const override { return false; }

private:
    SystemMemoryAllocator m_system_allocator;
    void* m_memory;
    u64 m_commit_step_size = 0;
    u64 m_offset = 0;
    u64 m_size = 0;
};

/**
 * Get the pointer to the default allocator. This allocator should be used for long lived data.
 * @note The stack is per thread. A thread that has pushed nothing gets a system provided allocator.
 * @return Pointer to the default allocator. Never nullptr.
 */
AllocatorBase* GetDefaultAllocator();

/**
 * Push desired allocator to be new default allocator on the calling thread.
 * @param allocator Pointer to the allocator. Must not be nullptr.
 */
void PushDefaultAllocator(AllocatorBase* allocator);

/**
 * Remove allocator from the top of the stack. Must be matched with a PushDefaultAllocator on the same thread; the system provided
 * allocator at the bottom cannot be popped.
 */
void PopDefaultAllocator();

/**
 * Get default scratch allocator. This allocator should be used for short-lived allocations, usually inside a function span. Deallocation
 * is not possible, and it can only be reset.
 * @note Unlike the default allocator, there is no system provided scratch allocator. The calling thread must have pushed one.
 * @return Pointer to a scratch allocator.
 */
LinearAllocator* GetScratchAllocator();

/**
 * Push desired allocator to be new scratch allocator on the calling thread.
 * @param allocator New allocator. Must not be nullptr.
 */
void PushScratchAllocator(LinearAllocator* allocator);

/**
 * Remove allocator from top of the scratch allocator stack. Must be matched with a PushScratchAllocator on the same thread.
 */
void PopScratchAllocator();

/**
 * Reset current scratch allocator. The calling thread must have pushed one.
 */
void ResetScratchAllocator();

struct ScratchAsDefault
{
    ScratchAsDefault(bool should_reset_on_destroy = true);
    ~ScratchAsDefault();

private:
    bool m_should_reset_on_destroy = true;
    u64 m_mark = 0;
    LinearAllocator* m_allocator = nullptr;
};

struct PushDefault
{
    PushDefault(AllocatorBase* allocator);
    ~PushDefault();
};

struct PushScratch
{
    PushScratch(LinearAllocator* allocator);
    ~PushScratch();
};

/**
 * Allocate and construct a single object.
 * @param allocator Allocator used for the object's storage. Must not be null.
 * @param args Arguments forwarded to T's constructor.
 * @return Pointer to the constructed object, or nullptr when the allocator could not supply storage.
 */
template <typename T, class... Args>
T* New(AllocatorBase* allocator, Args&&... args)
{
    OPAL_VERIFY(allocator != nullptr, "Allocator can not be null");
    void* memory = allocator->Alloc(sizeof(T), alignof(T));
    if (memory == nullptr) [[unlikely]]
    {
        return nullptr;
    }
#if defined(OPAL_EXCEPTIONS)
    // T is arbitrary, so its constructor may still throw even though nothing in this library does. Give the storage back rather
    // than leak it, and let the exception carry on.
    try
    {
        return new (memory) T(std::forward<Args>(args)...);
    } catch (...)
    {
        allocator->Free(memory);
        throw;
    }
#else
    return new (memory) T(std::forward<Args>(args)...);
#endif
}

/**
 * Allocate and construct a single object with an explicit alignment.
 * @param allocator Allocator used for the object's storage. Must not be null.
 * @param args Arguments forwarded to T's constructor.
 * @return Pointer to the constructed object, or nullptr when the allocator could not supply storage.
 */
template <typename T, u32 Alignment, class... Args>
T* New(AllocatorBase* allocator, Args&&... args)
{
    OPAL_VERIFY(allocator != nullptr, "Allocator can not be null");
    void* memory = allocator->Alloc(sizeof(T), Alignment);
    if (memory == nullptr) [[unlikely]]
    {
        return nullptr;
    }
#if defined(OPAL_EXCEPTIONS)
    // T is arbitrary, so its constructor may still throw even though nothing in this library does. Give the storage back rather
    // than leak it, and let the exception carry on.
    try
    {
        return new (memory) T(std::forward<Args>(args)...);
    } catch (...)
    {
        allocator->Free(memory);
        throw;
    }
#else
    return new (memory) T(std::forward<Args>(args)...);
#endif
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
    OPAL_ASSERT(allocator != nullptr, "Allocator must not be null!");
    ptr->~T();
    allocator->Free(ptr);
}

}  // namespace Opal