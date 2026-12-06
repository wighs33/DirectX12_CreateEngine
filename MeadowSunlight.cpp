#include "MeadowSunlight.h"

#include "MeadowSpace.h"

#include <algorithm>
#include <cmath>

namespace
{
    // 노을(앞)에서 한낮(뒤)으로 섞을 두 색입니다.
    struct ColorPair
    {
        DirectX::XMFLOAT3 low;
        DirectX::XMFLOAT3 high;
    };

    constexpr ColorPair SunColors{ { 1.25f, 0.8f, 0.52f }, { 1.16f, 1.03f, 0.86f } };
    constexpr ColorPair SkyColors{ { 0.52f, 0.58f, 0.82f }, { 0.6f, 0.72f, 0.95f } };
    constexpr ColorPair ZenithColors{ { 0.3f, 0.42f, 0.74f }, { 0.33f, 0.56f, 0.9f } };
    constexpr ColorPair HorizonColors{ { 0.96f, 0.8f, 0.7f }, { 0.8f, 0.88f, 0.95f } };
    constexpr ColorPair AirColors{ { 0.88f, 0.78f, 0.76f }, { 0.72f, 0.82f, 0.93f } };

    // 해의 높이가 4도일 때 노을, 30도일 때 한낮입니다.
    constexpr float SunsetDegrees = 4.0f;
    constexpr float NoonDegrees = 30.0f;

    DirectX::XMFLOAT3 Mix(const ColorPair& pair, float amount)
    {
        return DirectX::XMFLOAT3(
            pair.low.x + (pair.high.x - pair.low.x) * amount,
            pair.low.y + (pair.high.y - pair.low.y) * amount,
            pair.low.z + (pair.high.z - pair.low.z) * amount);
    }
}

MeadowSunlight MeadowSunlight::FromEngineLight(const DirectX::XMFLOAT3& engineLightDirection)
{
    const DirectX::XMFLOAT3 towardSun(
        -engineLightDirection.x,
        -engineLightDirection.y,
        -engineLightDirection.z);

    const DirectX::XMFLOAT3 meadowTowardSun = MeadowSpace::ToMeadowDirection(towardSun);

    MeadowSunlight sunlight;
    DirectX::XMStoreFloat3(
        &sunlight.direction,
        DirectX::XMVector3Normalize(DirectX::XMLoadFloat3(&meadowTowardSun)));

    const float elevationDegrees =
        DirectX::XMConvertToDegrees(std::asin(std::clamp(sunlight.direction.y, -1.0f, 1.0f)));
    const float t = std::clamp(
        (elevationDegrees - SunsetDegrees) / (NoonDegrees - SunsetDegrees),
        0.0f,
        1.0f);
    const float amount = t * t * (3.0f - 2.0f * t);

    sunlight.sunColor = Mix(SunColors, amount);
    sunlight.skyColor = Mix(SkyColors, amount);
    sunlight.zenithColor = Mix(ZenithColors, amount);
    sunlight.horizonColor = Mix(HorizonColors, amount);
    sunlight.airColor = Mix(AirColors, amount);
    return sunlight;
}
