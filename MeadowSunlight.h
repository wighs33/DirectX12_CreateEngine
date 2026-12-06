#pragma once

#include <DirectXMath.h>

// 엔진의 빛을 초원의 해로 바꿉니다. 해의 높이에 따라 하늘과 공기의 색이 정해집니다.
// 해가 낮으면 노을빛, 30도보다 높으면 한낮의 색입니다. 웹 원본의 값을 그대로 씁니다.
struct MeadowSunlight
{
    // 초원 좌표에서 해를 향하는 방향입니다.
    DirectX::XMFLOAT3 direction{ 0.0f, 1.0f, 0.0f };
    DirectX::XMFLOAT3 sunColor{};
    // 그늘을 밝히는 하늘빛입니다.
    DirectX::XMFLOAT3 skyColor{};
    // 하늘 꼭대기와 지평선의 색입니다.
    DirectX::XMFLOAT3 zenithColor{};
    DirectX::XMFLOAT3 horizonColor{};
    // 먼 곳을 덮는 공기의 색입니다.
    DirectX::XMFLOAT3 airColor{};

    // engineLightDirection은 엔진의 빛이 나아가는 방향입니다. 해는 그 반대쪽에 있습니다.
    static MeadowSunlight FromEngineLight(const DirectX::XMFLOAT3& engineLightDirection);
};
