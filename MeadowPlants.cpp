#include "MeadowPlants.h"

#include "MeadowLayout.h"
#include "MeadowNoise.h"
#include "MeadowRandom.h"
#include "MeadowTerrain.h"

#include <algorithm>
#include <cmath>

namespace
{
    constexpr double Pi = 3.14159265358979323846;
    using Point3 = MeadowShapes::Point3;

    Point3 Normalize(double x, double y, double z)
    {
        double length = std::sqrt(x * x + y * y + z * z);
        if (length == 0.0)
        {
            length = 1.0;
        }
        return { x / length, y / length, z / length };
    }

    // 공 위에 고르게 흩어진 방향 하나입니다.
    Point3 RandomDirection(MeadowRandom& random)
    {
        const double height = random.Next() * 2.0 - 1.0;
        const double angle = random.Next() * Pi * 2.0;
        const double across = std::sqrt(1.0 - height * height);
        return { std::cos(angle) * across, height, std::sin(angle) * across };
    }

    // JavaScript의 Math.round와 같이 .5는 위로 올립니다.
    int RoundHalfUp(double value)
    {
        return static_cast<int>(std::floor(value + 0.5));
    }

    const std::array<std::array<double, 3>, 5>& GetLeafColors()
    {
        static const std::array<std::array<double, 3>, 5> colors =
        { {
            { 0.28, 0.47, 0.15 }, { 0.37, 0.56, 0.17 }, { 0.42, 0.53, 0.19 },
            { 0.31, 0.51, 0.22 }, { 0.47, 0.58, 0.2 }
        } };
        return colors;
    }

    // 바위 하나를 땅에 반쯤 묻어 놓습니다. 큰 바위는 더 잘게 쪼갭니다.
    void AddBoulder(
        MeadowMeshBuilder& rocks,
        MeadowRandom& random,
        double x,
        double z,
        double size,
        double seed,
        double moss)
    {
        MeadowRockDescription rock;
        rock.x = x;
        rock.y = MeadowTerrain::GetHeight(x, z) - size * 0.25;
        rock.z = z;
        rock.sizeX = size * (1.0 + MeadowNoise::Perlin(seed, 1.0) * 0.3);
        rock.sizeY = size * 0.72;
        rock.sizeZ = size * (1.0 + MeadowNoise::Perlin(1.0, seed) * 0.3);
        rock.amount = 0.22;
        rock.grain = 1.3;
        rock.seed = seed;
        rock.yaw = seed;
        rock.detail = size > 1.0 ? 3 : 2;
        rock.flatBelow = -size * 0.3;
        const MeadowShape shape = MeadowShapes::CreateRock(rock);
        // 종류 값은 바위(1), 무늬 칸의 크기, 씨앗, 이끼의 양입니다.
        const double cellSize = 1.6 + random.Next() * 0.8;
        const double kindSeed = random.Next();
        rocks.Add(shape, { 1.0, cellSize, kindSeed, moss });
    }
}

void MeadowLeafList::Add(const Leaf& leaf)
{
    (leaf.kind == 2 ? soft_ : leaves_).push_back(leaf);
}

