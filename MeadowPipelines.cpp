#include "MeadowPipelines.h"

#include "D3D12Config.h"
#include "ShaderCompiler.h"

#include <climits>
#include <cstdio>

using Microsoft::WRL::ComPtr;

namespace
{
    constexpr const wchar_t* ShaderFile = L"Meadow.hlsl";
}

bool MeadowPipelines::Initialize(ID3D12Device* device)
{
    device_ = device;
    return CreateRootSignature(device);
}

ID3D12RootSignature* MeadowPipelines::GetRootSignature() const
{
    return rootSignature_.Get();
}

ID3D12PipelineState* MeadowPipelines::Get(
    MeadowPipeline pipeline,
    UINT sampleCount,
    DXGI_FORMAT renderTargetFormat)
{
    const Description description = Describe(pipeline);
    if (description.isShadow)
    {
        sampleCount = 1;
        renderTargetFormat = DXGI_FORMAT_UNKNOWN;
    }

    // PSO 종류, 표본 수, 형식을 64비트 하나에 담아 열쇠로 씁니다.
    const std::uint64_t key =
        (static_cast<std::uint64_t>(pipeline) << 40) |
        (static_cast<std::uint64_t>(sampleCount) << 32) |
        static_cast<std::uint64_t>(renderTargetFormat);
    const auto found = pipelines_.find(key);
    if (found != pipelines_.end())
    {
        return found->second.Get();
    }

    ComPtr<ID3D12PipelineState> pipelineState =
        CreatePipelineState(description, sampleCount, renderTargetFormat);
    ID3D12PipelineState* const result = pipelineState.Get();
    // 만들지 못한 설정도 담아 두어 Frame마다 다시 컴파일하지 않게 합니다.
    pipelines_.emplace(key, std::move(pipelineState));
    return result;
}

MeadowPipelines::Description MeadowPipelines::Describe(MeadowPipeline pipeline)
{
    Description description;
    switch (pipeline)
    {
    case MeadowPipeline::Terrain:
        description.vertexShader = "VSMeadowMesh";
        description.pixelShader = "PSTerrain";
        break;
    case MeadowPipeline::DistantRing:
        // 먼 산은 가까운 땅과 겹치는 가장자리에서 땅 뒤로 조금 밀어 둡니다.
        description.vertexShader = "VSMeadowMesh";
        description.pixelShader = "PSRing";
        description.depthBias = 4;
        description.slopeScaledDepthBias = 2.0f;
        break;
    case MeadowPipeline::Bark:
        description.vertexShader = "VSMeadowMesh";
        description.pixelShader = "PSBark";
        break;
    case MeadowPipeline::Grass:
        // 풀잎은 얇은 띠라 양면을 모두 그립니다.
        description.vertexShader = "VSGrass";
        description.pixelShader = "PSGrass";
        description.cullMode = D3D12_CULL_MODE_NONE;
        break;
    case MeadowPipeline::Flower:
        description.vertexShader = "VSFlower";
        description.pixelShader = "PSFlower";
        description.cullMode = D3D12_CULL_MODE_NONE;
        description.alphaToCoverage = true;
        break;
    case MeadowPipeline::Leaf:
        description.vertexShader = "VSLeaf";
        description.pixelShader = "PSLeaf";
        description.cullMode = D3D12_CULL_MODE_NONE;
        description.alphaToCoverage = true;
        break;
    case MeadowPipeline::Brick:
        description.vertexShader = "VSBrick";
        description.pixelShader = "PSBrick";
        break;
    case MeadowPipeline::Flag:
        description.vertexShader = "VSFlag";
        description.pixelShader = "PSFlag";
        description.cullMode = D3D12_CULL_MODE_NONE;
        break;
    case MeadowPipeline::Sky:
        // 하늘은 깊이 1.0에 그립니다. 같은 깊이(지우고 아무것도 그리지 않은 곳)도 통과해야 합니다.
        description.vertexShader = "VSSky";
        description.pixelShader = "PSSky";
        description.cullMode = D3D12_CULL_MODE_NONE;
        description.depthWrite = false;
        description.depthFunction = D3D12_COMPARISON_FUNC_LESS_EQUAL;
        break;
    case MeadowPipeline::Water:
        // 물은 반투명하므로 뒤의 색과 섞고, 깊이를 남기지 않습니다.
        description.vertexShader = "VSWater";
        description.pixelShader = "PSWater";
        description.cullMode = D3D12_CULL_MODE_NONE;
        description.alphaBlend = true;
        description.depthWrite = false;
        break;
    case MeadowPipeline::FluidSurface:
        // 수면은 넓은 물처럼 반투명하게 섞고 깊이를 남기지 않습니다.
        description.vertexShader = "VSFluidSurface";
        description.pixelShader = "PSFluidSurface";
        description.cullMode = D3D12_CULL_MODE_NONE;
        description.alphaBlend = true;
        description.depthWrite = false;
        break;
    case MeadowPipeline::FluidParticles:
        description.vertexShader = "VSFluidParticle";
        description.pixelShader = "PSFluidParticle";
        description.cullMode = D3D12_CULL_MODE_NONE;
        break;
    case MeadowPipeline::ShadowMesh:
        description.vertexShader = "VSMeadowMesh";
        description.isShadow = true;
        break;
    case MeadowPipeline::ShadowLeaf:
        description.vertexShader = "VSLeaf";
        description.pixelShader = "PSLeafShadow";
        description.cullMode = D3D12_CULL_MODE_NONE;
        description.isShadow = true;
        break;
    case MeadowPipeline::ShadowBrick:
        description.vertexShader = "VSBrick";
        description.isShadow = true;
        break;
    default:
        break;
    }
    return description;
}

