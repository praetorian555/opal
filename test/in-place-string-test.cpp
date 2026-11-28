#include "test-helpers.h"

#include <string.h>

#include "opal/common.h"
#include "opal/container/hash-map.h"
#include "opal/container/in-place-string.h"
#include "opal/container/string-format.h"
#include "opal/container/string.h"

using namespace Opal;

namespace
{

u64 TakesView(StringViewUtf8 view)
{
    return view.GetSize();
}

struct Named
{
    InPlaceStringUtf8<15> name;
    i32 value = 0;
};

}  // namespace

static_assert(IsPOD<InPlaceStringUtf8<15>>);
static_assert(sizeof(InPlaceStringUtf8<15>) == 17);
static_assert(sizeof(InPlaceStringUtf8<30>) == 32);
static_assert(!Constructible<const char8 (&)[6], InPlaceStringUtf8<3>>, "A literal longer than the capacity does not compile");
static_assert(IsPOD<InPlaceStringWide<15>>);
static_assert(sizeof(InPlaceStringWide<15>) == 34);
static_assert(sizeof(InPlaceStringUtf32<3>) == 20);
static_assert(!Constructible<const char16 (&)[4], InPlaceStringWide<2>>, "A literal longer than the capacity does not compile");

TEST_CASE("Construction", "[InPlaceString]")
{
    SECTION("Default is empty and terminated")
    {
        InPlaceStringUtf8<8> text;
        REQUIRE(text.IsEmpty());
        REQUIRE(text.GetSize() == 0);
        REQUIRE(text.GetData()[0] == '\0');
        REQUIRE(InPlaceStringUtf8<8>::GetCapacity() == 8);
    }
    SECTION("From a literal that fills it")
    {
        InPlaceStringUtf8<5> text = "hello";
        REQUIRE(text == "hello");
        REQUIRE(text.GetSize() == 5);
        REQUIRE(text.GetData()[5] == 0);
    }
    SECTION("A literal ends at its first null")
    {
        const char8 literal[] = {'a', 'b', '\0', 'c'};
        InPlaceStringUtf8<8> text = literal;
        REQUIRE(text == "ab");
    }
    SECTION("Create")
    {
        Expected<InPlaceStringUtf8<4>, ErrorCode> fits = InPlaceStringUtf8<4>::Create(StringViewUtf8("abcd"));
        REQUIRE(fits.HasValue());
        REQUIRE(fits.GetValue() == "abcd");

        Expected<InPlaceStringUtf8<4>, ErrorCode> too_long = InPlaceStringUtf8<4>::Create(StringViewUtf8("abcde"));
        REQUIRE(too_long.GetError() == ErrorCode::InsufficientSpace);
    }
}

TEST_CASE("Copies like plain data", "[InPlaceString]")
{
    Named original{.name = "first", .value = 1};
    Named copy = original;
    REQUIRE(copy.name.Assign(StringViewUtf8("second")) == ErrorCode::Success);
    REQUIRE(original.name == "first");
    REQUIRE(copy.name == "second");

    Expected<InPlaceStringUtf8<15>, ErrorCode> cloned = Clone(original.name);
    REQUIRE(cloned.HasValue());
    REQUIRE(cloned.GetValue() == "first");
}

TEST_CASE("Modification", "[InPlaceString]")
{
    InPlaceStringUtf8<6> text = "abc";

    SECTION("Append")
    {
        REQUIRE(text.Append(StringViewUtf8("de")) == ErrorCode::Success);
        REQUIRE(text.Append('f') == ErrorCode::Success);
        REQUIRE(text == "abcdef");
        REQUIRE(text.GetData()[6] == '\0');
    }
    SECTION("Append that does not fit changes nothing")
    {
        REQUIRE(text.Append(StringViewUtf8("defg")) == ErrorCode::InsufficientSpace);
        REQUIRE(text == "abc");
        REQUIRE(text.Append(StringViewUtf8("def")) == ErrorCode::Success);
        REQUIRE(text.Append('g') == ErrorCode::InsufficientSpace);
        REQUIRE(text == "abcdef");
    }
    SECTION("Append its own text")
    {
        REQUIRE(text.Append(text.GetView()) == ErrorCode::Success);
        REQUIRE(text == "abcabc");
    }
    SECTION("Assign")
    {
        REQUIRE(text.Assign(StringViewUtf8("xy")) == ErrorCode::Success);
        REQUIRE(text == "xy");
        REQUIRE(text.GetData()[2] == '\0');
        REQUIRE(text.Assign(StringViewUtf8("toolong")) == ErrorCode::InsufficientSpace);
        REQUIRE(text == "xy");
    }
    SECTION("Assign part of its own text")
    {
        REQUIRE(text.Assign(StringViewUtf8(text.GetData() + 1, 2)) == ErrorCode::Success);
        REQUIRE(text == "bc");
    }
    SECTION("Clear")
    {
        text.Clear();
        REQUIRE(text.IsEmpty());
        REQUIRE(text.GetData()[0] == '\0');
    }
}

