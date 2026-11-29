#include "opal/allocator.h"

#include <stdlib.h>

#include "opal/bit.h"
#include "opal/casts.h"
#include "opal/math-base.h"
#include "opal/os-error.h"
#include "opal/threading/atomic.h"

#if defined(OPAL_PLATFORM_WINDOWS)
#include <Windows.h>
#include <malloc.h>
#elif defined(OPAL_PLATFORM_POSIX)
#include <sys/mman.h>
#include <unistd.h>
#endif

#include "opal/assert.h"

bool Opal::AllocatorBase::Resize(void*, u64, u64)
{
    return false;
}

Opal::SystemMemoryAllocator::SystemMemoryAllocator(const char* debug_name, const SystemMemoryAllocatorDesc& desc)
    : AllocatorBase(debug_name)
{
    OPAL_VERIFY(desc.bytes_to_reserve != 0, "A system memory allocator has to reserve some memory");
    OPAL_VERIFY(desc.bytes_to_initially_alloc <= desc.bytes_to_reserve, "More memory is to be committed up front than is reserved");
    m_reserved_size = desc.bytes_to_reserve;
    m_commit_step_size = desc.commit_step_size;

#if defined(OPAL_PLATFORM_WINDOWS)
    SYSTEM_INFO sys_info;
    GetSystemInfo(&sys_info);

    m_allocation_granularity = sys_info.dwAllocationGranularity;
    m_page_size = sys_info.dwPageSize;
    if (m_reserved_size % m_allocation_granularity != 0)
    {
        m_reserved_size += m_allocation_granularity - (m_reserved_size % m_allocation_granularity);
    }
    m_memory = VirtualAlloc(nullptr, m_reserved_size, MEM_RESERVE, PAGE_NOACCESS);
    if (m_memory == nullptr)
    {
        m_reserved_size = 0;
        return;
    }
#elif defined(OPAL_PLATFORM_POSIX)
    const i64 page_size = sysconf(_SC_PAGESIZE);
    m_page_size = Narrow<u64>(page_size);
    m_allocation_granularity = Narrow<u64>(page_size);
    if (m_reserved_size % m_allocation_granularity != 0)
    {
        m_reserved_size += m_allocation_granularity - (m_reserved_size % m_allocation_granularity);
    }
    m_memory = mmap(nullptr, m_reserved_size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE, -1, 0);
    if (m_memory == MAP_FAILED)
    {
        m_memory = nullptr;
        m_reserved_size = 0;
        return;
    }
#else
#error "Platform not supported"
#endif
    if (desc.bytes_to_initially_alloc > 0)
    {
        (void)Commit(desc.bytes_to_initially_alloc);
    }
}

Opal::SystemMemoryAllocator::~SystemMemoryAllocator()
{
    if (m_memory == nullptr)
    {
        return;
    }
#if defined(OPAL_PLATFORM_WINDOWS)
    VirtualFree(m_memory, 0, MEM_RELEASE);
#elif defined(OPAL_PLATFORM_POSIX)
    munmap(m_memory, m_reserved_size);
#else
#error "Platform not supported"
#endif
}

void* Opal::SystemMemoryAllocator::Alloc(u64 size, u64 alignment)
{
    OPAL_VERIFY(IsPowerOfTwo(alignment), "Alignment has to be a power of two");
    OPAL_VERIFY(alignment <= m_page_size, "A system memory allocator cannot align a block to more than a page");
    if (size == 0)
    {
        size = 1;
    }
    // The reservation is a whole number of pages, so a size that fits still fits once rounded up to one.
    if (size > m_reserved_size - m_offset)
    {
        return nullptr;
    }
    if (size % m_page_size != 0)
    {
        size += m_page_size - (size % m_page_size);
    }
    if (m_offset + size > m_commited_size)
    {
        u64 step_size = Min(m_commit_step_size, m_reserved_size - m_commited_size);
        u64 commit_size = m_offset + size - m_commited_size;
        commit_size = Opal::Max(commit_size, step_size);
        if (Commit(commit_size) != ErrorCode::Success)
        {
            return nullptr;
        }
    }
    void* allocation = reinterpret_cast<void*>(reinterpret_cast<u64>(m_memory) + m_offset);
    m_offset += size;
    return allocation;
}

