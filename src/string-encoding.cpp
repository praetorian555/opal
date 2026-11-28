#include "opal/container/string-encoding.h"

#include <limits.h>
#include <stdlib.h>
#include <string.h>
#include <uchar.h>
#include <wchar.h>

// Generated from the Unicode Consortium's mappings of the Windows code pages, as Python's cp1250, cp1251 and cp1252 codecs hold them.
const Opal::Impl::HighHalfTable Opal::Impl::g_windows_1250_table = {
    0x20AC, 0x0000, 0x201A, 0x0000, 0x201E, 0x2026, 0x2020, 0x2021, 0x0000, 0x2030, 0x0160, 0x2039, 0x015A, 0x0164, 0x017D, 0x0179,
    0x0000, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x0000, 0x2122, 0x0161, 0x203A, 0x015B, 0x0165, 0x017E, 0x017A,
    0x00A0, 0x02C7, 0x02D8, 0x0141, 0x00A4, 0x0104, 0x00A6, 0x00A7, 0x00A8, 0x00A9, 0x015E, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x017B,
    0x00B0, 0x00B1, 0x02DB, 0x0142, 0x00B4, 0x00B5, 0x00B6, 0x00B7, 0x00B8, 0x0105, 0x015F, 0x00BB, 0x013D, 0x02DD, 0x013E, 0x017C,
    0x0154, 0x00C1, 0x00C2, 0x0102, 0x00C4, 0x0139, 0x0106, 0x00C7, 0x010C, 0x00C9, 0x0118, 0x00CB, 0x011A, 0x00CD, 0x00CE, 0x010E,
    0x0110, 0x0143, 0x0147, 0x00D3, 0x00D4, 0x0150, 0x00D6, 0x00D7, 0x0158, 0x016E, 0x00DA, 0x0170, 0x00DC, 0x00DD, 0x0162, 0x00DF,
    0x0155, 0x00E1, 0x00E2, 0x0103, 0x00E4, 0x013A, 0x0107, 0x00E7, 0x010D, 0x00E9, 0x0119, 0x00EB, 0x011B, 0x00ED, 0x00EE, 0x010F,
    0x0111, 0x0144, 0x0148, 0x00F3, 0x00F4, 0x0151, 0x00F6, 0x00F7, 0x0159, 0x016F, 0x00FA, 0x0171, 0x00FC, 0x00FD, 0x0163, 0x02D9,
};

const Opal::Impl::HighHalfTable Opal::Impl::g_windows_1251_table = {
    0x0402, 0x0403, 0x201A, 0x0453, 0x201E, 0x2026, 0x2020, 0x2021, 0x20AC, 0x2030, 0x0409, 0x2039, 0x040A, 0x040C, 0x040B, 0x040F,
    0x0452, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x0000, 0x2122, 0x0459, 0x203A, 0x045A, 0x045C, 0x045B, 0x045F,
    0x00A0, 0x040E, 0x045E, 0x0408, 0x00A4, 0x0490, 0x00A6, 0x00A7, 0x0401, 0x00A9, 0x0404, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x0407,
    0x00B0, 0x00B1, 0x0406, 0x0456, 0x0491, 0x00B5, 0x00B6, 0x00B7, 0x0451, 0x2116, 0x0454, 0x00BB, 0x0458, 0x0405, 0x0455, 0x0457,
    0x0410, 0x0411, 0x0412, 0x0413, 0x0414, 0x0415, 0x0416, 0x0417, 0x0418, 0x0419, 0x041A, 0x041B, 0x041C, 0x041D, 0x041E, 0x041F,
    0x0420, 0x0421, 0x0422, 0x0423, 0x0424, 0x0425, 0x0426, 0x0427, 0x0428, 0x0429, 0x042A, 0x042B, 0x042C, 0x042D, 0x042E, 0x042F,
    0x0430, 0x0431, 0x0432, 0x0433, 0x0434, 0x0435, 0x0436, 0x0437, 0x0438, 0x0439, 0x043A, 0x043B, 0x043C, 0x043D, 0x043E, 0x043F,
    0x0440, 0x0441, 0x0442, 0x0443, 0x0444, 0x0445, 0x0446, 0x0447, 0x0448, 0x0449, 0x044A, 0x044B, 0x044C, 0x044D, 0x044E, 0x044F,
};

const Opal::Impl::HighHalfTable Opal::Impl::g_windows_1252_table = {
    0x20AC, 0x0000, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021, 0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x0000, 0x017D, 0x0000,
    0x0000, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014, 0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x0000, 0x017E, 0x0178,
    0x00A0, 0x00A1, 0x00A2, 0x00A3, 0x00A4, 0x00A5, 0x00A6, 0x00A7, 0x00A8, 0x00A9, 0x00AA, 0x00AB, 0x00AC, 0x00AD, 0x00AE, 0x00AF,
    0x00B0, 0x00B1, 0x00B2, 0x00B3, 0x00B4, 0x00B5, 0x00B6, 0x00B7, 0x00B8, 0x00B9, 0x00BA, 0x00BB, 0x00BC, 0x00BD, 0x00BE, 0x00BF,
    0x00C0, 0x00C1, 0x00C2, 0x00C3, 0x00C4, 0x00C5, 0x00C6, 0x00C7, 0x00C8, 0x00C9, 0x00CA, 0x00CB, 0x00CC, 0x00CD, 0x00CE, 0x00CF,
    0x00D0, 0x00D1, 0x00D2, 0x00D3, 0x00D4, 0x00D5, 0x00D6, 0x00D7, 0x00D8, 0x00D9, 0x00DA, 0x00DB, 0x00DC, 0x00DD, 0x00DE, 0x00DF,
    0x00E0, 0x00E1, 0x00E2, 0x00E3, 0x00E4, 0x00E5, 0x00E6, 0x00E7, 0x00E8, 0x00E9, 0x00EA, 0x00EB, 0x00EC, 0x00ED, 0x00EE, 0x00EF,
    0x00F0, 0x00F1, 0x00F2, 0x00F3, 0x00F4, 0x00F5, 0x00F6, 0x00F7, 0x00F8, 0x00F9, 0x00FA, 0x00FB, 0x00FC, 0x00FD, 0x00FE, 0x00FF,
};

