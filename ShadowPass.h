#pragma once

#include "D3D12Pipeline.h"

struct LabRenderState;
struct RenderPassContext;

// 빛에서 본 장면의 깊이만 그림자 맵에 그립니다.
class ShadowPass final
{
public:
    ShadowPass() = delete;

    // 실험실 설정에 맞는 PSO 설정입니다. PSO를 미리 만들어 둘 때도 씁니다.
    static PipelineSettings CreatePipelineSettings(const LabRenderState& lab);

    // context에는 카메라가 아니라 빛의 시야에 들어온 물체를 담아 부릅니다.
    static void Draw(const RenderPassContext& context);
};
