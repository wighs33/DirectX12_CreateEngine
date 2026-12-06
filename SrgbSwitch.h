#pragma once

class EngineGuideWindow;
struct LabRenderState;

// 색을 sRGB와 선형 공간 사이에서 바꾸는 두 곳을 따로 끕니다.
// 읽을 때 바꾸지 않으면 Texture가 바랜 듯 밝아지고, 저장할 때 바꾸지 않으면 화면 전체가 어두워집니다.
// 이 스위치로 확인하는 질문 : 감마 보정과 선형 공간 조명은 왜 필요한가요? sRGB 형식은 무엇을 대신해 주나요?
class SrgbSwitch final
{
public:
    SrgbSwitch() = delete;

    static void Draw(LabRenderState& state, EngineGuideWindow& guideWindow);
};
