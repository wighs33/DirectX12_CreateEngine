#pragma once

#include "MeadowNoise.h"

#include <vector>

// 초원에 무엇을 어디에 두는지 적은 배치표입니다. 웹 원본과 같은 자리이고 단위는 미터입니다.
// 가운데가 (0, 0)이고, 처음 시점은 (3, 74)에서 강과 탑이 있는 -z쪽을 봅니다.
class MeadowLayout final
{
public:
    struct Circle
    {
        double x;
        double z;
        double radius;
    };

    struct Tower
    {
        double x;
        double z;
        double size;
        double height;
    };

    struct Cottage
    {
        double x;
        double z;
        double width;
        double depth;
        double yaw;
    };

    struct Hill
    {
        double x;
        double z;
        double radius;
        double rise;
    };

    // 땅을 평평하게 고르는 원입니다. radius 안은 평평하고, fall만큼 가며 원래 땅으로 돌아갑니다.
    struct FlatPad
    {
        double x;
        double z;
        double radius;
        double fall;
    };

    // 나무 한 그루의 자리와 크기 배수입니다.
    struct TreeSpot
    {
        double x;
        double z;
        double scale;
    };

    MeadowLayout() = delete;

    static constexpr Circle Pond{ 50.0, 24.0, 15.0 };
    // 강이 얕아지는 여울입니다. 징검다리가 놓입니다.
    static constexpr Circle Ford{ 6.0, 7.0, 4.5 };
    static constexpr Tower WatchTower{ 22.0, -31.0, 7.0, 15.0 };
    static constexpr Cottage Cabin{ -32.0, -43.0, 8.0, 5.4, 0.32 };
    // 돌을 둥글게 세운 언덕입니다.
    static constexpr Hill StoneHill{ -58.0, 50.0, 8.5, 3.6 };
    // Pandora Engine의 장면이 서는 무대입니다. 처음 시점 바로 앞의 흙길 위입니다.
    static constexpr FlatPad Stage{ 3.0, 71.0, 3.5, 5.0 };

    static const std::vector<MeadowNoise::Point2>& GetRiver();
    // 연못에서 흘러 나가는 물길입니다.
    static const std::vector<MeadowNoise::Point2>& GetOutflow();
    static const std::vector<std::vector<MeadowNoise::Point2>>& GetPaths();
    // 탑, 오두막, 무대 자리입니다.
    static const std::vector<FlatPad>& GetFlatPads();
    static const std::vector<TreeSpot>& GetBroadleafTrees();
    static const std::vector<TreeSpot>& GetPines();
};
