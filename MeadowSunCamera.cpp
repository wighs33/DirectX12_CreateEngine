#include "MeadowSunCamera.h"

#include <cmath>

using namespace DirectX;

void MeadowSunCamera::Update(
    const XMFLOAT3& cameraPosition,
    const XMFLOAT3& cameraForward,
    float groundHeight,
    const XMFLOAT3& towardSun,
    UINT resolution)
{
    // 카메라가 보는 쪽을 땅에 눕혀 그 앞 30m를 가운데로 삼습니다.
    XMVECTOR ahead = XMVectorSet(cameraForward.x, 0.0f, cameraForward.z, 0.0f);
    if (XMVectorGetX(XMVector3Length(ahead)) > 1e-4f)
    {
        ahead = XMVector3Normalize(ahead);
    }
    else
    {
        ahead = XMVectorZero();
    }
    XMVECTOR target = XMVectorAdd(
        XMVectorSet(cameraPosition.x, groundHeight, cameraPosition.z, 1.0f),
        XMVectorScale(ahead, LookAhead));

    // 오른손 좌표계의 LookAt과 같은 축입니다. 해가 머리 위에 있으면 x축을 오른쪽으로 씁니다.
    const XMVECTOR sun = XMVector3Normalize(XMLoadFloat3(&towardSun));
    const XMVECTOR worldUp = XMVectorSet(0.0f, 1.0f, 0.0f, 0.0f);
    XMVECTOR right = XMVector3Cross(worldUp, sun);
    if (XMVectorGetX(XMVector3Length(right)) < 1e-4f)
    {
        right = XMVectorSet(1.0f, 0.0f, 0.0f, 0.0f);
    }
    right = XMVector3Normalize(right);
    const XMVECTOR up = XMVector3Cross(sun, right);

    // 그림자 맵의 칸이 초원에 늘 같은 자리로 떨어지게, 가운데를 칸 크기의 배수로 맞춥니다.
    // 카메라가 움직여도 그림자의 계단이 따라 떨리지 않습니다.
    const float texelSize = Radius * 2.0f / static_cast<float>(resolution);
    const float alongRight = XMVectorGetX(XMVector3Dot(target, right));
    const float alongUp = XMVectorGetX(XMVector3Dot(target, up));
    const float snapRight = std::round(alongRight / texelSize) * texelSize - alongRight;
    const float snapUp = std::round(alongUp / texelSize) * texelSize - alongUp;
    target = XMVectorAdd(target, XMVectorScale(right, snapRight));
    target = XMVectorAdd(target, XMVectorScale(up, snapUp));

    const XMVECTOR eye = XMVectorAdd(target, XMVectorScale(sun, Distance));
    const XMMATRIX view = XMMatrixLookAtRH(eye, target, worldUp);
    const XMMATRIX projection = XMMatrixOrthographicOffCenterRH(
        -Radius,
        Radius,
        -Radius,
        Radius,
        NearPlane,
        FarPlane);
    XMStoreFloat4x4(&viewProjection_, XMMatrixMultiply(view, projection));
    XMStoreFloat3(&right_, right);
    XMStoreFloat3(&up_, up);
}

XMMATRIX MeadowSunCamera::GetViewProjectionMatrix() const
{
    return XMLoadFloat4x4(&viewProjection_);
}

const XMFLOAT3& MeadowSunCamera::GetRight() const
{
    return right_;
}

const XMFLOAT3& MeadowSunCamera::GetUp() const
{
    return up_;
}
