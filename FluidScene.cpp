#include "FluidScene.h"

#include "FluidSeeder.h"
#include "MeadowLayout.h"
#include "MeadowTerrain.h"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <limits>

using namespace DirectX;

namespace
{
    constexpr float Pi = 3.14159265f;
    // 바닥 높이 격자와 수면 격자의 간격(m)입니다. 커널 반지름(0.25m)의 반입니다.
    constexpr float GridSpacing = 0.125f;
    // 이어 붙인 양 끝에서 바닥을 맞추는 너비, 흐름 쪽으로 끌어당기는 띠의 너비(m)입니다.
    constexpr float RiverBlendLength = 1.5f;
    constexpr float RiverBandWidth = 1.5f;
    // 바닥을 흐리는 Gaussian의 표준 편차(m)입니다.
    constexpr float RiverBlur = 0.1f;
    // 돌의 단단한 속은 그린 돌보다 작게 잡습니다. 그린 돌은 노이즈로 20%쯤 들쭉날쭉합니다.
    constexpr float StoneCoreScale = 0.75f;
    // 가장 얕은 단면 넓이(m²)입니다. 물이 거의 없는 토막에서 흐름 속도가 치솟지 않게 합니다.
    constexpr float MinCrossSection = 0.05f;

    // 벽 시험의 수로입니다. 무대 뒤 6m에 초원의 x 방향으로 놓습니다.
    constexpr float WallTestLength = 24.0f;
    constexpr float WallTestWidth = 2.0f;
    constexpr float WallTestDepth = 0.46f;
    constexpr float WallTestSpeed = 2.0f;
    constexpr float WallTestBehindStage = 6.0f;
}

float FluidScene::GetWaterVolume() const
{
    return static_cast<float>(particles.size()) * particleVolume;
}

FluidScene FluidSceneBuilder::CreateRiver(
    const std::vector<MeadowRockDescription>& steppingStones,
    float flowRate)
{
    FluidScene scene;
    scene.kind = FluidSceneKind::River;

    // 여울 가운데에서 가장 가까운 강줄기 위의 점과 그 마디의 방향을 구간의 틀로 씁니다.
    // 여울 근처의 강은 거의 곧아서 구간 안에서 물길이 u 축을 따라갑니다.
    const std::vector<MeadowNoise::Point2>& river = MeadowLayout::GetRiver();
    const MeadowLayout::Circle& ford = MeadowLayout::Ford;
    double nearest = (std::numeric_limits<double>::max)();
    XMFLOAT2 center{ static_cast<float>(ford.x), static_cast<float>(ford.z) };
    XMFLOAT2 direction{ 1.0f, 0.0f };
    for (std::size_t index = 0; index + 1 < river.size(); ++index)
    {
        const double ax = river[index][0];
        const double az = river[index][1];
        const double bx = river[index + 1][0] - ax;
        const double bz = river[index + 1][1] - az;
        const double length = bx * bx + bz * bz;
        const double t = std::clamp(((ford.x - ax) * bx + (ford.z - az) * bz) / length, 0.0, 1.0);
        const double px = ax + bx * t;
        const double pz = az + bz * t;
        const double distance = std::hypot(ford.x - px, ford.z - pz);
        if (distance < nearest)
        {
            nearest = distance;
            center = XMFLOAT2(static_cast<float>(px), static_cast<float>(pz));
            direction = XMFLOAT2(static_cast<float>(bx), static_cast<float>(bz));
        }
    }
    scene.section = FluidSection(center, direction);
    scene.domainMin = XMFLOAT2(-RiverLength * 0.5f, -RiverWidth * 0.5f);
    scene.domainSize = XMFLOAT2(RiverLength, RiverWidth);
    scene.kernelRadius = 0.25f;
    scene.boundaryFlags = FluidBoundary::PeriodicU;
    scene.bed = FluidBed::CreateRiver(
        scene.section,
        scene.domainMin,
        scene.domainSize,
        GridSpacing,
        steppingStones,
        RiverBlendLength,
        RiverBlur);

    // u 토막(바닥 격자의 열)마다 수면 아래 단면의 넓이입니다.
    const float waterLevel = 0.0f;
    scene.crossSections.assign(static_cast<std::size_t>(scene.bed.columns), 0.0f);
    double volume = 0.0;
    for (int column = 0; column < scene.bed.columns; ++column)
    {
        float area = 0.0f;
        for (int row = 0; row < scene.bed.rows; ++row)
        {
            area += (std::max)(0.0f, waterLevel - scene.bed.At(column, row)) * scene.bed.spacing;
        }
        scene.crossSections[static_cast<std::size_t>(column)] = area;
        volume += static_cast<double>(area) * scene.bed.spacing;
    }

    for (const MeadowRockDescription& stone : steppingStones)
    {
        const XMFLOAT2 local = scene.section.ToLocal(static_cast<float>(stone.x), static_cast<float>(stone.z));
        // MeadowShapes::CreateRock은 돌의 x 축을 (cos, -sin) 방향으로 돌립니다.
        const XMFLOAT2 axis = scene.section.ToLocalDirection(
            static_cast<float>(std::cos(stone.yaw)),
            static_cast<float>(-std::sin(stone.yaw)));
        scene.stones.push_back(XMFLOAT4(
            local.x,
            local.y,
            static_cast<float>(stone.sizeX) * StoneCoreScale,
            static_cast<float>(stone.sizeZ) * StoneCoreScale));
        scene.stones.push_back(XMFLOAT4(axis.x, axis.y, 0.0f, 0.0f));
    }

    // 2차원 커널 안의 입자 수는 (커널 넓이 x 깊이 / 부피)입니다. 깊이가 16cm인 여울에서 20개가 되게 부피를 고릅니다.
    const float radius = scene.kernelRadius;
    scene.particleVolume = Pi * radius * radius * ReferenceDepth / ReferenceNeighbors;
    if (volume / scene.particleVolume > MaxParticles)
    {
        scene.particleVolume = static_cast<float>(volume / MaxParticles);
    }

    scene.particles = FluidSeeder::FillBed(
        scene.bed,
        scene.domainMin,
        scene.domainSize,
        waterLevel,
        scene.particleVolume,
        CalculateFlowSpeeds(scene, flowRate));

    scene.bandWidth = RiverBandWidth;
    scene.bandRate = 3.0f;
    scene.settleSeconds = 3.0f;
    scene.settleRate = 6.0f;
    scene.viscosity = 0.3f;
    scene.friction = 0.004f;
    scene.drawHeight = 0.0f;
    scene.edgeFade = RiverBlendLength;
    scene.hidesMeadowWater = true;
    scene.surfaceSpacing = GridSpacing;
    return scene;
}

