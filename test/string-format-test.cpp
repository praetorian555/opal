#include <limits>

#include "test-helpers.h"

#include "opal/allocator.h"
#include "opal/container/string-format.h"

using namespace Opal;

namespace
{

// A string literal as a template argument, so a test can ask whether a format string would compile.
template <u64 N>
struct Literal
{
    consteval Literal(const char8 (&text)[N])
    {
        for (u64 i = 0; i < N; ++i)
        {
            m_text[i] = text[i];
        }
    }
    char8 m_text[N];
};

template <Literal Text, typename... Args>
concept CompilesAsFormat = requires { typename std::integral_constant<bool, (FormatString<Args...>(Text.m_text), true)>; };

template <typename... Args>
StringUtf8 Formatted(FormatString<Args...> fmt, const Args&... args)
{
    return Format(fmt, args...).GetValue();
}

// Takes its arguments the way a logging function does, so their types are deduced differently from Format's own.
template <typename... Args>
StringUtf8 FormattedThroughForwarding(FormatString<Args...> fmt, Args&&... args)
{
    return Format(fmt, args...).GetValue();
}

// Remembers whether it was ever handed no data to read from.
struct NullDataSink final : FormatSink
{
    ErrorCode Append(const char8* data, u64) override
    {
        m_was_given_null_data = m_was_given_null_data || data == nullptr;
        return ErrorCode::Success;
    }
    using FormatSink::Append;

    bool m_was_given_null_data = false;
};

struct Point
{
    i32 x = 0;
    i32 y = 0;
};

}  // namespace

template <>
struct Opal::Formatter<Point>
{
    constexpr bool Parse(const char8* begin, const char8* end) { return begin == end; }
    ErrorCode Format(FormatSink& sink, const Point& point) const { return AppendFormat(sink, "({}, {})", point.x, point.y); }
};

TEST_CASE("Format basic string", "[StringFormat]")
{
    Expected<StringUtf8, ErrorCode> result = Format("hello {}", "world");
    REQUIRE(result.HasValue());
    REQUIRE(result.GetValue() == "hello world");
}

TEST_CASE("Format takes text through a function that forwards its arguments", "[StringFormat]")
{
    REQUIRE(FormattedThroughForwarding("{} {}", "hello", "world") == "hello world");
    char8 array[] = "array";
    REQUIRE(FormattedThroughForwarding("{}", array) == "array");
    const char8 const_array[] = "const array";
    REQUIRE(FormattedThroughForwarding("{}", const_array) == "const array");
    const char8* pointer = "pointer";
    REQUIRE(FormattedThroughForwarding("{}", pointer) == "pointer");
    REQUIRE(FormattedThroughForwarding("{:>7}|{:.2}", "right", "cut") == "  right|cu");
}

TEST_CASE("A sink is never given null data", "[StringFormat]")
{
    NullDataSink sink;
    const char8* no_text = nullptr;
    REQUIRE(AppendFormat(sink, "{}{:5}{:c}{}{}", no_text, no_text, 65, StringViewUtf8(), 7) == ErrorCode::Success);
    REQUIRE(sink.Append(StringViewUtf8()) == ErrorCode::Success);
    REQUIRE_FALSE(sink.m_was_given_null_data);
}

TEST_CASE("Format no args", "[StringFormat]")
{
    REQUIRE(Formatted("literal") == "literal");
    REQUIRE(Formatted("").IsEmpty());
}

TEST_CASE("Format escapes braces", "[StringFormat]")
{
    REQUIRE(Formatted("{{}}") == "{}");
    REQUIRE(Formatted("a{{b}}c{}", 1) == "a{b}c1");
    REQUIRE(Formatted("{}{{{}}}", 1, 2) == "1{2}");
}

TEST_CASE("AppendFormat to existing string", "[StringFormat]")
{
    StringUtf8 str("prefix: ");
    REQUIRE(AppendFormat(str, "value={}", 99) == ErrorCode::Success);
    REQUIRE(str == "prefix: value=99");
}