bool MeadowPipelines::CreateRootSignature(ID3D12Device* device)
{
    // 지도와 그림자 맵은 서로 떨어진 칸에 있어 SRV 하나짜리 Table을 따로 둡니다.
    D3D12_DESCRIPTOR_RANGE ranges[5]{};
    for (UINT index = 0; index < _countof(ranges); ++index)
    {
        ranges[index].RangeType = D3D12_DESCRIPTOR_RANGE_TYPE_SRV;
        ranges[index].NumDescriptors = 1;
        ranges[index].BaseShaderRegister = 2 + index;
        ranges[index].RegisterSpace = 0;
        ranges[index].OffsetInDescriptorsFromTableStart = D3D12_DESCRIPTOR_RANGE_OFFSET_APPEND;
    }

    D3D12_ROOT_PARAMETER parameters[static_cast<UINT>(MeadowRootParameter::Count)]{};

    // 풀과 잎의 Vertex Shader도 시간과 해, 지도를 읽으므로 모든 칸을 모든 Shader에 보입니다.
    D3D12_ROOT_PARAMETER& frame = parameters[static_cast<UINT>(MeadowRootParameter::Frame)];
    frame.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    frame.Descriptor.ShaderRegister = 0;
    frame.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_PARAMETER& draw = parameters[static_cast<UINT>(MeadowRootParameter::Draw)];
    draw.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    draw.Constants.ShaderRegister = 1;
    draw.Constants.Num32BitValues = DrawValueCount;
    draw.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // 정점과 인스턴스는 Descriptor 없이 Buffer의 GPU 주소를 바로 넘깁니다.
    D3D12_ROOT_PARAMETER& vertices = parameters[static_cast<UINT>(MeadowRootParameter::Vertices)];
    vertices.ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    vertices.Descriptor.ShaderRegister = 0;
    vertices.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    D3D12_ROOT_PARAMETER& instances = parameters[static_cast<UINT>(MeadowRootParameter::Instances)];
    instances.ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    instances.Descriptor.ShaderRegister = 1;
    instances.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    // 물 시뮬레이션의 Buffer도 Descriptor 없이 GPU 주소를 바로 넘깁니다.
    D3D12_ROOT_PARAMETER& fluidSurface = parameters[static_cast<UINT>(MeadowRootParameter::FluidSurface)];
    fluidSurface.ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    fluidSurface.Descriptor.ShaderRegister = 7;
    fluidSurface.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    D3D12_ROOT_PARAMETER& fluidParticles = parameters[static_cast<UINT>(MeadowRootParameter::FluidParticles)];
    fluidParticles.ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    fluidParticles.Descriptor.ShaderRegister = 8;
    fluidParticles.ShaderVisibility = D3D12_SHADER_VISIBILITY_VERTEX;

    for (UINT index = 0; index < _countof(ranges); ++index)
    {
        D3D12_ROOT_PARAMETER& table =
            parameters[static_cast<UINT>(MeadowRootParameter::HeightMap) + index];
        table.ParameterType = D3D12_ROOT_PARAMETER_TYPE_DESCRIPTOR_TABLE;
        table.DescriptorTable.NumDescriptorRanges = 1;
        table.DescriptorTable.pDescriptorRanges = &ranges[index];
        table.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    }

    D3D12_STATIC_SAMPLER_DESC samplers[3]{};

    // s0 : 그림자 맵의 깊이를 한 칸씩 읽습니다.
    D3D12_STATIC_SAMPLER_DESC& pointSampler = samplers[0];
    pointSampler.Filter = D3D12_FILTER_MIN_MAG_MIP_POINT;
    pointSampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    pointSampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    pointSampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_CLAMP;
    pointSampler.MaxAnisotropy = 1;
    pointSampler.ComparisonFunc = D3D12_COMPARISON_FUNC_ALWAYS;
    pointSampler.BorderColor = D3D12_STATIC_BORDER_COLOR_OPAQUE_WHITE;
    pointSampler.MaxLOD = D3D12_FLOAT32_MAX;
    pointSampler.ShaderRegister = 0;
    pointSampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // s1 : 종류와 색 지도를 이웃한 네 칸과 섞어 읽습니다.
    D3D12_STATIC_SAMPLER_DESC& linearSampler = samplers[1];
    linearSampler = pointSampler;
    linearSampler.Filter = D3D12_FILTER_MIN_MAG_MIP_LINEAR;
    linearSampler.ShaderRegister = 1;

    // s2 : 엔진의 그림자 맵과 견준 결과를 섞습니다. 그림자 맵 밖은 가장 먼 깊이로 봅니다.
    D3D12_STATIC_SAMPLER_DESC& compareSampler = samplers[2];
    compareSampler = pointSampler;
    compareSampler.Filter = D3D12_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
    compareSampler.AddressU = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    compareSampler.AddressV = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    compareSampler.AddressW = D3D12_TEXTURE_ADDRESS_MODE_BORDER;
    compareSampler.ComparisonFunc = D3D12_COMPARISON_FUNC_LESS_EQUAL;
    compareSampler.ShaderRegister = 2;
    compareSampler.ShaderVisibility = D3D12_SHADER_VISIBILITY_PIXEL;

    D3D12_ROOT_SIGNATURE_DESC description{};
    description.NumParameters = _countof(parameters);
    description.pParameters = parameters;
    description.NumStaticSamplers = _countof(samplers);
    description.pStaticSamplers = samplers;
    description.Flags = D3D12_ROOT_SIGNATURE_FLAG_NONE;

    ComPtr<ID3DBlob> serialized;
    ComPtr<ID3DBlob> errors;
    const HRESULT serializeResult = D3D12SerializeRootSignature(
        &description,
        D3D_ROOT_SIGNATURE_VERSION_1,
        &serialized,
        &errors);
    if (FAILED(serializeResult))
    {
        std::fprintf(
            stderr,
            "초원의 Root Signature를 직렬화하지 못했습니다. HRESULT: 0x%08X\n",
            static_cast<unsigned int>(serializeResult));
        if (errors != nullptr)
        {
            std::fwrite(errors->GetBufferPointer(), 1, errors->GetBufferSize(), stderr);
            std::fputc('\n', stderr);
        }
        return false;
    }

    const HRESULT createResult = device->CreateRootSignature(
        0,
        serialized->GetBufferPointer(),
        serialized->GetBufferSize(),
        IID_PPV_ARGS(&rootSignature_));
    if (FAILED(createResult))
    {
        std::fprintf(
            stderr,
            "초원의 Root Signature를 만들지 못했습니다. HRESULT: 0x%08X\n",
            static_cast<unsigned int>(createResult));
        return false;
    }
    return true;
}

