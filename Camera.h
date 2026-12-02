#pragma once

#include <DirectXMath.h>

// Camera의 위치와 바라볼 지점, 화면 비율을 보관하고 View와 Projection Matrix를 제공합니다.
class Camera final
{
public:
    Camera();

    void SetPosition(float x, float y, float z);
    void SetTarget(float x, float y, float z);
    // 화면의 가로 / 세로 비율입니다.
    void SetAspectRatio(float aspectRatio);

    // 멀수록 작게 보이는 원근 투영입니다. 세로 시야각을 도 단위로 받습니다.
    void SetPerspective(float fieldOfViewDegrees);
    // 거리와 상관없이 같은 크기로 보이는 직교 투영입니다. 화면 세로에 담을 길이를 받습니다.
    void SetOrthographic(float viewHeight);
    // 이보다 가깝거나 먼 것은 그리지 않습니다.
    void SetClipPlanes(float nearPlane, float farPlane);
    void MoveForward(float distance);
    void MoveRight(float distance);
    void Rotate(float yawDelta, float pitchDelta);

    const DirectX::XMFLOAT3& GetPosition() const;
    float GetAspectRatio() const;
    float GetNearPlane() const;
    float GetFarPlane() const;
    bool IsOrthographic() const;
    DirectX::XMVECTOR GetForwardVector() const;
    DirectX::XMMATRIX GetViewMatrix() const;
    DirectX::XMMATRIX GetProjectionMatrix() const;

private:
    void UpdateAnglesFromTarget();
    void UpdateTargetFromAngles();

    DirectX::XMFLOAT3 position_;
    DirectX::XMFLOAT3 target_;
    DirectX::XMFLOAT3 up_;
    float yaw_ = 0.0f;
    float pitch_ = 0.0f;
    float aspectRatio_ = 1.0f;

    float fieldOfViewDegrees_ = 45.0f;
    float nearPlane_ = 0.1f;
    float farPlane_ = 100.0f;
    bool isOrthographic_ = false;
    float orthographicHeight_ = 5.0f;
};
