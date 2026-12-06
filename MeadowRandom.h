#pragma once

#include <cstdint>

// 초원을 만들 때 쓰는 난수입니다. 같은 씨앗이면 웹 원본(JavaScript)과 같은 순서로 같은 수가 나옵니다.
// 나무 한 그루, 풀밭 한 겹처럼 물체마다 씨앗을 따로 두어, 하나를 고쳐도 다른 물체의 모양은 그대로입니다.
class MeadowRandom final
{
public:
    explicit MeadowRandom(std::uint32_t seed);

    // 0 이상 1 미만의 수를 돌려줍니다. 32비트 정수만 섞는 Mulberry32 방식입니다.
    double Next();

private:
    std::uint32_t state_ = 0;
};
