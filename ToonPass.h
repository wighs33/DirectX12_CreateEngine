#pragma once

#include "D3D12Pipeline.h"

struct LabRenderState;
struct RenderPassContext;

// 보이는 물체를 그림자를 받은 두 단 명암과 림라이트로 그립니다.
class ToonPass final
{
public:
    ToonPass() = delete;

    // 실험실 설정에 맞는 PSO 설정입니다. PSO를 미리 만들어 둘 때도 씁니다.
    static PipelineSettings CreatePipelineSettings(const LabRenderState& lab);

    // 물체의 조각마다 재질의 값과 Texture를 연결해 그립니다.
    static void Draw(const RenderPassContext& context);
};
