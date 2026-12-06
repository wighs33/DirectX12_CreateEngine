#include "MeadowShapes.h"

#include "MeadowNoise.h"

#include <cmath>
#include <map>

namespace
{
    constexpr double Pi = 3.14159265358979323846;

    MeadowShapes::Point3 Normalize(const MeadowShapes::Point3& value)
    {
        const double length = std::sqrt(value[0] * value[0] + value[1] * value[1] + value[2] * value[2]);
        return { value[0] / length, value[1] / length, value[2] / length };
    }

    double Length3(double x, double y, double z)
    {
        return std::sqrt(x * x + y * y + z * z);
    }
}

MeadowShape MeadowShapes::CreateRock(const MeadowRockDescription& description)
{
    std::vector<Point3> vertices;
    std::vector<std::array<std::uint32_t, 3>> faces;
    CreateIcosphere(description.detail, vertices, faces);

    const double cosine = std::cos(description.yaw);
    const double sine = std::sin(description.yaw);
    const double grain = description.grain;
    const double seed = description.seed;

    MeadowShape shape;
    shape.positions.reserve(vertices.size() * 3);
    for (const Point3& vertex : vertices)
    {
        const double x = vertex[0];
        const double y = vertex[1];
        const double z = vertex[2];
        // 두 겹의 노이즈로 겉을 부풀려 둥근 공이 아니라 깨진 돌처럼 보이게 합니다.
        const double noise =
            MeadowNoise::Perlin(x * grain + seed * 7.3, y * grain + z * grain * 0.7 + seed) +
            0.5 * MeadowNoise::Perlin(z * grain * 2.1 - seed, x * grain * 2.1 + y * grain * 1.7);
        const double swell = 1.0 + description.amount * noise;
        const double localX = x * description.sizeX * swell;
        double localY = y * description.sizeY * swell;
        const double localZ = z * description.sizeZ * swell;
        if (localY < description.flatBelow)
        {
            localY = description.flatBelow + (localY - description.flatBelow) * 0.15;
        }
        shape.positions.push_back(description.x + cosine * localX + sine * localZ);
        shape.positions.push_back(description.y + localY);
        shape.positions.push_back(description.z - sine * localX + cosine * localZ);
    }

    shape.indices.reserve(faces.size() * 3);
    for (const std::array<std::uint32_t, 3>& face : faces)
    {
        shape.indices.insert(shape.indices.end(), face.begin(), face.end());
    }
    shape.normals = CalculateNormals(shape.positions, shape.indices);
    return shape;
}

