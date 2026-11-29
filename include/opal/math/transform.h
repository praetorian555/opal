#pragma once

#include "opal/math/matrix.h"
#include "opal/math/point4.h"
#include "opal/math/quaternion.h"
#include "opal/math/rotator.h"

namespace Opal
{

/**
 * Create an identity transform.
 * @tparam T The data type.
 * @return The identity transform.
 */
template <typename T>
Matrix4x4<T> Identity();

/**
 * Create a translation matrix.
 * @tparam T The data type.
 * @param delta The translation vector.
 * @return The translation matrix.
 */
template <typename T>
Matrix4x4<T> Translate(const Point3<T>& delta);

/**
 * Create a translation matrix.
 * @tparam T The data type.
 * @param delta The translation vector.
 * @return The translation matrix.
 */
template <typename T>
Matrix4x4<T> Translate(const Vector3<T>& delta);

/**
 * Create a scale matrix.
 * @tparam T The data type.
 * @param x Amount to scale along the x-axis.
 * @param y Amount to scale along the y-axis.
 * @param z Amount to scale along the z-axis.
 * @return The scale matrix.
 */
template <typename T>
Matrix4x4<T> Scale(T x, T y, T z);

/**
 * Create a scale matrix.
 * @tparam T The data type.
 * @param scalar The amount to scale.
 * @return The scale matrix.
 */
template <typename T>
Matrix4x4<T> Scale(T scalar);

/**
 * Create a rotation matrix around the x-axis.
 * @tparam T The data type.
 * @param angle_degrees The angle in degrees.
 * @return The rotation matrix.
 */
template <typename T>
Matrix4x4<T> RotateX(T angle_degrees);

/**
 * Create a rotation matrix around the y-axis.
 * @tparam T The data type.
 * @param angle_degrees The angle in degrees.
 * @return The rotation matrix.
 */
template <typename T>
Matrix4x4<T> RotateY(T angle_degrees);

/**
 * Create a rotation matrix around the z-axis.
 * @tparam T The data type.
 * @param angle_degrees The angle in degrees.
 * @return The rotation matrix.
 */
template <typename T>
Matrix4x4<T> RotateZ(T angle_degrees);

/**
 * Create a rotation matrix around an arbitrary axis.
 * @tparam T The data type.
 * @param angle_degrees The angle in degrees.
 * @param axis The axis to rotate around.
 * @return The rotation matrix.
 */
template <typename T>
Matrix4x4<T> Rotate(T angle_degrees, const Vector3<T>& axis);

/**
 * Create a rotation matrix from a quaternion.
 * @tparam T The data type.
 * @param q The quaternion.
 * @return The rotation matrix.
 */
template <typename T>
Matrix4x4<T> Rotate(const Quaternion<T>& q);

/**
 * Create a rotation matrix from a rotator. This applies angle around x then around y and then
 * around z axis.
 * @tparam T The data type.
 * @param rot The rotator.
 * @return The rotation matrix.
 */
template <typename T>
Matrix4x4<T> Rotate(const Rotator<T>& rot);

/**
 * Create a rotation and translation matrix from a rotator and a translation vector.
 * @tparam T The data type.
 * @param rot Rotator. This applies angle around x then around y and then around z axis.
 * @param t Translation vector. This is applied after the rotation.
 * @return The rotation and translation matrix.
 */
template <typename T>
Matrix4x4<T> RotateAndTranslate(const Rotator<T>& rot, const Point3<T>& t);

/**
 * Create a rotation and translation matrix from a rotator and a translation vector.
 * @tparam T The data type.
 * @param rot Rotator. This applies angle around x then around y and then around z axis.
 * @param t Translation vector. This is applied after the rotation.
 * @return The rotation and translation matrix.
 */
template <typename T>
Matrix4x4<T> RotateAndTranslate(const Rotator<T>& rot, const Vector3<T>& t);

/**
 *  Create a world to camera (view) transform for a right-handed coordinate system.
 * @tparam T The data type.
 * @param eye The position of the camera.
 * @param target The position the camera is looking at. Must differ from eye; the same point is a contract violation.
 * @param up The up vector. It does not have to be unit length. When it is zero or parallel to the direction of view, another
 * direction perpendicular to the view stands in for it.
 * @return The view matrix.
 */
template <typename T>
Matrix4x4<T> LookAt_RH(const Point3<T>& eye, const Point3<T>& target, const Vector3<T>& up);

/**
 * Create a world to camera (view) transform for a left-handed coordinate system.
 * @tparam T The data type.
 * @param eye The position of the camera.
 * @param target The position the camera is looking at. Must differ from eye; the same point is a contract violation.
 * @param up The up vector. It does not have to be unit length. When it is zero or parallel to the direction of view, another
 * direction perpendicular to the view stands in for it.
 * @return The view matrix.
 */
template <typename T>
Matrix4x4<T> LookAt_LH(const Point3<T>& eye, const Point3<T>& target, const Vector3<T>& up);

/**
 * The translation, rotation and scale an affine transform is made of, applied as scale, then rotation, then translation.
 * @tparam T The data type. Must be a floating point type.
 */
template <FloatingPoint T>
struct TransformParts
{
    Vector3<T> translation;
    Quaternion<T> rotation;
    Vector3<T> scale;
};

/**
 * Builds the transform that scales, then rotates, then translates.
 * @tparam T The data type. Must be a floating point type.
 * @param parts The translation, rotation and scale. The rotation must be unit length.
 * @return Translate(parts.translation) * Rotate(parts.rotation) * Scale(parts.scale).
 */
template <FloatingPoint T>
[[nodiscard]] Matrix4x4<T> Compose(const TransformParts<T>& parts);

/**
 * Splits an affine transform into translation, rotation and scale, the inverse of Compose.
 * @tparam T The data type. Must be a floating point type.
 * @param m The transform. Its bottom row is not read.
 * @return The parts, with a unit rotation. Skew is dropped: the x axis keeps its direction and the other two are made
 * perpendicular to it, so a transform with skew does not compose back from its parts. A mirror shows as a negative z scale.
 * ErrorCode::InvalidArgument when the transform flattens space, a column of the upper 3x3 being zero or within rounding of the
 * other columns, and when the upper 3x3 holds a value that is not finite.
 */
template <FloatingPoint T>
[[nodiscard]] Expected<TransformParts<T>, ErrorCode> Decompose(const Matrix4x4<T>& m);

}  // namespace Math

