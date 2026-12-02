#include "MipChainBuilder.h"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <utility>

namespace
{
    // 선형 색을 sRGB 값으로 되돌릴 때 쓰는 표의 칸 수입니다. 어두운 곳의 계단이 1단계보다 작게 촘촘히 둡니다.
    constexpr std::size_t LinearTableSize = 8192;

    float ToLinear(float srgb)
    {
        return srgb <= 0.04045f
            ? srgb / 12.92f
            : std::pow((srgb + 0.055f) / 1.055f, 2.4f);
    }

    float ToSrgb(float linear)
    {
        return linear <= 0.0031308f
            ? linear * 12.92f
            : 1.055f * std::pow(linear, 1.0f / 2.4f) - 0.055f;
    }

    // 픽셀마다 pow를 부르지 않도록 두 방향의 변환을 표로 만들어 둡니다.
    const std::array<float, 256>& GetSrgbToLinearTable()
    {
        static const std::array<float, 256> table = []()
        {
            std::array<float, 256> values{};
            for (std::size_t index = 0; index < values.size(); ++index)
            {
                values[index] = ToLinear(static_cast<float>(index) / 255.0f);
            }
            return values;
        }();
        return table;
    }

    const std::array<std::uint8_t, LinearTableSize>& GetLinearToSrgbTable()
    {
        static const std::array<std::uint8_t, LinearTableSize> table = []()
        {
            std::array<std::uint8_t, LinearTableSize> values{};
            for (std::size_t index = 0; index < values.size(); ++index)
            {
                const float linear =
                    static_cast<float>(index) / static_cast<float>(LinearTableSize - 1);
                values[index] = static_cast<std::uint8_t>(
                    std::lround(ToSrgb(linear) * 255.0f));
            }
            return values;
        }();
        return table;
    }
}

std::vector<ImageData> MipChainBuilder::Build(const ImageData& image)
{
    std::vector<ImageData> levels;
    levels.reserve(CountLevels(image.width, image.height));
    levels.push_back(image);
    while (levels.back().width > 1 || levels.back().height > 1)
    {
        ImageData nextLevel = Downsample(levels.back());
        levels.push_back(std::move(nextLevel));
    }
    return levels;
}

UINT MipChainBuilder::CountLevels(UINT width, UINT height)
{
    UINT levelCount = 1;
    while (width > 1 || height > 1)
    {
        width = (std::max)(1u, width / 2);
        height = (std::max)(1u, height / 2);
        ++levelCount;
    }
    return levelCount;
}

ImageData MipChainBuilder::Downsample(const ImageData& source)
{
    const std::array<float, 256>& toLinear = GetSrgbToLinearTable();
    const std::array<std::uint8_t, LinearTableSize>& toSrgb = GetLinearToSrgbTable();

    ImageData target;
    target.width = (std::max)(1u, source.width / 2);
    target.height = (std::max)(1u, source.height / 2);
    target.pixels.resize(
        static_cast<std::size_t>(target.width) * target.height * ImageData::BytesPerPixel);

    for (UINT y = 0; y < target.height; ++y)
    {
        for (UINT x = 0; x < target.width; ++x)
        {
            // 원본의 2x2 칸을 읽습니다. 한 변이 1이면 같은 줄을 두 번 읽습니다.
            const UINT left = (std::min)(x * 2, source.width - 1);
            const UINT right = (std::min)(x * 2 + 1, source.width - 1);
            const UINT top = (std::min)(y * 2, source.height - 1);
            const UINT bottom = (std::min)(y * 2 + 1, source.height - 1);
            const std::uint8_t* const corners[4] =
            {
                &source.pixels[(static_cast<std::size_t>(top) * source.width + left) * ImageData::BytesPerPixel],
                &source.pixels[(static_cast<std::size_t>(top) * source.width + right) * ImageData::BytesPerPixel],
                &source.pixels[(static_cast<std::size_t>(bottom) * source.width + left) * ImageData::BytesPerPixel],
                &source.pixels[(static_cast<std::size_t>(bottom) * source.width + right) * ImageData::BytesPerPixel]
            };

            std::uint8_t* const destination =
                &target.pixels[(static_cast<std::size_t>(y) * target.width + x) * ImageData::BytesPerPixel];
            for (UINT channel = 0; channel < 3; ++channel)
            {
                float sum = 0.0f;
                for (const std::uint8_t* corner : corners)
                {
                    sum += toLinear[corner[channel]];
                }
                const std::size_t tableIndex = static_cast<std::size_t>(
                    std::lround(sum * 0.25f * static_cast<float>(LinearTableSize - 1)));
                destination[channel] = toSrgb[(std::min)(tableIndex, LinearTableSize - 1)];
            }

            // 알파는 밝기가 아니라 비율이므로 그대로 평균합니다.
            UINT alphaSum = 0;
            for (const std::uint8_t* corner : corners)
            {
                alphaSum += corner[3];
            }
            destination[3] = static_cast<std::uint8_t>((alphaSum + 2) / 4);
        }
    }
    return target;
}
