#include "MeadowSpace.h"

#include "MeadowLayout.h"

MeadowSpace::MeadowSpace(float stageHeight)
    : origin_(
          static_cast<float>(MeadowLayout::Stage.x),
          stageHeight - EngineFloorY,
          static_cast<float>(MeadowLayout::Stage.z))
{
}

DirectX::XMFLOAT3 MeadowSpace::ToMeadowPosition(const DirectX::XMFLOAT3& enginePosition) const
{
    return DirectX::XMFLOAT3(
        enginePosition.x + origin_.x,
        enginePosition.y + origin_.y,
        origin_.z - enginePosition.z);
}

DirectX::XMFLOAT3 MeadowSpace::ToEnginePosition(const DirectX::XMFLOAT3& meadowPosition) const
{
    return DirectX::XMFLOAT3(
        meadowPosition.x - origin_.x,
        meadowPosition.y - origin_.y,
        origin_.z - meadowPosition.z);
}

DirectX::XMFLOAT3 MeadowSpace::ToMeadowDirection(const DirectX::XMFLOAT3& engineDirection)
{
    return DirectX::XMFLOAT3(engineDirection.x, engineDirection.y, -engineDirection.z);
}

DirectX::XMMATRIX MeadowSpace::GetMeadowToEngine() const
{
    // 행 벡터에 곱합니다. 엔진 = (x - 원점 x, y - 원점 y, 원점 z - z)입니다.
    return DirectX::XMMATRIX(
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, -1.0f, 0.0f,
        -origin_.x, -origin_.y, origin_.z, 1.0f);
}
