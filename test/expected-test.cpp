#include <string>

#include "test-helpers.h"

#include "opal/container/expected.h"

using namespace Opal;

TEST_CASE("Expected", "[Expected]")
{
    SECTION("Regular type")
    {
        STATIC_REQUIRE_FALSE(std::is_default_constructible_v<Expected<int32_t, std::string>>);
        STATIC_REQUIRE_FALSE(std::is_default_constructible_v<Expected<int32_t&, std::string>>);

        SECTION("Construction with value")
        {
            Expected<int32_t, std::string> expected(42);
            REQUIRE(expected.HasValue() == true);
            REQUIRE(expected.GetValue() == 42);
        }
        SECTION("Construction with error")
        {
            Expected<int32_t, std::string> expected("Error");
            REQUIRE(expected.HasValue() == false);
            REQUIRE(expected.GetError() == "Error");
        }
        SECTION("Move construction")
        {
            Expected<int32_t, std::string> expected(42);
            Expected<int32_t, std::string> move(std::move(expected));
            REQUIRE(move.HasValue() == true);
            REQUIRE(move.GetValue() == 42);
        }
        SECTION("Move construction of a value that owns memory")
        {
            // A long string does not fit the small buffer, so moving it into unconstructed storage would free a garbage pointer.
            Expected<std::string, int32_t> expected(std::string(64, 'x'));
            Expected<std::string, int32_t> move(std::move(expected));
            REQUIRE(move.HasValue() == true);
            REQUIRE(move.GetValue() == std::string(64, 'x'));
        }
        SECTION("Move construction of an error that owns memory")
        {
            Expected<int32_t, std::string> expected(std::string(64, 'e'));
            Expected<int32_t, std::string> move(std::move(expected));
            REQUIRE(move.HasValue() == false);
            REQUIRE(move.GetError() == std::string(64, 'e'));
        }
    }
    SECTION("Reference type")
    {
        SECTION("Construction with value")
        {
            int32_t value = 42;
            Expected<int32_t&, std::string> expected(value);
            REQUIRE(expected.HasValue() == true);
            REQUIRE(expected.GetValue() == 42);
            REQUIRE(&expected.GetValue() == &value);
        }
        SECTION("Construction with error")
        {
            Expected<int32_t&, std::string> expected("Error");
            REQUIRE(expected.HasValue() == false);
            REQUIRE(expected.GetError() == "Error");
        }
        SECTION("Move construction")
        {
            int32_t value = 42;
            Expected<int32_t&, std::string> expected(value);
            Expected<int32_t&, std::string> move(std::move(expected));
            REQUIRE(move.HasValue() == true);
            REQUIRE(move.GetValue() == 42);
        }
    }
}

TEST_CASE("Assignment of expected", "[Expected]")
{
    SECTION("Regular type")
    {
        SECTION("Move assignment with expected value")
        {
            Expected<int32_t, std::string> expected(42);
            Expected<int32_t, std::string> move(0);
            move = std::move(expected);
            REQUIRE(move.HasValue() == true);
            REQUIRE(move.GetValue() == 42);
        }
        SECTION("Move assignment with error")
        {
            Expected<int32_t, std::string> expected("Error");
            Expected<int32_t, std::string> move(0);
            move = std::move(expected);
            REQUIRE(move.HasValue() == false);
            REQUIRE(move.GetError() == "Error");
        }
    }
    SECTION("Reference type")
    {
        SECTION("Move assignment with expected value")
        {
            int32_t value = 42;
            int32_t value2 = 43;
            Expected<int32_t&, std::string> expected(value);
            Expected<int32_t&, std::string> move(value2);
            move = std::move(expected);
            REQUIRE(move.HasValue() == true);
            REQUIRE(move.GetValue() == 42);
            REQUIRE(&move.GetValue() == &value);
        }
        SECTION("Move assignment with error")
        {
            Expected<int32_t&, std::string> expected("Error");
            Expected<int32_t&, std::string> move("");
            move = std::move(expected);
            REQUIRE(move.HasValue() == false);
            REQUIRE(move.GetError() == "Error");
        }
    }
}