MeadowShape MeadowShapes::CreateTube(
    const std::vector<Point3>& path,
    const std::vector<double>& radii,
    int sides,
    double seed)
{
    MeadowShape shape;
    const int pointCount = static_cast<int>(path.size());
    bool hasPreviousNormal = false;
    Point3 previousNormal{};

    for (int point = 0; point < pointCount; ++point)
    {
        const Point3& center = path[point];
        const Point3& next = path[(std::min)(pointCount - 1, point + 1)];
        const Point3& previous = path[(std::max)(0, point - 1)];
        double tangentX = next[0] - previous[0];
        double tangentY = next[1] - previous[1];
        double tangentZ = next[2] - previous[2];
        double length = Length3(tangentX, tangentY, tangentZ);
        if (length == 0.0)
        {
            length = 1.0;
        }
        tangentX /= length;
        tangentY /= length;
        tangentZ /= length;

        // 앞 점의 옆 방향을 이어 받아 관이 꼬이지 않게 합니다.
        double normalX = 0.0;
        double normalY = 0.0;
        double normalZ = 0.0;
        if (hasPreviousNormal)
        {
            normalX = previousNormal[0];
            normalY = previousNormal[1];
            normalZ = previousNormal[2];
        }
        else
        {
            normalX = std::abs(tangentY) < 0.9 ? 0.0 : 1.0;
            normalY = std::abs(tangentY) < 0.9 ? 1.0 : 0.0;
            normalZ = 0.0;
        }
        const double along = normalX * tangentX + normalY * tangentY + normalZ * tangentZ;
        normalX -= along * tangentX;
        normalY -= along * tangentY;
        normalZ -= along * tangentZ;
        double normalLength = Length3(normalX, normalY, normalZ);
        if (normalLength == 0.0)
        {
            normalLength = 1.0;
        }
        normalX /= normalLength;
        normalY /= normalLength;
        normalZ /= normalLength;
        previousNormal = { normalX, normalY, normalZ };
        hasPreviousNormal = true;

        const double sideX = tangentY * normalZ - tangentZ * normalY;
        const double sideY = tangentZ * normalX - tangentX * normalZ;
        const double sideZ = tangentX * normalY - tangentY * normalX;
        for (int side = 0; side < sides; ++side)
        {
            const double angle = static_cast<double>(side) / sides * Pi * 2.0;
            const double bumpy = 1.0 + 0.12 * MeadowNoise::Perlin(point * 0.9 + seed, side * 1.3 - seed);
            const double radius = radii[point] * bumpy;
            const double across = std::cos(angle) * radius;
            const double up = std::sin(angle) * radius;
            shape.positions.push_back(center[0] + normalX * across + sideX * up);
            shape.positions.push_back(center[1] + normalY * across + sideY * up);
            shape.positions.push_back(center[2] + normalZ * across + sideZ * up);
        }
    }

    const std::uint32_t ringSize = static_cast<std::uint32_t>(sides);
    for (int point = 0; point + 1 < pointCount; ++point)
    {
        for (std::uint32_t side = 0; side < ringSize; ++side)
        {
            const std::uint32_t current = static_cast<std::uint32_t>(point) * ringSize + side;
            const std::uint32_t nextSide = static_cast<std::uint32_t>(point) * ringSize + (side + 1) % ringSize;
            const std::uint32_t above = current + ringSize;
            const std::uint32_t aboveNext = nextSide + ringSize;
            shape.indices.insert(shape.indices.end(), { current, nextSide, above, nextSide, aboveNext, above });
        }
    }

    // 마지막 고리를 끝점 하나로 모아 뚫린 곳을 막습니다.
    const Point3& tip = path[pointCount - 1];
    shape.positions.insert(shape.positions.end(), { tip[0], tip[1], tip[2] });
    const std::uint32_t tipIndex = static_cast<std::uint32_t>(shape.positions.size() / 3 - 1);
    const std::uint32_t lastRing = static_cast<std::uint32_t>(pointCount - 1) * ringSize;
    for (std::uint32_t side = 0; side < ringSize; ++side)
    {
        shape.indices.insert(shape.indices.end(), { lastRing + side, lastRing + (side + 1) % ringSize, tipIndex });
    }

    shape.normals = CalculateNormals(shape.positions, shape.indices);
    return shape;
}

std::vector<double> MeadowShapes::CalculateNormals(
    const std::vector<double>& positions,
    const std::vector<std::uint32_t>& indices)
{
    std::vector<double> normals(positions.size(), 0.0);
    for (std::size_t index = 0; index + 2 < indices.size(); index += 3)
    {
        const std::size_t first = static_cast<std::size_t>(indices[index]) * 3;
        const std::size_t second = static_cast<std::size_t>(indices[index + 1]) * 3;
        const std::size_t third = static_cast<std::size_t>(indices[index + 2]) * 3;
        const double edgeAX = positions[second] - positions[first];
        const double edgeAY = positions[second + 1] - positions[first + 1];
        const double edgeAZ = positions[second + 2] - positions[first + 2];
        const double edgeBX = positions[third] - positions[first];
        const double edgeBY = positions[third + 1] - positions[first + 1];
        const double edgeBZ = positions[third + 2] - positions[first + 2];
        // 나누지 않은 외적은 길이가 삼각형 넓이에 비례하므로 큰 면이 더 많이 반영됩니다.
        const double faceX = edgeAY * edgeBZ - edgeAZ * edgeBY;
        const double faceY = edgeAZ * edgeBX - edgeAX * edgeBZ;
        const double faceZ = edgeAX * edgeBY - edgeAY * edgeBX;
        for (const std::size_t corner : { first, second, third })
        {
            normals[corner] += faceX;
            normals[corner + 1] += faceY;
            normals[corner + 2] += faceZ;
        }
    }

    for (std::size_t index = 0; index + 2 < normals.size(); index += 3)
    {
        double length = Length3(normals[index], normals[index + 1], normals[index + 2]);
        if (length == 0.0)
        {
            length = 1.0;
        }
        normals[index] /= length;
        normals[index + 1] /= length;
        normals[index + 2] /= length;
    }
    return normals;
}

