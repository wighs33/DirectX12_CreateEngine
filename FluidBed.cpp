#include "FluidBed.h"

#include "MeadowTerrain.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <unordered_map>

using namespace DirectX;

namespace
{
    // MeadowTerrain::CreateGround의 격자입니다. 한 변을 256칸으로 나눕니다.
    constexpr int GroundCells = 256;

    // 땅 Mesh의 정점 높이입니다. 같은 정점을 여러 번 묻으므로 한 번 구한 값을 둡니다.
    double GroundVertexHeight(int column, int row)
    {
        static std::unordered_map<long long, double> cache;
        const long long key = static_cast<long long>(row) * (GroundCells + 1) + column;
        const auto found = cache.find(key);
        if (found != cache.end())
        {
            return found->second;
        }
        const double step = MeadowTerrain::HalfSize * 2.0 / GroundCells;
        const double x = -MeadowTerrain::HalfSize + column * step;
        const double z = -MeadowTerrain::HalfSize + row * step;
        // Mesh는 정점의 높이를 float로 담습니다.
        const double height = static_cast<float>(MeadowTerrain::GetHeight(x, z));
        cache.emplace(key, height);
        return height;
    }

    float Smooth(float edge0, float edge1, float value)
    {
        const float t = std::clamp((value - edge0) / (edge1 - edge0), 0.0f, 1.0f);
        return t * t * (3.0f - 2.0f * t);
    }
}

float FluidBed::Grid::At(int column, int row) const
{
    column = std::clamp(column, 0, columns - 1);
    row = std::clamp(row, 0, rows - 1);
    return heights[static_cast<std::size_t>(row) * columns + column];
}

FluidBed::Grid FluidBed::CreateRiver(
    const FluidSection& section,
    const XMFLOAT2& domainMin,
    const XMFLOAT2& domainSize,
    float spacing,
    const std::vector<MeadowRockDescription>& stones,
    float blendLength,
    float blurRadius)
{
    Grid grid;
    grid.origin = domainMin;
    grid.spacing = spacing;
    grid.columns = static_cast<int>(std::lround(domainSize.x / spacing));
    grid.rows = static_cast<int>(std::lround(domainSize.y / spacing)) + 1;

    // 이어 붙이기 전에는 u의 끝 점(첫 점과 같은 자리가 될 점)까지 한 줄 더 구합니다.
    const int columnsWithEnd = grid.columns + 1;
    std::vector<float> heights(static_cast<std::size_t>(columnsWithEnd) * grid.rows);
    for (int row = 0; row < grid.rows; ++row)
    {
        for (int column = 0; column < columnsWithEnd; ++column)
        {
            const XMFLOAT2 xz = section.ToMeadow(
                domainMin.x + column * spacing,
                domainMin.y + row * spacing);
            heights[static_cast<std::size_t>(row) * columnsWithEnd + column] =
                static_cast<float>(GetGroundMeshHeight(xz.x, xz.y));
        }
    }

    for (const MeadowRockDescription& stone : stones)
    {
        RaiseToStone(heights, columnsWithEnd, grid.rows, domainMin, spacing, section, stone);
    }

    // 양 끝을 두 끝의 평균으로 맞춰, 하류 끝에서 나간 물이 상류 끝으로 들어올 때 바닥이 이어지게 합니다.
    for (int row = 0; row < grid.rows; ++row)
    {
        float* const line = &heights[static_cast<std::size_t>(row) * columnsWithEnd];
        const float shared = 0.5f * (line[0] + line[grid.columns]);
        for (int column = 0; column < columnsWithEnd; ++column)
        {
            const float u = column * spacing;
            const float fromEnd = (std::min)(u, domainSize.x - u);
            const float weight = 1.0f - Smooth(0.0f, blendLength, fromEnd);
            line[column] += (shared - line[column]) * weight;
        }
    }

    grid.heights.resize(static_cast<std::size_t>(grid.columns) * grid.rows);
    for (int row = 0; row < grid.rows; ++row)
    {
        std::copy_n(
            &heights[static_cast<std::size_t>(row) * columnsWithEnd],
            grid.columns,
            &grid.heights[static_cast<std::size_t>(row) * grid.columns]);
    }
    Blur(grid, blurRadius);
    return grid;
}

FluidBed::Grid FluidBed::CreateFlat(const XMFLOAT2& domainMin, const XMFLOAT2& domainSize)
{
    Grid grid;
    grid.origin = domainMin;
    grid.spacing = (std::max)(domainSize.x, domainSize.y);
    grid.columns = 2;
    grid.rows = 2;
    grid.heights.assign(4, 0.0f);
    return grid;
}

double FluidBed::GetGroundMeshHeight(double x, double z)
{
    const double step = MeadowTerrain::HalfSize * 2.0 / GroundCells;
    const double gridX = (x + MeadowTerrain::HalfSize) / step;
    const double gridZ = (z + MeadowTerrain::HalfSize) / step;
    const int column = std::clamp(static_cast<int>(std::floor(gridX)), 0, GroundCells - 1);
    const int row = std::clamp(static_cast<int>(std::floor(gridZ)), 0, GroundCells - 1);
    const double s = std::clamp(gridX - column, 0.0, 1.0);
    const double t = std::clamp(gridZ - row, 0.0, 1.0);

    // 칸 하나를 (모서리, 앞, 오른쪽)과 (오른쪽, 앞, 앞 오른쪽) 두 삼각형으로 나눈 Mesh와 같습니다.
    const double corner = GroundVertexHeight(column, row);
    const double right = GroundVertexHeight(column + 1, row);
    const double front = GroundVertexHeight(column, row + 1);
    const double frontRight = GroundVertexHeight(column + 1, row + 1);
    if (s + t <= 1.0)
    {
        return corner + s * (right - corner) + t * (front - corner);
    }
    return frontRight + (1.0 - s) * (front - frontRight) + (1.0 - t) * (right - frontRight);
}

