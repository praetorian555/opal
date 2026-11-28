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

/**
 * Copies a value: plain data as it is, anything else through its Clone. Generic code that copies a value of a type it does not
 * know calls this, so that every copy has one shape whether the type can fail to copy or not.
 * @param source Value to copy.
 * @param allocator Allocator the copy should use, or nullptr for the one the type picks.
 * @return The copy, or the error the type's Clone reported. A type whose Clone hands back the object itself, because it shares
 * what it holds and cannot fail, is copied with it and never gives an error.
 */
template <typename T>
[[nodiscard]] Expected<T, ErrorCode> Clone(const T& source, AllocatorBase* allocator = nullptr)
{
    if constexpr (IsPOD<T>)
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
[[nodiscard]] ErrorCode CloneAt(T* destination, const T& source, AllocatorBase* allocator = nullptr)
{
    if constexpr (IsPOD<T>)
    {
        new (destination) T(source);
        return ErrorCode::Success;
    }
    else if constexpr (SameAs<decltype(source.Clone(allocator)), T>)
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
