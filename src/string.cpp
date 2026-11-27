#include <charconv>
#include <cmath>
#include <limits>

#if !defined(__cpp_lib_to_chars)
#include <errno.h>
#include <locale.h>
#include <stdlib.h>
#endif

#include "opal/container/string.h"

template class Opal::String<Opal::char8, Opal::EncodingUtf8<Opal::char8>>;

namespace
{

using namespace Opal;

bool IsDigit(char8 c)
{
    return c >= '0' && c <= '9';
}

bool IsText(const char8* begin, const char8* end, const char8* text)
{
    const u64 size = static_cast<u64>(end - begin);
    return size == GetStringLength(text) && memcmp(begin, text, size) == 0;
}

/**
 * Check that a range holds a decimal number and nothing else: digits with an optional point among them, then an optional
 * exponent. The sign is not part of it.
 */
bool IsDecimalNumber(const char8* begin, const char8* end)
{
    const char8* it = begin;
    u64 digit_count = 0;
    for (; it != end && IsDigit(*it); ++it)
    {
        ++digit_count;
    }
    if (it != end && *it == '.')
    {
        ++it;
        for (; it != end && IsDigit(*it); ++it)
        {
            ++digit_count;
        }
    }
    if (digit_count == 0)
    {
        return false;
    }
    if (it != end && (*it == 'e' || *it == 'E'))
    {
        ++it;
        if (it != end && (*it == '+' || *it == '-'))
        {
            ++it;
        }
        if (it == end)
        {
            return false;
        }
        for (; it != end && IsDigit(*it); ++it)
        {
        }
    }
    return it == end;
}

/** Check that a decimal number, as IsDecimalNumber accepts it, is zero whatever its exponent says. */
bool IsDecimalZero(const char8* begin, const char8* end)
{
    for (const char8* it = begin; it != end && *it != 'e' && *it != 'E'; ++it)
    {
        if (*it >= '1' && *it <= '9')
        {
            return false;
        }
    }
    return true;
}

#if defined(__cpp_lib_to_chars)

template <typename T>
ErrorCode ConvertDecimalNumber(const char8* begin, const char8* end, T& out_value)
{
    const std::from_chars_result result = std::from_chars(begin, end, out_value);
    if (result.ec == std::errc::result_out_of_range)
    {
        return ErrorCode::OutOfBounds;
    }
    return result.ec == std::errc{} && result.ptr == end ? ErrorCode::Success : ErrorCode::InvalidArgument;
}

#else

f32 ConvertTerminated(const char8* text, char** end, f32)
{
    return strtof(text, end);
}

f64 ConvertTerminated(const char8* text, char** end, f64)
{
    return strtod(text, end);
}

/**
 * For the standard libraries that cannot parse a floating point number without a locale. The number is copied with the point
 * the current locale reads in place of the '.', which is the only part of it a locale changes. Only a number too long for the
 * buffer on the stack takes memory, from the default allocator.
 */
template <typename T>
ErrorCode ConvertDecimalNumber(const char8* begin, const char8* end, T& out_value)
{
    const char8* locale_point = localeconv()->decimal_point;
    if (locale_point == nullptr || locale_point[0] == 0)
    {
        locale_point = ".";
    }
    const u64 locale_point_size = GetStringLength(locale_point);

    constexpr u64 k_stack_size = 256;
    char8 stack_text[k_stack_size];
    StringUtf8 heap_text;
    char8* terminated = stack_text;
    const u64 max_size = static_cast<u64>(end - begin) + locale_point_size + 1;
    if (max_size > k_stack_size)
    {
        const ErrorCode error = heap_text.Resize(max_size);
        if (error != ErrorCode::Success)
        {
            return error;
        }
        terminated = heap_text.GetData();
    }
    u64 size = 0;
    for (const char8* it = begin; it != end; ++it)
    {
        if (*it == '.')
        {
            memcpy(terminated + size, locale_point, locale_point_size);
            size += locale_point_size;
        }
        else
        {
            terminated[size++] = *it;
        }
    }
    terminated[size] = 0;

    char* converted_end = nullptr;
    errno = 0;
    const T value = ConvertTerminated(terminated, &converted_end, T{});
    if (converted_end != terminated + size)
    {
        return ErrorCode::InvalidArgument;
    }
    if (errno == ERANGE && (value == T{} || std::isinf(value)))
    {
        return ErrorCode::OutOfBounds;
    }
    out_value = value;
    return ErrorCode::Success;
}

#endif

template <typename T>
ErrorCode ParseFloatText(const char8* text, u64 size, T& out_value)
{
    if (size == 0)
    {
        return ErrorCode::InvalidArgument;
    }
    const char8* it = text;
    const char8* end = text + size;
    const bool is_negative = *it == '-';
    if (*it == '-' || *it == '+')
    {
        ++it;
    }
    T value{};
    if (IsText(it, end, "inf"))
    {
        value = std::numeric_limits<T>::infinity();
    }
    else if (IsText(it, end, "nan"))
    {
        value = std::numeric_limits<T>::quiet_NaN();
    }
    else
    {
        if (!IsDecimalNumber(it, end))
        {
            return ErrorCode::InvalidArgument;
        }
        const ErrorCode error = ConvertDecimalNumber(it, end, value);
        if (error != ErrorCode::Success)
        {
            return error;
        }
        if (std::isinf(value) || (value == T{} && !IsDecimalZero(it, end)))
        {
            return ErrorCode::OutOfBounds;
        }
    }
    out_value = is_negative ? -value : value;
    return ErrorCode::Success;
}

}  // namespace

Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::Impl::IntegerToString(u64 magnitude, bool is_negative, NumberSystemBase base,
                                                                               u64 min_digit_count, AllocatorBase* allocator)
{
    constexpr u64 k_max_digit_count = 64;
    OPAL_ASSERT(min_digit_count <= k_max_digit_count, "No integer has that many digits");

    char8 digits[k_max_digit_count];
    const std::to_chars_result result = std::to_chars(digits, digits + k_max_digit_count, magnitude, static_cast<int>(base));
    const u64 digit_count = static_cast<u64>(result.ptr - digits);

    char8 text[k_max_digit_count + 1];
    u64 size = 0;
    if (is_negative)
    {
        text[size++] = '-';
    }
    for (u64 i = digit_count; i < min_digit_count; ++i)
    {
        text[size++] = '0';
    }
    for (u64 i = 0; i < digit_count; ++i)
    {
        const char8 digit = digits[i];
        text[size++] = digit >= 'a' && digit <= 'z' ? static_cast<char8>(digit - 'a' + 'A') : digit;
    }
    return StringUtf8::Create(text, size, allocator);
}