// Implementation //////////////////////////////////////////////////////////////////////////////////

template <typename T>
Opal::Matrix4x4<T> Opal::Identity()
{
    return Matrix4x4<T>(static_cast<T>(1.0f));
}

template <typename T>
Opal::Matrix4x4<T> Opal::Translate(const Point3<T>& delta)
{
    Matrix4x4<T> result = Identity<T>();
    result.elements[0][3] = delta.x;
    result.elements[1][3] = delta.y;
    result.elements[2][3] = delta.z;
    return result;
}

template <typename T>
Opal::Matrix4x4<T> Opal::Translate(const Vector3<T>& delta)
{
    Matrix4x4<T> result = Identity<T>();
    result.elements[0][3] = delta.x;
    result.elements[1][3] = delta.y;
    result.elements[2][3] = delta.z;
    return result;
}

template <typename T>
Opal::Matrix4x4<T> Opal::Scale(T x, T y, T z)
{
    Matrix4x4<T> result = Identity<T>();
    result.elements[0][0] = x;
    result.elements[1][1] = y;
    result.elements[2][2] = z;
    return result;
}

template <typename T>
Opal::Matrix4x4<T> Opal::Scale(T scalar)
{
    return Scale(scalar, scalar, scalar);
}

template <typename T>
Opal::Matrix4x4<T> Opal::RotateX(T angle_degrees)
{
    const T angle_radians = Radians(angle_degrees);
    const T cos_angle = Cos(angle_radians);
    const T sin_angle = Sin(angle_radians);

    Matrix4x4<T> result = Identity<T>();
    result.elements[1][1] = cos_angle;
    result.elements[1][2] = -sin_angle;
    result.elements[2][1] = sin_angle;
    result.elements[2][2] = cos_angle;
    return result;
}

template <typename T>
Opal::Matrix4x4<T> Opal::RotateY(T angle_degrees)
{
    const T angle_radians = Radians(angle_degrees);
    const T cos_angle = Cos(angle_radians);
    const T sin_angle = Sin(angle_radians);

    Matrix4x4<T> result = Identity<T>();
    result.elements[0][0] = cos_angle;
    result.elements[0][2] = sin_angle;
    result.elements[2][0] = -sin_angle;
    result.elements[2][2] = cos_angle;
    return result;
}

template <typename T>
Opal::Matrix4x4<T> Opal::RotateZ(T angle_degrees)
{
    const T angle_radians = Radians(angle_degrees);
    const T cos_angle = Cos(angle_radians);
    const T sin_angle = Sin(angle_radians);

    Matrix4x4<T> result = Identity<T>();
    result.elements[0][0] = cos_angle;
    result.elements[0][1] = -sin_angle;
    result.elements[1][0] = sin_angle;
    result.elements[1][1] = cos_angle;
    return result;
}

