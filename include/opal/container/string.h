#pragma once

#include <compare>
#include <initializer_list>
#include <inttypes.h>
#include <iterator>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "opal/allocator.h"
#include "opal/container/array-view.h"
#include "opal/container/dynamic-array.h"
#include "opal/container/optional.h"
#include "opal/container/string-encoding.h"
#include "opal/error-codes.h"
#include "opal/export.h"
#include "opal/hash.h"
#include "opal/try.h"
#include "opal/type-traits.h"
#include "opal/types.h"

namespace Opal
{

enum class NumberSystemBase
{
    Binary = 2,
    Octal = 8,
    Decimal = 10,
    Hexadecimal = 16
};

template <typename StringClass>
class StringIterator
{
public:
    using value_type = typename StringClass::value_type;
    using difference_type = typename StringClass::difference_type;
    using reference = typename StringClass::reference;
    using pointer = typename StringClass::pointer;

    /** The elements this walks sit one after another in memory. See ContiguousIterator. */
    static constexpr bool k_is_contiguous = true;

    StringIterator() = default;
    explicit StringIterator(pointer ptr) : m_ptr(ptr) {}

    bool operator==(const StringIterator& other) const { return m_ptr == other.m_ptr; }
    bool operator>(const StringIterator& other) const;
    bool operator>=(const StringIterator& other) const;
    bool operator<(const StringIterator& other) const;
    bool operator<=(const StringIterator& other) const;

    StringIterator& operator++();
    StringIterator operator++(int);
    StringIterator& operator--();
    StringIterator operator--(int);

    StringIterator operator+(difference_type n) const;
    StringIterator operator-(difference_type n) const;
    StringIterator& operator+=(difference_type n);
    StringIterator& operator-=(difference_type n);

    difference_type operator-(const StringIterator& other) const;

    reference operator[](difference_type n) const;
    reference operator*() const;
    pointer operator->() const;

private:
    pointer m_ptr = nullptr;
};

template <typename StringClass>
StringIterator<StringClass> operator+(typename StringIterator<StringClass>::difference_type n, const StringIterator<StringClass>& it);

template <typename StringClass>
class StringConstIterator
{
public:
    using value_type = typename StringClass::value_type;
    using difference_type = typename StringClass::difference_type;
    using reference = typename StringClass::const_reference;
    using const_reference = typename StringClass::const_reference;
    using pointer = typename StringClass::const_pointer;

    /** The elements this walks sit one after another in memory. See ContiguousIterator. */
    static constexpr bool k_is_contiguous = true;

    StringConstIterator() = default;
    explicit StringConstIterator(pointer ptr) : m_ptr(ptr) {}

    bool operator==(const StringConstIterator& other) const { return m_ptr == other.m_ptr; }
    bool operator>(const StringConstIterator& other) const;
    bool operator>=(const StringConstIterator& other) const;
    bool operator<(const StringConstIterator& other) const;
    bool operator<=(const StringConstIterator& other) const;

    StringConstIterator& operator++();
    StringConstIterator operator++(int);
    StringConstIterator& operator--();
    StringConstIterator operator--(int);

    StringConstIterator operator+(difference_type n) const;
    StringConstIterator operator-(difference_type n) const;
    StringConstIterator& operator+=(difference_type n);
    StringConstIterator& operator-=(difference_type n);

    difference_type operator-(const StringConstIterator& other) const;

    const_reference operator[](difference_type n) const;
    const_reference operator*() const;
    pointer operator->() const;

private:
    pointer m_ptr = nullptr;
};

template <typename StringClass>
StringConstIterator<StringClass> operator+(typename StringConstIterator<StringClass>::difference_type n,
                                           const StringConstIterator<StringClass>& it);

/**
 * @brief Iterator that walks a string backwards. Refers to the code unit before the forward iterator it holds.
 * @tparam StringClass Type of the string being iterated.
 * @tparam BaseIterator Forward iterator this one is built on.
 */
template <typename StringClass, typename BaseIterator>
class StringReverseIteratorBase
{
public:
    using value_type = typename BaseIterator::value_type;
    using difference_type = typename BaseIterator::difference_type;
    using reference = typename BaseIterator::reference;
    using pointer = typename BaseIterator::pointer;

    StringReverseIteratorBase() = default;
    explicit StringReverseIteratorBase(BaseIterator base) : m_base(base) {}

    /** Get the underlying forward iterator, one past the code unit this refers to. */
    BaseIterator GetBase() const { return m_base; }

    bool operator==(const StringReverseIteratorBase& other) const { return m_base == other.m_base; }
    bool operator>(const StringReverseIteratorBase& other) const;
    bool operator>=(const StringReverseIteratorBase& other) const;
    bool operator<(const StringReverseIteratorBase& other) const;
    bool operator<=(const StringReverseIteratorBase& other) const;

    StringReverseIteratorBase& operator++();
    StringReverseIteratorBase operator++(int);
    StringReverseIteratorBase& operator--();
    StringReverseIteratorBase operator--(int);

    StringReverseIteratorBase operator+(difference_type n) const;
    StringReverseIteratorBase operator-(difference_type n) const;
    StringReverseIteratorBase& operator+=(difference_type n);
    StringReverseIteratorBase& operator-=(difference_type n);

    difference_type operator-(const StringReverseIteratorBase& other) const;

    reference operator[](difference_type n) const;
    reference operator*() const;
    pointer operator->() const;

private:
    BaseIterator m_base = {};
};

template <typename StringClass, typename BaseIterator>
StringReverseIteratorBase<StringClass, BaseIterator> operator+(
    typename StringReverseIteratorBase<StringClass, BaseIterator>::difference_type n,
    const StringReverseIteratorBase<StringClass, BaseIterator>& it);

/**
 * @brief String class that stores a sequence of code units.
 * @tparam CodeUnitType Type of the code unit used in the string.
 * @tparam EncodingType Type of the encoding used in the string.
 */
template <typename CodeUnitType, typename EncodingType>
class StringView;

template <typename CodeUnitType, typename EncodingType>
class String
{
public:
    using value_type = CodeUnitType;
    using allocator_type = AllocatorBase;
    using size_type = u64;
    using difference_type = i64;
    using reference = CodeUnitType&;
    using const_reference = const CodeUnitType&;
    using pointer = CodeUnitType*;
    using const_pointer = const CodeUnitType*;
    using encoding_type = EncodingType;
    using view_type = StringView<CodeUnitType, EncodingType>;
    using iterator = StringIterator<String>;
    using const_iterator = StringConstIterator<String>;
    using reverse_iterator = StringReverseIteratorBase<String, iterator>;
    using const_reverse_iterator = StringReverseIteratorBase<String, const_iterator>;

    static_assert(k_is_same_value<value_type, typename encoding_type::CodeUnitType>,
                  "Encoding code unit type needs to match string code unit type");

    /**
     * @brief Value used to represent an invalid position in the string.
     */
    static constexpr size_type k_npos = static_cast<size_type>(-1);

    /**
     * @brief Largest number of code units a string can hold, not counting the null terminator.
     */
    static constexpr size_type k_max_size = (k_npos / sizeof(CodeUnitType)) - 1;

    /**
     * @brief Maximum number of code units (including null terminator) that fit in the SSO buffer.
     */
    static constexpr size_type k_sso_buf_size = 24;
    static constexpr size_type k_sso_capacity = k_sso_buf_size / sizeof(value_type);

    /** Creates an empty string on the default allocator. Does not allocate, so it cannot fail. */
    String() noexcept : String(nullptr) {}

    /**
     * Creates an empty string. Does not allocate, so it cannot fail.
     * @param allocator Allocator to use for memory management. If nullptr, the default allocator will be used.
     */
    explicit String(allocator_type* allocator) noexcept;

    /**
     * Construct a string from a literal, or any array of code units, short enough to be kept inside the string itself. It takes
     * no memory from the allocator, so it cannot fail. An array of more than k_sso_capacity code units does not compile: build
     * that string with Create.
     * @param literal Text to copy. The string ends at its first null, or at the end of the array when it holds none. An array of
     * k_sso_capacity code units with no null among them leaves no room for the terminator, which is a contract violation.
     * @param allocator Allocator the string uses once it grows. If nullptr, the default allocator will be used.
     */
    template <size_type N>
        requires(N <= k_sso_capacity)
    String(const CodeUnitType (&literal)[N], allocator_type* allocator = nullptr) noexcept
    {
        size_type size = 0;
        while (size < N && literal[size] != 0)
        {
            ++size;
        }
        OPAL_VERIFY(size < k_sso_capacity, "Text without a terminator does not fit inside the string");
        value_type* data = GetSmallData();
        for (size_type i = 0; i < size; ++i)
        {
            data[i] = literal[i];
        }
        data[size] = 0;
        InitSmall(allocator == nullptr ? GetDefaultAllocator() : allocator, size);
    }

    String(String&& other) noexcept;

    /**
     * Build a string from what it is given, taking memory from the allocator when the text does not fit inside the string itself.
     * - count and value: count code units, each equal to value.
     * - str and count: count code units read from str, which does not need to be null-terminated.
     * - str: a null-terminated string.
     * - other and pos: the part of other from pos to its end. pos may be the size of other, which gives an empty string.
     * - init_list: the listed code units.
     * - start and end: a range of random access iterators, read in their order. It does not need to be contiguous in memory.
     * @param allocator Allocator to use for memory management. If nullptr, the default allocator will be used.
     * @return The string, or ErrorCode::OutOfMemory when the allocator runs out or count is larger than k_max_size,
     *         ErrorCode::InvalidArgument for a null str with a non-zero count or an end iterator that comes before the start one,
     *         ErrorCode::OutOfBounds for a pos greater than the size of other.
     */
    [[nodiscard]] static Expected<String, ErrorCode> Create(size_type count, CodeUnitType value, allocator_type* allocator = nullptr);
    [[nodiscard]] static Expected<String, ErrorCode> Create(const CodeUnitType* str, size_type count, allocator_type* allocator = nullptr);
    [[nodiscard]] static Expected<String, ErrorCode> Create(const CodeUnitType* str, allocator_type* allocator = nullptr);
    [[nodiscard]] static Expected<String, ErrorCode> Create(const String& other, size_type pos, allocator_type* allocator = nullptr);
    [[nodiscard]] static Expected<String, ErrorCode> Create(std::initializer_list<CodeUnitType> init_list,
                                                            allocator_type* allocator = nullptr);
    template <typename InputIt>
        requires RandomAccessIterator<InputIt>
    [[nodiscard]] static Expected<String, ErrorCode> Create(InputIt start, InputIt end, allocator_type* allocator = nullptr);

    /**
     * Create a deep copy of this string.
     * @param allocator Allocator to be used for the copy. If nullptr, the default allocator is used.
     * @return The copy, or ErrorCode::OutOfMemory.
     */
    [[nodiscard]] Expected<String, ErrorCode> Clone(AllocatorBase* allocator = nullptr) const;

    /** The string does not copy. Use Clone to make an owning copy, or move it. */
    String(const String& other) = delete;
    String& operator=(const String& other) = delete;

    ~String();

    /**
     * Move assignment. Always uses allocator from the source string.
     * @param other Source string.
     * @return Reference to this string.
     */
    String& operator=(String&& other) noexcept;

    bool operator==(const String& other) const;

    /**
     * @brief Compare with a null-terminated string. A nullptr compares equal to an empty string.
     * @param other Null-terminated string to compare with.
     * @return True when both hold the same code units.
     */
    bool operator==(const CodeUnitType* other) const;

    /**
     * @brief Order two strings by comparing code units, the shorter string first when one is a prefix of the other. Code units are ordered
     * the way the code unit type orders them, which is signed for char8, matching the free Compare function.
     * @param other String to compare with.
     * @return How this string orders against other.
     */
    std::strong_ordering operator<=>(const String& other) const;

    /**
     * @brief Order against a null-terminated string. A nullptr orders as an empty string.
     * @param other Null-terminated string to compare with.
     * @return How this string orders against other.
     */
    std::strong_ordering operator<=>(const CodeUnitType* other) const;

    /** @return The allocator the string takes its memory from. A string always has one. */
    [[nodiscard]] allocator_type& GetAllocator() const { return *GetAllocatorPtr(); }

    value_type* GetData() { return IsSmall() ? GetSmallData() : m_storage.large.data; }
    [[nodiscard]] const value_type* GetData() const { return IsSmall() ? GetSmallData() : m_storage.large.data; }
    value_type* operator*() { return GetData(); }
    const value_type* operator*() const { return GetData(); }

    [[nodiscard]] size_type GetSize() const { return IsSmall() ? GetSmallSize() : m_storage.large.size; }

    /**
     * @brief Number of code units the string can hold, the null terminator included. A string of GetCapacity() - 1 code units is full.
     * Note that this counts differently from DynamicArray, which has no terminator to account for.
     */
    [[nodiscard]] size_type GetCapacity() const { return IsSmall() ? k_sso_capacity : m_storage.large.capacity; }

    [[nodiscard]] bool IsEmpty() const { return GetSize() == 0; }
    [[nodiscard]] bool empty() const { return GetSize() == 0; }

    /**
     * @brief Override a string with a specific number of code units.
     * @param count Number of code units to assign.
     * @param value Value of the code unit to assign.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfMemory if the string could not be grown.
     */
    ErrorCode Assign(size_type count, CodeUnitType value);

    /**
     * Override a string with another string or a view. Assigning a string to itself, or a view of part of it, is allowed.
     * @param other String to assign.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfMemory if the string could not be grown.
     */
    ErrorCode Assign(view_type other);

    /**
     * @brief Override a string with a substring of another string.
     * @param other String to assign.
     * @param pos Position in the other string to start assigning from. May be equal to the size of the other string, which assigns an
     * empty string.
     * @param count Number of code units to assign. If count is equal to k_npos, the entire string starting from pos will be assigned.
     * Default is k_npos.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfBounds if pos is out of bounds of the other string or count is
     * larger than the amount of code units in the other string starting from pos. ErrorCode::OutOfMemory if the string could not be
     * grown. Assigning part of this string to itself is allowed.
     */
    ErrorCode Assign(view_type other, size_type pos, size_type count = k_npos);

    /**
     * Override a string by moving other string into it.
     * @param other String to move.
     */
    void Assign(String&& other);

    /**
     * Override a string with a list of code units.
     * @param init_list Code units to assign.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfMemory if the string could not be grown.
     */
    ErrorCode Assign(std::initializer_list<CodeUnitType> init_list);

    /**
     * @brief Override a string with a specific number of code units from a null-terminated string.
     * @param str Pointer to the null-terminated string to assign.
     * @param count Number of code units to assign. If count is equal to k_npos, the entire string starting from str will be assigned.
     * Default is k_npos.
     * @return ErrorCode::Success in case of a success. ErrorCode::InvalidArgument if str is nullptr. ErrorCode::OutOfBounds if count is larger
     * then the size of the null-terminated string. ErrorCode::OutOfMemory if the string could not be grown.
     */
    ErrorCode Assign(const CodeUnitType* str, size_type count = k_npos);

    /**
     * @brief Override a string with a range specified using random access iterators.
     * @tparam InputIt Type of the input iterator. Must be a random access iterator.
     * @param start_it Start of the range.
     * @param end_it End of the range.
     * @return ErrorCode::Success in case of a success. ErrorCode::InvalidArgument if start_it is greater than end_it.
     * ErrorCode::SelfNotAllowed if the range is the same as the current string. ErrorCode::OutOfMemory if the string could not be grown.
     */
    template <typename InputIt>
        requires RandomAccessIterator<InputIt>
    ErrorCode Assign(InputIt start_it, InputIt end_it);

    /**
     * Get the code unit at an index the caller knows is in range. Checked in a debug build only.
     * @param pos Index of the code unit. Must be below GetSize().
     * @return Reference to the code unit.
     */
    CodeUnitType& GetUnchecked(size_type pos);
    const CodeUnitType& GetUnchecked(size_type pos) const;

    /**
     * Get the code unit at an index.
     * @param pos Index of the code unit.
     * @return Reference to the code unit, or ErrorCode::OutOfBounds when the index is not below GetSize().
     */
    [[nodiscard]] Expected<CodeUnitType&, ErrorCode> operator[](size_type pos);
    [[nodiscard]] Expected<const CodeUnitType&, ErrorCode> operator[](size_type pos) const;

    /**
     * @brief Get the first code unit in the string.
     * @return Reference to the first code unit in case of a success. ErrorCode::OutOfBounds if the string is empty.
     */
    Expected<CodeUnitType&, ErrorCode> Front();
    [[nodiscard]] Expected<const CodeUnitType&, ErrorCode> Front() const;

    /**
     * @brief Get the last code unit in the string.
     * @return Reference to the last code unit in case of a success. ErrorCode::OutOfBounds if the string is empty.
     */
    Expected<CodeUnitType&, ErrorCode> Back();
    [[nodiscard]] Expected<const CodeUnitType&, ErrorCode> Back() const;

    /**
     * Reserve memory for a specific number of code units, the null terminator included. Reserve(n) therefore leaves room for n - 1 code
     * units of text, matching GetCapacity. Does nothing when the requested capacity is not larger than the current one.
     * @param new_capacity Number of code units to reserve memory for, terminator included.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfMemory if the string could not be grown, in which case the string is
     * left as it was.
     */
    ErrorCode Reserve(size_type new_capacity);

    /**
     * Resize the string to a specific size. If new code units are added they will be initialized with the default value of the code unit.
     * @param new_size New size of the string.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfMemory if the string could not be grown.
     */
    ErrorCode Resize(size_type new_size);

    /**
     * Resize the string to a specific size. If new code units are added they will be initialized with the provided value.
     * @param new_size New size of the string.
     * @param value Value of the code unit to initialize the new code units with.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfMemory if the string could not be grown.
     */
    ErrorCode Resize(size_type new_size, CodeUnitType value);

    /**
     * Set the size of the string to 0. Does not deallocate memory.
     */
    void Clear();

    /**
     * Remove the last code unit from the string.
     * @return ErrorCode::Success, or ErrorCode::OutOfBounds when the string is empty.
     */
    ErrorCode PopBack();

    /**
     * Give up any capacity beyond what the current contents need. Does nothing when the string is small enough to live inline. Invalidates
     * every iterator and pointer into the string when it moves the code units.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfMemory if the smaller buffer could not be taken, in which case the
     * string keeps the one it has.
     */
    ErrorCode ShrinkToFit();

