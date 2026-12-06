#pragma once

#include <DirectXMath.h>
#include <d3d12.h>

// 해에서 초원을 내려다보는 직교 카메라입니다. 초원의 그림자 맵을 그릴 때 씁니다.
// 카메라 앞 30m를 가운데에 두고 가로세로 140m를 담습니다. 그 밖의 그림자는 서서히 사라집니다.
class MeadowSunCamera final
{
public:
    // 그림자 맵이 담는 넓이의 반입니다.
    static constexpr float Radius = 70.0f;
    // 해 쪽으로 물러선 거리와 깊이 범위입니다.
    static constexpr float Distance = 260.0f;
    static constexpr float NearPlane = 1.0f;
    static constexpr float FarPlane = 520.0f;
    // 카메라가 보는 쪽으로 가운데를 옮기는 거리입니다. 화면에 보이는 땅을 더 많이 담습니다.
    static constexpr float LookAhead = 30.0f;

    // 모든 값은 초원 좌표입니다. groundHeight는 카메라 아래 땅의 높이입니다.
    void Update(
        const DirectX::XMFLOAT3& cameraPosition,
        const DirectX::XMFLOAT3& cameraForward,
        float groundHeight,
        const DirectX::XMFLOAT3& towardSun,
        UINT resolution);

    DirectX::XMMATRIX GetViewProjectionMatrix() const;

    // 해에서 본 화면의 오른쪽과 위쪽입니다. 그림자 맵에 그리는 잎이 이 두 방향으로 펼쳐집니다.
    const DirectX::XMFLOAT3& GetRight() const;
    const DirectX::XMFLOAT3& GetUp() const;

private:
    DirectX::XMFLOAT4X4 viewProjection_
    {
        1.0f, 0.0f, 0.0f, 0.0f,
        0.0f, 1.0f, 0.0f, 0.0f,
        0.0f, 0.0f, 1.0f, 0.0f,
        0.0f, 0.0f, 0.0f, 1.0f
    };
    DirectX::XMFLOAT3 right_{ 1.0f, 0.0f, 0.0f };
    DirectX::XMFLOAT3 up_{ 0.0f, 1.0f, 0.0f };
};
