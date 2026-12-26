#pragma once

#include <DirectXMath.h>

// 엔진 좌표와 초원 좌표를 오갑니다.
// 엔진은 왼손 좌표계(z가 화면 안쪽)이고, 웹 원본의 초원은 오른손 좌표계(z가 화면 바깥쪽)입니다.
// z만 뒤집어 옮기면 같은 카메라로 본 그림이 웹 원본과 같아집니다. 거울에 비친 그림이 되지 않습니다.
// 엔진의 원점은 초원의 무대 가운데에 놓고, 엔진의 바닥 높이가 무대 위에 오게 맞춥니다.
class MeadowSpace final
{
public:
    // 엔진에서 캐릭터가 서는 바닥의 높이입니다. 무대가 1cm 아래에 있어 발이 땅에 묻히지 않습니다.
    static constexpr float EngineFloorY = -1.03f;

    // stageHeight는 초원에서 무대의 높이입니다.
    explicit MeadowSpace(float stageHeight = 0.0f);

    DirectX::XMFLOAT3 ToMeadowPosition(const DirectX::XMFLOAT3& enginePosition) const;
    DirectX::XMFLOAT3 ToEnginePosition(const DirectX::XMFLOAT3& meadowPosition) const;
    // 방향은 옮기지 않고 z만 뒤집습니다.
    static DirectX::XMFLOAT3 ToMeadowDirection(const DirectX::XMFLOAT3& engineDirection);

    // 초원 좌표를 엔진 좌표로 보내는 행렬입니다. 엔진의 View, Projection 행렬 앞에 곱합니다.
    DirectX::XMMATRIX GetMeadowToEngine() const;

private:
    // 엔진의 원점이 놓이는 초원의 자리입니다.
    DirectX::XMFLOAT3 origin_{};
};
