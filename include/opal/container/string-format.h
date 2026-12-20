#pragma once

#include <tuple>
#include <utility>

#include "opal/container/expected.h"
#include "opal/container/string-view.h"
#include "opal/container/string.h"
#include "opal/error-codes.h"
#include "opal/export.h"
#include "opal/scope-guard.h"
#include "opal/try.h"
#include "opal/type-traits.h"

OPAL_START_EXPORTED_TYPES

namespace Opal
{

/**
 * Where formatted text goes. Formatting stops at the first error an Append returns, and that error is what the formatting
 * function reports.
 */
class OPAL_API FormatSink
{
public:
    virtual ~FormatSink() = default;

    /**
     * Append `size` code units, which may be none. `data` is never null.
     * @return ErrorCode::Success, or the error that stops formatting.
     */
    virtual ErrorCode Append(const char8* data, u64 size) = 0;

    ErrorCode Append(StringViewUtf8 text) { return text.IsEmpty() ? ErrorCode::Success : Append(text.GetData(), text.GetSize()); }

    /** Append the same code unit `count` times. */
    ErrorCode AppendRepeated(char8 code_unit, u64 count);
};

/**
 * The standard part of a replacement field, `[[fill]align][sign][#][0][width][.precision][type]`, as the built-in formatters read
 * it. A user's Formatter can use it too.
 */
struct FormatSpec
{
    /** The longest width or precision a format string may give. */
    static constexpr u32 k_max_number = 1u << 20;

    /** ASCII code unit that pads the value out to the width. */
    char8 fill = ' ';
    /** '<', '>' or '^', or 0 for the type's own alignment: left for text, right for numbers. */
    char8 align = 0;
    /** '+', '-' or ' ', or 0 when not given, which is the same as '-'. */
    char8 sign = 0;
    /** '#': the 0x, 0b or 0 prefix of an integer in another base. */
    bool alternate = false;
    /** '0': pad a number with zeros after its sign and prefix instead of with the fill. Ignored when an alignment is given. */
    bool zero_pad = false;
    u32 width = 0;
    /** Digits after the point, or code points of text to keep. -1 when not given. */
    i32 precision = -1;
    /** The letter that ends the field, or 0 when there is none. */
    char8 type = 0;

