#pragma once

#include "opal/assert.h"
#include "opal/math/fixed-point-vector.h"
#include "opal/math/matrix.h"
#include "opal/math/point3.h"
#include "opal/math/vector3.h"

namespace Opal
{

template <FloatingPointOrFixedPoint T>
class Quaternion
{
public:
    Vector3<T> vec;
    T w;

    /**
     * Default constructor. No initialization is done.
     */
    Quaternion();

    /**
     * @brief Construct a Quaternion using four T values.
     * @param ww - The T part of the Quaternion.
     * @param x - The i part of the Quaternion.
     * @param y - The j part of the Quaternion.
     * @param z - The k part of the Quaternion.
     */
    Quaternion(T ww, T x, T y, T z);

    /**
     * @brief Construct a Quaternion from a matrix. This uses only the upper left 3x3 part of the
     * matrix, which has to be a rotation.
     * @param transform - The transform to construct the Quaternion from.
     * @note The result is one of the two quaternions that stand for the rotation, and which of them
     * it is depends on the rotation.
     */
    explicit Quaternion(const Matrix4x4<T>& transform);

    template <Opal::FloatingPoint U>
    Quaternion(const Quaternion<U>& other);

    /**
     * @brief Construct a Quaternion from an axis and an angle.
     * @param axis - The axis to rotate around. It doesn't have to be normalized.
     * @param angle_degrees - The angle to rotate by in degrees.
     * @return The Quaternion representing the rotation.
     */
    static Quaternion FromAxisAngleDegrees(const Vector3<T>& axis, T angle_degrees);

    /**
     * @brief Construct a Quaternion from an axis and an angle.
     * @param axis - The axis to rotate around. It doesn't have to be normalized.
     * @param angle_radians - The angle to rotate by in radians.
     * @return The Quaternion representing the rotation.
     */
    static Quaternion FromAxisAngleRadians(const Vector3<T>& axis, T angle_radians);

    /**
     * @brief Construct an identity Quaternion. This is a Quaternion with all components set to zero
     * except for the real component which is set to one. It represents no rotation.
     */
    static Quaternion Identity();

    /**
     * Quaternion with all components set to zero.
     */
    static Quaternion Zero();

    /** Operator overloads. */

    bool operator==(const Quaternion& other) const;
    bool operator!=(const Quaternion& other) const;

    Quaternion& operator+=(const Quaternion& other);
    Quaternion& operator-=(const Quaternion& other);
    Quaternion& operator*=(const Quaternion& other);
    Quaternion& operator*=(T scalar);
    Quaternion& operator/=(T scalar);

    Quaternion operator*(T scalar) const;
    Quaternion operator/(T scalar) const;

