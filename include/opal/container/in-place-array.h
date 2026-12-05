#pragma once

#include <initializer_list>

#include "opal/assert.h"
#include "opal/casts.h"
#include "opal/common.h"
#include "opal/container/expected.h"
#include "opal/error-codes.h"
#include "opal/types.h"

namespace Opal
{

template <typename MyArray>
class InPlaceArrayIterator
{
public:
    using value_type = typename MyArray::value_type;
    using difference_type = typename MyArray::difference_type;
    using reference = typename MyArray::reference;
    using pointer = typename MyArray::pointer;

    /** The elements this walks sit one after another in memory. See ContiguousIterator. */
    static constexpr bool k_is_contiguous = true;

    InPlaceArrayIterator() = default;
    explicit InPlaceArrayIterator(pointer ptr) : m_ptr(ptr) {}

    bool operator==(const InPlaceArrayIterator& other) const { return m_ptr == other.m_ptr; }
    bool operator>(const InPlaceArrayIterator& other) const { return m_ptr > other.m_ptr; }
    bool operator>=(const InPlaceArrayIterator& other) const { return m_ptr >= other.m_ptr; }
    bool operator<(const InPlaceArrayIterator& other) const { return m_ptr < other.m_ptr; }
    bool operator<=(const InPlaceArrayIterator& other) const { return m_ptr <= other.m_ptr; }

    InPlaceArrayIterator& operator++()
    {
        ++m_ptr;
        return *this;
    }
    InPlaceArrayIterator operator++(int)
    {
        InPlaceArrayIterator tmp = *this;
        ++m_ptr;
        return tmp;
    }

    InPlaceArrayIterator& operator--()
    {
        --m_ptr;
        return *this;
    }
    InPlaceArrayIterator operator--(int)
    {
        InPlaceArrayIterator tmp = *this;
        --m_ptr;
        return tmp;
    }

    InPlaceArrayIterator operator+(difference_type n) const { return InPlaceArrayIterator(m_ptr + n); }
    InPlaceArrayIterator operator-(difference_type n) const { return InPlaceArrayIterator(m_ptr - n); }

    InPlaceArrayIterator& operator+=(difference_type n)
    {
        m_ptr += n;
        return *this;
    }
    InPlaceArrayIterator& operator-=(difference_type n)
    {
        m_ptr -= n;
        return *this;
    }

    difference_type operator-(const InPlaceArrayIterator& other) const { return m_ptr - other.m_ptr; }

    reference operator[](difference_type n) const { return *(m_ptr + n); }
    reference operator*() const { return *m_ptr; }
    pointer operator->() const { return m_ptr; }

private:
    pointer m_ptr;
};

template <typename MyArray>
InPlaceArrayIterator<MyArray> operator+(typename InPlaceArrayIterator<MyArray>::difference_type n, const InPlaceArrayIterator<MyArray>& it)
{
    return it + n;
}

template <typename MyArray>
class InPlaceArrayConstIterator
{
public:
    using value_type = typename MyArray::value_type;
    using difference_type = typename MyArray::difference_type;
    using reference = typename MyArray::const_reference;
    using const_reference = typename MyArray::const_reference;
    using pointer = typename MyArray::const_pointer;
    using const_pointer = typename MyArray::const_pointer;

    /** The elements this walks sit one after another in memory. See ContiguousIterator. */
    static constexpr bool k_is_contiguous = true;

    InPlaceArrayConstIterator() = default;
    explicit InPlaceArrayConstIterator(const_pointer ptr) : m_ptr(ptr) {}

    bool operator==(const InPlaceArrayConstIterator& other) const { return m_ptr == other.m_ptr; }
    bool operator>(const InPlaceArrayConstIterator& other) const { return m_ptr > other.m_ptr; }
    bool operator>=(const InPlaceArrayConstIterator& other) const { return m_ptr >= other.m_ptr; }
    bool operator<(const InPlaceArrayConstIterator& other) const { return m_ptr < other.m_ptr; }
    bool operator<=(const InPlaceArrayConstIterator& other) const { return m_ptr <= other.m_ptr; }

