#pragma once

#include <cmath>
#include <type_traits>

#if defined(__SSE2__) || defined(_M_X64) || (defined(_M_IX86_FP) && _M_IX86_FP >= 2)
#define OPAL_MATH_SSE2 1
#include <emmintrin.h>
#endif

#include "opal/assert.h"
#include "opal/math-constants.h"
#include "opal/type-traits.h"

namespace Opal
{

template <typename T>
inline constexpr bool k_is_fixed_point_value = false;

/**
 * @brief Concept that checks if a type is a FixedPoint.
 * @tparam T The type to be evaluated.
 */
template <typename T>
concept IsFixedPoint = k_is_fixed_point_value<typename RemoveConstVolatile<T>::Type>;

/**
 * @brief Concept that checks if a type is a real number type, meaning either a floating point or a fixed point one.
 * @tparam T The type to be evaluated.
 */
template <typename T>
concept FloatingPointOrFixedPoint = FloatingPoint<T> || IsFixedPoint<T>;

/**
 * @brief The type a length or a distance between values of type T is measured in: T itself when it is a floating point type,
 * f64 otherwise.
 * @tparam T Component type.
 */
template <typename T>
using RealType = ConditionalType<FloatingPoint<T>, T, f64>;

/**
 * @brief Returns the absolute value of the given value.
 * @tparam T Value type.
 * @param value The value to take the absolute value of.
 * @return The absolute value of the given value. For a floating point type, positive zero for either zero.
 */
template <typename T>
[[nodiscard]] constexpr T Abs(T value);

/**
 * @brief Checks if the given values are equal within the given epsilon.
 * @tparam T Value type.
 * @param a First value.
 * @param b Second value.
 * @param epsilon Largest absolute difference that still counts as equal.
 * @return True if the values are equal or differ by no more than epsilon, false otherwise. Two infinities of the same sign are
 * equal. NaN is equal to nothing.
 */
template <typename T>
[[nodiscard]] constexpr bool IsEqual(T a, T b, T epsilon);

/**
 * @brief Checks if the given values are equal within an epsilon relative to their size.
 * @tparam T Value type. Must be a floating point type.
 * @param a First value.
 * @param b Second value.
 * @param relative_epsilon Largest difference that still counts as equal, as a fraction of the larger magnitude of the two.
 * @return True if the values are equal or differ by no more than relative_epsilon times the larger magnitude, false otherwise.
 * Nothing but zero is equal to zero, so for values that can be near zero, combine it with IsEqual. Two infinities of the same
 * sign are equal, an infinity is equal to no finite value and NaN is equal to nothing.
 */
template <FloatingPoint T>
[[nodiscard]] constexpr bool IsEqualRelative(T a, T b, T relative_epsilon);

/**
 * @brief Returns the minimum of the given values.
 * @tparam T Value type.
 * @param a First value.
 * @param b Second value.
 * @return The smaller of the two values. When they are unordered, because either is NaN, the second one.
 */
template <typename T>
[[nodiscard]] constexpr T Min(T a, T b);

/**
 * @brief Returns the minimum of three or more values, all of the same type.
 * @return The smallest of the values, comparing them left to right as Min of two does.
 */
template <typename T, typename... Rest>
    requires(SameAs<T, Rest> && ...)
[[nodiscard]] constexpr T Min(T a, T b, T c, Rest... rest);

/**
 * @brief Returns the maximum of the given values.
 * @tparam T Value type.
 * @param a First value.
 * @param b Second value.
 * @return The larger of the two values. When they are unordered, because either is NaN, the second one.
 */
template <typename T>
[[nodiscard]] constexpr T Max(T a, T b);

/**
 * @brief Returns the maximum of three or more values, all of the same type.
 * @return The largest of the values, comparing them left to right as Max of two does.
 */
template <typename T, typename... Rest>
    requires(SameAs<T, Rest> && ...)
[[nodiscard]] constexpr T Max(T a, T b, T c, Rest... rest);

/**
 * @brief The smaller and the larger of two values.
 * @tparam T Value type.
 */
template <typename T>
struct MinMaxResult
{
    T min;
    T max;
};

/**
 * @brief Returns both the minimum and the maximum of the given values.
 * @tparam T Value type.
 * @param a First value.
 * @param b Second value.
 * @return Min(a, b) and Max(a, b).
 */
template <typename T>
[[nodiscard]] constexpr MinMaxResult<T> MinMax(T a, T b);

/**
 * Checks if the given value is NaN.
 * @tparam T Value type.
 * @param value The value to check.
 * @return True if the given value is NaN, false otherwise.
 */
template <typename T>
[[nodiscard]] constexpr bool IsNaN(T value);

/**
 * @brief Checks if the given value is finite.
 * @tparam T Value type.
 * @param value The value to check.
 * @return True if the given value is finite, false otherwise. A type with no infinities is always finite.
 */
template <typename T>
[[nodiscard]] bool IsFinite(T value);

/**
 * @brief Converts the given degrees to radians.
 * @tparam T Value type. Must be a floating point type.
 * @param degrees The degrees to convert.
 * @return The given degrees in radians.
 */
template <FloatingPoint T>
[[nodiscard]] constexpr T Radians(T degrees);

/**
 * @brief Converts the given radians to degrees.
 * @tparam T Value type. Must be a floating point type.
 * @param radians The radians to convert.
 * @return The given radians in degrees.
 */
template <FloatingPoint T>
[[nodiscard]] constexpr T Degrees(T radians);

/**
 * Clamps the given value between the given low and high values.
 * @tparam T Value type.
 * @param value Value to clamp.
 * @param low Low value.
 * @param high High value. Must not be less than low.
 * @return The clamped value.
 */
template <typename T>
[[nodiscard]] constexpr T Clamp(T value, T low, T high);

/**
 * @brief Clamps the given value between zero and one.
 * @tparam T Value type. Must be a floating point type.
 * @param value Value to clamp.
 * @return The clamped value.
 */
template <FloatingPoint T>
[[nodiscard]] constexpr T Saturate(T value);

/**
 * @brief Returns the value multiplied by itself.
 * @tparam T Value type.
 * @param value The value to square.
 * @return value * value.
 */
template <typename T>
[[nodiscard]] constexpr T Square(T value);

/**
 * @brief Returns the sign of the given value.
 * @tparam T Value type. Must be a floating point or a signed integer type.
 * @param value The value to take the sign of.
 * @return Minus one for a negative value, one for a positive one and zero for zero, either zero and NaN.
 */
template <typename T>
    requires(FloatingPoint<T> || SignedIntegral<T>)
[[nodiscard]] constexpr T Sign(T value);

/**
 * @brief Returns the remainder of A / B.
 * @param a The dividend.
 * @param b The divisor. Must not be zero for an integer type.
 * @return The remainder of A / B. Result will have the same sign as A. If A or B is NaN, A is infinite or B is 0, NaN is
 * returned.
 */
template <typename T>
[[nodiscard]] T Mod(T a, T b);

/**
 * @brief Returns the square root of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to take the square root of.
 * @return The square root of the given value. NaN for a negative value.
 */
template <FloatingPoint T>
[[nodiscard]] T Sqrt(T value);

/**
 * @brief Returns one divided by the square root of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to take the inverse square root of.
 * @return 1 / Sqrt(value). Positive infinity for zero.
 */
template <FloatingPoint T>
[[nodiscard]] T InvSqrt(T value);

/**
 * Returns the linear interpolation between the given values.
 * @tparam T Value type. Must be a floating point type.
 * @param t The interpolation factor.
 * @param p0 The first value.
 * @param p1 The second value.
 * @return The linear interpolation between the given values.
 */
template <FloatingPoint T>
[[nodiscard]] constexpr T Lerp(T t, T p0, T p1);

/**
 * @brief Returns the interpolation factor that gives the value when interpolating between p0 and p1, the inverse of Lerp.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to find the factor of.
 * @param p0 The value at factor zero.
 * @param p1 The value at factor one. Must differ from p0.
 * @return The factor, outside of zero to one when the value lies outside of p0 to p1.
 */
template <FloatingPoint T>
[[nodiscard]] constexpr T InverseLerp(T value, T p0, T p1);

/**
 * @brief Maps the value from one range onto another, keeping where it lies relative to the ends.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to map.
 * @param in_low Start of the range the value is in.
 * @param in_high End of the range the value is in. Must differ from in_low.
 * @param out_low Start of the range to map onto.
 * @param out_high End of the range to map onto.
 * @return The mapped value. Not clamped to the output range.
 */
template <FloatingPoint T>
[[nodiscard]] constexpr T Remap(T value, T in_low, T in_high, T out_low, T out_high);

/**
 * @brief Hermite interpolation between zero and one as the value moves from edge0 to edge1.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to interpolate by.
 * @param edge0 The value at which the result is zero.
 * @param edge1 The value at which the result is one. Must differ from edge0.
 * @return Zero at or before edge0, one at or after edge1 and a smooth curve between them.
 */
template <FloatingPoint T>
[[nodiscard]] constexpr T SmoothStep(T value, T edge0, T edge1);

/**
 * @brief Moves the current value towards the target by no more than the given step.
 * @tparam T Value type. Must be a floating point type.
 * @param current The value to move.
 * @param target The value to move towards.
 * @param max_delta The largest step to take. Must not be negative.
 * @return The target if it is within max_delta of the current value, otherwise the current value moved by max_delta towards it.
 */
template <FloatingPoint T>
[[nodiscard]] constexpr T MoveTowards(T current, T target, T max_delta);

/**
 * @brief Returns the rounded value.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to round.
 * @return The rounded value. If the value is exactly halfway between two integers, the rounding is
 * done away from zero.
 */
template <FloatingPoint T>
[[nodiscard]] T Round(T value);

/**
 * @brief Returns the floor of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to take the floor of.
 * @return The floor of the given value.
 */
template <FloatingPoint T>
[[nodiscard]] T Floor(T value);

/**
 * @brief Returns the ceil of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to take the ceil of.
 * @return The ceil of the given value.
 */
template <FloatingPoint T>
[[nodiscard]] T Ceil(T value);

/**
 * @brief Returns the given value with its fractional part removed.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to truncate.
 * @return The integer closest to the value that is not further from zero than it.
 */
template <FloatingPoint T>
[[nodiscard]] T Trunc(T value);

/**
 * @brief Returns the fractional part of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to take the fractional part of.
 * @return value - Floor(value), which is zero or more and less than one, except that it rounds to one for a negative value
 * very close to an integer.
 */
template <FloatingPoint T>
[[nodiscard]] T Fract(T value);

/**
 * @brief Rounds the value down to an integer and returns it as an integer type.
 * @tparam R Integer type to return. Defaults to i32.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to round. The result must fit in R; anything else, NaN included, is a contract violation.
 * @return The largest integer that is not greater than the value.
 */
template <SignedIntegral R = i32, FloatingPoint T>
[[nodiscard]] R FloorToInt(T value);

/**
 * @brief Rounds the value up to an integer and returns it as an integer type.
 * @tparam R Integer type to return. Defaults to i32.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to round. The result must fit in R; anything else, NaN included, is a contract violation.
 * @return The smallest integer that is not less than the value.
 */
template <SignedIntegral R = i32, FloatingPoint T>
[[nodiscard]] R CeilToInt(T value);

/**
 * @brief Rounds the value to the nearest integer and returns it as an integer type.
 * @tparam R Integer type to return. Defaults to i32.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to round. The result must fit in R; anything else, NaN included, is a contract violation.
 * @return The nearest integer, away from zero when the value is halfway between two, as Round does.
 */
template <SignedIntegral R = i32, FloatingPoint T>
[[nodiscard]] R RoundToInt(T value);

/**
 * @brief Drops the fractional part of the value and returns it as an integer type.
 * @tparam R Integer type to return. Defaults to i32.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to truncate. The result must fit in R; anything else, NaN included, is a contract violation.
 * @return The integer closest to the value that is not further from zero than it.
 */
template <SignedIntegral R = i32, FloatingPoint T>
[[nodiscard]] R TruncToInt(T value);

/**
 * @brief Returns the sine of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param radians The value to take the sine of in radians.
 * @return The sine of the given value.
 */
template <FloatingPoint T>
[[nodiscard]] T Sin(T radians);

/**
 * @brief Returns the cosine of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param radians The value to take the cosine of in radians.
 * @return The cosine of the given value.
 */
template <FloatingPoint T>
[[nodiscard]] T Cos(T radians);

/**
 * @brief Computes the sine and the cosine of the given value together.
 * @tparam T Value type. Must be a floating point type.
 * @param radians The angle in radians.
 * @param out_sin Receives the sine of the angle.
 * @param out_cos Receives the cosine of the angle.
 */
template <FloatingPoint T>
void SinCos(T radians, T& out_sin, T& out_cos);

/**
 * @brief Returns the tangent of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param radians The value to take the tangent of in radians.
 * @return The tangent of the given value.
 */
template <FloatingPoint T>
[[nodiscard]] T Tan(T radians);

/**
 * @brief Returns the arc sine of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to take the arc sine of. Must be in the range of minus one to one.
 * @return The arc sine of the given value in radians, in the range of minus half pi to half pi.
 */
template <FloatingPoint T>
[[nodiscard]] T ArcSin(T value);

/**
 * @brief Returns the arc cosine of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to take the arc cosine of. Must be in the range of minus one to one.
 * @return The arc cosine of the given value in radians, in the range of zero to pi.
 */
template <FloatingPoint T>
[[nodiscard]] T ArcCos(T value);

/**
 * @brief Returns the arc tangent of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to take the arc tangent of.
 * @return The arc tangent of the given value in radians, in the range of minus half pi to half pi.
 */
template <FloatingPoint T>
[[nodiscard]] T ArcTan(T value);

/**
 * @brief Returns the angle between the positive x axis and the point (x, y).
 * @tparam T Value type. Must be a floating point type.
 * @param y The y coordinate of the point.
 * @param x The x coordinate of the point.
 * @return The angle in radians, in the range of minus pi to pi. Zero when both coordinates are zero.
 */
template <FloatingPoint T>
[[nodiscard]] T ArcTan2(T y, T x);

/**
 * @brief Wraps the angle into the range of minus pi to pi.
 * @tparam T Value type. Must be a floating point type.
 * @param radians The angle in radians.
 * @return The same direction as an angle from minus pi to pi. An angle already in that range comes back unchanged.
 */
template <FloatingPoint T>
[[nodiscard]] T WrapAngle(T radians);

/**
 * @brief Returns the shortest signed angle that turns one direction into another.
 * @tparam T Value type. Must be a floating point type.
 * @param from The starting angle in radians.
 * @param to The target angle in radians.
 * @return The angle in radians, from minus pi to pi, that added to from points the same way as to.
 */
template <FloatingPoint T>
[[nodiscard]] T DeltaAngle(T from, T to);

/**
 * @brief Returns the base raised to the exponent power.
 * @tparam T Value type. Must be a floating point type.
 * @param base The base.
 * @param exponent The exponent.
 * @return The base raised to the exponent power.
 */
template <FloatingPoint T>
[[nodiscard]] T Power(T base, T exponent);

/**
 * @brief Returns e raised to the given power.
 * @tparam T Value type. Must be a floating point type.
 * @param value The exponent.
 * @return e raised to the value. Positive infinity when the result is too large to represent.
 */
template <FloatingPoint T>
[[nodiscard]] T Exp(T value);

/**
 * @brief Returns two raised to the given power.
 * @tparam T Value type. Must be a floating point type.
 * @param value The exponent.
 * @return Two raised to the value, exact when the value is an integer and the result is representable.
 */
template <FloatingPoint T>
[[nodiscard]] T Exp2(T value);

/**
 * @brief Returns the logarithm base e of the given value.
 * @tparam T Value type. Must be a floating point type.
 * @param value The value to take the logarithm base e of.
 * @return The logarithm base e of the given value. If value is 1 it returns 0. If value is 0 it
 * returns negative infinity. If value is positive infinity, it returns positive infinity. If value
 * is negative, negative infinity or NaN, it returns NaN.
 */
template <FloatingPoint T>
[[nodiscard]] T LogNatural(T value);

/**
 * @brief Returns the logarithm base 2 of the given value.
 * @param value The value to take the logarithm base 2 of.
 * @return The logarithm base 2 of the given value, exact for a power of two. If value is 1 it returns 0. If value is 0 it
 * returns negative infinity. If value is positive infinity, it returns positive infinity. If value
 * is negative, negative infinity or NaN, it returns NaN.
 */
template <FloatingPoint T>
[[nodiscard]] T Log2(T value);

/**
 * @brief Returns the logarithm base 10 of the given value.
 * @param value The value to take the logarithm base 10 of.
 * @return The logarithm base 10 of the given value, exact for a power of ten that is representable. Zero, infinity, a negative
 * value and NaN give what they give for LogNatural.
 */
template <FloatingPoint T>
[[nodiscard]] T Log10(T value);

}  // namespace Opal