std::vector<MeadowLeafInstance> MeadowLeafList::Build(std::uint32_t seed) const
{
    std::vector<Leaf> shuffled = leaves_;
    MeadowRandom random(seed);
    for (std::size_t index = shuffled.size(); index > 1; --index)
    {
        const std::size_t last = index - 1;
        const std::size_t other = static_cast<std::size_t>(std::floor(random.Next() * index));
        std::swap(shuffled[last], shuffled[other]);
    }

    std::vector<MeadowLeafInstance> instances;
    instances.reserve(soft_.size() + shuffled.size());
    auto append = [&instances](const Leaf& leaf)
    {
        MeadowLeafInstance instance{};
        instance.positionSize = DirectX::XMFLOAT4(
            static_cast<float>(leaf.x), static_cast<float>(leaf.y),
            static_cast<float>(leaf.z), static_cast<float>(leaf.size));
        instance.directionInner = DirectX::XMFLOAT4(
            static_cast<float>(leaf.directionX), static_cast<float>(leaf.directionY),
            static_cast<float>(leaf.directionZ), static_cast<float>(leaf.inner));
        instance.kindSeedToneSway = DirectX::XMFLOAT4(
            static_cast<float>(leaf.kind), static_cast<float>(leaf.seed),
            static_cast<float>(leaf.tone), static_cast<float>(leaf.sway));
        instance.color = DirectX::XMFLOAT4(
            static_cast<float>(leaf.color[0]), static_cast<float>(leaf.color[1]),
            static_cast<float>(leaf.color[2]), 0.0f);
        instances.push_back(instance);
    };
    for (const Leaf& leaf : soft_)
    {
        append(leaf);
    }
    for (const Leaf& leaf : shuffled)
    {
        append(leaf);
    }
    return instances;
}

std::uint32_t MeadowLeafList::GetSoftCount() const
{
    return static_cast<std::uint32_t>(soft_.size());
}

