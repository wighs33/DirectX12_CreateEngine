#pragma once

#include "D3D12Config.h"
#include "LabValues.h"

#include <d3d12.h>
#include <wrl.h>

#include <array>

// GPU가 명령을 실행하다 지나간 시각을 찍어 구간마다 걸린 시간을 잽니다.
// 결과는 GPU가 그 Frame을 다 끝낸 뒤에야 읽을 수 있으므로, 같은 Frame 칸을 다시 쓰기 직전에 읽습니다.
class GpuTimer final
{
public:
    // 한 Frame에 찍을 수 있는 시각의 수입니다.
    static constexpr UINT MaxMarks = 12;

    GpuTimer() = default;
    ~GpuTimer() = default;

    GpuTimer(const GpuTimer&) = delete;
    GpuTimer& operator=(const GpuTimer&) = delete;

    bool Initialize(ID3D12Device* device, ID3D12CommandQueue* commandQueue);

    // 이 Frame 칸이 지난번에 잰 결과를 readings에 적고 새로 잴 준비를 합니다.
    // Fence로 그 Frame의 GPU 작업이 끝난 것을 확인한 뒤에 부릅니다.
    void BeginFrame(UINT frameIndex, LabReadings& readings);

    // GPU가 이 명령에 닿은 시각을 찍습니다. name은 바로 앞 시각부터 여기까지의 구간 이름입니다.
    void Mark(ID3D12GraphicsCommandList* commandList, const char* name);

    // 찍은 시각을 CPU가 읽을 수 있는 Buffer로 옮기는 명령을 기록합니다.
    void EndFrame(ID3D12GraphicsCommandList* commandList);

private:
    static constexpr UINT FrameCount = D3D12Config::FrameCount;

    Microsoft::WRL::ComPtr<ID3D12QueryHeap> queryHeap_;
    Microsoft::WRL::ComPtr<ID3D12Resource> readbackBuffer_;
    // GPU 시계가 1초에 몇 번 째깍이는지입니다.
    UINT64 frequency_ = 0;

    UINT frameIndex_ = 0;
    UINT markCount_ = 0;
    std::array<std::array<const char*, MaxMarks>, FrameCount> names_{};
    std::array<UINT, FrameCount> recordedCounts_{};
};
