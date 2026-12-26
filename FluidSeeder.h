#pragma once

#include "FluidBed.h"
#include "FluidParticle.h"

#include <DirectXMath.h>

#include <vector>

// 물을 같은 부피의 입자로 나눠 처음 자리에 놓습니다.
class FluidSeeder final
{
public:
    FluidSeeder() = delete;

    // 바닥이 수면(waterLevel)보다 낮은 점마다 (깊이 x 넓이 / 부피)개의 입자를 놓습니다.
    // 소수점 아래는 이웃 점으로 넘겨(오차 확산), 입자 수를 모두 더하면 물의 부피와 맞습니다.
    // 처음 속도는 그 u 자리의 흐름 속도입니다.
    static std::vector<FluidParticle> FillBed(
        const FluidBed::Grid& bed,
        const DirectX::XMFLOAT2& domainMin,
        const DirectX::XMFLOAT2& domainSize,
        float waterLevel,
        float particleVolume,
        const std::vector<float>& flowSpeeds);

    // 고른 깊이의 물을 바둑판 모양으로 놓습니다. 구간에 딱 맞게 칸을 고르고, 그 칸에 맞춘 부피를 돌려줍니다.
    static std::vector<FluidParticle> FillLattice(
        const DirectX::XMFLOAT2& domainMin,
        const DirectX::XMFLOAT2& domainSize,
        float depth,
        const DirectX::XMFLOAT2& velocity,
        float wantedVolume,
        float& particleVolume);
};