    /**
     * Read the text between ':' and '}' of a replacement field, which is empty for "{}".
     * @return Whether it is a spec of this shape. It does not say whether the type letter suits the argument.
     */
    constexpr bool Parse(const char8* begin, const char8* end);
};

/**
 * How values of a type are formatted. Specialize it for a type of your own:
 * @code
 * template <>
 * struct Opal::Formatter<Point>
 * {
 *     // The text between ':' and '}', empty for "{}". Runs at compile time; returning false rejects the format string.
 *     constexpr bool Parse(const char8* begin, const char8* end) { return begin == end; }
 *     ErrorCode Format(FormatSink& sink, const Point& point) const { return AppendFormat(sink, "({}, {})", point.x, point.y); }
 * };
 * @endcode
 * A formatter has to be default constructible at compile time. The built-in ones cover the integers, f32, f64, bool, char8,
 * null-terminated strings, StringUtf8, StringViewUtf8, void pointers and ErrorCode.
 */
template <typename T>
struct Formatter;

/** Whether values of T can be formatted: Formatter<T> is defined. */
template <typename T>
concept Formattable = requires { sizeof(Formatter<T>); };

namespace Impl
{

/**
 * The type an argument is formatted as: without reference or const, and an array as a pointer to its first element. An array of
 * const elements gives the same pointer as one of plain elements, so a string literal is one type however it was passed.
 */
template <typename T>
using FormatArg = typename Decay<typename RemoveConstVolatile<RemoveReferenceType<T>>::Type>::Type;

// Each is called only while a format string is checked at compile time. They are not constexpr, so a call ends the compilation,
// and the compiler's message names what is wrong.
void FormatStringHasAnUnmatchedBrace();
void FormatStringHasMoreFieldsThanArguments();
void FormatStringHasFewerFieldsThanArguments();
void FormatStringFieldHasASpecTheArgumentDoesNotTake();
void FormatStringFieldNumbersAreNotSupported();

constexpr bool IsDigit(char8 code_unit)
{
    return code_unit >= '0' && code_unit <= '9';
}

constexpr bool IsAlign(char8 code_unit)
{
    return code_unit == '<' || code_unit == '>' || code_unit == '^';
}

constexpr bool ParseFormatNumber(const char8*& cursor, const char8* end, u32& out_value)
{
    u32 value = 0;
    while (cursor < end && IsDigit(*cursor))
    {
        value = value * 10 + static_cast<u32>(*cursor - '0');
        if (value > FormatSpec::k_max_number)
        {
            return false;
        }
        ++cursor;
    }
    out_value = value;
    return true;
}

constexpr bool IsOneOf(char8 type, const char8* types)
{
    for (; *types != 0; ++types)
    {
        if (type == *types)
        {
            return true;
        }
    }
    return type == 0;
}

/** Integer types d x X b B o, or c for the code point; no precision. */
constexpr bool IsIntegerSpec(const FormatSpec& spec)
{
    if (spec.precision >= 0)
    {
        return false;
    }
    if (spec.type == 'c')
    {
        return spec.sign == 0 && !spec.alternate && !spec.zero_pad;
    }
    return IsOneOf(spec.type, "dxXbBo");
}

/** Text: s, a precision that keeps that many code points, and no sign, # or 0. */
constexpr bool IsTextSpec(const FormatSpec& spec, bool allows_precision)
{
    return IsOneOf(spec.type, "s") && spec.sign == 0 && !spec.alternate && !spec.zero_pad && (allows_precision || spec.precision < 0);
}

/** The longest precision a floating point field may give, so the digits always fit a buffer on the stack. */
inline constexpr i32 k_max_float_precision = 512;

constexpr bool IsFloatSpec(const FormatSpec& spec)
{
    return IsOneOf(spec.type, "fFeEgG") && !spec.alternate && spec.precision <= k_max_float_precision;
}

OPAL_API ErrorCode FormatInteger(FormatSink& sink, const FormatSpec& spec, u64 magnitude, bool is_negative);
OPAL_API ErrorCode FormatFloat(FormatSink& sink, const FormatSpec& spec, f32 value);
OPAL_API ErrorCode FormatFloat(FormatSink& sink, const FormatSpec& spec, f64 value);
OPAL_API ErrorCode FormatText(FormatSink& sink, const FormatSpec& spec, const char8* data, u64 size);
OPAL_API ErrorCode FormatPointer(FormatSink& sink, const FormatSpec& spec, u64 address);

/**
 * Append the literal text from `cursor` up to the next replacement field, with "{{" and "}}" as one brace each, and move the cursor
 * past that field. The format string was checked when it was made, so the field is well formed.
 */
OPAL_API ErrorCode CopyFormatLiteral(FormatSink& sink, const char8*& cursor, const char8* end);

template <typename T>
inline constexpr bool k_is_format_integer_value =
    AnyOf<T, signed char, unsigned char, short, unsigned short, int, unsigned int, long, unsigned long, long long, unsigned long long>;

}  // namespace Impl

/**
 * A format string checked at compile time against the types of the arguments it is used with: braces that match, one field for
 * each argument, and a spec each argument's Formatter takes. A string that fails the check does not compile. Built from a string
 * literal only. Use it through FormatString, which names the argument types as they are passed.
 */
template <typename... FormatArgs>
class BasicFormatString
{
public:
    template <u64 N>
    consteval BasicFormatString(const char8 (&text)[N]) : m_data(text), m_size(N - 1)
    {
        static_assert((Formattable<FormatArgs> && ...), "An argument has a type with no Opal::Formatter");
        Check();
    }

    [[nodiscard]] const char8* GetData() const { return m_data; }
    [[nodiscard]] u64 GetSize() const { return m_size; }
    [[nodiscard]] const std::tuple<Formatter<FormatArgs>...>& GetFormatters() const { return m_formatters; }

private:
    consteval void Check();

