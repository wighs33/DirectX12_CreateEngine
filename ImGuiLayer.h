#pragma once

#include "ImGuiDescriptorAllocator.h"

#include <d3d12.h>

#include <cstdint>

class D3D12CommandContext;
struct ImGui_ImplDX12_InitInfo;

// ImGui Context와 Win32/DirectX 12 Backend의 수명을 관리합니다.
class ImGuiLayer final
{
public:
    ImGuiLayer() = default;
    ~ImGuiLayer() = default;

    ImGuiLayer(const ImGuiLayer&) = delete;
    ImGuiLayer& operator=(const ImGuiLayer&) = delete;

    bool Initialize(
        ID3D12Device* device,
        D3D12CommandContext& commandContext,
        HWND window);

    // 창으로 들어온 메시지를 ImGui에 전달합니다. ImGui가 처리했으면 true를 반환합니다.
    static bool HandleMessage(
        HWND window,
        UINT message,
        WPARAM wParam,
        LPARAM lParam);

    // GPU가 제출된 ImGui Draw를 모두 끝낸 뒤 Backend와 Context를 해제합니다.
    void Shutdown(D3D12CommandContext& commandContext);

    void BeginFrame();

    // 현재 연결된 Render Target 위에 이번 Frame의 ImGui를 그립니다.
    void Render(ID3D12GraphicsCommandList* commandList);

    // GPU Texture 하나를 ImGui 창에 그릴 수 있게 ImGui의 Heap에 SRV를 만들고 ImGui::Image에 넘길 값을 돌려줍니다.
    // 칸은 처음에 한 번만 빌리고 그 뒤로는 고쳐 씁니다. GPU가 이전 SRV를 다 쓴 뒤에만 부릅니다.
    std::uint64_t ShowTexture(
        ID3D12Device* device,
        ID3D12Resource* resource,
        const D3D12_SHADER_RESOURCE_VIEW_DESC& description);

private:
    // Backend가 칸이 필요하거나 다 썼을 때 부르는 함수입니다.
    static void AllocateDescriptor(
        ImGui_ImplDX12_InitInfo* information,
        D3D12_CPU_DESCRIPTOR_HANDLE* cpuHandle,
        D3D12_GPU_DESCRIPTOR_HANDLE* gpuHandle);
    static void FreeDescriptor(
        ImGui_ImplDX12_InitInfo* information,
        D3D12_CPU_DESCRIPTOR_HANDLE cpuHandle,
        D3D12_GPU_DESCRIPTOR_HANDLE gpuHandle);

    ImGuiDescriptorAllocator descriptorAllocator_;
    bool isInitialized_ = false;

    D3D12_CPU_DESCRIPTOR_HANDLE previewCpuHandle_{};
    D3D12_GPU_DESCRIPTOR_HANDLE previewGpuHandle_{};
    bool hasPreviewSlot_ = false;
};