void MeadowPlants::AddBroadleafTree(
    double x,
    double z,
    double scale,
    std::uint32_t index,
    MeadowMeshBuilder& trunks,
    MeadowLeafList& leaves)
{
    MeadowRandom random(index * 9973u + 17u);
    const double ground = MeadowTerrain::GetHeight(x, z);
    const double trunkHeight = (5.2 + 1.6 * random.Next()) * scale;
    const double leanX = (random.Next() - 0.5) * 0.7 * scale;
    const double leanZ = (random.Next() - 0.5) * 0.7 * scale;

    // 줄기는 살짝 휘며 올라가고, 뿌리 쪽은 넓게 퍼집니다.
    constexpr int TrunkPoints = 7;
    std::vector<Point3> trunkPath;
    std::vector<double> trunkRadii;
    for (int point = 0; point <= TrunkPoints; ++point)
    {
        const double amount = static_cast<double>(point) / TrunkPoints;
        const double curve = std::sin(amount * Pi) * 0.25;
        trunkPath.push_back({
            x + leanX * amount + curve * leanZ,
            ground - 0.4 + amount * trunkHeight * 0.78,
            z + leanZ * amount - curve * leanX });
        trunkRadii.push_back(
            (0.36 - 0.2 * amount) * scale + (amount < 0.15 ? (0.15 - amount) * 1.6 * scale : 0.0));
    }
    const MeadowShape trunk = MeadowShapes::CreateTube(trunkPath, trunkRadii, 9, index);
    trunks.Add(trunk, { 0.0, 2.2, random.Next(), 0.0 });

    struct Crown
    {
        Point3 center;
        double radius;
    };
    std::vector<Crown> crowns;
    const Point3& top = trunkPath[TrunkPoints];
    crowns.push_back({ { top[0], top[1] + 1.1 * scale, top[2] }, (2.1 + 0.4 * random.Next()) * scale });

    // 가지마다 끝에 잎 덩어리를 하나씩 답니다.
    const int branchCount = 4 + static_cast<int>(std::floor(random.Next() * 2.0));
    for (int branch = 0; branch < branchCount; ++branch)
    {
        const double heading = static_cast<double>(branch) / branchCount * Pi * 2.0 + random.Next() * 0.8;
        const double rise = 0.55 + random.Next() * 0.45;
        const double length = (1.7 + random.Next() * 1.1) * scale;
        const Point3 start = trunkPath[3 + static_cast<int>(std::floor(random.Next() * 3.0))];
        const Point3 direction = Normalize(
            std::cos(heading) * std::cos(rise),
            std::sin(rise),
            std::sin(heading) * std::cos(rise));
        const Point3 middle =
        {
            start[0] + direction[0] * length * 0.5,
            start[1] + direction[1] * length * 0.5 + 0.1,
            start[2] + direction[2] * length * 0.5
        };
        const Point3 end =
        {
            start[0] + direction[0] * length,
            start[1] + direction[1] * length,
            start[2] + direction[2] * length
        };
        const MeadowShape limb = MeadowShapes::CreateTube(
            { start, middle, end },
            { 0.15 * scale, 0.1 * scale, 0.05 * scale },
            6,
            static_cast<double>(index + branch));
        trunks.Add(limb, { 0.0, 2.6, random.Next(), 0.0 });
        crowns.push_back({
            { end[0] + direction[0] * 0.5, end[1] + 0.5 * scale, end[2] + direction[2] * 0.5 },
            (1.55 + 0.5 * random.Next()) * scale });
    }

    Point3 crownCenter{ 0.0, 0.0, 0.0 };
    for (const Crown& crown : crowns)
    {
        crownCenter[0] += crown.center[0];
        crownCenter[1] += crown.center[1];
        crownCenter[2] += crown.center[2];
    }
    for (double& value : crownCenter)
    {
        value /= static_cast<double>(crowns.size());
    }

    const std::array<double, 3> color =
        GetLeafColors()[static_cast<std::size_t>(std::floor(random.Next() * GetLeafColors().size()))];
    const double crownTop = crownCenter[1] + 2.5 * scale;
    for (const Crown& crown : crowns)
    {
        const double radius = crown.radius;
        // 속을 채우는 큰 덩어리 여섯 개입니다. 잎 사이로 하늘이 숭숭 보이지 않게 합니다.
        for (int blob = 0; blob < 6; ++blob)
        {
            const Point3 direction = RandomDirection(random);
            const Point3 position =
            {
                crown.center[0] + direction[0] * radius * 0.35,
                crown.center[1] + direction[1] * radius * 0.3,
                crown.center[2] + direction[2] * radius * 0.35
            };
            const Point3 outward = Normalize(
                position[0] - crownCenter[0],
                position[1] - crownCenter[1] + 0.5,
                position[2] - crownCenter[2]);
            MeadowLeafList::Leaf leaf{};
            leaf.x = position[0];
            leaf.y = position[1];
            leaf.z = position[2];
            leaf.size = radius * 0.8;
            leaf.directionX = outward[0];
            leaf.directionY = outward[1];
            leaf.directionZ = outward[2];
            leaf.inner = 0.3;
            leaf.kind = 2;
            leaf.seed = random.Next();
            leaf.tone = -0.4;
            leaf.sway = 0.25;
            leaf.color = color;
            leaves.Add(leaf);
        }

        // 잎은 겉에 많이 모이고(거듭제곱 0.35), 아래쪽은 조금 납작합니다.
        const int leafCount = RoundHalfUp(520.0 * radius * radius / 4.0);
        for (int leafIndex = 0; leafIndex < leafCount; ++leafIndex)
        {
            const Point3 direction = RandomDirection(random);
            const double depth = std::pow(random.Next(), 0.35);
            const double flatten = direction[1] < 0.0 ? 0.72 : 1.0;
            const Point3 position =
            {
                crown.center[0] + direction[0] * radius * depth,
                crown.center[1] + direction[1] * radius * depth * flatten,
                crown.center[2] + direction[2] * radius * depth
            };
            const Point3 fromCenter = Normalize(
                position[0] - crownCenter[0],
                position[1] - crownCenter[1],
                position[2] - crownCenter[2]);
            const Point3 outward = Normalize(
                direction[0] * 0.55 + fromCenter[0] * 0.45,
                direction[1] * 0.55 + fromCenter[1] * 0.45 + 0.18,
                direction[2] * 0.55 + fromCenter[2] * 0.45);
            const double heightInCrown =
                (std::min)(1.0, (std::max)(0.0, (position[1] - ground) / (crownTop - ground)));
            MeadowLeafList::Leaf leaf{};
            leaf.x = position[0];
            leaf.y = position[1];
            leaf.z = position[2];
            leaf.size = (0.42 + 0.2 * random.Next()) * std::sqrt(scale);
            leaf.directionX = outward[0];
            leaf.directionY = outward[1];
            leaf.directionZ = outward[2];
            leaf.inner = depth;
            leaf.kind = 0;
            leaf.seed = random.Next();
            leaf.tone = (random.Next() * 2.0 - 1.0) * 0.55 + (heightInCrown - 0.5) * 0.4;
            leaf.sway = 0.35 + 0.65 * heightInCrown;
            leaf.color = color;
            leaves.Add(leaf);
        }
    }
}

