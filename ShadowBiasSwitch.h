#pragma once

class EngineGuideWindow;
struct LabRenderState;
struct LabShaderValues;

// 그림자 맵에 깊이를 쓸 때 표면을 빛의 반대쪽과 안쪽으로 조금 밀어내는 정도를 바꿉니다.
// 0이면 표면이 자기 그림자에 가려 줄무늬로 얼룩지고, 너무 크면 그림자가 물체에서 떨어져 뜹니다.
// 이 스위치로 확인하는 질문 : 섀도 아크네는 왜 생기고 어떻게 고치나요? 바이어스가 크면 어떤 문제가 생기나요?
class ShadowBiasSwitch final
{
public:
    ShadowBiasSwitch() = delete;

    static void Draw(
        LabRenderState& state,
        LabShaderValues& values,
        EngineGuideWindow& guideWindow);
};
