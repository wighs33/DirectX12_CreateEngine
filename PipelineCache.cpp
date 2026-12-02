#include "PipelineCache.h"

#include "D3D12RootSignature.h"

#include <chrono>
#include <cstdio>
#include <utility>

void PipelineCache::Initialize(
    ID3D12Device* device,
    const D3D12RootSignature& rootSignature)
{
    device_ = device;
    rootSignature_ = &rootSignature;
}

ID3D12PipelineState* PipelineCache::Get(const PipelineSettings& settings)
{
    const std::string key = settings.CreateKey();
    const auto found = pipelines_.find(key);
    if (found != pipelines_.end())
    {
        return found->second->Get();
    }

    if (device_ == nullptr || rootSignature_ == nullptr)
    {
        std::fprintf(stderr, "PipelineCache를 초기화하기 전에 PSO를 요청했습니다.\n");
        return nullptr;
    }

    // 처음 보는 설정입니다. 지금 만들고 그 시간을 재어 둡니다.
    const auto start = std::chrono::steady_clock::now();
    auto pipeline = std::make_unique<D3D12Pipeline>();
    if (!pipeline->Initialize(device_, *rootSignature_, settings, shaders_))
    {
        std::fprintf(stderr, "PSO를 만들지 못했습니다: %s\n", key.c_str());
        return nullptr;
    }
    const auto end = std::chrono::steady_clock::now();
    lastBuildMilliseconds_ =
        std::chrono::duration<float, std::milli>(end - start).count();

    ID3D12PipelineState* const pipelineState = pipeline->Get();
    pipelines_.emplace(key, std::move(pipeline));
    return pipelineState;
}

void PipelineCache::Clear()
{
    pipelines_.clear();
    shaders_.Clear();
}

std::size_t PipelineCache::GetCount() const
{
    return pipelines_.size();
}

float PipelineCache::GetLastBuildMilliseconds() const
{
    return lastBuildMilliseconds_;
}
