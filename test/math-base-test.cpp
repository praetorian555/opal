#include <cmath>
#include <limits>

#include "test-helpers.h"

#include "opal/math-base.h"

TEST_CASE("Constants", "[BaseTests]")
{
    CHECK(Opal::k_infinity<Opal::f32> == Catch::Approx(std::numeric_limits<float>::infinity()));
    CHECK(-Opal::k_infinity<Opal::f32> == Catch::Approx(-std::numeric_limits<float>::infinity()));
    CHECK(Opal::k_lowest<Opal::f32> == Catch::Approx(std::numeric_limits<float>::lowest()));
    CHECK(Opal::k_largest<Opal::f32> == Catch::Approx(std::numeric_limits<float>::max()));

    CHECK(Opal::k_infinity<Opal::f64> == Catch::Approx(std::numeric_limits<double>::infinity()));
    CHECK(-Opal::k_infinity<Opal::f64> == Catch::Approx(-std::numeric_limits<double>::infinity()));
    CHECK(Opal::k_lowest<Opal::f64> == Catch::Approx(std::numeric_limits<double>::lowest()));
    CHECK(Opal::k_largest<Opal::f64> == Catch::Approx(std::numeric_limits<double>::max()));
}

TEST_CASE("NaN", "[BaseTests]")
{
    SECTION("float")
    {
        const float a = 5;
        const float b = 10.2f;
        const float c = Opal::k_nan<Opal::f32>;
        CHECK_FALSE(Opal::IsNaN(a));
        CHECK_FALSE(Opal::IsNaN(b));
        CHECK(Opal::IsNaN(c));
    }
    SECTION("double")
    {
        const double a = 5;
        const double b = 10.2;
        const double c = Opal::k_nan<Opal::f64>;  // using nanf as in the original test
        CHECK_FALSE(Opal::IsNaN(a));
        CHECK_FALSE(Opal::IsNaN(b));
        CHECK(Opal::IsNaN(c));
    }
    SECTION("int")
    {
        const int a = 5;
        CHECK_FALSE(Opal::IsNaN(a));
    }
}

TEST_CASE("IsFinite", "[BaseTests]")
{
    SECTION("float")
    {
        const float a = 5;
        const float b = 10.2f;
        const float c = Opal::k_nan<Opal::f32>;
        CHECK(Opal::IsFinite(a));
        CHECK(Opal::IsFinite(b));
        CHECK_FALSE(Opal::IsFinite(c));
    }
    SECTION("double")
    {
        const double a = 5;
        const double b = 10.2;
        const double c = Opal::k_nan<Opal::f64>;
        CHECK(Opal::IsFinite(a));
        CHECK(Opal::IsFinite(b));
        CHECK_FALSE(Opal::IsFinite(c));
    }
}

TEST_CASE("Clamp", "[BaseTests]")
{
    SECTION("int")
    {
        const int V1 = Opal::Clamp(10, -2, 5);
        CHECK(V1 == 5);
        const int V2 = Opal::Clamp(-3, -2, 5);
        CHECK(V2 == -2);
        const int V3 = Opal::Clamp(0, -2, 5);
        CHECK(V3 == 0);
        const int V4 = Opal::Clamp(0, -2, -2);
        CHECK(V4 == -2);
    }
    SECTION("float")
    {
        const float V1 = Opal::Clamp(10.0f, -2.0f, 5.0f);
        CHECK(V1 == Catch::Approx(5.0f));
        const float V2 = Opal::Clamp(-3.0f, -2.0f, 5.0f);
        CHECK(V2 == Catch::Approx(-2.0f));
        const float V3 = Opal::Clamp(0.0f, -2.0f, 5.0f);
        CHECK(V3 == Catch::Approx(0.0f));
        const float V4 = Opal::Clamp(0.0f, -2.0f, -2.0f);
        CHECK(V4 == Catch::Approx(-2.0f));
    }
    SECTION("double")
    {
        const double V1 = Opal::Clamp(10.0, -2.0, 5.0);
        CHECK(V1 == Catch::Approx(5.0));
        const double V2 = Opal::Clamp(-3.0, -2.0, 5.0);
        CHECK(V2 == Catch::Approx(-2.0));
        const double V3 = Opal::Clamp(0.0, -2.0, 5.0);
        CHECK(V3 == Catch::Approx(0.0));
        const double V4 = Opal::Clamp(0.0, -2.0, -2.0);
        CHECK(V4 == Catch::Approx(-2.0));
    }
}

TEST_CASE("Mod", "[BaseTests]")
{
    SECTION("float")
    {
        const float R1 = Opal::Mod(2.5f, 2.0f);
        CHECK(R1 == Catch::Approx(0.5f));
        const float R7 = Opal::Mod(3.9f, 2.0f);
        CHECK(R7 == Catch::Approx(1.9f));
        const float R2 = Opal::Mod(-2.5f, 2.0f);
        CHECK(R2 == Catch::Approx(-0.5f));
        const float R3 = Opal::Mod(2.5f, -2.0f);
        CHECK(R3 == Catch::Approx(0.5f));
        const float R4 = Opal::Mod(NAN, -2.0f);
        CHECK(Opal::IsNaN(R4));
        const float R5 = Opal::Mod(2.5f, NAN);
        CHECK(Opal::IsNaN(R5));
        const float R6 = Opal::Mod(2.5f, 0.0f);
        CHECK(Opal::IsNaN(R6));
    }
    SECTION("double")
    {
        const double R1 = Opal::Mod(2.5, 2.0);
        CHECK(R1 == Catch::Approx(0.5));
        const double R7 = Opal::Mod(3.9, 2.0);
        CHECK(R7 == Catch::Approx(1.9));
        const double R2 = Opal::Mod(-2.5, 2.0);
        CHECK(R2 == Catch::Approx(-0.5));
        const double R3 = Opal::Mod(2.5, -2.0);
        CHECK(R3 == Catch::Approx(0.5));
        const double R4 = Opal::Mod(static_cast<double>(NAN), -2.0);
        CHECK(Opal::IsNaN(R4));
        const double R5 = Opal::Mod(2.5, static_cast<double>(NAN));
        CHECK(Opal::IsNaN(R5));
        const double R6 = Opal::Mod(2.5, 0.0);
        CHECK(Opal::IsNaN(R6));
    }
    SECTION("int")
    {
        const int R1 = Opal::Mod(3, 2);
        CHECK(R1 == 1);
        const int R2 = Opal::Mod(-3, 2);
        CHECK(R2 == -1);
        const int R3 = Opal::Mod(3, -2);
        CHECK(R3 == 1);
        const int R4 = Opal::Mod(5, 3);
        CHECK(R4 == 2);
    }
}