TEST_CASE("Format integers", "[StringFormat]")
{
    SECTION("Every width and sign")
    {
        REQUIRE(Formatted("{} {} {} {}", i8{-8}, i16{-16}, i32{-32}, i64{-64}) == "-8 -16 -32 -64");
        REQUIRE(Formatted("{} {} {} {}", u8{8}, u16{16}, u32{32}, u64{64}) == "8 16 32 64");
        REQUIRE(Formatted("{} {}", 7L, 7UL) == "7 7");
    }
    SECTION("The limits")
    {
        REQUIRE(Formatted("{}", std::numeric_limits<i64>::min()) == "-9223372036854775808");
        REQUIRE(Formatted("{}", std::numeric_limits<u64>::max()) == "18446744073709551615");
        REQUIRE(Formatted("{}", std::numeric_limits<i8>::min()) == "-128");
        REQUIRE(Formatted("{:#b}", std::numeric_limits<u64>::max()) ==
                "0b1111111111111111111111111111111111111111111111111111111111111111");
    }
    SECTION("Bases")
    {
        REQUIRE(Formatted("{:x} {:X} {:#x} {:#X}", 255, 255, 255, 255) == "ff FF 0xff 0XFF");
        REQUIRE(Formatted("{:b} {:#b} {:#B}", 5, 5, 5) == "101 0b101 0B101");
        REQUIRE(Formatted("{:o} {:#o} {:#o}", 15, 15, 0) == "17 017 0");
        REQUIRE(Formatted("{:d}", 12) == "12");
        REQUIRE(Formatted("{:#x}", -255) == "-0xff");
    }
    SECTION("Sign")
    {
        REQUIRE(Formatted("{:+} {:+} {: } {:-}", 42, -42, 42, 42) == "+42 -42  42 42");
    }
    SECTION("Width, fill and alignment")
    {
        REQUIRE(Formatted("{:5}|{:<5}|{:^6}|{:>5}", 42, 42, 42, 42) == "   42|42   |  42  |   42");
        REQUIRE(Formatted("{:*^7}", 42) == "**42***");
        REQUIRE(Formatted("{:2}", 12345) == "12345");
    }
    SECTION("Zero padding goes after the sign and prefix")
    {
        REQUIRE(Formatted("{:04d}", 42) == "0042");
        REQUIRE(Formatted("{:+06}", -42) == "-00042");
        REQUIRE(Formatted("{:#06x}", 255) == "0x00ff");
        REQUIRE(Formatted("{:<06}", 42) == "42    ");
    }
    SECTION("A code point")
    {
        REQUIRE(Formatted("{:c}", 65) == "A");
        REQUIRE(Formatted("{:c}", 0xE9) == "\xC3\xA9");
        REQUIRE(Formatted("{:c}", 0x1F600) == "\xF0\x9F\x98\x80");
        REQUIRE(Formatted("{:c}", 0xD800) == "\xEF\xBF\xBD");
        REQUIRE(Formatted("{:c}", -1) == "\xEF\xBF\xBD");
        REQUIRE(Formatted("{:<3c}|", 0xE9) == "\xC3\xA9  |");
    }
}

TEST_CASE("Format floating point", "[StringFormat]")
{
    SECTION("The shortest text that reads back the same")
    {
        REQUIRE(Formatted("{}", 0.1) == "0.1");
        REQUIRE(Formatted("{}", 3.14f) == "3.14");
        REQUIRE(Formatted("{}", 1e100) == "1e+100");
        REQUIRE(Formatted("{}", 2.0) == "2");
        REQUIRE(Formatted("{}", -0.0) == "-0");
    }
    SECTION("Fixed, scientific and general")
    {
        REQUIRE(Formatted("{:.2f}", 3.14159) == "3.14");
        REQUIRE(Formatted("{:f}", 1.5) == "1.500000");
        REQUIRE(Formatted("{:e}", 1234.5) == "1.234500e+03");
        REQUIRE(Formatted("{:E}", 1234.5) == "1.234500E+03");
        REQUIRE(Formatted("{:.3g}", 1234.5) == "1.23e+03");
        REQUIRE(Formatted("{:g}", 0.0001) == "0.0001");
        REQUIRE(Formatted("{:.17g}", 0.1) == "0.10000000000000001");
        REQUIRE(Formatted("{:.3}", 3.14159) == "3.14");
    }
    SECTION("Sign, width and zero padding")
    {
        REQUIRE(Formatted("{:+.1f}", 2.5) == "+2.5");
        REQUIRE(Formatted("{:08.2f}", -3.5) == "-0003.50");
        REQUIRE(Formatted("{:>8.2f}", 3.5) == "    3.50");
    }
    SECTION("Infinity and not a number")
    {
        const f64 infinity = std::numeric_limits<f64>::infinity();
        REQUIRE(Formatted("{} {} {}", infinity, -infinity, std::numeric_limits<f64>::quiet_NaN()) == "inf -inf nan");
        REQUIRE(Formatted("{:F}", infinity) == "INF");
        REQUIRE(Formatted("{:05}", infinity) == "  inf");
    }
    SECTION("The largest value at the longest precision fits")
    {
        const StringUtf8 text = Formatted("{:.512f}", std::numeric_limits<f64>::max());
        REQUIRE(text.GetSize() == 309 + 1 + 512);
    }
}