TEST_CASE("Access", "[InPlaceString]")
{
    InPlaceStringUtf8<8> text = "abc";
    REQUIRE(*text[1] == 'b');
    REQUIRE(text[3].GetError() == ErrorCode::OutOfBounds);
    REQUIRE(text.GetUnchecked(2) == 'c');
    REQUIRE(*text.Front() == 'a');
    REQUIRE(*text.Back() == 'c');
    *text[0] = 'x';
    REQUIRE(text == "xbc");

    InPlaceStringUtf8<8> empty;
    REQUIRE(empty.Front().GetError() == ErrorCode::OutOfBounds);
    REQUIRE(empty.Back().GetError() == ErrorCode::OutOfBounds);

    u64 count = 0;
    for (const char8 code_unit : text)
    {
        (void)code_unit;
        ++count;
    }
    REQUIRE(count == 3);
}

TEST_CASE("Comparison and views", "[InPlaceString]")
{
    const InPlaceStringUtf8<8> text = "abc";
    REQUIRE(text == InPlaceStringUtf8<8>("abc"));
    REQUIRE(text != InPlaceStringUtf8<8>("abd"));
    REQUIRE(text == StringViewUtf8("abc"));
    REQUIRE(StringViewUtf8("abc") == text);
    REQUIRE(text != "ab");
    REQUIRE(TakesView(text) == 3);
    REQUIRE(StringViewUtf8(text.GetData()) == text.GetView());
}

TEST_CASE("Formatting", "[InPlaceString]")
{
    SECTION("Appends formatted text")
    {
        InPlaceStringUtf8<16> text = "fps ";
        REQUIRE(AppendFormat(text, "{} at {:.1f}", 60, 16.5) == ErrorCode::Success);
        REQUIRE(text == "fps 60 at 16.5");
        REQUIRE(text.GetData()[text.GetSize()] == '\0');
    }
    SECTION("Text that does not fit is cut and reported")
    {
        InPlaceStringUtf8<8> text = "id ";
        REQUIRE(AppendFormat(text, "{}", 1234567890) == ErrorCode::InsufficientSpace);
        REQUIRE(text == "id 12345");
    }
    SECTION("A cut never ends inside a code point")
    {
        // "\xC3\xA9" is U+00E9 and "\xE2\x82\xAC" is U+20AC, two and three code units.
        InPlaceStringUtf8<4> two = "abc";
        REQUIRE(AppendFormat(two, "{}", StringViewUtf8("\xC3\xA9")) == ErrorCode::InsufficientSpace);
        REQUIRE(two == "abc");

        InPlaceStringUtf8<4> three = "ab";
        REQUIRE(AppendFormat(three, "{}", StringViewUtf8("\xE2\x82\xAC")) == ErrorCode::InsufficientSpace);
        REQUIRE(three == "ab");

        InPlaceStringUtf8<5> fits = "ab";
        REQUIRE(AppendFormat(fits, "{}", StringViewUtf8("\xE2\x82\xAC")) == ErrorCode::Success);
        REQUIRE(fits.GetSize() == 5);
    }
    SECTION("Is an argument to formatting")
    {
        const InPlaceStringUtf8<8> name = "opal";
        Expected<StringUtf8, ErrorCode> text = Format("[{:>6}]", name);
        REQUIRE(text.HasValue());
        REQUIRE(text.GetValue() == "[  opal]");
    }
}

TEST_CASE("Hash map key", "[InPlaceString]")
{
    HashMap<InPlaceStringUtf8<16>, i32> map;
    InPlaceStringUtf8<16> key = "first";
    REQUIRE(map.Insert(key, 1) == ErrorCode::Success);
    REQUIRE(map.Insert(InPlaceStringUtf8<16>("second"), 2) == ErrorCode::Success);

    InPlaceStringUtf8<16> same = "first-longer";
    REQUIRE(same.Assign(StringViewUtf8("first")) == ErrorCode::Success);
    REQUIRE(*map.GetValue(same) == 1);
    REQUIRE(*map.GetValue(StringViewUtf8("second")) == 2);
}

