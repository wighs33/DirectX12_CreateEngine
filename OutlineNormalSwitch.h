#pragma once

class EngineGuideWindow;
struct LabShaderValues;

// 외곽선을 밀어낼 방향으로, 베이크한 부드러운 방향과 정점의 노멀 중 하나를 고릅니다.
// 각진 모서리는 면마다 노멀이 달라서 정점의 노멀로 밀면 면이 서로 벌어져 외곽선이 갈라집니다.
// 이 스위치로 확인하는 질문 : 뒤집은 껍질 외곽선이 모서리에서 끊기는 이유는 무엇이고 어떻게 고치나요?
class OutlineNormalSwitch final
{
public:
    OutlineNormalSwitch() = delete;

    static void Draw(LabShaderValues& values, EngineGuideWindow& guideWindow);
};