Opal::ErrorCode Opal::Impl::EncodeSingleByte(const HighHalfTable& table, uchar32 in_code_point, ArrayView<char8>& output)
{
    if (output.GetSize() == 0)
    {
        return ErrorCode::InsufficientSpace;
    }
    u32 byte = in_code_point < 0x80 ? in_code_point : 0x100;
    for (u32 i = 0; i < 128 && byte == 0x100; ++i)
    {
        byte = table[i] == in_code_point ? 0x80 + i : byte;
    }
    if (byte == 0x100)
    {
        return ErrorCode::InvalidArgument;
    }
    output.GetUnchecked(0) = static_cast<char8>(static_cast<u8>(byte));
    output = ArrayView<char8>(output.begin() + 1, output.end());
    return ErrorCode::Success;
}

Opal::ErrorCode Opal::Impl::DecodeSingleByte(const HighHalfTable& table, ArrayView<const char8>& input, uchar32& out_code_point)
{
    if (input.GetSize() == 0)
    {
        return ErrorCode::EndOfString;
    }
    const u8 byte = static_cast<u8>(input.GetUnchecked(0));
    const uchar32 code_point = byte < 0x80 ? byte : table[byte - 0x80];
    if (byte >= 0x80 && code_point == 0)
    {
        return ErrorCode::InvalidArgument;
    }
    out_code_point = code_point;
    input = ArrayView<const char8>(input.begin() + 1, input.end());
    return ErrorCode::Success;
}

namespace
{
#if defined(OPAL_PLATFORM_MACOS)
// macOS has no c32rtomb or mbrtoc32, but its wchar_t holds a UTF-32 code point in every locale, which the wide calls take.
size_t CodePointToMultiByte(char* output, char32_t code_point, mbstate_t* state)
{
    return wcrtomb(output, static_cast<wchar_t>(code_point), state);
}

size_t MultiByteToCodePoint(char32_t* output, const char* input, size_t size, mbstate_t* state)
{
    wchar_t wide = 0;
    const size_t count = mbrtowc(&wide, input, size, state);
    if (count <= size)
    {
        *output = static_cast<char32_t>(wide);
    }
    return count;
}
#else
size_t CodePointToMultiByte(char* output, char32_t code_point, mbstate_t* state)
{
    return c32rtomb(output, code_point, state);
}

size_t MultiByteToCodePoint(char32_t* output, const char* input, size_t size, mbstate_t* state)
{
    return mbrtoc32(output, input, size, state);
}
#endif
}  // namespace

Opal::EncodingLocale::EncodingLocale() : m_encoding_state(), m_decoding_state()
{
    OPAL_ASSERT(mbsinit(&m_encoding_state) != 0, "Encoding state is not initialized!");
    OPAL_ASSERT(mbsinit(&m_decoding_state) != 0, "Decoding state is not initialized!");
}

Opal::ErrorCode Opal::EncodingLocale::EncodeOne(CodePointType in_code_point, ArrayView<CodeUnitType>& output)
{
    CodeUnitType buffer[MB_LEN_MAX];
    const mbstate_t saved_state = m_encoding_state;
    const size_t count = CodePointToMultiByte(buffer, in_code_point, &m_encoding_state);
    if (count == static_cast<size_t>(-1))
    {
        m_encoding_state = saved_state;
        return ErrorCode::InvalidArgument;
    }
    if (count > output.GetSize())
    {
        m_encoding_state = saved_state;
        return ErrorCode::InsufficientSpace;
    }
    if (count > 0)
    {
        memcpy(output.GetData(), buffer, count);
        output = ArrayView<CodeUnitType>(output.begin() + static_cast<i64>(count), output.end());
    }
    return ErrorCode::Success;
}

Opal::ErrorCode Opal::EncodingLocale::DecodeOne(ArrayView<const CodeUnitType>& input, CodePointType& out_code_point)
{
    if (input.GetSize() == 0)
    {
        return ErrorCode::EndOfString;
    }
    const mbstate_t saved_state = m_decoding_state;
    const size_t count = MultiByteToCodePoint(&out_code_point, input.GetData(), input.GetSize(), &m_decoding_state);
    if (count == 0)
    {
        // We've just written null character
        input = ArrayView<const CodeUnitType>(input.begin() + 1, input.end());
        return ErrorCode::Success;
    }
    if (count == static_cast<size_t>(-1))
    {
        m_decoding_state = saved_state;
        return ErrorCode::InvalidArgument;
    }
    if (count == static_cast<size_t>(-2))
    {
        m_decoding_state = saved_state;
        return ErrorCode::IncompleteSequence;
    }
    if (count == static_cast<size_t>(-3))
    {
        return ErrorCode::Success;
    }
    input = ArrayView<const CodeUnitType>(input.begin() + static_cast<i64>(count), input.end());
    return ErrorCode::Success;
}
