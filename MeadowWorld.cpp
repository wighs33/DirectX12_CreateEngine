#include "MeadowWorld.h"

#include "MeadowLayout.h"
#include "MeadowRandom.h"
#include "MeadowTerrain.h"

#include <chrono>
#include <cmath>

float MeadowWorld::Generate()
{
    const auto start = std::chrono::steady_clock::now();

    MeadowTerrain::CreateMaps(heightMap, kindMap);
    colorMap = MeadowTerrain::CreateColorMap();
    ground = MeadowTerrain::CreateGround();
    distantRing = MeadowTerrain::CreateDistantRing();

    // 나무마다 순번을 씨앗으로 씁니다. 넓은 잎 나무는 1부터, 소나무는 101부터입니다.
    MeadowMeshBuilder trunkBuilder;
    MeadowMeshBuilder rockBuilder;
    MeadowLeafList leafList;
    std::uint32_t index = 1;
    for (const MeadowLayout::TreeSpot& tree : MeadowLayout::GetBroadleafTrees())
    {
        MeadowPlants::AddBroadleafTree(tree.x, tree.z, tree.scale, index++, trunkBuilder, leafList);
    }
    index = 101;
    for (const MeadowLayout::TreeSpot& pine : MeadowLayout::GetPines())
    {
        MeadowPlants::AddPine(pine.x, pine.z, pine.scale, index++, trunkBuilder, leafList);
    }
    MeadowPlants::AddDistantForest(leafList, 1700);
    steppingStones.clear();
    MeadowPlants::AddRocks(rockBuilder, steppingStones);
    trunks = trunkBuilder.GetMesh();
    rocks = rockBuilder.GetMesh();

    leaves = leafList.Build(7u);
    softLeafCount = leafList.GetSoftCount();
    const std::uint32_t thinLeafCount = static_cast<std::uint32_t>(leaves.size()) - softLeafCount;
    drawnLeafCount = softLeafCount +
        static_cast<std::uint32_t>(std::floor(thinLeafCount * LeafShare));

    bricks.clear();
    flagPole = MeadowBuildings::AddTower(bricks);
    MeadowBuildings::AddCottage(bricks);

    nearGrass = CreateTufts(NearGrassCount, 11u);
    farGrass = CreateTufts(FarGrassCount, 12u);
    flowers = CreateTufts(FlowerCount, 31u);

    const auto end = std::chrono::steady_clock::now();
    return std::chrono::duration<float, std::milli>(end - start).count();
}

std::vector<MeadowTuftInstance> MeadowWorld::CreateTufts(std::uint32_t count, std::uint32_t seed)
{
    MeadowRandom random(seed);
    std::vector<MeadowTuftInstance> tufts(count);
    for (MeadowTuftInstance& tuft : tufts)
    {
        const float x = static_cast<float>(random.Next());
        const float y = static_cast<float>(random.Next());
        const float z = static_cast<float>(random.Next());
        const float w = static_cast<float>(random.Next());
        tuft.offsetAndChance = DirectX::XMFLOAT4(x, y, z, w);
    }
    return tufts;
}
