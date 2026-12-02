#pragma once

#include <Windows.h>
#include <dxgiformat.h>

// SwapChain, BackBuffer, CommandAllocator가 함께 사용하는 Frame 개수입니다.
namespace D3D12Config
{
    constexpr UINT FrameCount = 2;

    // BackBuffer Resource의 형식이며 ImGui는 이 형식 그대로 색을 씁니다.
    constexpr DXGI_FORMAT BackBufferFormat = DXGI_FORMAT_R8G8B8A8_UNORM;

    // Scene을 그릴 때 쓰는 RTV 형식입니다. Shader가 계산한 선형 색을 GPU가 sRGB로 바꿔 저장합니다.
    constexpr DXGI_FORMAT SceneTargetFormat = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;

    // 실험실에서 sRGB 저장을 끄면 쓰는 형식입니다. Shader가 계산한 값을 바꾸지 않고 그대로 저장합니다.
    constexpr DXGI_FORMAT SceneLinearTargetFormat = DXGI_FORMAT_R8G8B8A8_UNORM;

    // 장면을 그릴 때 한 픽셀에 두는 표본의 수입니다. 모든 Direct3D 12 GPU가 4개를 지원합니다.
    constexpr UINT SceneSampleCount = 4;

    // 앞뒤를 비교할 깊이 값의 형식입니다.
    constexpr DXGI_FORMAT DepthFormat = DXGI_FORMAT_D32_FLOAT;
}
