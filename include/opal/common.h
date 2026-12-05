#pragma once

#include "allocator.h"
#include "opal/container/expected.h"
#include "opal/error-codes.h"
#include "opal/try.h"
#include "opal/type-traits.h"
#include "opal/types.h"

namespace Opal
{

template <typename T, u64 N>
u64 GetArraySize(T (&)[N])
{
    return N;
}

/**
 * Swaps the values of two variables. By default it uses a copy constructor to swap the values.
 * @tparam T The type of the variables.
 * @param lhs The first variable.
 * @param rhs The second variable.
 */
template <typename T>
void Swap(T& lhs, T& rhs)
{
    T temp = lhs;
    lhs = rhs;
    rhs = temp;
}

/**
 * Swaps the values of two variables. This version of the function is used when the type is move assignable.
 * @tparam T The type of the variables.
 * @param lhs The first variable.
 * @param rhs The second variable.
 */
template <typename T>
    requires MoveConstructable<T> && MoveAssignable<T>
void Swap(T& lhs, T& rhs)
{
    T temp = Move(lhs);
    lhs = Move(rhs);
    rhs = Move(temp);
}

template <typename T>
    requires ArrayLiteral<T>
void Swap(T& lhs, T& rhs)
{
    for (size_t i = 0; i < GetArraySize(lhs); ++i)
    {
        Swap(lhs[i], rhs[i]);
    }
};

namespace Impl
{

/** Concept: T is plain data, copied by a copy constructor that does nothing but copy its bytes. */
template <typename T>
concept CopiesAsPlainData = IsTriviallyCopyable<T> && requires(const T& value) { T(value); };

/** Concept: T has a Clone(AllocatorBase*) that hands back the object itself, so it cannot fail. */
template <typename T>
concept ClonesToItself = requires(const T& value, AllocatorBase* allocator) {
    {
        value.Clone(allocator)
    } -> SameAs<T>;
};

/** Concept: T has a Clone(AllocatorBase*) that hands back the object or the reason there is none. */
template <typename T>
concept ClonesToExpected = requires(const T& value, AllocatorBase* allocator) {
    {
        value.Clone(allocator)
    } -> SameAs<Expected<T, ErrorCode>>;
};

}  // namespace Impl

/**
 * Concept: a T can be copied with Opal::Clone and Opal::CloneAt. It holds for plain data, which is a trivially copyable type
 * with a copy constructor that can be called, and for a type with a Clone(AllocatorBase*) const that returns T or
 * Expected<T, ErrorCode>. Plain data is copied as it is even when it has a Clone as well.
 *
 * Whatever holds values of another type - DynamicArray, Deque, HashMap, HashSet, InPlaceArray, Optional, Variant, Pair - has
 * its own Clone only when those values are Clonable, so this gives the right answer for a container at any depth, and so does
 * asking whether the container's Clone can be called.
 *
 *      static_assert(Clonable<i32>);
 *      static_assert(Clonable<DynamicArray<StringUtf8>>);
 *      static_assert(!Clonable<DynamicArray<ScopePtr<i32>>>);
 */
template <typename T>
concept Clonable = Impl::CopiesAsPlainData<T> || Impl::ClonesToItself<T> || Impl::ClonesToExpected<T>;

/**
 * Copies a value: plain data as it is, anything else through its Clone. Generic code that copies a value of a type it does not
 * know calls this, so that every copy has one shape whether the type can fail to copy or not.
 * @param source Value to copy.
 * @param allocator Allocator the copy should use, or nullptr for the one the type picks.
 * @return The copy, or the error the type's Clone reported. A type whose Clone hands back the object itself, because it shares
 * what it holds and cannot fail, is copied with it and never gives an error.
 */
template <typename T>
    requires Clonable<T>
[[nodiscard]] Expected<T, ErrorCode> Clone(const T& source, AllocatorBase* allocator = nullptr)
{
    if constexpr (Impl::CopiesAsPlainData<T>)
    {
        return Expected<T, ErrorCode>(source);
    }
    else
    {
        return Expected<T, ErrorCode>(source.Clone(allocator));
    }
}

/**
 * Builds a copy of a value in storage that holds no object yet, the way Clone copies it.
 * @param destination Storage for one T, with nothing constructed in it.
 * @param source Value to copy.
 * @param allocator Allocator the copy should use, or nullptr for the one the type picks.
 * @return ErrorCode::Success, or the error the type's Clone reported, in which case the storage still holds no object.
 */
template <typename T>
    requires Clonable<T>
[[nodiscard]] ErrorCode CloneAt(T* destination, const T& source, AllocatorBase* allocator = nullptr)
{
    if constexpr (Impl::CopiesAsPlainData<T>)
    {
        new (destination) T(source);
        return ErrorCode::Success;
    }
    else if constexpr (Impl::ClonesToItself<T>)
    {
        new (destination) T(source.Clone(allocator));
        return ErrorCode::Success;
    }
    else
    {
        Expected<T, ErrorCode> copy = Clone(source, allocator);
        if (!copy.HasValue()) [[unlikely]]
        {
            return copy.GetError();
        }
        new (destination) T(Move(copy).GetValue());
        return ErrorCode::Success;
    }
}

}  // namespace Opal
