#pragma once

#include <DirectXMath.h>

#include <array>
#include <cstdint>
#include <vector>

// 셰이더가 읽는 정점 하나입니다. Meadow.hlsl의 MeadowVertex와 같은 배치입니다.
struct MeadowVertex
{
    DirectX::XMFLOAT3 position;
    DirectX::XMFLOAT3 normal;
    // 나무껍질(0)인지 바위(1)인지, 무늬 칸의 크기, 씨앗, 이끼의 양입니다. 땅은 쓰지 않습니다.
    DirectX::XMFLOAT4 kind;
};

// GPU에 올릴 정점과 인덱스입니다.
struct MeadowMesh
{
    std::vector<MeadowVertex> vertices;
    std::vector<std::uint32_t> indices;
};

// 만드는 동안 double로 모아 두는 조각입니다. 웹 원본과 같은 정밀도로 노멀을 구합니다.
struct MeadowShape
{
    std::vector<double> positions;
    std::vector<double> normals;
    std::vector<std::uint32_t> indices;
};

// 울퉁불퉁한 바위 덩어리 하나를 만드는 값입니다.
struct MeadowRockDescription
{
    double x = 0.0;
    double y = 0.0;
    double z = 0.0;
    double sizeX = 1.0;
    double sizeY = 1.0;
    double sizeZ = 1.0;
    // 노이즈로 겉을 부풀리는 정도와 무늬의 잘기입니다.
    double amount = 0.18;
    double grain = 1.4;
    double seed = 0.0;
    double yaw = 0.0;
    // 정이십면체를 몇 번 쪼갤지입니다.
    int detail = 2;
    // 이 높이보다 아래는 납작하게 눌러 땅에 앉힙니다.
    double flatBelow = -1e9;
};

// 바위와 나뭇가지처럼 여러 번 쓰는 모양을 만듭니다.
class MeadowShapes final
{
public:
    using Point3 = std::array<double, 3>;

    MeadowShapes() = delete;

    // 쪼갠 정이십면체를 노이즈로 부풀려 바위를 만듭니다.
    static MeadowShape CreateRock(const MeadowRockDescription& description);
    // 점을 잇는 관입니다. 점마다 굵기가 다르고 끝은 한 점으로 모읍니다. 줄기와 가지에 씁니다.
    static MeadowShape CreateTube(
        const std::vector<Point3>& path,
        const std::vector<double>& radii,
        int sides,
        double seed);
    // 정점에 닿은 삼각형의 면 방향을 넓이만큼 더해 부드러운 노멀을 구합니다.
    static std::vector<double> CalculateNormals(
        const std::vector<double>& positions,
        const std::vector<std::uint32_t>& indices);

private:
    static void CreateIcosphere(
        int detail,
        std::vector<Point3>& vertices,
        std::vector<std::array<std::uint32_t, 3>>& faces);
};

// 조각 여럿을 정점 목록 하나로 합칩니다. 그리기 명령 한 번에 모두 그릴 수 있습니다.
class MeadowMeshBuilder final
{
public:
    // kind는 이 조각의 모든 정점에 붙일 종류 값입니다.
    void Add(const MeadowShape& shape, const std::array<double, 4>& kind);
    const MeadowMesh& GetMesh() const;

private:
    MeadowMesh mesh_;
};
