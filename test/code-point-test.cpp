#include "test-helpers.h"

#include "opal/container/dynamic-array.h"
#include "opal/container/string.h"

using namespace Opal;

namespace
{

using StringViewUtf16 = StringView<char16, EncodingUtf16LE<char16>>;
using StringViewUtf32 = StringView<uchar32, EncodingUtf32LE<uchar32>>;
using StringView1252 = StringView<char8, EncodingWindows1252>;

// "A", U+00E9 and U+1F600: one, two and four bytes in UTF-8.
const char8 k_mixed_utf8[] = "A\xC3\xA9\xF0\x9F\x98\x80";

template <typename StringClass>
concept HasCodePointBoundary = requires(const StringClass& str) { IsCodePointBoundary(str, u64{0}); };

template <typename StringClass>
DynamicArray<DecodedCodePoint> Collect(const StringClass& str)
{
    DynamicArray<DecodedCodePoint> result;
    for (const DecodedCodePoint& decoded : CodePoints(str))
    {
        OPAL_VERIFY(result.PushBack(decoded) == ErrorCode::Success, "Out of memory in a test");
    }
    return result;
}

bool Is(const DecodedCodePoint& decoded, u64 position, uchar32 code_point)
{
    return decoded.position == position && decoded.code_point == code_point;
}

}  // namespace

TEST_CASE("FindInvalidSequence", "[CodePoint]")
{
    SECTION("Well-formed UTF-8 has none")
    {
        REQUIRE(FindInvalidSequence(StringViewUtf8(k_mixed_utf8)) == k_null_opt);
        REQUIRE(IsWellFormed(StringViewUtf8(k_mixed_utf8)));
        REQUIRE(IsWellFormed(StringUtf8("plain ASCII")));
    }
    SECTION("Empty text is well formed")
    {
        REQUIRE(IsWellFormed(StringViewUtf8()));
        REQUIRE(IsWellFormed(StringUtf8()));
    }
    SECTION("A continuation byte on its own")
    {
        const StringViewUtf8 text("A\x80" "B");
        REQUIRE(FindInvalidSequence(text) == 1);
        REQUIRE_FALSE(IsWellFormed(text));
    }
    SECTION("A sequence cut short at the end")
    {
        REQUIRE(FindInvalidSequence(StringViewUtf8("AB\xF0\x9F\x98")) == 2);
    }
    SECTION("An overlong form")
    {
        REQUIRE(FindInvalidSequence(StringViewUtf8("ok\xC0\xAF")) == 2);
    }
    SECTION("A surrogate encoded in UTF-8")
    {
        REQUIRE(FindInvalidSequence(StringViewUtf8("\xED\xA0\x80")) == 0);
    }
    SECTION("The first of several")
    {
        REQUIRE(FindInvalidSequence(StringViewUtf8("\xC3\xA9x\xFFy\xFF")) == 3);
    }
    SECTION("UTF-16")
    {
        const char16 pair[] = {0x0041, 0xD83D, 0xDE00, 0x0042};
        REQUIRE(IsWellFormed(StringViewUtf16(pair, 4)));
        const char16 lone_low[] = {0x0041, 0xDE00, 0x0042};
        REQUIRE(FindInvalidSequence(StringViewUtf16(lone_low, 3)) == 1);
        const char16 high_at_end[] = {0x0041, 0xD83D};
        REQUIRE(FindInvalidSequence(StringViewUtf16(high_at_end, 2)) == 1);
    }
    SECTION("A code page byte with no character")
    {
        const char8 bytes[] = {'a', static_cast<char8>(0x81), 'b'};
        REQUIRE(FindInvalidSequence(StringView1252(bytes, 3)) == 1);
        const char8 euro[] = {static_cast<char8>(0x80)};
        REQUIRE(IsWellFormed(StringView1252(euro, 1)));
    }
}

