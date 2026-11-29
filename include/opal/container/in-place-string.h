#pragma once

#include <string.h>

#include "opal/assert.h"
#include "opal/container/expected.h"
#include "opal/container/string-encoding.h"
#include "opal/container/string-format.h"
#include "opal/container/string-view.h"
#include "opal/error-codes.h"
#include "opal/hash.h"
#include "opal/type-traits.h"
#include "opal/types.h"

namespace Opal
{

/**
 * Text of at most N code units, held inside the object. It takes no memory and has no allocator, so it copies like plain data and
 * nothing done to it can run out of memory. A write that does not fit fails with ErrorCode::InsufficientSpace and changes nothing,
 * except formatting, which keeps what fits. The text is always null-terminated, in a code unit beyond the N.
 *
 * Like String, the encoding is a label: nothing checks that the text is valid in it. Use it through InPlaceStringUtf8,
 * InPlaceStringWide or InPlaceStringUtf32.
 *
 * @tparam CodeUnitType Type of one code unit.
 * @tparam EncodingType Encoding the text is labelled with.
 * @tparam N Most code units of text it holds, not counting the terminator.
 */
template <typename CodeUnitType, typename EncodingType, u64 N>
class InPlaceString
{
public:
    static_assert(N > 0, "An InPlaceString has to hold at least one code unit");
    static_assert(N < (u64{1} << 32), "An InPlaceString holds fewer than 2^32 code units");

    using value_type = CodeUnitType;
    using encoding_type = EncodingType;
    using size_type = u64;
    using reference = CodeUnitType&;
    using const_reference = const CodeUnitType&;
    using pointer = CodeUnitType*;
    using const_pointer = const CodeUnitType*;
    using iterator = CodeUnitType*;
    using const_iterator = const CodeUnitType*;
    using view_type = StringView<CodeUnitType, EncodingType>;

    /** Most code units of text it holds, not counting the terminator. */
    static constexpr size_type k_capacity = N;

    /** An empty string. */
    constexpr InPlaceString() noexcept = default;

    /**
     * A string holding a literal, or any array of code units, that fits. An array of more than N + 1 code units does not compile.
     * @param literal Text to copy. The string ends at its first null, or at the end of the array when it holds none.
     */
    template <u64 M>
        requires(M <= N + 1)
    constexpr InPlaceString(const CodeUnitType (&literal)[M]) noexcept
    {
        while (m_size < M && literal[m_size] != 0)
        {
            m_data[m_size] = literal[m_size];
            ++m_size;
        }
    }

    /**
     * Build a string holding a copy of the text.
     * @return The string, or ErrorCode::InsufficientSpace when the text is longer than N code units.
     */
    [[nodiscard]] static Expected<InPlaceString, ErrorCode> Create(view_type text);

    [[nodiscard]] constexpr size_type GetSize() const { return m_size; }
    [[nodiscard]] static constexpr size_type GetCapacity() { return N; }
    [[nodiscard]] constexpr bool IsEmpty() const { return m_size == 0; }
    [[nodiscard]] constexpr bool empty() const { return m_size == 0; }

    /** @return The text, followed by a null terminator. */
    [[nodiscard]] CodeUnitType* GetData() { return m_data; }
    [[nodiscard]] const CodeUnitType* GetData() const { return m_data; }
    CodeUnitType* operator*() { return m_data; }
    const CodeUnitType* operator*() const { return m_data; }

    /**
     * @return A view of the text. A function taking the view type also takes the string itself, but constructing the view from the
     * string directly is ambiguous, since the string is also a range of code units.
     */
    [[nodiscard]] view_type GetView() const { return view_type(m_data, m_size); }
    operator view_type() const { return GetView(); }

    /**
     * Replace the text.
     * @param text Text to copy. It may be a view of this string's own text.
     * @return ErrorCode::Success, or ErrorCode::InsufficientSpace when the text is longer than N code units, in which case the string
     * is as it was.
     */
    [[nodiscard]] ErrorCode Assign(view_type text);

    /**
     * Add text at the end.
     * @param text Text to copy. It may be a view of this string's own text.
     * @return ErrorCode::Success, or ErrorCode::InsufficientSpace when the result would be longer than N code units, in which case the
     * string is as it was.
     */
    [[nodiscard]] ErrorCode Append(view_type text);
    [[nodiscard]] ErrorCode Append(CodeUnitType code_unit);

    /** Make the string empty. */
    void Clear();

    /**
     * Take the first `size` code units of the storage as the text, after something has written them through GetData() - a C
     * function that fills a buffer, say. The storage has room for N code units and a terminator, so tell such a function it has
     * GetCapacity() + 1. A size above N is a contract violation.
     * @param size How many code units of the storage are now the text. The terminator is written after them.
     */
    void SetSize(size_type size);

    /**
     * Take the storage up to its first null code unit as the text, for a C function that writes a null-terminated string into it.
     * Storage with no null in its first N code units is taken whole.
     */
    void TruncateAtNull();

