#include "FluidSection.h"

#include <cmath>

using namespace DirectX;

FluidSection::FluidSection(const XMFLOAT2& center, const XMFLOAT2& direction)
    : center_(center)
{
    const float length = std::sqrt(direction.x * direction.x + direction.y * direction.y);
    if (length > 1e-6f)
    {
        axis_ = XMFLOAT2(direction.x / length, direction.y / length);
    }
}

XMFLOAT2 FluidSection::ToMeadow(float u, float v) const
{
    return XMFLOAT2(
        center_.x + u * axis_.x - v * axis_.y,
        center_.y + u * axis_.y + v * axis_.x);
}

XMFLOAT2 FluidSection::ToLocal(float x, float z) const
{
    return ToLocalDirection(x - center_.x, z - center_.y);
}

XMFLOAT2 FluidSection::ToLocalDirection(float x, float z) const
{
    // u 축과 v 축(-axis.y, axis.x)에 내린 그림자입니다.
    return XMFLOAT2(
        x * axis_.x + z * axis_.y,
        -x * axis_.y + z * axis_.x);
}

const XMFLOAT2& FluidSection::GetCenter() const
{
    return center_;
}

const XMFLOAT2& FluidSection::GetAxis() const
{
    return axis_;
}