    /**
     * Cut the string at its first null code unit, for a string a C function has written into. Does nothing when it holds none.
     */
    void TruncateAtNull();

    /** Remove ASCII whitespace from both ends of the string: space, tab, line feed and carriage return. */
    void StripAsciiWhitespace();

    /** Remove ASCII whitespace from the start of the string: space, tab, line feed and carriage return. */
    void StripAsciiWhitespaceStart();

    /** Remove ASCII whitespace from the end of the string: space, tab, line feed and carriage return. */
    void StripAsciiWhitespaceEnd();

    /**
     * Replace a range of the string with another string. The range may be empty, in which case this inserts, and the replacement may be
     * empty, in which case this erases.
     * @param start_pos Position where the replaced range starts. May be equal to the size of the string.
     * @param count Number of code units to replace. Clamped to what is left in the string.
     * @param other String to put in place of the range. May be this string.
     * @return Iterator pointing to the first code unit of the replacement in case of a success. ErrorCode::OutOfBounds if start_pos is
     * greater than the size of the string. ErrorCode::OutOfMemory if the string could not be grown.
     */
    Expected<iterator, ErrorCode> Replace(size_type start_pos, size_type count, view_type other);

    /**
     * Replace a range of the string with a null-terminated string.
     * @param start_pos Position where the replaced range starts. May be equal to the size of the string.
     * @param count Number of code units to replace. Clamped to what is left in the string.
     * @param other Code units to put in place of the range. May point into this string.
     * @param other_count Number of code units to read from other. If equal to k_npos, everything up to the null terminator is used.
     * @return Iterator pointing to the first code unit of the replacement in case of a success. ErrorCode::OutOfBounds if start_pos is
     * greater than the size of the string. ErrorCode::InvalidArgument if other is nullptr. ErrorCode::OutOfMemory if the string could not be
     * grown.
     */
    Expected<iterator, ErrorCode> Replace(size_type start_pos, size_type count, const CodeUnitType* other,
                                          size_type other_count = k_npos);

    /**
     * Replace a range of the string with another string.
     * @param first Iterator pointing to the first code unit to replace.
     * @param last Iterator pointing one past the last code unit to replace.
     * @param other String to put in place of the range. May be this string.
     * @return Iterator pointing to the first code unit of the replacement in case of a success. ErrorCode::OutOfBounds if first or last are
     * out of bounds of the string. ErrorCode::InvalidArgument if first is greater than last. ErrorCode::OutOfMemory if the string could not
     * be grown.
     */
    Expected<iterator, ErrorCode> Replace(const_iterator first, const_iterator last, view_type other);

    /**
     * Replace every occurrence of a sub-string. Scanning continues after the replacement, so a replacement that contains the needle does
     * not feed back into the search.
     * @param needle Sub-string to look for. An empty needle matches nothing.
     * @param replacement String to put in place of each occurrence.
     * @return How many occurrences were replaced. ErrorCode::OutOfMemory if the string could not be grown, in which case the replacements
     * made up to that point stand.
     */
    Expected<size_type, ErrorCode> ReplaceAll(view_type needle, view_type replacement);

    /**
     * Replace the first occurrence of a sub-string.
     * @param needle Sub-string to look for. An empty needle matches nothing.
     * @param replacement String to put in place of the occurrence.
     * @return True when an occurrence was found and replaced. ErrorCode::OutOfMemory if the string could not be grown.
     */
    Expected<bool, ErrorCode> ReplaceFirst(view_type needle, view_type replacement);

    /**
     * Get a sub-string of this string.
     * @param start_pos Position to start the sub-string from. May be equal to the size of the string, which yields an empty sub-string.
     * @param count Number of code units to include. If count is equal to k_npos, or reaches past the end, the rest of the string is used.
     * @param allocator Allocator to use for the result. If nullptr, the default allocator will be used.
     * @return Sub-string in case of a success. ErrorCode::OutOfBounds if start_pos is greater than the size of the string.
     * ErrorCode::OutOfMemory if the sub-string could not be allocated.
     */
    [[nodiscard]] Expected<String, ErrorCode> GetSubString(size_type start_pos = 0, size_type count = k_npos,
                                                           allocator_type* allocator = nullptr) const;

    /**
     * Check whether the string contains a sub-string. An empty needle is always contained.
     * @param needle Sub-string to look for.
     * @return True when the needle occurs in the string.
     */
    [[nodiscard]] bool Contains(view_type needle) const;

    /**
     * Check whether the string contains a sub-string.
     * @param needle Null-terminated sub-string to look for. A nullptr is never contained.
     * @return True when the needle occurs in the string.
     */
    [[nodiscard]] bool Contains(const CodeUnitType* needle) const;

    /**
     * Check whether the string contains a code unit.
     * @param ch Code unit to look for.
     * @return True when the code unit occurs in the string.
     */
    [[nodiscard]] bool Contains(CodeUnitType ch) const;

    /**
     * Append a code unit to the end of the string.
     * @param ch Code unit to append. May be one of this string's own.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfMemory if the string could not be grown.
     */
    ErrorCode Append(value_type ch);

    /**
     * Append a specific number of code units to the end of the string.
     * @param str Pointer to the code units to append.
     * @param size Number of code units to append. If size is equal to k_npos, the entire string starting from str will be appended.
     * @return ErrorCode::Success in case of a success. ErrorCode::InvalidArgument if str is nullptr. ErrorCode::OutOfMemory if the string
     * could not be grown.
     */
    ErrorCode Append(const value_type* str, size_type size = k_npos);

    /**
     * Append a specific number of code units to the end of the string.
     * @param count Number of code units to append.
     * @param value Value of the code unit to append.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfMemory if the string could not be grown.
     */
    ErrorCode Append(size_type count, CodeUnitType value);

    /**
     * Append a string or a view to the end of the string. Appending a string to itself, or a view of part of it, is allowed.
     * @param other String to append.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfMemory if the string could not be grown.
     */
    ErrorCode Append(view_type other);

    /**
     * Append a substring of another string to the end of the string.
     * @param other String to append.
     * @param pos Position in the other string to start appending from. May be equal to the size of the other string, which appends
     * nothing.
     * @param count Number of code units to append. If count is equal to k_npos, the entire string starting from pos
     * will be appended.
     * @return ErrorCode::Success in case of a success. ErrorCode::OutOfBounds if pos is greater than the size of the other string or
     * count is larger than what is left in it after pos. ErrorCode::OutOfMemory if the string could not be grown.
     */
    ErrorCode Append(view_type other, size_type pos, size_type count = k_npos);

    /**
     * Append a range specified using random access iterators to the end of the string.
     * @tparam InputIt Type of the input iterator. Must be a random access iterator.
     * @param begin_it Iterator pointing to the first code unit in the string to append.
     * @param end_it Iterator pointing to the code unit after the last code unit in the string to append.
     * @return ErrorCode::Success in case of a success. ErrorCode::InvalidArgument if begin is greater than end.
     * ErrorCode::SelfNotAllowed if the range is the same as the current string. ErrorCode::OutOfMemory if the string could not be grown.
     */
    template <typename InputIt>
        requires RandomAccessIterator<InputIt>
    ErrorCode Append(InputIt begin_it, InputIt end_it);

    /**
     * @brief Insert a code unit at a specific position in the string.
     * @param start_pos Position in the string to insert the code unit at.
     * @param count Number of code units to insert.
     * @param value Value of the code unit to insert.
     * @return Iterator pointing to the first inserted code unit in case of a success. ErrorCode::OutOfBounds if start_pos is out of bounds
     * of the string. ErrorCode::OutOfMemory if the string could not be grown.
     */
    Expected<iterator, ErrorCode> Insert(size_type start_pos, size_type count, CodeUnitType value);

    /**
     * @brief Insert a string at a specific position in the string.
     * @param start_pos Position in the string to insert the string at.
     * @param str Pointer to the string to insert.
     * @param count Number of code units to insert. If count is equal to k_npos, the entire string starting from str will be inserted.
     * @return Iterator pointing to the first inserted code unit in case of a success. ErrorCode::OutOfBounds if start_pos is out of bounds
     * of the string. ErrorCode::InvalidArgument if str is nullptr. ErrorCode::OutOfMemory if the string could not be grown.
     */
    Expected<iterator, ErrorCode> Insert(size_type start_pos, const CodeUnitType* str, size_type count = k_npos);

    /**
     * @brief Insert a string at a specific position in the string.
     * @param start_pos Position in the string to insert the string at.
     * @param other String to insert.
     * @param other_start_pos Position in the other string to start inserting from.
     * @param count Number of code units to insert. If count is equal to k_npos, the entire string starting from other_start_pos will be
     * inserted.
     * @return Iterator pointing to the first inserted code unit in case of a success. ErrorCode::OutOfBounds if start_pos is out of bounds
     * of the string, if other_start_pos is out of bounds of the other string, or if count exceeds what is left in the other string after
     * other_start_pos. Inserting a string into itself is allowed. ErrorCode::OutOfMemory if the string could not be grown.
     */
    Expected<iterator, ErrorCode> Insert(size_type start_pos, view_type other, size_type other_start_pos = 0, size_type count = k_npos);

    /**
     * @brief Insert a code unit at a specific position in the string.
     * @param start Iterator pointing to the position in the string to insert the code unit at.
     * @param value Value of the code unit to insert.
     * @param count Number of code units to insert. Default is 1.
     * @return Iterator pointing to the first inserted code unit in case of a success. ErrorCode::OutOfBounds if start is out of bounds of
     * the string. ErrorCode::OutOfMemory if the string could not be grown.
     */
    Expected<iterator, ErrorCode> Insert(iterator start, CodeUnitType value, size_type count = 1);
    Expected<iterator, ErrorCode> Insert(const_iterator start, CodeUnitType value, size_type count = 1);

    /**
     * @brief Insert a string at a specific position in the string.
     * @tparam InputIt Type of the input iterator.
     * @param start Iterator pointing to the position in the string to insert the string at.
     * @param begin Iterator pointing to the first code unit in the string to insert.
     * @param end Iterator pointing to the code unit after the last code unit in the string to insert.
     * @return Iterator pointing to the first inserted code unit in case of a success. ErrorCode::OutOfBounds if start is out of bounds of
     * the string. ErrorCode::InvalidArgument if begin is greater than end. ErrorCode::SelfNotAllowed if begin points into this string,
     * matching Append and Assign. ErrorCode::OutOfMemory if the string could not be grown.
     */
    template <typename InputIt>
        requires RandomAccessIterator<InputIt>
    Expected<iterator, ErrorCode> Insert(iterator start, InputIt begin, InputIt end);
    template <typename InputIt>
        requires RandomAccessIterator<InputIt>
    Expected<iterator, ErrorCode> Insert(const_iterator start, InputIt begin, InputIt end);

    /**
     * @brief Erase a range of code units from the string.
     * @param start_pos Position in the string to start erasing from.
     * @param count Number of code units to erase. If count is equal to k_npos, the entire string starting from start_pos will be erased.
     * A start_pos equal to the size of the string erases nothing.
     * @return Iterator pointing to the code unit after the last erased code unit in case of a success. ErrorCode::OutOfBounds if start_pos
     * is greater than the size of the string.
     */
    Expected<iterator, ErrorCode> Erase(size_type start_pos = 0, size_type count = k_npos);

    /**
     * @brief Erase a code unit at a specific position in the string.
     * @param pos Position in the string to erase the code unit from.
     * @return Reference to the current string instance in case of a success. ErrorCode::OutOfBounds if pos is out of bounds of the string,
     */
    Expected<iterator, ErrorCode> Erase(iterator pos);
    Expected<iterator, ErrorCode> Erase(const_iterator pos);

    /**
     * @brief Erase a range of code units from the string.
     * @param first Iterator pointing to the first code unit to erase.
     * @param last Iterator pointing to the code unit after the last code unit to erase.
     * @return Iterator pointing to the code unit after the last erased code unit in case of a success. ErrorCode::OutOfBounds if first or
     * last are out of bounds of the string. ErrorCode::InvalidArgument if first is greater than last. An empty range at the end of the
     * string erases nothing.
     */
    Expected<iterator, ErrorCode> Erase(iterator first, iterator last);
    Expected<iterator, ErrorCode> Erase(const_iterator first, const_iterator last);

    /** Reverse the order of the code units. A sequence longer than one code unit comes out reversed too, so is no longer valid. */
    void ReverseCodeUnits();
    /** Reverse the order of the code units from start_it up to end_it. */
    void ReverseCodeUnits(iterator start_it, iterator end_it);

    // Iterators
    iterator Begin() { return iterator(GetData()); }
    iterator End() { return iterator(GetData() + GetSize()); }
    [[nodiscard]] const_iterator Begin() const { return const_iterator(GetData()); }
    [[nodiscard]] const_iterator End() const { return const_iterator(GetData() + GetSize()); }
    [[nodiscard]] const_iterator ConstBegin() const { return const_iterator(GetData()); }
    [[nodiscard]] const_iterator ConstEnd() const { return const_iterator(GetData() + GetSize()); }

    // Compatible with std::begin and std::end
    iterator begin() { return iterator(GetData()); }
    iterator end() { return iterator(GetData() + GetSize()); }
    [[nodiscard]] const_iterator begin() const { return const_iterator(GetData()); }
    [[nodiscard]] const_iterator end() const { return const_iterator(GetData() + GetSize()); }
    [[nodiscard]] const_iterator cbegin() const { return const_iterator(GetData()); }
    [[nodiscard]] const_iterator cend() const { return const_iterator(GetData() + GetSize()); }

    /**
     * @brief Get a reverse iterator pointing to the last code unit. Advancing it steps towards the front.
     */
    reverse_iterator rbegin() { return reverse_iterator(end()); }
    [[nodiscard]] const_reverse_iterator rbegin() const { return const_reverse_iterator(cend()); }
    [[nodiscard]] const_reverse_iterator crbegin() const { return const_reverse_iterator(cend()); }

    /**
     * @brief Get a reverse iterator pointing one before the first code unit.
     */
    reverse_iterator rend() { return reverse_iterator(begin()); }
    [[nodiscard]] const_reverse_iterator rend() const { return const_reverse_iterator(cbegin()); }
    [[nodiscard]] const_reverse_iterator crend() const { return const_reverse_iterator(cbegin()); }

private:
    static_assert(sizeof(void*) == 8, "SSO pointer tagging requires a 64-bit platform");

    [[nodiscard]] static constexpr size_type Min(size_type a, size_type b) { return a > b ? b : a; }

    static constexpr uintptr_t k_sso_flag_bit = uintptr_t(1) << 63;
    static constexpr int k_sso_size_shift = 57;
    static constexpr uintptr_t k_sso_size_mask = uintptr_t(0x3F) << k_sso_size_shift;
    static constexpr uintptr_t k_ptr_mask = (uintptr_t(1) << 57) - 1;

    [[nodiscard]] bool IsSmall() const { return (m_allocator_and_tag & k_sso_flag_bit) != 0; }

    [[nodiscard]] allocator_type* GetAllocatorPtr() const
    {
        return reinterpret_cast<allocator_type*>(m_allocator_and_tag & k_ptr_mask);
    }

    [[nodiscard]] size_type GetSmallSize() const
    {
        return static_cast<size_type>((m_allocator_and_tag & k_sso_size_mask) >> k_sso_size_shift);
    }

    void SetSmallSize(size_type new_size)
    {
        m_allocator_and_tag = (m_allocator_and_tag & k_ptr_mask)
                            | k_sso_flag_bit
                            | (static_cast<uintptr_t>(new_size) << k_sso_size_shift);
    }

    void InitSmall(allocator_type* alloc, size_type size)
    {
        m_allocator_and_tag = reinterpret_cast<uintptr_t>(alloc)
                            | k_sso_flag_bit
                            | (static_cast<uintptr_t>(size) << k_sso_size_shift);
    }

    void InitLarge(allocator_type* alloc)
    {
        m_allocator_and_tag = reinterpret_cast<uintptr_t>(alloc);
    }

    void SetSize(size_type new_size)
    {
        if (IsSmall())
            SetSmallSize(new_size);
        else
            m_storage.large.size = new_size;
    }

    value_type* GetSmallData() { return reinterpret_cast<value_type*>(m_storage.raw); }
    [[nodiscard]] const value_type* GetSmallData() const { return reinterpret_cast<const value_type*>(m_storage.raw); }

    // Ensures the buffer holds at least required_capacity code units, terminator included. Capacity
    // grows by half on every reallocation so that repeated appends stay amortized constant time.
    ErrorCode Grow(size_type required_capacity)
    {
        const size_type current_capacity = GetCapacity();
        if (required_capacity <= current_capacity)
        {
            return ErrorCode::Success;
        }
        size_type new_capacity = required_capacity;
        if (current_capacity <= k_max_size / 2)
        {
            const size_type scaled = current_capacity + (current_capacity / 2) + 1;
            new_capacity = scaled > new_capacity ? scaled : new_capacity;
        }
        return Reserve(new_capacity);
    }

    // Ensures room for current_size + added code units plus a terminator.
    ErrorCode GrowForAppend(size_type current_size, size_type added)
    {
        if (added > k_max_size - current_size)
        {
            return ErrorCode::OutOfMemory;
        }
        return Grow(current_size + added + 1);
    }

    // What each Create factory fills the string with. Each expects an empty, freshly built string.
    ErrorCode Construct(allocator_type* alloc, size_type count, CodeUnitType value);
    ErrorCode Construct(allocator_type* alloc, const CodeUnitType* str, size_type count);
    ErrorCode Construct(allocator_type* alloc, std::initializer_list<CodeUnitType> init_list);
    template <typename InputIt>
        requires RandomAccessIterator<InputIt>
    ErrorCode ConstructFromRange(allocator_type* alloc, InputIt start, InputIt end);

