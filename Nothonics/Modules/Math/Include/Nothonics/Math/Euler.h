#pragma once

#include <Nothonics/Math/Quaternion.h>

// Euler angles: three rotations about the X, Y and Z axes, applied in a chosen order.
// EulerOrder::XYZ means: rotate about X first, then about Y, then about Z, each about the fixed
// (world) axes. That is R = Rz * Ry * Rx, the same as intrinsic rotations in the order Z, Y, X.
// Angles are radians, stored as (about X, about Y, about Z) whatever the order.
namespace nt {

enum class EulerOrder : u8 { XYZ, XZY, YXZ, YZX, ZXY, ZYX };

Quat quatFromEuler(Vec3 angles, EulerOrder order = EulerOrder::XYZ);
Mat3 mat3FromEuler(Vec3 angles, EulerOrder order = EulerOrder::XYZ);

// One of the angle triples producing the rotation. The middle rotation is in [-pi/2, pi/2]; at
// gimbal lock (middle angle +-pi/2) the third angle is set to zero.
Vec3 eulerFromMat3(const Mat3& rotation, EulerOrder order = EulerOrder::XYZ);
Vec3 eulerFromQuat(Quat rotation, EulerOrder order = EulerOrder::XYZ);

} // namespace nt