    InPlaceArrayConstIterator& operator++()
    {
        ++m_ptr;
        return *this;
    }
    InPlaceArrayConstIterator operator++(int)
    {
        InPlaceArrayConstIterator tmp = *this;
        ++m_ptr;
        return tmp;
    }
    InPlaceArrayConstIterator& operator--()
    {
        --m_ptr;
        return *this;
    }
    InPlaceArrayConstIterator operator--(int)
    {
        InPlaceArrayConstIterator tmp = *this;
        --m_ptr;
        return tmp;
    }

    InPlaceArrayConstIterator operator+(difference_type n) const { return InPlaceArrayConstIterator(m_ptr + n); }
    InPlaceArrayConstIterator operator-(difference_type n) const { return InPlaceArrayConstIterator(m_ptr - n); }

    InPlaceArrayConstIterator& operator+=(difference_type n)
    {
        m_ptr += n;
        return *this;
    }
    InPlaceArrayConstIterator& operator-=(difference_type n)
    {
        m_ptr -= n;
        return *this;
    }

    difference_type operator-(const InPlaceArrayConstIterator& other) const { return m_ptr - other.m_ptr; }

    const_reference operator[](difference_type n) const { return *(m_ptr + n); }
    const_reference operator*() const { return *m_ptr; }
    const_pointer operator->() const { return m_ptr; }

private:
    const_pointer m_ptr;
};

template <typename MyArray>
InPlaceArrayConstIterator<MyArray> operator+(typename InPlaceArrayConstIterator<MyArray>::difference_type n,
                                             const InPlaceArrayConstIterator<MyArray>& it)
{
    return it + n;
}

/**
 * A fixed-size array that stores its elements in-place.
 * @tparam T The type of the elements.
 * @tparam N The number of elements in the array.
 */
template <typename T, u64 N>
class InPlaceArray
{
public:
    using value_type = T;
    using size_type = u64;
    using difference_type = i64;
    using reference = T&;
    using const_reference = const T&;
    using pointer = T*;
    using const_pointer = const T*;
    using iterator = InPlaceArrayIterator<InPlaceArray<T, N>>;
    using const_iterator = InPlaceArrayConstIterator<InPlaceArray<T, N>>;

    static_assert(N > 0, "Array size must be greater than 0");

    /**
     * Default constructor. No initialization is performed.
     */
    InPlaceArray() = default;

    InPlaceArray(const InPlaceArray&) = delete;
    InPlaceArray& operator=(const InPlaceArray&) = delete;
    InPlaceArray(InPlaceArray&& other) noexcept = default;
    InPlaceArray& operator=(InPlaceArray&& other) noexcept = default;

    /**
     * Construct an array of plain data with the given initializer list. If the size of the list is less than N, the remaining
     * elements are default initialized. Elements that are not plain data have to be copied, which can fail, so an array of
     * them is built with Create.
     * @param list The initializer list. A list of more than N elements is a contract violation.
     */
    constexpr InPlaceArray(std::initializer_list<T> list)
        requires IsPOD<T>;

    /**
     * Build an array holding copies of the listed elements. If the size of the list is less than N, the remaining elements are
     * default initialized. Elements are copied with Opal::Clone, and the first one that fails stops the copy.
     * @param list Elements to copy. A list of more than N elements is a contract violation.
     * @param allocator Optional allocator to pass to the Clone call of each element that is not plain data.
     * @return The array, or the error the failing element reported.
     */
    [[nodiscard]] static Expected<InPlaceArray, ErrorCode> Create(std::initializer_list<T> list, AllocatorBase* allocator = nullptr);

    /**
     * Create a deep copy of this array. Elements are copied with Opal::Clone, and the first one that fails stops the copy.
     * @param allocator Optional allocator to pass to the Clone call of each element that is not plain data.
     * @return The copy, or the error the failing element reported.
     */
    [[nodiscard]] Expected<InPlaceArray, ErrorCode> Clone(AllocatorBase* allocator = nullptr) const
        requires Clonable<T>;

    ~InPlaceArray() = default;

    [[nodiscard]] size_type GetSize() const { return N; }

    [[nodiscard]] pointer GetData() { return m_data; }
    [[nodiscard]] const_pointer GetData() const { return m_data; }

