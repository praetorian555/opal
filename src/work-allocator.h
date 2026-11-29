#pragma once

#include "opal/allocator.h"
#include "opal/assert.h"
#include "opal/bit.h"
#include "opal/types.h"

// Memory for what a library call needs along the way. Private to the library sources.

namespace Opal::Impl
{

/**
 * Hands out memory from a buffer inside the object, and from the fallback allocator once the buffer is full. A function keeps
 * its working memory on one, so that an ordinary call takes nothing from any allocator and a large one takes it from the
 * allocator the function was given. A block goes back to the buffer only when it is the one handed out last. Anything that
 * holds memory from it has to be gone before it is.
 * @tparam k_size Size of the buffer in bytes.
 */
template <u64 k_size>
class WorkAllocator final : public AllocatorBase
{
public:
    /** @param fallback Allocator for what does not fit in the buffer. Null means the default allocator. */
    explicit WorkAllocator(AllocatorBase* fallback)
        : AllocatorBase("WorkAllocator"), m_fallback(fallback != nullptr ? fallback : GetDefaultAllocator())
    {
    }

    WorkAllocator(const WorkAllocator&) = delete;
    WorkAllocator& operator=(const WorkAllocator&) = delete;

    void* Alloc(u64 size, u64 alignment) override
    {
        OPAL_VERIFY(IsPowerOfTwo(alignment), "Alignment has to be a power of two");
        if (size == 0)
        {
            size = 1;
        }
        const u64 base = reinterpret_cast<u64>(m_buffer);
        const u64 start = AlignUp(base + m_used, alignment) - base;
        if (start <= k_size && size <= k_size - start)
        {
            m_last = start;
            m_used = start + size;
            return m_buffer + start;
        }
        return m_fallback->Alloc(size, alignment);
    }

    void Free(void* ptr) override
    {
        if (!Owns(ptr))
        {
            m_fallback->Free(ptr);
            return;
        }
        if (IsLast(ptr))
        {
            m_used = m_last;
            m_last = k_size;
        }
    }

    [[nodiscard]] bool Resize(void* ptr, u64 old_size, u64 new_size) override
    {
        if (!Owns(ptr))
        {
            return m_fallback->Resize(ptr, old_size, new_size);
        }
        if (!IsLast(ptr))
        {
            return new_size <= old_size;
        }
        if (new_size == 0)
        {
            new_size = 1;
        }
        if (new_size > k_size - m_last)
        {
            return false;
        }
        m_used = m_last + new_size;
        return true;
    }

    [[nodiscard]] bool IsThreadSafe() const override { return false; }

private:
    [[nodiscard]] bool Owns(const void* ptr) const
    {
        const u64 address = reinterpret_cast<u64>(ptr);
        const u64 base = reinterpret_cast<u64>(m_buffer);
        return address >= base && address < base + k_size;
    }

    [[nodiscard]] bool IsLast(const void* ptr) const { return m_last != k_size && static_cast<const u8*>(ptr) == m_buffer + m_last; }

    alignas(16) u8 m_buffer[k_size];
    u64 m_used = 0;
    u64 m_last = k_size;
    AllocatorBase* m_fallback;
};

/** Working memory for a call that handles a path or two. */
using PathWork = WorkAllocator<2048>;

}  // namespace Opal::Impl
