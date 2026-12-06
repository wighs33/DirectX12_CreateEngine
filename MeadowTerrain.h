#pragma once

#include "MeadowShapes.h"

#include <array>
#include <cstdint>
#include <vector>

// 초원의 땅 높이, 땅의 종류, 풀밭의 색을 계산하고 땅과 먼 산의 Mesh를 만듭니다.
// 셰이더도 같은 값을 읽도록 높이와 종류와 색을 Texture로 만들어 둡니다.
class MeadowTerrain final
{
public:
    // 가까운 초원은 가운데에서 이 거리까지의 정사각형입니다. 그 밖은 먼 산의 고리가 덮습니다.
    static constexpr double HalfSize = 130.0;
    // 높이와 종류 Texture의 한 변 칸 수입니다.
    static constexpr int MapResolution = 256;
    static constexpr int ColorResolution = 512;

    MeadowTerrain() = delete;

    static double GetHeight(double x, double z);
    // x 흙길, y 젖은 땅, z 꽃, w 풀이 자란 정도입니다. 모두 0~1입니다.
    static std::array<double, 4> GetKind(double x, double z, double height);

    // 칸 가운데의 높이(실수)와 종류(RGBA8)를 한 줄씩 채웁니다. z가 작은 줄이 먼저입니다.
    static void CreateMaps(std::vector<float>& heights, std::vector<std::uint8_t>& kinds);
    // 풀밭의 바탕색(RGBA8)입니다.
    static std::vector<std::uint8_t> CreateColorMap();
    // 가까운 초원의 땅입니다. 한 변을 256칸으로 나눈 격자입니다.
    static MeadowMesh CreateGround();
    // 100m에서 2600m까지 점점 넓어지는 고리 모양의 먼 땅입니다.
    static MeadowMesh CreateDistantRing();

private:
    // 강과 연못을 파기 전, 언덕과 먼 산만 쌓은 높이입니다.
    static double GetBaseHeight(double x, double z);
};