    /**
     * Get the code unit at an index.
     * @return Reference to it, or ErrorCode::OutOfBounds when the index is not below GetSize().
     */
    [[nodiscard]] Expected<CodeUnitType&, ErrorCode> operator[](size_type index);
    [[nodiscard]] Expected<const CodeUnitType&, ErrorCode> operator[](size_type index) const;

    /** Get the code unit at an index the caller knows is below GetSize(). Checked in a debug build only. */
    CodeUnitType& GetUnchecked(size_type index);
    const CodeUnitType& GetUnchecked(size_type index) const;

    /** @return The first or the last code unit, or ErrorCode::OutOfBounds when the string is empty. */
    [[nodiscard]] Expected<CodeUnitType&, ErrorCode> Front();
    [[nodiscard]] Expected<const CodeUnitType&, ErrorCode> Front() const;
    [[nodiscard]] Expected<CodeUnitType&, ErrorCode> Back();
    [[nodiscard]] Expected<const CodeUnitType&, ErrorCode> Back() const;

    bool operator==(const InPlaceString& other) const { return GetView() == other.GetView(); }
    bool operator==(view_type other) const { return GetView() == other; }
    bool operator==(const CodeUnitType* other) const { return GetView() == other; }

    iterator begin() { return m_data; }
    iterator end() { return m_data + m_size; }
    const_iterator begin() const { return m_data; }
    const_iterator end() const { return m_data + m_size; }
    const_iterator cbegin() const { return m_data; }
    const_iterator cend() const { return m_data + m_size; }

private:
    using SizeStorage = ConditionalType<(N <= 0xFF), u8, ConditionalType<(N <= 0xFFFF), u16, u32>>;

    template <u64 M, typename... Args>
    friend ErrorCode AppendFormat(InPlaceString<char8, EncodingUtf8<char8>, M>& output, FormatString<Args...> fmt, const Args&... args);

    void SetSizeUnchecked(size_type size)
    {
        m_size = static_cast<SizeStorage>(size);
        m_data[size] = 0;
    }

    CodeUnitType m_data[N + 1] = {};
    SizeStorage m_size = 0;
};

template <u64 N>
using InPlaceStringUtf8 = InPlaceString<char8, EncodingUtf8<char8>, N>;
template <u64 N>
using InPlaceStringUtf32 = InPlaceString<uchar32, EncodingUtf32LE<uchar32>, N>;
template <u64 N>
using InPlaceStringWide = InPlaceString<char16, EncodingUtf16LE<char16>, N>;

/**
 * Format at the end of a UTF-8 InPlaceString. Text that does not fit is cut off after the last whole code point that does.
 * @return ErrorCode::Success; ErrorCode::InsufficientSpace when the text was cut off, in which case the string keeps what fit; or
 * the error a formatter reported, in which case the string is as it was.
 */
template <u64 N, typename... Args>
[[nodiscard]] ErrorCode AppendFormat(InPlaceString<char8, EncodingUtf8<char8>, N>& output, FormatString<Args...> fmt, const Args&... args);

template <u64 N>
struct Formatter<InPlaceString<char8, EncodingUtf8<char8>, N>> : Formatter<StringViewUtf8>
{
    ErrorCode Format(FormatSink& sink, const InPlaceStringUtf8<N>& value) const
    {
        return Formatter<StringViewUtf8>::Format(sink, value.GetView());
    }
};

/** Hashes the text alone, as a view of it hashes, so a hash container keyed by InPlaceString can be searched with a view. */
template <typename CodeUnitType, typename EncodingType, u64 N>
struct Hasher<InPlaceString<CodeUnitType, EncodingType, N>>
{
    u64 operator()(const InPlaceString<CodeUnitType, EncodingType, N>& value) const
    {
        return Hasher<StringView<CodeUnitType, EncodingType>>{}(value.GetView());
    }
};

template <typename CodeUnitType, typename EncodingType, u64 N>
struct HashLookupKey<InPlaceString<CodeUnitType, EncodingType, N>>
{
    using Type = StringView<CodeUnitType, EncodingType>;

    /** @return A string holding the text of the view, or ErrorCode::InsufficientSpace when it is longer than N code units. */
    static Expected<InPlaceString<CodeUnitType, EncodingType, N>, ErrorCode> MakeKey(const Type& lookup, AllocatorBase* /*allocator*/)
    {
        return InPlaceString<CodeUnitType, EncodingType, N>::Create(lookup);
    }
};

namespace Impl
{

/** The length of the longest prefix of UTF-8 text that does not end inside a code point. */
inline u64 TrimIncompleteUtf8(const char8* text, u64 size)
{
    u64 start = size;
    u64 continuation_count = 0;
    while (start > 0 && continuation_count < 4 && (static_cast<u8>(text[start - 1]) & 0xC0) == 0x80)
    {
        --start;
        ++continuation_count;
    }
    if (start == 0)
    {
        return size;
    }
    const u8 lead = static_cast<u8>(text[start - 1]);
    u64 expected = 0;
    if ((lead & 0xE0) == 0xC0)
    {
        expected = 1;
    }
    else if ((lead & 0xF0) == 0xE0)
    {
        expected = 2;
    }
    else if ((lead & 0xF8) == 0xF0)
    {
        expected = 3;
    }
    if (lead >= 0xC0 && continuation_count < expected)
    {
        return start - 1;
    }
    return size;
}

}  // namespace Impl

}  // namespace Opal

