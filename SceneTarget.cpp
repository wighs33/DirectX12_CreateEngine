#include "SceneTarget.h"

#include "D3D12Config.h"
#include "GpuBarrier.h"
#include "GpuTexture.h"

#include <initializer_list>

namespace
{
    // sRGB RTV에 저장되면 화면에서 (0.1, 0.2, 0.4)로 보이는 선형 색입니다.
    constexpr float ClearColor[] =
    {
        0.0100f,
        0.0331f,
        0.1329f,
        1.0f
    };

    // 실험실의 Overdraw 보기는 칠한 만큼 더하므로 검은색에서 시작합니다.
    constexpr float BlackColor[] = { 0.0f, 0.0f, 0.0f, 1.0f };

    // 같은 색 Buffer를 GPU가 sRGB로 바꿔 저장하는 형식과 그대로 저장하는 형식으로 봅니다.
    DXGI_FORMAT GetViewFormat(bool isSrgb)
    {
        return isSrgb
            ? D3D12Config::SceneTargetFormat
            : D3D12Config::SceneLinearTargetFormat;
    }
}

bool SceneTarget::Initialize(
    ID3D12Device* device,
    UINT width,
    UINT height,
    UINT sampleCount)
{
    renderArea_ = RenderArea(width, height);
    sampleCount_ = sampleCount;
    return CreateColorBuffer(device, width, height) &&
        CreateRenderTargetViews(device) &&
        depthBuffer_.Initialize(
            device,
            width,
            height,
            sampleCount_,
            D3D12_RESOURCE_STATE_DEPTH_WRITE);
}

void SceneTarget::Begin(
    ID3D12GraphicsCommandList* commandList,
    bool isSrgb,
    bool isClearToBlack) const
{
    renderArea_.Bind(commandList);

    // [9단계] Color 출력용 RTV와 깊이 비교/기록용 DSV를 Output Merger에 함께 연결합니다.
    const D3D12_CPU_DESCRIPTOR_HANDLE rtvHandle =
        descriptorHeap_.GetCpuHandle(isSrgb ? SrgbViewSlot : LinearViewSlot);
    const D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = depthBuffer_.GetDSV();
    commandList->OMSetRenderTargets(1, &rtvHandle, FALSE, &dsvHandle);

    // [10단계] 물체를 그리기 전에 화면 전체를 지정한 색으로 지웁니다.
    commandList->ClearRenderTargetView(
        rtvHandle,
        isClearToBlack ? BlackColor : ClearColor,
        0,
        nullptr);

    depthBuffer_.Clear(commandList);
}

void SceneTarget::ClearDepth(ID3D12GraphicsCommandList* commandList) const
{
    depthBuffer_.Clear(commandList);
}

void SceneTarget::ResolveTo(
    ID3D12GraphicsCommandList* commandList,
    ID3D12Resource* backBuffer,
    bool isSrgb) const
{
    // 표본이 하나뿐이면 평균을 낼 것이 없으므로 복사합니다. Resolve는 표본이 여럿일 때만 쓸 수 있습니다.
    const bool isMultisampled = sampleCount_ > 1;
    const D3D12_RESOURCE_STATES sourceState = isMultisampled
        ? D3D12_RESOURCE_STATE_RESOLVE_SOURCE
        : D3D12_RESOURCE_STATE_COPY_SOURCE;
    const D3D12_RESOURCE_STATES destinationState = isMultisampled
        ? D3D12_RESOURCE_STATE_RESOLVE_DEST
        : D3D12_RESOURCE_STATE_COPY_DEST;

    GpuBarrier::Transition(
        commandList,
        colorBuffer_.Get(),
        D3D12_RESOURCE_STATE_RENDER_TARGET,
        sourceState);
    GpuBarrier::Transition(
        commandList,
        backBuffer,
        D3D12_RESOURCE_STATE_PRESENT,
        destinationState);

    if (isMultisampled)
    {
        // [17단계] 픽셀마다 표본의 평균을 BackBuffer에 씁니다.
        // sRGB 형식으로 평균을 내면 저장된 sRGB 값이 아니라 선형으로 되돌린 값의 평균을 내어 밝기가 맞습니다.
        commandList->ResolveSubresource(
            backBuffer,
            0,
            colorBuffer_.Get(),
            0,
            GetViewFormat(isSrgb));
    }
    else
    {
        commandList->CopyResource(backBuffer, colorBuffer_.Get());
    }

    GpuBarrier::Transition(
        commandList,
        backBuffer,
        destinationState,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
    GpuBarrier::Transition(
        commandList,
        colorBuffer_.Get(),
        sourceState,
        D3D12_RESOURCE_STATE_RENDER_TARGET);
}

const D3D12_VIEWPORT& SceneTarget::GetViewport() const
{
    return renderArea_.GetViewport();
}

UINT SceneTarget::GetSampleCount() const
{
    return sampleCount_;
}

bool SceneTarget::CreateColorBuffer(
    ID3D12Device* device,
    UINT width,
    UINT height)
{
    D3D12_CLEAR_VALUE clearValue{};
    clearValue.Format = D3D12Config::SceneTargetFormat;
    for (UINT channel = 0; channel < _countof(ClearColor); ++channel)
    {
        clearValue.Color[channel] = ClearColor[channel];
    }

    // SwapChain의 BackBuffer는 표본을 하나만 가질 수 있으므로 표본이 여러 개인 Texture를 따로 만듭니다.
    // 형식을 비워 두어(TYPELESS) sRGB로 저장하는 View와 그대로 저장하는 View를 둘 다 만들 수 있게 합니다.
    GpuTextureDescription description;
    description.width = width;
    description.height = height;
    description.format = DXGI_FORMAT_R8G8B8A8_TYPELESS;
    description.sampleCount = sampleCount_;
    description.flags = D3D12_RESOURCE_FLAG_ALLOW_RENDER_TARGET;
    description.initialState = D3D12_RESOURCE_STATE_RENDER_TARGET;
    description.clearValue = &clearValue;
    return GpuTexture::Create(device, description, colorBuffer_);
}

bool SceneTarget::CreateRenderTargetViews(ID3D12Device* device)
{
    if (!descriptorHeap_.Initialize(
            device,
            D3D12_DESCRIPTOR_HEAP_TYPE_RTV,
            2,
            false))
    {
        return false;
    }

    for (const bool isSrgb : { true, false })
    {
        D3D12_RENDER_TARGET_VIEW_DESC description{};
        description.Format = GetViewFormat(isSrgb);
        description.ViewDimension = sampleCount_ > 1
            ? D3D12_RTV_DIMENSION_TEXTURE2DMS
            : D3D12_RTV_DIMENSION_TEXTURE2D;
        device->CreateRenderTargetView(
            colorBuffer_.Get(),
            &description,
            descriptorHeap_.GetCpuHandle(isSrgb ? SrgbViewSlot : LinearViewSlot));
    }
    return true;
}
