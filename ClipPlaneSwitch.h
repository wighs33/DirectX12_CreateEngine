#pragma once

class Camera;
class EngineGuideWindow;

// 카메라의 가까운 면과 먼 면을 정합니다. 이 사이만 그리고, 깊이 버퍼는 이 사이를 0~1로 나눠 담습니다.
// 원근 투영의 깊이 값은 거리의 역수에 비례해 가까운 면 근처에 몰리므로, 가까운 면을 너무 당기면 조금만 멀어져도
// 옷과 살처럼 가까이 겹친 면의 앞뒤가 픽셀마다 뒤바뀝니다.
// 이 스위치로 확인하는 질문 : Z-fighting은 왜 생기나요? near 값을 줄이면 왜 더 심해지나요?
class ClipPlaneSwitch final
{
public:
    void Draw(EngineGuideWindow& guideWindow);

    // Frame마다 그리기 전에 카메라에 넣습니다.
    void Apply(Camera& camera) const;
    void Reset();

private:
    float nearPlane_ = 0.1f;
    float farPlane_ = 100.0f;
};