TEST_CASE("Expected defaulted accessors", "[Expected]")
{
    SECTION("GetValueOr")
    {
        REQUIRE(Expected<int32_t, std::string>(42).GetValueOr(7) == 42);
        REQUIRE(Expected<int32_t, std::string>("Error").GetValueOr(7) == 7);
    }
    SECTION("GetErrorOr")
    {
        REQUIRE(Expected<int32_t, std::string>("Error").GetErrorOr("None") == "Error");
        REQUIRE(Expected<int32_t, std::string>(42).GetErrorOr("None") == "None");
    }
    SECTION("GetErrorOr on the reference specialization")
    {
        int32_t value = 42;
        REQUIRE(Expected<int32_t&, std::string>(value).GetErrorOr("None") == "None");
        REQUIRE(Expected<int32_t&, std::string>("Error").GetErrorOr("None") == "Error");
    }
}

TEST_CASE("Expected chaining", "[Expected]")
{
    const auto double_it = [](int32_t v) { return Expected<int32_t, std::string>(v * 2); };
    const auto fail = [](int32_t) { return Expected<int32_t, std::string>("Failed"); };

    SECTION("AndThen runs on a value")
    {
        auto result = Expected<int32_t, std::string>(21).AndThen(double_it);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == 42);
    }
    SECTION("AndThen passes an error through without calling the function")
    {
        bool called = false;
        auto result = Expected<int32_t, std::string>("Error").AndThen(
            [&called](int32_t v)
            {
                called = true;
                return Expected<int32_t, std::string>(v);
            });
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == "Error");
        REQUIRE_FALSE(called);
    }
    SECTION("AndThen reports the failure of the function it ran")
    {
        auto result = Expected<int32_t, std::string>(21).AndThen(fail);
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == "Failed");
    }
    SECTION("AndThen chains")
    {
        auto result = Expected<int32_t, std::string>(5).AndThen(double_it).AndThen(double_it);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == 20);
    }
    SECTION("Map wraps a plain result")
    {
        auto result = Expected<int32_t, std::string>(21).Map([](int32_t v) { return v * 2; });
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == 42);
    }
    SECTION("Map can change the value type")
    {
        auto result = Expected<int32_t, int64_t>(42).Map([](int32_t v) { return std::to_string(v); });
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == "42");
    }
    SECTION("Map can change the value type to the error type")
    {
        auto result = Expected<int32_t, std::string>(42).Map([](int32_t v) { return std::to_string(v); });
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == "42");

        auto failed = Expected<int32_t, std::string>("Error").Map([](int32_t v) { return std::to_string(v); });
        REQUIRE_FALSE(failed.HasValue());
        REQUIRE(failed.GetError() == "Error");
    }
    SECTION("Map passes an error through without calling the function")
    {
        bool called = false;
        auto result = Expected<int32_t, std::string>("Error").Map(
            [&called](int32_t v)
            {
                called = true;
                return v;
            });
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == "Error");
        REQUIRE_FALSE(called);
    }
    SECTION("Map moves a value that owns memory")
    {
        auto result = Expected<std::string, int32_t>(std::string(64, 'x')).Map([](std::string v) { return v.size(); });
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == 64);
    }
}

namespace
{

struct MoveOnly
{
    explicit MoveOnly(int32_t in_value) : value(in_value) {}
    MoveOnly(const MoveOnly&) = delete;
    MoveOnly& operator=(const MoveOnly&) = delete;
    MoveOnly(MoveOnly&&) = default;
    MoveOnly& operator=(MoveOnly&&) = default;

    int32_t value;
};

Expected<int32_t, std::string> ReturnValueOrError(bool succeed)
{
    if (!succeed)
    {
        return std::string("Error");
    }
    return 42;
}

Expected<int32_t&, std::string> ReturnReferenceOrError(int32_t* value)
{
    if (value == nullptr)
    {
        return std::string("Error");
    }
    return *value;
}

Expected<MoveOnly, int32_t> ReturnMoveOnlyLocal()
{
    MoveOnly result(42);
    return result;
}

Expected<int32_t, std::string> ReturnUnexpected()
{
    return Unexpected("Error");
}

Expected<int32_t&, std::string> ReturnUnexpectedForReference()
{
    return Unexpected("Error");
}

}  // namespace

