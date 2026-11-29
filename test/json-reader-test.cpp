#include <cmath>
#include <limits>
#include <locale.h>
#include <string>

#include "test-helpers.h"

#include "opal/container/json-reader.h"
#include "opal/scope-guard.h"

using namespace Opal;

namespace
{
// Unwrap the success case, so the tests that are about the document stay about the document.
template <typename T>
JsonReader ParseOrFail(T&& input, AllocatorBase* allocator = nullptr)
{
    Expected<JsonReader, JsonParseError> result = JsonReader::Parse(std::forward<T>(input), allocator);
    REQUIRE(result.HasValue());
    return std::move(result).GetValue();
}
}  // namespace

// ------------------------------------------------------------------------------------------------
// Parse basics.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader parse null", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("null");
    REQUIRE(reader.GetRoot().IsNull());
}

TEST_CASE("JsonReader parse true", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("true");
    REQUIRE(reader.GetRoot().IsBool());
    REQUIRE(*reader.GetRoot().GetBool() == true);
}

TEST_CASE("JsonReader parse false", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("false");
    REQUIRE(reader.GetRoot().IsBool());
    REQUIRE(*reader.GetRoot().GetBool() == false);
}

TEST_CASE("JsonReader parse integer number", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("42");
    REQUIRE(reader.GetRoot().IsNumber());
    REQUIRE(*reader.GetRoot().GetNumber() == 42.0);
}

TEST_CASE("JsonReader parse negative number", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("-3.14");
    REQUIRE(reader.GetRoot().IsNumber());
    REQUIRE(*reader.GetRoot().GetNumber() == Catch::Approx(-3.14));
}

TEST_CASE("JsonReader parse exponent number", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("1.5e10");
    REQUIRE(*reader.GetRoot().GetNumber() == Catch::Approx(1.5e10));
}

TEST_CASE("JsonReader parse string", "[JsonReader]")
{
    JsonReader reader = ParseOrFail(R"("hello")");
    REQUIRE(reader.GetRoot().IsString());
    REQUIRE(*reader.GetRoot().GetString() == StringViewUtf8("hello"));
}

TEST_CASE("JsonReader parse string with escapes", "[JsonReader]")
{
    JsonReader reader = ParseOrFail(R"("hello\nworld")");
    REQUIRE(reader.GetRoot().IsString());
    REQUIRE(*reader.GetRoot().GetString() == StringViewUtf8("hello\nworld"));
}

TEST_CASE("JsonReader parse many short strings with escapes", "[JsonReader]")
{
    // Short enough to sit inside the string object, and enough of them for the reader's store of unescaped strings to grow.
    StringUtf8 input("[");
    for (i32 i = 0; i < 100; ++i)
    {
        REQUIRE(input.Append(i == 0 ? "" : ",") == ErrorCode::Success);
        REQUIRE(input.Append("\"a\\/") == ErrorCode::Success);
        REQUIRE(input.Append(static_cast<char8>('0' + i % 10)) == ErrorCode::Success);
        REQUIRE(input.Append("\"") == ErrorCode::Success);
    }
    REQUIRE(input.Append("]") == ErrorCode::Success);
    JsonReader reader = ParseOrFail(input);
    REQUIRE(reader.GetRoot().GetSize() == 100);
    for (u64 i = 0; i < 100; ++i)
    {
        const char8 expected[] = {'a', '/', static_cast<char8>('0' + i % 10)};
        REQUIRE(*reader.GetRoot()[i]->GetString() == StringViewUtf8(expected, 3));
    }
}

TEST_CASE("JsonReader parse string with unicode escape", "[JsonReader]")
{
    // \u0041 = 'A'
    JsonReader reader = ParseOrFail(R"("\u0041")");
    REQUIRE(*reader.GetRoot().GetString() == StringViewUtf8("A"));
}

TEST_CASE("JsonReader parse empty array", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("[]");
    REQUIRE(reader.GetRoot().IsArray());
    REQUIRE(reader.GetRoot().GetSize() == 0);
}

TEST_CASE("JsonReader parse array", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("[1, 2, 3]");
    const JsonValue& root = reader.GetRoot();
    REQUIRE(root.IsArray());
    REQUIRE(root.GetSize() == 3);
    REQUIRE(*root[0]->GetNumber() == 1.0);
    REQUIRE(*root[1]->GetNumber() == 2.0);
    REQUIRE(*root[2]->GetNumber() == 3.0);
}

