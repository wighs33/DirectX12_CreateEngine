#pragma once

#include "Camera.h"
#include "D3D12CommandContext.h"
#include "D3D12DeviceResources.h"
#include "D3D12SwapChain.h"
#include "FluidSimulation.h"
#include "GpuTimer.h"
#include "GraphicsLab.h"
#include "ImGuiLayer.h"
#include "LabValues.h"
#include "MeadowRenderer.h"
#include "RenderStatistics.h"
#include "ResourceManager.h"
#include "Scene.h"
#include "SceneEditor.h"
#include "SceneRenderer.h"
#include "SceneTarget.h"

#include <d3d12.h>

// 주제별 DirectX 12 객체를 연결하고 전체 초기화와 한 Frame의 렌더링 순서를 조정합니다.
class D3D12Context final
{
public:
    D3D12Context() = default;
    ~D3D12Context();

    D3D12Context(const D3D12Context&) = delete;
    D3D12Context& operator=(const D3D12Context&) = delete;

    // HWND에 연결할 DirectX 12 객체를 순서대로 생성합니다.
    bool Initialize(HWND window, UINT width, UINT height);

    // Editor Frame을 시작하고 입력과 편집 UI를 처리합니다.
    void Update(float deltaTime);

    // 장면과 편집 화면을 그리고 화면에 표시하는 한 프레임을 실행합니다.
    bool RenderFrame();

private:
    void RenderEditor(
        ID3D12GraphicsCommandList* commandList,
        UINT frameIndex);

    // 실험실에서 바꾼 값 중 GPU Resource나 PSO를 다시 만들어야 하는 것을 GPU가 쉬는 사이에 반영합니다.
    void ApplyLabChanges();

    // 실험실 창이 그림자 맵을 그릴 수 있게 ImGui의 칸에 SRV를 만듭니다.
    void ShowShadowMapInLab();

    // 초원이 이번 Frame에 읽을 카메라와 빛, 엔진의 그림자 맵을 모읍니다.
    MeadowFrameInput CreateMeadowInput(const LabRenderState& lab) const;

    // 초원은 Overdraw 보기와 디버그 보기에서는 그리지 않습니다. 물은 초원을 그릴 때만 흐릅니다.
    bool IsMeadowVisible(const LabRenderState& lab) const;
    bool IsFluidActive(const LabRenderState& lab) const;

    // 카메라를 물 구간을 비스듬히 내려다보는 자리로 옮깁니다. isWide이면 구간 전체가 보이게 높이 올립니다.
    void MoveCameraToFluid(bool isWide);

    // Camera는 Scene을 바라보는 View Matrix만 제공하며 GameObject와 별도로 유지합니다.
    Camera camera_;

    D3D12DeviceResources deviceResources_;
    D3D12SwapChain swapChain_;
    SceneTarget sceneTarget_;
    UINT width_ = 0;
    UINT height_ = 0;

    // ResourceManager는 공유 Texture와 Model의 수명, 그리고 Texture를 연결할 SRV Heap을 소유합니다.
    // Scene보다 먼저 생성하고 나중에 파괴하여 GameObject의 비소유 Model 포인터를 안전하게 유지합니다.
    ResourceManager resourceManager_;
    Scene scene_;
    SceneRenderer sceneRenderer_;
    // 장면 뒤에 그리는 코드로 그린 초원입니다.
    MeadowRenderer meadowRenderer_;
    // 초원의 여울에 흐르는 물입니다. 만들지 못하면 끈 채로 둡니다.
    FluidSimulation fluidSimulation_;
    bool isFluidReady_ = false;
    RenderStatistics statistics_;

    // 그래픽스 개념을 켜고 끄는 실험실의 값과, 렌더러가 재어 실험실 창에 돌려주는 값입니다.
    GraphicsLab lab_;
    LabReadings labReadings_;
    GpuTimer gpuTimer_;

    // Scene을 편집하는 UI와 그것을 그리는 ImGui Backend입니다.
    ImGuiLayer imguiLayer_;
    SceneEditor sceneEditor_;
    HWND window_ = nullptr;

    // 마지막에 선언하여 소멸 시 다른 GPU Resource보다 먼저 대기와 동기화 정리를 수행합니다.
    D3D12CommandContext commandContext_;
};
