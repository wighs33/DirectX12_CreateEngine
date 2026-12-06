#pragma once

class EngineGuideWindow;
struct LabShaderValues;

// Texture를 읽을 때 칸 사이를 섞는 방법을 고릅니다.
// Point는 가장 가까운 한 칸, Bilinear는 네 칸, Trilinear는 두 밉맵 단계까지 섞고, Anisotropic은 비스듬한 방향으로 여러 번 읽습니다.
// 이 스위치로 확인하는 질문 : Bilinear, Trilinear, Anisotropic 필터링은 무엇이 다른가요?
class TextureFilterSwitch final
{
public:
    TextureFilterSwitch() = delete;

    static void Draw(LabShaderValues& values, EngineGuideWindow& guideWindow);
};