ID3DBlob* MeadowPipelines::GetShader(const char* entryPoint, const char* target)
{
    const std::string key = std::string(entryPoint) + "|" + target;
    const auto found = shaders_.find(key);
    if (found != shaders_.end())
    {
        return found->second.Get();
    }

    ComPtr<ID3DBlob> blob;
    if (!ShaderCompiler::Compile(ShaderFile, entryPoint, target, blob))
    {
        return nullptr;
    }
    ID3DBlob* const result = blob.Get();
    shaders_.emplace(key, std::move(blob));
    return result;
}

ComPtr<ID3D12PipelineState> MeadowPipelines::CreatePipelineState(
    const Description& description,
    UINT sampleCount,
    DXGI_FORMAT renderTargetFormat)
{
    ID3DBlob* const vertexShader = GetShader(description.vertexShader, "vs_5_1");
    ID3DBlob* const pixelShader = description.pixelShader != nullptr
        ? GetShader(description.pixelShader, "ps_5_1")
        : nullptr;
    if (vertexShader == nullptr || (description.pixelShader != nullptr && pixelShader == nullptr))
    {
        return nullptr;
    }

    D3D12_RASTERIZER_DESC rasterizer{};
    rasterizer.FillMode = D3D12_FILL_MODE_SOLID;
    rasterizer.CullMode = description.cullMode;
    rasterizer.FrontCounterClockwise = TRUE;
    rasterizer.DepthBias = description.depthBias;
    rasterizer.DepthBiasClamp = 0.0f;
    rasterizer.SlopeScaledDepthBias = description.slopeScaledDepthBias;
    rasterizer.DepthClipEnable = TRUE;
    rasterizer.MultisampleEnable = sampleCount > 1;

    D3D12_RENDER_TARGET_BLEND_DESC targetBlend{};
    targetBlend.BlendEnable = description.alphaBlend;
    targetBlend.SrcBlend = description.alphaBlend ? D3D12_BLEND_SRC_ALPHA : D3D12_BLEND_ONE;
    targetBlend.DestBlend = description.alphaBlend ? D3D12_BLEND_INV_SRC_ALPHA : D3D12_BLEND_ZERO;
    targetBlend.BlendOp = D3D12_BLEND_OP_ADD;
    targetBlend.SrcBlendAlpha = D3D12_BLEND_ONE;
    targetBlend.DestBlendAlpha = D3D12_BLEND_ZERO;
    targetBlend.BlendOpAlpha = D3D12_BLEND_OP_ADD;
    targetBlend.LogicOp = D3D12_LOGIC_OP_NOOP;
    targetBlend.RenderTargetWriteMask = D3D12_COLOR_WRITE_ENABLE_ALL;

    D3D12_BLEND_DESC blend{};
    blend.AlphaToCoverageEnable = description.alphaToCoverage;
    for (D3D12_RENDER_TARGET_BLEND_DESC& target : blend.RenderTarget)
    {
        target = targetBlend;
    }

    D3D12_DEPTH_STENCIL_DESC depthStencil{};
    depthStencil.DepthEnable = TRUE;
    depthStencil.DepthWriteMask = description.depthWrite
        ? D3D12_DEPTH_WRITE_MASK_ALL
        : D3D12_DEPTH_WRITE_MASK_ZERO;
    depthStencil.DepthFunc = description.depthFunction;
    depthStencil.StencilEnable = FALSE;

    D3D12_GRAPHICS_PIPELINE_STATE_DESC pipeline{};
    pipeline.pRootSignature = rootSignature_.Get();
    pipeline.VS = { vertexShader->GetBufferPointer(), vertexShader->GetBufferSize() };
    if (pixelShader != nullptr)
    {
        pipeline.PS = { pixelShader->GetBufferPointer(), pixelShader->GetBufferSize() };
    }
    if (!description.isShadow)
    {
        pipeline.NumRenderTargets = 1;
        pipeline.RTVFormats[0] = renderTargetFormat;
    }
    pipeline.BlendState = blend;
    pipeline.SampleMask = UINT_MAX;
    pipeline.RasterizerState = rasterizer;
    pipeline.DepthStencilState = depthStencil;
    pipeline.PrimitiveTopologyType = D3D12_PRIMITIVE_TOPOLOGY_TYPE_TRIANGLE;
    pipeline.DSVFormat = D3D12Config::DepthFormat;
    pipeline.SampleDesc.Count = sampleCount;

    ComPtr<ID3D12PipelineState> pipelineState;
    const HRESULT result = device_->CreateGraphicsPipelineState(
        &pipeline,
        IID_PPV_ARGS(&pipelineState));
    if (FAILED(result))
    {
        std::fprintf(
            stderr,
            "초원의 PSO(%s)를 만들지 못했습니다. HRESULT: 0x%08X\n",
            description.vertexShader,
            static_cast<unsigned int>(result));
        return nullptr;
    }
    return pipelineState;
}