    // Builds the initial storage for a string of exactly count code units and writes the terminator.
    // The code units themselves are left uninitialized. Only valid on a freshly default-initialized
    // object, since it assumes m_storage is still zeroed. Leaves an empty string behind on failure.
    ErrorCode InitStorage(allocator_type* alloc, size_type count)
    {
        if (!IsValidSize(count))
        {
            InitSmall(alloc, 0);
            m_storage.raw[0] = 0;
            return ErrorCode::OutOfMemory;
        }
        if (count + 1 <= k_sso_capacity)
        {
            InitSmall(alloc, count);
            GetSmallData()[count] = 0;
            return ErrorCode::Success;
        }
        // Allocate reads the allocator back out of the tag, so it has to be stored first. Start from
        // the empty small state, which is what a failed allocation should leave behind anyway.
        InitSmall(alloc, 0);
        m_storage.raw[0] = 0;
        value_type* new_data = Allocate(count + 1);
        if (new_data == nullptr) [[unlikely]]
        {
            return ErrorCode::OutOfMemory;
        }
        InitLarge(alloc);
        m_storage.large.data = new_data;
        m_storage.large.size = count;
        m_storage.large.capacity = count + 1;
        new_data[count] = 0;
        return ErrorCode::Success;
    }

    // Changes the capacity of the heap buffer to new_capacity code units with the buffer staying where
    // it is, which the allocator may refuse. The contents are not touched either way.
    bool ResizeLarge(size_type new_capacity)
    {
        if (IsSmall() || m_storage.large.data == nullptr || new_capacity > k_max_size + 1)
        {
            return false;
        }
        if (!GetAllocatorPtr()->Resize(m_storage.large.data, m_storage.large.capacity * sizeof(value_type),
                                       new_capacity * sizeof(value_type)))
        {
            return false;
        }
        m_storage.large.capacity = new_capacity;
        return true;
    }

    // Makes room for new_size code units plus a terminator, discarding the current contents. The new
    // buffer is allocated before the old one is released so that a failed allocation leaves the
    // string unchanged rather than holding a dangling pointer.
    ErrorCode PrepareForOverwrite(size_type new_size)
    {
        if (!IsValidSize(new_size))
        {
            return ErrorCode::OutOfMemory;
        }
        if (new_size + 1 <= GetCapacity() || ResizeLarge(new_size + 1))
        {
            return ErrorCode::Success;
        }
        value_type* new_data = Allocate(new_size + 1);
        if (new_data == nullptr) [[unlikely]]
        {
            return ErrorCode::OutOfMemory;
        }
        if (!IsSmall() && m_storage.large.data != nullptr)
        {
            Deallocate(m_storage.large.data);
        }
        allocator_type* alloc = GetAllocatorPtr();
        InitLarge(alloc);
        m_storage.large.data = new_data;
        m_storage.large.size = 0;
        m_storage.large.capacity = new_size + 1;
        return ErrorCode::Success;
    }

    // A view's code units, or an empty string for a view that has none, for the overloads taking a pointer that reject null.
    static const value_type* GetViewData(view_type view)
    {
        static constexpr value_type k_empty[1] = {};
        return view.GetData() != nullptr ? view.GetData() : k_empty;
    }

    // Returns the offset of str into this string's own buffer, or k_npos when str points somewhere
    // else. Used to re-derive caller pointers that would dangle once the buffer is reallocated.
    [[nodiscard]] size_type GetInternalOffset(const value_type* str) const
    {
        const value_type* data = GetData();
        const uintptr_t address = reinterpret_cast<uintptr_t>(str);
        const uintptr_t buffer_begin = reinterpret_cast<uintptr_t>(data);
        const uintptr_t buffer_end = buffer_begin + GetCapacity() * sizeof(value_type);
        if (address < buffer_begin || address >= buffer_end)
        {
            return k_npos;
        }
        return static_cast<size_type>(str - data);
    }

    // False for sizes that would overflow the byte count or the null-terminator slot.
    static bool IsValidSize(size_type new_size) { return new_size <= k_max_size; }

    // Returns nullptr when the request cannot be served, which is an ordinary result rather than an error.
    inline value_type* Allocate(size_type size);
    inline void Deallocate(value_type* data);

    uintptr_t m_allocator_and_tag = 0;

    union Storage
    {
        struct
        {
            value_type* data;
            size_type size;
            size_type capacity;
        } large;
        u8 raw[k_sso_buf_size];
    } m_storage = {};
};

OPAL_START_DISABLE_WARNINGS
OPAL_DISABLE_MSVC_WARNING(4910)
extern template class OPAL_API String<char8, EncodingUtf8<char8>>;
OPAL_END_DISABLE_WARNINGS

// Forward declare StringView so the StringLike concept can reference it.
template <typename CodeUnitType, typename EncodingType>
class StringView;

template <typename T>
inline constexpr bool k_is_string_value = false;

template <typename CodeUnitType, typename EncodingType>
inline constexpr bool k_is_string_value<String<CodeUnitType, EncodingType>> = true;

template <typename T>
inline constexpr bool k_is_string_view_value = false;

template <typename CodeUnitType, typename EncodingType>
inline constexpr bool k_is_string_view_value<StringView<CodeUnitType, EncodingType>> = true;

/** A hash container keyed by strings can be searched with a view, or anything that converts to one, without building a string. */
template <typename CodeUnitType, typename EncodingType>
struct HashLookupKey<String<CodeUnitType, EncodingType>>
{
    using Type = StringView<CodeUnitType, EncodingType>;

    /** @return A string holding the text of the view, on the allocator, or ErrorCode::OutOfMemory. */
    static Expected<String<CodeUnitType, EncodingType>, ErrorCode> MakeKey(const Type& lookup, AllocatorBase* allocator)
    {
        return lookup.ToString(allocator);
    }
};

/**
 * @brief Concept that checks if a type is an instantiation of String or StringView.
 * @tparam T The type to be evaluated.
 */
template <typename T>
concept StringLike = k_is_string_value<T> || k_is_string_view_value<T>;

/**
 * @brief Concept that checks if a type is a string that owns its code units, so it can be grown, cloned and allocated into.
 * @tparam T The type to be evaluated.
 */
template <typename T>
concept OwningStringLike = k_is_string_value<T>;

/**
 * @brief Compare two strings lexicographically.
 * @tparam StringClass Type of the string used. Defines code unit type, encoding and allocator.
 * @param first First string to compare.
 * @param second Second string to compare: a string, a view or a null-terminated string in the encoding of the first.
 * @return 0 if strings are equal, negative value if first is less than second, positive value if first is greater than second.
 */
template <StringLike StringClass>
[[nodiscard]] i32 Compare(const StringClass& first, typename StringClass::view_type second);

/**
 * @brief Compare two strings lexicographically.
 * @tparam StringClass Type of the string used. Defines code unit type, encoding and allocator.
 * @param first First string to compare.
 * @param pos1 Position in the first string to start comparing.
 * @param count1 Number of code units to compare in the first string. If you want to compare from pos1 to the end of the string, set
 * count1 to k_npos.
 * @param second Second string to compare.
 * @return 0 if strings are equal, negative value if first is less than second, positive value if first is greater than second. Returns
 * ErrorCode::OutOfBounds if pos1 is greater than the size of the first string, or count1 reaches past its end.
 */
template <StringLike StringClass>
Expected<i32, ErrorCode> Compare(const StringClass& first, typename StringClass::size_type pos1, typename StringClass::size_type count1,
                                 typename StringClass::view_type second);

/**
 * @brief Compare two strings lexicographically.
 * @tparam StringClass Type of the string used. Defines code unit type, encoding and allocator.
 * @param first First string to compare.
 * @param pos1 Position in the first string to start comparing.
 * @param count1 Number of code units to compare in the first string. If you want to compare from pos1 to the end of the string, set
 * count1 to k_npos.
 * @param second Second string to compare.
 * @param pos2 Position in the second string to start comparing.
 * @param count2 Number of code units to compare in the second string. If you want to compare from pos2 to the end of the string, set
 * count2 to k_npos.
 * @return 0 if strings are equal, negative value if first is less than second, positive value if first is greater than second. Returns
 * ErrorCode::OutOfBounds if pos1 is greater than the size of the first string or pos2 is greater than the size of the second string,
 * or count1 or count2 reaches past the end of its string.
 */
template <StringLike StringClass>
Expected<i32, ErrorCode> Compare(const StringClass& first, typename StringClass::size_type pos1, typename StringClass::size_type count1,
                                 typename StringClass::view_type second, typename StringClass::size_type pos2,
                                 typename StringClass::size_type count2);

/**
 * @brief Compare a string with a null-terminated string lexicographically.
 * @tparam StringClass Type of the string used. Defines code unit type, encoding and allocator.
 * @note The null-terminated string is expected to be in the same encoding as the first string.
 * @param first First string to compare.
 * @param pos1 Position in the first string to start comparing.
 * @param count1 Number of code units to compare in the first string. If count1 is equal to k_npos, the entire string starting from pos1
 * will be compared.
 * @param second Null-terminated string to compare.
 * @return 0 if strings are equal, negative value if first is less than second, positive value if first is greater than second. Returns
 * ErrorCode::OutOfBounds if pos1 is greater than the size of the first string, or count1 reaches past its end. Returns
 * ErrorCode::InvalidArgument if second is nullptr.
 */
template <StringLike StringClass>
Expected<i32, ErrorCode> Compare(const StringClass& first, typename StringClass::size_type pos1, typename StringClass::size_type count1,
                                 const typename StringClass::value_type* second);

/**
 * @brief Compare a string with a null-terminated string lexicographically.
 * @tparam StringClass Type of the string used. Defines code unit type, encoding and allocator.
 * @note The null-terminated string is expected to be in the same encoding as the first string.
 * @param first First string to compare.
 * @param pos1 Position in the first string to start comparing.
 * @param count1 Number of code units to compare in the first string. If count1 is equal to k_npos, the entire string starting from pos1
 * will be compared.
 * @param second Null-terminated string to compare.
 * @param count2 Number of code units to compare in the second string. If count2 is equal to k_npos, the entire string starting from
 * second will be compared.
 * @return 0 if strings are equal, negative value if first is less than second, positive value if first is greater than second. Returns
 * ErrorCode::OutOfBounds if pos1 is greater than the size of the first string, or count1 or count2 reaches past the end of its
 * string. Returns ErrorCode::InvalidArgument if second is nullptr.
 */
template <StringLike StringClass>
Expected<i32, ErrorCode> Compare(const StringClass& first, typename StringClass::size_type pos1, typename StringClass::size_type count1,
                                 const typename StringClass::value_type* second, typename StringClass::size_type count2);

/**
 * @brief Find the first occurrence of a string in another string.
 * @tparam StringClass String type to search in.
 * @param haystack String to search in.
 * @param needle String or view to search for, in the encoding of the haystack.
 * @param start_pos Position in the haystack to start searching from.
 * @return Position of the first occurrence of the needle in the haystack, or nothing if there is none at or after start_pos. An empty
 * needle matches at start_pos, also when that is the end of the haystack, and nowhere when start_pos is past the end.
 */
template <StringLike StringClass>
[[nodiscard]] Optional<typename StringClass::size_type> Find(const StringClass& haystack, typename StringClass::view_type needle,
                                                             typename StringClass::size_type start_pos = 0);

/**
 * @brief Find the first occurrence of a string in another string.
 * @tparam StringClass String type to search in.
 * @param haystack String to search in.
 * @param needle String to search for.
 * @param start_pos Position in the haystack to start searching from.
 * @param needle_count Number of code units to search for in the needle. Includes the null-terminator characters. If needle_count is
 * equal to StringClass::k_npos, the entire needle will be searched for until the first null-terminator character.
 * @return Position of the first occurrence of the needle in the haystack, or nothing if there is none at or after start_pos or the
 * needle is nullptr. An empty needle matches at start_pos, also when that is the end of the haystack, and nowhere when start_pos is
 * past the end.
 */
template <StringLike StringClass>
[[nodiscard]] Optional<typename StringClass::size_type> Find(const StringClass& haystack, const typename StringClass::value_type* needle,
                                                             typename StringClass::size_type start_pos = 0,
                                                             typename StringClass::size_type needle_count = StringClass::k_npos);

/**
 * @brief Find the first occurrence of a character in another string.
 * @tparam StringClass String type to search in.
 * @param haystack String to search in.
 * @param ch Character to search for.
 * @param start_pos Position in the haystack to start searching from.
 * @return Position of the first occurrence of the character in the haystack, or nothing if there is none at or after start_pos.
 */
template <StringLike StringClass>
[[nodiscard]] Optional<typename StringClass::size_type> Find(const StringClass& haystack, const typename StringClass::value_type& ch,
                                                             typename StringClass::size_type start_pos = 0);

/**
 * @brief Find the last occurrence of a string in another string.
 * @tparam StringClass String type to search in.
 * @param haystack String to search in.
 * @param needle String or view to search for, in the encoding of the haystack.
 * @param start_pos Last position in the haystack at which a match may begin. Searching goes from there towards the front. If it is
 * past the last position a match could begin at, the entire haystack will be searched.
 * @return Position of the last occurrence of the needle in the haystack, or nothing if there is none. An empty needle matches at
 * start_pos, or at the end of the haystack when start_pos is past it.
 */
template <StringLike StringClass>
[[nodiscard]] Optional<typename StringClass::size_type> ReverseFind(const StringClass& haystack, typename StringClass::view_type needle,
                                                                    typename StringClass::size_type start_pos = StringClass::k_npos);

/**
 * @brief Find the last occurrence of a string in another string.
 * @tparam StringClass String type to search in.
 * @param haystack String to search in.
 * @param needle String to search for.
 * @param start_pos Last position in the haystack at which a match may begin. Searching goes from there towards the front. If it is
 * past the last position a match could begin at, the entire haystack will be searched.
 * @param needle_count Number of code units to search for in the needle. Includes the null-terminator characters. If needle_count is
 * equal to StringClass::k_npos, the entire needle will be searched for until the first null-terminator character.
 * @return Position of the last occurrence of the needle in the haystack, or nothing if there is none or the needle is nullptr. An
 * empty needle matches at start_pos, or at the end of the haystack when start_pos is past it.
 */
template <StringLike StringClass>
[[nodiscard]] Optional<typename StringClass::size_type> ReverseFind(const StringClass& haystack,
                                                                    const typename StringClass::value_type* needle,
                                                                    typename StringClass::size_type start_pos = StringClass::k_npos,
                                                                    typename StringClass::size_type needle_count = StringClass::k_npos);

/**
 * @brief Find the last occurrence of a character in another string.
 * @tparam StringClass String type to search in.
 * @param haystack String to search in.
 * @param ch Character to search for.
 * @param start_pos Last position in the haystack at which a match may begin. Searching goes from there towards the front. If it is
 * past the last position a match could begin at, the entire haystack will be searched.
 * @return Position of the last occurrence of the character in the haystack, or nothing if there is none.
 */
template <StringLike StringClass>
[[nodiscard]] Optional<typename StringClass::size_type> ReverseFind(const StringClass& haystack, const typename StringClass::value_type& ch,
                                                                    typename StringClass::size_type start_pos = StringClass::k_npos);

/** What Transcode does with input that does not decode, or a code point the output encoding cannot hold. */
enum class InvalidSequencePolicy : u8
{
    /** Stop and report the encoding's error. */
    Fail,
    /**
     * Write U+FFFD REPLACEMENT CHARACTER in its place - or '?' where the output encoding has no U+FFFD - and carry on: one
     * replacement for each code unit that does not start a valid sequence, and one for a sequence cut short at the end.
     */
    Replace,
};

/**
 * Transcode a string from one encoding to another.
 * @tparam InputStringClass Type of the input string or view. Defines code unit type and encoding. Needs to be DecodableEncoding.
 * @tparam InputStringClass Type of the output string. Defines code unit type and encoding. Needs to be EncodableEncoding.
 * @param input Input string to transcode.
 * @param output Output string to store the transcoded result. Grown as needed and resized to the length of the result, so it does not
 * need to be sized by the caller. Its contents are unspecified if transcoding fails. It cannot be what the input views.
 * @param policy What to do with input that does not decode or a code point the output encoding cannot hold.
 * @return ErrorCode::Success if transcoding was successful. ErrorCode::OutOfMemory when the output string cannot be grown.
 * ErrorCode::SelfNotAllowed when the input is stored in the output string, which is then left as it was. Other error codes depend on
 * the encoding implementation and only come with InvalidSequencePolicy::Fail.
 */
template <typename InputStringClass, typename OutputStringClass>
    requires Opal::DecodableEncoding<typename InputStringClass::encoding_type> &&
             Opal::EncodableEncoding<typename OutputStringClass::encoding_type>
ErrorCode Transcode(const InputStringClass& input, OutputStringClass& output, InvalidSequencePolicy policy = InvalidSequencePolicy::Fail);

/**
 * Find the first sequence of code units that does not decode in the string's encoding, a sequence cut short at the end included.
 * What counts as well-formed is what the encoding's DecodeOne accepts.
 * @return Position of the first code unit of that sequence, or nothing when the whole string decodes.
 */
template <StringLike StringClass>
    requires Opal::DecodableEncoding<typename StringClass::encoding_type>
[[nodiscard]] Optional<typename StringClass::size_type> FindInvalidSequence(const StringClass& str);

/** @return Whether every code unit of the string decodes in its encoding. */
template <StringLike StringClass>
    requires Opal::DecodableEncoding<typename StringClass::encoding_type>
[[nodiscard]] bool IsWellFormed(const StringClass& str);

/**
 * Whether a position in the string is where a code point starts: the start, the end, or a code unit that does not continue the
 * sequence before it. In UTF-8 that is any byte other than a continuation byte, and in UTF-16 any unit other than a low surrogate
 * after a high one. A position past the end is a contract violation.
 */
template <StringLike StringClass>
    requires Opal::UnicodeEncoding<typename StringClass::encoding_type>
[[nodiscard]] bool IsCodePointBoundary(const StringClass& str, typename StringClass::size_type pos);

/** A code point read from a string, and the position of the code unit it starts at. */
struct DecodedCodePoint
{
    u64 position = 0;
    uchar32 code_point = 0;
};

/**
 * Walks the code points of a run of code units. A code unit that does not start a valid sequence reads as U+FFFD REPLACEMENT
 * CHARACTER and the walk goes on from the code unit after it; a sequence cut short at the end reads as one U+FFFD and ends the walk.
 */
template <typename CodeUnitType, typename EncodingType>
class CodePointIterator
{
public:
    using value_type = DecodedCodePoint;
    using difference_type = i64;
    using reference = const DecodedCodePoint&;
    using pointer = const DecodedCodePoint*;
    using iterator_category = std::forward_iterator_tag;

    /** An iterator at the end. */
    CodePointIterator() = default;
    /** An iterator at the first code point of the code units from `begin` to `end`. */
    CodePointIterator(const CodeUnitType* begin, const CodeUnitType* end);