void MeadowShapes::CreateIcosphere(
    int detail,
    std::vector<Point3>& vertices,
    std::vector<std::array<std::uint32_t, 3>>& faces)
{
    const double golden = (1.0 + std::sqrt(5.0)) / 2.0;
    vertices =
    {
        Normalize({ -1.0, golden, 0.0 }), Normalize({ 1.0, golden, 0.0 }),
        Normalize({ -1.0, -golden, 0.0 }), Normalize({ 1.0, -golden, 0.0 }),
        Normalize({ 0.0, -1.0, golden }), Normalize({ 0.0, 1.0, golden }),
        Normalize({ 0.0, -1.0, -golden }), Normalize({ 0.0, 1.0, -golden }),
        Normalize({ golden, 0.0, -1.0 }), Normalize({ golden, 0.0, 1.0 }),
        Normalize({ -golden, 0.0, -1.0 }), Normalize({ -golden, 0.0, 1.0 })
    };
    faces =
    {
        { 0, 11, 5 }, { 0, 5, 1 }, { 0, 1, 7 }, { 0, 7, 10 }, { 0, 10, 11 },
        { 1, 5, 9 }, { 5, 11, 4 }, { 11, 10, 2 }, { 10, 7, 6 }, { 7, 1, 8 },
        { 3, 9, 4 }, { 3, 4, 2 }, { 3, 2, 6 }, { 3, 6, 8 }, { 3, 8, 9 },
        { 4, 9, 5 }, { 2, 4, 11 }, { 6, 2, 10 }, { 8, 6, 7 }, { 9, 8, 1 }
    };

    for (int level = 0; level < detail; ++level)
    {
        // 두 점 사이의 가운데 점은 이웃한 삼각형과 함께 씁니다.
        std::map<long long, std::uint32_t> middles;
        auto findMiddle = [&vertices, &middles](std::uint32_t first, std::uint32_t second)
        {
            const long long key = first < second
                ? static_cast<long long>(first) * 1000000 + second
                : static_cast<long long>(second) * 1000000 + first;
            const auto found = middles.find(key);
            if (found != middles.end())
            {
                return found->second;
            }
            const Point3& a = vertices[first];
            const Point3& b = vertices[second];
            vertices.push_back(Normalize({ (a[0] + b[0]) / 2.0, (a[1] + b[1]) / 2.0, (a[2] + b[2]) / 2.0 }));
            const std::uint32_t index = static_cast<std::uint32_t>(vertices.size() - 1);
            middles.emplace(key, index);
            return index;
        };

        std::vector<std::array<std::uint32_t, 3>> divided;
        divided.reserve(faces.size() * 4);
        for (const std::array<std::uint32_t, 3>& face : faces)
        {
            const std::uint32_t ab = findMiddle(face[0], face[1]);
            const std::uint32_t bc = findMiddle(face[1], face[2]);
            const std::uint32_t ca = findMiddle(face[2], face[0]);
            divided.push_back({ face[0], ab, ca });
            divided.push_back({ face[1], bc, ab });
            divided.push_back({ face[2], ca, bc });
            divided.push_back({ ab, bc, ca });
        }
        faces = std::move(divided);
    }
}

void MeadowMeshBuilder::Add(const MeadowShape& shape, const std::array<double, 4>& kind)
{
    const std::uint32_t firstVertex = static_cast<std::uint32_t>(mesh_.vertices.size());
    const std::size_t vertexCount = shape.positions.size() / 3;
    for (std::size_t vertex = 0; vertex < vertexCount; ++vertex)
    {
        MeadowVertex output{};
        output.position = DirectX::XMFLOAT3(
            static_cast<float>(shape.positions[vertex * 3]),
            static_cast<float>(shape.positions[vertex * 3 + 1]),
            static_cast<float>(shape.positions[vertex * 3 + 2]));
        output.normal = DirectX::XMFLOAT3(
            static_cast<float>(shape.normals[vertex * 3]),
            static_cast<float>(shape.normals[vertex * 3 + 1]),
            static_cast<float>(shape.normals[vertex * 3 + 2]));
        output.kind = DirectX::XMFLOAT4(
            static_cast<float>(kind[0]),
            static_cast<float>(kind[1]),
            static_cast<float>(kind[2]),
            static_cast<float>(kind[3]));
        mesh_.vertices.push_back(output);
    }
    for (const std::uint32_t index : shape.indices)
    {
        mesh_.indices.push_back(firstVertex + index);
    }
}

const MeadowMesh& MeadowMeshBuilder::GetMesh() const
{
    return mesh_;
}
