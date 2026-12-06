#include "MeadowNoise.h"

#include "MeadowRandom.h"

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <numeric>

namespace
{
    // 0~255를 한 번 섞은 표를 두 번 이어 붙입니다. 이웃 칸을 찾을 때 255를 넘어가도 표 안에 있습니다.
    std::array<std::uint8_t, 512> CreatePermutation()
    {
        std::array<int, 256> order{};
        std::iota(order.begin(), order.end(), 0);
        MeadowRandom random(20261203u);
        for (int index = 255; index > 0; --index)
        {
            const int other = static_cast<int>(std::floor(random.Next() * (index + 1)));
            std::swap(order[index], order[other]);
        }

        std::array<std::uint8_t, 512> table{};
        for (int index = 0; index < 512; ++index)
        {
            table[index] = static_cast<std::uint8_t>(order[index & 255]);
        }
        return table;
    }

    const std::array<std::uint8_t, 512>& GetPermutation()
    {
        static const std::array<std::uint8_t, 512> table = CreatePermutation();
        return table;
    }

    double Fade(double value)
    {
        return value * value * value * (value * (value * 6.0 - 15.0) + 10.0);
    }

    // 격자점마다 정해진 여덟 방향 중 하나와 거리 벡터를 곱합니다.
    double Gradient(int hash, double x, double z)
    {
        switch (hash & 7)
        {
        case 0: return x + z;
        case 1: return -x + z;
        case 2: return x - z;
        case 3: return -x - z;
        case 4: return x;
        case 5: return -x;
        case 6: return z;
        default: return -z;
        }
    }
}

double MeadowNoise::Perlin(double x, double z)
{
    const std::array<std::uint8_t, 512>& table = GetPermutation();
    const double cellX = std::floor(x);
    const double cellZ = std::floor(z);
    // 음수 칸도 2의 보수로 잘라 JavaScript의 & 255와 같은 칸이 됩니다.
    const int indexX = static_cast<int>(static_cast<long long>(cellX) & 255);
    const int indexZ = static_cast<int>(static_cast<long long>(cellZ) & 255);
    x -= cellX;
    z -= cellZ;

    const double fadeX = Fade(x);
    const double fadeZ = Fade(z);
    const int corner = table[indexX] + indexZ;
    const int nextCorner = table[indexX + 1] + indexZ;
    return Lerp(
        Lerp(Gradient(table[corner], x, z), Gradient(table[nextCorner], x - 1.0, z), fadeX),
        Lerp(Gradient(table[corner + 1], x, z - 1.0), Gradient(table[nextCorner + 1], x - 1.0, z - 1.0), fadeX),
        fadeZ) * 0.9;
}

double MeadowNoise::Fractal(double x, double z, int octaves)
{
    double sum = 0.0;
    double weight = 0.5;
    double scale = 1.0;
    double totalWeight = 0.0;
    for (int octave = 0; octave < octaves; ++octave)
    {
        sum += weight * Perlin(x * scale, z * scale);
        totalWeight += weight;
        weight *= 0.5;
        scale *= 2.03;
    }
    return sum / totalWeight;
}

double MeadowNoise::Clamp(double value, double low, double high)
{
    return (std::min)(high, (std::max)(low, value));
}

double MeadowNoise::Lerp(double from, double to, double amount)
{
    return from + (to - from) * amount;
}

double MeadowNoise::SmoothStep(double edge0, double edge1, double value)
{
    const double amount = Clamp((value - edge0) / (edge1 - edge0), 0.0, 1.0);
    return amount * amount * (3.0 - 2.0 * amount);
}

double MeadowNoise::Bump(double x, double z, double radius)
{
    return std::exp(-(x * x + z * z) / (radius * radius));
}

double MeadowNoise::DistanceToPath(double x, double z, const std::vector<Point2>& path)
{
    double nearest = 1e9;
    for (std::size_t index = 0; index + 1 < path.size(); ++index)
    {
        const double startX = path[index][0];
        const double startZ = path[index][1];
        const double stepX = path[index + 1][0] - startX;
        const double stepZ = path[index + 1][1] - startZ;
        const double along = Clamp(
            ((x - startX) * stepX + (z - startZ) * stepZ) / (stepX * stepX + stepZ * stepZ),
            0.0,
            1.0);
        nearest = (std::min)(
            nearest,
            std::hypot(x - (startX + stepX * along), z - (startZ + stepZ * along)));
    }
    return nearest;
}
