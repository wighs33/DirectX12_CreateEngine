#pragma once

#include "D3D12Pipeline.h"

struct LabRenderState;
struct RenderPassContext;

// 보이는 물체의 뒷면을 부풀려 테두리를 그립니다.
class OutlinePass final
{
public:
    OutlinePass() = delete;

    // 실험실 설정에 맞는 PSO 설정입니다. PSO를 미리 만들어 둘 때도 씁니다.
    static PipelineSettings CreatePipelineSettings(const LabRenderState& lab);

    // 외곽선을 켠 재질의 조각만 그립니다.
    static void Draw(const RenderPassContext& context);
};
