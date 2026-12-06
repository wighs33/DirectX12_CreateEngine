#pragma once

#include <d3d12.h>
#include <wrl.h>

#include <array>
#include <cstddef>

class D3D12CommandContext;
class MeadowWorld;
class TextureHeap;

// Index Buffer로 그리는 초원의 Mesh입니다.
enum class MeadowMeshId
{
    Ground,
    DistantRing,
    Trunks,
    Rocks,
    Count
};

// 인스턴스마다 값이 다른 것입니다. Vertex Shader가 SV_InstanceID로 자기 값을 읽습니다.
enum class MeadowInstanceId
{
    NearGrass,
    FarGrass,
    Flowers,
    Leaves,
    Bricks,
    Count
};

// 초원의 높이, 종류, 색 지도입니다.
enum class MeadowMapId
{
    Height,
    Kind,
    Color,
    Count
};

// MeadowWorld가 만든 CPU 데이터를 GPU 전용 Buffer와 Texture로 옮깁니다. 한 번 올리면 바뀌지 않습니다.
// 정점은 Input Assembler 대신 Vertex Shader가 직접 읽으므로 Structured Buffer로 둡니다.
class MeadowResources final
{
public:
    // 정점 Buffer와 Index Buffer 한 쌍입니다.
    struct Mesh
    {
        Microsoft::WRL::ComPtr<ID3D12Resource> vertices;
        Microsoft::WRL::ComPtr<ID3D12Resource> indices;
        D3D12_INDEX_BUFFER_VIEW indexView{};
        UINT indexCount = 0;
    };

    struct Instances
    {
        Microsoft::WRL::ComPtr<ID3D12Resource> buffer;
        UINT count = 0;
    };

    MeadowResources() = default;
    ~MeadowResources() = default;

    MeadowResources(const MeadowResources&) = delete;
    MeadowResources& operator=(const MeadowResources&) = delete;

    // 올릴 때마다 GPU의 복사가 끝나기를 기다립니다. 지도의 SRV는 textureHeap에 만듭니다.
    bool Initialize(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        TextureHeap& textureHeap,
        const MeadowWorld& world);

    const Mesh& GetMesh(MeadowMeshId id) const;
    const Instances& GetInstances(MeadowInstanceId id) const;
    // 풀잎 하나의 삼각형 7개를 잇는 Index Buffer입니다. 모든 풀잎이 함께 씁니다.
    const D3D12_INDEX_BUFFER_VIEW& GetBladeIndexView() const;
    UINT GetMapSlot(MeadowMapId id) const;

    // 풀잎 하나의 Index 수입니다.
    static constexpr UINT BladeIndexCount = 21;

private:
    bool CreateMesh(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        const void* vertices,
        std::size_t vertexBytes,
        const void* indices,
        std::size_t indexCount,
        Mesh& mesh) const;
    bool CreateMap(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        TextureHeap& textureHeap,
        const void* pixels,
        UINT size,
        DXGI_FORMAT format,
        MeadowMapId id);
    // 높이, 종류, 색 지도는 풀과 꽃의 Vertex Shader도 읽으므로 Pixel Shader 밖에서도 읽는 상태로 바꿉니다.
    bool MakeMapsReadableEverywhere(D3D12CommandContext& commandContext) const;

    std::array<Mesh, static_cast<std::size_t>(MeadowMeshId::Count)> meshes_;
    std::array<Instances, static_cast<std::size_t>(MeadowInstanceId::Count)> instances_;
    Microsoft::WRL::ComPtr<ID3D12Resource> bladeIndices_;
    D3D12_INDEX_BUFFER_VIEW bladeIndexView_{};
    std::array<Microsoft::WRL::ComPtr<ID3D12Resource>, static_cast<std::size_t>(MeadowMapId::Count)> maps_;
    std::array<UINT, static_cast<std::size_t>(MeadowMapId::Count)> mapSlots_{};
};