TEST_CASE("Other encodings", "[InPlaceString]")
{
    const char16 wide_literal[] = {'a', 'b', 0};
    const char16 wide_more[] = {'c', 'd', 'e', 0};

    SECTION("Wide text")
    {
        InPlaceStringWide<4> text = wide_literal;
        REQUIRE(text.GetSize() == 2);
        REQUIRE(text == StringViewWide(wide_literal));
        REQUIRE(text.Append(StringViewWide(wide_more)) == ErrorCode::InsufficientSpace);
        REQUIRE(text.Append(static_cast<char16>('c')) == ErrorCode::Success);
        REQUIRE(text.Append(StringViewWide(wide_more, 1)) == ErrorCode::Success);
        REQUIRE(text.GetSize() == 4);
        REQUIRE(text.GetData()[4] == 0);
        REQUIRE(*text.Back() == 'c');
    }
    SECTION("Transcodes like any string")
    {
        const InPlaceStringWide<8> text = wide_more;
        StringUtf8 utf8;
        REQUIRE(Transcode(text, utf8) == ErrorCode::Success);
        REQUIRE(utf8 == "cde");
    }
    SECTION("UTF-32 text")
    {
        const uchar32 literal[] = {0x20AC, 'x', 0};
        Expected<InPlaceStringUtf32<2>, ErrorCode> text = InPlaceStringUtf32<2>::Create(StringViewUtf32(literal));
        REQUIRE(text.HasValue());
        REQUIRE(*text.GetValue()[0] == 0x20AC);
        REQUIRE(InPlaceStringUtf32<1>::Create(StringViewUtf32(literal)).GetError() == ErrorCode::InsufficientSpace);
    }
    SECTION("Wide hash map key")
    {
        HashMap<InPlaceStringWide<8>, i32> map;
        REQUIRE(map.Insert(InPlaceStringWide<8>(wide_literal), 7) == ErrorCode::Success);
        REQUIRE(*map.GetValue(StringViewWide(wide_literal)) == 7);
    }
}

TEST_CASE("String helpers on an InPlaceString", "[InPlaceString]")
{
    SECTION("ASCII case")
    {
        InPlaceStringUtf8<16> text = "Mixed Case";
        ToAsciiLower(text);
        REQUIRE(text == "mixed case");
        ToAsciiUpper(text);
        REQUIRE(text == "MIXED CASE");
    }
    SECTION("Joining into it takes no memory")
    {
        InPlaceStringUtf8<16> text = "v=";
        REQUIRE(AppendJoined(text, {"1", "2", "3"}, ".") == ErrorCode::Success);
        REQUIRE(text == "v=1.2.3");
        REQUIRE(AppendJoined(text, {"too", "long", "to fit"}, ".") == ErrorCode::InsufficientSpace);
        REQUIRE(text == "v=1.2.3");
    }
    SECTION("Joining InPlaceStrings")
    {
        const InPlaceStringUtf8<8> parts[] = {"ab", "cd"};
        Expected<StringUtf8, ErrorCode> joined = Join(parts, "-");
        REQUIRE(joined.HasValue());
        REQUIRE(joined.GetValue() == "ab-cd");
    }
}

TEST_CASE("Filled by a C function", "[InPlaceString]")
{
    SECTION("SetSize takes what was written")
    {
        InPlaceStringUtf8<8> text;
        memcpy(text.GetData(), "abcdefgh", 8);
        text.SetSize(5);
        REQUIRE(text == "abcde");
        REQUIRE(text.GetData()[5] == 0);
        memcpy(text.GetData(), "abcdefgh", 8);
        text.SetSize(8);
        REQUIRE(text == "abcdefgh");
    }
    SECTION("SetSize past the capacity is a contract violation")
    {
        InPlaceStringUtf8<4> text;
        REQUIRE_CONTRACT_VIOLATION(text.SetSize(5));
    }
    SECTION("TruncateAtNull")
    {
        InPlaceStringUtf8<16> text = "stale text here";
        memcpy(text.GetData(), "new", 4);
        text.TruncateAtNull();
        REQUIRE(text == "new");

        InPlaceStringUtf8<4> full;
        memcpy(full.GetData(), "wxyz", 4);
        full.TruncateAtNull();
        REQUIRE(full == "wxyz");
    }
    SECTION("Wide")
    {
        InPlaceStringWide<4> text;
        text.GetData()[0] = 'h';
        text.GetData()[1] = 'i';
        text.GetData()[2] = 0;
        text.TruncateAtNull();
        REQUIRE(text.GetSize() == 2);
    }
}