TEST_CASE("JsonReader parse empty object", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("{}");
    REQUIRE(reader.GetRoot().IsObject());
    REQUIRE(reader.GetRoot().GetSize() == 0);
}

TEST_CASE("JsonReader parse object", "[JsonReader]")
{
    JsonReader reader = ParseOrFail(R"({"a": 1, "b": true})");
    const JsonValue& root = reader.GetRoot();
    REQUIRE(root.IsObject());
    REQUIRE(root.GetSize() == 2);
    REQUIRE(*root["a"]->GetNumber() == 1.0);
    REQUIRE(*root["b"]->GetBool() == true);
}

TEST_CASE("JsonReader parse nested structure", "[JsonReader]")
{
    JsonReader reader = ParseOrFail(R"({
        "players": [
            {"name": "Alice", "score": 100},
            {"name": "Bob", "score": 200}
        ]
    })");
    const JsonValue& root = reader.GetRoot();
    REQUIRE(*root.GetPath("players.0.name")->GetString() == StringViewUtf8("Alice"));
    REQUIRE(*root.GetPath("players.1.score")->GetNumber() == 200.0);
}

// ------------------------------------------------------------------------------------------------
// GetNumberAs.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader GetNumberAs", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("42");
    REQUIRE(*reader.GetRoot().GetNumberAs<i32>() == 42);
    REQUIRE(*reader.GetRoot().GetNumberAs<u64>() == 42);
}

// ------------------------------------------------------------------------------------------------
// GetPath.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader GetPath", "[JsonReader]")
{
    JsonReader reader = ParseOrFail(R"({
        "a": {"b": {"c": 42}}
    })");
    REQUIRE(*reader.GetRoot().GetPath("a.b.c")->GetNumber() == 42.0);
}

TEST_CASE("JsonReader GetPath with array index", "[JsonReader]")
{
    JsonReader reader = ParseOrFail(R"({
        "items": [10, 20, 30]
    })");
    REQUIRE(*reader.GetRoot().GetPath("items.1")->GetNumber() == 20.0);
}

// ------------------------------------------------------------------------------------------------
// Type queries.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader GetType", "[JsonReader]")
{
    REQUIRE(ParseOrFail("null").GetRoot().GetType() == JsonType::Null);
    REQUIRE(ParseOrFail("true").GetRoot().GetType() == JsonType::Bool);
    REQUIRE(ParseOrFail("1").GetRoot().GetType() == JsonType::Number);
    REQUIRE(ParseOrFail(R"("x")").GetRoot().GetType() == JsonType::String);
    REQUIRE(ParseOrFail("[]").GetRoot().GetType() == JsonType::Array);
    REQUIRE(ParseOrFail("{}").GetRoot().GetType() == JsonType::Object);
}

// ------------------------------------------------------------------------------------------------
// Type mismatch errors.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader type mismatch is reported", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("42");
    REQUIRE(reader.GetRoot().GetBool().GetError() == ErrorCode::TypeMismatch);
    REQUIRE(reader.GetRoot().GetString().GetError() == ErrorCode::TypeMismatch);
    REQUIRE(reader.GetRoot()[0].GetError() == ErrorCode::TypeMismatch);
    REQUIRE(reader.GetRoot()["key"].GetError() == ErrorCode::TypeMismatch);
    REQUIRE_CONTRACT_VIOLATION(reader.GetRoot().GetSize());
}

TEST_CASE("JsonReader array out of bounds is reported", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("[1]");
    REQUIRE(reader.GetRoot()[1].GetError() == ErrorCode::OutOfBounds);
}

TEST_CASE("JsonReader object missing key is reported", "[JsonReader]")
{
    JsonReader reader = ParseOrFail(R"({"a": 1})");
    REQUIRE(reader.GetRoot()["b"].GetError() == ErrorCode::NotFound);
}

// ------------------------------------------------------------------------------------------------
// Parse errors.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader parse error on invalid input", "[JsonReader]")
{
    REQUIRE(!JsonReader::Parse("").HasValue());
    REQUIRE(!JsonReader::Parse("{").HasValue());
    REQUIRE(!JsonReader::Parse("[1,]").HasValue());
    REQUIRE(!JsonReader::Parse("nul").HasValue());
    REQUIRE(JsonReader::Parse("nul").GetError().code == ErrorCode::InvalidArgument);
}