    [[nodiscard]] bool IsEmpty() const { return N == 0; }
    [[nodiscard]] bool empty() const { return N == 0; }

    /**
     * Check if two arrays are equal. Two arrays are equal if all their elements are equal and they have the same amount of elements.
     * @param other The other array.
     * @return True if the arrays are equal, false otherwise.
     */
    bool operator==(const InPlaceArray& other) const;

    /**
     * Get the element at an index the caller knows is in range. Checked in a debug build only.
     * @param index Index of the element. Must be below GetSize().
     * @return Reference to the element.
     */
    T& GetUnchecked(size_type index);
    const T& GetUnchecked(size_type index) const;

    /**
     * Get the element at an index.
     * @param index Index of the element.
     * @return Reference to the element, or ErrorCode::OutOfBounds when the index is not below GetSize().
     */
    [[nodiscard]] Expected<T&, ErrorCode> operator[](size_type index);
    [[nodiscard]] Expected<const T&, ErrorCode> operator[](size_type index) const;

    /**
     * Get the first and the last element.
     * @return Reference to the element. The array is never empty, so this never holds an error; it returns an Expected so that
     * every container is read the same way.
     */
    [[nodiscard]] Expected<T&, ErrorCode> Front();
    [[nodiscard]] Expected<const T&, ErrorCode> Front() const;
    [[nodiscard]] Expected<T&, ErrorCode> Back();
    [[nodiscard]] Expected<const T&, ErrorCode> Back() const;

    /**
     * Fill the array with copies of the given value.
     * @param value The value to fill the array with.
     * @return ErrorCode::Success, or the error copying the value reported, in which case the elements before the one that failed
     * hold the copies and the rest are as they were. Plain data cannot fail.
     */
    ErrorCode Fill(const T& value);

    /**
     * Get an iterator to the beginning of the array.
     * @return An iterator to the beginning of the array.
     */
    iterator begin() { return iterator(m_data); }

    /**
     * Get a const iterator to the beginning of the array.
     * @return A const iterator to the beginning of the array.
     */
    const_iterator begin() const { return const_iterator(m_data); }

    /**
     * Get a const iterator to the beginning of the array.
     * @return A const iterator to the beginning of the array.
     */
    const_iterator cbegin() const { return const_iterator(m_data); }

    /**
     * Get an iterator to the end of the array.
     * @return An iterator to the end of the array.
     */
    iterator end() { return iterator(m_data + N); }

    /**
     * Get a const iterator to the end of the array.
     * @return A const iterator to the end of the array.
     */
    const_iterator end() const { return const_iterator(m_data + N); }

    /**
     * Get a const iterator to the end of the array.
     * @return A const iterator to the end of the array.
     */
    const_iterator cend() const { return const_iterator(m_data + N); }

private:
    T m_data[N];
};

template <typename T, u64 N>
void Swap(InPlaceArray<T, N>& lhs, InPlaceArray<T, N>& rhs);

}  // namespace Opal

template <typename T, Opal::u64 N>
constexpr Opal::InPlaceArray<T, N>::InPlaceArray(std::initializer_list<T> list)
    requires IsPOD<T>
{
    const T* start = list.begin();
    const T* end = list.end();
    const size_type size = Narrow<size_type>(end - start);
    OPAL_VERIFY(size <= N, "Initializer list size is greater than the array size");

    for (u64 i = 0; i < size; ++i)
    {
        m_data[i] = start[i];
    }
    for (u64 i = size; i < N; ++i)
    {
        m_data[i] = T();
    }
}

template <typename T, Opal::u64 N>
Opal::Expected<Opal::InPlaceArray<T, N>, Opal::ErrorCode> Opal::InPlaceArray<T, N>::Create(std::initializer_list<T> list,
                                                                                         AllocatorBase* allocator)
{
    using Result = Expected<InPlaceArray, ErrorCode>;
    OPAL_VERIFY(list.size() <= N, "Initializer list size is greater than the array size");
    Result result(k_in_place);
    u64 size = 0;
    for (const T& element : list)
    {
        Expected<T, ErrorCode> copy = Opal::Clone(element, allocator);
        if (!copy.HasValue()) [[unlikely]]
        {
            result = Result(Unexpected(copy.GetError()));
            return result;
        }
        result->m_data[size] = Move(copy.GetValue());
        ++size;
    }
    for (u64 i = size; i < N; ++i)
    {
        result->m_data[i] = T();
    }
    return result;
}