    template <size_t... Is>
    consteval bool ParseField(u64 index, [[maybe_unused]] const char8* begin, [[maybe_unused]] const char8* end, std::index_sequence<Is...>)
    {
        bool is_valid = false;
        static_cast<void>(((Is == index ? (is_valid = std::get<Is>(m_formatters).Parse(begin, end), true) : false) || ...));
        return is_valid;
    }

    const char8* m_data;
    u64 m_size;
    std::tuple<Formatter<FormatArgs>...> m_formatters;
};

/** The format string for arguments of the types Args, written where the arguments are deduced: `FormatString<Args...> fmt`. */
template <typename... Args>
using FormatString = BasicFormatString<Impl::FormatArg<Args>...>;

/** What FormatTo wrote. */
struct FormatToResult
{
    /** Code units written to the buffer. */
    u64 size = 0;
    /** ErrorCode::Success, ErrorCode::InsufficientSpace when the text was cut off at the end of the buffer, or a formatter's error. */
    ErrorCode error = ErrorCode::Success;
};

/**
 * Format into a sink.
 * @return ErrorCode::Success, or the first error the sink or a formatter reported, at which point formatting stopped.
 */
template <typename... Args>
[[nodiscard]] ErrorCode AppendFormat(FormatSink& sink, FormatString<Args...> fmt, const Args&... args);

/**
 * Append formatted text to a string.
 * @return ErrorCode::Success, or the error that stopped it - ErrorCode::OutOfMemory when the string could not grow - in which case
 * the string is as it was.
 */
template <typename... Args>
[[nodiscard]] ErrorCode AppendFormat(StringUtf8& output, FormatString<Args...> fmt, const Args&... args);

/**
 * Format into a new string on the given allocator, or the default one when it is nullptr.
 * @return The string, or the error that stopped it.
 */
template <typename... Args>
[[nodiscard]] Expected<StringUtf8, ErrorCode> Format(AllocatorBase* allocator, FormatString<Args...> fmt, const Args&... args);

/** Format into a new string on the default allocator. @return The string, or the error that stopped it. */
template <typename... Args>
[[nodiscard]] Expected<StringUtf8, ErrorCode> Format(FormatString<Args...> fmt, const Args&... args);

/**
 * Format into a buffer, taking no memory. Nothing beyond the text is written, a null terminator included. Text that does not fit
 * is cut off at the end of the buffer, which can be inside a code point.
 */
template <typename... Args>
FormatToResult FormatTo(char8* buffer, u64 size, FormatString<Args...> fmt, const Args&... args);

// ------------------------------------------------------------------------------------------------
// Built-in formatters.
// ------------------------------------------------------------------------------------------------

/** Integers: d (the default), x, X, b, B and o, with # for the prefix of the base; c writes the code point as UTF-8. */
template <typename T>
    requires Impl::k_is_format_integer_value<T>
struct Formatter<T>
{
    constexpr bool Parse(const char8* begin, const char8* end) { return m_spec.Parse(begin, end) && Impl::IsIntegerSpec(m_spec); }

    ErrorCode Format(FormatSink& sink, T value) const
    {
        if constexpr (static_cast<T>(-1) < static_cast<T>(0))
        {
            const bool is_negative = value < 0;
            const u64 bits = static_cast<u64>(static_cast<i64>(value));
            return Impl::FormatInteger(sink, m_spec, is_negative ? u64{0} - bits : bits, is_negative);
        }
        else
        {
            return Impl::FormatInteger(sink, m_spec, static_cast<u64>(value), false);
        }
    }

private:
    FormatSpec m_spec;
};

/** f32 and f64: f, e and g with a precision, F, E and G in capitals, or the shortest text that reads back as the same value. */
template <typename T>
    requires FloatingPoint<T>
struct Formatter<T>
{
    constexpr bool Parse(const char8* begin, const char8* end) { return m_spec.Parse(begin, end) && Impl::IsFloatSpec(m_spec); }
    ErrorCode Format(FormatSink& sink, T value) const { return Impl::FormatFloat(sink, m_spec, value); }

private:
    FormatSpec m_spec;
};

/** bool as "true" or "false", or as 1 or 0 with an integer type. */
template <>
struct Formatter<bool>
{
    constexpr bool Parse(const char8* begin, const char8* end)
    {
        return m_spec.Parse(begin, end) && (Impl::IsTextSpec(m_spec, false) || (m_spec.type != 0 && Impl::IsIntegerSpec(m_spec)));
    }