TEST_CASE("CodePoints", "[CodePoint]")
{
    SECTION("Each code point with the position it starts at")
    {
        const DynamicArray<DecodedCodePoint> decoded = Collect(StringViewUtf8(k_mixed_utf8));
        REQUIRE(decoded.GetSize() == 3);
        REQUIRE(Is(*decoded[0], 0, U'A'));
        REQUIRE(Is(*decoded[1], 1, 0xE9));
        REQUIRE(Is(*decoded[2], 3, 0x1F600));
    }
    SECTION("Empty text has none")
    {
        REQUIRE(Collect(StringViewUtf8()).IsEmpty());
        REQUIRE(Collect(StringUtf8()).IsEmpty());
    }
    SECTION("A code unit that does not decode reads as U+FFFD and the walk goes on after it")
    {
        const DynamicArray<DecodedCodePoint> decoded = Collect(StringViewUtf8("A\x80\xFF" "B"));
        REQUIRE(decoded.GetSize() == 4);
        REQUIRE(Is(*decoded[0], 0, U'A'));
        REQUIRE(Is(*decoded[1], 1, 0xFFFD));
        REQUIRE(Is(*decoded[2], 2, 0xFFFD));
        REQUIRE(Is(*decoded[3], 3, U'B'));
    }
    SECTION("A sequence cut short at the end reads as one U+FFFD")
    {
        const DynamicArray<DecodedCodePoint> decoded = Collect(StringViewUtf8("A\xF0\x9F\x98"));
        REQUIRE(decoded.GetSize() == 2);
        REQUIRE(Is(*decoded[0], 0, U'A'));
        REQUIRE(Is(*decoded[1], 1, 0xFFFD));
    }
    SECTION("Reads the same as Transcode with replacement")
    {
        const StringViewUtf8 text("x\xC3\xA9\x80y\xE2\x82");
        DynamicArray<uchar32> expected;
        for (const DecodedCodePoint& decoded : CodePoints(text))
        {
            REQUIRE(expected.PushBack(decoded.code_point) == ErrorCode::Success);
        }
        String<uchar32, EncodingUtf32LE<uchar32>> transcoded;
        REQUIRE(Transcode(text, transcoded, InvalidSequencePolicy::Replace) == ErrorCode::Success);
        REQUIRE(transcoded.GetSize() == expected.GetSize());
        for (u64 i = 0; i < expected.GetSize(); ++i)
        {
            REQUIRE(transcoded.GetUnchecked(i) == expected.GetUnchecked(i));
        }
    }
    SECTION("UTF-16 counts positions in 16-bit units")
    {
        const char16 units[] = {0x0041, 0xD83D, 0xDE00, 0x0042};
        const DynamicArray<DecodedCodePoint> decoded = Collect(StringViewUtf16(units, 4));
        REQUIRE(decoded.GetSize() == 3);
        REQUIRE(Is(*decoded[0], 0, U'A'));
        REQUIRE(Is(*decoded[1], 1, 0x1F600));
        REQUIRE(Is(*decoded[2], 3, U'B'));
    }
    SECTION("Structured bindings and iterator steps")
    {
        u64 position_sum = 0;
        for (const auto [position, code_point] : CodePoints(StringViewUtf8(k_mixed_utf8)))
        {
            position_sum += position;
            REQUIRE(code_point != 0xFFFD);
        }
        REQUIRE(position_sum == 4);

        auto range = CodePoints(StringViewUtf8(k_mixed_utf8));
        auto it = range.begin();
        const auto first = it++;
        REQUIRE(first->code_point == U'A');
        REQUIRE(it->code_point == 0xE9);
        REQUIRE(++it != range.end());
        REQUIRE(++it == range.end());
    }
}

TEST_CASE("IsCodePointBoundary", "[CodePoint]")
{
    SECTION("UTF-8: every byte but a continuation byte")
    {
        const StringViewUtf8 text(k_mixed_utf8);
        REQUIRE(text.GetSize() == 7);
        const bool expected[] = {true, true, false, true, false, false, false, true};
        for (u64 pos = 0; pos <= text.GetSize(); ++pos)
        {
            INFO("Position " << pos);
            REQUIRE(IsCodePointBoundary(text, pos) == expected[pos]);
        }
    }
    SECTION("UTF-16: every unit but a low surrogate after a high one")
    {
        const char16 units[] = {0x0041, 0xD83D, 0xDE00, 0xDE00, 0x0042};
        const StringViewUtf16 text(units, 5);
        REQUIRE(IsCodePointBoundary(text, 0));
        REQUIRE(IsCodePointBoundary(text, 1));
        REQUIRE_FALSE(IsCodePointBoundary(text, 2));
        REQUIRE(IsCodePointBoundary(text, 3));
        REQUIRE(IsCodePointBoundary(text, 4));
        REQUIRE(IsCodePointBoundary(text, 5));
    }
    SECTION("UTF-32: every position")
    {
        const uchar32 units[] = {U'A', 0x1F600, U'B'};
        const StringViewUtf32 text(units, 3);
        for (u64 pos = 0; pos <= text.GetSize(); ++pos)
        {
            REQUIRE(IsCodePointBoundary(text, pos));
        }
    }
    SECTION("Works on an owning string")
    {
        const StringUtf8 text("\xC3\xA9");
        REQUIRE_FALSE(IsCodePointBoundary(text, 1));
    }
    SECTION("A position past the end is a contract violation")
    {
        REQUIRE_CONTRACT_VIOLATION((void)IsCodePointBoundary(StringViewUtf8("abc"), 4));
    }
    SECTION("Only for encodings where a boundary can be told from the code units")
    {
        STATIC_REQUIRE(HasCodePointBoundary<StringUtf8>);
        STATIC_REQUIRE(HasCodePointBoundary<StringViewUtf16>);
        STATIC_REQUIRE_FALSE(HasCodePointBoundary<StringLocale>);
        STATIC_REQUIRE_FALSE(HasCodePointBoundary<StringView1252>);
    }
}

TEST_CASE("ReverseCodeUnits reverses bytes, not characters", "[CodePoint]")
{
    StringUtf8 text("\xC3\xA9");
    text.ReverseCodeUnits();
    REQUIRE(text == "\xA9\xC3");
    REQUIRE_FALSE(IsWellFormed(text));
}
