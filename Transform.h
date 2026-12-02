#pragma once

#include <DirectXMath.h>

#include <cstdint>

// 크기, 회전, 위치 행렬을 곱하는 순서입니다. 정점에 먼저 적용하는 것부터 적습니다.
enum class TransformOrder : std::uint32_t
{
    ScaleRotateTranslate,
    TranslateRotateScale,
    RotateTranslateScale
};

// Render Object의 위치, 회전, 크기를 보관하고 Object Space를 World Space로 바꾸는 Matrix를 제공합니다.
class Transform final
{
public:
    Transform();

    void SetPosition(float x, float y, float z);
    void SetRotation(float x, float y, float z);
    void SetScale(float x, float y, float z);

    const DirectX::XMFLOAT3& GetPosition() const;
    const DirectX::XMFLOAT3& GetRotation() const;
    const DirectX::XMFLOAT3& GetScale() const;

    DirectX::XMMATRIX GetWorldMatrix() const;

    // 실험실에서 곱하는 순서를 바꿔 볼 때 씁니다. 엔진은 늘 크기 -> 회전 -> 위치입니다.
    DirectX::XMMATRIX GetWorldMatrix(TransformOrder order) const;

private:
    DirectX::XMFLOAT3 position_;
    DirectX::XMFLOAT3 rotation_;
    DirectX::XMFLOAT3 scale_;
};