TEST_CASE("Lerp", "[BaseTests]")
{
    SECTION("float")
    {
        const float R1 = Opal::Lerp(0.0f, 1.0f, 5.0f);
        CHECK(R1 == Catch::Approx(1.0f));
        const float R2 = Opal::Lerp(0.0f, 1.0f, 0.0f);
        CHECK(R2 == Catch::Approx(1.0f));
        const float R3 = Opal::Lerp(0.5f, 1.0f, 5.0f);
        CHECK(R3 == Catch::Approx(3.0f));
        const float R4 = Opal::Lerp(1.0f, 1.0f, 0.0f);
        CHECK(R4 == Catch::Approx(0.0f));
    }
    SECTION("double")
    {
        const double R1 = Opal::Lerp(0.0, 1.0, 5.0);
        CHECK(R1 == Catch::Approx(1.0));
        const double R2 = Opal::Lerp(0.5, 1.0, 5.0);
        CHECK(R2 == Catch::Approx(3.0));
        const double R3 = Opal::Lerp(0.0, 1.0, 0.0);
        CHECK(R3 == Catch::Approx(1.0));
        const double R4 = Opal::Lerp(1.0, 1.0, 0.0);
        CHECK(R4 == Catch::Approx(0.0));
    }
}

TEST_CASE("Radians", "[BaseTests]")
{
    SECTION("float")
    {
        CHECK(Opal::Radians(180.0f) == Catch::Approx(Opal::k_pi<Opal::f32>));
        CHECK(Opal::Radians(90.0f) == Catch::Approx(Opal::k_half_pi<Opal::f32>));
    }
    SECTION("double")
    {
        CHECK(Opal::Radians(180.0) == Catch::Approx(Opal::k_pi<Opal::f64>));
        CHECK(Opal::Radians(90.0) == Catch::Approx(Opal::k_half_pi<Opal::f64>));
    }
}

TEST_CASE("Degrees", "[BaseTests]")
{
    SECTION("float")
    {
        CHECK(Opal::Degrees(Opal::k_pi<Opal::f32>) == Catch::Approx(180.0f));
        CHECK(Opal::Degrees(Opal::k_half_pi<Opal::f32>) == Catch::Approx(90.0f));
    }
    SECTION("double")
    {
        CHECK(Opal::Degrees(Opal::k_pi<Opal::f64>) == Catch::Approx(180.0));
        CHECK(Opal::Degrees(Opal::k_half_pi<Opal::f64>) == Catch::Approx(90.0));
    }
}

TEST_CASE("Min", "[BaseTests]")
{
    SECTION("int")
    {
        CHECK(Opal::Min(1, 2) == 1);
        CHECK(Opal::Min(2, 1) == 1);
    }
    SECTION("float")
    {
        CHECK(Opal::Min(1.0f, 2.0f) == Catch::Approx(1.0f));
        CHECK(Opal::Min(2.0f, 1.0f) == Catch::Approx(1.0f));
    }
    SECTION("double")
    {
        CHECK(Opal::Min(1.0, 2.0) == Catch::Approx(1.0));
        CHECK(Opal::Min(2.0, 1.0) == Catch::Approx(1.0));
    }
}

TEST_CASE("Max", "[BaseTests]")
{
    SECTION("int")
    {
        CHECK(Opal::Max(1, 2) == 2);
        CHECK(Opal::Max(2, 1) == 2);
    }
    SECTION("float")
    {
        CHECK(Opal::Max(1.0f, 2.0f) == Catch::Approx(2.0f));
        CHECK(Opal::Max(2.0f, 1.0f) == Catch::Approx(2.0f));
    }
    SECTION("double")
    {
        CHECK(Opal::Max(1.0, 2.0) == Catch::Approx(2.0));
        CHECK(Opal::Max(2.0, 1.0) == Catch::Approx(2.0));
    }
}

TEST_CASE("Round", "[BaseTests]")
{
    SECTION("float")
    {
        CHECK(Opal::Round(0.5f) == Catch::Approx(1));
        CHECK(Opal::Round(1.5f) == Catch::Approx(2));
        CHECK(Opal::Round(1.6f) == Catch::Approx(2));
        CHECK(Opal::Round(2.5f) == Catch::Approx(3));
        CHECK(Opal::Round(-2.5f) == Catch::Approx(-3));
        CHECK(Opal::Round(2.6f) == Catch::Approx(3));
    }
    SECTION("double")
    {
        CHECK(Opal::Round(0.5) == Catch::Approx(1));
        CHECK(Opal::Round(1.5) == Catch::Approx(2));
        CHECK(Opal::Round(1.6) == Catch::Approx(2));
        CHECK(Opal::Round(2.5) == Catch::Approx(3));
        CHECK(Opal::Round(-2.5) == Catch::Approx(-3));
        CHECK(Opal::Round(2.6) == Catch::Approx(3));
    }
}

