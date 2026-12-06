#include "MeadowTerrain.h"

#include "MeadowLayout.h"
#include "MeadowNoise.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr double Pi = 3.14159265358979323846;

    // 평평하게 고를 자리와, 그 자리의 원래 높이입니다. 높이는 처음 한 번만 계산합니다.
    struct PadHeight
    {
        MeadowLayout::FlatPad pad;
        double baseHeight;
    };

    std::uint8_t ToByte(double value)
    {
        return static_cast<std::uint8_t>(std::floor(value * 255.0 + 0.5));
    }
}

double MeadowTerrain::GetBaseHeight(double x, double z)
{
    using N = MeadowNoise;
    const double distance = std::hypot(x, z);
    double height =
        1.7 +
        1.5 * N::Fractal(x * 0.011 + 3.1, z * 0.011 - 7.3, 4) +
        0.35 * N::Fractal(x * 0.045, z * 0.045, 3);
    height += 5.5 * N::Bump(x - 48.0, z + 96.0, 42.0);
    height += MeadowLayout::StoneHill.rise *
        N::Bump(x - MeadowLayout::StoneHill.x, z - MeadowLayout::StoneHill.z, 17.0);
    height += 2.2 * N::Bump(x + 10.0, z - 105.0, 30.0);

    // 초원 둘레는 점점 솟아 언덕이 되고, 더 멀리는 산이 됩니다.
    const double rim = N::SmoothStep(92.0, 230.0, distance);
    height += rim * rim * (20.0 + 34.0 * (N::Fractal(x * 0.006 + 11.0, z * 0.006 - 4.0, 4) * 0.5 + 0.5));
    height += 70.0 * N::SmoothStep(220.0, 700.0, distance) *
        (N::Fractal(x * 0.0032 - 2.0, z * 0.0032 + 9.0, 4) * 0.5 + 0.5);
    height += 330.0 * N::Bump(x - 260.0, z + 1150.0, 360.0);
    height += 140.0 * N::Bump(x + 700.0, z + 1000.0, 300.0);
    return height;
}

double MeadowTerrain::GetHeight(double x, double z)
{
    using N = MeadowNoise;
    static const std::vector<PadHeight> pads = []()
    {
        std::vector<PadHeight> result;
        for (const MeadowLayout::FlatPad& pad : MeadowLayout::GetFlatPads())
        {
            result.push_back({ pad, GetBaseHeight(pad.x, pad.z) });
        }
        return result;
    }();

    double height = GetBaseHeight(x, z);
    for (const PadHeight& entry : pads)
    {
        const MeadowLayout::FlatPad& pad = entry.pad;
        const double weight = 1.0 -
            N::SmoothStep(pad.radius, pad.radius + pad.fall, std::hypot(x - pad.x, z - pad.z));
        if (weight > 0.0)
        {
            height = N::Lerp(height, entry.baseHeight + 0.15, weight);
        }
    }

    // 강바닥: 물길에 가까울수록 0 아래로 파냅니다. 여울 근처는 얕습니다.
    const double wobble = 0.6 * N::Perlin(x * 0.09, z * 0.09);
    const double toRiver = (std::min)(
        N::DistanceToPath(x, z, MeadowLayout::GetRiver()),
        N::DistanceToPath(x, z, MeadowLayout::GetOutflow())) + wobble;
    const MeadowLayout::Circle& ford = MeadowLayout::Ford;
    const double nearFord = 1.0 -
        N::SmoothStep(ford.radius * 0.5, ford.radius * 1.6, std::hypot(x - ford.x, z - ford.z));
    const double depth = N::Lerp(0.75, 0.16, nearFord);
    const double riverBed = 0.0 - depth + (std::max)(0.0, toRiver - 1.6) * 0.32;
    const double river = (1.0 - N::SmoothStep(2.5, 8.5, toRiver)) *
        (1.0 - N::SmoothStep(112.0, 128.0, std::hypot(x, z)));
    height = (std::min)(height, N::Lerp(height, riverBed, river));

    // 연못: 가장자리를 노이즈로 흔들어 둥근 원이 아니게 합니다.
    const MeadowLayout::Circle& pond = MeadowLayout::Pond;
    const double toPond = std::hypot(x - pond.x, z - pond.z) + 1.2 * N::Perlin(x * 0.07 + 4.0, z * 0.07);
    const double pondBed = 0.0 - 1.7 * (1.0 - N::SmoothStep(0.0, pond.radius * 0.9, toPond)) - 0.25 +
        (std::max)(0.0, toPond - pond.radius) * 0.3;
    const double pondWeight = 1.0 - N::SmoothStep(pond.radius * 0.8, pond.radius + 8.0, toPond);
    height = (std::min)(height, N::Lerp(height, pondBed, pondWeight));
    return height;
}

