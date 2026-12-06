#pragma once

class EngineGuideWindow;
struct LabReadings;
struct LabShaderValues;

// GPU가 패스마다 쓴 시간을 Timestamp Query로 재어 보여 줍니다. CPU에서 재는 Frame 시간과 달리 GPU가 실제로 일한 시간입니다.
// Pixel Cost를 올려 Pixel Shader를 무겁게 하면 어느 구간이 늘어나는지 볼 수 있습니다.
// 이 스위치로 확인하는 질문 : CPU 병목과 GPU 병목은 어떻게 구분하나요? GPU 시간은 어떻게 재나요?
class GpuTimingSwitch final
{
public:
    GpuTimingSwitch() = delete;

    static void Draw(
        LabShaderValues& values,
        const LabReadings& readings,
        EngineGuideWindow& guideWindow);
};
