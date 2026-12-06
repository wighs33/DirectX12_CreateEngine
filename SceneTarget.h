#pragma once

#include "DepthBuffer.h"
#include "DescriptorHeap.h"
#include "RenderArea.h"

#include <d3d12.h>
#include <wrl.h>

// 한 픽셀에 표본을 여러 개 두고 장면을 그린 뒤, 평균을 내어 BackBuffer로 옮깁니다.
class SceneTarget final
{
public:
    SceneTarget() = default;
    ~SceneTarget() = default;

    SceneTarget(const SceneTarget&) = delete;
    SceneTarget& operator=(const SceneTarget&) = delete;

    // 다시 부르면 새 표본 수로 색과 깊이를 다시 만듭니다. GPU가 이전 것을 다 쓴 뒤에만 다시 부릅니다.
    bool Initialize(ID3D12Device* device, UINT width, UINT height, UINT sampleCount);

    // 화면 전체를 그릴 영역으로 정하고, 색과 깊이를 연결한 뒤 이전 Frame의 것을 지웁니다.
    // isSrgb이면 GPU가 선형 색을 sRGB로 바꿔 저장하는 RTV에 그립니다.
    void Begin(
        ID3D12GraphicsCommandList* commandList,
        bool isSrgb,
        bool isClearToBlack) const;

    // 색은 두고 깊이만 지웁니다. 깊이 범위가 다른 패스 사이에서 앞 패스의 깊이를 버릴 때 씁니다.
    void ClearDepth(ID3D12GraphicsCommandList* commandList) const;

    // 표본의 평균을 BackBuffer에 씁니다. 표본이 하나면 그대로 복사합니다.
    // BackBuffer는 PRESENT 상태로 받아 RENDER_TARGET 상태로 돌려줍니다.
    void ResolveTo(
        ID3D12GraphicsCommandList* commandList,
        ID3D12Resource* backBuffer,
        bool isSrgb) const;

    const D3D12_VIEWPORT& GetViewport() const;
    UINT GetSampleCount() const;

private:
    // RTV 칸입니다. 같은 색 Buffer를 두 가지 형식으로 봅니다.
    static constexpr UINT SrgbViewSlot = 0;
    static constexpr UINT LinearViewSlot = 1;

    bool CreateColorBuffer(ID3D12Device* device, UINT width, UINT height);
    bool CreateRenderTargetViews(ID3D12Device* device);

    RenderArea renderArea_;
    DescriptorHeap descriptorHeap_;
    Microsoft::WRL::ComPtr<ID3D12Resource> colorBuffer_;
    DepthBuffer depthBuffer_;
    UINT sampleCount_ = 1;
};