TEST_CASE("Expected implicit construction", "[Expected]")
{
    SECTION("Unrelated value and error types convert by themselves")
    {
        STATIC_REQUIRE(std::is_convertible_v<int32_t, Expected<int32_t, std::string>>);
        STATIC_REQUIRE(std::is_convertible_v<std::string, Expected<int32_t, std::string>>);
        STATIC_REQUIRE(std::is_convertible_v<int32_t&, Expected<int32_t&, std::string>>);
        STATIC_REQUIRE(std::is_convertible_v<std::string, Expected<int32_t&, std::string>>);
    }
    SECTION("Types that convert to each other need an explicit construction")
    {
        STATIC_REQUIRE_FALSE(std::is_convertible_v<int32_t, Expected<int32_t, int64_t>>);
        STATIC_REQUIRE_FALSE(std::is_convertible_v<int64_t, Expected<int32_t, int64_t>>);
        STATIC_REQUIRE(std::is_constructible_v<Expected<int32_t, int64_t>, int32_t>);
        STATIC_REQUIRE(std::is_constructible_v<Expected<int32_t, int64_t>, int64_t>);
        STATIC_REQUIRE_FALSE(std::is_convertible_v<int32_t&, Expected<int32_t&, int64_t>>);
        STATIC_REQUIRE_FALSE(std::is_convertible_v<int64_t, Expected<int32_t&, int64_t>>);
    }
    SECTION("Returning a value")
    {
        auto result = ReturnValueOrError(true);
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue() == 42);
    }
    SECTION("Returning an error")
    {
        auto result = ReturnValueOrError(false);
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == "Error");
    }
    SECTION("Returning a reference")
    {
        int32_t value = 42;
        auto result = ReturnReferenceOrError(&value);
        REQUIRE(result.HasValue());
        REQUIRE(&result.GetValue() == &value);
    }
    SECTION("Returning an error in place of a reference")
    {
        auto result = ReturnReferenceOrError(nullptr);
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == "Error");
    }
    SECTION("Returning a local that can only be moved")
    {
        auto result = ReturnMoveOnlyLocal();
        REQUIRE(result.HasValue());
        REQUIRE(result.GetValue().value == 42);
    }
}

TEST_CASE("Unexpected", "[Expected]")
{
    SECTION("Converts to any Expected whose error it can build")
    {
        auto result = ReturnUnexpected();
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == "Error");
    }
    SECTION("Converts to the reference specialization")
    {
        auto result = ReturnUnexpectedForReference();
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == "Error");
    }
    SECTION("Names the error when the types convert to each other")
    {
        Expected<int32_t, int64_t> value(42);
        REQUIRE(value.HasValue());
        REQUIRE(value.GetValue() == 42);

        Expected<int32_t, int64_t> error = Unexpected<int64_t>(42);
        REQUIRE_FALSE(error.HasValue());
        REQUIRE(error.GetError() == 42);
    }
    SECTION("Names the error when the types are the same")
    {
        Expected<int32_t, int32_t> value(42);
        REQUIRE(value.HasValue());
        REQUIRE(value.GetValue() == 42);

        Expected<int32_t, int32_t> error = Unexpected(7);
        REQUIRE_FALSE(error.HasValue());
        REQUIRE(error.GetError() == 7);
    }
    SECTION("Moves an error that owns memory")
    {
        Expected<int32_t, std::string> result = Unexpected(std::string(64, 'e'));
        REQUIRE_FALSE(result.HasValue());
        REQUIRE(result.GetError() == std::string(64, 'e'));
    }
}