// Implementation //////////////////////////////////////////////////////////////////////////////////

template <typename T>
constexpr T Opal::Abs(T value)
{
    if constexpr (FloatingPoint<T>)
    {
        if (!std::is_constant_evaluated())
        {
            return std::fabs(value);
        }
        if (value == 0)
        {
            return T(0);
        }
    }
    return value >= 0 ? value : -value;
}

template <typename T>
constexpr bool Opal::IsEqual(T a, T b, T epsilon)
{
    return a == b || Abs(a - b) <= epsilon;
}

template <Opal::FloatingPoint T>
constexpr bool Opal::IsEqualRelative(T a, T b, T relative_epsilon)
{
    const T largest = Max(Abs(a), Abs(b));
    return a == b || (largest < k_infinity<T> && Abs(a - b) <= relative_epsilon * largest);
}

template <typename T>
constexpr T Opal::Min(T a, T b)
{
    return a < b ? a : b;
}

template <typename T, typename... Rest>
    requires(Opal::SameAs<T, Rest> && ...)
constexpr T Opal::Min(T a, T b, T c, Rest... rest)
{
    return Min(Min(a, b), c, rest...);
}

template <typename T>
constexpr T Opal::Max(T a, T b)
{
    return a > b ? a : b;
}

template <typename T, typename... Rest>
    requires(Opal::SameAs<T, Rest> && ...)
