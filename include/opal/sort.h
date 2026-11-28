#pragma once

#include <algorithm>
#include <new>

#include "opal/allocator.h"
#include "opal/error-codes.h"
#include "opal/type-traits.h"
#include "opal/types.h"

namespace Opal
{

/** Orders values with operator<, smallest first. The default order of Sort and StableSort. */
struct Less
{
    template <typename T>
    constexpr bool operator()(const T& left, const T& right) const
    {
        return left < right;
    }
};

/** Orders values with operator<, largest first. */
struct Greater
{
    template <typename T>
    constexpr bool operator()(const T& left, const T& right) const
    {
        return right < left;
    }
};

/** A range whose elements sit next to each other in memory and can be reordered: DynamicArray, InPlaceArray, ArrayView, a string. */
template <typename T>
concept SortableRange = requires(T& range) {
    { range.GetData() } -> Pointer;
    { range.GetSize() } -> Convertible<u64>;
};

/**
 * Sort the elements of a range so that no element is ordered before the one in front of it. Equal elements may change places.
 * Takes no memory and cannot fail.
 * @param range Elements to sort.
 * @param compare Returns true when its first argument goes before its second. It must be a strict weak ordering, like operator< on
 * numbers: a comparison that is not, such as <=, breaks the sort and can make it read outside the range.
 */
template <typename Range, typename Compare = Less>
    requires SortableRange<Range>
void Sort(Range&& range, Compare compare = {});

/**
 * Sort the elements of a range as Sort does, keeping elements that compare equal in the order they were in. Takes scratch space for
 * half the elements from an allocator.
 * @param range Elements to sort. Their type has to be move constructible and move assignable.
 * @param compare As for Sort.
 * @param scratch_allocator Allocator for the scratch space. If nullptr, the default allocator is used.
 * @return ErrorCode::Success, or ErrorCode::OutOfMemory when the scratch space could not be had, in which case the range is as it was.
 */
template <typename Range, typename Compare = Less>
    requires SortableRange<Range>
[[nodiscard]] ErrorCode StableSort(Range&& range, Compare compare = {}, AllocatorBase* scratch_allocator = nullptr);

namespace Impl
{

constexpr u64 k_stable_sort_small_range = 16;

/** Stable insertion sort of [first, last). */
template <typename T, typename Compare>
void StableInsertionSort(T* first, T* last, Compare& compare)
{
    for (T* current = first + 1; current < last; ++current)
    {
        if (!compare(*current, *(current - 1)))
        {
            continue;
        }
        T moving(Move(*current));
        T* hole = current;
        do
        {
            *hole = Move(*(hole - 1));
            --hole;
        } while (hole > first && compare(moving, *(hole - 1)));
        *hole = Move(moving);
    }
}

/**
 * Stable merge sort of [first, last) using scratch, uninitialized storage for at least half of it. Each merge moves the left half
 * into the scratch and merges it with the right half back into place; what it moved into the scratch is destroyed before returning.
 */
template <typename T, typename Compare>
void StableMergeSort(T* first, T* last, T* scratch, Compare& compare)
{
    const u64 size = static_cast<u64>(last - first);
    if (size <= k_stable_sort_small_range)
    {
        StableInsertionSort(first, last, compare);
        return;
    }
    T* middle = first + size / 2;
    StableMergeSort(first, middle, scratch, compare);
    StableMergeSort(middle, last, scratch, compare);
    if (!compare(*middle, *(middle - 1)))
    {
        return;
    }

    const u64 left_size = static_cast<u64>(middle - first);
    for (u64 i = 0; i < left_size; ++i)
    {
        new (scratch + i) T(Move(first[i]));
    }
    T* left = scratch;
    T* const left_end = scratch + left_size;
    T* right = middle;
    T* out = first;
    while (left < left_end && right < last)
    {
        if (compare(*right, *left))
        {
            *out++ = Move(*right++);
        }
        else
        {
            *out++ = Move(*left++);
        }
    }
    while (left < left_end)
    {
        *out++ = Move(*left++);
    }
    for (u64 i = 0; i < left_size; ++i)
    {
        scratch[i].~T();
    }
}

}  // namespace Impl

}  // namespace Opal

template <typename Range, typename Compare>
    requires Opal::SortableRange<Range>
void Opal::Sort(Range&& range, Compare compare)
{
    auto* data = range.GetData();
    std::sort(data, data + range.GetSize(), compare);
}

template <typename Range, typename Compare>
    requires Opal::SortableRange<Range>
Opal::ErrorCode Opal::StableSort(Range&& range, Compare compare, AllocatorBase* scratch_allocator)
{
    auto* data = range.GetData();
    using T = RemoveReferenceType<decltype(*data)>;
    const u64 size = range.GetSize();
    if (size <= Impl::k_stable_sort_small_range)
    {
        if (size > 1)
        {
            Impl::StableInsertionSort(data, data + size, compare);
        }
        return ErrorCode::Success;
    }

    AllocatorBase* allocator = scratch_allocator != nullptr ? scratch_allocator : GetDefaultAllocator();
    T* scratch = static_cast<T*>(allocator->Alloc((size / 2 + 1) * sizeof(T), alignof(T)));
    if (scratch == nullptr)
    {
        return ErrorCode::OutOfMemory;
    }
    Impl::StableMergeSort(data, data + size, scratch, compare);
    allocator->Free(scratch);
    return ErrorCode::Success;
}
