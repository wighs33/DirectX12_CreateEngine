#pragma once

#include "FluidSection.h"
#include "MeadowShapes.h"

#include <DirectXMath.h>

#include <vector>

// 물이 흐르는 바닥의 높이를 구간 좌표의 촘촘한 격자에 담습니다.
// 강바닥은 초원의 땅 Mesh와 같은 삼각형으로 높이를 구해, 물가가 화면에 그린 땅과 맞닿습니다.
// 징검다리 돌은 그린 돌 Mesh의 윗면을 그대로 바닥에 얹습니다. 마지막에 살짝 흐려 기울기가 갑자기 꺾이지 않게 합니다.
class FluidBed final
{
public:
    // u 방향 columns칸, v 방향 rows칸입니다. (column, row) 점의 자리는 origin + (column, row) * spacing입니다.
    struct Grid
    {
        DirectX::XMFLOAT2 origin{ 0.0f, 0.0f };
        float spacing = 1.0f;
        int columns = 0;
        int rows = 0;
        // 한 줄(row)씩 이어 담습니다.
        std::vector<float> heights;

        float At(int column, int row) const;
    };

    FluidBed() = delete;

    // 강의 구간입니다. u 방향은 양 끝을 이어 붙이므로 마지막 칸 다음이 다시 첫 칸입니다.
    // 양 끝에서 blendLength 안은 두 끝의 바닥을 평균한 모양으로 바꿔, 이어 붙인 곳에 턱이 없게 합니다.
    // blurRadius는 마지막에 흐리는 Gaussian의 표준 편차(m)입니다.
    static Grid CreateRiver(
        const FluidSection& section,
        const DirectX::XMFLOAT2& domainMin,
        const DirectX::XMFLOAT2& domainSize,
        float spacing,
        const std::vector<MeadowRockDescription>& stones,
        float blendLength,
        float blurRadius);

    // 높이가 0인 평평한 바닥입니다. 벽 시험에 씁니다.
    static Grid CreateFlat(const DirectX::XMFLOAT2& domainMin, const DirectX::XMFLOAT2& domainSize);

    // MeadowTerrain::CreateGround가 만든 땅 Mesh의 삼각형으로 구한 높이입니다.
    static double GetGroundMeshHeight(double x, double z);

private:
    // 돌 Mesh의 삼각형이 덮는 점마다 높이를 돌의 윗면까지 올립니다.
    static void RaiseToStone(
        std::vector<float>& heights,
        int columns,
        int rows,
        const DirectX::XMFLOAT2& origin,
        float spacing,
        const FluidSection& section,
        const MeadowRockDescription& stone);
    static void Blur(Grid& grid, float radius);
};
