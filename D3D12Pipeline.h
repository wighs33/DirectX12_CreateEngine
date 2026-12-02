#pragma once

#include "D3D12Config.h"

#include <d3d12.h>
#include <d3dcompiler.h>
#include <wrl.h>

#include <string>

class D3D12RootSignature;
class ShaderLibrary;

// 그린 색을 Render Target에 이미 있는 색과 섞는 방법입니다.
enum class BlendMode
{
    // 새 색으로 덮어씁니다.
    Opaque,
    // 알파만큼 새 색이 보이고 나머지는 뒤의 색이 비칩니다.
    AlphaBlend,
    // 새 색을 더합니다. 여러 번 칠한 곳일수록 밝아집니다.
    Additive
};

// 패스마다 다른 설정입니다. 나머지 설정은 모든 PSO가 같습니다.
struct PipelineSettings
{
    // Shader.hlsl에서 실행할 함수의 이름입니다.
    const char* vertexShader = nullptr;
    // 비워 두면 색을 쓰지 않고 깊이만 씁니다.
    const char* pixelShader = nullptr;
    // 그리지 않고 지울 면입니다.
    D3D12_CULL_MODE cullMode = D3D12_CULL_MODE_BACK;
    // 그릴 대상의 한 픽셀에 있는 표본의 수입니다.
    UINT sampleCount = 1;
    // 기울어진 면일수록 깊이를 더 뒤로 미는 배수입니다.
    float slopeScaledDepthBias = 0.0f;
    // 깊이를 견주어 가려진 픽셀을 버릴지와, 그린 픽셀의 깊이를 남길지입니다.
    bool depthTest = true;
    bool depthWrite = true;
    BlendMode blendMode = BlendMode::Opaque;
    // 색을 쓸 대상의 형식입니다. sRGB 형식이면 GPU가 저장할 때 sRGB로 바꿉니다.
    DXGI_FORMAT renderTargetFormat = D3D12Config::SceneTargetFormat;

    // 설정이 같으면 같은 문자열이 되어 이미 만든 PSO를 찾는 열쇠가 됩니다.
    std::string CreateKey() const;
};

// Shader와 그래픽 파이프라인 고정 설정을 PSO 하나로 묶습니다.
class D3D12Pipeline final
{
public:
    D3D12Pipeline() = default;
    ~D3D12Pipeline() = default;

    D3D12Pipeline(const D3D12Pipeline&) = delete;
    D3D12Pipeline& operator=(const D3D12Pipeline&) = delete;

    // shaders가 아직 컴파일하지 않은 함수는 이때 컴파일합니다.
    bool Initialize(
        ID3D12Device* device,
        const D3D12RootSignature& rootSignature,
        const PipelineSettings& settings,
        ShaderLibrary& shaders);

    ID3D12PipelineState* Get() const;

private:
    bool CreatePipelineState(
        ID3D12Device* device,
        const D3D12RootSignature& rootSignature,
        const PipelineSettings& settings,
        ID3DBlob* vertexShader,
        ID3DBlob* pixelShader);

    Microsoft::WRL::ComPtr<ID3D12PipelineState> pipelineState_;
};
