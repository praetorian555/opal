#include "opal/container/string-format.h"

#include <charconv>
#include <cmath>
#include <string.h>

namespace
{

using namespace Opal;

constexpr u64 k_float_buffer_size = 1024;

u64 CountCodePoints(const char8* data, u64 size)
{
    u64 count = 0;
    for (u64 i = 0; i < size; ++i)
    {
        count += (static_cast<u8>(data[i]) & 0xC0) != 0x80 ? 1 : 0;
    }
    return count;
}

/** Bytes that hold the first `count` code points, or all of them when there are fewer. */
u64 PrefixOfCodePoints(const char8* data, u64 size, u64 count)
{
    u64 seen = 0;
    for (u64 i = 0; i < size; ++i)
    {
        if ((static_cast<u8>(data[i]) & 0xC0) != 0x80)
        {
            if (seen == count)
            {
                return i;
            }
            ++seen;
        }
    }
    return size;
}

/** Append a run that may be empty. An empty one may have no data to point at, so it is not passed on. */
ErrorCode AppendRun(FormatSink& sink, const char8* data, u64 size)
{
    return size != 0 ? sink.Append(data, size) : ErrorCode::Success;
}

/**
 * Write a prefix (a sign and the prefix of a base) and a body padded out to the spec's width. A number can be padded with zeros
 * between the two, when the spec asks for it and gives no alignment.
 */
ErrorCode WritePadded(FormatSink& sink, const FormatSpec& spec, char8 default_align, const char8* prefix, u64 prefix_size, const char8* body,
                      u64 body_size, u64 body_width, bool can_zero_pad)
{
    const u64 used = prefix_size + body_width;
    const u64 padding = spec.width > used ? spec.width - used : 0;
    if (padding == 0)
    {
        OPAL_TRY(AppendRun(sink, prefix, prefix_size));
        return AppendRun(sink, body, body_size);
    }
    if (can_zero_pad && spec.zero_pad && spec.align == 0)
    {
        OPAL_TRY(AppendRun(sink, prefix, prefix_size));
        OPAL_TRY(sink.AppendRepeated('0', padding));
        return AppendRun(sink, body, body_size);
    }
    const char8 align = spec.align != 0 ? spec.align : default_align;
    const u64 before = align == '<' ? 0 : (align == '>' ? padding : padding / 2);
    OPAL_TRY(sink.AppendRepeated(spec.fill, before));
    OPAL_TRY(AppendRun(sink, prefix, prefix_size));
    OPAL_TRY(AppendRun(sink, body, body_size));
    return sink.AppendRepeated(spec.fill, padding - before);
}

u64 SignOf(const FormatSpec& spec, bool is_negative, char8* out)
{
    if (is_negative)
    {
        out[0] = '-';
        return 1;
    }
    if (spec.sign == '+' || spec.sign == ' ')
    {
        out[0] = spec.sign;
        return 1;
    }
    return 0;
}

/** Encode a code point as UTF-8, or U+FFFD for one that is not a Unicode scalar value. */
u64 EncodeCodePoint(u64 code_point, char8* out)
{
    if (code_point > 0x10FFFF || (code_point >= 0xD800 && code_point <= 0xDFFF))
    {
        code_point = 0xFFFD;
    }
    if (code_point < 0x80)
    {
        out[0] = static_cast<char8>(code_point);
        return 1;
    }
    if (code_point < 0x800)
    {
        out[0] = static_cast<char8>(0xC0 | (code_point >> 6));
        out[1] = static_cast<char8>(0x80 | (code_point & 0x3F));
        return 2;
    }
    if (code_point < 0x10000)
    {
        out[0] = static_cast<char8>(0xE0 | (code_point >> 12));
        out[1] = static_cast<char8>(0x80 | ((code_point >> 6) & 0x3F));
        out[2] = static_cast<char8>(0x80 | (code_point & 0x3F));
        return 3;
    }
    out[0] = static_cast<char8>(0xF0 | (code_point >> 18));
    out[1] = static_cast<char8>(0x80 | ((code_point >> 12) & 0x3F));
    out[2] = static_cast<char8>(0x80 | ((code_point >> 6) & 0x3F));
    out[3] = static_cast<char8>(0x80 | (code_point & 0x3F));
    return 4;
}

template <typename FloatType>
ErrorCode FormatFloatOf(FormatSink& sink, const FormatSpec& spec, FloatType value)
{
    char8 prefix[1];
    const u64 prefix_size = SignOf(spec, std::signbit(value), prefix);
    const bool is_upper = spec.type == 'F' || spec.type == 'E' || spec.type == 'G';
    if (std::isnan(value) || std::isinf(value))
    {
        const char8* text = std::isnan(value) ? (is_upper ? "NAN" : "nan") : (is_upper ? "INF" : "inf");
        return WritePadded(sink, spec, '>', prefix, prefix_size, text, 3, 3, false);
    }

    char8 body[k_float_buffer_size];
    char8* const body_end = body + k_float_buffer_size;
    const FloatType magnitude = std::fabs(value);
    const int precision = spec.precision;
    std::to_chars_result result{};
    switch (spec.type)
    {
        case 'f':
        case 'F':
            result = std::to_chars(body, body_end, magnitude, std::chars_format::fixed, precision < 0 ? 6 : precision);
            break;
        case 'e':
        case 'E':
            result = std::to_chars(body, body_end, magnitude, std::chars_format::scientific, precision < 0 ? 6 : precision);
            break;
        case 'g':
        case 'G':
            result = std::to_chars(body, body_end, magnitude, std::chars_format::general, precision < 0 ? 6 : precision);
            break;
        default:
            result = precision < 0 ? std::to_chars(body, body_end, magnitude)
                                   : std::to_chars(body, body_end, magnitude, std::chars_format::general, precision);
            break;
    }
    OPAL_VERIFY(result.ec == std::errc{}, "The precision is capped so that the digits fit");
    const u64 body_size = static_cast<u64>(result.ptr - body);
    if (is_upper)
    {
        for (u64 i = 0; i < body_size; ++i)
        {
            body[i] = body[i] == 'e' ? 'E' : body[i];
        }
    }
    return WritePadded(sink, spec, '>', prefix, prefix_size, body, body_size, body_size, true);
}

}  // namespace