constexpr T Opal::Max(T a, T b, T c, Rest... rest)
{
    return Max(Max(a, b), c, rest...);
}

template <typename T>
constexpr Opal::MinMaxResult<T> Opal::MinMax(T a, T b)
{
    return {Min(a, b), Max(a, b)};
}

template <typename T>
constexpr bool Opal::IsNaN(T value)
{
    return value != value;
}

template <typename T>
bool Opal::IsFinite(T value)
{
    if constexpr (FloatingPoint<T>)
    {
        return std::isfinite(value);
    }
    else
    {
        return true;
    }
}

template <Opal::FloatingPoint T>
constexpr T Opal::Radians(T degrees)
{
    return k_degrees_to_radians<T> * degrees;
}

template <Opal::FloatingPoint T>
constexpr T Opal::Degrees(T radians)
{
    return k_radians_to_degrees<T> * radians;
}

template <typename T>
constexpr T Opal::Clamp(T value, T low, T high)
{
    return Min(Max(value, low), high);
}

template <Opal::FloatingPoint T>
constexpr T Opal::Saturate(T value)
{
    return Clamp(value, T(0), T(1));
}

template <typename T>
constexpr T Opal::Square(T value)
{
    return value * value;
}

template <typename T>
    requires(Opal::FloatingPoint<T> || Opal::SignedIntegral<T>)