    reference operator*() const { return m_current; }
    pointer operator->() const { return &m_current; }
    CodePointIterator& operator++();
    CodePointIterator operator++(int);

    bool operator==(const CodePointIterator& other) const;

private:
    void ReadNext();

    const CodeUnitType* m_begin = nullptr;
    const CodeUnitType* m_next = nullptr;
    const CodeUnitType* m_end = nullptr;
    DecodedCodePoint m_current;
    bool m_is_at_end = true;
    EncodingType m_decoder;
};

/** The code points of a string, for a range-based for loop. It points into the string, which has to outlive it. */
template <typename CodeUnitType, typename EncodingType>
class CodePointRange
{
public:
    using iterator = CodePointIterator<CodeUnitType, EncodingType>;

    CodePointRange(const CodeUnitType* data, u64 size) : m_data(data), m_size(size) {}

    iterator begin() const { return iterator(m_data, m_data + m_size); }
    iterator end() const { return iterator(); }

private:
    const CodeUnitType* m_data;
    u64 m_size;
};

/**
 * The code points of a string, each with the position it starts at. See CodePointIterator for what code units that do not decode
 * read as.
 * @code
 * for (const auto [position, code_point] : Opal::CodePoints(text)) { ... }
 * @endcode
 */
template <StringLike StringClass>
    requires DecodableEncoding<typename StringClass::encoding_type>
[[nodiscard]] CodePointRange<typename StringClass::value_type, typename StringClass::encoding_type> CodePoints(const StringClass& str)
{
    return {str.GetData(), str.GetSize()};
}

/**
 * @brief Get a substring from a string.
 * @tparam StringClass Type of the string used. Defines code unit type, encoding and allocator.
 * @param str String to get the substring from.
 * @param start_pos Position in the string to start the substring from. Default is 0. May be equal to the size of the string, which yields
 * an empty substring.
 * @param count Number of code units to include in the substring. If count is equal to StringClass::k_npos, the entire string starting from
 * start_pos will be included.
 * @param allocator Allocator to use for allocating the result. If nullptr, the default allocator will be used. Ignored when StringClass
 * is a view, in which case the result is a view into the same buffer and nothing is allocated.
 * @return Substring in case of a success. ErrorCode::OutOfBounds if start_pos is greater than the size of the string.
 * ErrorCode::OutOfMemory if the substring could not be allocated.
 */
template <StringLike StringClass>
Expected<StringClass, ErrorCode> GetSubString(const StringClass& str, typename StringClass::size_type start_pos = 0,
                                              typename StringClass::size_type count = StringClass::k_npos,
                                              AllocatorBase* allocator = nullptr);

/**
 * @brief Get the length of a null-terminated string.
 * @tparam CodeUnitType Type of the code unit in the string.
 * @param str Null-terminated string to get the length of.
 * @return Length of the string. If str is nullptr, returns 0.
 */
template <typename CodeUnitType>
u64 GetStringLength(const CodeUnitType* str);

/**
 * @brief Check if a given string starts with a specified prefix.
 * @tparam StringClass Type of the string used. Defines code unit type, encoding and allocator.
 * @param str String which to check.
 * @param prefix Prefix which to use: a string, a view or a null-terminated string in the encoding of str. An empty prefix, a
 * nullptr included, matches any string.
 * @return Returns true if str starts with prefix, false otherwise.
 */
template <StringLike StringClass>
bool StartsWith(const StringClass& str, typename StringClass::view_type prefix);

/**
 * @brief Check if a given string starts with a specified code unit.
 * @tparam StringClass Type of the string used. Defines code unit type, encoding and allocator.
 * @param str String which to check.
 * @param ch Code unit which to use.
 * @return Returns true if str starts with ch, false otherwise. An empty string starts with nothing.
 */
template <StringLike StringClass>
bool StartsWith(const StringClass& str, const typename StringClass::value_type& ch);

/**
 * @brief Check if a given string ends with a specified suffix.
 * @tparam StringClass Type of the string used. Defines code unit type, encoding and allocator.
 * @param str String which to check.
 * @param suffix Suffix which to use: a string, a view or a null-terminated string in the encoding of str. An empty suffix, a
 * nullptr included, matches any string.
 * @return Returns true if str ends with suffix, false otherwise.
 */
template <StringLike StringClass>
bool EndsWith(const StringClass& str, typename StringClass::view_type suffix);

/**
 * @brief Check if a given string ends with a specified code unit.
 * @tparam StringClass Type of the string used. Defines code unit type, encoding and allocator.
 * @param str String which to check.
 * @param ch Code unit which to use.
 * @return Returns true if str ends with ch, false otherwise. An empty string ends with nothing.
 */
template <StringLike StringClass>
bool EndsWith(const StringClass& str, const typename StringClass::value_type& ch);

/**
 * @brief Check if a given string holds another anywhere. String has this as a member; this is what a view uses.
 * @tparam StringClass Type of the string used. Defines code unit type, encoding and allocator.
 * @param str String to search in.
 * @param needle What to look for. An empty needle is held by any string.
 * @return Returns true if needle occurs in str, false otherwise.
 */
template <StringLike StringClass>
bool Contains(const StringClass& str, typename StringClass::view_type needle);

template <StringLike StringClass>
bool Contains(const StringClass& str, const typename StringClass::value_type* needle);

template <StringLike StringClass>
bool Contains(const StringClass& str, const typename StringClass::value_type& ch);

/** The parts of a string before and after the delimiter Split found in it. */
template <StringLike StringClass>
struct SplitParts
{
    StringClass before;
    StringClass after;
};

/**
 * Split a string into the parts before and after the first occurrence of a delimiter.
 * @param str String to split.
 * @param delimiter Pattern to find: a string, a view or a null-terminated string in the encoding of str. An empty delimiter never
 * matches.
 * @param allocator Allocator the parts are built on. If nullptr, the default allocator is used. Ignored when StringClass is a view,
 * whose parts are views into the buffer of str.
 * @return The two parts, nothing when the delimiter is not in str, or ErrorCode::OutOfMemory.
 */
template <StringLike StringClass>
[[nodiscard]] Expected<Optional<SplitParts<StringClass>>, ErrorCode> Split(const StringClass& str,
                                                                           typename StringClass::view_type delimiter,
                                                                           AllocatorBase* allocator = nullptr);

/**
 * Split a string around every occurrence of a delimiter.
 * @param str String to split.
 * @param delimiter Pattern to find: a string, a view or a null-terminated string in the encoding of str. An empty delimiter never
 * matches.
 * @param allocator Allocator the array and the parts are built on. If nullptr, the default allocator is used. The parts ignore it
 * when StringClass is a view, and are views into the buffer of str.
 * @return The parts in order, which is str alone when the delimiter is not in it, or ErrorCode::OutOfMemory.
 */
template <StringLike StringClass>
[[nodiscard]] Expected<DynamicArray<StringClass>, ErrorCode> SplitToArray(const StringClass& str, typename StringClass::view_type delimiter,
                                                                          AllocatorBase* allocator = nullptr);

/**
 * The parts of a string around every occurrence of a delimiter, handed out one at a time as views into the string, so splitting
 * takes no memory. Made by SplitToRange and walked with a range-based for loop. The string has to outlive it.
 */
template <typename ViewType>
class SplitRange
{
public:
    using size_type = typename ViewType::size_type;

    class Iterator
    {
    public:
        Iterator() = default;
        Iterator(const SplitRange* range, size_type start) : m_range(range), m_start(start)
        {
            if (m_start != k_end)
            {
                FindPartEnd();
            }
        }

        ViewType operator*() const { return ViewType(m_range->m_text.GetData() + m_start, m_part_end - m_start); }

        Iterator& operator++()
        {
            if (!m_has_delimiter)
            {
                m_start = k_end;
                return *this;
            }
            m_start = m_part_end + m_range->m_delimiter.GetSize();
            FindPartEnd();
            return *this;
        }

        bool operator==(const Iterator& other) const { return m_start == other.m_start; }

    private:
        static constexpr size_type k_end = ~size_type{0};

        void FindPartEnd()
        {
            Optional<size_type> found;
            if (!m_range->m_delimiter.IsEmpty())
            {
                found = Find(m_range->m_text, m_range->m_delimiter, m_start);
            }
            m_has_delimiter = found.HasValue();
            m_part_end = m_has_delimiter ? found.GetValue() : m_range->m_text.GetSize();
        }

        const SplitRange* m_range = nullptr;
        size_type m_start = k_end;
        size_type m_part_end = 0;
        bool m_has_delimiter = false;
    };

    SplitRange(ViewType text, ViewType delimiter) : m_text(text), m_delimiter(delimiter) {}

    Iterator begin() const { return Iterator(this, 0); }
    Iterator end() const { return Iterator(); }

private:
    ViewType m_text;
    ViewType m_delimiter;
};

/**
 * Split a string around every occurrence of a delimiter without taking memory: the parts are views into str, handed out as a range is
 * walked. They are the parts SplitToArray gives, in the same order.
 * @param str String to split. It has to outlive the range.
 * @param delimiter Pattern to find. An empty delimiter never matches.
 * @return The parts, which is str alone when the delimiter is not in it.
 */
template <StringLike StringClass>
[[nodiscard]] SplitRange<typename StringClass::view_type> SplitToRange(const StringClass& str, typename StringClass::view_type delimiter);

/**
 * Get a view of a string without the ASCII whitespace at its ends: space, tab, line feed and carriage return. Unlike the String member
 * of the same name, this leaves the string as it is and takes no memory.
 * @return The view, into the text of str.
 */
template <StringLike StringClass>
[[nodiscard]] typename StringClass::view_type StripAsciiWhitespace(const StringClass& str);
template <StringLike StringClass>
[[nodiscard]] typename StringClass::view_type StripAsciiWhitespaceStart(const StringClass& str);
template <StringLike StringClass>
[[nodiscard]] typename StringClass::view_type StripAsciiWhitespaceEnd(const StringClass& str);

/** A string whose code units can be changed in place: a String or an InPlaceString, not a view. */
template <typename T>
concept MutableStringLike = requires(T& str) {
    typename T::encoding_type;
    { str.GetData() } -> SameAs<typename T::value_type*>;
    { str.GetSize() } -> Convertible<u64>;
};

/**
 * Change the ASCII letters of a string to lower or upper case, in place. Every other code unit, including the parts of a multi-unit
 * sequence, is left as it is, so the text stays valid in any encoding. Takes no memory.
 */
template <MutableStringLike StringClass>
void ToAsciiLower(StringClass& str);
template <MutableStringLike StringClass>
void ToAsciiUpper(StringClass& str);

/**
 * Compare two strings, taking an ASCII letter in either case as the same letter. Every other code unit has to match exactly.
 * @return True when they are equal that way.
 */
template <StringLike StringClass>
[[nodiscard]] bool EqualsIgnoringAsciiCase(const StringClass& left, typename StringClass::view_type right);

/**
 * Add parts to the end of a string, with a separator between each two of them.
 * @param output String to add to: a String, which grows, or an InPlaceString, which has to have room.
 * @param parts Anything a range-based for loop can walk whose elements convert to the view type of output.
 * @param separator Text between two parts.
 * @return ErrorCode::Success, ErrorCode::OutOfMemory when a String could not grow, or ErrorCode::InsufficientSpace when an
 * InPlaceString does not have room. On failure the string is as it was.
 */
template <typename OutputString, typename PartRange>
[[nodiscard]] ErrorCode AppendJoined(OutputString& output, const PartRange& parts, typename OutputString::view_type separator);
template <typename OutputString>
[[nodiscard]] ErrorCode AppendJoined(OutputString& output, std::initializer_list<typename OutputString::view_type> parts,
                                     typename OutputString::view_type separator);

/**
 * Join parts into a new string, with a separator between each two of them.
 * @tparam StringClass Type of the result, StringUtf8 unless given.
 * @param parts Anything a range-based for loop can walk whose elements convert to the view type of StringClass, or a braced list of
 * views.
 * @param separator Text between two parts.
 * @param allocator Allocator for the result. If nullptr, the default allocator is used.
 * @return The joined string, or ErrorCode::OutOfMemory.
 */
template <OwningStringLike StringClass = String<char8, EncodingUtf8<char8>>, typename PartRange>
[[nodiscard]] Expected<StringClass, ErrorCode> Join(const PartRange& parts, typename StringClass::view_type separator,
                                                    AllocatorBase* allocator = nullptr);
template <OwningStringLike StringClass = String<char8, EncodingUtf8<char8>>>
[[nodiscard]] Expected<StringClass, ErrorCode> Join(std::initializer_list<typename StringClass::view_type> parts,
                                                    typename StringClass::view_type separator, AllocatorBase* allocator = nullptr);

/*************************************************************************************************/
/** Most common String specializations. **********************************************************/
/*************************************************************************************************/

using StringUtf8 = String<char8, EncodingUtf8<char8>>;
using StringUtf32 = String<uchar32, EncodingUtf32LE<uchar32>>;
using StringWide = String<char16, EncodingUtf16LE<char16>>;

/*************************************************************************************************/
/** Useful functions not implemented for all string classes. *************************************/
/*************************************************************************************************/

namespace Impl
{

OPAL_API Expected<StringUtf8, ErrorCode> IntegerToString(u64 magnitude, bool is_negative, NumberSystemBase base, u64 min_digit_count,
                                                         AllocatorBase* allocator);
OPAL_API Expected<StringUtf8, ErrorCode> FloatToString(f64 value, i32 decimal_points, AllocatorBase* allocator);
OPAL_API ErrorCode ParseInteger(const char8* text, u64 size, i32 base, u64& out_magnitude, bool& out_is_negative);
OPAL_API ErrorCode ParseFloat(const char8* text, u64 size, f32& out_value);
OPAL_API ErrorCode ParseFloat(const char8* text, u64 size, f64& out_value);

}  // namespace Impl

/**
 * Convert an integer to text. The text is the same under every locale.
 * @param base Number base system used. A negative number has a minus sign in decimal and is written as the bits of its type in
 * every other base.
 * @param add_leading_zeros If true, pad binary, octal and hexadecimal text with zeros up to the bit size of the type.
 * @param allocator Allocator the string is built on. If nullptr, the default allocator will be used.
 * @return Number as a string, with upper case letters for hexadecimal digits. ErrorCode::OutOfMemory if the allocator has no memory
 * for it, which only text too long to be stored in the string itself needs: no decimal number is.
 */
template <Integral T>
[[nodiscard]] Expected<StringUtf8, ErrorCode> NumberToString(T value, NumberSystemBase base = NumberSystemBase::Decimal,
                                                             bool add_leading_zeros = false, AllocatorBase* allocator = nullptr);

/**
 * Convert a floating point number to text in fixed notation. The text is the same under every locale, with '.' as the point.
 * @param decimal_points Number of digits after the point. Six when negative.
 * @param allocator Allocator the string is built on. If nullptr, the default allocator will be used.
 * @return Number as a string. An infinite value gives "inf" or "-inf" and a value that is not a number gives "nan".
 * ErrorCode::OutOfMemory if the allocator has no memory for it, which only text too long to be stored in the string itself needs.
 */
template <FloatingPoint T>
[[nodiscard]] Expected<StringUtf8, ErrorCode> NumberToString(T value, i32 decimal_points = -1, AllocatorBase* allocator = nullptr);

/**
 * Convert text to an integer. The whole text has to be the number: an optional '+' or '-' and then digits, with no spaces around
 * them and nothing after them. Reads the same under every locale.
 * @tparam T Integral type to convert to.
 * @tparam StringClass String or view of 8-bit code units. It does not need to be null-terminated.
 * @param str Text to convert.
 * @param base Number base, from 2 to 36, decimal unless given. If 0, the base comes from the text: hexadecimal after "0x", octal
 * after a leading "0" and decimal otherwise. Base 16 also allows the "0x".
 * @return The number. ErrorCode::InvalidArgument if the text is not a number in that base, or the base is not one of those above.
 * ErrorCode::OutOfBounds if the number does not fit in T.
 */
template <Integral T, StringLike StringClass>
[[nodiscard]] Expected<T, ErrorCode> StringToNumber(const StringClass& str, i32 base = 10);

/** As above, for a null-terminated string. A nullptr is ErrorCode::InvalidArgument. */
template <Integral T>
[[nodiscard]] Expected<T, ErrorCode> StringToNumber(const char8* str, i32 base = 10);

/**
 * Convert text to a floating point number. The whole text has to be the number: an optional '+' or '-', then decimal digits with
 * an optional '.' among them and an optional exponent, or "inf" or "nan". No spaces around it and nothing after it. Reads the
 * same under every locale.
 * @tparam T Floating point type to convert to.
 * @tparam StringClass String or view of 8-bit code units. It does not need to be null-terminated.
 * @param str Text to convert.
 * @note Might take memory from the default allocator on some platforms, for a copy of text longer than a few hundred code units.
 * @return The number nearest to the text. ErrorCode::InvalidArgument if the text is not a number. ErrorCode::OutOfBounds if the
 * number is too large for T, or too small to tell from zero. ErrorCode::OutOfMemory if that copy could not be made.
 */
template <FloatingPoint T, StringLike StringClass>
[[nodiscard]] Expected<T, ErrorCode> StringToNumber(const StringClass& str);

/** As above, for a null-terminated string. A nullptr is ErrorCode::InvalidArgument. */
template <FloatingPoint T>
[[nodiscard]] Expected<T, ErrorCode> StringToNumber(const char8* str);

};  // namespace Opal

#define TEMPLATE_HEADER template <typename CodeUnitType, typename EncodingType>
#define CLASS_HEADER Opal::String<CodeUnitType, EncodingType>