void Opal::SystemMemoryAllocator::Free(void*) {}

Opal::ErrorCode Opal::SystemMemoryAllocator::Commit(u64 size)
{
    if (size > m_reserved_size - m_commited_size)
    {
        return ErrorCode::OutOfMemory;
    }
    if (size % m_page_size != 0)
    {
        size += m_page_size - (size % m_page_size);
    }
    void* commit_addr = reinterpret_cast<void*>(reinterpret_cast<u64>(m_memory) + m_commited_size);
#if defined(OPAL_PLATFORM_WINDOWS)
    const bool is_commited = VirtualAlloc(commit_addr, size, MEM_COMMIT, PAGE_READWRITE) != nullptr;
#elif defined(OPAL_PLATFORM_WEB)
    // mmap already backed the whole reservation, and mprotect is a stub that warns on every call.
    (void)commit_addr;
    const bool is_commited = true;
#elif defined(OPAL_PLATFORM_POSIX)
    const bool is_commited = mprotect(commit_addr, size, PROT_READ | PROT_WRITE) == 0;
#else
#error "Platform not supported"
#endif
    if (!is_commited)
    {
        return ErrorCode::OutOfMemory;
    }
    m_commited_size += size;
    return ErrorCode::Success;
}
Opal::ErrorCode Opal::SystemMemoryAllocator::Decommit(u64 size_to_keep)
{
    size_to_keep = Max(size_to_keep, m_offset);
    if (size_to_keep % m_page_size != 0)
    {
        size_to_keep += m_page_size - (size_to_keep % m_page_size);
    }
    if (size_to_keep >= m_commited_size)
    {
        return ErrorCode::Success;
    }
#if defined(OPAL_PLATFORM_WEB)
    return ErrorCode::Success;
#else
    void* decommit_addr = reinterpret_cast<void*>(reinterpret_cast<u64>(m_memory) + size_to_keep);
    const u64 decommit_size = m_commited_size - size_to_keep;
#if defined(OPAL_PLATFORM_WINDOWS)
    if (VirtualFree(decommit_addr, decommit_size, MEM_DECOMMIT) == 0)
    {
        return RecordOSFailure();
    }
#elif defined(OPAL_PLATFORM_POSIX)
    // Mapping fresh pages over the old ones is what releases them on every POSIX system; an madvise is only a hint on some.
    if (mmap(decommit_addr, decommit_size, PROT_NONE, MAP_PRIVATE | MAP_ANONYMOUS | MAP_NORESERVE | MAP_FIXED, -1, 0) == MAP_FAILED)
    {
        return RecordOSFailure();
    }
#else
#error "Platform not supported"
#endif
    m_commited_size = size_to_keep;
    return ErrorCode::Success;
#endif
}

void Opal::SystemMemoryAllocator::Reset()
{
    m_offset = 0;
}

void* Opal::MallocAllocator::Alloc(u64 size, u64 alignment)
{
    OPAL_VERIFY(IsPowerOfTwo(alignment), "Alignment has to be a power of two");
    if (size == 0)
    {
        size = 1;
    }
    // No allocation can be this large, and rounding it up to the alignment would wrap around.
    if (size > ~u64{0} - Max(alignment, u64{sizeof(void*)}))
    {
        return nullptr;
    }
#if defined(OPAL_PLATFORM_WINDOWS)
    return _aligned_malloc(size, alignment);
#elif defined(OPAL_PLATFORM_POSIX)
    // macOS's aligned_alloc rejects an alignment below that of a pointer.
    if (alignment < sizeof(void*))
    {
        alignment = sizeof(void*);
    }
    // aligned_alloc requires size to be a multiple of alignment.
    u64 aligned_size = size;
    if (aligned_size % alignment != 0)
    {
        aligned_size += alignment - (aligned_size % alignment);
    }
    return aligned_alloc(alignment, aligned_size);
#endif
}

void Opal::MallocAllocator::Free(void* ptr)
{
#if defined(OPAL_PLATFORM_WINDOWS)
    _aligned_free(ptr);
#elif defined(OPAL_PLATFORM_POSIX)
    free(ptr);
#endif
}

