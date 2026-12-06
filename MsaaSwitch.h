#pragma once

#include <d3d12.h>

#include <vector>

class EngineGuideWindow;
struct LabRenderState;

// 한 픽셀에 표본을 여러 개 두고, 삼각형이 덮은 표본의 비율만큼 색을 섞어 가장자리의 계단을 줄입니다.
// 표본 수를 바꾸면 색과 깊이 Texture를 새로 만들고 PSO도 그 표본 수로 다시 꺼냅니다.
// 이 스위치로 확인하는 질문 : MSAA와 SSAA는 무엇이 다른가요? MSAA는 왜 디퍼드 렌더링과 잘 맞지 않나요?
class MsaaSwitch final
{
public:
    // 이 GPU가 장면의 색 형식과 깊이 형식에서 모두 지원하는 표본 수만 고르게 합니다.
    void Initialize(ID3D12Device* device);

    void Draw(LabRenderState& state, EngineGuideWindow& guideWindow) const;

    const std::vector<UINT>& GetSupportedCounts() const;

private:
    static bool IsSupported(ID3D12Device* device, DXGI_FORMAT format, UINT sampleCount);

    std::vector<UINT> supportedCounts_{ 1 };
};
