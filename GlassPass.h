#pragma once

#include "D3D12Pipeline.h"

#include <DirectXMath.h>

class Mesh;
struct LabRenderState;
struct RenderPassContext;

// 실험실이 세우는 반투명 유리판 세 장입니다.
// 뒤의 색과 섞는 순서와 깊이 기록 여부에 따라 겹친 곳의 색이 달라집니다.
class GlassPass final
{
public:
    GlassPass() = delete;

    // 실험실 설정에 맞는 PSO 설정입니다. PSO를 미리 만들어 둘 때도 씁니다.
    static PipelineSettings CreatePipelineSettings(const LabRenderState& lab);

    // 불투명한 것을 모두 그린 뒤 부릅니다. 정렬을 켜면 카메라에서 먼 판부터 그립니다.
    static void Draw(
        const RenderPassContext& context,
        const Mesh& planeMesh,
        const DirectX::XMFLOAT3& cameraPosition);
};