TEMPLATE_HEADER
CLASS_HEADER::String(allocator_type* allocator) noexcept
{
    allocator = allocator == nullptr ? GetDefaultAllocator() : allocator;
    InitSmall(allocator, 0);
    m_storage.raw[0] = 0;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Construct(allocator_type* alloc, size_type count, CodeUnitType value)
{
    OPAL_TRY(InitStorage(alloc, count));
    value_type* buf = GetData();
    for (size_type i = 0; i < count; i++)
    {
        buf[i] = value;
    }
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Construct(allocator_type* alloc, const CodeUnitType* str, size_type count)
{
    if (str == nullptr && count > 0)
    {
        return ErrorCode::InvalidArgument;
    }
    OPAL_TRY(InitStorage(alloc, count));
    value_type* buf = GetData();
    for (size_type i = 0; i < count; i++)
    {
        buf[i] = str[i];
    }
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Construct(allocator_type* alloc, std::initializer_list<CodeUnitType> init_list)
{
    const size_type count = init_list.size();
    OPAL_TRY(InitStorage(alloc, count));
    value_type* buf = GetData();
    for (size_type i = 0; i < count; i++)
    {
        buf[i] = *(init_list.begin() + i);
    }
    return ErrorCode::Success;
}

// TEMPLATE_HEADER
// CLASS_HEADER::String(const String& other, allocator_type* allocator)
//     : m_allocator(allocator == nullptr ? other.m_allocator : allocator), m_size(other.m_size), m_capacity(other.m_capacity)
// {
//     if (other.m_capacity > 0)
//     {
//         m_data = Allocate(other.m_capacity);
//         m_size = other.m_size;
//         m_capacity = other.m_capacity;
//         for (size_type i = 0; i < m_size; i++)
//         {
//             m_data[i] = other.GetData()[i];
//         }
//         m_data[m_size] = 0;
//     }
// }

TEMPLATE_HEADER
CLASS_HEADER::String(String&& other) noexcept
    : m_allocator_and_tag(other.m_allocator_and_tag)
{
    memcpy(&m_storage, &other.m_storage, k_sso_buf_size);
    allocator_type* alloc = other.GetAllocatorPtr();
    other.InitSmall(alloc, 0);
    other.m_storage.raw[0] = 0;
}

TEMPLATE_HEADER
template <typename InputIt>
    requires Opal::RandomAccessIterator<InputIt>
Opal::ErrorCode CLASS_HEADER::ConstructFromRange(allocator_type* alloc, InputIt start, InputIt end)
{
    if (end < start)
    {
        return ErrorCode::InvalidArgument;
    }
    const size_type count = static_cast<size_type>(end - start);
    OPAL_TRY(InitStorage(alloc, count));
    value_type* buf = GetData();
    for (size_type i = 0; i < count; ++i)
    {
        buf[i] = *start;
        ++start;
    }
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::Expected<CLASS_HEADER, Opal::ErrorCode> CLASS_HEADER::Clone(AllocatorBase* allocator) const
{
    return Create(GetData(), GetSize(), allocator);
}

TEMPLATE_HEADER
Opal::Expected<CLASS_HEADER, Opal::ErrorCode> CLASS_HEADER::Create(size_type count, CodeUnitType value, allocator_type* allocator)
{
    using Result = Expected<String, ErrorCode>;
    String out(allocator);
    OPAL_TRY(out.Construct(out.GetAllocatorPtr(), count, value));
    return Result(Move(out));
}

TEMPLATE_HEADER
Opal::Expected<CLASS_HEADER, Opal::ErrorCode> CLASS_HEADER::Create(const CodeUnitType* str, size_type count, allocator_type* allocator)
{
    using Result = Expected<String, ErrorCode>;
    String out(allocator);
    OPAL_TRY(out.Construct(out.GetAllocatorPtr(), str, count));
    return Result(Move(out));
}

TEMPLATE_HEADER
Opal::Expected<CLASS_HEADER, Opal::ErrorCode> CLASS_HEADER::Create(const CodeUnitType* str, allocator_type* allocator)
{
    return Create(str, GetStringLength(str), allocator);
}

TEMPLATE_HEADER
Opal::Expected<CLASS_HEADER, Opal::ErrorCode> CLASS_HEADER::Create(const String& other, size_type pos, allocator_type* allocator)
{
    if (pos > other.GetSize())
    {
        return ErrorCode::OutOfBounds;
    }
    return Create(other.GetData() + pos, other.GetSize() - pos, allocator);
}

TEMPLATE_HEADER
template <typename InputIt>
    requires Opal::RandomAccessIterator<InputIt>
Opal::Expected<CLASS_HEADER, Opal::ErrorCode> CLASS_HEADER::Create(InputIt start, InputIt end, allocator_type* allocator)
{
    String out(allocator);
    OPAL_TRY(out.ConstructFromRange(out.GetAllocatorPtr(), start, end));
    return out;
}

TEMPLATE_HEADER
Opal::Expected<CLASS_HEADER, Opal::ErrorCode> CLASS_HEADER::Create(std::initializer_list<CodeUnitType> init_list,
                                                                    allocator_type* allocator)
{
    using Result = Expected<String, ErrorCode>;
    String out(allocator);
    OPAL_TRY(out.Construct(out.GetAllocatorPtr(), init_list));
    return Result(Move(out));
}

TEMPLATE_HEADER
CLASS_HEADER::String::~String()
{
    if (!IsSmall() && m_storage.large.data != nullptr)
    {
        Deallocate(m_storage.large.data);
    }
}

// TEMPLATE_HEADER
// CLASS_HEADER& CLASS_HEADER::operator=(const String& other)
// {
//     // If the strings are the same, return early
//     if (this == &other)
//     {
//         return *this;
//     }
//
//     if (m_allocator != other.m_allocator)
//     {
//         if (m_allocator != nullptr)
//         {
//             Deallocate(m_data);
//         }
//         m_data = nullptr;
//         m_capacity = 0;
//         m_size = 0;
//         m_allocator = other.m_allocator;
//     }
//     if (m_capacity < other.m_size + 1)
//     {
//         Deallocate(m_data);
//         m_capacity = other.m_capacity;
//         m_data = Allocate(m_capacity);
//     }
//     m_size = other.m_size;
//     memcpy(m_data, other.m_data, m_size * sizeof(CodeUnitType));
//     m_data[m_size] = 0;
//     return *this;
// }

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator=(String&& other) noexcept
{
    if (this == &other)
    {
        return *this;
    }
    if (!IsSmall() && m_storage.large.data != nullptr)
    {
        Deallocate(m_storage.large.data);
    }
    m_allocator_and_tag = other.m_allocator_and_tag;
    memcpy(&m_storage, &other.m_storage, k_sso_buf_size);
    allocator_type* alloc = other.GetAllocatorPtr();
    other.InitSmall(alloc, 0);
    other.m_storage.raw[0] = 0;
    return *this;
}

TEMPLATE_HEADER
bool CLASS_HEADER::operator==(const String& other) const
{
    const size_type my_size = GetSize();
    const size_type other_size = other.GetSize();
    if (my_size != other_size)
    {
        return false;
    }
    if (my_size == 0)
    {
        return true;
    }
    return memcmp(GetData(), other.GetData(), my_size * sizeof(value_type)) == 0;
}

TEMPLATE_HEADER
bool CLASS_HEADER::operator==(const CodeUnitType* other) const
{
    const size_type my_size = GetSize();
    const size_type other_size = GetStringLength(other);
    if (my_size != other_size)
    {
        return false;
    }
    if (my_size == 0)
    {
        return true;
    }
    return memcmp(GetData(), other, my_size * sizeof(value_type)) == 0;
}

TEMPLATE_HEADER
std::strong_ordering CLASS_HEADER::operator<=>(const String& other) const
{
    const size_type my_size = GetSize();
    const size_type other_size = other.GetSize();
    const size_type count = my_size < other_size ? my_size : other_size;
    const value_type* my_data = GetData();
    const value_type* other_data = other.GetData();
    for (size_type i = 0; i < count; ++i)
    {
        if (my_data[i] != other_data[i])
        {
            return my_data[i] < other_data[i] ? std::strong_ordering::less : std::strong_ordering::greater;
        }
    }
    return my_size <=> other_size;
}

TEMPLATE_HEADER
std::strong_ordering CLASS_HEADER::operator<=>(const CodeUnitType* other) const
{
    const size_type my_size = GetSize();
    const size_type other_size = GetStringLength(other);
    const size_type count = my_size < other_size ? my_size : other_size;
    const value_type* my_data = GetData();
    for (size_type i = 0; i < count; ++i)
    {
        if (my_data[i] != other[i])
        {
            return my_data[i] < other[i] ? std::strong_ordering::less : std::strong_ordering::greater;
        }
    }
    return my_size <=> other_size;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Assign(size_type count, CodeUnitType value)
{
    OPAL_TRY(PrepareForOverwrite(count));
    value_type* data = GetData();
    for (size_type i = 0; i < count; i++)
    {
        data[i] = value;
    }
    SetSize(count);
    data[count] = 0;
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Assign(view_type other)
{
    const size_type other_size = other.GetSize();
    // A view into this string fits the buffer it views, so the buffer is not replaced and the offset stays valid.
    const size_type alias_offset = GetInternalOffset(other.GetData());
    OPAL_TRY(PrepareForOverwrite(other_size));
    value_type* data = GetData();
    if (other_size > 0)
    {
        const value_type* source = alias_offset == k_npos ? other.GetData() : data + alias_offset;
        memmove(data, source, other_size * sizeof(CodeUnitType));
    }
    SetSize(other_size);
    data[other_size] = 0;
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Assign(view_type other, size_type pos, size_type count)
{
    const size_type other_size = other.GetSize();
    if (pos > other_size)
    {
        return ErrorCode::OutOfBounds;
    }
    if (count == k_npos)
    {
        count = other_size - pos;
    }
    if (count > other_size - pos)
    {
        return ErrorCode::OutOfBounds;
    }
    return Assign(view_type(other.GetData() + pos, count));
}

TEMPLATE_HEADER
void CLASS_HEADER::Assign(String&& other)
{
    *this = Move(other);
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Assign(std::initializer_list<CodeUnitType> init_list)
{
    const size_type count = init_list.size();
    OPAL_TRY(PrepareForOverwrite(count));
    value_type* data = GetData();
    for (size_type i = 0; i < count; i++)
    {
        data[i] = *(init_list.begin() + i);
    }
    SetSize(count);
    data[count] = 0;
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Assign(const CodeUnitType* str, size_type count)
{
    if (str == nullptr)
    {
        return ErrorCode::InvalidArgument;
    }
    u64 str_size = GetStringLength(str);
    if (count == k_npos)
    {
        count = str_size;
    }
    if (count > str_size)
    {
        return ErrorCode::OutOfBounds;
    }
    return Assign(view_type(str, count));
}

TEMPLATE_HEADER
template <typename InputIt>
    requires Opal::RandomAccessIterator<InputIt>
Opal::ErrorCode CLASS_HEADER::Assign(InputIt start_it, InputIt end_it)
{
    if (start_it > end_it)
    {
        return ErrorCode::InvalidArgument;
    }
    const value_type* my_data = GetData();
    const size_type my_size = GetSize();
    if (&(*start_it) >= my_data && &(*start_it) < my_data + my_size)
    {
        return ErrorCode::SelfNotAllowed;
    }
    u64 count = static_cast<u64>(end_it - start_it);
    OPAL_TRY(PrepareForOverwrite(count));
    value_type* data = GetData();
    for (size_type i = 0; i < count; i++)
    {
        data[i] = *start_it;
        start_it++;
    }
    SetSize(count);
    data[count] = 0;
    return ErrorCode::Success;
}

TEMPLATE_HEADER
CodeUnitType& CLASS_HEADER::GetUnchecked(size_type pos)
{
    OPAL_ASSERT(pos < GetSize(), "Index out of bounds");
    return GetData()[pos];
}

TEMPLATE_HEADER
const CodeUnitType& CLASS_HEADER::GetUnchecked(size_type pos) const
{
    OPAL_ASSERT(pos < GetSize(), "Index out of bounds");
    return GetData()[pos];
}

TEMPLATE_HEADER
Opal::Expected<CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::operator[](size_type pos)
{
    using Result = Expected<CodeUnitType&, ErrorCode>;
    if (pos >= GetSize()) [[unlikely]]
    {
        return Result(Unexpected(ErrorCode::OutOfBounds));
    }
    return Result(GetData()[pos]);
}

TEMPLATE_HEADER
Opal::Expected<const CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::operator[](size_type pos) const
{
    using Result = Expected<const CodeUnitType&, ErrorCode>;
    if (pos >= GetSize()) [[unlikely]]
    {
        return Result(Unexpected(ErrorCode::OutOfBounds));
    }
    return Result(GetData()[pos]);
}

TEMPLATE_HEADER
Opal::Expected<CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::Front()
{
    using ReturnType = Expected<CodeUnitType&, ErrorCode>;
    if (GetSize() == 0)
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    return ReturnType(GetData()[0]);
}

TEMPLATE_HEADER
Opal::Expected<const CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::Front() const
{
    using ReturnType = Expected<const CodeUnitType&, ErrorCode>;
    if (GetSize() == 0)
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    return ReturnType(GetData()[0]);
}

TEMPLATE_HEADER
Opal::Expected<CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::Back()
{
    using ReturnType = Expected<CodeUnitType&, ErrorCode>;
    const size_type sz = GetSize();
    if (sz == 0)
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    return ReturnType(GetData()[sz - 1]);
}

TEMPLATE_HEADER
Opal::Expected<const CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::Back() const
{
    using ReturnType = Expected<const CodeUnitType&, ErrorCode>;
    const size_type sz = GetSize();
    if (sz == 0)
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    return ReturnType(GetData()[sz - 1]);
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Reserve(size_type new_capacity)
{
    if (new_capacity <= GetCapacity() || ResizeLarge(new_capacity))
    {
        return ErrorCode::Success;
    }
    value_type* new_data = Allocate(new_capacity);
    if (new_data == nullptr) [[unlikely]]
    {
        return ErrorCode::OutOfMemory;
    }
    if (IsSmall())
    {
        // Transition from small to large. Save inline data before overwriting the union.
        const size_type old_size = GetSmallSize();
        if (old_size > 0)
        {
            memcpy(new_data, GetSmallData(), (old_size + 1) * sizeof(value_type));
        }
        else
        {
            new_data[0] = 0;
        }
        allocator_type* alloc = GetAllocatorPtr();
        InitLarge(alloc);
        m_storage.large.data = new_data;
        m_storage.large.size = old_size;
        m_storage.large.capacity = new_capacity;
    }
    else
    {
        if (m_storage.large.data != nullptr)
        {
            memcpy(new_data, m_storage.large.data, (m_storage.large.size + 1) * sizeof(value_type));
            Deallocate(m_storage.large.data);
        }
        m_storage.large.data = new_data;
        m_storage.large.capacity = new_capacity;
    }
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Resize(size_type new_size, CodeUnitType value)
{
    const size_type old_size = GetSize();
    if (new_size == old_size)
    {
        return ErrorCode::Success;
    }
    if (new_size < old_size)
    {
        SetSize(new_size);
        GetData()[new_size] = 0;
        return ErrorCode::Success;
    }
    if (!IsValidSize(new_size))
    {
        return ErrorCode::OutOfMemory;
    }
    OPAL_TRY(Grow(new_size + 1));
    value_type* data = GetData();
    for (size_type i = old_size; i < new_size; i++)
    {
        data[i] = value;
    }
    data[new_size] = 0;
    SetSize(new_size);
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Resize(size_type new_size)
{
    return Resize(new_size, CodeUnitType());
}

TEMPLATE_HEADER
void CLASS_HEADER::Clear()
{
    SetSize(0);
    GetData()[0] = 0;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::PopBack()
{
    const size_type sz = GetSize();
    if (sz == 0)
    {
        return ErrorCode::OutOfBounds;
    }
    SetSize(sz - 1);
    GetData()[sz - 1] = 0;
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::ShrinkToFit()
{
    if (IsSmall())
    {
        return ErrorCode::Success;
    }
    const size_type sz = GetSize();
    if (sz + 1 == m_storage.large.capacity)
    {
        return ErrorCode::Success;
    }
    value_type* old_data = m_storage.large.data;
    if (sz + 1 <= k_sso_capacity)
    {
        allocator_type* alloc = GetAllocatorPtr();
        InitSmall(alloc, sz);
        value_type* buf = GetSmallData();
        memcpy(buf, old_data, (sz + 1) * sizeof(value_type));
        Deallocate(old_data);
        return ErrorCode::Success;
    }
    if (ResizeLarge(sz + 1))
    {
        return ErrorCode::Success;
    }
    value_type* new_data = Allocate(sz + 1);
    if (new_data == nullptr) [[unlikely]]
    {
        return ErrorCode::OutOfMemory;
    }
    memcpy(new_data, old_data, (sz + 1) * sizeof(value_type));
    Deallocate(old_data);
    m_storage.large.data = new_data;
    m_storage.large.capacity = sz + 1;
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Replace(size_type start_pos, size_type count,
                                                                                       const CodeUnitType* other, size_type other_count)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    const size_type sz = GetSize();
    if (start_pos > sz)
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (other == nullptr)
    {
        return ReturnType(ErrorCode::InvalidArgument);
    }
    if (other_count == k_npos)
    {
        other_count = GetStringLength(other);
    }
    count = Min(count, sz - start_pos);
    if (GetInternalOffset(other) != k_npos)
    {
        String source(GetAllocatorPtr());
        OPAL_TRY(source.Append(other, other_count));
        return Replace(start_pos, count, source.GetData(), other_count);
    }
    const size_type tail = sz - start_pos - count;
    if (other_count > count)
    {
        OPAL_TRY(GrowForAppend(sz, other_count - count));
        value_type* data = GetData();
        const size_type shift = other_count - count;
        for (size_type i = 0; i < tail; ++i)
        {
            data[sz + shift - 1 - i] = data[sz - 1 - i];
        }
    }
    else if (other_count < count)
    {
        value_type* data = GetData();
        for (size_type i = 0; i < tail; ++i)
        {
            data[start_pos + other_count + i] = data[start_pos + count + i];
        }
    }
    value_type* data = GetData();
    for (size_type i = 0; i < other_count; ++i)
    {
        data[start_pos + i] = other[i];
    }
    const size_type new_size = sz - count + other_count;
    data[new_size] = 0;
    SetSize(new_size);
    return ReturnType(iterator(data + start_pos));
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Replace(size_type start_pos, size_type count,
                                                                                       view_type other)
{
    return Replace(start_pos, count, GetViewData(other), other.GetSize());
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Replace(const_iterator first, const_iterator last,
                                                                                       view_type other)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    if (first < ConstBegin() || first > ConstEnd() || last < ConstBegin() || last > ConstEnd())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (first > last)
    {
        return ReturnType(ErrorCode::InvalidArgument);
    }
    const size_type start_pos = Narrow<size_type>(first - ConstBegin());
    const size_type count = Narrow<size_type>(last - first);
    return Replace(start_pos, count, other);
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::size_type, Opal::ErrorCode> CLASS_HEADER::ReplaceAll(view_type needle, view_type replacement)
{
    using ReturnType = Expected<size_type, ErrorCode>;
    if (needle.IsEmpty())
    {
        return ReturnType(size_type(0));
    }
    if (GetInternalOffset(needle.GetData()) != k_npos || GetInternalOffset(replacement.GetData()) != k_npos)
    {
        String needle_copy(GetAllocatorPtr());
        String replacement_copy(GetAllocatorPtr());
        if (needle_copy.Append(needle) != ErrorCode::Success || replacement_copy.Append(replacement) != ErrorCode::Success) [[unlikely]]
        {
            return ReturnType(ErrorCode::OutOfMemory);
        }
        return ReplaceAll(needle_copy, replacement_copy);
    }
    const size_type needle_size = needle.GetSize();
    const size_type replacement_size = replacement.GetSize();
    size_type replaced = 0;
    size_type start_pos = 0;
    while (true)
    {
        const Optional<size_type> found = Find(view_type(*this), needle, start_pos);
        if (!found.HasValue())
        {
            return ReturnType(replaced);
        }
        const size_type pos = found.GetValue();
        const auto result = Replace(pos, needle_size, replacement);
        if (!result.HasValue()) [[unlikely]]
        {
            return ReturnType(result.GetError());
        }
        ++replaced;
        start_pos = pos + replacement_size;
    }
}

TEMPLATE_HEADER
Opal::Expected<bool, Opal::ErrorCode> CLASS_HEADER::ReplaceFirst(view_type needle, view_type replacement)
{
    using ReturnType = Expected<bool, ErrorCode>;
    if (needle.IsEmpty())
    {
        return ReturnType(false);
    }
    if (GetInternalOffset(needle.GetData()) != k_npos || GetInternalOffset(replacement.GetData()) != k_npos)
    {
        String needle_copy(GetAllocatorPtr());
        String replacement_copy(GetAllocatorPtr());
        if (needle_copy.Append(needle) != ErrorCode::Success || replacement_copy.Append(replacement) != ErrorCode::Success) [[unlikely]]
        {
            return ReturnType(ErrorCode::OutOfMemory);
        }
        return ReplaceFirst(needle_copy, replacement_copy);
    }
    const Optional<size_type> pos = Find(view_type(*this), needle);
    if (!pos.HasValue())
    {
        return ReturnType(false);
    }
    const auto result = Replace(pos.GetValue(), needle.GetSize(), replacement);
    if (!result.HasValue()) [[unlikely]]
    {
        return ReturnType(result.GetError());
    }
    return ReturnType(true);
}

TEMPLATE_HEADER
Opal::Expected<CLASS_HEADER, Opal::ErrorCode> CLASS_HEADER::GetSubString(size_type start_pos, size_type count,
                                                                        allocator_type* allocator) const
{
    return Opal::GetSubString(*this, start_pos, count, allocator);
}

TEMPLATE_HEADER
bool CLASS_HEADER::Contains(view_type needle) const
{
    return Find(*this, needle).HasValue();
}

TEMPLATE_HEADER
bool CLASS_HEADER::Contains(const CodeUnitType* needle) const
{
    return Find(*this, needle).HasValue();
}

TEMPLATE_HEADER
bool CLASS_HEADER::Contains(CodeUnitType ch) const
{
    return Find(*this, ch).HasValue();
}

namespace Opal::Impl
{
template <typename CodeUnitType>
constexpr bool IsAsciiWhitespace(CodeUnitType ch)
{
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r';
}
}  // namespace Opal::Impl

TEMPLATE_HEADER
void CLASS_HEADER::TruncateAtNull()
{
    const size_type my_size = GetSize();
    const size_type real_size = GetStringLength(GetData());
    if (my_size != 0 && my_size > real_size)
    {
        SetSize(real_size);
        GetData()[real_size] = 0;
    }
}

TEMPLATE_HEADER
void CLASS_HEADER::StripAsciiWhitespace()
{
    StripAsciiWhitespaceEnd();
    StripAsciiWhitespaceStart();
}

TEMPLATE_HEADER
void CLASS_HEADER::StripAsciiWhitespaceStart()
{
    const size_type my_size = GetSize();
    CodeUnitType* data = GetData();
    size_type start = 0;
    while (start < my_size && Impl::IsAsciiWhitespace(data[start]))
    {
        ++start;
    }
    if (start == 0)
    {
        return;
    }
    const size_type new_size = my_size - start;
    for (size_type i = 0; i < new_size; ++i)
    {
        data[i] = data[start + i];
    }
    SetSize(new_size);
    data[new_size] = 0;
}

TEMPLATE_HEADER
void CLASS_HEADER::StripAsciiWhitespaceEnd()
{
    size_type end = GetSize();
    CodeUnitType* data = GetData();
    while (end > 0 && Impl::IsAsciiWhitespace(data[end - 1]))
    {
        --end;
    }
    if (end == GetSize())
    {
        return;
    }
    SetSize(end);
    data[end] = 0;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Append(value_type ch)
{
    size_type sz = GetSize();
    OPAL_TRY(GrowForAppend(sz, 1));
    value_type* data = GetData();
    data[sz] = ch;
    sz += 1;
    data[sz] = 0;
    SetSize(sz);
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Append(const value_type* str, size_type size)
{
    if (str == nullptr)
    {
        return ErrorCode::InvalidArgument;
    }
    if (size == k_npos)
    {
        size = GetStringLength(str);
    }
    size_type sz = GetSize();
    const size_type alias_offset = GetInternalOffset(str);
    OPAL_TRY(GrowForAppend(sz, size));
    value_type* data = GetData();
    if (size > 0)
    {
        const value_type* source = alias_offset == k_npos ? str : data + alias_offset;
        memmove(data + sz, source, size * sizeof(value_type));
    }
    sz += size;
    data[sz] = 0;
    SetSize(sz);
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Append(size_type count, CodeUnitType value)
{
    size_type sz = GetSize();
    OPAL_TRY(GrowForAppend(sz, count));
    value_type* data = GetData();
    for (size_type i = sz; i < sz + count; i++)
    {
        data[i] = value;
    }
    sz += count;
    data[sz] = 0;
    SetSize(sz);
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Append(view_type other)
{
    return Append(GetViewData(other), other.GetSize());
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Append(view_type other, size_type pos, size_type count)
{
    const size_type other_size = other.GetSize();
    if (pos > other_size)
    {
        return ErrorCode::OutOfBounds;
    }
    if (count == k_npos)
    {
        count = other_size - pos;
    }
    if (count > other_size - pos)
    {
        return ErrorCode::OutOfBounds;
    }
    return Append(GetViewData(other) + pos, count);
}

TEMPLATE_HEADER
template <typename InputIt>
    requires Opal::RandomAccessIterator<InputIt>
Opal::ErrorCode CLASS_HEADER::Append(InputIt begin_it, InputIt end_it)
{
    if (begin_it > end_it)
    {
        return ErrorCode::InvalidArgument;
    }
    const value_type* my_data = GetData();
    const size_type my_size = GetSize();
    if (&(*begin_it) >= my_data && &(*begin_it) < my_data + my_size)
    {
        return ErrorCode::SelfNotAllowed;
    }
    u64 count = static_cast<u64>(end_it - begin_it);
    size_type sz = GetSize();
    OPAL_TRY(GrowForAppend(sz, count));
    value_type* data = GetData();
    for (size_type i = 0; i < count; i++)
    {
        data[sz + i] = *begin_it;
        begin_it++;
    }
    sz += count;
    data[sz] = 0;
    SetSize(sz);
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Insert(size_type start_pos, size_type count,
                                                                                      CodeUnitType value)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    size_type sz = GetSize();
    if (start_pos > sz)
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (count == 0)
    {
        return ReturnType(iterator(GetData() + start_pos));
    }
    OPAL_TRY(GrowForAppend(sz, count));
    value_type* data = GetData();
    for (size_type i = sz - 1; i >= start_pos && i != k_npos; --i)
    {
        data[i + count] = data[i];
    }
    for (size_type i = start_pos; i < start_pos + count; ++i)
    {
        data[i] = value;
    }
    sz += count;
    data[sz] = 0;
    SetSize(sz);
    return ReturnType(iterator(data + start_pos));
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Insert(size_type start_pos, const CodeUnitType* str,
                                                                                      size_type count)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    size_type sz = GetSize();
    if (start_pos > sz)
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (str == nullptr)
    {
        return ReturnType(ErrorCode::InvalidArgument);
    }
    if (count == k_npos)
    {
        count = 0;
        while (str[count] != 0)
        {
            ++count;
        }
    }
    if (count == 0)
    {
        return ReturnType(iterator(GetData() + start_pos));
    }
    if (GetInternalOffset(str) != k_npos)
    {
        String source(GetAllocatorPtr());
        OPAL_TRY(source.Append(str, count));
        return Insert(start_pos, source.GetData(), count);
    }
    OPAL_TRY(GrowForAppend(sz, count));
    value_type* data = GetData();
    for (size_type i = sz - 1; i >= start_pos && i != k_npos; --i)
    {
        data[i + count] = data[i];
    }
    for (size_type i = start_pos; i < start_pos + count; ++i)
    {
        data[i] = str[i - start_pos];
    }
    sz += count;
    data[sz] = 0;
    SetSize(sz);
    return ReturnType(iterator(data + start_pos));
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Insert(size_type start_pos, view_type other,
                                                                                      size_type other_start_pos, size_type count)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    size_type sz = GetSize();
    if (start_pos > sz)
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    const size_type other_size = other.GetSize();
    if (other_start_pos > other_size)
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (count == k_npos)
    {
        count = other_size - other_start_pos;
    }
    if (count > other_size - other_start_pos)
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (count == 0)
    {
        return ReturnType(iterator(GetData() + start_pos));
    }
    return Insert(start_pos, other.GetData() + other_start_pos, count);
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Insert(iterator start, CodeUnitType value, size_type count)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    if (start < Begin() || start > End())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (count == 0)
    {
        return ReturnType(start);
    }
    const size_type start_pos = Narrow<size_type>(start - Begin());
    size_type sz = GetSize();
    OPAL_TRY(GrowForAppend(sz, count));
    value_type* data = GetData();
    for (size_type i = sz - 1; i >= start_pos && i != k_npos; --i)
    {
        data[i + count] = data[i];
    }
    for (size_type i = start_pos; i < start_pos + count; ++i)
    {
        data[i] = value;
    }
    sz += count;
    data[sz] = 0;
    SetSize(sz);
    return ReturnType(iterator(data + start_pos));
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Insert(const_iterator start, CodeUnitType value,
                                                                                      size_type count)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    if (start < ConstBegin() || start > ConstEnd())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (count == 0)
    {
        return ReturnType(iterator(GetData() + (start - ConstBegin())));
    }
    const size_type start_pos = Narrow<size_type>(start - ConstBegin());
    size_type sz = GetSize();
    OPAL_TRY(GrowForAppend(sz, count));
    value_type* data = GetData();
    for (size_type i = sz - 1; i >= start_pos && i != k_npos; --i)
    {
        data[i + count] = data[i];
    }
    for (size_type i = start_pos; i < start_pos + count; ++i)
    {
        data[i] = value;
    }
    sz += count;
    data[sz] = 0;
    SetSize(sz);
    return ReturnType(iterator(data + start_pos));
}

TEMPLATE_HEADER
template <typename InputIt>
    requires Opal::RandomAccessIterator<InputIt>
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Insert(iterator start, InputIt begin, InputIt end)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    if (start < Begin() || start > End())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (begin > end)
    {
        return ReturnType(ErrorCode::InvalidArgument);
    }
    const size_type count = Narrow<size_type>(end - begin);
    if (count == 0)
    {
        return ReturnType(start);
    }
    const value_type* my_data = GetData();
    if (&(*begin) >= my_data && &(*begin) < my_data + GetSize())
    {
        return ReturnType(ErrorCode::SelfNotAllowed);
    }
    const size_type start_pos = Narrow<size_type>(start - Begin());
    size_type sz = GetSize();
    OPAL_TRY(GrowForAppend(sz, count));
    value_type* data = GetData();
    for (size_type i = sz - 1; i >= start_pos && i != k_npos; --i)
    {
        data[i + count] = data[i];
    }
    for (size_type i = start_pos; i < start_pos + count; ++i)
    {
        data[i] = *(begin + Narrow<difference_type>(i - start_pos));
    }
    sz += count;
    data[sz] = 0;
    SetSize(sz);
    return ReturnType(iterator(data + start_pos));
}

TEMPLATE_HEADER
template <typename InputIt>
    requires Opal::RandomAccessIterator<InputIt>
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Insert(const_iterator start, InputIt begin, InputIt end)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    if (start < ConstBegin() || start > ConstEnd())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (begin > end)
    {
        return ReturnType(ErrorCode::InvalidArgument);
    }
    const size_type count = Narrow<size_type>(end - begin);
    if (count == 0)
    {
        return ReturnType(iterator(GetData() + (start - ConstBegin())));
    }
    const value_type* my_data = GetData();
    if (&(*begin) >= my_data && &(*begin) < my_data + GetSize())
    {
        return ReturnType(ErrorCode::SelfNotAllowed);
    }
    const size_type start_pos = Narrow<size_type>(start - ConstBegin());
    size_type sz = GetSize();
    OPAL_TRY(GrowForAppend(sz, count));
    value_type* data = GetData();
    for (size_type i = sz - 1; i >= start_pos && i != k_npos; --i)
    {
        data[i + count] = data[i];
    }
    for (size_type i = start_pos; i < start_pos + count; ++i)
    {
        data[i] = *(begin + static_cast<difference_type>(i - start_pos));
    }
    sz += count;
    data[sz] = 0;
    SetSize(sz);
    return ReturnType(iterator(data + start_pos));
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Erase(size_type start_pos, size_type count)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    size_type sz = GetSize();
    if (start_pos > sz)
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    count = Min(sz - start_pos, count);
    value_type* data = GetData();
    memmove(data + start_pos, data + start_pos + count, (sz - start_pos - count) * sizeof(value_type));
    sz -= count;
    data[sz] = 0;
    SetSize(sz);
    return ReturnType(iterator(data + start_pos));
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Erase(iterator pos)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    if (pos < Begin() || pos >= End())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }

    const size_type start_index = static_cast<size_type>(pos - Begin());
    size_type sz = GetSize();
    value_type* data = GetData();
    for (size_type i = start_index; i < sz - 1; ++i)
    {
        data[i] = data[i + 1];
    }
    sz -= 1;
    data[sz] = 0;
    SetSize(sz);
    return ReturnType(pos);
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Erase(const_iterator pos)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    if (pos < ConstBegin() || pos >= ConstEnd())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }

    const size_type start_index = Narrow<size_type>(pos - ConstBegin());
    size_type sz = GetSize();
    value_type* data = GetData();
    for (size_type i = start_index; i < sz - 1; ++i)
    {
        data[i] = data[i + 1];
    }
    sz -= 1;
    data[sz] = 0;
    SetSize(sz);
    return ReturnType(iterator(data + start_index));
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Erase(iterator first, iterator last)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    if (first < Begin() || first > End())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (last < Begin() || last > End())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (first > last)
    {
        return ReturnType(ErrorCode::InvalidArgument);
    }
    if (first == last)
    {
        return ReturnType(first);
    }

    const size_type count_to_erase = Narrow<size_type>(last - first);
    const size_type start_index = Narrow<size_type>(first - Begin());
    size_type sz = GetSize();
    value_type* data = GetData();
    for (size_type i = start_index; i < sz - count_to_erase; ++i)
    {
        data[i] = data[i + count_to_erase];
    }
    sz -= count_to_erase;
    data[sz] = 0;
    SetSize(sz);
    return ReturnType(first);
}

TEMPLATE_HEADER
Opal::Expected<typename CLASS_HEADER::iterator, Opal::ErrorCode> CLASS_HEADER::Erase(const_iterator first, const_iterator last)
{
    using ReturnType = Expected<iterator, ErrorCode>;
    if (first < ConstBegin() || first > ConstEnd())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (last < ConstBegin() || last > ConstEnd())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    if (first > last)
    {
        return ReturnType(ErrorCode::InvalidArgument);
    }
    if (first == last)
    {
        return ReturnType(iterator(GetData() + Narrow<size_type>(first - ConstBegin())));
    }

    const size_type count_to_erase = Narrow<size_type>(last - first);
    const size_type start_index = Narrow<size_type>(first - ConstBegin());
    size_type sz = GetSize();
    value_type* data = GetData();
    for (size_type i = start_index; i < sz - count_to_erase; ++i)
    {
        data[i] = data[i + count_to_erase];
    }
    sz -= count_to_erase;
    data[sz] = 0;
    SetSize(sz);
    return ReturnType(iterator(data + start_index));
}

template <typename CodeUnitType, typename EncodingType>
void Opal::String<CodeUnitType, EncodingType>::ReverseCodeUnits()
{
    ReverseCodeUnits(begin(), end());
}

template <typename CodeUnitType, typename EncodingType>
void Opal::String<CodeUnitType, EncodingType>::ReverseCodeUnits(iterator start_it, iterator end_it)
{
    if (start_it == end_it || start_it == end_it - 1)
    {
        return;
    }
    OPAL_VERIFY(start_it <= end_it, "Reverse range starts after it ends");

    iterator last_it = end_it - 1;
    while (start_it < last_it)
    {
        CodeUnitType c = *start_it;
        *start_it = *last_it;
        *last_it = c;
        ++start_it;
        --last_it;
    }
}

TEMPLATE_HEADER
CodeUnitType* CLASS_HEADER::Allocate(size_type size)
{
    allocator_type* alloc = GetAllocatorPtr();
    if (alloc == nullptr)
    {
        return nullptr;
    }
    constexpr u64 k_alignment = alignof(CodeUnitType);
    if (size > k_max_size + 1)
    {
        return nullptr;
    }
    const u64 size_bytes = size * sizeof(value_type);
    return reinterpret_cast<value_type*>(alloc->Alloc(size_bytes, k_alignment));
}

TEMPLATE_HEADER
void CLASS_HEADER::Deallocate(value_type* data)
{
    // Every constructor stores an allocator, so a null one cannot happen. The destructor reaches this,
    // so the impossible case is a no-op.
    allocator_type* alloc = GetAllocatorPtr();
    if (alloc == nullptr)
    {
        return;
    }
    alloc->Free(data);
}

template <typename InputStringClass, typename OutputStringClass>
    requires Opal::DecodableEncoding<typename InputStringClass::encoding_type> &&
             Opal::EncodableEncoding<typename OutputStringClass::encoding_type>
Opal::ErrorCode Opal::Transcode(const InputStringClass& input, OutputStringClass& output, InvalidSequencePolicy policy)
{
    using output_value_type = typename OutputStringClass::value_type;
    typename InputStringClass::encoding_type src_decoder;
    typename OutputStringClass::encoding_type dst_encoder;
    ArrayView<const typename InputStringClass::value_type> input_span(input.GetData(), input.GetSize());
    const uintptr_t input_address = reinterpret_cast<uintptr_t>(input.GetData());
    const uintptr_t output_begin = reinterpret_cast<uintptr_t>(output.GetData());
    const uintptr_t output_end = output_begin + output.GetCapacity() * sizeof(output_value_type);
    if (input.GetSize() != 0 && input_address >= output_begin && input_address < output_end)
    {
        return ErrorCode::SelfNotAllowed;
    }
    if (output.GetSize() < input.GetSize())
    {
        OPAL_TRY(output.Resize(input.GetSize()));
    }
    ArrayView<output_value_type> output_span(output.GetData(), output.GetSize());
    while (true)
    {
        uchar32 code_point = 0;
        ErrorCode error = src_decoder.DecodeOne(input_span, code_point);
        if (error == ErrorCode::EndOfString)
        {
            break;
        }
        if (error != ErrorCode::Success)
        {
            if (policy == InvalidSequencePolicy::Fail || input_span.GetSize() == 0)
            {
                return error;
            }
            // A sequence cut short at the end is one replacement; anything else skips one code unit.
            const i64 skipped = error == ErrorCode::IncompleteSequence ? static_cast<i64>(input_span.GetSize()) : 1;
            input_span = ArrayView<const typename InputStringClass::value_type>(input_span.begin() + skipped, input_span.end());
            code_point = 0xFFFD;
        }
        for (const uchar32 candidate : {code_point, uchar32{0xFFFD}, uchar32{'?'}})
        {
            error = dst_encoder.EncodeOne(candidate, output_span);
            if (error == ErrorCode::InsufficientSpace)
            {
                const typename OutputStringClass::size_type written = output.GetSize() - output_span.GetSize();
                OPAL_TRY(output.Resize(output.GetSize() * 2 + 8));
                output_span = ArrayView<output_value_type>(output.GetData() + written, output.GetData() + output.GetSize());
                error = dst_encoder.EncodeOne(candidate, output_span);
            }
            if (error != ErrorCode::InvalidArgument || policy == InvalidSequencePolicy::Fail)
            {
                break;
            }
        }
        if (error != ErrorCode::Success)
        {
            return error;
        }
    }
    return output.Resize(output.GetSize() - output_span.GetSize());
}

template <Opal::StringLike StringClass>
    requires Opal::DecodableEncoding<typename StringClass::encoding_type>
Opal::Optional<typename StringClass::size_type> Opal::FindInvalidSequence(const StringClass& str)
{
    typename StringClass::encoding_type decoder;
    ArrayView<const typename StringClass::value_type> span(str.GetData(), str.GetSize());
    while (true)
    {
        uchar32 code_point = 0;
        const ErrorCode error = decoder.DecodeOne(span, code_point);
        if (error == ErrorCode::EndOfString)
        {
            return k_null_opt;
        }
        if (error != ErrorCode::Success)
        {
            return str.GetSize() - span.GetSize();
        }
    }
}

template <Opal::StringLike StringClass>
    requires Opal::DecodableEncoding<typename StringClass::encoding_type>
bool Opal::IsWellFormed(const StringClass& str)
{
    return !FindInvalidSequence(str).HasValue();
}

template <Opal::StringLike StringClass>
    requires Opal::UnicodeEncoding<typename StringClass::encoding_type>
bool Opal::IsCodePointBoundary(const StringClass& str, typename StringClass::size_type pos)
{
    using Encoding = typename StringClass::encoding_type;
    OPAL_VERIFY(pos <= str.GetSize(), "Position is past the end of the string");
    if (pos == 0 || pos == str.GetSize())
    {
        return true;
    }
    const typename StringClass::value_type* data = str.GetData();
    if constexpr (Impl::k_is_utf8_value<Encoding>)
    {
        return (static_cast<u8>(data[pos]) & 0xC0) != 0x80;
    }
    else if constexpr (Impl::k_is_utf16_value<Encoding>)
    {
        const u32 unit = static_cast<u16>(data[pos]);
        const u32 previous = static_cast<u16>(data[pos - 1]);
        const bool is_low_surrogate = unit >= 0xDC00 && unit <= 0xDFFF;
        const bool follows_high_surrogate = previous >= 0xD800 && previous <= 0xDBFF;
        return !(is_low_surrogate && follows_high_surrogate);
    }
    else
    {
        return true;
    }
}

template <typename CodeUnitType, typename EncodingType>
Opal::CodePointIterator<CodeUnitType, EncodingType>::CodePointIterator(const CodeUnitType* begin, const CodeUnitType* end)
    : m_begin(begin), m_next(begin), m_end(end)
{
    ReadNext();
}

template <typename CodeUnitType, typename EncodingType>
Opal::CodePointIterator<CodeUnitType, EncodingType>& Opal::CodePointIterator<CodeUnitType, EncodingType>::operator++()
{
    ReadNext();
    return *this;
}

template <typename CodeUnitType, typename EncodingType>
Opal::CodePointIterator<CodeUnitType, EncodingType> Opal::CodePointIterator<CodeUnitType, EncodingType>::operator++(int)
{
    CodePointIterator previous = *this;
    ReadNext();
    return previous;
}

template <typename CodeUnitType, typename EncodingType>
bool Opal::CodePointIterator<CodeUnitType, EncodingType>::operator==(const CodePointIterator& other) const
{
    if (m_is_at_end || other.m_is_at_end)
    {
        return m_is_at_end == other.m_is_at_end;
    }
    return m_begin + m_current.position == other.m_begin + other.m_current.position;
}

template <typename CodeUnitType, typename EncodingType>
void Opal::CodePointIterator<CodeUnitType, EncodingType>::ReadNext()
{
    m_is_at_end = m_next == m_end;
    if (m_is_at_end)
    {
        return;
    }
    m_current.position = static_cast<u64>(m_next - m_begin);
    const u64 remaining = static_cast<u64>(m_end - m_next);
    ArrayView<const CodeUnitType> span(m_next, remaining);
    uchar32 code_point = 0;
    const ErrorCode error = m_decoder.DecodeOne(span, code_point);
    if (error == ErrorCode::Success)
    {
        m_current.code_point = code_point;
        m_next += remaining - span.GetSize();
        return;
    }
    m_current.code_point = 0xFFFD;
    m_next = error == ErrorCode::IncompleteSequence ? m_end : m_next + 1;
}

#undef TEMPLATE_HEADER
#undef CLASS_HEADER

#define TEMPLATE_HEADER template <typename StringClass>
#define CLASS_HEADER Opal::StringIterator<StringClass>

TEMPLATE_HEADER
bool CLASS_HEADER::operator>(const StringIterator& other) const
{
    return m_ptr > other.m_ptr;
}

TEMPLATE_HEADER
bool CLASS_HEADER::operator>=(const StringIterator& other) const
{
    return m_ptr >= other.m_ptr;
}

TEMPLATE_HEADER
bool CLASS_HEADER::operator<(const StringIterator& other) const
{
    return m_ptr < other.m_ptr;
}

TEMPLATE_HEADER
bool CLASS_HEADER::operator<=(const StringIterator& other) const
{
    return m_ptr <= other.m_ptr;
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator++()
{
    ++m_ptr;
    return *this;
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator++(int)
{
    StringIterator temp = *this;
    ++m_ptr;
    return temp;
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator--()
{
    --m_ptr;
    return *this;
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator--(int)
{
    StringIterator temp = *this;
    --m_ptr;
    return temp;
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator+(difference_type n) const
{
    return StringIterator(m_ptr + n);
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator-(difference_type n) const
{
    return StringIterator(m_ptr - n);
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator+=(difference_type n)
{
    m_ptr += n;
    return *this;
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator-=(difference_type n)
{
    m_ptr -= n;
    return *this;
}

TEMPLATE_HEADER
typename CLASS_HEADER::difference_type CLASS_HEADER::operator-(const StringIterator& other) const
{
    return m_ptr - other.m_ptr;
}

TEMPLATE_HEADER
typename CLASS_HEADER::reference CLASS_HEADER::operator[](difference_type n) const
{
    return *(m_ptr + n);
}

TEMPLATE_HEADER
typename CLASS_HEADER::reference CLASS_HEADER::operator*() const
{
    return *m_ptr;
}

TEMPLATE_HEADER
typename CLASS_HEADER::pointer CLASS_HEADER::operator->() const
{
    return m_ptr;
}

TEMPLATE_HEADER
CLASS_HEADER Opal::operator+(typename StringIterator<StringClass>::difference_type n, const StringIterator<StringClass>& it)
{
    return it + n;
}

#undef TEMPLATE_HEADER
#undef CLASS_HEADER

#define TEMPLATE_HEADER template <typename StringClass>
#define CLASS_HEADER Opal::StringConstIterator<StringClass>

TEMPLATE_HEADER
bool CLASS_HEADER::operator>(const StringConstIterator& other) const
{
    return m_ptr > other.m_ptr;
}

TEMPLATE_HEADER
bool CLASS_HEADER::operator>=(const StringConstIterator& other) const
{
    return m_ptr >= other.m_ptr;
}

TEMPLATE_HEADER
bool CLASS_HEADER::operator<(const StringConstIterator& other) const
{
    return m_ptr < other.m_ptr;
}

TEMPLATE_HEADER
bool CLASS_HEADER::operator<=(const StringConstIterator& other) const
{
    return m_ptr <= other.m_ptr;
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator++()
{
    ++m_ptr;
    return *this;
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator++(int)
{
    StringConstIterator temp = *this;
    ++m_ptr;
    return temp;
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator--()
{
    --m_ptr;
    return *this;
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator--(int)
{
    StringConstIterator temp = *this;
    --m_ptr;
    return temp;
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator+(difference_type n) const
{
    return StringConstIterator(m_ptr + n);
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator-(difference_type n) const
{
    return StringConstIterator(m_ptr - n);
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator+=(difference_type n)
{
    m_ptr += n;
    return *this;
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator-=(difference_type n)
{
    m_ptr -= n;
    return *this;
}

TEMPLATE_HEADER
typename CLASS_HEADER::difference_type CLASS_HEADER::operator-(const StringConstIterator& other) const
{
    return m_ptr - other.m_ptr;
}

TEMPLATE_HEADER
typename CLASS_HEADER::const_reference CLASS_HEADER::operator[](difference_type n) const
{
    return *(m_ptr + n);
}

TEMPLATE_HEADER
typename CLASS_HEADER::const_reference CLASS_HEADER::operator*() const
{
    return *m_ptr;
}

TEMPLATE_HEADER
typename CLASS_HEADER::pointer CLASS_HEADER::operator->() const
{
    return m_ptr;
}

TEMPLATE_HEADER
CLASS_HEADER Opal::operator+(typename StringConstIterator<StringClass>::difference_type n, const StringConstIterator<StringClass>& it)
{
    return it + n;
}

#undef TEMPLATE_HEADER
#undef CLASS_HEADER

#define TEMPLATE_HEADER template <typename StringClass, typename BaseIterator>
#define CLASS_HEADER Opal::StringReverseIteratorBase<StringClass, BaseIterator>

TEMPLATE_HEADER
bool CLASS_HEADER::operator>(const StringReverseIteratorBase& other) const
{
    return m_base < other.m_base;
}

TEMPLATE_HEADER
bool CLASS_HEADER::operator>=(const StringReverseIteratorBase& other) const
{
    return m_base <= other.m_base;
}

TEMPLATE_HEADER
bool CLASS_HEADER::operator<(const StringReverseIteratorBase& other) const
{
    return m_base > other.m_base;
}

TEMPLATE_HEADER
bool CLASS_HEADER::operator<=(const StringReverseIteratorBase& other) const
{
    return m_base >= other.m_base;
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator++()
{
    --m_base;
    return *this;
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator++(int)
{
    StringReverseIteratorBase temp = *this;
    --m_base;
    return temp;
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator--()
{
    ++m_base;
    return *this;
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator--(int)
{
    StringReverseIteratorBase temp = *this;
    ++m_base;
    return temp;
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator+(difference_type n) const
{
    return StringReverseIteratorBase(m_base - n);
}

TEMPLATE_HEADER
CLASS_HEADER CLASS_HEADER::operator-(difference_type n) const
{
    return StringReverseIteratorBase(m_base + n);
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator+=(difference_type n)
{
    m_base -= n;
    return *this;
}

TEMPLATE_HEADER
CLASS_HEADER& CLASS_HEADER::operator-=(difference_type n)
{
    m_base += n;
    return *this;
}

TEMPLATE_HEADER
typename CLASS_HEADER::difference_type CLASS_HEADER::operator-(const StringReverseIteratorBase& other) const
{
    return other.m_base - m_base;
}

TEMPLATE_HEADER
typename CLASS_HEADER::reference CLASS_HEADER::operator[](difference_type n) const
{
    return *(*this + n);
}

TEMPLATE_HEADER
typename CLASS_HEADER::reference CLASS_HEADER::operator*() const
{
    BaseIterator element = m_base;
    --element;
    return *element;
}

TEMPLATE_HEADER
typename CLASS_HEADER::pointer CLASS_HEADER::operator->() const
{
    BaseIterator element = m_base;
    --element;
    return element.operator->();
}

TEMPLATE_HEADER
CLASS_HEADER Opal::operator+(typename StringReverseIteratorBase<StringClass, BaseIterator>::difference_type n,
                             const StringReverseIteratorBase<StringClass, BaseIterator>& it)
{
    return it + n;
}

#undef TEMPLATE_HEADER
#undef CLASS_HEADER

namespace Opal::Impl
{

template <typename CodeUnitType>
i32 CompareCodeUnits(const CodeUnitType* first, u64 first_count, const CodeUnitType* second, u64 second_count)
{
    const u64 count = first_count < second_count ? first_count : second_count;
    for (u64 i = 0; i < count; ++i)
    {
        if (first[i] < second[i])
        {
            return -1;
        }
        if (first[i] > second[i])
        {
            return 1;
        }
    }
    if (first_count < second_count)
    {
        return -1;
    }
    return first_count > second_count ? 1 : 0;
}

/**
 * Check a position and a count against the size of a string, and turn a count of k_npos into everything from the position on.
 * @return ErrorCode::OutOfBounds if the position or the end of the range is past the size.
 */
inline ErrorCode ResolveRange(u64 size, u64 pos, u64& in_out_count)
{
    if (pos > size)
    {
        return ErrorCode::OutOfBounds;
    }
    if (in_out_count == ~u64{0})
    {
        in_out_count = size - pos;
    }
    return in_out_count > size - pos ? ErrorCode::OutOfBounds : ErrorCode::Success;
}

}  // namespace Opal::Impl

template <Opal::StringLike StringClass>
Opal::i32 Opal::Compare(const StringClass& first, typename StringClass::view_type second)
{
    return Impl::CompareCodeUnits(first.GetData(), first.GetSize(), second.GetData(), second.GetSize());
}

template <Opal::StringLike StringClass>
Opal::Expected<Opal::i32, Opal::ErrorCode> Opal::Compare(const StringClass& first, typename StringClass::size_type pos1,
                                                         typename StringClass::size_type count1, typename StringClass::view_type second)
{
    return Compare(first, pos1, count1, second, 0, second.GetSize());
}

template <Opal::StringLike StringClass>
Opal::Expected<Opal::i32, Opal::ErrorCode> Opal::Compare(const StringClass& first, typename StringClass::size_type pos1,
                                                         typename StringClass::size_type count1, typename StringClass::view_type second,
                                                         typename StringClass::size_type pos2, typename StringClass::size_type count2)
{
    if (Impl::ResolveRange(first.GetSize(), pos1, count1) != ErrorCode::Success ||
        Impl::ResolveRange(second.GetSize(), pos2, count2) != ErrorCode::Success)
    {
        return ErrorCode::OutOfBounds;
    }
    return Impl::CompareCodeUnits(first.GetData() + pos1, count1, second.GetData() + pos2, count2);
}

template <Opal::StringLike StringClass>
Opal::Expected<Opal::i32, Opal::ErrorCode> Opal::Compare(const StringClass& first, typename StringClass::size_type pos1,
                                                         typename StringClass::size_type count1,
                                                         const typename StringClass::value_type* second)
{
    return Compare(first, pos1, count1, second, StringClass::k_npos);
}

template <Opal::StringLike StringClass>
Opal::Expected<Opal::i32, Opal::ErrorCode> Opal::Compare(const StringClass& first, typename StringClass::size_type pos1,
                                                         typename StringClass::size_type count1,
                                                         const typename StringClass::value_type* second,
                                                         typename StringClass::size_type count2)
{
    if (Impl::ResolveRange(first.GetSize(), pos1, count1) != ErrorCode::Success)
    {
        return ErrorCode::OutOfBounds;
    }
    if (second == nullptr)
    {
        return ErrorCode::InvalidArgument;
    }
    if (Impl::ResolveRange(GetStringLength(second), 0, count2) != ErrorCode::Success)
    {
        return ErrorCode::OutOfBounds;
    }
    return Impl::CompareCodeUnits(first.GetData() + pos1, count1, second, count2);
}

template <Opal::StringLike StringClass>
Opal::Optional<typename StringClass::size_type> Opal::Find(const StringClass& haystack, typename StringClass::view_type needle,
                                                           typename StringClass::size_type start_pos)
{
    if (needle.IsEmpty())
    {
        if (start_pos > haystack.GetSize())
        {
            return k_null_opt;
        }
        return start_pos;
    }
    return Find(haystack, needle.GetData(), start_pos, needle.GetSize());
}

template <Opal::StringLike StringClass>
Opal::Optional<typename StringClass::size_type> Opal::Find(const StringClass& haystack, const typename StringClass::value_type* needle,
                                                           typename StringClass::size_type start_pos,
                                                           typename StringClass::size_type needle_count)
{
    if (needle == nullptr)
    {
        return k_null_opt;
    }
    if (needle_count == StringClass::k_npos)
    {
        needle_count = 0;
        while (needle[needle_count] != 0)
        {
            ++needle_count;
        }
    }
    if (needle_count == 0)
    {
        if (start_pos > haystack.GetSize())
        {
            return k_null_opt;
        }
        return start_pos;
    }
    if (start_pos >= haystack.GetSize() || needle_count > haystack.GetSize() - start_pos)
    {
        return k_null_opt;
    }
    for (typename StringClass::size_type haystack_pos = start_pos; haystack_pos < haystack.GetSize(); ++haystack_pos)
    {
        bool is_found = false;
        for (typename StringClass::size_type needle_pos = 0; needle_pos < needle_count; ++needle_pos)
        {
            // We found the symbol only if there is enough of a haystack to find it
            is_found =
                haystack_pos + needle_pos < haystack.GetSize() && needle[needle_pos] == haystack.GetUnchecked(haystack_pos + needle_pos);
            if (!is_found)
            {
                break;
            }
        }
        if (is_found)
        {
            return haystack_pos;
        }
    }
    return k_null_opt;
}

template <Opal::StringLike StringClass>
Opal::Optional<typename StringClass::size_type> Opal::Find(const StringClass& haystack, const typename StringClass::value_type& ch,
                                                           typename StringClass::size_type start_pos)
{
    for (typename StringClass::size_type haystack_pos = start_pos; haystack_pos < haystack.GetSize(); ++haystack_pos)
    {
        if (haystack.GetUnchecked(haystack_pos) == ch)
        {
            return haystack_pos;
        }
    }
    return k_null_opt;
}

template <Opal::StringLike StringClass>
Opal::Optional<typename StringClass::size_type> Opal::ReverseFind(const StringClass& haystack, typename StringClass::view_type needle,
                                                                  typename StringClass::size_type start_pos)
{
    if (needle.IsEmpty())
    {
        return start_pos >= haystack.GetSize() ? haystack.GetSize() : start_pos;
    }
    return ReverseFind(haystack, needle.GetData(), start_pos, needle.GetSize());
}

template <Opal::StringLike StringClass>
Opal::Optional<typename StringClass::size_type> Opal::ReverseFind(const StringClass& haystack,
                                                                  const typename StringClass::value_type* needle,
                                                                  typename StringClass::size_type start_pos,
                                                                  typename StringClass::size_type needle_count)
{
    if (needle == nullptr)
    {
        return k_null_opt;
    }
    if (needle_count == StringClass::k_npos)
    {
        needle_count = 0;
        while (needle[needle_count] != 0)
        {
            ++needle_count;
        }
    }
    if (needle_count == 0)
    {
        return start_pos >= haystack.GetSize() ? haystack.GetSize() : start_pos;
    }
    if (needle_count > haystack.GetSize())
    {
        return k_null_opt;
    }
    const typename StringClass::size_type last_start = haystack.GetSize() - needle_count;
    for (typename StringClass::size_type haystack_pos = start_pos < last_start ? start_pos : last_start;
         haystack_pos != StringClass::k_npos; --haystack_pos)
    {
        bool is_found = true;
        for (typename StringClass::size_type needle_pos = 0; needle_pos < needle_count; ++needle_pos)
        {
            if (needle[needle_pos] != haystack.GetUnchecked(haystack_pos + needle_pos))
            {
                is_found = false;
                break;
            }
        }
        if (is_found)
        {
            return haystack_pos;
        }
    }
    return k_null_opt;
}

template <Opal::StringLike StringClass>
Opal::Optional<typename StringClass::size_type> Opal::ReverseFind(const StringClass& haystack,
                                                                  const typename StringClass::value_type& ch,
                                                                  typename StringClass::size_type start_pos)
{
    if (haystack.IsEmpty())
    {
        return k_null_opt;
    }
    if (start_pos >= haystack.GetSize())
    {
        start_pos = haystack.GetSize() - 1;
    }
    for (typename StringClass::size_type haystack_pos = start_pos; haystack_pos != StringClass::k_npos; --haystack_pos)
    {
        if (haystack.GetUnchecked(haystack_pos) == ch)
        {
            return haystack_pos;
        }
    }
    return k_null_opt;
}

template <Opal::StringLike StringClass>
Opal::Expected<StringClass, Opal::ErrorCode> Opal::GetSubString(const StringClass& str, typename StringClass::size_type start_pos,
                                                                typename StringClass::size_type count, AllocatorBase* allocator)
{
    using ReturnType = Expected<StringClass, ErrorCode>;
    static_cast<void>(allocator);
    if (start_pos > str.GetSize())
    {
        return ReturnType(ErrorCode::OutOfBounds);
    }
    const typename StringClass::size_type remaining = str.GetSize() - start_pos;
    count = count > remaining ? remaining : count;
    if constexpr (k_is_string_view_value<StringClass>)
    {
        return ReturnType(StringClass(str.GetData() + start_pos, count));
    }
    else
    {
        return StringClass::Create(str.GetData() + start_pos, count, allocator);
    }
}

template <typename CodeUnitType>
Opal::u64 Opal::GetStringLength(const CodeUnitType* str)
{
    if (str == nullptr)
    {
        return 0;
    }
    if constexpr (k_is_same_value<CodeUnitType, char>)
    {
        return strlen(str);
    }
    else
    {
        u64 length = 0;
        while (*str != 0)
        {
            ++str;
            ++length;
        }
        return length;
    }
}

template <Opal::StringLike StringClass>
bool Opal::StartsWith(const StringClass& str, typename StringClass::view_type prefix)
{
    if (prefix.GetSize() > str.GetSize())
    {
        return false;
    }
    for (typename StringClass::size_type i = 0; i < prefix.GetSize(); ++i)
    {
        if (prefix.GetUnchecked(i) != str.GetUnchecked(i))
        {
            return false;
        }
    }
    return true;
}

template <Opal::StringLike StringClass>
bool Opal::EndsWith(const StringClass& str, typename StringClass::view_type suffix)
{
    if (suffix.GetSize() > str.GetSize())
    {
        return false;
    }
    for (typename StringClass::size_type i = 0; i < suffix.GetSize(); ++i)
    {
        if (suffix.GetUnchecked(i) != str.GetUnchecked(str.GetSize() - suffix.GetSize() + i))
        {
            return false;
        }
    }
    return true;
}

template <Opal::StringLike StringClass>
bool Opal::StartsWith(const StringClass& str, const typename StringClass::value_type& ch)
{
    return !str.IsEmpty() && str.GetUnchecked(0) == ch;
}

template <Opal::StringLike StringClass>
bool Opal::EndsWith(const StringClass& str, const typename StringClass::value_type& ch)
{
    return !str.IsEmpty() && str.GetUnchecked(str.GetSize() - 1) == ch;
}

template <Opal::StringLike StringClass>
bool Opal::Contains(const StringClass& str, typename StringClass::view_type needle)
{
    return Find(str, needle).HasValue();
}

template <Opal::StringLike StringClass>
bool Opal::Contains(const StringClass& str, const typename StringClass::value_type* needle)
{
    return Find(str, needle).HasValue();
}

template <Opal::StringLike StringClass>
bool Opal::Contains(const StringClass& str, const typename StringClass::value_type& ch)
{
    return Find(str, ch).HasValue();
}

template <Opal::StringLike StringClass>
Opal::Expected<Opal::Optional<Opal::SplitParts<StringClass>>, Opal::ErrorCode> Opal::Split(const StringClass& str,
                                                                                           typename StringClass::view_type delimiter,
                                                                                           AllocatorBase* allocator)
{
    using Parts = SplitParts<StringClass>;
    using Result = Expected<Optional<Parts>, ErrorCode>;
    if (delimiter.IsEmpty())
    {
        return Result(Optional<Parts>());
    }
    const Optional<typename StringClass::size_type> pos = Opal::Find(str, delimiter);
    if (!pos.HasValue())
    {
        return Result(Optional<Parts>());
    }
    OPAL_TRY_LET(StringClass before, Opal::GetSubString(str, 0, pos.GetValue(), allocator));
    OPAL_TRY_LET(StringClass after, Opal::GetSubString(str, pos.GetValue() + delimiter.GetSize(), StringClass::k_npos, allocator));
    return Result(Optional<Parts>(Parts{Move(before), Move(after)}));
}

template <Opal::StringLike StringClass>
Opal::Expected<Opal::DynamicArray<StringClass>, Opal::ErrorCode> Opal::SplitToArray(const StringClass& str,
                                                                                    typename StringClass::view_type delimiter,
                                                                                    AllocatorBase* allocator)
{
    DynamicArray<StringClass> result(allocator);
    typename StringClass::size_type start_pos = 0;
    while (true)
    {
        Optional<typename StringClass::size_type> pos;
        if (!delimiter.IsEmpty())
        {
            pos = Find(str, delimiter, start_pos);
        }
        const typename StringClass::size_type count = pos.HasValue() ? pos.GetValue() - start_pos : StringClass::k_npos;
        OPAL_TRY_LET(StringClass part, GetSubString(str, start_pos, count, allocator));
        OPAL_TRY(result.PushBack(Move(part)));
        if (!pos.HasValue())
        {
            return result;
        }
        start_pos = pos.GetValue() + delimiter.GetSize();
    }
}

template <Opal::StringLike StringClass>
Opal::SplitRange<typename StringClass::view_type> Opal::SplitToRange(const StringClass& str, typename StringClass::view_type delimiter)
{
    using ViewType = typename StringClass::view_type;
    return SplitRange<ViewType>(ViewType(str.GetData(), str.GetSize()), delimiter);
}

template <Opal::StringLike StringClass>
typename StringClass::view_type Opal::StripAsciiWhitespaceStart(const StringClass& str)
{
    using ViewType = typename StringClass::view_type;
    const auto* data = str.GetData();
    u64 start = 0;
    while (start < str.GetSize() && Impl::IsAsciiWhitespace(data[start]))
    {
        ++start;
    }
    return ViewType(data + start, str.GetSize() - start);
}

template <Opal::StringLike StringClass>
typename StringClass::view_type Opal::StripAsciiWhitespaceEnd(const StringClass& str)
{
    using ViewType = typename StringClass::view_type;
    const auto* data = str.GetData();
    u64 end = str.GetSize();
    while (end > 0 && Impl::IsAsciiWhitespace(data[end - 1]))
    {
        --end;
    }
    return ViewType(data, end);
}

template <Opal::StringLike StringClass>
typename StringClass::view_type Opal::StripAsciiWhitespace(const StringClass& str)
{
    return StripAsciiWhitespaceStart(StripAsciiWhitespaceEnd(str));
}

namespace Opal::Impl
{
template <typename CodeUnitType>
constexpr CodeUnitType ToAsciiLower(CodeUnitType code_unit)
{
    return code_unit >= 'A' && code_unit <= 'Z' ? static_cast<CodeUnitType>(code_unit + ('a' - 'A')) : code_unit;
}

template <typename CodeUnitType>
constexpr CodeUnitType ToAsciiUpper(CodeUnitType code_unit)
{
    return code_unit >= 'a' && code_unit <= 'z' ? static_cast<CodeUnitType>(code_unit - ('a' - 'A')) : code_unit;
}
}  // namespace Opal::Impl

template <Opal::MutableStringLike StringClass>
void Opal::ToAsciiLower(StringClass& str)
{
    auto* data = str.GetData();
    for (u64 i = 0; i < str.GetSize(); ++i)
    {
        data[i] = Impl::ToAsciiLower(data[i]);
    }
}

template <Opal::MutableStringLike StringClass>
void Opal::ToAsciiUpper(StringClass& str)
{
    auto* data = str.GetData();
    for (u64 i = 0; i < str.GetSize(); ++i)
    {
        data[i] = Impl::ToAsciiUpper(data[i]);
    }
}

template <Opal::StringLike StringClass>
bool Opal::EqualsIgnoringAsciiCase(const StringClass& left, typename StringClass::view_type right)
{
    if (left.GetSize() != right.GetSize())
    {
        return false;
    }
    const auto* left_data = left.GetData();
    const auto* right_data = right.GetData();
    for (u64 i = 0; i < left.GetSize(); ++i)
    {
        if (Impl::ToAsciiLower(left_data[i]) != Impl::ToAsciiLower(right_data[i]))
        {
            return false;
        }
    }
    return true;
}

template <typename OutputString, typename PartRange>
Opal::ErrorCode Opal::AppendJoined(OutputString& output, const PartRange& parts, typename OutputString::view_type separator)
{
    using ViewType = typename OutputString::view_type;
    u64 total = 0;
    bool is_first = true;
    for (const auto& part : parts)
    {
        const ViewType view = part;
        total += view.GetSize() + (is_first ? 0 : separator.GetSize());
        is_first = false;
    }
    if constexpr (requires { output.Reserve(u64{}); })
    {
        OPAL_TRY(output.Reserve(output.GetSize() + total + 1));
    }
    else if (total > output.GetCapacity() - output.GetSize())
    {
        return ErrorCode::InsufficientSpace;
    }
    is_first = true;
    for (const auto& part : parts)
    {
        if (!is_first)
        {
            OPAL_VERIFY(output.Append(separator) == ErrorCode::Success, "The room was made before appending");
        }
        const ViewType view = part;
        OPAL_VERIFY(output.Append(view) == ErrorCode::Success, "The room was made before appending");
        is_first = false;
    }
    return ErrorCode::Success;
}

template <typename OutputString>
Opal::ErrorCode Opal::AppendJoined(OutputString& output, std::initializer_list<typename OutputString::view_type> parts,
                                   typename OutputString::view_type separator)
{
    return AppendJoined<OutputString, std::initializer_list<typename OutputString::view_type>>(output, parts, separator);
}

template <Opal::OwningStringLike StringClass, typename PartRange>
Opal::Expected<StringClass, Opal::ErrorCode> Opal::Join(const PartRange& parts, typename StringClass::view_type separator,
                                                        AllocatorBase* allocator)
{
    StringClass result(allocator);
    OPAL_TRY(AppendJoined(result, parts, separator));
    return result;
}

template <Opal::OwningStringLike StringClass>
Opal::Expected<StringClass, Opal::ErrorCode> Opal::Join(std::initializer_list<typename StringClass::view_type> parts,
                                                        typename StringClass::view_type separator, AllocatorBase* allocator)
{
    StringClass result(allocator);
    OPAL_TRY(AppendJoined(result, parts, separator));
    return result;
}

namespace Opal::Impl
{

template <Opal::Integral T>
Opal::Expected<T, Opal::ErrorCode> ParseIntegerAs(const char8* text, u64 size, i32 base)
{
    u64 magnitude = 0;
    bool is_negative = false;
    OPAL_TRY(ParseInteger(text, size, base, magnitude, is_negative));
    constexpr u64 k_bit_count = sizeof(T) * 8;
    if constexpr (SignedIntegral<T>)
    {
        const u64 max = ~u64{0} >> (65 - k_bit_count);
        if (magnitude > (is_negative ? max + 1 : max))
        {
            return ErrorCode::OutOfBounds;
        }
    }
    else
    {
        const u64 max = ~u64{0} >> (64 - k_bit_count);
        if (magnitude > max || (is_negative && magnitude != 0))
        {
            return ErrorCode::OutOfBounds;
        }
    }
    return static_cast<T>(is_negative ? u64{0} - magnitude : magnitude);
}

template <Opal::FloatingPoint T>
Opal::Expected<T, Opal::ErrorCode> ParseFloatAs(const char8* text, u64 size)
{
    T value = 0;
    OPAL_TRY(ParseFloat(text, size, value));
    return value;
}

}  // namespace Opal::Impl

template <Opal::Integral T>
Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::NumberToString(T value, NumberSystemBase base, bool add_leading_zeros,
                                                                        AllocatorBase* allocator)
{
    constexpr u64 k_bit_count = sizeof(T) * 8;
    const u64 bits = static_cast<u64>(value);
    if (base == NumberSystemBase::Decimal)
    {
        bool is_negative = false;
        if constexpr (SignedIntegral<T>)
        {
            is_negative = value < 0;
        }
        return Impl::IntegerToString(is_negative ? u64{0} - bits : bits, is_negative, base, 0, allocator);
    }
    u64 min_digit_count = 0;
    if (add_leading_zeros)
    {
        switch (base)
        {
            case NumberSystemBase::Binary:
                min_digit_count = k_bit_count;
                break;
            case NumberSystemBase::Octal:
                min_digit_count = (k_bit_count + 2) / 3;
                break;
            default:
                min_digit_count = k_bit_count / 4;
                break;
        }
    }
    return Impl::IntegerToString(bits & (~u64{0} >> (64 - k_bit_count)), false, base, min_digit_count, allocator);
}

template <Opal::FloatingPoint T>
Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::NumberToString(T value, i32 decimal_points, AllocatorBase* allocator)
{
    return Impl::FloatToString(static_cast<f64>(value), decimal_points, allocator);
}

template <Opal::Integral T, Opal::StringLike StringClass>
Opal::Expected<T, Opal::ErrorCode> Opal::StringToNumber(const StringClass& str, i32 base)
{
    static_assert(k_is_same_value<typename StringClass::value_type, char8>, "StringToNumber only supports 8-bit code units");
    return Impl::ParseIntegerAs<T>(str.GetData(), str.GetSize(), base);
}

template <Opal::Integral T>
Opal::Expected<T, Opal::ErrorCode> Opal::StringToNumber(const char8* str, i32 base)
{
    return Impl::ParseIntegerAs<T>(str, GetStringLength(str), base);
}

template <Opal::FloatingPoint T, Opal::StringLike StringClass>
Opal::Expected<T, Opal::ErrorCode> Opal::StringToNumber(const StringClass& str)
{
    static_assert(k_is_same_value<typename StringClass::value_type, char8>, "StringToNumber only supports 8-bit code units");
    return Impl::ParseFloatAs<T>(str.GetData(), str.GetSize());
}

template <Opal::FloatingPoint T>
Opal::Expected<T, Opal::ErrorCode> Opal::StringToNumber(const char8* str)
{
    return Impl::ParseFloatAs<T>(str, GetStringLength(str));
}

// String's members take StringView, so a caller needs it complete. string-view.h includes this header first, so whichever of the two
// is included first, both are defined by the end of it.
#include "opal/container/string-view.h"
