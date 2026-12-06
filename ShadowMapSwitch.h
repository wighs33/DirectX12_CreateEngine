#pragma once

class EngineGuideWindow;
struct LabReadings;
struct LabRenderState;
struct LabShaderValues;

// 그림자 맵 한 변의 칸 수와 가장자리를 섞는 PCF를 바꾸고, 빛에서 본 깊이를 그대로 보여 줍니다.
// 칸이 적으면 그림자 가장자리가 계단이 되고, PCF는 이웃한 자리에서 견준 결과를 평균해 계단을 흐립니다.
// 이 스위치로 확인하는 질문 : 섀도 매핑은 어떻게 동작하나요? 해상도와 PCF는 무엇을 바꾸나요?
class ShadowMapSwitch final
{
public:
    ShadowMapSwitch() = delete;

    static void Draw(
        LabRenderState& state,
        LabShaderValues& values,
        const LabReadings& readings,
        EngineGuideWindow& guideWindow);
};
