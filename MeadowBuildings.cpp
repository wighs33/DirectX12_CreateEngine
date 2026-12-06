#include "MeadowBuildings.h"

#include "MeadowLayout.h"
#include "MeadowRandom.h"
#include "MeadowTerrain.h"

#include <algorithm>
#include <cmath>

namespace
{
    // 이웃한 벽돌 사이의 줄눈 두께입니다.
    constexpr double Joint = 0.03;

    int RoundHalfUp(double value)
    {
        return static_cast<int>(std::floor(value + 0.5));
    }
}

std::array<double, 3> MeadowBuildings::Offset(
    const std::array<double, 3>& origin,
    double yaw,
    double side,
    double up,
    double forward)
{
    const double cosine = std::cos(yaw);
    const double sine = std::sin(yaw);
    return
    {
        origin[0] + cosine * side + sine * forward,
        origin[1] + up,
        origin[2] - sine * side + cosine * forward
    };
}

void MeadowBuildings::AddBox(
    std::vector<MeadowBrickInstance>& bricks,
    const std::array<double, 3>& position,
    double sizeX,
    double sizeY,
    double sizeZ,
    const std::array<double, 3>& color,
    float material,
    double yaw,
    double pitch,
    double roll)
{
    MeadowBrickInstance brick{};
    brick.position = DirectX::XMFLOAT3(
        static_cast<float>(position[0]),
        static_cast<float>(position[1]),
        static_cast<float>(position[2]));
    brick.rotation = DirectX::XMFLOAT3(
        static_cast<float>(yaw),
        static_cast<float>(pitch),
        static_cast<float>(roll));
    brick.size = DirectX::XMFLOAT3(
        static_cast<float>(sizeX),
        static_cast<float>(sizeY),
        static_cast<float>(sizeZ));
    brick.color = DirectX::XMFLOAT4(
        static_cast<float>(color[0]),
        static_cast<float>(color[1]),
        static_cast<float>(color[2]),
        material);
    bricks.push_back(brick);
}

void MeadowBuildings::AddCourse(
    std::vector<MeadowBrickInstance>& bricks,
    const Course& course,
    MeadowRandom& random)
{
    // 벽돌 길이를 shortest~longest에서 고르며 끝까지 나눕니다. 마지막이 너무 짧으면 앞 벽돌을 늘립니다.
    std::vector<std::pair<double, double>> pieces;
    double cursor = course.start;
    if (random.Next() >= 0.5)
    {
        // 원본도 이 값을 시작점과 견주어 버리므로 난수만 한 번 더 씁니다.
        random.Next();
    }
    while (cursor < course.end - 0.05)
    {
        double length = course.shortest + (course.longest - course.shortest) * random.Next();
        if (course.end - (cursor + length) < course.shortest * 0.6)
        {
            length = course.end - cursor;
        }
        pieces.push_back({ cursor, (std::min)(course.end, cursor + length) });
        cursor += length;
    }

    for (const std::pair<double, double>& piece : pieces)
    {
        // 문과 창 자리를 벽돌에서 잘라 냅니다.
        std::vector<std::pair<double, double>> parts{ piece };
        for (const std::pair<double, double>& opening : course.openings)
        {
            std::vector<std::pair<double, double>> remaining;
            for (const std::pair<double, double>& part : parts)
            {
                if (part.second <= opening.first || part.first >= opening.second)
                {
                    remaining.push_back(part);
                    continue;
                }
                if (part.first < opening.first)
                {
                    remaining.push_back({ part.first, opening.first });
                }
                if (part.second > opening.second)
                {
                    remaining.push_back({ opening.second, part.second });
                }
            }
            parts = std::move(remaining);
        }

        for (const std::pair<double, double>& part : parts)
        {
            if (part.second - part.first < 0.14)
            {
                continue;
            }
            const double middle = (part.first + part.second) / 2.0;
            const double length = part.second - part.first - Joint;
            const double jitter = (random.Next() - 0.5) * 0.03;
            const double brightness = 0.9 + random.Next() * 0.2;
            std::array<double, 3> color =
            {
                course.color[0] * brightness,
                course.color[1] * brightness,
                course.color[2] * brightness
            };
            // 열에 하나쯤은 이끼 낀 듯 어둡고 푸르게 합니다.
            if (random.Next() < 0.12)
            {
                color[0] *= 0.86;
                color[1] *= 0.9;
                color[2] *= 0.96;
            }
            if (course.alongX)
            {
                const std::array<double, 3> position = Offset(
                    course.origin, course.yaw, middle, course.y + course.height / 2.0, course.offset + jitter);
                const double yaw = course.yaw + (random.Next() - 0.5) * 0.02;
                AddBox(bricks, position, length, course.height - Joint, course.thickness, color, course.material, yaw);
            }
            else
            {
                const std::array<double, 3> position = Offset(
                    course.origin, course.yaw, course.offset + jitter, course.y + course.height / 2.0, middle);
                const double yaw = course.yaw + (random.Next() - 0.5) * 0.02;
                AddBox(bricks, position, course.thickness, course.height - Joint, length, color, course.material, yaw);
            }
        }
    }
}