TEST_CASE("Floor", "[BaseTests]")
{
    SECTION("float")
    {
        CHECK(Opal::Floor(1.5f) == Catch::Approx(1));
        CHECK(Opal::Floor(-1.5f) == Catch::Approx(-2));
        CHECK(Opal::Floor(2.5f) == Catch::Approx(2));
    }
    SECTION("double")
    {
        CHECK(Opal::Floor(1.5) == Catch::Approx(1));
        CHECK(Opal::Floor(-1.5) == Catch::Approx(-2));
        CHECK(Opal::Floor(2.5) == Catch::Approx(2));
    }
}

TEST_CASE("Ceil", "[BaseTests]")
{
    SECTION("float")
    {
        CHECK(Opal::Ceil(1.5f) == Catch::Approx(2));
        CHECK(Opal::Ceil(2.5f) == Catch::Approx(3));
    }
    SECTION("double")
    {
        CHECK(Opal::Ceil(1.5) == Catch::Approx(2));
        CHECK(Opal::Ceil(2.5) == Catch::Approx(3));
    }
}

TEST_CASE("Abs", "[BaseTests]")
{
    SECTION("int")
    {
        CHECK(Opal::Abs(-1) == 1);
        CHECK(Opal::Abs(1) == 1);
    }
    SECTION("float")
    {
        CHECK(Opal::Abs(-1.0f) == Catch::Approx(1.0f));
        CHECK(Opal::Abs(1.0f) == Catch::Approx(1.0f));
    }
    SECTION("double")
    {
        CHECK(Opal::Abs(-1.0) == Catch::Approx(1.0));
        CHECK(Opal::Abs(1.0) == Catch::Approx(1.0));
    }
}

TEST_CASE("Sqrt", "[BaseTests]")
{
    SECTION("float")
    {
        CHECK(Opal::Sqrt(1.0f) == Catch::Approx(1.0f));
        CHECK(Opal::Sqrt(4.0f) == Catch::Approx(2.0f));
    }
    SECTION("double")
    {
        CHECK(Opal::Sqrt(1.0) == Catch::Approx(1.0));
        CHECK(Opal::Sqrt(4.0) == Catch::Approx(2.0));
    }
}

TEST_CASE("Trigonometry", "[BaseTests]")
{
    SECTION("float")
    {
        constexpr float k_epsilon = 1e-6f;
        CHECK(Opal::Sin(0.0f) == Catch::Approx(0.0f));
        CHECK(Opal::Sin(Opal::k_half_pi<Opal::f32>) == Catch::Approx(1.0f));
        CHECK(Opal::Sin(Opal::k_pi<Opal::f32> + Opal::k_half_pi<Opal::f32>) == Catch::Approx(-1.0f));
        CHECK(Opal::IsEqual(0.0f, Opal::Sin(Opal::k_pi<Opal::f32>), k_epsilon));
        CHECK(Opal::IsEqual(0.0f, Opal::Sin(Opal::k_pi<Opal::f32> * 2), k_epsilon));

        CHECK(Opal::Cos(0.0f) == Catch::Approx(1.0f));
        CHECK(Opal::Cos(Opal::k_pi<Opal::f32> * 2) == Catch::Approx(1.0f));
        CHECK(Opal::Cos(Opal::k_pi<Opal::f32>) == Catch::Approx(-1.0f));
        CHECK(Opal::IsEqual(0.0f, Opal::Cos(Opal::k_pi<Opal::f32> + Opal::k_half_pi<Opal::f32>), k_epsilon));
        CHECK(Opal::IsEqual(0.0f, Opal::Cos(Opal::k_half_pi<Opal::f32>), k_epsilon));

        CHECK(Opal::Tan(0.0f) == Catch::Approx(0.0f));
        CHECK(Opal::Tan(Opal::k_quarter_pi<Opal::f32>) == Catch::Approx(1.0f));
        CHECK(Opal::IsEqual(1.0f, Opal::Tan(Opal::k_pi<Opal::f32> + Opal::k_quarter_pi<Opal::f32>), k_epsilon));
        CHECK(Opal::IsEqual(0.0f, Opal::Tan(Opal::k_pi<Opal::f32> * 2), k_epsilon));
    }
    SECTION("double")
    {
        constexpr double k_epsilon = 1e-15;
        CHECK(Opal::Sin(0.0) == Catch::Approx(0.0));
        CHECK(Opal::Sin(Opal::k_half_pi<Opal::f64>) == Catch::Approx(1.0));
        CHECK(Opal::Sin(Opal::k_pi<Opal::f64> + Opal::k_half_pi<Opal::f64>) == Catch::Approx(-1.0));
        CHECK(Opal::IsEqual(0.0, Opal::Sin(Opal::k_pi<Opal::f64>), k_epsilon));
        CHECK(Opal::IsEqual(0.0, Opal::Sin(Opal::k_pi<Opal::f64> * 2), k_epsilon));

        CHECK(Opal::Cos(0.0) == Catch::Approx(1.0));
        CHECK(Opal::Cos(Opal::k_pi<Opal::f64> * 2) == Catch::Approx(1.0));
        CHECK(Opal::Cos(Opal::k_pi<Opal::f64>) == Catch::Approx(-1.0));
        CHECK(Opal::IsEqual(0.0, Opal::Cos(Opal::k_pi<Opal::f64> + Opal::k_half_pi<Opal::f64>), k_epsilon));
        CHECK(Opal::IsEqual(0.0, Opal::Cos(Opal::k_half_pi<Opal::f64>), k_epsilon));

        CHECK(Opal::Tan(0.0) == Catch::Approx(0.0));
        CHECK(Opal::Tan(Opal::k_quarter_pi<Opal::f64>) == Catch::Approx(1.0));
        CHECK(Opal::IsEqual(1.0, Opal::Tan(Opal::k_pi<Opal::f64> + Opal::k_quarter_pi<Opal::f64>), k_epsilon));
        CHECK(Opal::IsEqual(0.0, Opal::Tan(Opal::k_pi<Opal::f64> * 2), k_epsilon));
    }
}

