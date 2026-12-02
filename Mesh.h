#pragma once

#include "BoundingBox.h"
#include "VertexLayout.h"

#include <d3d12.h>
#include <wrl.h>

#include <cstdint>

class D3D12CommandContext;

// CPU Geometry로 DirectX 12 Vertex/Index Buffer를 만들고 렌더링에 필요한 View를 제공합니다.
class Mesh final
{
public:
    Mesh() = default;
    ~Mesh() = default;

    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;

    // 정점과 인덱스를 GPU 전용 Default Heap에 올리므로 복사 명령을 기록할 CommandContext가 필요합니다.
    bool Initialize(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        const Vertex* vertices,
        UINT vertexCount,
        const std::uint32_t* indices,
        UINT indexCount);

    // 정점과 인덱스를 연결하고 그리기 명령을 기록합니다.
    void Draw(ID3D12GraphicsCommandList* commandList) const;

    // 같은 조각을 여러 번 그릴 때는 정점과 인덱스를 한 번만 연결합니다.
    void Bind(ID3D12GraphicsCommandList* commandList) const;

    // Bind한 조각을 instanceCount번 그리는 명령 하나를 기록합니다. Shader는 SV_InstanceID로 몇 번째인지 압니다.
    void DrawInstances(ID3D12GraphicsCommandList* commandList, UINT instanceCount) const;

    UINT GetTriangleCount() const;
    const AABB& GetLocalBounds() const;

private:
    bool CreateVertexBuffer(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        const Vertex* vertices,
        UINT vertexCount);
    bool CreateIndexBuffer(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        const std::uint32_t* indices,
        UINT indexCount);
    bool CalculateLocalBounds(const Vertex* vertices, UINT vertexCount);

    Microsoft::WRL::ComPtr<ID3D12Resource> vertexBuffer_;
    Microsoft::WRL::ComPtr<ID3D12Resource> indexBuffer_;
    D3D12_VERTEX_BUFFER_VIEW vertexBufferView_{};
    D3D12_INDEX_BUFFER_VIEW indexBufferView_{};
    UINT indexCount_ = 0;
    AABB localBounds_{};
};
