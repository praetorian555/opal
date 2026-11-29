#pragma once

#include <float.h>

#include "opal/defines.h"
#include "opal/type-traits.h"
#include "opal/types.h"

namespace Opal
{

// ------------------------------------------------------------------------------------------------
// Constants for a floating point type T, written k_pi<f32> or k_pi<T>.
// ------------------------------------------------------------------------------------------------

template <FloatingPoint T>
inline constexpr T k_pi = static_cast<T>(3.1415926535897932384626433832795028841971693993751058209749445923);
template <FloatingPoint T>
inline constexpr T k_two_pi = static_cast<T>(6.2831853071795864769252867665590057683943387987502116419498891846);
template <FloatingPoint T>
inline constexpr T k_half_pi = static_cast<T>(1.5707963267948966192313216916397514420985846996875529104874722961);
template <FloatingPoint T>
inline constexpr T k_quarter_pi = static_cast<T>(0.7853981633974483096156608458198757210492923498437764552437361480);
template <FloatingPoint T>
inline constexpr T k_inv_pi = static_cast<T>(0.3183098861837906715377675267450287240689192914809128974953346881);
template <FloatingPoint T>
inline constexpr T k_inv_two_pi = static_cast<T>(0.1591549430918953357688837633725143620344596457404564487476673440);
template <FloatingPoint T>
inline constexpr T k_inv_four_pi = static_cast<T>(0.0795774715459476678844418816862571810172298228702282243738336720);
template <FloatingPoint T>
inline constexpr T k_e = static_cast<T>(2.7182818284590452353602874713526624977572470936999595749669676277);
template <FloatingPoint T>
inline constexpr T k_ln_2 = static_cast<T>(0.6931471805599453094172321214581765680755001343602552541206800094);
template <FloatingPoint T>
inline constexpr T k_ln_10 = static_cast<T>(2.3025850929940456840179914546843642076011014886287729760333279009);
template <FloatingPoint T>
inline constexpr T k_sqrt_2 = static_cast<T>(1.4142135623730950488016887242096980785696718753769480731766797379);
template <FloatingPoint T>
inline constexpr T k_inv_sqrt_2 = static_cast<T>(0.7071067811865475244008443621048490392848359376884740365883398689);

/** Multiply degrees by this to get radians. */
template <FloatingPoint T>
inline constexpr T k_degrees_to_radians = static_cast<T>(0.0174532925199432957692369076848861271344287188854172545609719144);
/** Multiply radians by this to get degrees. */
template <FloatingPoint T>
inline constexpr T k_radians_to_degrees = static_cast<T>(57.295779513082320876798154814105170332405472466564321549160243861);

/** Difference between one and the next larger representable value. */
template <FloatingPoint T>
inline constexpr T k_machine_epsilon = FLT_EPSILON;
template <>
inline constexpr f64 k_machine_epsilon<f64> = DBL_EPSILON;

/** Largest finite value. */
template <FloatingPoint T>
inline constexpr T k_largest = FLT_MAX;
template <>
inline constexpr f64 k_largest<f64> = DBL_MAX;

/** Lowest finite value, the negative of the largest. */
template <FloatingPoint T>
inline constexpr T k_lowest = -k_largest<T>;

#if defined(OPAL_COMPILER_MSVC)
template <FloatingPoint T>
inline constexpr T k_infinity = static_cast<T>(1e300 * 1e300);
#elif defined(OPAL_COMPILER_GCC) || defined(OPAL_COMPILER_CLANG)
template <FloatingPoint T>
inline constexpr T k_infinity = static_cast<T>(__builtin_inf());
#else
#error No definition for infinity constants!
#endif

template <FloatingPoint T>
inline constexpr T k_nan = static_cast<T>(__builtin_nan(""));

}  // namespace Opal