TEST_CASE("LogNatural", "[BaseTests]")
{
    SECTION("float")
    {
        CHECK(Opal::LogNatural(128.0f) == Catch::Approx(4.852030263919617f));
        CHECK(Opal::LogNatural(1024.0f) == Catch::Approx(6.931471805599453f));
        CHECK(Opal::LogNatural(1.0f) == Catch::Approx(0.0f));
        CHECK(Opal::LogNatural(0.0f) == Catch::Approx(-Opal::k_infinity<Opal::f32>));
        CHECK(Opal::IsNaN(Opal::LogNatural(-1.0f)));
        CHECK(Opal::LogNatural(Opal::k_infinity<Opal::f32>) == Catch::Approx(Opal::k_infinity<Opal::f32>));
        CHECK(Opal::IsNaN(Opal::LogNatural(-Opal::k_infinity<Opal::f32>)));
        CHECK(Opal::IsNaN(Opal::LogNatural(NAN)));
    }
    SECTION("double")
    {
        CHECK(Opal::LogNatural(128.0) == Catch::Approx(4.852030263919617));
        CHECK(Opal::LogNatural(1024.0) == Catch::Approx(6.931471805599453));
        CHECK(Opal::LogNatural(1.0) == Catch::Approx(0.0));
        CHECK(Opal::LogNatural(0.0) == Catch::Approx(-Opal::k_infinity<Opal::f64>));
        CHECK(Opal::IsNaN(Opal::LogNatural(-1.0)));
        CHECK(Opal::LogNatural(Opal::k_infinity<Opal::f64>) == Catch::Approx(Opal::k_infinity<Opal::f64>));
        CHECK(Opal::IsNaN(Opal::LogNatural(-Opal::k_infinity<Opal::f64>)));
        CHECK(Opal::IsNaN(Opal::LogNatural(NAN)));
    }
}

TEST_CASE("Log2", "[BaseTests]")
{
    SECTION("float")
    {
        CHECK(Opal::Log2(128.0f) == Catch::Approx(7.0f));
        CHECK(Opal::Log2(1024.0f) == Catch::Approx(10.0f));
        CHECK(Opal::Log2(1.0f) == Catch::Approx(0.0f));
        CHECK(Opal::Log2(0.0f) == Catch::Approx(-Opal::k_infinity<Opal::f32>));
        CHECK(Opal::IsNaN(Opal::Log2(-1.0f)));
        CHECK(Opal::Log2(Opal::k_infinity<Opal::f32>) == Catch::Approx(Opal::k_infinity<Opal::f32>));
        CHECK(Opal::IsNaN(Opal::Log2(-Opal::k_infinity<Opal::f32>)));
        CHECK(Opal::IsNaN(Opal::Log2(NAN)));
    }
    SECTION("double")
    {
        CHECK(Opal::Log2(128.0) == Catch::Approx(7.0));
        CHECK(Opal::Log2(1024.0) == Catch::Approx(10.0));
        CHECK(Opal::Log2(1.0) == Catch::Approx(0.0));
        CHECK(Opal::Log2(0.0) == Catch::Approx(-Opal::k_infinity<Opal::f64>));
        CHECK(Opal::IsNaN(Opal::Log2(-1.0)));
        CHECK(Opal::Log2(Opal::k_infinity<Opal::f64>) == Catch::Approx(Opal::k_infinity<Opal::f64>));
        CHECK(Opal::IsNaN(Opal::Log2(-Opal::k_infinity<Opal::f64>)));
        CHECK(Opal::IsNaN(Opal::Log2(NAN)));
    }
}

TEST_CASE("Power", "[BaseTests]")
{
    SECTION("float")
    {
        CHECK(Opal::Power(2.0f, 2.0f) == Catch::Approx(4));
        CHECK(Opal::Power(2.0f, 3.0f) == Catch::Approx(8));
    }
    SECTION("double")
    {
        CHECK(Opal::Power(2.0, 2.0) == Catch::Approx(4));
        CHECK(Opal::Power(2.0, 3.0) == Catch::Approx(8));
    }
}

TEST_CASE("Abs of zero and constant evaluation", "[BaseTests]")
{
    static_assert(Opal::Abs(-3) == 3);
    static_assert(Opal::Abs(-2.5f) == 2.5f);
    static_assert(Opal::Abs(-0.0) == 0.0);
    CHECK_FALSE(std::signbit(Opal::Abs(-0.0f)));
    CHECK_FALSE(std::signbit(Opal::Abs(-0.0)));
    CHECK(Opal::Abs(-Opal::k_infinity<Opal::f32>) == Opal::k_infinity<Opal::f32>);
    CHECK(Opal::IsNaN(Opal::Abs(Opal::k_nan<Opal::f64>)));
}