template <typename T>
Opal::Matrix4x4<T> Opal::Rotate(T angle_degrees, const Vector3<T>& axis)
{
    const T angle_radians = Radians(angle_degrees);
    const T cos_angle = Cos(angle_radians);
    const T sin_angle = Sin(angle_radians);
    const T one_minus_cos = 1 - cos_angle;

    const Vector3<T> norm_axis = Normalize(axis);
    const T x = norm_axis.x;
    const T y = norm_axis.y;
    const T z = norm_axis.z;

    Matrix4x4<T> result = Identity<T>();
    result.elements[0][0] = x * x * one_minus_cos + cos_angle;
    result.elements[0][1] = x * y * one_minus_cos - z * sin_angle;
    result.elements[0][2] = x * z * one_minus_cos + y * sin_angle;
    result.elements[1][0] = y * x * one_minus_cos + z * sin_angle;
    result.elements[1][1] = y * y * one_minus_cos + cos_angle;
    result.elements[1][2] = y * z * one_minus_cos - x * sin_angle;
    result.elements[2][0] = z * x * one_minus_cos - y * sin_angle;
    result.elements[2][1] = z * y * one_minus_cos + x * sin_angle;
    result.elements[2][2] = z * z * one_minus_cos + cos_angle;
    return result;
}

template <typename T>
Opal::Matrix4x4<T> Opal::Rotate(const Quaternion<T>& q)
{
    const T x = q.vec.x;
    const T y = q.vec.y;
    const T z = q.vec.z;
    const T w = q.w;

    Matrix4x4<T> result = Identity<T>();
    result.elements[0][0] = 1 - 2 * y * y - 2 * z * z;
    result.elements[0][1] = 2 * x * y - 2 * z * w;
    result.elements[0][2] = 2 * x * z + 2 * y * w;
    result.elements[1][0] = 2 * x * y + 2 * z * w;
    result.elements[1][1] = 1 - 2 * x * x - 2 * z * z;
    result.elements[1][2] = 2 * y * z - 2 * x * w;
    result.elements[2][0] = 2 * x * z - 2 * y * w;
    result.elements[2][1] = 2 * y * z + 2 * x * w;
    result.elements[2][2] = 1 - 2 * x * x - 2 * y * y;
    return result;
}

template <typename T>
Opal::Matrix4x4<T> Opal::Rotate(const Rotator<T>& rot)
{
    return RotateZ(rot.pitch) * RotateY(rot.yaw) * RotateX(rot.roll);
}

template <typename T>
Opal::Matrix4x4<T> Opal::RotateAndTranslate(const Rotator<T>& rot, const Point3<T>& t)
{
    return Translate(t) * Rotate(rot);
}

template <typename T>
Opal::Matrix4x4<T> Opal::RotateAndTranslate(const Rotator<T>& rot, const Vector3<T>& t)
{
    return Translate(t) * Rotate(rot);
}

namespace Opal::Impl
{
/** The unit vector to the right of a view along forward, which is unit length, for the given up vector. */
template <typename T>
Vector3<T> LookAtRight(const Vector3<T>& up, const Vector3<T>& forward)
{
    Vector3<T> right = Cross(up, forward);
    T tolerance = static_cast<T>(0);
    if constexpr (FloatingPoint<T>)
    {
        tolerance = k_machine_epsilon<T>;
    }
    if (!(LengthSquared(right) > tolerance * LengthSquared(up)))
    {
        const T x = Opal::Abs(forward.x);
        const T y = Opal::Abs(forward.y);
        const T z = Opal::Abs(forward.z);
        const T zero = static_cast<T>(0);
        const T one = static_cast<T>(1);
        const Vector3<T> least_aligned =
            x <= y && x <= z ? Vector3<T>(one, zero, zero) : (y <= z ? Vector3<T>(zero, one, zero) : Vector3<T>(zero, zero, one));
        right = Cross(least_aligned, forward);
    }
    return Normalize(right);
}
}  // namespace Opal::Impl

template <typename T>
Opal::Matrix4x4<T> Opal::LookAt_RH(const Point3<T>& eye,
                                   const Point3<T>& target,
                                   const Vector3<T>& up)
{
    const Vector3<T> forward = Normalize(eye - target);
    const Vector3<T> right = Impl::LookAtRight(up, forward);
    const Vector3<T> new_up = Cross(forward, right);
    const Vector3<T> eye_vector = eye - Point3<T>::Zero();

    Matrix4x4<T> result(static_cast<T>(1));
    result(0, 0) = right.x;
    result(0, 1) = right.y;
    result(0, 2) = right.z;
    result(1, 0) = new_up.x;
    result(1, 1) = new_up.y;
    result(1, 2) = new_up.z;
    result(2, 0) = forward.x;
    result(2, 1) = forward.y;
    result(2, 2) = forward.z;
    result(0, 3) = -Dot(right, eye_vector);
    result(1, 3) = -Dot(new_up, eye_vector);
    result(2, 3) = -Dot(forward, eye_vector);

    return result;
}