template <typename T, Opal::u64 N>
bool Opal::InPlaceArray<T, N>::operator==(const InPlaceArray& other) const
{
    for (u64 i = 0; i < N; ++i)
    {
        if (m_data[i] != other.m_data[i])
        {
            return false;
        }
    }
    return true;
}

template <typename T, Opal::u64 N>
T& Opal::InPlaceArray<T, N>::GetUnchecked(InPlaceArray::size_type index)
{
    OPAL_ASSERT(index < N, "Index out of bounds");
    return m_data[index];
}

template <typename T, Opal::u64 N>
const T& Opal::InPlaceArray<T, N>::GetUnchecked(InPlaceArray::size_type index) const
{
    OPAL_ASSERT(index < N, "Index out of bounds");
    return m_data[index];
}

template <typename T, Opal::u64 N>
Opal::Expected<T&, Opal::ErrorCode> Opal::InPlaceArray<T, N>::operator[](InPlaceArray::size_type index)
{
    if (index < N)
    {
        return Expected<T&, ErrorCode>(m_data[index]);
    }
    return Expected<T&, ErrorCode>(Unexpected(ErrorCode::OutOfBounds));
}

template <typename T, Opal::u64 N>
Opal::Expected<const T&, Opal::ErrorCode> Opal::InPlaceArray<T, N>::operator[](InPlaceArray::size_type index) const
{
    if (index < N)
    {
        return Expected<const T&, ErrorCode>(m_data[index]);
    }
    return Expected<const T&, ErrorCode>(Unexpected(ErrorCode::OutOfBounds));
}

template <typename T, Opal::u64 N>
Opal::Expected<T&, Opal::ErrorCode> Opal::InPlaceArray<T, N>::Front()
{
    return Expected<T&, ErrorCode>(m_data[0]);
}

template <typename T, Opal::u64 N>
Opal::Expected<const T&, Opal::ErrorCode> Opal::InPlaceArray<T, N>::Front() const
{
    return Expected<const T&, ErrorCode>(m_data[0]);
}

template <typename T, Opal::u64 N>
Opal::Expected<T&, Opal::ErrorCode> Opal::InPlaceArray<T, N>::Back()
{
    return Expected<T&, ErrorCode>(m_data[N - 1]);
}

template <typename T, Opal::u64 N>
Opal::Expected<const T&, Opal::ErrorCode> Opal::InPlaceArray<T, N>::Back() const
{
    return Expected<const T&, ErrorCode>(m_data[N - 1]);
}

template <typename T, Opal::u64 N>
void Opal::Swap(InPlaceArray<T, N>& lhs, InPlaceArray<T, N>& rhs)
{
    for (u64 i = 0; i < N; ++i)
    {
        Swap(lhs.GetUnchecked(i), rhs.GetUnchecked(i));
    }
}

template <typename T, Opal::u64 N>
Opal::Expected<Opal::InPlaceArray<T, N>, Opal::ErrorCode> Opal::InPlaceArray<T, N>::Clone(AllocatorBase* allocator) const
    requires Clonable<T>
{
    using Result = Expected<InPlaceArray, ErrorCode>;
    Result result(k_in_place);
    for (u64 i = 0; i < N; ++i)
    {
        Expected<T, ErrorCode> copy = Opal::Clone(m_data[i], allocator);
        if (!copy.HasValue()) [[unlikely]]
        {
            result = Result(Unexpected(copy.GetError()));
            return result;
        }
        result->m_data[i] = Move(copy.GetValue());
    }
    return result;
}

template <typename T, Opal::u64 N>
Opal::ErrorCode Opal::InPlaceArray<T, N>::Fill(const T& value)
{
    for (u64 i = 0; i < N; ++i)
    {
        OPAL_TRY_LET(m_data[i], Opal::Clone(value));
    }
    return ErrorCode::Success;
}
