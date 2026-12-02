#include "TextureUploader.h"

#include "D3D12CommandContext.h"
#include "GpuBarrier.h"
#include "GpuBuffer.h"
#include "ImageLoader.h"

#include <cstdint>
#include <cstdio>
#include <cstring>

using Microsoft::WRL::ComPtr;

bool TextureUploader::Upload(
    ID3D12Device* device,
    D3D12CommandContext& commandContext,
    const std::vector<ImageData>& levels,
    ID3D12Resource* texture)
{
    const D3D12_RESOURCE_DESC textureDescription = texture->GetDesc();
    const UINT levelCount = static_cast<UINT>(levels.size());
    if (levelCount == 0 || levelCount != textureDescription.MipLevels)
    {
        std::fprintf(stderr, "Texture의 밉맵 단계 수와 올릴 그림의 수가 다릅니다.\n");
        return false;
    }

    // 단계마다 Upload Row Pitch와 시작 위치를 계산하고, 모든 단계를 담을 Buffer 크기를 얻습니다.
    std::vector<D3D12_PLACED_SUBRESOURCE_FOOTPRINT> footprints(levelCount);
    std::vector<UINT> rowCounts(levelCount);
    std::vector<UINT64> rowSizes(levelCount);
    UINT64 uploadBufferSize = 0;
    device->GetCopyableFootprints(
        &textureDescription,
        0,
        levelCount,
        0,
        footprints.data(),
        rowCounts.data(),
        rowSizes.data(),
        &uploadBufferSize);

    for (UINT level = 0; level < levelCount; ++level)
    {
        const UINT64 sourceRowSize =
            static_cast<UINT64>(levels[level].width) * ImageData::BytesPerPixel;
        if (rowCounts[level] != levels[level].height || rowSizes[level] != sourceRowSize)
        {
            std::fprintf(stderr, "Texture Upload Footprint가 디코딩된 이미지 데이터와 일치하지 않습니다.\n");
            return false;
        }
    }

    ComPtr<ID3D12Resource> uploadBuffer;
    if (!GpuBuffer::CreateUpload(device, uploadBufferSize, uploadBuffer))
    {
        return false;
    }

    void* mappedUploadData = nullptr;
    const D3D12_RANGE readRange{ 0, 0 };
    const HRESULT result = uploadBuffer->Map(0, &readRange, &mappedUploadData);
    if (FAILED(result))
    {
        std::fprintf(
            stderr,
            "Texture Upload Buffer Map에 실패했습니다. HRESULT: 0x%08X\n",
            static_cast<unsigned int>(result));
        return false;
    }

    for (UINT level = 0; level < levelCount; ++level)
    {
        const ImageData& image = levels[level];
        const SIZE_T sourceRowSize =
            static_cast<SIZE_T>(image.width) * ImageData::BytesPerPixel;
        auto* const destination =
            static_cast<std::uint8_t*>(mappedUploadData) + footprints[level].Offset;
        for (UINT row = 0; row < image.height; ++row)
        {
            std::memcpy(
                destination + static_cast<SIZE_T>(row) * footprints[level].Footprint.RowPitch,
                image.pixels.data() + static_cast<SIZE_T>(row) * sourceRowSize,
                sourceRowSize);
        }
    }

    const D3D12_RANGE writtenRange{ 0, static_cast<SIZE_T>(uploadBufferSize) };
    uploadBuffer->Unmap(0, &writtenRange);

    if (!commandContext.BeginFrame(0))
    {
        return false;
    }

    ID3D12GraphicsCommandList* const commandList = commandContext.GetCommandList();

    // 밉맵 단계마다 Texture의 Subresource가 하나씩 있으므로 단계 수만큼 복사합니다.
    for (UINT level = 0; level < levelCount; ++level)
    {
        D3D12_TEXTURE_COPY_LOCATION destinationLocation{};
        destinationLocation.pResource = texture;
        destinationLocation.Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX;
        destinationLocation.SubresourceIndex = level;

        D3D12_TEXTURE_COPY_LOCATION sourceLocation{};
        sourceLocation.pResource = uploadBuffer.Get();
        sourceLocation.Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT;
        sourceLocation.PlacedFootprint = footprints[level];

        commandList->CopyTextureRegion(
            &destinationLocation,
            0,
            0,
            0,
            &sourceLocation,
            nullptr);
    }

    GpuBarrier::Transition(
        commandList,
        texture,
        D3D12_RESOURCE_STATE_COPY_DEST,
        D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);

    // GPU가 Upload Buffer를 모두 읽은 뒤에만 함수를 나가며 Upload Buffer를 해제합니다.
    return commandContext.Execute() && commandContext.WaitForGPU();
}