std::array<double, 4> MeadowTerrain::GetKind(double x, double z, double height)
{
    using N = MeadowNoise;
    const double wobble = 0.5 * N::Perlin(x * 0.35, z * 0.35) + 0.3 * N::Perlin(x * 1.3 + 5.0, z * 1.3);
    double toPath = 1e9;
    for (const std::vector<MeadowNoise::Point2>& path : MeadowLayout::GetPaths())
    {
        toPath = (std::min)(toPath, N::DistanceToPath(x, z, path));
    }

    const MeadowLayout::Tower& tower = MeadowLayout::WatchTower;
    double earth = 1.0 - N::SmoothStep(0.55, 1.45, toPath + wobble);
    // 탑과 오두막의 문 앞은 많이 밟혀 흙이 드러납니다.
    earth = (std::max)(earth, 1.0 - N::SmoothStep(1.5, 4.5, std::hypot(x - tower.x, z - (tower.z + 5.2)) + wobble * 2.0));
    earth = (std::max)(earth, 1.0 - N::SmoothStep(1.5, 4.0, std::hypot(x + 31.0, z + 39.5) + wobble * 2.0));

    const double aboveWater = height - 0.0;
    const double damp = 1.0 - N::SmoothStep(0.05, 0.75, aboveWater + 0.25 * wobble);
    const double flowerPatch = N::SmoothStep(0.08, 0.5, N::Fractal(x * 0.028 + 50.0, z * 0.028 - 20.0, 3));
    const double nearHill = 1.0 -
        N::SmoothStep(10.0, 22.0, std::hypot(x - MeadowLayout::StoneHill.x, z - MeadowLayout::StoneHill.z));
    double flowers = N::Clamp(flowerPatch + nearHill * 0.5, 0.0, 1.0) * (1.0 - earth) * (1.0 - damp);
    double grass = (1.0 - earth * 0.97) * N::SmoothStep(0.02, 0.25, aboveWater);
    grass *= 0.75 + 0.25 * N::SmoothStep(-0.3, 0.3, N::Perlin(x * 0.06 - 8.0, z * 0.06 + 3.0));

    // 탑과 오두막의 바닥에는 풀과 꽃이 나지 않습니다.
    if (std::abs(x - tower.x) < tower.size / 2.0 + 0.3 && std::abs(z - tower.z) < tower.size / 2.0 + 0.3)
    {
        grass = 0.0;
        flowers = 0.0;
    }
    const MeadowLayout::Cottage& cabin = MeadowLayout::Cabin;
    const double cosine = std::cos(cabin.yaw);
    const double sine = std::sin(cabin.yaw);
    const double alongWidth = cosine * (x - cabin.x) - sine * (z - cabin.z);
    const double alongDepth = sine * (x - cabin.x) + cosine * (z - cabin.z);
    if (std::abs(alongWidth) < cabin.width / 2.0 + 0.3 && std::abs(alongDepth) < cabin.depth / 2.0 + 0.3)
    {
        grass = 0.0;
        flowers = 0.0;
    }
    return { earth, damp, flowers, N::Clamp(grass, 0.0, 1.0) };
}

void MeadowTerrain::CreateMaps(std::vector<float>& heights, std::vector<std::uint8_t>& kinds)
{
    const int size = MapResolution;
    heights.assign(static_cast<std::size_t>(size) * size, 0.0f);
    kinds.assign(static_cast<std::size_t>(size) * size * 4, 0);
    for (int row = 0; row < size; ++row)
    {
        for (int column = 0; column < size; ++column)
        {
            const double x = -HalfSize + (column + 0.5) / size * HalfSize * 2.0;
            const double z = -HalfSize + (row + 0.5) / size * HalfSize * 2.0;
            const double height = GetHeight(x, z);
            const std::size_t cell = static_cast<std::size_t>(row) * size + column;
            heights[cell] = static_cast<float>(height);
            const std::array<double, 4> kind = GetKind(x, z, height);
            for (int channel = 0; channel < 4; ++channel)
            {
                kinds[cell * 4 + channel] = ToByte(kind[channel]);
            }
        }
    }
}