TEST_CASE("IsEqual", "[BaseTests]")
{
    static_assert(Opal::IsEqual(1.0f, 1.05f, 0.1f));
    CHECK(Opal::IsEqual(Opal::k_infinity<Opal::f32>, Opal::k_infinity<Opal::f32>, 0.001f));
    CHECK_FALSE(Opal::IsEqual(Opal::k_infinity<Opal::f32>, -Opal::k_infinity<Opal::f32>, 0.001f));
    CHECK_FALSE(Opal::IsEqual(Opal::k_nan<Opal::f64>, Opal::k_nan<Opal::f64>, 1.0));
    CHECK_FALSE(Opal::IsEqual(1.0, 1.2, 0.1));
    CHECK(Opal::IsEqual(5, 7, 2));
}

TEST_CASE("Min and Max of NaN", "[BaseTests]")
{
    CHECK(Opal::Min(Opal::k_nan<Opal::f32>, 1.0f) == 1.0f);
    CHECK(Opal::IsNaN(Opal::Min(1.0f, Opal::k_nan<Opal::f32>)));
    CHECK(Opal::Max(Opal::k_nan<Opal::f32>, 1.0f) == 1.0f);
    CHECK(Opal::IsNaN(Opal::Max(1.0f, Opal::k_nan<Opal::f32>)));
}

TEST_CASE("Min and Max of many", "[BaseTests]")
{
    static_assert(Opal::Min(3, 1, 2) == 1);
    static_assert(Opal::Max(3, 1, 2) == 3);
    CHECK(Opal::Min(5.0f, 4.0f, 3.0f, -1.0f, 2.0f) == -1.0f);
    CHECK(Opal::Max(5.0, 4.0, 9.0, -1.0, 2.0) == 9.0);
    const Opal::u8 small = 7;
    const Opal::u8 large = 9;
    CHECK(Opal::Min(large, small, large) == small);

    constexpr Opal::MinMaxResult<int> k_range = Opal::MinMax(4, -2);
    static_assert(k_range.min == -2 && k_range.max == 4);
    const Opal::MinMaxResult<float> range = Opal::MinMax(1.5f, 2.5f);
    CHECK(range.min == 1.5f);
    CHECK(range.max == 2.5f);
}

TEST_CASE("Constexpr basics", "[BaseTests]")
{
    static_assert(Opal::Clamp(7, 0, 5) == 5);
    static_assert(Opal::Lerp(0.5, 2.0, 4.0) == 3.0);
    static_assert(Opal::Radians(180.0) == Opal::k_pi<double>);
    static_assert(Opal::Degrees(Opal::k_pi<double>) == 180.0);
    static_assert(Opal::IsNaN(Opal::k_nan<Opal::f32>));
    CHECK(Opal::Radians(180.0f) == Opal::k_pi<float>);
}

TEST_CASE("Constant templates", "[BaseTests]")
{
    STATIC_REQUIRE(Opal::k_pi<Opal::f32> == 3.14159265358979323846f);
    STATIC_REQUIRE(Opal::k_pi<Opal::f64> == 3.14159265358979323846);
    STATIC_REQUIRE(Opal::k_half_pi<Opal::f64> == 0.5 * Opal::k_pi<Opal::f64>);
    STATIC_REQUIRE(Opal::k_quarter_pi<Opal::f32> == 0.25f * Opal::k_pi<Opal::f32>);
    STATIC_REQUIRE(Opal::k_two_pi<Opal::f64> == 2 * Opal::k_pi<Opal::f64>);
    STATIC_REQUIRE(Opal::k_machine_epsilon<Opal::f32> == std::numeric_limits<float>::epsilon());
    STATIC_REQUIRE(Opal::k_machine_epsilon<Opal::f64> == std::numeric_limits<double>::epsilon());
    STATIC_REQUIRE(Opal::k_largest<Opal::f32> == std::numeric_limits<float>::max());
    STATIC_REQUIRE(Opal::k_largest<Opal::f64> == std::numeric_limits<double>::max());
    STATIC_REQUIRE(Opal::k_lowest<Opal::f32> == std::numeric_limits<float>::lowest());
    STATIC_REQUIRE(Opal::k_lowest<Opal::f64> == std::numeric_limits<double>::lowest());
    CHECK(Opal::k_inv_pi<Opal::f64> == Catch::Approx(1.0 / Opal::k_pi<Opal::f64>));
    CHECK(Opal::k_inv_two_pi<Opal::f64> == Catch::Approx(0.5 / Opal::k_pi<Opal::f64>));
    CHECK(Opal::k_inv_four_pi<Opal::f64> == Catch::Approx(0.25 / Opal::k_pi<Opal::f64>));
    CHECK(Opal::k_inv_four_pi<Opal::f32> == Catch::Approx(0.25f / Opal::k_pi<Opal::f32>));
    CHECK(Opal::k_sqrt_2<Opal::f64> == std::sqrt(2.0));
    CHECK(Opal::k_sqrt_2<Opal::f32> == std::sqrt(2.0f));
    CHECK(Opal::k_e<double> == Catch::Approx(std::exp(1.0)));
    CHECK(Opal::k_ln_2<double> == Catch::Approx(std::log(2.0)));
    CHECK(Opal::k_ln_10<double> == Catch::Approx(std::log(10.0)));
    CHECK(Opal::k_inv_sqrt_2<double> == Catch::Approx(1.0 / std::sqrt(2.0)));
    CHECK(Opal::k_degrees_to_radians<double> == Catch::Approx(Opal::k_pi<Opal::f64> / 180.0));
    CHECK(Opal::k_radians_to_degrees<double> == Catch::Approx(180.0 / Opal::k_pi<Opal::f64>));
}

