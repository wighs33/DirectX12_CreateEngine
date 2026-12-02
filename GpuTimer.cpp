#include "GpuTimer.h"

#include "GpuBuffer.h"

#include <cstdio>

bool GpuTimer::Initialize(ID3D12Device* device, ID3D12CommandQueue* commandQueue)
{
    if (device == nullptr || commandQueue == nullptr)
    {
        std::fprintf(stderr, "GpuTimer::Initialize에 유효하지 않은 인자가 전달되었습니다.\n");
        return false;
    }

    // Frame마다 MaxMarks칸씩 나눠 써서, 아직 GPU가 쓰는 칸을 CPU가 건드리지 않게 합니다.
    D3D12_QUERY_HEAP_DESC description{};
    description.Type = D3D12_QUERY_HEAP_TYPE_TIMESTAMP;
    description.Count = FrameCount * MaxMarks;
    description.NodeMask = 0;
    HRESULT result = device->CreateQueryHeap(&description, IID_PPV_ARGS(&queryHeap_));
    if (FAILED(result))
    {
        std::fprintf(
            stderr,
            "Timestamp Query Heap을 만들지 못했습니다. HRESULT: 0x%08X\n",
            static_cast<unsigned int>(result));
        return false;
    }

    result = commandQueue->GetTimestampFrequency(&frequency_);
    if (FAILED(result) || frequency_ == 0)
    {
        std::fprintf(stderr, "GPU 시계의 빠르기를 읽지 못했습니다.\n");
        return false;
    }

    return GpuBuffer::CreateReadback(
        device,
        sizeof(UINT64) * FrameCount * MaxMarks,
        readbackBuffer_);
}

void GpuTimer::BeginFrame(UINT frameIndex, LabReadings& readings)
{
    frameIndex_ = frameIndex;
    markCount_ = 0;

    const UINT count = recordedCounts_[frameIndex];
    if (count < 2)
    {
        return;
    }

    // 이 Frame 칸의 시각만 읽는다고 알려 줍니다.
    const SIZE_T firstByte = sizeof(UINT64) * frameIndex * MaxMarks;
    const D3D12_RANGE readRange{ firstByte, firstByte + sizeof(UINT64) * count };
    void* mappedData = nullptr;
    if (FAILED(readbackBuffer_->Map(0, &readRange, &mappedData)))
    {
        return;
    }

    const UINT64* const ticks =
        static_cast<const UINT64*>(mappedData) + frameIndex * MaxMarks;
    const double millisecondsPerTick = 1000.0 / static_cast<double>(frequency_);
    readings.gpuSections.clear();
    for (UINT mark = 1; mark < count; ++mark)
    {
        const UINT64 elapsed = ticks[mark] >= ticks[mark - 1]
            ? ticks[mark] - ticks[mark - 1]
            : 0;
        readings.gpuSections.push_back(
        {
            names_[frameIndex][mark],
            static_cast<float>(static_cast<double>(elapsed) * millisecondsPerTick)
        });
    }
    const UINT64 total = ticks[count - 1] >= ticks[0] ? ticks[count - 1] - ticks[0] : 0;
    readings.gpuTotalMilliseconds =
        static_cast<float>(static_cast<double>(total) * millisecondsPerTick);

    // CPU는 아무것도 쓰지 않았습니다.
    const D3D12_RANGE writtenRange{ 0, 0 };
    readbackBuffer_->Unmap(0, &writtenRange);
}

void GpuTimer::Mark(ID3D12GraphicsCommandList* commandList, const char* name)
{
    if (markCount_ >= MaxMarks)
    {
        return;
    }

    commandList->EndQuery(
        queryHeap_.Get(),
        D3D12_QUERY_TYPE_TIMESTAMP,
        frameIndex_ * MaxMarks + markCount_);
    names_[frameIndex_][markCount_] = name;
    ++markCount_;
}

void GpuTimer::EndFrame(ID3D12GraphicsCommandList* commandList)
{
    recordedCounts_[frameIndex_] = markCount_;
    if (markCount_ == 0)
    {
        return;
    }

    commandList->ResolveQueryData(
        queryHeap_.Get(),
        D3D12_QUERY_TYPE_TIMESTAMP,
        frameIndex_ * MaxMarks,
        markCount_,
        readbackBuffer_.Get(),
        sizeof(UINT64) * frameIndex_ * MaxMarks);
}