constexpr T Opal::Sign(T value)
{
    return static_cast<T>(static_cast<i32>(T(0) < value) - static_cast<i32>(value < T(0)));
}

template <typename T>
T Opal::Mod(T a, T b)
{
    if constexpr (FloatingPoint<T>)
    {
        return std::fmod(a, b);
    }
    else
    {
        return a % b;
    }
}

template <Opal::FloatingPoint T>
T Opal::Sqrt(T value)
{
#if defined(OPAL_MATH_SSE2)
    if constexpr (SameAs<T, f32>)
    {
        return _mm_cvtss_f32(_mm_sqrt_ss(_mm_set_ps1(value)));
    }
    else
    {
        const __m128d v = _mm_set1_pd(value);
        return _mm_cvtsd_f64(_mm_sqrt_sd(v, v));
    }
#else
    return std::sqrt(value);
#endif
}

template <Opal::FloatingPoint T>
T Opal::InvSqrt(T value)
{
    return T(1) / Sqrt(value);
}

template <Opal::FloatingPoint T>
constexpr T Opal::Lerp(T t, T p0, T p1)
{
    return (1 - t) * p0 + t * p1;
}

template <Opal::FloatingPoint T>
constexpr T Opal::InverseLerp(T value, T p0, T p1)
{
    return (value - p0) / (p1 - p0);
}

