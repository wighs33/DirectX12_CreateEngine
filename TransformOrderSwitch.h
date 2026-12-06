#pragma once

class EngineGuideWindow;
struct LabRenderState;

// 물체의 크기(S), 회전(R), 위치(T) 행렬을 곱하는 순서를 바꿉니다. 행렬 곱은 순서를 바꾸면 결과가 달라집니다.
// 엔진은 정점에 크기, 회전, 위치 순서로 적용해 물체가 제자리에서 돌고 커진 뒤 옮겨집니다.
// 이 스위치로 확인하는 질문 : 월드 행렬은 왜 S, R, T 순서로 곱하나요? 순서를 바꾸면 어떻게 되나요?
class TransformOrderSwitch final
{
public:
    TransformOrderSwitch() = delete;

    static void Draw(LabRenderState& state, EngineGuideWindow& guideWindow);
};
