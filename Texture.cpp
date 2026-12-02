#include "Texture.h"

#include "GpuTexture.h"
#include "ImageLoader.h"
#include "MipChainBuilder.h"
#include "TextureUploader.h"

#include <cstddef>
#include <cstdio>
#include <utility>
#include <vector>

using Microsoft::WRL::ComPtr;

namespace
{
    // 형식을 비워 두어(TYPELESS) 같은 픽셀을 sRGB로 읽는 View와 그대로 읽는 View를 둘 다 만들 수 있게 합니다.
    constexpr DXGI_FORMAT ResourceFormat = DXGI_FORMAT_R8G8B8A8_TYPELESS;
}

bool Texture::LoadFromFile(
    ID3D12Device* device,
    D3D12CommandContext& commandContext,
    const std::wstring& filePath)
{
    if (device == nullptr || filePath.empty())
    {
        std::fprintf(stderr, "Texture::LoadFromFile에 유효하지 않은 인자가 전달되었습니다.\n");
        return false;
    }

    ImageData image;
    return ImageLoader::Load(filePath, image) &&
        CreateFromImage(device, commandContext, image);
}

bool Texture::CreateFromImage(
    ID3D12Device* device,
    D3D12CommandContext& commandContext,
    const ImageData& image)
{
    if (device == nullptr || image.width == 0 || image.height == 0 ||
        image.pixels.size() !=
            static_cast<std::size_t>(image.width) * image.height *
                ImageData::BytesPerPixel)
    {
        std::fprintf(stderr, "Texture::CreateFromImage에 유효하지 않은 인자가 전달되었습니다.\n");
        return false;
    }

    // 큰 그림부터 1x1까지 줄인 그림을 모두 만들어 한 Texture의 밉맵 단계로 함께 올립니다.
    const std::vector<ImageData> levels = MipChainBuilder::Build(image);

    GpuTextureDescription description;
    description.width = image.width;
    description.height = image.height;
    description.mipLevels = static_cast<UINT16>(levels.size());
    description.format = ResourceFormat;
    description.initialState = D3D12_RESOURCE_STATE_COPY_DEST;

    ComPtr<ID3D12Resource> textureResource;
    if (!GpuTexture::Create(device, description, textureResource) ||
        !TextureUploader::Upload(
            device,
            commandContext,
            levels,
            textureResource.Get()))
    {
        return false;
    }

    // 픽셀을 모두 옮긴 뒤에만 최종 Resource와 크기를 Texture가 소유합니다.
    textureResource_ = std::move(textureResource);
    width_ = image.width;
    height_ = image.height;
    mipLevels_ = static_cast<UINT>(levels.size());
    return true;
}

void Texture::SetDescriptorSlot(UINT srgbSlot)
{
    descriptorSlot_ = srgbSlot;
}

UINT Texture::GetDescriptorSlot(bool isSrgb) const
{
    return isSrgb ? descriptorSlot_ : descriptorSlot_ + 1;
}

ID3D12Resource* Texture::GetResource() const
{
    return textureResource_.Get();
}

UINT Texture::GetWidth() const
{
    return width_;
}

UINT Texture::GetHeight() const
{
    return height_;
}

DXGI_FORMAT Texture::GetViewFormat(bool isSrgb) const
{
    return isSrgb ? DXGI_FORMAT_R8G8B8A8_UNORM_SRGB : DXGI_FORMAT_R8G8B8A8_UNORM;
}

UINT Texture::GetMipLevels() const
{
    return mipLevels_;
}
