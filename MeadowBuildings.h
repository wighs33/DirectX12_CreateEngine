#pragma once

#include <DirectXMath.h>

#include <array>
#include <utility>
#include <vector>

class MeadowRandom;

// 상자 하나로 그리는 벽돌, 판자, 기와, 유리창입니다. Meadow.hlsl의 MeadowBrick과 같은 배치입니다.
struct MeadowBrickInstance
{
    DirectX::XMFLOAT3 position;
    // y축, x축, z축 순서로 돌리는 각도입니다.
    DirectX::XMFLOAT3 rotation;
    DirectX::XMFLOAT3 size;
    // w는 재질입니다. 0은 돌, 1은 나무, 2는 기와, 3은 유리창입니다.
    DirectX::XMFLOAT4 color;
};

// 망루와 오두막을 상자를 하나씩 쌓아 만듭니다. 상자는 모두 인스턴싱으로 한 번에 그립니다.
class MeadowBuildings final
{
public:
    // 벽 한 줄(한 단)을 쌓는 값입니다. 비워 둘 구간에는 문과 창이 들어갑니다.
    struct Course
    {
        std::array<double, 3> origin;
        double yaw;
        // true면 건물의 x축을 따라, false면 z축을 따라 쌓습니다.
        bool alongX;
        // 벽이 건물 가운데에서 떨어진 거리입니다.
        double offset;
        double start;
        double end;
        double y;
        double height;
        double thickness;
        double shortest;
        double longest;
        std::vector<std::pair<double, double>> openings;
        std::array<double, 3> color;
        float material;
    };

    MeadowBuildings() = delete;

    // 망루를 쌓고 꼭대기 깃대 끝의 자리를 돌려줍니다.
    static DirectX::XMFLOAT3 AddTower(std::vector<MeadowBrickInstance>& bricks);
    static void AddCottage(std::vector<MeadowBrickInstance>& bricks);

private:
    static void AddCourse(
        std::vector<MeadowBrickInstance>& bricks,
        const Course& course,
        MeadowRandom& random);
    static void AddBox(
        std::vector<MeadowBrickInstance>& bricks,
        const std::array<double, 3>& position,
        double sizeX,
        double sizeY,
        double sizeZ,
        const std::array<double, 3>& color,
        float material,
        double yaw = 0.0,
        double pitch = 0.0,
        double roll = 0.0);
    // 건물 기준점에서 (옆, 위, 앞)으로 옮긴 자리입니다. 건물이 yaw만큼 돌아 있습니다.
    static std::array<double, 3> Offset(
        const std::array<double, 3>& origin,
        double yaw,
        double side,
        double up,
        double forward);
};