TEST_CASE("Square, Sign and Saturate", "[BaseTests]")
{
    static_assert(Opal::Square(-3) == 9);
    CHECK(Opal::Square(1.5f) == 2.25f);

    static_assert(Opal::Sign(-7) == -1);
    static_assert(Opal::Sign(0) == 0);
    static_assert(Opal::Sign(12) == 1);
    CHECK(Opal::Sign(-0.5f) == -1.0f);
    CHECK(Opal::Sign(2.0) == 1.0);
    CHECK(Opal::Sign(-0.0) == 0.0);
    CHECK(Opal::Sign(Opal::k_nan<Opal::f32>) == 0.0f);

    static_assert(Opal::Saturate(1.5) == 1.0);
    CHECK(Opal::Saturate(-0.5f) == 0.0f);
    CHECK(Opal::Saturate(0.25f) == 0.25f);
}

TEST_CASE("Mod of infinity", "[BaseTests]")
{
    CHECK(Opal::IsNaN(Opal::Mod(Opal::k_infinity<Opal::f32>, 2.0f)));
    CHECK(Opal::Mod(3.0, Opal::k_infinity<Opal::f64>) == 3.0);
}

TEST_CASE("Sqrt special values", "[BaseTests]")
{
    CHECK(Opal::Sqrt(2.0f) == std::sqrt(2.0f));
    CHECK(Opal::Sqrt(2.0) == std::sqrt(2.0));
    CHECK(Opal::Sqrt(0.0f) == 0.0f);
    CHECK(std::signbit(Opal::Sqrt(-0.0)));
    CHECK(Opal::IsNaN(Opal::Sqrt(-1.0f)));
    CHECK(Opal::IsNaN(Opal::Sqrt(-1.0)));
    CHECK(Opal::Sqrt(Opal::k_infinity<Opal::f32>) == Opal::k_infinity<Opal::f32>);

    CHECK(Opal::InvSqrt(4.0f) == 0.5f);
    CHECK(Opal::InvSqrt(0.25) == 2.0);
    CHECK(Opal::InvSqrt(0.0f) == Opal::k_infinity<Opal::f32>);
}

TEST_CASE("Interpolation helpers", "[BaseTests]")
{
    static_assert(Opal::InverseLerp(3.0, 2.0, 4.0) == 0.5);
    CHECK(Opal::InverseLerp(6.0f, 2.0f, 4.0f) == 2.0f);
    CHECK(Opal::InverseLerp(1.0f, 4.0f, 2.0f) == 1.5f);

    static_assert(Opal::Remap(5.0, 0.0, 10.0, 100.0, 200.0) == 150.0);
    CHECK(Opal::Remap(-1.0f, 0.0f, 1.0f, 0.0f, 10.0f) == -10.0f);

    CHECK(Opal::SmoothStep(-1.0f, 0.0f, 1.0f) == 0.0f);
    CHECK(Opal::SmoothStep(0.0f, 0.0f, 1.0f) == 0.0f);
    CHECK(Opal::SmoothStep(0.5f, 0.0f, 1.0f) == 0.5f);
    CHECK(Opal::SmoothStep(0.25, 0.0, 1.0) == 0.15625);
    CHECK(Opal::SmoothStep(1.0f, 0.0f, 1.0f) == 1.0f);
    CHECK(Opal::SmoothStep(3.0f, 0.0f, 1.0f) == 1.0f);

    static_assert(Opal::MoveTowards(1.0, 5.0, 1.5) == 2.5);
    CHECK(Opal::MoveTowards(1.0f, 5.0f, 10.0f) == 5.0f);
    CHECK(Opal::MoveTowards(5.0f, 1.0f, 1.0f) == 4.0f);
    CHECK(Opal::MoveTowards(3.0f, 3.0f, 0.0f) == 3.0f);
}

TEST_CASE("Trunc and Fract", "[BaseTests]")
{
    CHECK(Opal::Trunc(2.7f) == 2.0f);
    CHECK(Opal::Trunc(-2.7f) == -2.0f);
    CHECK(Opal::Trunc(-2.7) == -2.0);

    CHECK(Opal::Fract(2.75f) == 0.75f);
    CHECK(Opal::Fract(-2.75f) == 0.25f);
    CHECK(Opal::Fract(3.0) == 0.0);
}