FluidScene FluidSceneBuilder::CreateWallTest()
{
    FluidScene scene;
    scene.kind = FluidSceneKind::WallTest;
    const MeadowLayout::FlatPad& stage = MeadowLayout::Stage;
    const XMFLOAT2 center{
        static_cast<float>(stage.x),
        static_cast<float>(stage.z - WallTestBehindStage) };
    scene.section = FluidSection(center, XMFLOAT2(1.0f, 0.0f));
    scene.domainMin = XMFLOAT2(-WallTestLength * 0.5f, -WallTestWidth * 0.5f);
    scene.domainSize = XMFLOAT2(WallTestLength, WallTestWidth);
    scene.kernelRadius = 0.25f;
    // 물이 달리는 u 방향은 양 끝이 벽이고, 폭(v) 방향은 이어 붙여 끝없이 넓은 수로처럼 둡니다.
    scene.boundaryFlags = FluidBoundary::WallsU | FluidBoundary::PeriodicV;
    scene.bed = FluidBed::CreateFlat(scene.domainMin, scene.domainSize);
    scene.crossSections.assign(1, WallTestWidth * WallTestDepth);

    const float radius = scene.kernelRadius;
    const float wantedVolume = Pi * radius * radius * ReferenceDepth / ReferenceNeighbors;
    scene.testDepth = WallTestDepth;
    scene.testSpeed = WallTestSpeed;
    scene.particles = FluidSeeder::FillLattice(
        scene.domainMin,
        scene.domainSize,
        WallTestDepth,
        XMFLOAT2(WallTestSpeed, 0.0f),
        wantedVolume,
        scene.particleVolume);
    // 하류 벽 앞 0.5~2m에서 깊이를 잽니다. 벽에서 되돌아가는 단은 1.8m/s로 물러나므로 1초 뒤에는 이 범위를 지납니다.
    scene.measureFrom = scene.domainMin.x + scene.domainSize.x - 2.0f;
    scene.measureTo = scene.domainMin.x + scene.domainSize.x - 0.5f;

    scene.viscosity = 0.3f;
    scene.friction = 0.0f;

    // 수로가 땅에 묻히지 않게 바닥을 수로 밑에서 가장 높은 땅보다 2cm 위에 둡니다.
    double highest = -(std::numeric_limits<double>::max)();
    for (float u = scene.domainMin.x; u <= scene.domainMin.x + scene.domainSize.x; u += 0.5f)
    {
        for (float v = scene.domainMin.y; v <= scene.domainMin.y + scene.domainSize.y; v += 0.5f)
        {
            const XMFLOAT2 xz = scene.section.ToMeadow(u, v);
            highest = (std::max)(highest, MeadowTerrain::GetHeight(xz.x, xz.y));
        }
    }
    scene.drawHeight = static_cast<float>(highest) + 0.02f;
    scene.edgeFade = 0.0f;
    scene.hidesMeadowWater = false;
    scene.surfaceSpacing = GridSpacing;
    return scene;
}

std::vector<float> FluidSceneBuilder::CalculateFlowSpeeds(const FluidScene& scene, float flowRate)
{
    std::vector<float> speeds(scene.crossSections.size(), 0.0f);
    if (scene.kind != FluidSceneKind::River)
    {
        return speeds;
    }
    for (std::size_t index = 0; index < speeds.size(); ++index)
    {
        speeds[index] = flowRate / (std::max)(scene.crossSections[index], MinCrossSection);
    }
    return speeds;
}

float FluidSceneBuilder::CalculateWallDepth(float depth, float speed)
{
    // 멈춘 물의 깊이 h2가 맞다면 (h2 - h1) * sqrt(g (h1 + h2) / (2 h1 h2))가 처음 속도와 같습니다.
    // 이 값은 h2가 클수록 커지므로 반씩 좁혀 가며 찾습니다.
    const double h1 = depth;
    auto speedFor = [h1](double h2)
    {
        return (h2 - h1) * std::sqrt(Gravity * (h1 + h2) / (2.0 * h1 * h2));
    };
    double low = h1;
    double high = h1 * 20.0;
    for (int iteration = 0; iteration < 80; ++iteration)
    {
        const double middle = 0.5 * (low + high);
        if (speedFor(middle) < speed)
        {
            low = middle;
        }
        else
        {
            high = middle;
        }
    }
    return static_cast<float>(0.5 * (low + high));
}
