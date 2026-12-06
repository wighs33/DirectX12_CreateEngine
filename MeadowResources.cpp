#include "MeadowResources.h"

#include "D3D12CommandContext.h"
#include "GpuBarrier.h"
#include "GpuBuffer.h"
#include "GpuTexture.h"
#include "ImageLoader.h"
#include "MeadowTerrain.h"
#include "MeadowWorld.h"
#include "TextureHeap.h"
#include "TextureUploader.h"

#include <cstdint>
#include <cstring>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace
{
    // 풀잎은 아래에서 위로 네 칸이고 끝은 한 점입니다. 정점 번호는 Meadow.hlsl의 BladeCorners와 같습니다.
    constexpr std::uint32_t BladeIndices[MeadowResources::BladeIndexCount] =
    {
        0, 1, 2, 1, 3, 2,
        2, 3, 4, 3, 5, 4,
        4, 5, 6, 5, 7, 6,
        6, 7, 8
    };

    // Vertex Shader가 Root SRV로 읽는 Buffer입니다.
    constexpr D3D12_RESOURCE_STATES ShaderReadState =
        D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE;

    template <typename T>
    bool CreateInstances(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        const std::vector<T>& values,
        UINT drawCount,
        MeadowResources::Instances& instances)
    {
        instances.count = drawCount;
        return GpuBuffer::CreateDefault(
            device,
            commandContext,
            values.data(),
            values.size() * sizeof(T),
            ShaderReadState,
            instances.buffer);
    }
}

bool MeadowResources::Initialize(
    ID3D12Device* device,
    D3D12CommandContext& commandContext,
    TextureHeap& textureHeap,
    const MeadowWorld& world)
{
    const struct
    {
        MeadowMeshId id;
        const MeadowMesh* mesh;
    } meshes[] =
    {
        { MeadowMeshId::Ground, &world.ground },
        { MeadowMeshId::DistantRing, &world.distantRing },
        { MeadowMeshId::Trunks, &world.trunks },
        { MeadowMeshId::Rocks, &world.rocks }
    };
    for (const auto& entry : meshes)
    {
        if (!CreateMesh(
                device,
                commandContext,
                entry.mesh->vertices.data(),
                entry.mesh->vertices.size() * sizeof(MeadowVertex),
                entry.mesh->indices.data(),
                entry.mesh->indices.size(),
                meshes_[static_cast<std::size_t>(entry.id)]))
        {
            return false;
        }
    }

    // 잎은 앞쪽의 덩어리를 모두 그리고, 나머지 잎은 drawnLeafCount까지만 그립니다.
    const bool areInstancesCreated =
        CreateInstances(device, commandContext, world.nearGrass,
            static_cast<UINT>(world.nearGrass.size()),
            instances_[static_cast<std::size_t>(MeadowInstanceId::NearGrass)]) &&
        CreateInstances(device, commandContext, world.farGrass,
            static_cast<UINT>(world.farGrass.size()),
            instances_[static_cast<std::size_t>(MeadowInstanceId::FarGrass)]) &&
        CreateInstances(device, commandContext, world.flowers,
            static_cast<UINT>(world.flowers.size()),
            instances_[static_cast<std::size_t>(MeadowInstanceId::Flowers)]) &&
        CreateInstances(device, commandContext, world.leaves,
            world.drawnLeafCount,
            instances_[static_cast<std::size_t>(MeadowInstanceId::Leaves)]) &&
        CreateInstances(device, commandContext, world.bricks,
            static_cast<UINT>(world.bricks.size()),
            instances_[static_cast<std::size_t>(MeadowInstanceId::Bricks)]);
    if (!areInstancesCreated)
    {
        return false;
    }

    if (!GpuBuffer::CreateDefault(
            device,
            commandContext,
            BladeIndices,
            sizeof(BladeIndices),
            D3D12_RESOURCE_STATE_INDEX_BUFFER,
            bladeIndices_))
    {
        return false;
    }
    bladeIndexView_.BufferLocation = bladeIndices_->GetGPUVirtualAddress();
    bladeIndexView_.SizeInBytes = sizeof(BladeIndices);
    bladeIndexView_.Format = DXGI_FORMAT_R32_UINT;

    // 높이는 실수 하나, 종류와 색은 RGBA 8비트입니다. 색은 이미 화면의 값이므로 sRGB로 읽지 않습니다.
    return CreateMap(
               device,
               commandContext,
               textureHeap,
               world.heightMap.data(),
               MeadowTerrain::MapResolution,
               DXGI_FORMAT_R32_FLOAT,
               MeadowMapId::Height) &&
        CreateMap(
            device,
            commandContext,
            textureHeap,
            world.kindMap.data(),
            MeadowTerrain::MapResolution,
            DXGI_FORMAT_R8G8B8A8_UNORM,
            MeadowMapId::Kind) &&
        CreateMap(
            device,
            commandContext,
            textureHeap,
            world.colorMap.data(),
            MeadowTerrain::ColorResolution,
            DXGI_FORMAT_R8G8B8A8_UNORM,
            MeadowMapId::Color) &&
        MakeMapsReadableEverywhere(commandContext);
}

