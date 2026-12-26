#pragma once

#include "MeadowShapes.h"

#include <DirectXMath.h>

#include <array>
#include <cstdint>
#include <vector>

// 잎 한 장(또는 잎 덩어리 하나)입니다. Meadow.hlsl의 MeadowLeaf와 같은 배치입니다.
struct MeadowLeafInstance
{
    // 자리와 크기입니다.
    DirectX::XMFLOAT4 positionSize;
    // 수관 바깥을 향한 방향과, 수관 속(0)에서 겉(1)까지의 깊이입니다.
    DirectX::XMFLOAT4 directionInner;
    // 종류(0 넓은 잎, 1 솔잎, 2 덩어리), 씨앗, 색조, 흔들림입니다.
    DirectX::XMFLOAT4 kindSeedToneSway;
    DirectX::XMFLOAT4 color;
};

// 잎을 모아 두었다가 순서를 섞어 GPU에 올릴 목록으로 만듭니다.
// 부드러운 잎 덩어리를 앞에 두므로, 잎의 수를 줄여도 덩어리는 모두 그려집니다.
class MeadowLeafList final
{
public:
    struct Leaf
    {
        double x;
        double y;
        double z;
        double size;
        double directionX;
        double directionY;
        double directionZ;
        double inner;
        int kind;
        double seed;
        double tone;
        double sway;
        std::array<double, 3> color;
    };

    void Add(const Leaf& leaf);
    // 잎의 순서를 씨앗으로 섞습니다. 앞에서부터 일부만 그려도 나무마다 고르게 줄어듭니다.
    std::vector<MeadowLeafInstance> Build(std::uint32_t seed) const;
    std::uint32_t GetSoftCount() const;

private:
    std::vector<Leaf> soft_;
    std::vector<Leaf> leaves_;
};

// 넓은 잎 나무, 소나무, 먼 숲, 물가의 바위와 돌 언덕을 만듭니다.
class MeadowPlants final
{
public:
    MeadowPlants() = delete;

    // 줄기와 가지는 trunks에, 잎은 leaves에 더합니다. index는 나무마다 다른 씨앗입니다.
    static void AddBroadleafTree(
        double x,
        double z,
        double scale,
        std::uint32_t index,
        MeadowMeshBuilder& trunks,
        MeadowLeafList& leaves);
    static void AddPine(
        double x,
        double z,
        double scale,
        std::uint32_t index,
        MeadowMeshBuilder& trunks,
        MeadowLeafList& leaves);
    // 초원 밖 언덕과 산기슭을 덮는 둥근 나무 덩어리입니다.
    static void AddDistantForest(MeadowLeafList& leaves, int count);
    // 강가와 연못가의 바위, 흩어진 바위, 징검다리, 돌 언덕의 선돌과 제단입니다.
    // 징검다리 돌의 모양은 steppingStones에도 담습니다.
    static void AddRocks(
        MeadowMeshBuilder& rocks,
        std::vector<MeadowRockDescription>& steppingStones);
};