    Matrix3x3<T> ToMatrix3x3() const;
    Matrix4x4<T> ToMatrix4x4() const;
};

template <Opal::FloatingPointOrFixedPoint T>
bool IsEqual(const Quaternion<T>& q1, const Quaternion<T>& q2, T epsilon);

template <Opal::FloatingPointOrFixedPoint T>
Quaternion<T> operator+(const Quaternion<T>& q);

template <Opal::FloatingPointOrFixedPoint T>
Quaternion<T> operator-(const Quaternion<T>& q);

template <Opal::FloatingPointOrFixedPoint T>
Quaternion<T> operator+(const Quaternion<T>& q1, const Quaternion<T>& q2);
template <Opal::FloatingPointOrFixedPoint T>
Quaternion<T> operator-(const Quaternion<T>& q1, const Quaternion<T>& q2);
template <Opal::FloatingPointOrFixedPoint T>
Quaternion<T> operator*(const Quaternion<T>& q1, const Quaternion<T>& q2);
template <Opal::FloatingPointOrFixedPoint T>
Quaternion<T> operator*(T scalar, const Quaternion<T>& q);

/**
 * Rotate vector by this Quaternion.
 * @tparam T Type of the Quaternion.
 * @param q Quaternion to rotate by.
 * @param vec Vector to rotate.
 * @return Returns a new Quaternion.
 */
template <Opal::FloatingPointOrFixedPoint T>
Vector3<T> operator*(const Quaternion<T>& q, const Vector3<T>& vec);

/**
 * Rotate point by this Quaternion.
 * @tparam T Type of the Quaternion.
 * @param q Quaternion to rotate by.
 * @param p point to rotate.
 * @return Returns a new Quaternion.
 */
template <Opal::FloatingPointOrFixedPoint T>
Point3<T> operator*(const Quaternion<T>& q, const Point3<T>& p);

/**
 * Checks if any of the components are NaN or infinite value.
 * @param q Quaternion to check.
 * @return True if any of the components are NaN or infinite value, false otherwise.
 */
template <Opal::FloatingPointOrFixedPoint T>
[[nodiscard]] bool ContainsNonFinite(const Quaternion<T>& q);

/**
 * Checks if any of the components are NaN.
 * @param q Quaternion to check.
 * @return True if any of the components are NaN, false otherwise.
 */
template <Opal::FloatingPointOrFixedPoint T>
[[nodiscard]] bool ContainsNaN(const Quaternion<T>& q);

/**
 * Calculate the length squared of a Quaternion.
 * @tparam T Type of the Quaternion.
 * @param q Quaternion to calculate the length squared of.
 * @return Returns the length squared of the Quaternion.
 */
template <Opal::FloatingPointOrFixedPoint T>
[[nodiscard]] T LengthSquared(const Quaternion<T>& q);

/**
 * Calculate the length of a Quaternion.
 * @tparam T Type of the Quaternion.
 * @param q Quaternion to calculate the length of.
 * @return Returns the length of the Quaternion.
 */
template <Opal::FloatingPointOrFixedPoint T>
[[nodiscard]] T Length(const Quaternion<T>& q);

/**
 * Calculate the dot product of two Quaternions.
 * @tparam T Type of the Quaternions.
 * @param q1 First Quaternion.
 * @param q2 Second Quaternion.
 * @return Returns the dot product of the two Quaternions.
 */
template <Opal::FloatingPointOrFixedPoint T>
T Dot(const Quaternion<T>& q1, const Quaternion<T>& q2);

/**
 * Normalize a Quaternion.
 * @tparam T Type of the Quaternion.
 * @param q Quaternion to normalize. Must not be zero; a zero quaternion is a contract violation.
 * @return Returns the normalized Quaternion in a new object.
 */
template <Opal::FloatingPointOrFixedPoint T>
Quaternion<T> Normalize(const Quaternion<T>& q);

/**
 * Perform linear interpolation between two Quaternions.
 * @tparam T Type of the Quaternions.
 * @param param Parameter to interpolate between the two Quaternions. Should be between 0 and 1.
 * @param q1 First Quaternion.
 * @param q2 Second Quaternion.
 * @return Returns the interpolated Quaternion in a new object. It turns the shorter way between the two rotations, so where q1
 * and q2 lie on opposite sides it moves towards -q2, which stands for the same rotation, and returns -q2 for a param of 1.
 * @note This operation is commutative but results in a non-constant angular velocity. If you want
 * absolute precision and constant angular velocity, use Slerp instead.
 * @see Slerp
 */
template <Opal::FloatingPointOrFixedPoint T>
Quaternion<T> Lerp(T param, const Quaternion<T>& q1, const Quaternion<T>& q2);

/**
 * Perform spherical linear interpolation between two Quaternions.
 * @tparam T Type of the Quaternions.
 * @param q1 First Quaternion.
 * @param q2 Second Quaternion.
 * @param param Parameter to interpolate between the two Quaternions. Should be between 0 and 1.
 * @return Returns the interpolated Quaternion in a new object. It turns the shorter way between the two rotations, so where q1
 * and q2 lie on opposite sides it moves towards -q2, which stands for the same rotation, and returns -q2 for a param of 1.
 * @note This operation is not commutative but provides constant angular velocity. If you want less
 * precision and commutative interpolation but can live with non-constant angular velocity, use Lerp
 * instead.
 * @see Lerp
 */
template <Opal::FloatingPointOrFixedPoint T>
Quaternion<T> Slerp(T param, const Quaternion<T>& q1, const Quaternion<T>& q2);

/**
 * @brief Get the conjugate of a Quaternion.
 * @tparam T Type of the Quaternion.
 * @param q - The Quaternion to get the conjugate of.
 * @return The conjugate of the Quaternion.
 */
template <Opal::FloatingPointOrFixedPoint T>
Quaternion<T> Conjugate(const Quaternion<T>& q);

/**
 * @brief Get the inverse of a Quaternion.
 * @tparam T Type of the Quaternion.
 * @param q - The Quaternion to get the inverse of.
 * @return The inverse of the Quaternion.
 */
template <Opal::FloatingPointOrFixedPoint T>
Quaternion<T> Inverse(const Quaternion<T>& q);

}  // namespace Math

