#pragma once

class EngineGuideWindow;
class ResourceManager;
class Scene;
struct LabShaderValues;

// 밉맵을 끄고 켜거나, GPU가 고른 밉맵 단계를 색으로 봅니다.
// 밉맵이 없으면 멀리 있는 바닥에서 한 픽셀이 Texture의 여러 칸을 건너뛰어 무늬가 자글거립니다.
// 이 스위치로 확인하는 질문 : 밉맵은 무엇을 해결하나요? 메모리는 얼마나 더 쓰나요? GPU는 단계를 어떻게 고르나요?
class MipmapSwitch final
{
public:
    MipmapSwitch() = delete;

    // 넓은 체크무늬 바닥을 장면에 더하는 버튼도 함께 그립니다.
    static void Draw(
        LabShaderValues& values,
        Scene& scene,
        ResourceManager& resourceManager,
        EngineGuideWindow& guideWindow);

private:
    static void AddCheckerFloor(Scene& scene, ResourceManager& resourceManager);
};