Opal::LinearAllocator::LinearAllocator(const char* debug_name, const SystemMemoryAllocatorDesc& desc)
    : AllocatorBase(debug_name), m_system_allocator("LinearAllocator - SystemMemoryAllocator", desc)
{
    m_memory = m_system_allocator.GetMemory();
    m_offset = 0;
    m_size = m_system_allocator.GetCommitedSize();
    m_commit_step_size = desc.commit_step_size;
}

Opal::LinearAllocator::~LinearAllocator() {}

void* Opal::LinearAllocator::Alloc(u64 size, u64 alignment)
{
    OPAL_VERIFY(IsPowerOfTwo(alignment), "Alignment has to be a power of two");
    if (size == 0)
    {
        size = 1;
    }
    const u64 base_address = reinterpret_cast<u64>(m_memory);
    const u64 reserved_size = m_system_allocator.GetReservedSize();
    const u64 current_address = base_address + m_offset;
    // An alignment past the end of the reservation wraps here, which leaves the address below where it started.
    const u64 new_address = AlignUp(current_address, alignment);
    if (new_address < current_address || new_address - base_address > reserved_size)
    {
        return nullptr;
    }
    const u64 block_offset = new_address - base_address;
    if (size > reserved_size - block_offset || !CommitUpTo(block_offset + size))
    {
        return nullptr;
    }
    m_offset = block_offset + size;
    return reinterpret_cast<void*>(new_address);
}

bool Opal::LinearAllocator::CommitUpTo(u64 end_offset)
{
    if (end_offset <= m_size)
    {
        return true;
    }
    const u64 needed = end_offset - m_size;
    const u64 step_size = Min(m_commit_step_size, m_system_allocator.GetReservedSize() - m_system_allocator.GetCommitedSize());
    if (m_system_allocator.Commit(Max(needed, step_size)) != ErrorCode::Success)
    {
        return false;
    }
    m_size = m_system_allocator.GetCommitedSize();
    return true;
}

bool Opal::LinearAllocator::Resize(void* ptr, u64 old_size, u64 new_size)
{
    const u64 block_offset = reinterpret_cast<u64>(ptr) - reinterpret_cast<u64>(m_memory);
    OPAL_ASSERT(ptr != nullptr && block_offset + old_size <= m_offset, "Block does not belong to this linear allocator");
    if (block_offset + old_size != m_offset)
    {
        return new_size <= old_size;
    }
    // Alloc takes a byte for an empty block too, so that the block keeps an address no later block is given.
    if (new_size == 0)
    {
        new_size = 1;
    }
    if (new_size > m_system_allocator.GetReservedSize() - block_offset || !CommitUpTo(block_offset + new_size))
    {
        return false;
    }
    m_offset = block_offset + new_size;
    return true;
}

void Opal::LinearAllocator::Free(void* ptr)
{
    (void)ptr;
}

void Opal::LinearAllocator::Reset()
{
    m_offset = 0;
}

void Opal::LinearAllocator::Reset(u64 position)
{
    OPAL_VERIFY(position <= m_offset, "A linear allocator can only be reset to a mark taken from what it still holds");
    m_offset = position;
}

Opal::ErrorCode Opal::LinearAllocator::Trim()
{
    const ErrorCode error = m_system_allocator.Decommit(m_offset);
    m_size = m_system_allocator.GetCommitedSize();
    return error;
}

////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
/// Default Allocator
////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

namespace
{
// Null stands for the system allocator, so that the pointer is constant initialized and code that runs before main can use it.
Opal::Atomic<Opal::AllocatorBase*> g_default_allocator{nullptr};

Opal::AllocatorBase* GetSystemAllocator()
{
    static Opal::MallocAllocator s_system_allocator;
    return &s_system_allocator;
}
}  // namespace

Opal::AllocatorBase* Opal::GetDefaultAllocator()
{
    AllocatorBase* const allocator = g_default_allocator.Load<MemoryOrder::Acquire>();
    return allocator != nullptr ? allocator : GetSystemAllocator();
}

Opal::AllocatorBase* Opal::SetDefaultAllocator(AllocatorBase* allocator)
{
    OPAL_VERIFY(allocator == nullptr || allocator->IsThreadSafe(),
                "The default allocator is used from every thread, so it has to be thread safe");
    AllocatorBase* const previous = g_default_allocator.Exchange<MemoryOrder::AcqRel>(allocator);
    return previous != nullptr ? previous : GetSystemAllocator();
}