TEST_CASE("JsonReader reports a failed allocation while parsing", "[JsonReader]")
{
    NullAllocator allocator;

    SECTION("Array")
    {
        Expected<JsonReader, JsonParseError> result = JsonReader::Parse("[1,2,3]", &allocator);
        REQUIRE(!result.HasValue());
        REQUIRE(result.GetError().code == ErrorCode::OutOfMemory);
    }
    SECTION("Object")
    {
        Expected<JsonReader, JsonParseError> result = JsonReader::Parse(R"({"a":1})", &allocator);
        REQUIRE(!result.HasValue());
        REQUIRE(result.GetError().code == ErrorCode::OutOfMemory);
    }
    SECTION("Empty array")
    {
        Expected<JsonReader, JsonParseError> result = JsonReader::Parse("[]", &allocator);
        REQUIRE(!result.HasValue());
        REQUIRE(result.GetError().code == ErrorCode::OutOfMemory);
    }
}

TEST_CASE("JsonReader survives being moved", "[JsonReader]")
{
    // The document is short enough to live in the string's inline storage, which is where the parsed views point.
    // Moving the reader used to relocate those characters out from under them.
    auto MakeReader = []()
    {
        Expected<JsonReader, JsonParseError> parsed = JsonReader::Parse(StringUtf8(R"({"a": 1, "b": true})"));
        REQUIRE(parsed.HasValue());
        return std::move(parsed).GetValue();
    };

    JsonReader reader = MakeReader();
    JsonReader moved = std::move(reader);
    JsonReader moved_again = std::move(moved);

    const JsonValue& root = moved_again.GetRoot();
    REQUIRE(root.IsObject());
    REQUIRE(root.GetSize() == 2);
    REQUIRE(*root["a"]->GetNumber() == 1.0);
    REQUIRE(*root["b"]->GetBool() == true);
}

TEST_CASE("JsonReader parse error has line and column", "[JsonReader]")
{
    Expected<JsonReader, JsonParseError> result = JsonReader::Parse("{\n  \"a\": }");
    REQUIRE(!result.HasValue());
    REQUIRE(result.GetError().line == 2);
    // The message outlives the parser and the input, so it is still readable here.
    REQUIRE(result.GetError().GetMessage() != nullptr);
    REQUIRE(result.GetError().GetMessage()[0] != '\0');
}


// ------------------------------------------------------------------------------------------------
// Array iteration.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader array range-for", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("[10, 20, 30]");
    f64 sum = 0;
    for (const JsonValue& elem : reader.GetRoot())
    {
        sum += *elem.GetNumber();
    }
    REQUIRE(sum == 60.0);
}

TEST_CASE("JsonReader array iteration on non-array is a contract violation", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("42");
    REQUIRE_CONTRACT_VIOLATION(reader.GetRoot().begin());
}

// ------------------------------------------------------------------------------------------------
// Object iteration.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader object Items iteration", "[JsonReader]")
{
    JsonReader reader = ParseOrFail(R"({"x": 1, "y": 2})");
    u64 count = 0;
    for (auto [key, val] : reader.GetRoot().Items())
    {
        REQUIRE(val->IsNumber());
        ++count;
    }
    REQUIRE(count == 2);
}

TEST_CASE("JsonReader Items on non-object is a contract violation", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("[1]");
    REQUIRE_CONTRACT_VIOLATION(reader.GetRoot().Items());
}

// ------------------------------------------------------------------------------------------------
// Visit.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader Visit", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("42");
    bool visited = false;
    reader.GetRoot().Visit(Overloaded{
        [](const JsonNull&) {},
        [](bool) {},
        [](f64) {},
        [&visited](i64) { visited = true; },
        [](const StringViewUtf8&) {},
        [](const JsonArray&) {},
        [](const JsonObject&) {},
    });
    REQUIRE(visited);
}

TEST_CASE("JsonReader VisitPartial", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("42");
    bool visited = false;
    reader.GetRoot().VisitPartial(Overloaded{
        [&visited](i64) { visited = true; },
    });
    REQUIRE(visited);
}