Opal::ErrorCode Opal::FormatSink::AppendRepeated(char8 code_unit, u64 count)
{
    char8 run[64];
    memset(run, code_unit, sizeof(run));
    while (count > 0)
    {
        const u64 step = count < sizeof(run) ? count : sizeof(run);
        OPAL_TRY(Append(run, step));
        count -= step;
    }
    return ErrorCode::Success;
}

Opal::ErrorCode Opal::Impl::FormatInteger(FormatSink& sink, const FormatSpec& spec, u64 magnitude, bool is_negative)
{
    if (spec.type == 'c')
    {
        char8 encoded[4];
        const u64 size = EncodeCodePoint(is_negative ? 0xFFFD : magnitude, encoded);
        return WritePadded(sink, spec, '<', nullptr, 0, encoded, size, 1, false);
    }

    u64 base = 10;
    const char8* digit_chars = "0123456789abcdef";
    const char8* base_prefix = "";
    switch (spec.type)
    {
        case 'x':
            base = 16;
            base_prefix = "0x";
            break;
        case 'X':
            base = 16;
            digit_chars = "0123456789ABCDEF";
            base_prefix = "0X";
            break;
        case 'b':
            base = 2;
            base_prefix = "0b";
            break;
        case 'B':
            base = 2;
            base_prefix = "0B";
            break;
        case 'o':
            base = 8;
            base_prefix = magnitude != 0 ? "0" : "";
            break;
        default:
            break;
    }

    char8 digits[64];
    char8* const digits_end = digits + sizeof(digits);
    char8* first = digits_end;
    do
    {
        *--first = digit_chars[magnitude % base];
        magnitude /= base;
    } while (magnitude != 0);

    char8 prefix[3];
    u64 prefix_size = SignOf(spec, is_negative, prefix);
    if (spec.alternate)
    {
        for (; *base_prefix != 0; ++base_prefix)
        {
            prefix[prefix_size++] = *base_prefix;
        }
    }
    const u64 body_size = static_cast<u64>(digits_end - first);
    return WritePadded(sink, spec, '>', prefix, prefix_size, first, body_size, body_size, true);
}

Opal::ErrorCode Opal::Impl::FormatFloat(FormatSink& sink, const FormatSpec& spec, f32 value)
{
    return FormatFloatOf(sink, spec, value);
}

Opal::ErrorCode Opal::Impl::FormatFloat(FormatSink& sink, const FormatSpec& spec, f64 value)
{
    return FormatFloatOf(sink, spec, value);
}

Opal::ErrorCode Opal::Impl::FormatText(FormatSink& sink, const FormatSpec& spec, const char8* data, u64 size)
{
    if (spec.precision >= 0)
    {
        size = PrefixOfCodePoints(data, size, static_cast<u64>(spec.precision));
    }
    const u64 width = spec.width != 0 ? CountCodePoints(data, size) : size;
    return WritePadded(sink, spec, '<', nullptr, 0, data, size, width, false);
}

Opal::ErrorCode Opal::Impl::FormatPointer(FormatSink& sink, const FormatSpec& spec, u64 address)
{
    FormatSpec hex = spec;
    hex.type = 'x';
    hex.alternate = true;
    return FormatInteger(sink, hex, address, false);
}

Opal::ErrorCode Opal::Impl::CopyFormatLiteral(FormatSink& sink, const char8*& cursor, const char8* end)
{
    const char8* run = cursor;
    while (cursor < end)
    {
        const char8 code_unit = *cursor;
        if (code_unit != '{' && code_unit != '}')
        {
            ++cursor;
            continue;
        }
        OPAL_TRY(sink.Append(run, static_cast<u64>(cursor - run)));
        if (cursor + 1 < end && cursor[1] == code_unit)
        {
            // "{{" or "}}": the second brace starts the next run.
            run = cursor + 1;
            cursor += 2;
            continue;
        }
        while (*cursor != '}')
        {
            ++cursor;
        }
        ++cursor;
        return ErrorCode::Success;
    }
    return sink.Append(run, static_cast<u64>(cursor - run));
}

Opal::ErrorCode Opal::Impl::BufferFormatSink::Append(const char8* data, u64 size)
{
    const u64 room = m_capacity - m_size;
    const u64 copied = size < room ? size : room;
    if (copied != 0)
    {
        memcpy(m_buffer + m_size, data, copied);
        m_size += copied;
    }
    return copied == size ? ErrorCode::Success : ErrorCode::InsufficientSpace;
}
