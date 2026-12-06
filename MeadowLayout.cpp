#include "MeadowLayout.h"

const std::vector<MeadowNoise::Point2>& MeadowLayout::GetRiver()
{
    static const std::vector<MeadowNoise::Point2> river =
    {
        { -175.0, -70.0 }, { -130.0, -44.0 }, { -92.0, -26.0 }, { -58.0, -14.0 },
        { -28.0, -2.0 }, { -2.0, 4.0 }, { 20.0, 12.0 }, { 38.0, 19.0 }
    };
    return river;
}

const std::vector<MeadowNoise::Point2>& MeadowLayout::GetOutflow()
{
    static const std::vector<MeadowNoise::Point2> outflow =
    {
        { 62.0, 31.0 }, { 86.0, 46.0 }, { 118.0, 66.0 }, { 175.0, 98.0 }
    };
    return outflow;
}

const std::vector<std::vector<MeadowNoise::Point2>>& MeadowLayout::GetPaths()
{
    static const std::vector<std::vector<MeadowNoise::Point2>> paths =
    {
        {
            { 2.0, 92.0 }, { 3.0, 60.0 }, { 4.0, 32.0 }, { 6.0, 7.0 },
            { 10.0, -10.0 }, { 18.0, -20.0 }, { 22.0, -24.0 }
        },
        {
            { 9.0, -6.0 }, { -4.0, -18.0 }, { -18.0, -30.0 }, { -29.0, -37.0 }
        }
    };
    return paths;
}

const std::vector<MeadowLayout::FlatPad>& MeadowLayout::GetFlatPads()
{
    static const std::vector<FlatPad> pads =
    {
        { WatchTower.x, WatchTower.z, 8.5, 7.0 },
        { Cabin.x, Cabin.z, 7.5, 6.0 },
        Stage
    };
    return pads;
}

const std::vector<MeadowLayout::TreeSpot>& MeadowLayout::GetBroadleafTrees()
{
    static const std::vector<TreeSpot> trees =
    {
        { -21.0, 30.0, 1.0 }, { -16.5, 35.0, 0.8 }, { 41.0, 50.0, 1.15 }, { -50.0, 4.0, 1.05 },
        { -45.0, 9.5, 0.85 }, { 64.0, -8.0, 1.1 }, { -12.0, -62.0, 1.0 }, { -82.0, -12.0, 1.2 },
        { 30.0, 72.0, 0.9 }, { 35.0, 76.0, 0.75 }, { -38.0, 74.0, 1.05 }, { 88.0, -44.0, 1.1 },
        { -96.0, 32.0, 1.0 }, { 52.0, -54.0, 0.95 }, { 57.0, -58.0, 0.8 }, { -64.0, -64.0, 1.1 },
        { 74.0, 12.0, 0.85 }
    };
    return trees;
}

const std::vector<MeadowLayout::TreeSpot>& MeadowLayout::GetPines()
{
    static const std::vector<TreeSpot> pines =
    {
        { -108.0, -62.0, 1.0 }, { -99.0, -72.0, 1.15 }, { -114.0, -50.0, 0.85 }, { 116.0, -18.0, 1.1 },
        { 109.0, 8.0, 0.95 }, { -120.0, 40.0, 1.0 }, { -112.0, 50.0, 0.8 }, { 62.0, -108.0, 1.1 },
        { 70.0, -102.0, 0.9 }, { -40.0, -112.0, 1.05 }, { -30.0, -116.0, 0.85 }, { 98.0, 86.0, 1.0 },
        { -92.0, 98.0, 1.1 }, { -84.0, 104.0, 0.9 }, { 20.0, -120.0, 1.0 }, { 118.0, 60.0, 0.95 }
    };
    return pines;
}
