#pragma once

#include <d3d12.h>
#include <d3dcompiler.h>
#include <wrl.h>

#include <cstdint>
#include <string>
#include <unordered_map>

// 초원을 그리는 PSO입니다. 화면에 그리는 것과 그림자 맵에 깊이만 쓰는 것이 있습니다.
enum class MeadowPipeline
{
    Terrain,
    DistantRing,
    Bark,
    Grass,
    Flower,
    Leaf,
    Brick,
    Flag,
    Sky,
    Water,
    // 물 시뮬레이션이 채운 수면 격자와, 그 입자를 점으로 그린 것입니다.
    FluidSurface,
    FluidParticles,
    ShadowMesh,
    ShadowLeaf,
    ShadowBrick,
    Count
};

// 초원의 Root Signature에 적은 칸의 순서입니다. Meadow.hlsl의 register와 짝입니다.
enum class MeadowRootParameter : UINT
{
    // b0 : 패스마다 바뀌는 행렬과 해, 하늘의 색.
    Frame,
    // b1 : 그리기마다 바꾸는 값 8개.
    Draw,
    // t0 : Mesh의 정점(Structured Buffer)
    Vertices,
    // t1 : 인스턴스 값(Byte Address Buffer)
    Instances,
    // t2~t4 : 높이, 종류, 색 지도.
    HeightMap,
    KindMap,
    ColorMap,
    // t5 : 해에서 본 깊이, t6 : 엔진의 빛에서 본 깊이.
    SunShadowMap,
    EngineShadowMap,
    // t7 : 물 시뮬레이션의 수면 격자, t8 : 그 입자(Structured Buffer).
    FluidSurface,
    FluidParticles,
    Count
};

// 초원만 쓰는 Root Signature와 PSO를 만들고 보관합니다. 엔진의 PipelineCache와 따로 둡니다.
// 정점을 Vertex Shader가 직접 읽으므로 Input Layout이 없습니다.
// 웹 원본은 반시계 방향으로 도는 면이 앞면이므로 모든 PSO가 FrontCounterClockwise를 켭니다.
class MeadowPipelines final
{
public:
    // Draw 칸에 바로 담는 32비트 값의 수입니다.
    static constexpr UINT DrawValueCount = 8;

    MeadowPipelines() = default;
    ~MeadowPipelines() = default;

    MeadowPipelines(const MeadowPipelines&) = delete;
    MeadowPipelines& operator=(const MeadowPipelines&) = delete;

    bool Initialize(ID3D12Device* device);

    ID3D12RootSignature* GetRootSignature() const;

    // 표본 수와 Render Target 형식에 맞는 PSO입니다. 처음 찾을 때 Shader를 컴파일해 만듭니다.
    // 그림자 PSO는 표본 하나에 색 없이 깊이만 쓰므로 두 값을 보지 않습니다.
    ID3D12PipelineState* Get(
        MeadowPipeline pipeline,
        UINT sampleCount,
        DXGI_FORMAT renderTargetFormat);

private:
    // PSO 하나의 설정입니다.
    struct Description
    {
        const char* vertexShader = nullptr;
        // 비워 두면 깊이만 씁니다.
        const char* pixelShader = nullptr;
        D3D12_CULL_MODE cullMode = D3D12_CULL_MODE_BACK;
        // 알파를 MSAA 표본의 수로 바꿔, 잎과 꽃의 가장자리를 정렬 없이 부드럽게 합니다.
        bool alphaToCoverage = false;
        bool alphaBlend = false;
        bool depthWrite = true;
        D3D12_COMPARISON_FUNC depthFunction = D3D12_COMPARISON_FUNC_LESS;
        INT depthBias = 0;
        float slopeScaledDepthBias = 0.0f;
        bool isShadow = false;
    };

    static Description Describe(MeadowPipeline pipeline);

    bool CreateRootSignature(ID3D12Device* device);
    ID3DBlob* GetShader(const char* entryPoint, const char* target);
    Microsoft::WRL::ComPtr<ID3D12PipelineState> CreatePipelineState(
        const Description& description,
        UINT sampleCount,
        DXGI_FORMAT renderTargetFormat);

    ID3D12Device* device_ = nullptr;
    Microsoft::WRL::ComPtr<ID3D12RootSignature> rootSignature_;
    std::unordered_map<std::string, Microsoft::WRL::ComPtr<ID3DBlob>> shaders_;
    std::unordered_map<std::uint64_t, Microsoft::WRL::ComPtr<ID3D12PipelineState>> pipelines_;
};
