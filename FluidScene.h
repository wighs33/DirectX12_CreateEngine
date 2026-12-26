#pragma once

#include "FluidBed.h"
#include "FluidParticle.h"
#include "FluidSection.h"
#include "MeadowShapes.h"

#include <DirectXMath.h>
#include <d3d12.h>

#include <vector>

// 실험실이 고르는 물 장면입니다.
enum class FluidSceneKind : UINT
{
    // 여울을 지나는 강입니다. 구간의 양 끝을 이어 붙여 물이 계속 흐릅니다.
    River,
    // 양 끝이 막힌 수로에서 2m/s로 달리던 물이 벽에 부딪혀 솟는 높이를 이론 값과 견줍니다.
    WallTest,
    Count
};

// 구간의 가장자리를 다루는 방법입니다. Fluid.hlsl의 같은 이름과 값이 같습니다.
namespace FluidBoundary
{
    // 한쪽 끝으로 나간 입자가 반대쪽 끝으로 들어오고, 이웃도 반대쪽 끝까지 이어서 찾습니다.
    constexpr UINT PeriodicU = 1;
    constexpr UINT PeriodicV = 2;
    // 끝이 벽입니다. 벽 너머에 비친 입자를 더해 벽 가까이의 깊이를 채웁니다.
    constexpr UINT WallsU = 4;
    constexpr UINT WallsV = 8;
}

// 물 장면 하나입니다. 구간의 틀과 바닥, 처음 입자, 경계와 흐름의 값을 담습니다.
struct FluidScene
{
    FluidSceneKind kind = FluidSceneKind::River;
    FluidSection section;
    // 구간 좌표의 시작과 길이입니다. 칸 한 변(kernelRadius)으로 나누어떨어집니다.
    DirectX::XMFLOAT2 domainMin{ 0.0f, 0.0f };
    DirectX::XMFLOAT2 domainSize{ 0.0f, 0.0f };
    // 이웃으로 보는 거리입니다. 이웃 찾기 칸의 한 변도 같습니다.
    float kernelRadius = 0.25f;
    // 입자 하나가 맡는 물의 부피(m³)입니다.
    float particleVolume = 0.0f;
    UINT boundaryFlags = 0;
    FluidBed::Grid bed;
    std::vector<FluidParticle> particles;
    // u를 토막 낸 곳마다 물이 지나는 단면의 넓이(m²)입니다. 흐름 속도는 유량 / 넓이입니다.
    std::vector<float> crossSections;
    // 돌 하나에 두 칸 : (가운데 u, v, 반지름 u, v), (돌린 방향의 cos, sin, 0, 0)
    std::vector<DirectX::XMFLOAT4> stones;
    // 이어 붙인 양 끝의 띠 너비와, 그 안에서 흐름 쪽으로 끌어당기는 세기(1/초)입니다.
    float bandWidth = 0.0f;
    float bandRate = 0.0f;
    // 처음 이 시간 동안 모든 입자를 흐름 쪽으로 끌어당겨, 처음 놓을 때 생긴 흔들림을 가라앉힙니다.
    float settleSeconds = 0.0f;
    float settleRate = 0.0f;
    float viscosity = 0.3f;
    float friction = 0.0f;
    // 그릴 때 수면 높이에 더하는 값입니다. 벽 시험은 무대 옆에 띄워 그립니다.
    float drawHeight = 0.0f;
    // 구간의 양 끝을 초원의 물과 섞는 너비(m)입니다. 0이면 섞지 않습니다.
    float edgeFade = 0.0f;
    // 이 구간 안에서는 초원의 넓은 물을 그리지 않습니다.
    bool hidesMeadowWater = false;
    float surfaceSpacing = 0.125f;
    // 벽 시험의 처음 물과, 벽 앞에서 깊이를 재는 u 범위입니다.
    float testDepth = 0.0f;
    float testSpeed = 0.0f;
    float measureFrom = 0.0f;
    float measureTo = 0.0f;

    // 처음 입자가 담은 물의 부피(m³)입니다.
    float GetWaterVolume() const;
};

// 실험실이 고를 수 있는 물 장면을 만듭니다.
class FluidSceneBuilder final
{
public:
    // 여울 가운데에서 강을 따라 16m, 가로 10m입니다.
    static constexpr float RiverLength = 16.0f;
    static constexpr float RiverWidth = 10.0f;
    // 입자 하나의 부피를 정하는 기준입니다. 깊이 16cm인 여울에서 이웃이 20개쯤 되게 합니다.
    static constexpr float ReferenceDepth = 0.16f;
    static constexpr float ReferenceNeighbors = 20.0f;
    // GPU Buffer에 담을 수 있는 입자 수입니다.
    static constexpr UINT MaxParticles = 65536;
    static constexpr float Gravity = 9.81f;

    FluidSceneBuilder() = delete;

    // 처음 입자의 속도는 flowRate(m³/s)로 구한 흐름 속도입니다.
    static FluidScene CreateRiver(
        const std::vector<MeadowRockDescription>& steppingStones,
        float flowRate);
    static FluidScene CreateWallTest();

    // 유량(m³/s)을 단면 넓이로 나눈 흐름 속도입니다. Frame마다 실험실의 유량으로 다시 구합니다.
    static std::vector<float> CalculateFlowSpeeds(const FluidScene& scene, float flowRate);

    // 속도 speed로 달리던 깊이 depth의 물이 벽에 막혀 멈출 때의 깊이입니다.
    // 벽에서 되돌아가는 단(Bore) 앞뒤로 질량과 운동량이 보존된다는 두 식을 이분법으로 풉니다.
    static float CalculateWallDepth(float depth, float speed);
};