TEST_CASE("Expected operators", "[Expected]")
{
    SECTION("Conversion to bool reports whether there is a value")
    {
        REQUIRE(static_cast<bool>(Expected<int32_t, std::string>(42)));
        REQUIRE_FALSE(static_cast<bool>(Expected<int32_t, std::string>("Error")));
        STATIC_REQUIRE_FALSE(std::is_convertible_v<Expected<int32_t, std::string>, bool>);
    }
    SECTION("Conversion to bool on the reference specialization")
    {
        int32_t value = 42;
        REQUIRE(static_cast<bool>(Expected<int32_t&, std::string>(value)));
        REQUIRE_FALSE(static_cast<bool>(Expected<int32_t&, std::string>("Error")));
    }
    SECTION("Dereference gives the value")
    {
        Expected<std::string, int32_t> expected(std::string("abc"));
        REQUIRE(*expected == "abc");
        REQUIRE(expected->size() == 3);
        *expected = "abcd";
        REQUIRE(expected.GetValue() == "abcd");

        const Expected<std::string, int32_t> const_expected(std::string("abc"));
        REQUIRE(*const_expected == "abc");
        REQUIRE(const_expected->size() == 3);
    }
    SECTION("Dereference of a temporary moves the value out")
    {
        std::string moved = *Expected<std::string, int32_t>(std::string(64, 'x'));
        REQUIRE(moved == std::string(64, 'x'));
    }
    SECTION("Dereference on the reference specialization")
    {
        std::string value = "abc";
        Expected<std::string&, int32_t> expected(value);
        REQUIRE(&*expected == &value);
        REQUIRE(expected->size() == 3);
        *expected = "abcd";
        REQUIRE(value == "abcd");

        const Expected<std::string&, int32_t> const_expected(value);
        REQUIRE(&*const_expected == &value);
        REQUIRE(const_expected->size() == 4);
    }
}

namespace
{
struct WrongSideTaken
{
};

void ThrowWrongSideTaken(const char*)
{
    throw WrongSideTaken{};
}

struct ScopedThrowingHandler
{
    ScopedThrowingHandler() { Opal::SetContractViolationHandler(&ThrowWrongSideTaken); }
    ~ScopedThrowingHandler() { Opal::SetContractViolationHandler(nullptr); }
};

void IgnoreReportLine(const char*) {}

struct ScopedSilentReport
{
    ScopedSilentReport() { Opal::SetContractReportWriter(&IgnoreReportLine); }
    ~ScopedSilentReport() { Opal::SetContractReportWriter(nullptr); }
};

int32_t TakeValue(Expected<int32_t, std::string>& expected)
{
    return expected.GetValue();
}

std::string TakeError(Expected<int32_t, std::string>& expected)
{
    return expected.GetError();
}

int32_t TakeReferencedValue(Expected<int32_t&, std::string>& expected)
{
    return expected.GetValue();
}
}  // namespace

TEST_CASE("Taking the side an Expected does not hold ends the program in every build", "[Expected]")
{
    const ScopedThrowingHandler handler;
    const ScopedSilentReport report;

    SECTION("The value of one that holds an error")
    {
        Expected<int32_t, std::string> expected("Error");
        REQUIRE_THROWS_AS(TakeValue(expected), WrongSideTaken);
    }
    SECTION("The error of one that holds a value")
    {
        Expected<int32_t, std::string> expected(42);
        REQUIRE_THROWS_AS(TakeError(expected), WrongSideTaken);
    }
    SECTION("The value of a reference that is not there")
    {
        Expected<int32_t&, std::string> expected("Error");
        REQUIRE_THROWS_AS(TakeReferencedValue(expected), WrongSideTaken);
    }
    SECTION("The side it does hold is given")
    {
        Expected<int32_t, std::string> value(42);
        Expected<int32_t, std::string> error("Error");
        REQUIRE(TakeValue(value) == 42);
        REQUIRE(TakeError(error) == "Error");
    }
}

TEST_CASE("Expected constructs its value in place", "[Expected]")
{
    struct Counted
    {
        Counted(i32 in_a, i32 in_b) : a(in_a), b(in_b) {}
        Counted(Counted&& other) noexcept : a(other.a), b(other.b), moves(other.moves + 1) {}
        Counted(const Counted&) = delete;
        Counted& operator=(Counted&&) = delete;
        Counted& operator=(const Counted&) = delete;
        i32 a;
        i32 b;
        i32 moves = 0;
    };
    const Expected<Counted, ErrorCode> value(k_in_place, 3, 4);
    REQUIRE(value.HasValue());
    REQUIRE(value->a == 3);
    REQUIRE(value->b == 4);
    REQUIRE(value->moves == 0);
}

