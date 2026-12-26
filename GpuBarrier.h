#pragma once

#include <d3d12.h>

// 자원의 쓰임이 바뀐다고 GPU에 알립니다. 앞선 쓰기가 끝난 뒤에 다음 쓰임이 시작됩니다.
class GpuBarrier final
{
public:
    GpuBarrier() = delete;

    static void Transition(
        ID3D12GraphicsCommandList* commandList,
        ID3D12Resource* resource,
        D3D12_RESOURCE_STATES stateBefore,
        D3D12_RESOURCE_STATES stateAfter);

    // 같은 UAV를 이어서 쓰는 두 Dispatch 사이에 둡니다. 앞 Dispatch가 다 쓴 뒤에 다음 Dispatch가 읽습니다.
    static void Unordered(ID3D12GraphicsCommandList* commandList);
};