void MeadowPlants::AddPine(
    double x,
    double z,
    double scale,
    std::uint32_t index,
    MeadowMeshBuilder& trunks,
    MeadowLeafList& leaves)
{
    MeadowRandom random(index * 7919u + 5u);
    const double ground = MeadowTerrain::GetHeight(x, z);
    const double treeHeight = (10.0 + 3.0 * random.Next()) * scale;

    std::vector<Point3> trunkPath;
    std::vector<double> trunkRadii;
    for (int point = 0; point <= 6; ++point)
    {
        const double amount = point / 6.0;
        const double offsetX = (random.Next() - 0.5) * 0.08;
        const double offsetZ = (random.Next() - 0.5) * 0.08;
        trunkPath.push_back({ x + offsetX, ground - 0.4 + amount * treeHeight, z + offsetZ });
        trunkRadii.push_back((0.34 - 0.29 * amount) * scale + (amount < 0.1 ? 0.2 * scale : 0.0));
    }
    const MeadowShape trunk = MeadowShapes::CreateTube(trunkPath, trunkRadii, 8, index);
    trunks.Add(trunk, { 0.0, 2.0, random.Next(), 0.0 });

    const double colorRed = 0.13 + random.Next() * 0.04;
    const double colorGreen = 0.27 + random.Next() * 0.05;
    const double colorBlue = 0.2 + random.Next() * 0.04;
    const std::array<double, 3> color{ colorRed, colorGreen, colorBlue };

    // 아래 가지가 가장 넓고 위로 갈수록 좁아지는 원뿔 모양으로 솔잎 다발을 겹겹이 둡니다.
    for (double height = 2.0 * scale; height < treeHeight; height += 0.5 * scale)
    {
        const double amount = height / treeHeight;
        const double reach = std::pow(1.0 - amount, 0.85) * 3.1 * scale + 0.35;
        const int needleCount = RoundHalfUp(34.0 * reach * reach / 3.0 + 6.0);

        MeadowLeafList::Leaf core{};
        core.x = x;
        core.y = ground + height;
        core.z = z;
        core.size = reach * 0.9;
        core.directionX = 0.0;
        core.directionY = 1.0;
        core.directionZ = 0.0;
        core.inner = 0.25;
        core.kind = 2;
        core.seed = random.Next();
        core.tone = -0.5;
        core.sway = 0.1;
        core.color = color;
        leaves.Add(core);

        for (int needle = 0; needle < needleCount; ++needle)
        {
            const double angle = random.Next() * Pi * 2.0;
            const double distance = std::sqrt(random.Next()) * reach;
            const double drop = (random.Next() - 0.5) * 0.35;
            const Point3 outward = Normalize(
                std::cos(angle) * distance / reach,
                0.75,
                std::sin(angle) * distance / reach);
            MeadowLeafList::Leaf leaf{};
            leaf.x = x + std::cos(angle) * distance;
            leaf.y = ground + height - distance * 0.28 + drop;
            leaf.z = z + std::sin(angle) * distance;
            leaf.size = (0.55 + 0.25 * random.Next()) * std::sqrt(scale);
            leaf.directionX = outward[0];
            leaf.directionY = outward[1];
            leaf.directionZ = outward[2];
            leaf.inner = (std::min)(1.0, distance / reach + 0.15);
            leaf.kind = 1;
            leaf.seed = random.Next();
            leaf.tone = (random.Next() * 2.0 - 1.0) * 0.5 + (amount - 0.5) * 0.3;
            leaf.sway = 0.15 + 0.4 * amount;
            leaf.color = color;
            leaves.Add(leaf);
        }
    }
}