void FluidBed::RaiseToStone(
    std::vector<float>& heights,
    int columns,
    int rows,
    const XMFLOAT2& origin,
    float spacing,
    const FluidSection& section,
    const MeadowRockDescription& stone)
{
    const MeadowShape shape = MeadowShapes::CreateRock(stone);
    const std::size_t vertexCount = shape.positions.size() / 3;
    std::vector<XMFLOAT3> points(vertexCount);
    for (std::size_t index = 0; index < vertexCount; ++index)
    {
        const XMFLOAT2 local = section.ToLocal(
            static_cast<float>(shape.positions[index * 3]),
            static_cast<float>(shape.positions[index * 3 + 2]));
        // x, y는 격자 칸 단위의 자리이고 z는 높이입니다.
        points[index] = XMFLOAT3(
            (local.x - origin.x) / spacing,
            (local.y - origin.y) / spacing,
            static_cast<float>(shape.positions[index * 3 + 1]));
    }

    for (std::size_t face = 0; face + 2 < shape.indices.size(); face += 3)
    {
        const XMFLOAT3& a = points[shape.indices[face]];
        const XMFLOAT3& b = points[shape.indices[face + 1]];
        const XMFLOAT3& c = points[shape.indices[face + 2]];
        const float area = (b.x - a.x) * (c.y - a.y) - (c.x - a.x) * (b.y - a.y);
        if (std::fabs(area) < 1e-8f)
        {
            continue;
        }
        const int firstColumn = (std::max)(0, static_cast<int>(std::ceil((std::min)({ a.x, b.x, c.x }))));
        const int lastColumn = (std::min)(columns - 1, static_cast<int>(std::floor((std::max)({ a.x, b.x, c.x }))));
        const int firstRow = (std::max)(0, static_cast<int>(std::ceil((std::min)({ a.y, b.y, c.y }))));
        const int lastRow = (std::min)(rows - 1, static_cast<int>(std::floor((std::max)({ a.y, b.y, c.y }))));
        for (int row = firstRow; row <= lastRow; ++row)
        {
            for (int column = firstColumn; column <= lastColumn; ++column)
            {
                // 무게 중심 좌표로 점이 삼각형 안인지 보고 높이를 섞습니다.
                const float px = static_cast<float>(column);
                const float py = static_cast<float>(row);
                const float weightA = ((b.x - px) * (c.y - py) - (c.x - px) * (b.y - py)) / area;
                const float weightB = ((c.x - px) * (a.y - py) - (a.x - px) * (c.y - py)) / area;
                const float weightC = 1.0f - weightA - weightB;
                if (weightA < -1e-4f || weightB < -1e-4f || weightC < -1e-4f)
                {
                    continue;
                }
                const float height = weightA * a.z + weightB * b.z + weightC * c.z;
                float& target = heights[static_cast<std::size_t>(row) * columns + column];
                target = (std::max)(target, height);
            }
        }
    }
}

void FluidBed::Blur(Grid& grid, float radius)
{
    const float sigma = radius / grid.spacing;
    if (sigma <= 0.0f)
    {
        return;
    }
    const int reach = static_cast<int>(std::ceil(sigma * 2.5f));
    std::vector<float> weights(static_cast<std::size_t>(reach) * 2 + 1);
    float total = 0.0f;
    for (int offset = -reach; offset <= reach; ++offset)
    {
        const float weight = std::exp(-0.5f * offset * offset / (sigma * sigma));
        weights[static_cast<std::size_t>(offset + reach)] = weight;
        total += weight;
    }
    for (float& weight : weights)
    {
        weight /= total;
    }

    // u 방향은 이어 붙인 축이라 반대쪽 끝에서 이어 읽고, v 방향은 끝 점을 되풀이해 읽습니다.
    std::vector<float> blurred(grid.heights.size());
    for (int row = 0; row < grid.rows; ++row)
    {
        for (int column = 0; column < grid.columns; ++column)
        {
            float sum = 0.0f;
            for (int offset = -reach; offset <= reach; ++offset)
            {
                const int source = ((column + offset) % grid.columns + grid.columns) % grid.columns;
                sum += weights[static_cast<std::size_t>(offset + reach)] *
                    grid.heights[static_cast<std::size_t>(row) * grid.columns + source];
            }
            blurred[static_cast<std::size_t>(row) * grid.columns + column] = sum;
        }
    }
    for (int row = 0; row < grid.rows; ++row)
    {
        for (int column = 0; column < grid.columns; ++column)
        {
            float sum = 0.0f;
            for (int offset = -reach; offset <= reach; ++offset)
            {
                const int source = std::clamp(row + offset, 0, grid.rows - 1);
                sum += weights[static_cast<std::size_t>(offset + reach)] *
                    blurred[static_cast<std::size_t>(source) * grid.columns + column];
            }
            grid.heights[static_cast<std::size_t>(row) * grid.columns + column] = sum;
        }
    }
}