/*************************************************************************************************/
/***************************************** Implementation ****************************************/
/*************************************************************************************************/

#define TEMPLATE_HEADER template <typename CodeUnitType, typename EncodingType, Opal::u64 N>
#define CLASS_HEADER Opal::InPlaceString<CodeUnitType, EncodingType, N>

TEMPLATE_HEADER
Opal::Expected<CLASS_HEADER, Opal::ErrorCode> CLASS_HEADER::Create(view_type text)
{
    using Result = Expected<InPlaceString, ErrorCode>;
    InPlaceString result;
    if (const ErrorCode error = result.Assign(text); error != ErrorCode::Success)
    {
        return Result(Unexpected(error));
    }
    return Result(result);
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Assign(view_type text)
{
    if (text.GetSize() > N)
    {
        return ErrorCode::InsufficientSpace;
    }
    if (text.GetSize() != 0)
    {
        memmove(m_data, text.GetData(), text.GetSize() * sizeof(CodeUnitType));
    }
    SetSizeUnchecked(text.GetSize());
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Append(view_type text)
{
    if (text.GetSize() > N - m_size)
    {
        return ErrorCode::InsufficientSpace;
    }
    if (text.GetSize() != 0)
    {
        memmove(m_data + m_size, text.GetData(), text.GetSize() * sizeof(CodeUnitType));
    }
    SetSizeUnchecked(m_size + text.GetSize());
    return ErrorCode::Success;
}

TEMPLATE_HEADER
Opal::ErrorCode CLASS_HEADER::Append(CodeUnitType code_unit)
{
    if (m_size == N)
    {
        return ErrorCode::InsufficientSpace;
    }
    m_data[m_size] = code_unit;
    SetSizeUnchecked(m_size + 1);
    return ErrorCode::Success;
}

TEMPLATE_HEADER
void CLASS_HEADER::Clear()
{
    SetSizeUnchecked(0);
}

TEMPLATE_HEADER
void CLASS_HEADER::SetSize(size_type size)
{
    OPAL_VERIFY(size <= N, "An InPlaceString cannot hold more than its capacity");
    SetSizeUnchecked(size);
}

TEMPLATE_HEADER
void CLASS_HEADER::TruncateAtNull()
{
    size_type size = 0;
    while (size < N && m_data[size] != 0)
    {
        ++size;
    }
    SetSizeUnchecked(size);
}

TEMPLATE_HEADER
Opal::Expected<CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::operator[](size_type index)
{
    if (index < m_size)
    {
        return Expected<CodeUnitType&, ErrorCode>(m_data[index]);
    }
    return Expected<CodeUnitType&, ErrorCode>(Unexpected(ErrorCode::OutOfBounds));
}

TEMPLATE_HEADER
Opal::Expected<const CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::operator[](size_type index) const
{
    if (index < m_size)
    {
        return Expected<const CodeUnitType&, ErrorCode>(m_data[index]);
    }
    return Expected<const CodeUnitType&, ErrorCode>(Unexpected(ErrorCode::OutOfBounds));
}

TEMPLATE_HEADER
CodeUnitType& CLASS_HEADER::GetUnchecked(size_type index)
{
    OPAL_ASSERT(index < m_size, "Index out of bounds");
    return m_data[index];
}

TEMPLATE_HEADER
const CodeUnitType& CLASS_HEADER::GetUnchecked(size_type index) const
{
    OPAL_ASSERT(index < m_size, "Index out of bounds");
    return m_data[index];
}

TEMPLATE_HEADER
Opal::Expected<CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::Front()
{
    return (*this)[0];
}

TEMPLATE_HEADER
Opal::Expected<const CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::Front() const
{
    return (*this)[0];
}

TEMPLATE_HEADER
Opal::Expected<CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::Back()
{
    return (*this)[m_size - 1];
}

TEMPLATE_HEADER
Opal::Expected<const CodeUnitType&, Opal::ErrorCode> CLASS_HEADER::Back() const
{
    return (*this)[m_size - 1];
}

#undef TEMPLATE_HEADER
#undef CLASS_HEADER

template <Opal::u64 N, typename... Args>
Opal::ErrorCode Opal::AppendFormat(InPlaceString<char8, EncodingUtf8<char8>, N>& output, FormatString<Args...> fmt, const Args&... args)
{
    const u64 old_size = output.GetSize();
    Impl::BufferFormatSink sink(output.m_data + old_size, N - old_size);
    const ErrorCode error = Impl::FormatAll(sink, fmt, std::index_sequence_for<Args...>{}, args...);
    if (error == ErrorCode::Success)
    {
        output.SetSizeUnchecked(old_size + sink.GetSize());
    }
    else if (error == ErrorCode::InsufficientSpace)
    {
        output.SetSizeUnchecked(Impl::TrimIncompleteUtf8(output.m_data, old_size + sink.GetSize()));
    }
    else
    {
        output.SetSizeUnchecked(old_size);
    }
    return error;
}
