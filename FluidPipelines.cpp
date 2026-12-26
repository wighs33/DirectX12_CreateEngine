#include "FluidPipelines.h"

#include "ShaderCompiler.h"

#include <cstdio>

using Microsoft::WRL::ComPtr;

namespace
{
    constexpr const wchar_t* ShaderFile = L"Fluid.hlsl";
}

bool FluidPipelines::Initialize(ID3D12Device* device)
{
    device_ = device;
    return CreateRootSignature(device);
}

ID3D12RootSignature* FluidPipelines::GetRootSignature() const
{
    return rootSignature_.Get();
}

ID3D12PipelineState* FluidPipelines::Get(FluidKernel kernel)
{
    const std::size_t index = static_cast<std::size_t>(kernel);
    if (pipelines_[index] != nullptr || isFailed_[index])
    {
        return pipelines_[index].Get();
    }

    ComPtr<ID3DBlob> shader;
    if (!ShaderCompiler::Compile(ShaderFile, GetEntryPoint(kernel), "cs_5_1", shader))
    {
        isFailed_[index] = true;
        return nullptr;
    }

    D3D12_COMPUTE_PIPELINE_STATE_DESC description{};
    description.pRootSignature = rootSignature_.Get();
    description.CS = { shader->GetBufferPointer(), shader->GetBufferSize() };
    const HRESULT result = device_->CreateComputePipelineState(
        &description,
        IID_PPV_ARGS(&pipelines_[index]));
    if (FAILED(result))
    {
        std::fprintf(
            stderr,
            "물 시뮬레이션의 PSO(%s)를 만들지 못했습니다. HRESULT: 0x%08X\n",
            GetEntryPoint(kernel),
            static_cast<unsigned int>(result));
        isFailed_[index] = true;
        return nullptr;
    }
    return pipelines_[index].Get();
}

const char* FluidPipelines::GetEntryPoint(FluidKernel kernel)
{
    switch (kernel)
    {
    case FluidKernel::ClearCells:
        return "CSClearCells";
    case FluidKernel::Count:
        return "CSCount";
    case FluidKernel::Scan:
        return "CSScan";
    case FluidKernel::Scatter:
        return "CSScatter";
    case FluidKernel::Depth:
        return "CSDepth";
    case FluidKernel::Force:
        return "CSForce";
    case FluidKernel::DepthAllPairs:
        return "CSDepthAllPairs";
    case FluidKernel::ForceAllPairs:
        return "CSForceAllPairs";
    case FluidKernel::Surface:
        return "CSSurface";
    default:
        return "";
    }
}

bool FluidPipelines::CreateRootSignature(ID3D12Device* device)
{
    D3D12_ROOT_PARAMETER parameters[static_cast<UINT>(FluidRootParameter::Count)]{};

    D3D12_ROOT_PARAMETER& constants = parameters[static_cast<UINT>(FluidRootParameter::Constants)];
    constants.ParameterType = D3D12_ROOT_PARAMETER_TYPE_CBV;
    constants.Descriptor.ShaderRegister = 0;
    constants.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_PARAMETER& step = parameters[static_cast<UINT>(FluidRootParameter::Step)];
    step.ParameterType = D3D12_ROOT_PARAMETER_TYPE_32BIT_CONSTANTS;
    step.Constants.ShaderRegister = 1;
    step.Constants.Num32BitValues = StepValueCount;
    step.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    // u0~u5는 Compute Shader가 읽고 쓰는 Buffer입니다.
    const FluidRootParameter unorderedParameters[] =
    {
        FluidRootParameter::ParticlesA,
        FluidRootParameter::ParticlesB,
        FluidRootParameter::CellCounts,
        FluidRootParameter::CellStarts,
        FluidRootParameter::ParticleCells,
        FluidRootParameter::SurfacePoints
    };
    UINT unorderedRegister = 0;
    for (const FluidRootParameter parameter : unorderedParameters)
    {
        D3D12_ROOT_PARAMETER& unordered = parameters[static_cast<UINT>(parameter)];
        unordered.ParameterType = D3D12_ROOT_PARAMETER_TYPE_UAV;
        unordered.Descriptor.ShaderRegister = unorderedRegister++;
        unordered.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;
    }

    D3D12_ROOT_PARAMETER& bed = parameters[static_cast<UINT>(FluidRootParameter::BedHeights)];
    bed.ParameterType = D3D12_ROOT_PARAMETER_TYPE_SRV;
    bed.Descriptor.ShaderRegister = 0;
    bed.ShaderVisibility = D3D12_SHADER_VISIBILITY_ALL;

    D3D12_ROOT_SIGNATURE_DESC description{};
    description.NumParameters = _countof(parameters);
    description.pParameters = parameters;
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
            "물 시뮬레이션의 Root Signature를 직렬화하지 못했습니다. HRESULT: 0x%08X\n",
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
            "물 시뮬레이션의 Root Signature를 만들지 못했습니다. HRESULT: 0x%08X\n",
            static_cast<unsigned int>(createResult));
        return false;
    }
    return true;
}