TEST_CASE("Format text", "[StringFormat]")
{
    const StringUtf8 owned("owned");
    const char8* null_text = nullptr;
    char8 mutable_text[] = "mutable";
    REQUIRE(Formatted("{} {} {} {}", "literal", owned, StringViewUtf8("view"), mutable_text) == "literal owned view mutable");
    REQUIRE(Formatted("[{}]", null_text) == "[]");
    REQUIRE(Formatted("{:>5}|{:<5}|{:^5}", "ab", "ab", "ab") == "   ab|ab   | ab  ");
    REQUIRE(Formatted("{:.3}", "abcdef") == "abc");
    REQUIRE(Formatted("{:s}", "s") == "s");

    SECTION("Width and precision count code points")
    {
        REQUIRE(Formatted("{:<3}|", "\xC3\xA9") == "\xC3\xA9  |");
        REQUIRE(Formatted("{:.1}", "\xC3\xA9" "a") == "\xC3\xA9");
    }
}

TEST_CASE("Format bool, char, pointers and error codes", "[StringFormat]")
{
    REQUIRE(Formatted("{} {}", true, false) == "true false");
    REQUIRE(Formatted("{:d} {:>6}", true, false) == "1  false");
    REQUIRE(Formatted("{}{:c}", 'a', 'b') == "ab");
    REQUIRE(Formatted("{:d} {:x}", 'A', 'A') == "65 41");
    REQUIRE(Formatted("{}", nullptr) == "0x0");
    const void* address = reinterpret_cast<const void*>(uintptr_t{0x1234});
    REQUIRE(Formatted("{} {:p}", address, address) == "0x1234 0x1234");
    REQUIRE(Formatted("{} {:>13}", ErrorCode::OutOfMemory, ErrorCode::Success) == "OutOfMemory       Success");
}

TEST_CASE("Format a type with a Formatter of its own", "[StringFormat]")
{
    REQUIRE(Formatted("at {}", Point{3, -4}) == "at (3, -4)");
}

TEST_CASE("FormatTo writes into a buffer", "[StringFormat]")
{
    char8 buffer[8] = {};

    SECTION("Text that fits")
    {
        const FormatToResult result = FormatTo(buffer, sizeof(buffer), "{}+{}", 1, 2);
        REQUIRE(result.error == ErrorCode::Success);
        REQUIRE(result.size == 3);
        REQUIRE(StringViewUtf8(buffer, result.size) == "1+2");
        REQUIRE(buffer[3] == 0);
    }
    SECTION("Text that does not fit is cut off")
    {
        const FormatToResult result = FormatTo(buffer, 4, "hello {}", 42);
        REQUIRE(result.error == ErrorCode::InsufficientSpace);
        REQUIRE(result.size == 4);
        REQUIRE(StringViewUtf8(buffer, 4) == "hell");
        REQUIRE(buffer[4] == 0);
    }
    SECTION("An empty buffer")
    {
        REQUIRE(FormatTo(buffer, 0, "").error == ErrorCode::Success);
        REQUIRE(FormatTo(buffer, 0, "x").error == ErrorCode::InsufficientSpace);
    }
    SECTION("Takes no memory")
    {
        NullAllocator null_allocator;
        ScopedDefaultAllocator no_memory(&null_allocator);
        const FormatToResult result = FormatTo(buffer, sizeof(buffer), "{:>7}", 1.5);
        REQUIRE(result.error == ErrorCode::Success);
        REQUIRE(StringViewUtf8(buffer, result.size) == "    1.5");
    }
}

