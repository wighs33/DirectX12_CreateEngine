#include "ShadowMap.h"

#include "GpuBarrier.h"
#include "TextureHeap.h"

bool ShadowMap::Initialize(
    ID3D12Device* device,
    TextureHeap& textureHeap,
    UINT resolution)
{
    resolution_ = resolution;
    renderArea_ = RenderArea(resolution_, resolution_);
    if (!depthBuffer_.Initialize(
            device,
            resolution_,
            resolution_,
            1,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE))
    {
        return false;
    }

    // 크기만 바꿀 때는 새 칸을 쓰지 않고 쓰던 칸을 고칩니다.
    if (hasDescriptorSlot_)
    {
        textureHeap.Replace(
            device,
            depthBuffer_.GetResource(),
            CreateViewDescription(),
            descriptorSlot_);
        return true;
    }

    hasDescriptorSlot_ = textureHeap.Add(
        device,
        depthBuffer_.GetResource(),
        CreateViewDescription(),
        descriptorSlot_);
    return hasDescriptorSlot_;
}

void ShadowMap::BeginWrite(ID3D12GraphicsCommandList* commandList) const
{
    GpuBarrier::Transition(
        commandList,
        depthBuffer_.GetResource(),
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
        D3D12_RESOURCE_STATE_DEPTH_WRITE);

    renderArea_.Bind(commandList);

    // 색은 그리지 않으므로 RTV 없이 DSV만 연결합니다.
    const D3D12_CPU_DESCRIPTOR_HANDLE dsvHandle = depthBuffer_.GetDSV();
    commandList->OMSetRenderTargets(0, nullptr, FALSE, &dsvHandle);
    depthBuffer_.Clear(commandList);
}

void ShadowMap::EndWrite(ID3D12GraphicsCommandList* commandList) const
{
    // 깊이를 모두 쓴 뒤에 읽기를 시작하게 합니다.
    GpuBarrier::Transition(
        commandList,
        depthBuffer_.GetResource(),
        D3D12_RESOURCE_STATE_DEPTH_WRITE,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
}

UINT ShadowMap::GetDescriptorSlot() const
{
    return descriptorSlot_;
}

UINT ShadowMap::GetResolution() const
{
    return resolution_;
}

D3D12_SHADER_RESOURCE_VIEW_DESC ShadowMap::CreateViewDescription() const
{
    // 깊이로 쓴 32비트를 Shader는 실수 하나짜리 색으로 읽습니다.
    // 빨강 하나뿐인 값을 초록과 파랑에도 넣어 두어, 그대로 그리면 흑백 그림으로 보입니다.
    D3D12_SHADER_RESOURCE_VIEW_DESC srvDescription{};
    srvDescription.Shader4ComponentMapping = D3D12_ENCODE_SHADER_4_COMPONENT_MAPPING(
        D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_0,
        D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_0,
        D3D12_SHADER_COMPONENT_MAPPING_FROM_MEMORY_COMPONENT_0,
        D3D12_SHADER_COMPONENT_MAPPING_FORCE_VALUE_1);
    srvDescription.Format = DXGI_FORMAT_R32_FLOAT;
    srvDescription.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    srvDescription.Texture2D.MostDetailedMip = 0;
    srvDescription.Texture2D.MipLevels = 1;
    srvDescription.Texture2D.PlaneSlice = 0;
    srvDescription.Texture2D.ResourceMinLODClamp = 0.0f;
    return srvDescription;
}

ID3D12Resource* ShadowMap::GetResource() const
{
    return depthBuffer_.GetResource();
}