Opal::Expected<Opal::StringUtf8, Opal::ErrorCode> Opal::Impl::FloatToString(f64 value, i32 decimal_points, AllocatorBase* allocator)
{
    if (std::isnan(value))
    {
        return StringUtf8::Create("nan", allocator);
    }
    if (std::isinf(value))
    {
        return StringUtf8::Create(value < 0 ? "-inf" : "inf", allocator);
    }

    constexpr u64 k_default_decimal_points = 6;
    constexpr u64 k_max_size_before_decimals = 311;
    constexpr u64 k_stack_size = 384;

    const u64 precision = decimal_points < 0 ? k_default_decimal_points : static_cast<u64>(decimal_points);
    const u64 max_size = k_max_size_before_decimals + precision;
    if (max_size <= k_stack_size)
    {
        char8 text[k_stack_size];
        const std::to_chars_result result =
            std::to_chars(text, text + k_stack_size, value, std::chars_format::fixed, static_cast<int>(precision));
        OPAL_ASSERT(result.ec == std::errc{}, "A fixed size was enough for any value");
        return StringUtf8::Create(text, static_cast<u64>(result.ptr - text), allocator);
    }

    Expected<StringUtf8, ErrorCode> text = StringUtf8::Create(max_size, char8{0}, allocator);
    if (!text.HasValue()) [[unlikely]]
    {
        return text;
    }
    char8* buffer = text->GetData();
    const std::to_chars_result result =
        std::to_chars(buffer, buffer + max_size, value, std::chars_format::fixed, static_cast<int>(precision));
    OPAL_ASSERT(result.ec == std::errc{}, "The size was computed to be enough for any value");
    (void)text->Resize(static_cast<u64>(result.ptr - buffer));
    return text;
}

Opal::ErrorCode Opal::Impl::ParseInteger(const char8* text, u64 size, i32 base, u64& out_magnitude, bool& out_is_negative)
{
    if (size == 0 || (base != 0 && (base < 2 || base > 36)))
    {
        return ErrorCode::InvalidArgument;
    }
    const char8* it = text;
    const char8* end = text + size;
    out_is_negative = *it == '-';
    if (*it == '-' || *it == '+')
    {
        ++it;
    }
    const bool has_hex_prefix = end - it >= 2 && it[0] == '0' && (it[1] == 'x' || it[1] == 'X');
    if (has_hex_prefix && (base == 0 || base == 16))
    {
        base = 16;
        it += 2;
    }
    else if (base == 0)
    {
        base = it != end && *it == '0' ? 8 : 10;
    }
    out_magnitude = 0;
    const std::from_chars_result result = std::from_chars(it, end, out_magnitude, base);
    if (result.ec == std::errc::invalid_argument || result.ptr != end)
    {
        return ErrorCode::InvalidArgument;
    }
    return result.ec == std::errc{} ? ErrorCode::Success : ErrorCode::OutOfBounds;
}

Opal::ErrorCode Opal::Impl::ParseFloat(const char8* text, u64 size, f32& out_value)
{
    return ParseFloatText(text, size, out_value);
}

Opal::ErrorCode Opal::Impl::ParseFloat(const char8* text, u64 size, f64& out_value)
{
    return ParseFloatText(text, size, out_value);
}
