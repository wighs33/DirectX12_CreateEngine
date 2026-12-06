#pragma once

#include <array>
#include <vector>

// 초원의 땅과 나무 모양을 만드는 노이즈와 작은 계산입니다.
// 웹 원본과 같은 값이 나오도록 double로 계산하고, 섞는 표도 같은 씨앗으로 만듭니다.
class MeadowNoise final
{
public:
    using Point2 = std::array<double, 2>;

    MeadowNoise() = delete;

    // 정수 격자의 기울기를 섞는 Perlin 노이즈입니다. 대략 -0.9 ~ 0.9 사이입니다.
    static double Perlin(double x, double z);
    // 촘촘한 노이즈를 절반 세기로 겹쳐, 큰 굴곡 위에 잔 굴곡이 얹히게 합니다.
    static double Fractal(double x, double z, int octaves = 4);

    static double Clamp(double value, double low, double high);
    static double Lerp(double from, double to, double amount);
    // edge0에서 edge1로 갈 때 0에서 1로 부드럽게 바뀝니다. edge0이 더 커도 됩니다.
    static double SmoothStep(double edge0, double edge1, double value);
    // 가운데가 1이고 radius만큼 떨어지면 약 0.37이 되는 언덕 모양입니다.
    static double Bump(double x, double z, double radius);
    // 점 (x, z)에서 꺾은선까지 가장 가까운 거리입니다.
    static double DistanceToPath(double x, double z, const std::vector<Point2>& path);
};