// Implementation //////////////////////////////////////////////////////////////////////////////////

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T>::Quaternion()
{
    // Do nothing.
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T>::Quaternion(T ww, T x, T y, T z) : vec(x, y, z), w(ww)
{
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T>::Quaternion(const Matrix4x4<T>& transform)
{
    // A positive trace puts the real part above one half, far enough from zero for the division by it to be safe.
    // Everything else goes to the branch below, which divides by the largest of the other three.
    const T trace = transform.elements[0][0] + transform.elements[1][1] + transform.elements[2][2];

    if (trace > static_cast<T>(0))
    {
        const T root = Opal::Sqrt(trace + 1);
        w = root / 2;
        const T scalar = 1 / (2 * root);
        vec.x = (transform.elements[2][1] - transform.elements[1][2]) * scalar;
        vec.y = (transform.elements[0][2] - transform.elements[2][0]) * scalar;
        vec.z = (transform.elements[1][0] - transform.elements[0][1]) * scalar;
        return;
    }

    const int Next[3] = {1, 2, 0};

    // Figure out who is largest
    int i = 0;
    if (transform.elements[1][1] > transform.elements[0][0])
    {
        i = 1;
    }
    if (transform.elements[2][2] > transform.elements[i][i])
    {
        i = 2;
    }
    const int j = Next[i];
    const int k = Next[j];

    T scalar = Opal::Sqrt(
        (transform.elements[i][i] - (transform.elements[j][j] + transform.elements[k][k])) +
        static_cast<T>(1.0));
    T dir[3];
    dir[i] = scalar * static_cast<T>(0.5);
    if (scalar != static_cast<T>(0))
    {
        scalar = static_cast<T>(0.5) / scalar;
    }
    w = (transform.elements[k][j] - transform.elements[j][k]) * scalar;
    dir[j] = (transform.elements[j][i] + transform.elements[i][j]) * scalar;
    dir[k] = (transform.elements[k][i] + transform.elements[i][k]) * scalar;
    vec.x = dir[0];
    vec.y = dir[1];
    vec.z = dir[2];
}

template <Opal::FloatingPointOrFixedPoint T>
template <Opal::FloatingPoint U>
Opal::Quaternion<T>::Quaternion(const Quaternion<U>& other)
    : vec(static_cast<T>(other.vec.x), static_cast<T>(other.vec.y), static_cast<T>(other.vec.z)),
      w(static_cast<T>(other.w))
{
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::Quaternion<T>::FromAxisAngleDegrees(const Vector3<T>& axis,
                                                              T angle_degrees)
{
    return FromAxisAngleRadians(axis, Radians(angle_degrees));
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::Quaternion<T>::FromAxisAngleRadians(const Vector3<T>& axis,
                                                              T angle_radians)
{
    const T s = Sin(angle_radians / 2);
    const T c = Cos(angle_radians / 2);
    const Vector3 vec = Normalize(axis);
    return {c, vec.x * s, vec.y * s, vec.z * s};
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::Quaternion<T>::Identity()
{
    return {1, 0, 0, 0};
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::Quaternion<T>::Zero()
{
    return {0, 0, 0, 0};
}

template <Opal::FloatingPointOrFixedPoint T>
bool Opal::Quaternion<T>::operator==(const Quaternion& other) const
{
    return vec == other.vec && w == other.w;
}

template <Opal::FloatingPointOrFixedPoint T>
bool Opal::Quaternion<T>::operator!=(const Quaternion& other) const
{
    return !(*this == other);
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T>& Opal::Quaternion<T>::operator+=(const Quaternion& other)
{
    vec += other.vec;
    w += other.w;
    return *this;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T>& Opal::Quaternion<T>::operator-=(const Quaternion& other)
{
    vec -= other.vec;
    w -= other.w;
    return *this;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T>& Opal::Quaternion<T>::operator*=(const Quaternion& other)
{
    Quaternion q;
    q.vec.x = w * other.vec.x + vec.x * other.w + vec.y * other.vec.z - vec.z * other.vec.y;
    q.vec.y = w * other.vec.y + vec.y * other.w + vec.z * other.vec.x - vec.x * other.vec.z;
    q.vec.z = w * other.vec.z + vec.z * other.w + vec.x * other.vec.y - vec.y * other.vec.x;
    q.w = w * other.w - Dot(vec, other.vec);
    *this = q;
    return *this;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T>& Opal::Quaternion<T>::operator*=(T scalar)
{
    vec *= scalar;
    w *= scalar;
    return *this;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T>& Opal::Quaternion<T>::operator/=(T scalar)
{
    vec /= scalar;
    w /= scalar;
    return *this;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::Quaternion<T>::operator*(T scalar) const
{
    Quaternion q = *this;
    q *= scalar;
    return q;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::Quaternion<T>::operator/(T scalar) const
{
    Quaternion q = *this;
    q /= scalar;
    return q;
}

template <Opal::FloatingPointOrFixedPoint T>
bool Opal::IsEqual(const Quaternion<T>& q1, const Quaternion<T>& q2, T epsilon)
{
    return IsEqual(q1.vec, q2.vec, epsilon) && IsEqual(q1.w, q2.w, epsilon);
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::operator+(const Quaternion<T>& q1, const Quaternion<T>& q2)
{
    Quaternion<T> q = q1;
    q += q2;
    return q;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::operator-(const Quaternion<T>& q1, const Quaternion<T>& q2)
{
    Quaternion<T> q = q1;
    q -= q2;
    return q;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::operator*(const Quaternion<T>& q1, const Quaternion<T>& q2)
{
    Quaternion<T> q = q1;
    q *= q2;
    return q;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::operator*(T scalar, const Quaternion<T>& q)
{
    Quaternion<T> result = q;
    result *= scalar;
    return result;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Vector3<T> Opal::operator*(const Quaternion<T>& q, const Vector3<T>& vec)
{
    const Quaternion<T> qp(0, vec.x, vec.y, vec.z);
    const Quaternion<T> result = q * qp * Inverse(q);
    return {result.vec.x, result.vec.y, result.vec.z};
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Point3<T> Opal::operator*(const Quaternion<T>& q, const Point3<T>& p)
{
    const Quaternion<T> qp(0, p.x, p.y, p.z);
    const Quaternion<T> result = q * qp * Inverse(q);
    return {result.vec.x, result.vec.y, result.vec.z};
}

template <Opal::FloatingPointOrFixedPoint T>
bool Opal::ContainsNonFinite(const Quaternion<T>& q)
{
    return !Opal::IsFinite(q.vec.x) || !Opal::IsFinite(q.vec.y) || !Opal::IsFinite(q.vec.z) || !Opal::IsFinite(q.w);
}

template <Opal::FloatingPointOrFixedPoint T>
bool Opal::ContainsNaN(const Quaternion<T>& q)
{
    return Opal::IsNaN(q.vec.x) || Opal::IsNaN(q.vec.y) || Opal::IsNaN(q.vec.z) || Opal::IsNaN(q.w);
}

template <Opal::FloatingPointOrFixedPoint T>
T Opal::LengthSquared(const Quaternion<T>& q)
{
    return q.vec.x * q.vec.x + q.vec.y * q.vec.y + q.vec.z * q.vec.z + q.w * q.w;
}

template <Opal::FloatingPointOrFixedPoint T>
T Opal::Length(const Quaternion<T>& q)
{
    return Opal::Sqrt(LengthSquared(q));
}

template <Opal::FloatingPointOrFixedPoint T>
T Opal::Dot(const Quaternion<T>& q1, const Quaternion<T>& q2)
{
    return q1.vec.x * q2.vec.x + q1.vec.y * q2.vec.y + q1.vec.z * q2.vec.z + q1.w * q2.w;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::Normalize(const Quaternion<T>& q)
{
    const T length = Length(q);
    OPAL_VERIFY(length > T(0), "Can't normalize a zero quaternion");
    return q / length;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::Lerp(T param, const Quaternion<T>& q1, const Quaternion<T>& q2)
{
    OPAL_ASSERT(IsEqual(Length(q1), static_cast<T>(1.0), static_cast<T>(0.001)), "Interpolating from a quaternion that is not unit length");
    OPAL_ASSERT(IsEqual(Length(q2), static_cast<T>(1.0), static_cast<T>(0.001)), "Interpolating to a quaternion that is not unit length");

    const Quaternion<T> target = Dot(q1, q2) < static_cast<T>(0) ? -q2 : q2;
    const Quaternion q3 = q1 * (1 - param) + target * param;
    return Normalize(q3);
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::Slerp(T param, const Quaternion<T>& q1, const Quaternion<T>& q2)
{
    // Implementation based on: Understanding Slerp, Then Not Using It, Jonathan Blow
    // http://number-none.com/product/Understanding%20Slerp,%20Then%20Not%20Using%20It/

    OPAL_ASSERT(IsEqual(Length(q1), static_cast<T>(1.0), static_cast<T>(0.001)), "Interpolating from a quaternion that is not unit length");
    OPAL_ASSERT(IsEqual(Length(q2), static_cast<T>(1.0), static_cast<T>(0.001)), "Interpolating to a quaternion that is not unit length");
    constexpr T k_parallel_epsilon = static_cast<T>(0.0001);

    T cos_theta0 = Dot(q1, q2);
    Quaternion<T> target = q2;
    if (cos_theta0 < static_cast<T>(0))
    {
        target = -q2;
        cos_theta0 = -cos_theta0;
    }
    if (cos_theta0 > static_cast<T>(1.0) - k_parallel_epsilon)
    {
        return Lerp(param, q1, target);
    }

    const T theta0 = Opal::ArcCos(cos_theta0);
    const T theta = theta0 * param;

    Quaternion q3 = target - q1 * cos_theta0;
    q3 = Normalize(q3);

    return q1 * Opal::Cos(theta) + q3 * Opal::Sin(theta);
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::Conjugate(const Quaternion<T>& q)
{
    Quaternion<T> ret = q;
    ret.vec = -ret.vec;
    return ret;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::Inverse(const Quaternion<T>& q)
{
    const T length_squared = LengthSquared(q);
    OPAL_ASSERT(length_squared != 0, "Can't invert a zero quaternion");
    return Conjugate(q) / length_squared;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Matrix3x3<T> Opal::Quaternion<T>::ToMatrix3x3() const
{
    Matrix3x3<T> mat(1);

    const T xx = vec.x * vec.x;
    const T yy = vec.y * vec.y;
    const T zz = vec.z * vec.z;
    const T xy = vec.x * vec.y;
    const T xz = vec.x * vec.z;
    const T yz = vec.y * vec.z;
    const T wx = w * vec.x;
    const T wy = w * vec.y;
    const T wz = w * vec.z;

    mat(0, 0) = 1 - 2 * (yy + zz);
    mat(0, 1) = 2 * (xy - wz);
    mat(0, 2) = 2 * (xz + wy);
    mat(1, 0) = 2 * (xy + wz);
    mat(1, 1) = 1 - 2 * (xx + zz);
    mat(1, 2) = 2 * (yz - wx);
    mat(2, 0) = 2 * (xz - wy);
    mat(2, 1) = 2 * (yz + wx);
    mat(2, 2) = 1 - 2 * (xx + yy);

    return mat;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Matrix4x4<T> Opal::Quaternion<T>::ToMatrix4x4() const
{
    Matrix4x4<T> mat(1);

    const T xx = vec.x * vec.x;
    const T yy = vec.y * vec.y;
    const T zz = vec.z * vec.z;
    const T xy = vec.x * vec.y;
    const T xz = vec.x * vec.z;
    const T yz = vec.y * vec.z;
    const T wx = w * vec.x;
    const T wy = w * vec.y;
    const T wz = w * vec.z;

    mat(0, 0) = 1 - 2 * (yy + zz);
    mat(0, 1) = 2 * (xy - wz);
    mat(0, 2) = 2 * (xz + wy);
    mat(1, 0) = 2 * (xy + wz);
    mat(1, 1) = 1 - 2 * (xx + zz);
    mat(1, 2) = 2 * (yz - wx);
    mat(2, 0) = 2 * (xz - wy);
    mat(2, 1) = 2 * (yz + wx);
    mat(2, 2) = 1 - 2 * (xx + yy);

    return mat;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::operator+(const Quaternion<T>& q)
{
    return q;
}

template <Opal::FloatingPointOrFixedPoint T>
Opal::Quaternion<T> Opal::operator-(const Quaternion<T>& q)
{
    return {-q.w, -q.vec.x, -q.vec.y, -q.vec.z};
}