    ErrorCode Format(FormatSink& sink, bool value) const
    {
        if (m_spec.type == 0 || m_spec.type == 's')
        {
            return value ? Impl::FormatText(sink, m_spec, "true", 4) : Impl::FormatText(sink, m_spec, "false", 5);
        }
        return Impl::FormatInteger(sink, m_spec, value ? 1 : 0, false);
    }

private:
    FormatSpec m_spec;
};

/** char8 as the code unit itself, or its value as an unsigned number with an integer type. */
template <>
struct Formatter<char8>
{
    constexpr bool Parse(const char8* begin, const char8* end)
    {
        if (!m_spec.Parse(begin, end))
        {
            return false;
        }
        if (m_spec.type == 0 || m_spec.type == 'c')
        {
            return m_spec.sign == 0 && !m_spec.alternate && !m_spec.zero_pad && m_spec.precision < 0;
        }
        return Impl::IsIntegerSpec(m_spec);
    }

    ErrorCode Format(FormatSink& sink, char8 value) const
    {
        if (m_spec.type == 0 || m_spec.type == 'c')
        {
            return Impl::FormatText(sink, m_spec, &value, 1);
        }
        return Impl::FormatInteger(sink, m_spec, static_cast<u8>(value), false);
    }

private:
    FormatSpec m_spec;
};

/** Text: s or nothing, with a precision for the most code points to write. Width counts code points. */
template <>
struct Formatter<StringViewUtf8>
{
    constexpr bool Parse(const char8* begin, const char8* end) { return m_spec.Parse(begin, end) && Impl::IsTextSpec(m_spec, true); }
    ErrorCode Format(FormatSink& sink, StringViewUtf8 value) const
    {
        return Impl::FormatText(sink, m_spec, value.GetData(), value.GetSize());
    }

private:
    FormatSpec m_spec;
};

template <>
struct Formatter<StringUtf8> : Formatter<StringViewUtf8>
{
    ErrorCode Format(FormatSink& sink, const StringUtf8& value) const
    {
        return Formatter<StringViewUtf8>::Format(sink, StringViewUtf8(value));
    }
};

/** A null-terminated string. A nullptr writes nothing. */
template <>
struct Formatter<const char8*> : Formatter<StringViewUtf8>
{
    ErrorCode Format(FormatSink& sink, const char8* value) const { return Formatter<StringViewUtf8>::Format(sink, StringViewUtf8(value)); }
};

template <>
struct Formatter<char8*> : Formatter<const char8*>
{
};

/** A pointer's address in hexadecimal after 0x: p or nothing. */
template <typename T>
    requires(SameAs<T, void*> || SameAs<T, const void*> || SameAs<T, decltype(nullptr)>)
struct Formatter<T>
{
    constexpr bool Parse(const char8* begin, const char8* end)
    {
        return m_spec.Parse(begin, end) && Impl::IsOneOf(m_spec.type, "p") && m_spec.sign == 0 && !m_spec.alternate &&
               !m_spec.zero_pad && m_spec.precision < 0;
    }

    ErrorCode Format(FormatSink& sink, const void* value) const
    {
        return Impl::FormatPointer(sink, m_spec, static_cast<u64>(reinterpret_cast<uintptr_t>(value)));
    }

private:
    FormatSpec m_spec;
};

/** An ErrorCode by name, as GetErrorCodeName spells it. */
template <>
struct Formatter<ErrorCode> : Formatter<StringViewUtf8>
{
    ErrorCode Format(FormatSink& sink, ErrorCode value) const
    {
        return Formatter<StringViewUtf8>::Format(sink, StringViewUtf8(GetErrorCodeName(value)));
    }
};

}  // namespace Opal

