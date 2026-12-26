#pragma once

#include <DirectXMath.h>

// 물을 입자로 흘리는 구간의 틀입니다. 초원 위의 한 점(가운데)과 물이 흐르는 방향(u 축)으로 정합니다.
// 구간 좌표 (u, v)에서 u는 하류 쪽이고 v는 u에 수직입니다. 높이는 초원의 y를 그대로 씁니다.
class FluidSection final
{
public:
    FluidSection() = default;
    // direction은 길이가 1이 아니어도 됩니다.
    FluidSection(const DirectX::XMFLOAT2& center, const DirectX::XMFLOAT2& direction);

    // 구간 좌표 (u, v)를 초원의 (x, z)로 바꿉니다.
    DirectX::XMFLOAT2 ToMeadow(float u, float v) const;
    // 초원의 (x, z)를 구간 좌표 (u, v)로 바꿉니다.
    DirectX::XMFLOAT2 ToLocal(float x, float z) const;
    // 초원의 방향 (x, z)를 구간의 방향 (u, v)로 돌립니다.
    DirectX::XMFLOAT2 ToLocalDirection(float x, float z) const;

    const DirectX::XMFLOAT2& GetCenter() const;
    // u 축이 초원에서 가리키는 방향(x, z)입니다. v 축은 (-axis.y, axis.x)입니다.
    const DirectX::XMFLOAT2& GetAxis() const;

private:
    DirectX::XMFLOAT2 center_{ 0.0f, 0.0f };
    DirectX::XMFLOAT2 axis_{ 1.0f, 0.0f };
};
