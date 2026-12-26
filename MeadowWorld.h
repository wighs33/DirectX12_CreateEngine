#pragma once

#include "MeadowBuildings.h"
#include "MeadowPlants.h"
#include "MeadowShapes.h"

#include <DirectXMath.h>

#include <cstdint>
#include <vector>

// 풀잎과 꽃 한 포기의 자리와 제비입니다. xy는 반복되는 타일 안의 자리(0~1), zw는 크기와 모양을 고르는 수입니다.
struct MeadowTuftInstance
{
    DirectX::XMFLOAT4 offsetAndChance;
};

// 초원 하나를 그리는 데 필요한 CPU 데이터를 모두 만듭니다. GPU에 올리고 나면 버려도 됩니다.
// 웹 원본의 '보통' 품질과 같은 수의 풀과 꽃, 잎을 만듭니다.
class MeadowWorld final
{
public:
    // 가까운 풀과 먼 풀, 꽃의 수입니다.
    static constexpr std::uint32_t NearGrassCount = 300000;
    static constexpr std::uint32_t FarGrassCount = 100000;
    static constexpr std::uint32_t FlowerCount = 26000;
    // 잎의 65%만 그리고, 그만큼 잎을 크게 그려 빈틈을 메웁니다.
    static constexpr double LeafShare = 0.65;

    // 땅, 나무, 건물, 풀을 차례로 만들고 걸린 시간을 돌려줍니다.
    float Generate();

    std::vector<float> heightMap;
    std::vector<std::uint8_t> kindMap;
    std::vector<std::uint8_t> colorMap;
    MeadowMesh ground;
    MeadowMesh distantRing;
    // 줄기와 가지입니다.
    MeadowMesh trunks;
    MeadowMesh rocks;
    // 여울을 건너는 징검다리 돌입니다. 물 시뮬레이션이 같은 돌을 피해 흐릅니다.
    std::vector<MeadowRockDescription> steppingStones;
    std::vector<MeadowLeafInstance> leaves;
    // 앞쪽의 잎 덩어리 수와, 그릴 잎의 수입니다.
    std::uint32_t softLeafCount = 0;
    std::uint32_t drawnLeafCount = 0;
    std::vector<MeadowBrickInstance> bricks;
    // 망루 깃대 끝입니다. 깃발이 여기에 달립니다.
    DirectX::XMFLOAT3 flagPole{};
    std::vector<MeadowTuftInstance> nearGrass;
    std::vector<MeadowTuftInstance> farGrass;
    std::vector<MeadowTuftInstance> flowers;

private:
    static std::vector<MeadowTuftInstance> CreateTufts(std::uint32_t count, std::uint32_t seed);
};