/*************************************************************************************************/
/***************************************** Implementation ****************************************/
/*************************************************************************************************/

constexpr bool Opal::FormatSpec::Parse(const char8* begin, const char8* end)
{
    const char8* cursor = begin;
    if (end - cursor >= 2 && Impl::IsAlign(cursor[1]))
    {
        if (cursor[0] == '{' || cursor[0] == '}' || static_cast<u8>(cursor[0]) >= 0x80)
        {
            return false;
        }
        fill = cursor[0];
        align = cursor[1];
        cursor += 2;
    }
    else if (cursor < end && Impl::IsAlign(*cursor))
    {
        align = *cursor;
        ++cursor;
    }
    if (cursor < end && (*cursor == '+' || *cursor == '-' || *cursor == ' '))
    {
        sign = *cursor;
        ++cursor;
    }
    if (cursor < end && *cursor == '#')
    {
        alternate = true;
        ++cursor;
    }
    if (cursor < end && *cursor == '0')
    {
        zero_pad = true;
        ++cursor;
    }
    if (!Impl::ParseFormatNumber(cursor, end, width))
    {
        return false;
    }
    if (cursor < end && *cursor == '.')
    {
        ++cursor;
        if (cursor == end || !Impl::IsDigit(*cursor))
        {
            return false;
        }
        u32 value = 0;
        if (!Impl::ParseFormatNumber(cursor, end, value))
        {
            return false;
        }
        precision = static_cast<i32>(value);
    }
    if (cursor < end)
    {
        const char8 letter = *cursor;
        if (!((letter >= 'a' && letter <= 'z') || (letter >= 'A' && letter <= 'Z')))
        {
            return false;
        }
        type = letter;
        ++cursor;
    }
    return cursor == end;
}

template <typename... FormatArgs>
consteval void Opal::BasicFormatString<FormatArgs...>::Check()
{
    const char8* cursor = m_data;
    const char8* const end = m_data + m_size;
    u64 index = 0;
    while (cursor < end)
    {
        if (*cursor == '}')
        {
            if (cursor + 1 < end && cursor[1] == '}')
            {
                cursor += 2;
                continue;
            }
            Impl::FormatStringHasAnUnmatchedBrace();
        }
        if (*cursor != '{')
        {
            ++cursor;
            continue;
        }
        if (cursor + 1 < end && cursor[1] == '{')
        {
            cursor += 2;
            continue;
        }
        const char8* close = cursor + 1;
        while (close < end && *close != '}' && *close != '{')
        {
            ++close;
        }
        if (close == end || *close != '}')
        {
            Impl::FormatStringHasAnUnmatchedBrace();
        }
        const char8* spec = cursor + 1;
        if (spec < close && Impl::IsDigit(*spec))
        {
            Impl::FormatStringFieldNumbersAreNotSupported();
        }
        if (spec < close)
        {
            if (*spec != ':')
            {
                Impl::FormatStringFieldHasASpecTheArgumentDoesNotTake();
            }
            ++spec;
        }
        if (index >= sizeof...(FormatArgs))
        {
            Impl::FormatStringHasMoreFieldsThanArguments();
        }
        if (!ParseField(index, spec, close, std::index_sequence_for<FormatArgs...>{}))
        {
            Impl::FormatStringFieldHasASpecTheArgumentDoesNotTake();
        }
        ++index;
        cursor = close + 1;
    }
    if (index != sizeof...(FormatArgs))
    {
        Impl::FormatStringHasFewerFieldsThanArguments();
    }
}

