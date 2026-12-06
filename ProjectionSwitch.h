#pragma once

class Camera;
class EngineGuideWindow;

// 원근 투영과 직교 투영을 바꿉니다. 원근은 멀수록 작게 그리고, 직교는 거리와 상관없이 같은 크기로 그립니다.
// 원근 투영 행렬은 거리를 w에 담아 두고, GPU가 x와 y를 w로 나눌 때 멀수록 작아집니다.
// 이 스위치로 확인하는 질문 : 원근 투영 행렬은 무엇을 하나요? w로 나누는 이유는? 직교 투영은 언제 쓰나요?
class ProjectionSwitch final
{
public:
    void Draw(EngineGuideWindow& guideWindow);

    // Frame마다 그리기 전에 카메라에 넣습니다.
    void Apply(Camera& camera) const;
    void Reset();

private:
    bool isOrthographic_ = false;
    float fieldOfViewDegrees_ = 45.0f;
    // 직교 투영으로 화면 세로에 담을 길이입니다.
    float orthographicHeight_ = 5.0f;
};
