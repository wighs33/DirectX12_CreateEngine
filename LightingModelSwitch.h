#pragma once

class EngineGuideWindow;
struct LabShaderValues;

// 빛을 받는 정도를 색으로 바꾸는 식을 고릅니다. 엔진의 툰 셰이딩과 교과서의 조명 모델을 같은 장면에서 견줍니다.
// Lambert는 빛과 노멀이 이루는 각의 cos만큼 밝고, Half Lambert는 그늘도 완전히 어두워지지 않게 하며, Blinn-Phong은 반사광을 더합니다.
// 이 스위치로 확인하는 질문 : Lambert와 Blinn-Phong은 무엇이 다른가요? Half Lambert는 왜 쓰나요? 툰 셰이딩은 어떻게 만드나요?
class LightingModelSwitch final
{
public:
    LightingModelSwitch() = delete;

    static void Draw(LabShaderValues& values, EngineGuideWindow& guideWindow);
};