TEST_CASE("Format strings are checked at compile time", "[StringFormat]")
{
    STATIC_REQUIRE(CompilesAsFormat<"{} and {}", i32, StringUtf8>);
    STATIC_REQUIRE(CompilesAsFormat<"{{}}">);
    STATIC_REQUIRE(CompilesAsFormat<"{:*^+010.3f}", f64>);

    SECTION("Fields and arguments have to match in number")
    {
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{}">);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{} {}", i32>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"", i32>);
    }
    SECTION("Braces have to match")
    {
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{", i32>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"}">);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:{}}", i32, i32>);
    }
    SECTION("Field numbers are not supported")
    {
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{0}", i32>);
    }
    SECTION("A spec has to suit its argument")
    {
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:.2}", i32>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:f}", i32>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:#f}", f64>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:.513f}", f64>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:x}", StringUtf8>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:+}", const char8*>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:+c}", i32>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:q}", i32>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:5", i32>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:L}", i32>);
        STATIC_REQUIRE_FALSE(CompilesAsFormat<"{:x}", Point>);
    }
    SECTION("A type needs a Formatter")
    {
        STATIC_REQUIRE(Formattable<i32>);
        STATIC_REQUIRE(Formattable<Point>);
        STATIC_REQUIRE_FALSE(Formattable<DynamicArray<i32>>);
    }
}

TEST_CASE("Format reports a failed allocation", "[StringFormat]")
{
    NullAllocator allocator;

    SECTION("With arguments")
    {
        ScopedDefaultAllocator pd(&allocator);
        // Long enough that the result cannot live in the string's inline storage.
        Expected<StringUtf8, ErrorCode> result = Format("{} and {}", "aaaaaaaaaaaaaaaaaaaaaaaa", "bbbbbbbbbbbbbbbbbbbbbbbb");
        REQUIRE(!result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("Without arguments")
    {
        ScopedDefaultAllocator pd(&allocator);
        Expected<StringUtf8, ErrorCode> result = Format("a literal long enough to need the heap");
        REQUIRE(!result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("AppendFormat stops at the first failure and leaves the string as it was")
    {
        StringUtf8 str(&allocator);
        REQUIRE(str.Append("kept") == ErrorCode::Success);
        REQUIRE(AppendFormat(str, "{} {} {}", "aaaaaaaaaaaaaaaa", "bbbbbbbbbbbbbbbb", "cccccccccccccccc") == ErrorCode::OutOfMemory);
        REQUIRE(str == "kept");
    }
}

TEST_CASE("Format on a given allocator", "[StringFormat]")
{
    MallocAllocator allocator;
    const AllocatorBase* given = &allocator;

    SECTION("With arguments")
    {
        Expected<StringUtf8, ErrorCode> result = Format(&allocator, "{} and {}", "aaaaaaaaaaaaaaaaaaaaaaaa", "bbbbbbbbbbbbbbbbbbbbbbbb");
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == "aaaaaaaaaaaaaaaaaaaaaaaa and bbbbbbbbbbbbbbbbbbbbbbbb");
        REQUIRE(&result.GetValue().GetAllocator() == given);
    }
    SECTION("Without arguments")
    {
        Expected<StringUtf8, ErrorCode> result = Format(&allocator, "a literal long enough to need the heap");
        REQUIRE(result.HasValue());
        REQUIRE(&result.GetValue().GetAllocator() == given);
    }
    SECTION("Takes nothing from the default allocator")
    {
        NullAllocator null_allocator;
        ScopedDefaultAllocator push_default(&null_allocator);
        Expected<StringUtf8, ErrorCode> result = Format(&allocator, "{} and {}", "aaaaaaaaaaaaaaaaaaaaaaaa", "bbbbbbbbbbbbbbbbbbbbbbbb");
        REQUIRE(result.HasValue());
    }
    SECTION("Reports a failed allocation of the given allocator")
    {
        NullAllocator null_allocator;
        Expected<StringUtf8, ErrorCode> result = Format(&null_allocator, "a literal long enough to need the heap");
        REQUIRE(!result.HasValue());
        REQUIRE(result.GetError() == ErrorCode::OutOfMemory);
    }
    SECTION("A null allocator means the default one")
    {
        Expected<StringUtf8, ErrorCode> result = Format(nullptr, "{}", 42);
        REQUIRE(result.HasValue());
        REQUIRE(&result.GetValue().GetAllocator() == GetDefaultAllocator());
        REQUIRE(&Format("{}", 42).GetValue().GetAllocator() == GetDefaultAllocator());
    }
}