DirectX::XMFLOAT3 MeadowBuildings::AddTower(std::vector<MeadowBrickInstance>& bricks)
{
    MeadowRandom random(1234u);
    const MeadowLayout::Tower& tower = MeadowLayout::WatchTower;
    const double half = tower.size / 2.0;
    const double wall = 0.9;
    const std::array<double, 3> origin{ tower.x, MeadowTerrain::GetHeight(tower.x, tower.z) - 0.35, tower.z };
    const std::array<double, 3> stone{ 0.74, 0.69, 0.6 };
    // 두 높이에 좁은 창을 냅니다. 앞쪽 벽 아래에는 문이 있습니다.
    const std::pair<double, double> windowRows[2] = { { 5.2, 6.6 }, { 9.6, 11.0 } };
    constexpr double DoorTop = 2.6;

    double height = 0.0;
    int row = 0;
    while (height < tower.height)
    {
        const double rowHeight = 0.42 + random.Next() * 0.16;
        // 단마다 모서리의 벽돌이 엇갈리도록 x벽과 z벽의 길이를 번갈아 바꿉니다.
        const bool isEven = row % 2 == 0;
        std::vector<std::pair<double, double>> windows;
        for (const std::pair<double, double>& window : windowRows)
        {
            if (height + rowHeight > window.first && height < window.second)
            {
                windows = { { -0.2, 0.2 } };
                break;
            }
        }

        for (const double side : { 1.0, -1.0 })
        {
            const double reach = isEven ? half : half - wall;
            std::vector<std::pair<double, double>> openings = windows;
            if (side == 1.0 && height < DoorTop)
            {
                openings = { { -0.8, 0.8 } };
            }
            AddCourse(bricks, {
                origin, 0.0, true, side * (half - wall / 2.0), -reach, reach, height, rowHeight, wall,
                0.55, 1.15, openings, stone, 0.0f }, random);
        }
        for (const double side : { 1.0, -1.0 })
        {
            const double reach = isEven ? half - wall : half;
            AddCourse(bricks, {
                origin, 0.0, false, side * (half - wall / 2.0), -reach, reach, height, rowHeight, wall,
                0.55, 1.15, windows, stone, 0.0f }, random);
        }
        height += rowHeight;
        ++row;
    }

    // 꼭대기는 벽보다 조금 밖으로 내민 띠를 두르고, 그 위에 이빨 모양의 총안을 세웁니다.
    const double bandHeight = 0.38;
    const double bandDepth = 1.15;
    for (const double side : { 1.0, -1.0 })
    {
        AddCourse(bricks, {
            origin, 0.0, true, side * (half - wall / 2.0 + 0.12), -half - 0.25, half + 0.25, height,
            bandHeight, bandDepth, 0.7, 1.2, {}, stone, 0.0f }, random);
        AddCourse(bricks, {
            origin, 0.0, false, side * (half - wall / 2.0 + 0.12), -half + wall - 0.1, half - wall + 0.1, height,
            bandHeight, bandDepth, 0.7, 1.2, {}, stone, 0.0f }, random);
    }
    height += bandHeight;

    const double merlonStep = 1.05;
    for (double along = -half; along < half - 0.2; along += merlonStep)
    {
        if (RoundHalfUp((along + half) / merlonStep) % 2 == 1)
        {
            continue;
        }
        for (const double side : { 1.0, -1.0 })
        {
            for (const bool alongX : { true, false })
            {
                const double offset = side * (half - wall / 2.0 + 0.12);
                const std::array<double, 3> position = alongX
                    ? Offset(origin, 0.0, along + 0.45, height + 0.55, offset)
                    : Offset(origin, 0.0, offset, height + 0.55, along + 0.45);
                const double brightness = 0.92 + random.Next() * 0.16;
                AddBox(
                    bricks,
                    position,
                    alongX ? 0.88 : wall,
                    1.08,
                    alongX ? wall : 0.88,
                    { stone[0] * brightness, stone[1] * brightness, stone[2] * brightness },
                    0.0f);
            }
        }
    }

    // 나무 문짝 세 장과 깃대입니다.
    for (int plank = -1; plank <= 1; ++plank)
    {
        const std::array<double, 3> position = Offset(origin, 0.0, plank * 0.52, 1.25, half - wall + 0.12);
        AddBox(bricks, position, 0.5, 2.45, 0.1, { 0.32 - plank * 0.02, 0.2, 0.12 }, 1.0f);
    }
    const std::array<double, 3> pole = Offset(origin, 0.0, half - 0.5, height + 1.0 + 2.2, -half + 0.5);
    AddBox(bricks, pole, 0.12, 4.4, 0.12, { 0.36, 0.25, 0.16 }, 1.0f);
    return DirectX::XMFLOAT3(
        static_cast<float>(pole[0]),
        static_cast<float>(pole[1] + 1.6),
        static_cast<float>(pole[2]));
}