std::vector<std::uint8_t> MeadowTerrain::CreateColorMap()
{
    using N = MeadowNoise;
    const int size = ColorResolution;
    // 풀밭 바탕의 네 가지 초록입니다. 노이즈로 섞어 얼룩을 만듭니다.
    const double fresh[3] = { 0.47, 0.64, 0.25 };
    const double dry[3] = { 0.68, 0.7, 0.32 };
    const double straw[3] = { 0.79, 0.73, 0.46 };
    const double deep[3] = { 0.28, 0.47, 0.19 };

    std::vector<std::uint8_t> pixels(static_cast<std::size_t>(size) * size * 4, 0);
    for (int row = 0; row < size; ++row)
    {
        for (int column = 0; column < size; ++column)
        {
            const double x = -HalfSize + (column + 0.5) / size * HalfSize * 2.0;
            const double z = -HalfSize + (row + 0.5) / size * HalfSize * 2.0;
            const double broad = N::Fractal(x * 0.03 + 3.7, z * 0.03 - 1.2, 3) * 0.5 + 0.5;
            const double patch = N::Perlin(x * 0.11 - 5.0, z * 0.11 + 2.0) * 0.5 + 0.5;
            const double fine = N::Perlin(x * 0.5 + 9.0, z * 0.5) * 0.5 + 0.5;
            const double brightness = 0.93 + 0.14 * fine;
            const std::size_t pixel = (static_cast<std::size_t>(row) * size + column) * 4;
            for (int channel = 0; channel < 3; ++channel)
            {
                double color = N::Lerp(deep[channel], fresh[channel], N::SmoothStep(0.32, 0.6, broad));
                color = N::Lerp(color, dry[channel], N::SmoothStep(0.58, 0.82, patch) * 0.7);
                color = N::Lerp(color, straw[channel], N::SmoothStep(0.66, 0.85, broad * 0.6 + patch * 0.4) * 0.65);
                pixels[pixel + channel] = ToByte(N::Clamp(color * brightness, 0.0, 1.0));
            }
            pixels[pixel + 3] = 255;
        }
    }
    return pixels;
}

MeadowMesh MeadowTerrain::CreateGround()
{
    constexpr int Cells = 256;
    constexpr int Side = Cells + 1;
    const double step = HalfSize * 2.0 / Cells;

    MeadowMesh mesh;
    mesh.vertices.resize(static_cast<std::size_t>(Side) * Side);
    for (int row = 0; row < Side; ++row)
    {
        for (int column = 0; column < Side; ++column)
        {
            const double x = -HalfSize + column * step;
            const double z = -HalfSize + row * step;
            MeadowVertex& vertex = mesh.vertices[static_cast<std::size_t>(row) * Side + column];
            vertex.position = DirectX::XMFLOAT3(
                static_cast<float>(x),
                static_cast<float>(GetHeight(x, z)),
                static_cast<float>(z));
            vertex.kind = DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
        }
    }

    // 이웃한 네 정점을 이은 두 방향의 외적이 노멀입니다. 가장자리는 자기 자신을 이웃으로 씁니다.
    auto positionAt = [&mesh, Side](int column, int row)
    {
        column = std::clamp(column, 0, Side - 1);
        row = std::clamp(row, 0, Side - 1);
        return mesh.vertices[static_cast<std::size_t>(row) * Side + column].position;
    };
    for (int row = 0; row < Side; ++row)
    {
        for (int column = 0; column < Side; ++column)
        {
            const DirectX::XMFLOAT3 left = positionAt(column - 1, row);
            const DirectX::XMFLOAT3 right = positionAt(column + 1, row);
            const DirectX::XMFLOAT3 back = positionAt(column, row - 1);
            const DirectX::XMFLOAT3 front = positionAt(column, row + 1);
            const double alongX[3] = { double(right.x) - left.x, double(right.y) - left.y, double(right.z) - left.z };
            const double alongZ[3] = { double(front.x) - back.x, double(front.y) - back.y, double(front.z) - back.z };
            double normal[3] =
            {
                alongZ[1] * alongX[2] - alongZ[2] * alongX[1],
                alongZ[2] * alongX[0] - alongZ[0] * alongX[2],
                alongZ[0] * alongX[1] - alongZ[1] * alongX[0]
            };
            double length = std::sqrt(normal[0] * normal[0] + normal[1] * normal[1] + normal[2] * normal[2]);
            if (length == 0.0)
            {
                length = 1.0;
            }
            mesh.vertices[static_cast<std::size_t>(row) * Side + column].normal = DirectX::XMFLOAT3(
                static_cast<float>(normal[0] / length),
                static_cast<float>(normal[1] / length),
                static_cast<float>(normal[2] / length));
        }
    }

    mesh.indices.reserve(static_cast<std::size_t>(Cells) * Cells * 6);
    for (int row = 0; row < Cells; ++row)
    {
        for (int column = 0; column < Cells; ++column)
        {
            const std::uint32_t corner = static_cast<std::uint32_t>(row * Side + column);
            const std::uint32_t right = corner + 1;
            const std::uint32_t front = corner + Side;
            const std::uint32_t frontRight = front + 1;
            mesh.indices.insert(mesh.indices.end(), { corner, front, right, right, front, frontRight });
        }
    }
    return mesh;
}

