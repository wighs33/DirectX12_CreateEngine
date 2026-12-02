#pragma once

#include "DepthBuffer.h"
#include "RenderArea.h"
#include "ShadowSettings.h"

#include <d3d12.h>

class TextureHeap;

// 빛에서 본 깊이를 담는 정사각형 Texture입니다. 한 Frame 안에서 깊이로 쓴 다음 Shader가 읽습니다.
class ShadowMap final
{
public:
    ShadowMap() = default;
    ~ShadowMap() = default;

    ShadowMap(const ShadowMap&) = delete;
    ShadowMap& operator=(const ShadowMap&) = delete;

    // Shader가 읽을 SRV는 다른 Texture와 같은 Heap의 한 칸에 만듭니다.
    // 다시 부르면 새 크기로 만들고 쓰던 칸의 SRV를 고칩니다. GPU가 이전 것을 다 쓴 뒤에만 다시 부릅니다.
    bool Initialize(ID3D12Device* device, TextureHeap& textureHeap, UINT resolution);

    // 깊이를 쓰는 상태로 바꾸고 전체를 지운 뒤 그릴 대상으로 연결합니다.
    void BeginWrite(ID3D12GraphicsCommandList* commandList) const;

    // Pixel Shader가 읽는 상태로 되돌립니다.
    void EndWrite(ID3D12GraphicsCommandList* commandList) const;

    // Shader Visible Heap에서 이 그림자 맵의 SRV가 있는 칸입니다.
    UINT GetDescriptorSlot() const;

    // 한 변의 칸 수입니다.
    UINT GetResolution() const;

    // 깊이를 흑백 그림으로 읽는 SRV 설명입니다. 실험실 창이 그림자 맵을 보여 줄 때도 씁니다.
    D3D12_SHADER_RESOURCE_VIEW_DESC CreateViewDescription() const;
    ID3D12Resource* GetResource() const;

private:
    RenderArea renderArea_{ ShadowSettings::Resolution, ShadowSettings::Resolution };
    DepthBuffer depthBuffer_;
    UINT descriptorSlot_ = 0;
    bool hasDescriptorSlot_ = false;
    UINT resolution_ = ShadowSettings::Resolution;
};