template <Opal::FloatingPoint T>
constexpr T Opal::Remap(T value, T in_low, T in_high, T out_low, T out_high)
{
    return Lerp(InverseLerp(value, in_low, in_high), out_low, out_high);
}

template <Opal::FloatingPoint T>
constexpr T Opal::SmoothStep(T value, T edge0, T edge1)
{
    const T t = Saturate(InverseLerp(value, edge0, edge1));
    return t * t * (T(3) - T(2) * t);
}

template <Opal::FloatingPoint T>
constexpr T Opal::MoveTowards(T current, T target, T max_delta)
{
    const T delta = target - current;
    if (Abs(delta) <= max_delta)
    {
        return target;
    }
    return current + Sign(delta) * max_delta;
}

template <Opal::FloatingPoint T>
T Opal::Round(T value)
{
    return std::round(value);
}

template <Opal::FloatingPoint T>
T Opal::Floor(T value)
{
    return std::floor(value);
}

template <Opal::FloatingPoint T>
T Opal::Ceil(T value)
{
    return std::ceil(value);
}

template <Opal::FloatingPoint T>
T Opal::Trunc(T value)
{
    return std::trunc(value);
}

template <Opal::FloatingPoint T>
T Opal::Fract(T value)
{
    return value - Floor(value);
}