void MeadowBuildings::AddCottage(std::vector<MeadowBrickInstance>& bricks)
{
    MeadowRandom random(777u);
    const MeadowLayout::Cottage& cabin = MeadowLayout::Cabin;
    const double yaw = cabin.yaw;
    const std::array<double, 3> origin{ cabin.x, MeadowTerrain::GetHeight(cabin.x, cabin.z) - 0.25, cabin.z };
    const double wall = 0.55;
    const double wallHeight = 2.7;
    const double roofRise = 2.5;
    const std::array<double, 3> stone{ 0.82, 0.75, 0.62 };
    const double halfWidth = cabin.width / 2.0;
    const double halfDepth = cabin.depth / 2.0;
    const std::pair<double, double> door{ 0.35, 1.35 };
    const std::vector<std::pair<double, double>> frontWindows{ { -2.6, -1.7 }, { 2.0, 2.9 } };
    const std::vector<std::pair<double, double>> backWindows{ { -1.0, 0.0 } };

    double height = 0.0;
    int row = 0;
    while (height < wallHeight + roofRise - 0.2)
    {
        const double rowHeight = 0.3 + random.Next() * 0.1;
        const bool isEven = row % 2 == 0;
        const bool isWindowRow = height + rowHeight > 0.95 && height < 1.95;
        // 긴 벽은 지붕 아래까지만 쌓습니다. 앞벽에는 문과 창, 뒷벽에는 창이 있습니다.
        if (height < wallHeight)
        {
            for (const double side : { 1.0, -1.0 })
            {
                const double reach = isEven ? halfWidth : halfWidth - wall;
                std::vector<std::pair<double, double>> openings;
                if (side == 1.0)
                {
                    if (height < 2.05)
                    {
                        openings.push_back(door);
                    }
                    if (isWindowRow)
                    {
                        openings.insert(openings.end(), frontWindows.begin(), frontWindows.end());
                    }
                }
                else if (isWindowRow)
                {
                    openings.insert(openings.end(), backWindows.begin(), backWindows.end());
                }
                AddCourse(bricks, {
                    origin, yaw, true, side * (halfDepth - wall / 2.0), -reach, reach, height, rowHeight, wall,
                    0.38, 0.75, openings, stone, 0.0f }, random);
            }
        }
        // 짧은 벽은 지붕 높이부터 점점 좁아져 박공이 됩니다.
        for (const double side : { 1.0, -1.0 })
        {
            double reach = isEven ? halfDepth - wall : halfDepth;
            if (height >= wallHeight)
            {
                reach = halfDepth * (1.0 - (height + rowHeight * 0.5 - wallHeight) / roofRise);
            }
            if (!(reach < 0.25))
            {
                AddCourse(bricks, {
                    origin, yaw, false, side * (halfWidth - wall / 2.0), -reach, reach, height, rowHeight, wall,
                    0.38, 0.75, {}, stone, 0.0f }, random);
            }
        }
        height += rowHeight;
        ++row;
    }

    // 문짝 두 장, 앞의 두 창과 창턱, 뒤의 창 하나입니다.
    for (int plank = 0; plank < 2; ++plank)
    {
        const std::array<double, 3> position =
            Offset(origin, yaw, door.first + 0.25 + plank * 0.5, 1.0, halfDepth - wall + 0.1);
        AddBox(bricks, position, 0.48, 2.0, 0.08, { 0.42, 0.24, 0.14 }, 1.0f, yaw);
    }
    for (const std::pair<double, double>& window : frontWindows)
    {
        const double middle = (window.first + window.second) / 2.0;
        AddBox(
            bricks, Offset(origin, yaw, middle, 1.45, halfDepth - wall * 0.5),
            window.second - window.first, 1.0, 0.1, { 0.16, 0.2, 0.26 }, 3.0f, yaw);
        AddBox(
            bricks, Offset(origin, yaw, middle, 0.92, halfDepth - wall * 0.3),
            window.second - window.first + 0.2, 0.1, 0.32, { 0.4, 0.27, 0.16 }, 1.0f, yaw);
    }
    {
        const std::pair<double, double>& window = backWindows[0];
        AddBox(
            bricks, Offset(origin, yaw, (window.first + window.second) / 2.0, 1.45, -halfDepth + wall * 0.5),
            window.second - window.first, 1.0, 0.1, { 0.16, 0.2, 0.26 }, 3.0f, yaw);
    }

    // 지붕: 처마를 내민 두 경사면에 기와를 엇갈려 깝니다.
    const double eaves = 0.55;
    const double slope = std::atan2(roofRise, halfDepth);
    const double slopeLength = (halfDepth + eaves) / std::cos(slope);
    const double tileWidth = 0.42;
    const double tileDepth = 0.52;
    const double tileStep = 0.36;
    for (const double side : { 1.0, -1.0 })
    {
        const double pitch = side == 1.0 ? slope : -slope;
        int course = 0;
        for (double along = 0.0; along < slopeLength - 0.1; along += tileStep, ++course)
        {
            const double shift = course % 2 * tileWidth * 0.5;
            for (double across = -halfWidth - 0.45 + shift; across < halfWidth + 0.45; across += tileWidth)
            {
                const double forward = side * (halfDepth + eaves - (along + tileDepth / 2.0) * std::cos(slope));
                const double up = wallHeight - eaves * std::tan(slope) +
                    (along + tileDepth / 2.0) * std::sin(slope) + 0.12 + course * 0.004;
                const std::array<double, 3> position = Offset(origin, yaw, across + tileWidth / 2.0, up, forward);
                const double shade = 0.85 + random.Next() * 0.3;
                const std::array<double, 3> color = random.Next() < 0.08
                    ? std::array<double, 3>{ 0.45, 0.45, 0.24 }
                    : std::array<double, 3>{ 0.7 * shade, 0.37 * shade, 0.24 * shade };
                const double roll = (random.Next() - 0.5) * 0.04;
                AddBox(bricks, position, tileWidth - 0.025, 0.045, tileDepth, color, 2.0f, yaw, pitch, roll);
            }
        }
    }
    AddBox(
        bricks, Offset(origin, yaw, 0.0, wallHeight + roofRise + 0.2, 0.0),
        cabin.width + 1.0, 0.2, 0.26, { 0.36, 0.23, 0.15 }, 1.0f, yaw);

    // 굴뚝은 지붕을 뚫고 올라가는 돌 기둥입니다.
    const double chimneyX = -halfWidth + 1.3;
    int chimneyRow = 0;
    for (double up = wallHeight + 0.6; up < wallHeight + roofRise + 1.3; up += 0.3, ++chimneyRow)
    {
        const std::array<double, 3> position =
            Offset(origin, yaw, chimneyX, up + 0.15, -0.3 + chimneyRow % 2 * 0.03);
        const double shade = 0.88 + random.Next() * 0.2;
        AddBox(
            bricks, position, 0.75, 0.27, 0.75,
            { stone[0] * shade * 0.92, stone[1] * shade * 0.9, stone[2] * shade * 0.9 }, 0.0f, yaw);
    }

    // 오두막 옆으로 꺾여 이어지는 낮은 돌담입니다.
    const std::array<std::array<double, 2>, 3> fence{ { { -3.5, 4.4 }, { -6.5, 7.0 }, { -7.2, 11.5 } } };
    for (std::size_t point = 0; point + 1 < fence.size(); ++point)
    {
        const double startSide = fence[point][0];
        const double startForward = fence[point][1];
        const double endSide = fence[point + 1][0];
        const double endForward = fence[point + 1][1];
        const double segmentYaw = yaw + std::atan2(-(endForward - startForward), endSide - startSide);
        const double length = std::hypot(endSide - startSide, endForward - startForward);
        const std::array<double, 3> middle =
            Offset(origin, yaw, (startSide + endSide) / 2.0, 0.0, (startForward + endForward) / 2.0);
        const std::array<double, 3> base{ middle[0], MeadowTerrain::GetHeight(middle[0], middle[2]) - 0.15, middle[2] };
        double layerY = 0.0;
        for (int layer = 0; layer < 3; ++layer)
        {
            const double layerHeight = 0.26 + random.Next() * 0.08;
            AddCourse(bricks, {
                base, segmentYaw, true, 0.0, -length / 2.0, length / 2.0, layerY, layerHeight,
                0.5 - layer * 0.06, 0.3, 0.6, {}, { 0.66, 0.64, 0.58 }, 0.0f }, random);
            layerY += layerHeight;
        }
    }
}
