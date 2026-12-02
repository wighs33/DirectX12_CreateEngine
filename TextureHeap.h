#pragma once

#include "DescriptorHeap.h"

#include <d3d12.h>

class Texture;

// 모든 Texture의 SRV를 여러 칸에 나눠 담는 Shader Visible Descriptor Heap입니다.
class TextureHeap final
{
public:
    TextureHeap() = default;
    ~TextureHeap() = default;

    TextureHeap(const TextureHeap&) = delete;
    TextureHeap& operator=(const TextureHeap&) = delete;

    bool Initialize(ID3D12Device* device, UINT capacity);

    // 빈 칸에 SRV를 만들고 그 칸 번호를 돌려줍니다.
    // isSrgb이면 Shader가 읽을 때 GPU가 sRGB 색을 선형 색으로 바꿉니다.
    bool Add(ID3D12Device* device, const Texture& texture, bool isSrgb, UINT& slot);
    bool Add(
        ID3D12Device* device,
        ID3D12Resource* resource,
        const D3D12_SHADER_RESOURCE_VIEW_DESC& description,
        UINT& slot);

    // 이미 쓰던 칸의 SRV를 새로 씁니다. GPU가 그 칸을 다 읽은 뒤에만 부릅니다.
    void Replace(
        ID3D12Device* device,
        ID3D12Resource* resource,
        const D3D12_SHADER_RESOURCE_VIEW_DESC& description,
        UINT slot);

    ID3D12DescriptorHeap* GetHeap() const;

    // Root Signature의 Descriptor Table에 연결할 칸의 GPU 주소입니다.
    D3D12_GPU_DESCRIPTOR_HANDLE GetGpuHandle(UINT slot) const;

private:
    DescriptorHeap heap_;
    UINT count_ = 0;
};