namespace Opal::Impl
{
/** Whether a value that is already a whole number fits in R. NaN does not. */
template <SignedIntegral R, FloatingPoint T>
constexpr bool IsWholeInIntegerRange(T value)
{
    constexpr T k_limit = static_cast<T>(static_cast<u64>(1) << (sizeof(R) * 8 - 1));
    return value >= -k_limit && value < k_limit;
}
}  // namespace Opal::Impl

template <Opal::SignedIntegral R, Opal::FloatingPoint T>
R Opal::FloorToInt(T value)
{
    OPAL_ASSERT(Impl::IsWholeInIntegerRange<R>(Floor(value)), "Value does not fit in the integer type");
    const R whole = static_cast<R>(value);
    return static_cast<R>(whole - static_cast<R>(static_cast<T>(whole) > value));
}

template <Opal::SignedIntegral R, Opal::FloatingPoint T>
R Opal::CeilToInt(T value)
{
    OPAL_ASSERT(Impl::IsWholeInIntegerRange<R>(Ceil(value)), "Value does not fit in the integer type");
    const R whole = static_cast<R>(value);
    return static_cast<R>(whole + static_cast<R>(static_cast<T>(whole) < value));
}

template <Opal::SignedIntegral R, Opal::FloatingPoint T>
R Opal::RoundToInt(T value)
{
    OPAL_ASSERT(Impl::IsWholeInIntegerRange<R>(Round(value)), "Value does not fit in the integer type");
    const R whole = static_cast<R>(value);
    const T fraction = value - static_cast<T>(whole);
    return static_cast<R>(whole + static_cast<R>(fraction >= T(0.5)) - static_cast<R>(fraction <= T(-0.5)));
}

template <Opal::SignedIntegral R, Opal::FloatingPoint T>
R Opal::TruncToInt(T value)
{
    OPAL_ASSERT(Impl::IsWholeInIntegerRange<R>(Trunc(value)), "Value does not fit in the integer type");
    return static_cast<R>(value);
}

template <Opal::FloatingPoint T>
T Opal::Sin(T radians)
{
    return std::sin(radians);
}

template <Opal::FloatingPoint T>
T Opal::Cos(T radians)
{
    return std::cos(radians);
}

template <Opal::FloatingPoint T>
void Opal::SinCos(T radians, T& out_sin, T& out_cos)
{
    out_sin = std::sin(radians);
    out_cos = std::cos(radians);
}

template <Opal::FloatingPoint T>
T Opal::Tan(T radians)
{
    return std::tan(radians);
}

template <Opal::FloatingPoint T>
T Opal::ArcSin(T value)
{
    return std::asin(value);
}

template <Opal::FloatingPoint T>
T Opal::ArcCos(T value)
{
    return std::acos(value);
}

template <Opal::FloatingPoint T>
T Opal::ArcTan(T value)
{
    return std::atan(value);
}

template <Opal::FloatingPoint T>
T Opal::ArcTan2(T y, T x)
{
    return std::atan2(y, x);
}

template <Opal::FloatingPoint T>
T Opal::WrapAngle(T radians)
{
    return std::remainder(radians, k_two_pi<T>);
}

template <Opal::FloatingPoint T>
T Opal::DeltaAngle(T from, T to)
{
    return WrapAngle(to - from);
}

template <Opal::FloatingPoint T>
T Opal::Power(T base, T exponent)
{
    return std::pow(base, exponent);
}

template <Opal::FloatingPoint T>
T Opal::Exp(T value)
{
    return std::exp(value);
}

template <Opal::FloatingPoint T>
T Opal::Exp2(T value)
{
    return std::exp2(value);
}

template <Opal::FloatingPoint T>
T Opal::LogNatural(T value)
{
    return std::log(value);
}

template <Opal::FloatingPoint T>
T Opal::Log2(T value)
{
    return std::log2(value);
}

template <Opal::FloatingPoint T>
T Opal::Log10(T value)
{
    return std::log10(value);
}