MeadowMesh MeadowTerrain::CreateDistantRing()
{
    constexpr double InnerRadius = 100.0;
    constexpr double OuterRadius = 2600.0;
    constexpr int Rings = 90;
    constexpr int Segments = 192;
    constexpr int Side = Segments + 1;

    MeadowMesh mesh;
    mesh.vertices.resize(static_cast<std::size_t>(Rings) * Side);
    for (int ring = 0; ring < Rings; ++ring)
    {
        // 멀수록 고리 사이를 넓혀, 화면에서는 비슷한 간격으로 보이게 합니다.
        const double amount = static_cast<double>(ring) / (Rings - 1);
        const double radius = InnerRadius * std::pow(OuterRadius / InnerRadius, amount);
        for (int segment = 0; segment < Side; ++segment)
        {
            const double angle = static_cast<double>(segment) / Segments * Pi * 2.0;
            const double x = std::cos(angle) * radius;
            const double z = std::sin(angle) * radius;
            MeadowVertex& vertex = mesh.vertices[static_cast<std::size_t>(ring) * Side + segment];
            vertex.position = DirectX::XMFLOAT3(
                static_cast<float>(x),
                static_cast<float>(GetHeight(x, z)),
                static_cast<float>(z));
            vertex.kind = DirectX::XMFLOAT4(0.0f, 0.0f, 0.0f, 0.0f);
        }
    }

    for (MeadowVertex& vertex : mesh.vertices)
    {
        // 먼 곳일수록 넓은 간격으로 높이 차이를 재어 노멀이 거칠게 흔들리지 않게 합니다.
        const double x = vertex.position.x;
        const double z = vertex.position.z;
        const double step = 1.5 + std::hypot(x, z) * 0.01;
        const double slopeX = GetHeight(x + step, z) - GetHeight(x - step, z);
        const double slopeZ = GetHeight(x, z + step) - GetHeight(x, z - step);
        const double length = std::sqrt(slopeX * slopeX + 4.0 * step * step + slopeZ * slopeZ);
        vertex.normal = DirectX::XMFLOAT3(
            static_cast<float>(-slopeX / length),
            static_cast<float>(2.0 * step / length),
            static_cast<float>(-slopeZ / length));
    }

    mesh.indices.reserve(static_cast<std::size_t>(Rings - 1) * Segments * 6);
    for (int ring = 0; ring + 1 < Rings; ++ring)
    {
        for (int segment = 0; segment < Segments; ++segment)
        {
            const std::uint32_t corner = static_cast<std::uint32_t>(ring * Side + segment);
            const std::uint32_t next = corner + 1;
            const std::uint32_t outer = corner + Side;
            const std::uint32_t outerNext = outer + 1;
            mesh.indices.insert(mesh.indices.end(), { corner, next, outer, next, outerNext, outer });
        }
    }
    return mesh;
}
