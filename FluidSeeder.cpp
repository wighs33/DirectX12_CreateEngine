#include "FluidSeeder.h"

#include <algorithm>
#include <cmath>
#include <cstddef>

using namespace DirectX;

namespace
{
    // 칸 안에 여러 입자를 고르게 흩는 수열(R2)의 두 비율입니다. 앞선 점들과 겹치지 않는 자리를 고릅니다.
    constexpr double SpreadU = 0.7548776662466927;
    constexpr double SpreadV = 0.5698402909980532;

    double Fraction(double value)
    {
        return value - std::floor(value);
    }
}

std::vector<FluidParticle> FluidSeeder::FillBed(
    const FluidBed::Grid& bed,
    const XMFLOAT2& domainMin,
    const XMFLOAT2& domainSize,
    float waterLevel,
    float particleVolume,
    const std::vector<float>& flowSpeeds)
{
    const double cellArea = static_cast<double>(bed.spacing) * bed.spacing;
    std::vector<double> wanted(bed.heights.size());
    for (std::size_t index = 0; index < bed.heights.size(); ++index)
    {
        const double depth = (std::max)(0.0, static_cast<double>(waterLevel) - bed.heights[index]);
        wanted[index] = depth * cellArea / particleVolume;
    }

    std::vector<FluidParticle> particles;
    double spreadSeed = 0.0;
    for (int row = 0; row < bed.rows; ++row)
    {
        // 줄마다 방향을 바꿔 가며(뱀 모양) 남은 몫을 다음 점과 아랫줄로 넘깁니다(Floyd-Steinberg).
        const bool isForward = row % 2 == 0;
        for (int step = 0; step < bed.columns; ++step)
        {
            const int column = isForward ? step : bed.columns - 1 - step;
            const std::size_t index = static_cast<std::size_t>(row) * bed.columns + column;
            const double value = wanted[index];
            const int count = (std::max)(0, static_cast<int>(std::floor(value + 0.5)));
            const double error = value - count;
            const int ahead = isForward ? 1 : -1;
            const int aheadColumn = (column + ahead + bed.columns) % bed.columns;
            const int behindColumn = (column - ahead + bed.columns) % bed.columns;
            wanted[static_cast<std::size_t>(row) * bed.columns + aheadColumn] += error * 7.0 / 16.0;
            if (row + 1 < bed.rows)
            {
                const std::size_t below = static_cast<std::size_t>(row + 1) * bed.columns;
                wanted[below + behindColumn] += error * 3.0 / 16.0;
                wanted[below + column] += error * 5.0 / 16.0;
                wanted[below + aheadColumn] += error * 1.0 / 16.0;
            }

            const double centerU = domainMin.x + column * static_cast<double>(bed.spacing);
            const double centerV = bed.origin.y + row * static_cast<double>(bed.spacing);
            for (int particleIndex = 0; particleIndex < count; ++particleIndex)
            {
                spreadSeed += 1.0;
                const double u = centerU + (Fraction(0.5 + SpreadU * spreadSeed) - 0.5) * bed.spacing;
                const double v = centerV + (Fraction(0.5 + SpreadV * spreadSeed) - 0.5) * bed.spacing;
                FluidParticle particle;
                // 이어 붙인 u 축은 구간 안으로 되돌립니다.
                const double wrapped = domainMin.x + Fraction((u - domainMin.x) / domainSize.x) * domainSize.x;
                particle.position = XMFLOAT2(static_cast<float>(wrapped), static_cast<float>(v));
                const double amount = std::clamp((wrapped - domainMin.x) / domainSize.x, 0.0, 1.0);
                const std::size_t flowIndex = (std::min)(
                    static_cast<std::size_t>(amount * flowSpeeds.size()),
                    flowSpeeds.size() - 1);
                particle.velocity = XMFLOAT2(flowSpeeds[flowIndex], 0.0f);
                particle.bed = bed.heights[index];
                particles.push_back(particle);
            }
        }
    }
    return particles;
}

std::vector<FluidParticle> FluidSeeder::FillLattice(
    const XMFLOAT2& domainMin,
    const XMFLOAT2& domainSize,
    float depth,
    const XMFLOAT2& velocity,
    float wantedVolume,
    float& particleVolume)
{
    const float spacing = std::sqrt(wantedVolume / depth);
    const int columns = (std::max)(1, static_cast<int>(std::lround(domainSize.x / spacing)));
    const int rows = (std::max)(1, static_cast<int>(std::lround(domainSize.y / spacing)));
    const float spacingU = domainSize.x / columns;
    const float spacingV = domainSize.y / rows;
    particleVolume = depth * spacingU * spacingV;

    std::vector<FluidParticle> particles;
    particles.reserve(static_cast<std::size_t>(columns) * rows);
    for (int row = 0; row < rows; ++row)
    {
        for (int column = 0; column < columns; ++column)
        {
            FluidParticle particle;
            particle.position = XMFLOAT2(
                domainMin.x + (column + 0.5f) * spacingU,
                domainMin.y + (row + 0.5f) * spacingV);
            particle.velocity = velocity;
            particle.depth = depth;
            particles.push_back(particle);
        }
    }
    return particles;
}