template <typename T>
Opal::Matrix4x4<T> Opal::LookAt_LH(const Point3<T>& eye,
                                   const Point3<T>& target,
                                   const Vector3<T>& up)
{
    const Vector3<T> forward = Normalize(target - eye);
    const Vector3<T> right = Impl::LookAtRight(up, forward);
    const Vector3<T> new_up = Cross(forward, right);
    const Vector3<T> eye_vector = eye - Point3<T>::Zero();

    Matrix4x4<T> result(static_cast<T>(1));
    result(0, 0) = right.x;
    result(0, 1) = right.y;
    result(0, 2) = right.z;
    result(1, 0) = new_up.x;
    result(1, 1) = new_up.y;
    result(1, 2) = new_up.z;
    result(2, 0) = forward.x;
    result(2, 1) = forward.y;
    result(2, 2) = forward.z;
    result(0, 3) = -Dot(right, eye_vector);
    result(1, 3) = -Dot(new_up, eye_vector);
    result(2, 3) = -Dot(forward, eye_vector);

    return result;
}

template <Opal::FloatingPoint T>
Opal::Matrix4x4<T> Opal::Compose(const TransformParts<T>& parts)
{
    Matrix4x4<T> result = Rotate(parts.rotation);
    const T scale[3] = {parts.scale.x, parts.scale.y, parts.scale.z};
    for (u32 row = 0; row < 3; row++)
    {
        for (u32 column = 0; column < 3; column++)
        {
            result.elements[row][column] *= scale[column];
        }
    }
    result.elements[0][3] = parts.translation.x;
    result.elements[1][3] = parts.translation.y;
    result.elements[2][3] = parts.translation.z;
    return result;
}

template <Opal::FloatingPoint T>
Opal::Expected<Opal::TransformParts<T>, Opal::ErrorCode> Opal::Decompose(const Matrix4x4<T>& m)
{
    using Result = Expected<TransformParts<T>, ErrorCode>;

    T largest = static_cast<T>(0);
    for (u32 row = 0; row < 3; row++)
    {
        for (u32 column = 0; column < 3; column++)
        {
            largest = Max(largest, Opal::Abs(m.elements[row][column]));
        }
    }
    if (!(largest > static_cast<T>(0)) || !(largest < k_infinity<T>))
    {
        return Result(ErrorCode::InvalidArgument);
    }

    const Vector3<T> column_x = Vector3<T>(m.elements[0][0], m.elements[1][0], m.elements[2][0]) / largest;
    const Vector3<T> column_y = Vector3<T>(m.elements[0][1], m.elements[1][1], m.elements[2][1]) / largest;
    const Vector3<T> column_z = Vector3<T>(m.elements[0][2], m.elements[1][2], m.elements[2][2]) / largest;
    const T tolerance = Max(Length(column_x), Length(column_y), Length(column_z)) * static_cast<T>(3) * k_machine_epsilon<T>;

    TransformParts<T> parts;
    parts.translation = Vector3<T>(m.elements[0][3], m.elements[1][3], m.elements[2][3]);

    parts.scale.x = Length(column_x);
    if (!(parts.scale.x > tolerance))
    {
        return Result(ErrorCode::InvalidArgument);
    }
    const Vector3<T> axis_x = column_x / parts.scale.x;

    const Vector3<T> y_without_skew = column_y - Dot(column_y, axis_x) * axis_x;
    parts.scale.y = Length(y_without_skew);
    if (!(parts.scale.y > tolerance))
    {
        return Result(ErrorCode::InvalidArgument);
    }
    const Vector3<T> axis_y = y_without_skew / parts.scale.y;

    const Vector3<T> z_without_skew = column_z - Dot(column_z, axis_x) * axis_x - Dot(column_z, axis_y) * axis_y;
    parts.scale.z = Length(z_without_skew);
    if (!(parts.scale.z > tolerance))
    {
        return Result(ErrorCode::InvalidArgument);
    }
    Vector3<T> axis_z = z_without_skew / parts.scale.z;
    if (Dot(Cross(axis_x, axis_y), axis_z) < 0)
    {
        axis_z = -axis_z;
        parts.scale.z = -parts.scale.z;
    }
    parts.scale = parts.scale * largest;

    Matrix4x4<T> rotation(static_cast<T>(1));
    const Vector3<T> axes[3] = {axis_x, axis_y, axis_z};
    for (u32 column = 0; column < 3; column++)
    {
        rotation.elements[0][column] = axes[column].x;
        rotation.elements[1][column] = axes[column].y;
        rotation.elements[2][column] = axes[column].z;
    }
    parts.rotation = Normalize(Quaternion<T>(rotation));
    return Result(Move(parts));
}