TEST_CASE("JsonReader VisitPartial ignores unmatched", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("42");
    bool visited = false;
    reader.GetRoot().VisitPartial(Overloaded{
        [&visited](bool) { visited = true; },
    });
    REQUIRE_FALSE(visited);
}

// ------------------------------------------------------------------------------------------------
// Clone.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader Clone value", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("[1, 2, 3]");
    JsonValue cloned = reader.GetRoot().Clone();
    REQUIRE(cloned.IsArray());
    REQUIRE(cloned.GetSize() == 3);
    REQUIRE(*cloned[0]->GetNumber() == 1.0);
}

// ------------------------------------------------------------------------------------------------
// Owned input.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader Parse with owned input", "[JsonReader]")
{
    StringUtf8 input;
    REQUIRE(input.Append('[') == ErrorCode::Success);
    REQUIRE(input.Append('1') == ErrorCode::Success);
    REQUIRE(input.Append(']') == ErrorCode::Success);
    JsonReader reader = ParseOrFail(Move(input));
    REQUIRE(reader.GetRoot().IsArray());
    REQUIRE(*reader.GetRoot()[0]->GetNumber() == 1.0);
}

// ------------------------------------------------------------------------------------------------
// Whitespace handling.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader handles whitespace", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("  \t\n { \n \"a\" : 1 \n } \n ");
    REQUIRE(reader.GetRoot().IsObject());
    REQUIRE(*reader.GetRoot()["a"]->GetNumber() == 1.0);
}

// ------------------------------------------------------------------------------------------------
// Trailing content.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader rejects trailing content", "[JsonReader]")
{
    REQUIRE(!JsonReader::Parse("42 42").HasValue());
}


TEST_CASE("Bad read", "[JsonReader]")
{
    const StringUtf8 file_path = StringUtf8::Create(R"(D:\Dev\obsidian\build\debug\Debug\obs.cache)").GetValue();
}

// ------------------------------------------------------------------------------------------------
// Integer number support.
// ------------------------------------------------------------------------------------------------

TEST_CASE("JsonReader parses integer as i64", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("42");
    REQUIRE(reader.GetRoot().IsNumber());
    REQUIRE(reader.GetRoot().IsIntegerNumber());
    REQUIRE(*reader.GetRoot().GetIntegerNumber() == 42);
}

TEST_CASE("JsonReader parses negative integer as i64", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("-100");
    REQUIRE(reader.GetRoot().IsIntegerNumber());
    REQUIRE(*reader.GetRoot().GetIntegerNumber() == -100);
}

TEST_CASE("JsonReader parses negative zero as f64", "[JsonReader]")
{
    // An i64 has no negative zero, and "-0" is how the writer spells the f64 one, so reading it as an integer lost the sign.
    JsonReader reader = ParseOrFail("-0");
    REQUIRE(reader.GetRoot().IsNumber());
    REQUIRE_FALSE(reader.GetRoot().IsIntegerNumber());
    REQUIRE(*reader.GetRoot().GetNumber() == 0.0);
    REQUIRE(std::signbit(*reader.GetRoot().GetNumber()));

    JsonReader zero = ParseOrFail("0");
    REQUIRE(zero.GetRoot().IsIntegerNumber());
    REQUIRE(*zero.GetRoot().GetIntegerNumber() == 0);
}

