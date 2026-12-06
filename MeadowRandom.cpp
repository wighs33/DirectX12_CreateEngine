#include "MeadowRandom.h"

MeadowRandom::MeadowRandom(std::uint32_t seed)
    : state_(seed)
{
}

double MeadowRandom::Next()
{
    // JavaScript의 비트 연산은 32비트 정수로 하므로, 부호 없는 32비트 정수의 넘침과 결과가 같습니다.
    state_ += 0x6D2B79F5u;
    std::uint32_t value = state_;
    value = (value ^ (value >> 15)) * (value | 1u);
    value ^= value + (value ^ (value >> 7)) * (value | 61u);
    return static_cast<double>(value ^ (value >> 14)) / 4294967296.0;
}