namespace
{
std::string g_report_place;

void KeepReportPlace(const char* line)
{
    const std::string text(line);
    if (text.rfind("  at ", 0) == 0)
    {
        g_report_place = text;
    }
}

struct ScopedKeptReportPlace
{
    ScopedKeptReportPlace()
    {
        g_report_place.clear();
        Opal::SetContractReportWriter(&KeepReportPlace);
    }
    ~ScopedKeptReportPlace() { Opal::SetContractReportWriter(nullptr); }
};

bool IsReportedAt(const std::string& place)
{
    return g_report_place.size() >= place.size() && g_report_place.compare(g_report_place.size() - place.size(), place.size(), place) == 0;
}

bool IsReportedAtLineOfThisFile(int32_t line)
{
    return IsReportedAt("expected-test.cpp:" + std::to_string(line));
}

struct HeldValue
{
    explicit HeldValue(Expected<int32_t, std::string>& expected) : value(expected.GetValue()) {}
    int32_t value;
};
constexpr int32_t k_held_value_line = __LINE__ - 3;
}  // namespace

TEST_CASE("Taking the side an Expected does not hold is reported at the place it was taken", "[Expected]")
{
    const ScopedThrowingHandler handler;
    const ScopedKeptReportPlace report;

    SECTION("GetValue")
    {
        Expected<int32_t, std::string> expected("Error");
        const int32_t line = __LINE__ + 1;
        REQUIRE_THROWS_AS(expected.GetValue(), WrongSideTaken);
        REQUIRE(IsReportedAtLineOfThisFile(line));
    }
    SECTION("GetValue of a const one")
    {
        const Expected<int32_t, std::string> expected("Error");
        const int32_t line = __LINE__ + 1;
        REQUIRE_THROWS_AS(expected.GetValue(), WrongSideTaken);
        REQUIRE(IsReportedAtLineOfThisFile(line));
    }
    SECTION("GetValue of a temporary")
    {
        Expected<int32_t, std::string> expected("Error");
        const int32_t line = __LINE__ + 1;
        REQUIRE_THROWS_AS(Move(expected).GetValue(), WrongSideTaken);
        REQUIRE(IsReportedAtLineOfThisFile(line));
    }
    SECTION("GetValue of a reference")
    {
        Expected<int32_t&, std::string> expected("Error");
        const int32_t line = __LINE__ + 1;
        REQUIRE_THROWS_AS(expected.GetValue(), WrongSideTaken);
        REQUIRE(IsReportedAtLineOfThisFile(line));
    }
    SECTION("GetValue in a member initializer")
    {
        Expected<int32_t, std::string> expected("Error");
        REQUIRE_THROWS_AS(HeldValue(expected), WrongSideTaken);
        REQUIRE(IsReportedAtLineOfThisFile(k_held_value_line));
    }
    SECTION("GetError")
    {
        Expected<int32_t, std::string> expected(42);
        const int32_t line = __LINE__ + 1;
        REQUIRE_THROWS_AS(expected.GetError(), WrongSideTaken);
        REQUIRE(IsReportedAtLineOfThisFile(line));
    }
    SECTION("GetError of a reference")
    {
        int32_t value = 42;
        Expected<int32_t&, std::string> expected(value);
        const int32_t line = __LINE__ + 1;
        REQUIRE_THROWS_AS(expected.GetError(), WrongSideTaken);
        REQUIRE(IsReportedAtLineOfThisFile(line));
    }
    SECTION("A place given by the caller")
    {
        Expected<int32_t, std::string> expected("Error");
        REQUIRE_THROWS_AS(expected.GetValue(SourceLocation{"elsewhere.cpp", "Elsewhere", 7}), WrongSideTaken);
        REQUIRE(IsReportedAt("elsewhere.cpp:7"));
    }
}