const MeadowResources::Mesh& MeadowResources::GetMesh(MeadowMeshId id) const
{
    return meshes_[static_cast<std::size_t>(id)];
}

const MeadowResources::Instances& MeadowResources::GetInstances(MeadowInstanceId id) const
{
    return instances_[static_cast<std::size_t>(id)];
}

const D3D12_INDEX_BUFFER_VIEW& MeadowResources::GetBladeIndexView() const
{
    return bladeIndexView_;
}

UINT MeadowResources::GetMapSlot(MeadowMapId id) const
{
    return mapSlots_[static_cast<std::size_t>(id)];
}

bool MeadowResources::CreateMesh(
    ID3D12Device* device,
    D3D12CommandContext& commandContext,
    const void* vertices,
    std::size_t vertexBytes,
    const void* indices,
    std::size_t indexCount,
    Mesh& mesh) const
{
    const UINT64 indexBytes = indexCount * sizeof(std::uint32_t);
    if (!GpuBuffer::CreateDefault(
            device,
            commandContext,
            vertices,
            vertexBytes,
            ShaderReadState,
            mesh.vertices) ||
        !GpuBuffer::CreateDefault(
            device,
            commandContext,
            indices,
            indexBytes,
            D3D12_RESOURCE_STATE_INDEX_BUFFER,
            mesh.indices))
    {
        return false;
    }

    mesh.indexView.BufferLocation = mesh.indices->GetGPUVirtualAddress();
    mesh.indexView.SizeInBytes = static_cast<UINT>(indexBytes);
    mesh.indexView.Format = DXGI_FORMAT_R32_UINT;
    mesh.indexCount = static_cast<UINT>(indexCount);
    return true;
}

bool MeadowResources::CreateMap(
    ID3D12Device* device,
    D3D12CommandContext& commandContext,
    TextureHeap& textureHeap,
    const void* pixels,
    UINT size,
    DXGI_FORMAT format,
    MeadowMapId id)
{
    ComPtr<ID3D12Resource>& map = maps_[static_cast<std::size_t>(id)];

    GpuTextureDescription description;
    description.width = size;
    description.height = size;
    description.format = format;
    description.initialState = D3D12_RESOURCE_STATE_COPY_DEST;
    if (!GpuTexture::Create(device, description, map))
    {
        return false;
    }

    // 두 형식 모두 한 칸이 4바이트라 TextureUploader가 RGBA8 그림처럼 줄 단위로 옮길 수 있습니다.
    std::vector<ImageData> levels(1);
    levels[0].width = size;
    levels[0].height = size;
    levels[0].pixels.resize(static_cast<std::size_t>(size) * size * ImageData::BytesPerPixel);
    std::memcpy(levels[0].pixels.data(), pixels, levels[0].pixels.size());
    if (!TextureUploader::Upload(device, commandContext, levels, map.Get()))
    {
        return false;
    }

    D3D12_SHADER_RESOURCE_VIEW_DESC view{};
    view.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
    view.Format = format;
    view.ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D;
    view.Texture2D.MipLevels = 1;
    return textureHeap.Add(device, map.Get(), view, mapSlots_[static_cast<std::size_t>(id)]);
}

bool MeadowResources::MakeMapsReadableEverywhere(D3D12CommandContext& commandContext) const
{
    if (!commandContext.BeginFrame(0))
    {
        return false;
    }

    ID3D12GraphicsCommandList* const commandList = commandContext.GetCommandList();
    for (const ComPtr<ID3D12Resource>& map : maps_)
    {
        GpuBarrier::Transition(
            commandList,
            map.Get(),
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE,
            D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE |
                D3D12_RESOURCE_STATE_NON_PIXEL_SHADER_RESOURCE);
    }
    return commandContext.Execute() && commandContext.WaitForGPU();
}