namespace Opal::Impl
{

template <typename... FormatArgs, typename... Args, size_t... Is>
ErrorCode FormatAll(FormatSink& sink, const BasicFormatString<FormatArgs...>& fmt, std::index_sequence<Is...>, const Args&... args)
{
    const char8* cursor = fmt.GetData();
    const char8* const end = cursor + fmt.GetSize();
    ErrorCode error = ErrorCode::Success;
    static_cast<void>((((error = CopyFormatLiteral(sink, cursor, end)) == ErrorCode::Success &&
                        (error = std::get<Is>(fmt.GetFormatters()).Format(sink, args)) == ErrorCode::Success) &&
                       ...));
    if (error != ErrorCode::Success)
    {
        return error;
    }
    return CopyFormatLiteral(sink, cursor, end);
}

class StringFormatSink final : public FormatSink
{
public:
    explicit StringFormatSink(StringUtf8& output) : m_output(&output) {}
    ErrorCode Append(const char8* data, u64 size) override { return size == 0 ? ErrorCode::Success : m_output->Append(data, size); }
    using FormatSink::Append;

private:
    StringUtf8* m_output;
};

class OPAL_API BufferFormatSink final : public FormatSink
{
public:
    BufferFormatSink(char8* buffer, u64 capacity) : m_buffer(buffer), m_capacity(capacity) {}
    ErrorCode Append(const char8* data, u64 size) override;
    using FormatSink::Append;

    [[nodiscard]] u64 GetSize() const { return m_size; }

private:
    char8* m_buffer;
    u64 m_capacity;
    u64 m_size = 0;
};

}  // namespace Opal::Impl

template <typename... Args>
Opal::ErrorCode Opal::AppendFormat(FormatSink& sink, FormatString<Args...> fmt, const Args&... args)
{
    return Impl::FormatAll(sink, fmt, std::index_sequence_for<Args...>{}, args...);
}

template <typename... Args>
Opal::ErrorCode Opal::AppendFormat(StringUtf8& output, FormatString<Args...> fmt, const Args&... args)
{
    const StringUtf8::size_type old_size = output.GetSize();
    auto restore = MakeScopeGuard([&output, old_size]
                                  { OPAL_VERIFY(output.Resize(old_size) == ErrorCode::Success, "Shrinking takes no memory"); });
    Impl::StringFormatSink sink(output);
    OPAL_TRY(Impl::FormatAll(sink, fmt, std::index_sequence_for<Args...>{}, args...));
    restore.Dismiss();
    return ErrorCode::Success;
}

template <typename... Args>
Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::Format(AllocatorBase* allocator, FormatString<Args...> fmt, const Args&... args)
{
    StringUtf8 result(allocator);
    Impl::StringFormatSink sink(result);
    OPAL_TRY(Impl::FormatAll(sink, fmt, std::index_sequence_for<Args...>{}, args...));
    return result;
}

template <typename... Args>
Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::Format(FormatString<Args...> fmt, const Args&... args)
{
    StringUtf8 result;
    Impl::StringFormatSink sink(result);
    OPAL_TRY(Impl::FormatAll(sink, fmt, std::index_sequence_for<Args...>{}, args...));
    return result;
}

template <typename... Args>
Opal::FormatToResult Opal::FormatTo(char8* buffer, u64 size, FormatString<Args...> fmt, const Args&... args)
{
    Impl::BufferFormatSink sink(buffer, size);
    const ErrorCode error = Impl::FormatAll(sink, fmt, std::index_sequence_for<Args...>{}, args...);
    return {sink.GetSize(), error};
}

namespace Opal::Impl
{

/** Bytes the description of a failed check can take once it is formatted, its terminator included. */
inline constexpr u64 k_contract_description_capacity = 1024;

/**
 * What a failed OPAL_VERIFY calls when its description is a format string with arguments. Formats it into a buffer of its own,
 * cut off where it does not fit, and ends the program as HandleContractViolation does.
 */
template <typename... Args>
[[noreturn]] OPAL_NOINLINE void FailContract(const char* condition, const char* file, i32 line, FormatString<Args...> fmt,
                                             const Args&... args)
{
    char8 description[k_contract_description_capacity];
    const FormatToResult result = FormatTo(description, k_contract_description_capacity - 1, fmt, args...);
    description[result.size] = '\0';
    HandleContractViolation(description, condition, file, line);
}

}  // namespace Opal::Impl

OPAL_END_EXPORTED_TYPES
