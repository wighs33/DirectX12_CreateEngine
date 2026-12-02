#pragma once

#include <d3d12.h>
#include <wrl.h>

#include <string>

class D3D12CommandContext;
struct ImageData;

// 픽셀이 담긴 GPU Texture와 그것을 연결할 칸의 번호를 보관합니다.
class Texture final
{
public:
    Texture() = default;
    ~Texture() = default;

    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;

    bool LoadFromFile(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        const std::wstring& filePath);

    // 이미 풀어 둔 이미지로 Texture를 만듭니다.
    bool CreateFromImage(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        const ImageData& image);

    // Shader Visible Heap에서 이 Texture의 SRV가 있는 칸입니다.
    // sRGB로 읽는 칸을 받고, 바로 다음 칸에 저장된 값 그대로 읽는 칸이 있다고 봅니다.
    void SetDescriptorSlot(UINT srgbSlot);
    UINT GetDescriptorSlot(bool isSrgb) const;

    ID3D12Resource* GetResource() const;
    UINT GetWidth() const;
    UINT GetHeight() const;

    // isSrgb이면 Shader가 읽을 때 GPU가 sRGB 값을 선형 색으로 바꾸는 형식입니다.
    DXGI_FORMAT GetViewFormat(bool isSrgb) const;
    UINT GetMipLevels() const;

private:
    Microsoft::WRL::ComPtr<ID3D12Resource> textureResource_;
    UINT width_ = 0;
    UINT height_ = 0;
    UINT mipLevels_ = 1;
    UINT descriptorSlot_ = 0;
};