TEST_CASE("JsonReader refuses input nested deeper than its limit", "[JsonReader]")
{
    auto nested = [](u64 depth, char8 open, const char8* inner, char8 close)
    {
        std::string text;
        for (u64 i = 0; i < depth; ++i)
        {
            text += open;
            if (open == '{')
            {
                text += "\"k\":";
            }
        }
        text += inner;
        text.append(depth, close);
        return text;
    };

    SECTION("Arrays and objects as deep as the limit parse")
    {
        const std::string arrays = nested(JsonReader::k_max_depth, '[', "1", ']');
        JsonReader array_reader = ParseOrFail(StringViewUtf8(arrays.data(), arrays.size()));
        REQUIRE(array_reader.GetRoot().IsArray());
        const std::string empty_innermost = nested(JsonReader::k_max_depth - 1, '[', "[]", ']');
        REQUIRE(JsonReader::Parse(StringViewUtf8(empty_innermost.data(), empty_innermost.size())).HasValue());
        const std::string objects = nested(JsonReader::k_max_depth, '{', "null", '}');
        JsonReader object_reader = ParseOrFail(StringViewUtf8(objects.data(), objects.size()));
        REQUIRE(object_reader.GetRoot().IsObject());
    }
    SECTION("One more is refused where the extra container opens")
    {
        for (const char8* inner : {"1", "[]", "{}"})
        {
            const std::string text = nested(JsonReader::k_max_depth, '[', inner, ']');
            Expected<JsonReader, JsonParseError> result = JsonReader::Parse(StringViewUtf8(text.data(), text.size()));
            if (inner[0] == '1')
            {
                REQUIRE(result.HasValue());
                continue;
            }
            REQUIRE_FALSE(result.HasValue());
            REQUIRE(result.GetError().code == ErrorCode::InvalidArgument);
            REQUIRE(result.GetError().byte_offset == JsonReader::k_max_depth);
        }
    }
    SECTION("Input far deeper than the stack could recurse is refused")
    {
        const std::string text(1000000, '[');
        Expected<JsonReader, JsonParseError> result = JsonReader::Parse(StringViewUtf8(text.data(), text.size()));
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError().code == ErrorCode::InvalidArgument);
    }
}

TEST_CASE("JsonReader parses float as f64", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("3.14");
    REQUIRE(reader.GetRoot().IsNumber());
    REQUIRE_FALSE(reader.GetRoot().IsIntegerNumber());
}

TEST_CASE("JsonReader parses exponent number as f64", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("1e10");
    REQUIRE(reader.GetRoot().IsNumber());
    REQUIRE_FALSE(reader.GetRoot().IsIntegerNumber());
}

TEST_CASE("JsonReader reads numbers the same under every locale", "[JsonReader]")
{
    const std::string previous_locale = setlocale(LC_NUMERIC, nullptr);
    OPAL_DEFER { setlocale(LC_NUMERIC, previous_locale.c_str()); };
    bool has_decimal_comma = false;
    for (const char* name : {"de_DE.UTF-8", "de_DE", "de-DE", "German_Germany.1252"})
    {
        if (setlocale(LC_NUMERIC, name) != nullptr && localeconv()->decimal_point[0] == ',')
        {
            has_decimal_comma = true;
            break;
        }
    }
    if (!has_decimal_comma)
    {
        SKIP("No locale that writes the decimal point as a comma is installed");
    }

    JsonReader reader = ParseOrFail("[3.25, -0.5, 1.5e3]");
    REQUIRE(*reader.GetRoot().GetUnchecked(0).GetNumber() == 3.25);
    REQUIRE(*reader.GetRoot().GetUnchecked(1).GetNumber() == -0.5);
    REQUIRE(*reader.GetRoot().GetUnchecked(2).GetNumber() == 1500.0);
}

TEST_CASE("JsonReader rejects a number outside the range of f64", "[JsonReader]")
{
    for (const char8* input : {"1e400", "-1e400", "1e-400", "-1E-400", "[1, 1e400]"})
    {
        INFO(input);
        Expected<JsonReader, JsonParseError> result = JsonReader::Parse(input);
        REQUIRE(!result.HasValue());
        REQUIRE(result.GetError().code == ErrorCode::InvalidArgument);
        REQUIRE(StringViewUtf8(result.GetError().GetMessage()) == "Number out of range");
    }
}

TEST_CASE("JsonReader reads numbers at the limits of f64", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("[1.7976931348623157e308, -1.7976931348623157e308, 2.2250738585072014e-308, 0e400, 0.0e-400]");
    REQUIRE(*reader.GetRoot().GetUnchecked(0).GetNumber() == std::numeric_limits<f64>::max());
    REQUIRE(*reader.GetRoot().GetUnchecked(1).GetNumber() == std::numeric_limits<f64>::lowest());
    REQUIRE(*reader.GetRoot().GetUnchecked(2).GetNumber() == std::numeric_limits<f64>::min());
    REQUIRE(*reader.GetRoot().GetUnchecked(3).GetNumber() == 0.0);
    REQUIRE(*reader.GetRoot().GetUnchecked(4).GetNumber() == 0.0);
}

