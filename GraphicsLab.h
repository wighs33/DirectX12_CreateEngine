#pragma once

#include "ClipPlaneSwitch.h"
#include "LabValues.h"
#include "MsaaSwitch.h"
#include "ProjectionSwitch.h"

#include <d3d12.h>

#include <vector>

class Camera;
class EngineGuideWindow;
class ResourceManager;
class Scene;

// 면접에서 자주 묻는 그래픽스 개념을 하나씩 켜고 끄며 화면으로 확인하는 창입니다.
// 스위치마다 클래스가 하나씩 있고, 모든 스위치 옆에 설명을 여는 물음표가 있습니다.
// 모든 값의 기본은 실험실이 없을 때의 엔진과 같습니다.
class GraphicsLab final
{
public:
    GraphicsLab() = default;
    ~GraphicsLab() = default;

    GraphicsLab(const GraphicsLab&) = delete;
    GraphicsLab& operator=(const GraphicsLab&) = delete;

    // 이 GPU가 지원하는 MSAA 표본 수를 알아 둡니다.
    void Initialize(ID3D12Device* device);

    // 창이 열려 있을 때만 스위치를 그립니다. 컬링 시야를 고정했으면 창이 닫혀도 그 시야의 모서리를 그립니다.
    void Draw(
        EngineGuideWindow& guideWindow,
        const LabReadings& readings,
        Scene& scene,
        ResourceManager& resourceManager,
        const Camera& camera,
        const D3D12_VIEWPORT& viewport);

    void Toggle();
    bool IsOpen() const;

    // 투영과 클립 평면 스위치의 값을 카메라에 넣습니다. Frame마다 그리기 전에 부릅니다.
    void ApplyToCamera(Camera& camera) const;

    const LabRenderState& GetRenderState() const;
    const LabShaderValues& GetShaderValues() const;

    // 한 번만 처리할 요청을 꺼내고 비웁니다.
    LabRequests TakeRequests();

    const std::vector<UINT>& GetSupportedSampleCounts() const;

private:
    // 모든 스위치를 엔진의 기본값으로 되돌립니다.
    void Reset();

    void DrawSwitches(
        EngineGuideWindow& guideWindow,
        const LabReadings& readings,
        Scene& scene,
        ResourceManager& resourceManager,
        const Camera& camera);

    LabRenderState renderState_;
    LabShaderValues shaderValues_;
    LabRequests requests_;

    // 값을 스스로 들고 있는 스위치입니다. 나머지는 위의 값을 바로 고칩니다.
    ProjectionSwitch projection_;
    ClipPlaneSwitch clipPlanes_;
    MsaaSwitch msaa_;

    bool isOpen_ = false;
};