TEST_CASE("Float to integer", "[BaseTests]")
{
    SECTION("FloorToInt")
    {
        static_assert(Opal::SameAs<decltype(Opal::FloorToInt(1.0f)), Opal::i32>);
        static_assert(Opal::SameAs<decltype(Opal::FloorToInt<Opal::i64>(1.0)), Opal::i64>);
        CHECK(Opal::FloorToInt(1.5f) == 1);
        CHECK(Opal::FloorToInt(-1.5f) == -2);
        CHECK(Opal::FloorToInt(-2.0f) == -2);
        CHECK(Opal::FloorToInt(-0.0f) == 0);
        CHECK(Opal::FloorToInt(-0.25) == -1);
        CHECK(Opal::FloorToInt(-2147483648.0f) == -2147483647 - 1);
        CHECK(Opal::FloorToInt<Opal::i64>(-1e12) == -1000000000000ll);
    }
    SECTION("CeilToInt")
    {
        CHECK(Opal::CeilToInt(1.5f) == 2);
        CHECK(Opal::CeilToInt(-1.5f) == -1);
        CHECK(Opal::CeilToInt(2.0f) == 2);
        CHECK(Opal::CeilToInt(0.25) == 1);
        CHECK(Opal::CeilToInt(-0.75) == 0);
    }
    SECTION("RoundToInt")
    {
        CHECK(Opal::RoundToInt(0.5f) == 1);
        CHECK(Opal::RoundToInt(1.5f) == 2);
        CHECK(Opal::RoundToInt(2.5f) == 3);
        CHECK(Opal::RoundToInt(-2.5f) == -3);
        CHECK(Opal::RoundToInt(-2.4f) == -2);
        CHECK(Opal::RoundToInt(0.49999997f) == 0);
        CHECK(Opal::RoundToInt(0.49999999999999994) == 0);
        CHECK(Opal::RoundToInt(16777215.0f) == 16777215);
        CHECK(Opal::RoundToInt<Opal::i64>(4503599627370495.5) == 4503599627370496ll);
    }
    SECTION("TruncToInt")
    {
        CHECK(Opal::TruncToInt(1.9f) == 1);
        CHECK(Opal::TruncToInt(-1.9f) == -1);
        CHECK(Opal::TruncToInt<Opal::i16>(-300.5) == -300);
    }
    SECTION("Matches the floating point forms")
    {
        Opal::i32 mismatches = 0;
        for (Opal::i32 step = -4000; step <= 4000; ++step)
        {
            const Opal::f32 value = static_cast<Opal::f32>(step) * 0.125f;
            mismatches += Opal::FloorToInt(value) != static_cast<Opal::i32>(Opal::Floor(value));
            mismatches += Opal::CeilToInt(value) != static_cast<Opal::i32>(Opal::Ceil(value));
            mismatches += Opal::RoundToInt(value) != static_cast<Opal::i32>(Opal::Round(value));
            mismatches += Opal::TruncToInt(value) != static_cast<Opal::i32>(Opal::Trunc(value));
        }
        CHECK(mismatches == 0);
    }
    SECTION("Ends of the range")
    {
        constexpr Opal::i32 k_lowest = -2147483647 - 1;
        CHECK(Opal::TruncToInt(-2147483648.5) == k_lowest);
        CHECK(Opal::CeilToInt(-2147483648.5) == k_lowest);
        CHECK(Opal::RoundToInt(-2147483648.4) == k_lowest);
        CHECK(Opal::FloorToInt(2147483647.5) == 2147483647);
        CHECK(Opal::TruncToInt(2147483647.9) == 2147483647);
        CHECK(Opal::RoundToInt(2147483647.4) == 2147483647);
        CHECK(Opal::FloorToInt<Opal::i16>(32767.9f) == 32767);
        CHECK(Opal::TruncToInt<Opal::i16>(-32768.9f) == -32768);
    }
#if defined(OPAL_DEBUG)
    SECTION("Out of range")
    {
        REQUIRE_CONTRACT_VIOLATION(Opal::RoundToInt<Opal::i16>(32767.5f));
        REQUIRE_CONTRACT_VIOLATION(Opal::CeilToInt<Opal::i16>(32767.5f));
        REQUIRE_CONTRACT_VIOLATION(Opal::CeilToInt(2147483647.5));
        REQUIRE_CONTRACT_VIOLATION(Opal::RoundToInt(2147483647.5));
        REQUIRE_CONTRACT_VIOLATION(Opal::FloorToInt(-2147483648.5));
        REQUIRE_CONTRACT_VIOLATION(Opal::RoundToInt(-2147483648.5));
        REQUIRE_CONTRACT_VIOLATION(Opal::FloorToInt(3e9f));
        REQUIRE_CONTRACT_VIOLATION(Opal::RoundToInt(-3e9));
        REQUIRE_CONTRACT_VIOLATION(Opal::TruncToInt<Opal::i8>(128.0f));
        REQUIRE_CONTRACT_VIOLATION(Opal::CeilToInt(Opal::k_nan<Opal::f32>));
    }
#endif
}

TEST_CASE("SinCos", "[BaseTests]")
{
    for (const double angle : {0.0, 0.5, -1.25, 3.0, 100.0})
    {
        double sin_value = 0;
        double cos_value = 0;
        Opal::SinCos(angle, sin_value, cos_value);
        CHECK(sin_value == std::sin(angle));
        CHECK(cos_value == std::cos(angle));
    }
    float sin_value = 0;
    float cos_value = 0;
    Opal::SinCos(0.75f, sin_value, cos_value);
    CHECK(sin_value == std::sin(0.75f));
    CHECK(cos_value == std::cos(0.75f));
}

TEST_CASE("WrapAngle and DeltaAngle", "[BaseTests]")
{
    constexpr double k_epsilon = 1e-12;
    CHECK(Opal::WrapAngle(0.0) == 0.0);
    CHECK(Opal::IsEqual(Opal::Abs(Opal::WrapAngle(3 * Opal::k_pi<double>)), Opal::k_pi<double>, k_epsilon));
    CHECK(Opal::IsEqual(Opal::WrapAngle(Opal::k_two_pi<double> + 0.5), 0.5, k_epsilon));
    CHECK(Opal::IsEqual(Opal::WrapAngle(-Opal::k_two_pi<double> - 0.5), -0.5, k_epsilon));
    CHECK(Opal::IsEqual(Opal::WrapAngle(10.0), 10.0 - 4 * Opal::k_pi<double>, k_epsilon));
    CHECK(Opal::IsEqual(Opal::WrapAngle(4.0f), 4.0f - Opal::k_two_pi<float>, 1e-6f));

    Opal::i32 failures = 0;
    for (Opal::i32 step = -60; step <= 60; ++step)
    {
        const double angle = step * 0.37;
        const double wrapped = Opal::WrapAngle(angle);
        failures += wrapped < -Opal::k_pi<double> || wrapped > Opal::k_pi<double>;
        failures += !Opal::IsEqual(std::sin(wrapped), std::sin(angle), 1e-12);
        failures += !Opal::IsEqual(std::cos(wrapped), std::cos(angle), 1e-12);
    }
    CHECK(failures == 0);

    CHECK(Opal::IsEqual(Opal::DeltaAngle(Opal::Radians(350.0), Opal::Radians(10.0)), Opal::Radians(20.0), k_epsilon));
    CHECK(Opal::IsEqual(Opal::DeltaAngle(Opal::Radians(10.0), Opal::Radians(350.0)), Opal::Radians(-20.0), k_epsilon));
    CHECK(Opal::IsEqual(Opal::DeltaAngle(1.0f, 2.0f), 1.0f, 1e-6f));
}

