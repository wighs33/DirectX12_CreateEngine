#pragma once

#include "D3D12Pipeline.h"

#include <cstdint>

class Mesh;
struct LabRenderState;
struct RenderPassContext;

// 실험실이 장면 뒤쪽에 늘어놓는 큐브 밭입니다.
// 같은 큐브를 인스턴싱으로 한 번에 그리거나, 큐브마다 그리기 명령을 하나씩 기록합니다.
class CubeFieldPass final
{
public:
    // 실험실 설정에 맞는 PSO 설정입니다. PSO를 미리 만들어 둘 때도 씁니다.
    static PipelineSettings CreatePipelineSettings(const LabRenderState& lab);

    // 큐브 하나의 Mesh로 한 변 lab.cubeFieldSide개의 격자를 그립니다.
    void Draw(const RenderPassContext& context, const Mesh& cubeMesh);

    // 지난 Draw가 명령을 기록하는 데 CPU가 쓴 시간과 그리기 명령의 수입니다.
    float GetRecordMilliseconds() const;
    std::uint32_t GetDrawCallCount() const;

private:
    float recordMilliseconds_ = 0.0f;
    std::uint32_t drawCallCount_ = 0;
};