TEST_CASE("JsonReader large integer preserves precision", "[JsonReader]")
{
    // 2^53 + 1, not representable as f64.
    JsonReader reader = ParseOrFail("9007199254740993");
    REQUIRE(reader.GetRoot().IsIntegerNumber());
    REQUIRE(*reader.GetRoot().GetIntegerNumber() == 9007199254740993LL);
    REQUIRE(*reader.GetRoot().GetNumberAs<i64>() == 9007199254740993LL);
}

TEST_CASE("JsonReader i64 max", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("9223372036854775807");
    REQUIRE(reader.GetRoot().IsIntegerNumber());
    REQUIRE(*reader.GetRoot().GetIntegerNumber() == 9223372036854775807LL);
}

TEST_CASE("JsonReader i64 min", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("-9223372036854775808");
    REQUIRE(reader.GetRoot().IsIntegerNumber());
    // Use explicit comparison to avoid literal issues.
    REQUIRE(*reader.GetRoot().GetIntegerNumber() == (-9223372036854775807LL - 1));
}

TEST_CASE("JsonReader integer overflow falls back to f64", "[JsonReader]")
{
    // Larger than i64 max.
    JsonReader reader = ParseOrFail("9223372036854775808");
    REQUIRE(reader.GetRoot().IsNumber());
    REQUIRE_FALSE(reader.GetRoot().IsIntegerNumber());
}

TEST_CASE("JsonReader GetIntegerNumber on f64 is reported", "[JsonReader]")
{
    JsonReader reader = ParseOrFail("3.14");
    REQUIRE(reader.GetRoot().GetIntegerNumber().GetError() == ErrorCode::TypeMismatch);
}
TEST_CASE("JsonValue accessors", "[JsonReader]")
{
    auto parsed = JsonReader::Parse(R"({"flag": true, "count": 7, "ratio": 1.5, "name": "opal", "items": [10, 20]})");
    REQUIRE(parsed.HasValue());
    const JsonValue& root = parsed.GetValue().GetRoot();

    SECTION("Report the value when the type matches")
    {
        REQUIRE(root["flag"]->GetBool().GetValue() == true);
        REQUIRE(root["count"]->GetIntegerNumber().GetValue() == 7);
        REQUIRE(root["ratio"]->GetNumber().GetValue() == 1.5);
        REQUIRE(root["name"]->GetString().GetValue() == "opal");
    }
    SECTION("Report TypeMismatch")
    {
        REQUIRE(root["name"]->GetBool().GetError() == ErrorCode::TypeMismatch);
        REQUIRE(root["flag"]->GetNumber().GetError() == ErrorCode::TypeMismatch);
        REQUIRE(root["ratio"]->GetIntegerNumber().GetError() == ErrorCode::TypeMismatch);
        REQUIRE(root["count"]->GetString().GetError() == ErrorCode::TypeMismatch);
    }
    SECTION("Unchecked accessors read the value")
    {
        REQUIRE(root.GetUnchecked("flag").GetBoolUnchecked() == true);
        REQUIRE(root.GetUnchecked("count").GetIntegerNumberUnchecked() == 7);
        REQUIRE(root.GetUnchecked("ratio").GetNumberUnchecked() == 1.5);
        REQUIRE(root.GetUnchecked("name").GetStringUnchecked() == "opal");
        REQUIRE(root.GetUnchecked("items").GetUnchecked(1).GetNumberAsUnchecked<i32>() == 20);
        REQUIRE(root.GetPathUnchecked("items.0").GetIntegerNumberUnchecked() == 10);
    }
    SECTION("Index")
    {
        REQUIRE(*(*root["items"])[1]->GetIntegerNumber() == 20);
        REQUIRE((*root["items"])[9].GetError() == ErrorCode::OutOfBounds);
        REQUIRE((*root["name"])[0].GetError() == ErrorCode::TypeMismatch);
    }
    SECTION("Key")
    {
        REQUIRE(*root["count"]->GetIntegerNumber() == 7);
        REQUIRE(root["missing"].GetError() == ErrorCode::NotFound);
        REQUIRE((*root["items"])["count"].GetError() == ErrorCode::TypeMismatch);
    }
    SECTION("Path")
    {
        REQUIRE(*root.GetPath("items.0")->GetIntegerNumber() == 10);
        REQUIRE(root.GetPath("missing.0").GetError() == ErrorCode::NotFound);
        REQUIRE(root.GetPath("items.9").GetError() == ErrorCode::OutOfBounds);
    }
}