TEST_CASE("Exponentials and logarithms", "[BaseTests]")
{
    CHECK(Opal::Exp(0.0f) == 1.0f);
    CHECK(Opal::Exp(1.0) == Catch::Approx(Opal::k_e<double>));
    CHECK(Opal::Exp(1000.0) == Opal::k_infinity<Opal::f64>);

    CHECK(Opal::Exp2(10.0f) == 1024.0f);
    CHECK(Opal::Exp2(-1.0) == 0.5);

    CHECK(Opal::Log10(1000.0) == 3.0);
    CHECK(Opal::Log10(1.0f) == 0.0f);
    CHECK(Opal::Log10(0.0) == -Opal::k_infinity<Opal::f64>);
    CHECK(Opal::IsNaN(Opal::Log10(-1.0f)));
}

TEST_CASE("Log2 is exact on powers of two", "[BaseTests]")
{
    Opal::i32 mismatches = 0;
    for (Opal::i32 exponent = -30; exponent < 30; ++exponent)
    {
        mismatches += Opal::Log2(std::ldexp(1.0f, exponent)) != static_cast<Opal::f32>(exponent);
        mismatches += Opal::Log2(std::ldexp(1.0, exponent)) != static_cast<Opal::f64>(exponent);
    }
    CHECK(mismatches == 0);
    CHECK(static_cast<Opal::i32>(Opal::Log2(8.0)) == 3);
}

TEST_CASE("IsEqualRelative", "[BaseTests]")
{
    static_assert(Opal::IsEqualRelative(100.0, 100.5, 0.01));
    CHECK(Opal::IsEqualRelative(1e20f, 1.0000001e20f, 1e-6f));
    CHECK_FALSE(Opal::IsEqualRelative(1e20f, 1.1e20f, 1e-6f));
    CHECK(Opal::IsEqualRelative(-3.0, -3.0000000001, 1e-9));
    CHECK_FALSE(Opal::IsEqualRelative(-3.0, 3.0, 1e-9));
    CHECK(Opal::IsEqualRelative(0.0, 0.0, 1e-9));
    CHECK(Opal::IsEqualRelative(0.0, -0.0, 1e-9));
    CHECK_FALSE(Opal::IsEqualRelative(0.0, 1e-300, 1e-9));
    CHECK(Opal::IsEqualRelative(Opal::k_infinity<double>, Opal::k_infinity<double>, 1e-9));
    CHECK_FALSE(Opal::IsEqualRelative(Opal::k_infinity<double>, Opal::k_largest<Opal::f64>, 0.5));
    CHECK_FALSE(Opal::IsEqualRelative(Opal::k_largest<Opal::f64>, -Opal::k_largest<Opal::f64>, 1.0));
    CHECK_FALSE(Opal::IsEqualRelative(Opal::k_nan<float>, Opal::k_nan<float>, 1.0f));
    CHECK_FALSE(Opal::IsEqualRelative(1.0f, Opal::k_nan<float>, 1.0f));
}

TEST_CASE("Infinity and NaN templates", "[BaseTests]")
{
    STATIC_REQUIRE(Opal::k_infinity<Opal::f32> == std::numeric_limits<float>::infinity());
    STATIC_REQUIRE(Opal::k_infinity<Opal::f64> == std::numeric_limits<double>::infinity());
    STATIC_REQUIRE(-Opal::k_infinity<Opal::f32> == -std::numeric_limits<float>::infinity());
    CHECK(Opal::IsNaN(Opal::k_nan<float>));
    CHECK(Opal::IsNaN(Opal::k_nan<double>));
}

TEST_CASE("WrapAngle stays in range", "[BaseTests]")
{
    CHECK(Opal::WrapAngle(Opal::k_pi<double>) == Opal::k_pi<double>);
    CHECK(Opal::WrapAngle(-Opal::k_pi<double>) == -Opal::k_pi<double>);
    CHECK(Opal::WrapAngle(Opal::k_pi<float>) == Opal::k_pi<float>);
    CHECK(Opal::WrapAngle(-Opal::k_pi<float>) == -Opal::k_pi<float>);
    CHECK(Opal::WrapAngle(1.25f) == 1.25f);
    CHECK(Opal::WrapAngle(-3.0) == -3.0);

    Opal::i32 failures = 0;
    for (Opal::i32 turns = -200; turns <= 200; ++turns)
    {
        for (Opal::i32 nudge = -3; nudge <= 3; ++nudge)
        {
            const Opal::f32 half_turns = static_cast<Opal::f32>(2 * turns + 1);
            Opal::f32 angle = half_turns * Opal::k_pi<Opal::f32>;
            for (Opal::i32 step = 0; step < Opal::Abs(nudge); ++step)
            {
                angle = std::nextafter(angle, nudge < 0 ? -Opal::k_infinity<Opal::f32> : Opal::k_infinity<Opal::f32>);
            }
            const Opal::f32 wrapped = Opal::WrapAngle(angle);
            failures += wrapped < -Opal::k_pi<Opal::f32> || wrapped > Opal::k_pi<Opal::f32>;
            failures += Opal::WrapAngle(wrapped) != wrapped;
        }
    }
    CHECK(failures == 0);
}
