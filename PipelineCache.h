#pragma once

#include "D3D12Pipeline.h"
#include "ShaderLibrary.h"

#include <d3d12.h>

#include <cstddef>
#include <memory>
#include <string>
#include <unordered_map>

class D3D12RootSignature;

// 설정이 같은 PSO를 한 번만 만들고 다시 씁니다.
// 처음 쓰는 설정은 그리는 도중에 Shader 컴파일과 PSO 생성을 하므로 그 Frame이 늦어집니다.
class PipelineCache final
{
public:
    PipelineCache() = default;
    ~PipelineCache() = default;

    PipelineCache(const PipelineCache&) = delete;
    PipelineCache& operator=(const PipelineCache&) = delete;

    void Initialize(ID3D12Device* device, const D3D12RootSignature& rootSignature);

    // 설정에 맞는 PSO를 돌려줍니다. 없으면 만들고, 만들지 못하면 nullptr을 반환합니다.
    ID3D12PipelineState* Get(const PipelineSettings& settings);

    // 만든 PSO와 컴파일한 Shader를 모두 버립니다. GPU가 이 PSO를 다 쓴 뒤에만 부릅니다.
    void Clear();

    std::size_t GetCount() const;

    // 가장 최근에 PSO 하나를 만드는 데 걸린 시간입니다. Shader 컴파일 시간도 들어 있습니다.
    float GetLastBuildMilliseconds() const;

private:
    ID3D12Device* device_ = nullptr;
    const D3D12RootSignature* rootSignature_ = nullptr;

    ShaderLibrary shaders_;
    std::unordered_map<std::string, std::unique_ptr<D3D12Pipeline>> pipelines_;
    float lastBuildMilliseconds_ = 0.0f;
};