void MeadowPlants::AddDistantForest(MeadowLeafList& leaves, int count)
{
    MeadowRandom random(424242u);
    int placed = 0;
    int tries = 0;
    while (placed < count && tries < count * 14)
    {
        ++tries;
        const double angle = random.Next() * Pi * 2.0;
        const double distance = 114.0 + std::pow(random.Next(), 1.7) * 760.0;
        const double x = std::cos(angle) * distance;
        const double z = std::sin(angle) * distance;
        // 줄무늬 노이즈로 숲과 빈 들판을 나눕니다. 초원 가까이는 숲을 성기게 둡니다.
        if (std::sin(x * 0.021 + std::cos(z * 0.017) * 2.3) + std::sin(z * 0.025 - x * 0.006) <
            -0.35 + (distance < 160.0 ? 0.5 : 0.0))
        {
            continue;
        }
        const double ground = MeadowTerrain::GetHeight(x, z);
        if (ground < 1.0)
        {
            continue;
        }

        const double size = 2.0 + distance * 0.007 + random.Next() * 1.6;
        const double shade = 0.8 + random.Next() * 0.35;
        const bool isPine = random.Next() < 0.25;
        const std::array<double, 3> color = isPine
            ? std::array<double, 3>{ 0.15 * shade, 0.29 * shade, 0.2 * shade }
            : std::array<double, 3>{ 0.27 * shade, 0.44 * shade, 0.18 * shade };
        const double centerY = ground + size * (isPine ? 1.6 : 1.25);
        const int blobCount = distance < 220.0 ? 8 : 4;
        for (int blob = 0; blob < blobCount; ++blob)
        {
            const Point3 direction = RandomDirection(random);
            const Point3 outward = Normalize(direction[0], direction[1] * 0.6 + 0.45, direction[2]);
            MeadowLeafList::Leaf leaf{};
            leaf.x = x + direction[0] * size * 0.5;
            leaf.y = centerY + direction[1] * size * (isPine ? 0.9 : 0.45);
            leaf.z = z + direction[2] * size * 0.5;
            leaf.size = size * (0.72 + 0.2 * random.Next());
            leaf.directionX = outward[0];
            leaf.directionY = outward[1];
            leaf.directionZ = outward[2];
            leaf.inner = 0.55 + 0.45 * (std::max)(0.0, direction[1] * 0.5 + 0.5);
            leaf.kind = 2;
            leaf.seed = random.Next();
            leaf.tone = (random.Next() * 2.0 - 1.0) * 0.3;
            leaf.sway = 0.0;
            leaf.color = color;
            leaves.Add(leaf);
        }
        ++placed;
    }
}

