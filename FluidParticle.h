#pragma once

#include <DirectXMath.h>

// 물기둥 입자 하나입니다. Fluid.hlsl의 FluidParticle과 배치가 같습니다.
// 자리와 속도는 구간 좌표(u, v)입니다. 깊이는 GPU가 이웃에서 세어 채웁니다.
struct FluidParticle
{
    DirectX::XMFLOAT2 position{ 0.0f, 0.0f };
    DirectX::XMFLOAT2 velocity{ 0.0f, 0.0f };
    float depth = 0.0f;
    // 입자가 선 자리의 바닥 높이입니다. 수면 높이는 바닥 + 깊이입니다.
    float bed = 0.0f;
    float foam = 0.0f;
    float neighbors = 0.0f;
};
static_assert(sizeof(FluidParticle) == 32, "Fluid.hlsl의 FluidParticle과 크기가 같아야 합니다.");

// 수면 격자의 점 하나입니다. Fluid.hlsl과 Meadow.hlsl의 FluidSurfacePoint와 배치가 같습니다.
struct FluidSurfacePoint
{
    float elevation = 0.0f;
    float depth = 0.0f;
    DirectX::XMFLOAT2 velocity{ 0.0f, 0.0f };
    float foam = 0.0f;
    float bed = 0.0f;
    DirectX::XMFLOAT2 padding{ 0.0f, 0.0f };
};
static_assert(sizeof(FluidSurfacePoint) == 32, "Fluid.hlsl의 FluidSurfacePoint와 크기가 같아야 합니다.");
