#pragma once

#include "ImageLoader.h"

#include <Windows.h>

#include <vector>

// 이미지를 가로세로 절반씩 줄인 그림을 1x1이 될 때까지 만듭니다. 이 묶음이 밉맵입니다.
// 멀리 있어 작게 보이는 면은 작은 그림을 읽어, 큰 그림의 픽셀을 건너뛰며 생기는 자글거림을 막습니다.
class MipChainBuilder final
{
public:
    MipChainBuilder() = delete;

    // 0단계는 image 그대로이고 다음 단계마다 이웃한 네 픽셀을 평균합니다.
    static std::vector<ImageData> Build(const ImageData& image);

    // 1x1까지 절반씩 줄이면 몇 단계가 되는지 셉니다.
    static UINT CountLevels(UINT width, UINT height);

private:
    // 색은 sRGB로 저장되어 있으므로 선형 색으로 바꿔 평균한 뒤 다시 sRGB로 저장합니다.
    // 그대로 평균하면 밝은 곳과 어두운 곳이 섞인 무늬가 멀어질수록 어두워집니다.
    static ImageData Downsample(const ImageData& source);
};