void MeadowPlants::AddRocks(
    MeadowMeshBuilder& rocks,
    std::vector<MeadowRockDescription>& steppingStones)
{
    MeadowRandom random(99u);

    // 강과 연못 물길을 따라 9~18m마다 양쪽 물가에 바위를 둡니다.
    std::vector<MeadowNoise::Point2> banks = MeadowLayout::GetRiver();
    const std::vector<MeadowNoise::Point2>& outflow = MeadowLayout::GetOutflow();
    banks.insert(banks.end(), outflow.begin(), outflow.end());
    const MeadowLayout::Circle& ford = MeadowLayout::Ford;
    for (std::size_t point = 0; point + 1 < banks.size(); ++point)
    {
        const double startX = banks[point][0];
        const double startZ = banks[point][1];
        const double endX = banks[point + 1][0];
        const double endZ = banks[point + 1][1];
        const double length = std::hypot(endX - startX, endZ - startZ);
        for (double along = 0.0; along < length; along += 9.0 + random.Next() * 9.0)
        {
            const double amount = along / length;
            const double side = random.Next() < 0.5 ? -1.0 : 1.0;
            const double acrossX = -(endZ - startZ) / length;
            const double acrossZ = (endX - startX) / length;
            const double away = 2.8 + random.Next() * 3.5;
            const double x = startX + (endX - startX) * amount + acrossX * away * side;
            const double z = startZ + (endZ - startZ) * amount + acrossZ * away * side;
            if (std::abs(x) > 125.0 || std::abs(z) > 125.0 || std::hypot(x - ford.x, z - ford.z) < 6.0)
            {
                continue;
            }
            const double size = 0.5 + random.Next() * 0.9;
            const double seed = random.Next() * 99.0;
            AddBoulder(rocks, random, x, z, size, seed, 0.35);
            if (random.Next() < 0.5)
            {
                const double smallX = x + (random.Next() - 0.5) * 2.2;
                const double smallZ = z + (random.Next() - 0.5) * 2.2;
                const double smallSize = size * (0.35 + random.Next() * 0.3);
                const double smallSeed = random.Next() * 99.0;
                AddBoulder(rocks, random, smallX, smallZ, smallSize, smallSeed, 0.2);
            }
        }
    }

    const MeadowLayout::Circle& pond = MeadowLayout::Pond;
    for (int stone = 0; stone < 9; ++stone)
    {
        const double angle = random.Next() * Pi * 2.0;
        const double distance = pond.radius + 1.5 + random.Next() * 4.0;
        const double size = 0.5 + random.Next() * 0.8;
        const double seed = random.Next() * 99.0;
        AddBoulder(
            rocks, random,
            pond.x + std::cos(angle) * distance,
            pond.z + std::sin(angle) * distance,
            size, seed, 0.4);
    }

    // 길과 건물을 피해 초원에 흩어진 바위입니다. 다섯에 하나는 큰 바위입니다.
    const MeadowLayout::Tower& tower = MeadowLayout::WatchTower;
    const MeadowLayout::Cottage& cabin = MeadowLayout::Cabin;
    for (int stone = 0; stone < 40; ++stone)
    {
        const double x = (random.Next() * 2.0 - 1.0) * 110.0;
        const double z = (random.Next() * 2.0 - 1.0) * 110.0;
        double toPath = 1e9;
        for (const std::vector<MeadowNoise::Point2>& path : MeadowLayout::GetPaths())
        {
            toPath = (std::min)(toPath, MeadowNoise::DistanceToPath(x, z, path));
        }
        if (toPath < 3.0 ||
            std::hypot(x - tower.x, z - tower.z) < 12.0 ||
            std::hypot(x - cabin.x, z - cabin.z) < 10.0 ||
            MeadowTerrain::GetHeight(x, z) < 0.4)
        {
            continue;
        }
        const bool isLarge = random.Next() < 0.2;
        const double size = isLarge ? 1.2 + random.Next() * 1.2 : 0.35 + random.Next() * 0.5;
        const double seed = random.Next() * 99.0;
        AddBoulder(rocks, random, x, z, size, seed, 0.6);
    }

    // 여울을 건너는 징검다리 여섯 개입니다.
    for (int stone = 0; stone < 6; ++stone)
    {
        const double amount = stone / 5.0;
        const double x = ford.x - 2.2 + amount * 2.6 + (random.Next() - 0.5) * 0.3;
        const double z = ford.z + 3.2 - amount * 6.0 + (random.Next() - 0.5) * 0.3;
        const double ground = (std::max)(MeadowTerrain::GetHeight(x, z), -0.35);
        MeadowRockDescription rock;
        rock.x = x;
        rock.y = ground + 0.12;
        rock.z = z;
        rock.sizeX = 0.55 + random.Next() * 0.15;
        rock.sizeY = 0.22;
        rock.sizeZ = 0.5 + random.Next() * 0.15;
        rock.amount = 0.15;
        rock.seed = random.Next() * 50.0;
        rock.yaw = random.Next() * 3.0;
        steppingStones.push_back(rock);
        const MeadowShape shape = MeadowShapes::CreateRock(rock);
        const double cellSize = 1.6 + random.Next() * 0.8;
        const double kindSeed = random.Next();
        rocks.Add(shape, { 1.0, cellSize, kindSeed, 0.1 });
    }

    // 돌 언덕: 열세 자리 중 두 자리를 비운 선돌의 원과, 세 개마다 얹은 덮개돌입니다.
    const MeadowLayout::Hill& hill = MeadowLayout::StoneHill;
    const double hillGround = MeadowTerrain::GetHeight(hill.x, hill.z);
    struct Standing
    {
        double x;
        double z;
        double height;
        double ground;
    };
    std::vector<Standing> standing;
    constexpr int CircleSlots = 13;
    for (int slot = 0; slot < CircleSlots; ++slot)
    {
        if (slot == 4 || slot == 9)
        {
            continue;
        }
        const double angle = static_cast<double>(slot) / CircleSlots * Pi * 2.0 + 0.2;
        const double x = hill.x + std::cos(angle) * hill.radius;
        const double z = hill.z + std::sin(angle) * hill.radius;
        const double height = 2.6 + random.Next() * 1.0;
        const double ground = MeadowTerrain::GetHeight(x, z);
        MeadowRockDescription rock;
        rock.x = x;
        rock.y = ground + height * 0.45;
        rock.z = z;
        rock.sizeX = 0.85;
        rock.sizeY = height * 0.55;
        rock.sizeZ = 0.5;
        rock.amount = 0.12;
        rock.grain = 1.1;
        rock.seed = slot * 3.7;
        rock.yaw = -angle + Pi / 2.0;
        rock.detail = 3;
        rock.flatBelow = -height * 0.48;
        const MeadowShape shape = MeadowShapes::CreateRock(rock);
        rocks.Add(shape, { 1.0, 1.3, random.Next(), 0.55 });
        standing.push_back({ x, z, height, ground });
    }
    for (std::size_t slot = 0; slot + 1 < standing.size(); ++slot)
    {
        if (slot % 3 != 0)
        {
            continue;
        }
        const Standing& first = standing[slot];
        const Standing& second = standing[slot + 1];
        const double top = (std::min)(first.ground + first.height, second.ground + second.height) - 0.05;
        MeadowRockDescription rock;
        rock.x = (first.x + second.x) / 2.0;
        rock.y = top + 0.3;
        rock.z = (first.z + second.z) / 2.0;
        rock.sizeX = std::hypot(first.x - second.x, first.z - second.z) * 0.62;
        rock.sizeY = 0.38;
        rock.sizeZ = 0.55;
        rock.amount = 0.1;
        rock.grain = 1.2;
        rock.seed = slot * 9.1;
        rock.yaw = std::atan2(-(second.z - first.z), second.x - first.x);
        rock.detail = 3;
        const MeadowShape shape = MeadowShapes::CreateRock(rock);
        rocks.Add(shape, { 1.0, 1.3, random.Next(), 0.5 });
    }

    MeadowRockDescription altar;
    altar.x = hill.x + 0.5;
    altar.y = hillGround + 0.25;
    altar.z = hill.z - 0.3;
    altar.sizeX = 1.8;
    altar.sizeY = 0.4;
    altar.sizeZ = 1.0;
    altar.amount = 0.12;
    altar.seed = 3.0;
    altar.yaw = 0.4;
    altar.detail = 3;
    rocks.Add(MeadowShapes::CreateRock(altar), { 1.0, 1.2, 0.3, 0.6 });
}
